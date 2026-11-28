#include "base/str_utils.h"
#include <ctype.h>

namespace agent {

static bool IsSpaceChar(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

std::string StrTrimLeft(const std::string& s) {
    size_t i = 0;
    while (i < s.size() && IsSpaceChar(s[i])) {
        ++i;
    }
    return s.substr(i);
}

std::string StrTrimRight(const std::string& s) {
    size_t end = s.size();
    while (end > 0 && IsSpaceChar(s[end - 1])) {
        --end;
    }
    return s.substr(0, end);
}

std::string StrTrim(const std::string& s) {
    size_t start = 0;
    size_t end = s.size();
    while (start < end && IsSpaceChar(s[start])) ++start;
    while (end > start && IsSpaceChar(s[end - 1])) --end;
    return s.substr(start, end - start);
}

std::string StrToLower(const std::string& s) {
    std::string out;
    size_t i;
    out.reserve(s.size());
    for (i = 0; i < s.size(); ++i) {
        unsigned char ch = (unsigned char)s[i];
        if (ch >= 'A' && ch <= 'Z') {
            StrPush(out, (char)(ch - 'A' + 'a'));
        } else {
            StrPush(out, (char)ch);
        }
    }
    return out;
}

bool StrStartsWith(const std::string& s, const std::string& prefix) {
    if (s.size() < prefix.size()) return false;
    return memcmp(s.data(), prefix.data(), prefix.size()) == 0;
}

bool StrEndsWith(const std::string& s, const std::string& suffix) {
    if (s.size() < suffix.size()) return false;
    return memcmp(s.data() + (s.size() - suffix.size()), suffix.data(), suffix.size()) == 0;
}

bool StrStartsWithIgnoreCase(const std::string& s, const std::string& prefix) {
    size_t i;
    if (s.size() < prefix.size()) return false;
    for (i = 0; i < prefix.size(); ++i) {
        unsigned char a = (unsigned char)s[i];
        unsigned char b = (unsigned char)prefix[i];
        if (a >= 'A' && a <= 'Z') a = (unsigned char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = (unsigned char)(b - 'A' + 'a');
        if (a != b) return false;
    }
    return true;
}

bool StrEndsWithIgnoreCase(const std::string& s, const std::string& suffix) {
    size_t i, offset;
    if (s.size() < suffix.size()) return false;
    offset = s.size() - suffix.size();
    for (i = 0; i < suffix.size(); ++i) {
        unsigned char a = (unsigned char)s[offset + i];
        unsigned char b = (unsigned char)suffix[i];
        if (a >= 'A' && a <= 'Z') a = (unsigned char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = (unsigned char)(b - 'A' + 'a');
        if (a != b) return false;
    }
    return true;
}

bool StrContainsIgnoreCase(const std::string& haystack, const std::string& needle) {
    size_t i, j;
    if (needle.empty()) return true;
    if (haystack.size() < needle.size()) return false;
    for (i = 0; i + needle.size() <= haystack.size(); ++i) {
        bool match = true;
        for (j = 0; j < needle.size(); ++j) {
            unsigned char a = (unsigned char)haystack[i + j];
            unsigned char b = (unsigned char)needle[j];
            if (a >= 'A' && a <= 'Z') a = (unsigned char)(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z') b = (unsigned char)(b - 'A' + 'a');
            if (a != b) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

std::string StrReplaceAll(const std::string& s, const std::string& from, const std::string& to) {
    if (from.empty()) return s;
    std::string out;
    size_t pos = 0;
    while (pos < s.size()) {
        size_t found = s.find(from, pos);
        if (found == std::string::npos) {
            out.append(s.data() + pos, s.size() - pos);
            break;
        }
        out.append(s.data() + pos, found - pos);
        out.append(to);
        pos = found + from.size();
    }
    return out;
}

void StrSplit(const std::string& s, char delim, std::vector<std::string>& outParts) {
    size_t start = 0;
    size_t i;
    outParts.clear();
    for (i = 0; i <= s.size(); ++i) {
        if (i == s.size() || s[i] == delim) {
            outParts.push_back(s.substr(start, i - start));
            start = i + 1;
        }
    }
}

void StrSplitLines(const std::string& s, std::vector<std::string>& outLines) {
    size_t start = 0;
    size_t i = 0;
    outLines.clear();
    while (i < s.size()) {
        if (s[i] == '\n') {
            size_t len = i - start;
            if (len > 0 && s[start + len - 1] == '\r') {
                --len;
            }
            outLines.push_back(s.substr(start, len));
            start = i + 1;
        }
        ++i;
    }
    if (start <= s.size()) {
        size_t len = s.size() - start;
        if (len > 0 && s[start + len - 1] == '\r') {
            --len;
        }
        if (start < s.size() || (!s.empty() && s[s.size() - 1] == '\n')) {
            outLines.push_back(s.substr(start, len));
        }
    }
}

std::string IntToStr(int v) {
    char buf[32];
    ag_snprintf(buf, sizeof(buf), "%d", v);
    return std::string(buf);
}

std::string Int64ToStr(ag_int64 v) {
    char buf[64];
    ag_snprintf(buf, sizeof(buf), AG_FMT_I64, v);
    return std::string(buf);
}

std::string Uint64ToStr(ag_uint64 v) {
    char buf[64];
    ag_snprintf(buf, sizeof(buf), AG_FMT_U64, v);
    return std::string(buf);
}

std::string StrFormat(const char* fmt, ...) {
    char stackBuf[1024];
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = ag_vsnprintf(stackBuf, sizeof(stackBuf), fmt, ap);
    va_end(ap);
    if (n >= 0 && (size_t)n < sizeof(stackBuf) - 1) {
        return std::string(stackBuf, (size_t)n);
    }
    size_t cap = 4096;
    while (cap <= 1024 * 1024) {
        std::vector<char> dynBuf(cap, 0);
        va_start(ap, fmt);
        n = ag_vsnprintf(&dynBuf[0], cap, fmt, ap);
        va_end(ap);
        if (n >= 0 && (size_t)n < cap - 1) {
            return std::string(&dynBuf[0], (size_t)n);
        }
        cap *= 2;
    }
    return std::string(stackBuf);
}

std::string StrTruncateUtf8(const std::string& s, size_t maxBytes) {
    size_t cut;
    size_t lead;
    unsigned char leadByte;
    size_t expectedLen;
    if (s.size() <= maxBytes) return s;
    if (maxBytes == 0) return std::string();

    cut = maxBytes;
    /* Walk back over UTF-8 continuation bytes (10xxxxxx) */
    while (cut > 0 && (((unsigned char)s[cut] & 0xC0) == 0x80)) {
        --cut;
    }
    if (cut < maxBytes && cut < s.size()) {
        lead = cut;
        leadByte = (unsigned char)s[lead];
        expectedLen = 1;
        if ((leadByte & 0xE0) == 0xC0) expectedLen = 2;
        else if ((leadByte & 0xF0) == 0xE0) expectedLen = 3;
        else if ((leadByte & 0xF8) == 0xF0) expectedLen = 4;
        if (lead + expectedLen <= maxBytes) {
            cut = lead + expectedLen;
        }
    }
    return s.substr(0, cut);
}

} /* namespace agent */
