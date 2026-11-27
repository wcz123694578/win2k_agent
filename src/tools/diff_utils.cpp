#include "tools/diff_utils.h"
#include "base/str_utils.h"
#include <vector>

namespace agent {

static std::string NormalizeToLf(const std::string& s) {
    std::string out;
    size_t i;
    out.reserve(s.size());
    for (i = 0; i < s.size(); ++i) {
        if (s[i] == '\r') {
            if (i + 1 < s.size() && s[i + 1] == '\n') {
                continue;
            }
            StrPush(out, '\n');
        } else {
            StrPush(out, s[i]);
        }
    }
    return out;
}

static std::string ConvertLfToCrlf(const std::string& s) {
    std::string out;
    size_t i;
    out.reserve(s.size() + s.size() / 16);
    for (i = 0; i < s.size(); ++i) {
        if (s[i] == '\n') {
            if (i == 0 || s[i - 1] != '\r') {
                StrPush(out, '\r');
            }
            StrPush(out, '\n');
        } else {
            StrPush(out, s[i]);
        }
    }
    return out;
}

static int CountOccurrences(const std::string& hay, const std::string& needle, size_t& firstPos) {
    int count = 0;
    size_t pos = 0;
    firstPos = std::string::npos;
    if (needle.empty()) return 0;
    while (pos <= hay.size()) {
        size_t found = hay.find(needle, pos);
        if (found == std::string::npos) break;
        if (count == 0) firstPos = found;
        ++count;
        pos = found + needle.size();
    }
    return count;
}

bool ApplySmartEdit(
    const std::string& originalContent,
    const std::string& oldText,
    const std::string& newText,
    bool replaceAll,
    std::string& outNewContent,
    int& outMatchCount,
    std::string& outError
) {
    outMatchCount = 0;
    if (oldText.empty()) {
        outError = "'old_text' must not be empty.";
        return false;
    }
    if (oldText == newText) {
        outError = "'old_text' and 'new_text' are identical; no changes needed.";
        return false;
    }

    /* Pass 1: Try exact byte match */
    size_t firstPos = std::string::npos;
    int count = CountOccurrences(originalContent, oldText, firstPos);
    if (count > 0) {
        if (count > 1 && !replaceAll) {
            outError = StrFormat(
                "Found %d occurrences of 'old_text'. Include more surrounding context lines to make it unique, or set replace_all=true.",
                count);
            return false;
        }
        outMatchCount = replaceAll ? count : 1;
        if (replaceAll) {
            outNewContent = StrReplaceAll(originalContent, oldText, newText);
        } else {
            outNewContent = originalContent.substr(0, firstPos) + newText +
                            originalContent.substr(firstPos + oldText.size());
        }
        return true;
    }

    /* Pass 2: CRLF <-> LF normalized match */
    bool origHasCrlf = (originalContent.find("\r\n") != std::string::npos);
    std::string normOrig = NormalizeToLf(originalContent);
    std::string normOld  = NormalizeToLf(oldText);
    std::string normNew  = NormalizeToLf(newText);

    count = CountOccurrences(normOrig, normOld, firstPos);
    if (count == 0) {
        outError = "Could not find 'old_text' in file. Read the target lines with read_file first to ensure exact indentation and text.";
        return false;
    }
    if (count > 1 && !replaceAll) {
        outError = StrFormat(
            "Found %d occurrences of 'old_text' (after newline normalization). Include more surrounding context lines or set replace_all=true.",
            count);
        return false;
    }

    outMatchCount = replaceAll ? count : 1;
    std::string replacedLf;
    if (replaceAll) {
        replacedLf = StrReplaceAll(normOrig, normOld, normNew);
    } else {
        replacedLf = normOrig.substr(0, firstPos) + normNew +
                     normOrig.substr(firstPos + normOld.size());
    }
    outNewContent = origHasCrlf ? ConvertLfToCrlf(replacedLf) : replacedLf;
    return true;
}

struct DiffOp {
    char kind; /* ' ', '-', '+' */
    std::string line;
    int oldLineNo;
    int newLineNo;
    DiffOp(char k, const std::string& l, int o, int n)
        : kind(k), line(l), oldLineNo(o), newLineNo(n) {}
};

std::string BuildUnifiedDiff(
    const std::string& displayPath,
    const std::string& oldText,
    const std::string& newText,
    int contextLines,
    size_t maxOutputLines
) {
    std::vector<std::string> oldLines;
    std::vector<std::string> newLines;
    StrSplitLines(NormalizeToLf(oldText), oldLines);
    StrSplitLines(NormalizeToLf(newText), newLines);

    /* Trim common prefix and common suffix first so LCS only runs on the changed middle window! */
    size_t prefix = 0;
    while (prefix < oldLines.size() && prefix < newLines.size() &&
           oldLines[prefix] == newLines[prefix]) {
        ++prefix;
    }

    size_t oldEnd = oldLines.size();
    size_t newEnd = newLines.size();
    while (oldEnd > prefix && newEnd > prefix &&
           oldLines[oldEnd - 1] == newLines[newEnd - 1]) {
        --oldEnd;
        --newEnd;
    }

    size_t midOld = oldEnd - prefix;
    size_t midNew = newEnd - prefix;

    std::vector<DiffOp> ops;
    size_t i, j;
    for (i = 0; i < prefix; ++i) {
        ops.push_back(DiffOp(' ', oldLines[i], (int)(i + 1), (int)(i + 1)));
    }

    /* Bounded DP LCS for middle window (cap matrix to <= 400x400 for Win2000 low memory speed) */
    if (midOld > 0 && midNew > 0 && midOld <= 400 && midNew <= 400) {
        size_t cols = midNew + 1;
        std::vector<int> dp((midOld + 1) * cols, 0);
        for (i = midOld; i > 0; --i) {
            for (j = midNew; j > 0; --j) {
                if (oldLines[prefix + i - 1] == newLines[prefix + j - 1]) {
                    dp[(i - 1) * cols + (j - 1)] = dp[i * cols + j] + 1;
                } else {
                    int a = dp[i * cols + (j - 1)];
                    int b = dp[(i - 1) * cols + j];
                    dp[(i - 1) * cols + (j - 1)] = ag_max(a, b);
                }
            }
        }
        i = 0;
        j = 0;
        while (i < midOld && j < midNew) {
            if (oldLines[prefix + i] == newLines[prefix + j]) {
                ops.push_back(DiffOp(' ', oldLines[prefix + i], (int)(prefix + i + 1), (int)(prefix + j + 1)));
                ++i;
                ++j;
            } else if (dp[(i + 1) * cols + j] >= dp[i * cols + (j + 1)]) {
                ops.push_back(DiffOp('-', oldLines[prefix + i], (int)(prefix + i + 1), 0));
                ++i;
            } else {
                ops.push_back(DiffOp('+', newLines[prefix + j], 0, (int)(prefix + j + 1)));
                ++j;
            }
        }
        while (i < midOld) {
            ops.push_back(DiffOp('-', oldLines[prefix + i], (int)(prefix + i + 1), 0));
            ++i;
        }
        while (j < midNew) {
            ops.push_back(DiffOp('+', newLines[prefix + j], 0, (int)(prefix + j + 1)));
            ++j;
        }
    } else {
        for (i = 0; i < midOld; ++i) {
            ops.push_back(DiffOp('-', oldLines[prefix + i], (int)(prefix + i + 1), 0));
        }
        for (j = 0; j < midNew; ++j) {
            ops.push_back(DiffOp('+', newLines[prefix + j], 0, (int)(prefix + j + 1)));
        }
    }

    size_t suffixLen = oldLines.size() - oldEnd;
    for (i = 0; i < suffixLen; ++i) {
        ops.push_back(DiffOp(' ', oldLines[oldEnd + i], (int)(oldEnd + i + 1), (int)(newEnd + i + 1)));
    }

    /* Mark lines within contextLines of any +/- change */
    std::vector<char> keep(ops.size(), 0);
    bool anyChange = false;
    for (i = 0; i < ops.size(); ++i) {
        if (ops[i].kind != ' ') {
            anyChange = true;
            size_t start = (i > (size_t)contextLines) ? (i - (size_t)contextLines) : 0;
            size_t stop = ag_min<size_t>(ops.size() - 1, i + (size_t)contextLines);
            for (j = start; j <= stop; ++j) {
                keep[j] = 1;
            }
        }
    }
    if (!anyChange) {
        return "(no textual changes)";
    }

    std::string out;
    out += "--- a/" + StrReplaceAll(displayPath, "\\", "/") + "\n";
    out += "+++ b/" + StrReplaceAll(displayPath, "\\", "/") + "\n";

    size_t emittedLines = 2;
    i = 0;
    while (i < ops.size()) {
        if (!keep[i]) {
            ++i;
            continue;
        }
        size_t hunkEnd = i;
        while (hunkEnd < ops.size() && keep[hunkEnd]) {
            ++hunkEnd;
        }
        int oldStart = 0, oldCount = 0;
        int newStart = 0, newCount = 0;
        for (j = i; j < hunkEnd; ++j) {
            if (ops[j].kind != '+') {
                if (oldStart == 0) oldStart = ops[j].oldLineNo;
                ++oldCount;
            }
            if (ops[j].kind != '-') {
                if (newStart == 0) newStart = ops[j].newLineNo;
                ++newCount;
            }
        }
        if (oldStart == 0) oldStart = 1;
        if (newStart == 0) newStart = 1;
        out += StrFormat("@@ -%d,%d +%d,%d @@\n", oldStart, oldCount, newStart, newCount);
        ++emittedLines;

        for (j = i; j < hunkEnd; ++j) {
            if (emittedLines >= maxOutputLines) {
                out += "... (diff preview truncated) ...\n";
                return out;
            }
            StrPush(out, ops[j].kind);
            out += ops[j].line;
            StrPush(out, '\n');
            ++emittedLines;
        }
        i = hunkEnd;
    }
    return out;
}

} /* namespace agent */
