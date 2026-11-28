#include "tools/builtin_tools.h"
#include "tools/diff_utils.h"
#include "tools/cmd_runner.h"
#include "base/fs_utils.h"
#include "base/json.h"
#include "base/str_utils.h"

namespace agent {

static bool IsIgnoredScanDir(const std::string& dirName) {
    std::string low = StrToLower(dirName);
    return low == ".git" || low == ".svn" || low == ".vs" ||
           low == "node_modules" || low == "debug" || low == "release" ||
           low == "obj" || low == "ipch";
}

static bool IsIgnoredNoiseExt(const std::string& fileName) {
    std::string low = StrToLower(fileName);
    return StrEndsWith(low, ".obj") || StrEndsWith(low, ".pch") ||
           StrEndsWith(low, ".ncb") || StrEndsWith(low, ".opt") ||
           StrEndsWith(low, ".plg") || StrEndsWith(low, ".idb") ||
           StrEndsWith(low, ".pdb") || StrEndsWith(low, ".ilk") ||
           StrEndsWith(low, ".exe") || StrEndsWith(low, ".dll") ||
           StrEndsWith(low, ".lib");
}

static std::string MakeRelativeDisplay(const std::string& workspaceRoot, const std::string& fullPath) {
    std::string root = FsResolvePath(".", workspaceRoot);
    std::string full = FsResolvePath(workspaceRoot, fullPath);
    std::string rootLow = StrToLower(root);
    std::string fullLow = StrToLower(full);
    if (!rootLow.empty() && rootLow[rootLow.size() - 1] != '\\') {
        StrPush(rootLow, '\\');
    }
    if (StrStartsWith(fullLow, rootLow)) {
        return full.substr(rootLow.size());
    }
    return full;
}

static bool ParseArgsObject(const ToolCallSpec& call, JsonValue& outArgs, ToolExecResult& res) {
    std::string err;
    std::string raw = StrTrim(call.argumentsJson);
    if (raw.empty()) raw = "{}";
    if (!JsonParse(raw, outArgs, &err) || !outArgs.IsObject()) {
        res.isError = true;
        res.outputUtf8 = "Error: Invalid JSON tool arguments: " + err + "\nRaw: " + call.argumentsJson;
        res.uiSummaryUtf8 = "Invalid JSON arguments";
        return false;
    }
    return true;
}

/* =========================================================================
 * 1. read_file
 * ========================================================================= */
class ReadFileTool : public ITool {
public:
    virtual const char* GetName() const { return "read_file"; }
    virtual const char* GetDescription() const {
        return "Read the text contents of a file with 1-based line numbers. Supports optional start_line and end_line pagination.";
    }
    virtual bool IsReadOnly() const { return true; }

    virtual std::string GetParametersJsonSchema() const {
        return "{"
            "\"type\":\"object\","
            "\"properties\":{"
                "\"path\":{\"type\":\"string\",\"description\":\"Relative or absolute file path.\"},"
                "\"start_line\":{\"type\":\"integer\",\"description\":\"Optional 1-based start line.\"},"
                "\"end_line\":{\"type\":\"integer\",\"description\":\"Optional 1-based inclusive end line.\"}"
            "},"
            "\"required\":[\"path\"]"
        "}";
    }

    virtual ToolExecResult Execute(const ToolCallSpec& call, const ToolContext& ctx) {
        ToolExecResult res;
        res.callId = call.id;
        res.toolName = GetName();
        DWORD t0 = GetTickCount();

        JsonValue args;
        if (!ParseArgsObject(call, args, res)) return res;

        std::string reqPath = args.GetStr("path", "");
        if (reqPath.empty()) {
            res.isError = true;
            res.outputUtf8 = "Error: 'path' parameter is required.";
            return res;
        }

        std::string fullPath = FsResolvePath(ctx.workspaceRootUtf8, reqPath);
        bool isBinary = false;
        bool usedCrlf = true;
        std::string content, err;
        if (!FsReadTextFileUtf8(fullPath, content, &isBinary, &usedCrlf, &err)) {
            res.isError = true;
            res.outputUtf8 = "Error: " + err;
            res.uiSummaryUtf8 = err;
            return res;
        }
        if (isBinary) {
            res.outputUtf8 = StrFormat("File '%s' appears to be a binary file and cannot be displayed as text.", reqPath.c_str());
            res.uiSummaryUtf8 = "Binary file skipped";
            return res;
        }

        std::vector<std::string> lines;
        StrSplitLines(content, lines);
        int totalLines = (int)lines.size();
        int startLine = args.GetInt("start_line", 1);
        int endLine = args.GetInt("end_line", startLine + 299);
        if (startLine < 1) startLine = 1;
        if (endLine < startLine) endLine = startLine;
        if (endLine - startLine > 500) endLine = startLine + 500;
        if (endLine > totalLines) endLine = totalLines;

        std::string out;
        out += StrFormat("File: %s (Total lines: %d, Line endings: %s)\n",
                         MakeRelativeDisplay(ctx.workspaceRootUtf8, fullPath).c_str(),
                         totalLines, usedCrlf ? "CRLF" : "LF");
        if (totalLines == 0) {
            out += "(empty file)\n";
        } else if (startLine > totalLines) {
            out += StrFormat("(start_line %d exceeds total lines %d)\n", startLine, totalLines);
        } else {
            out += StrFormat("Showing lines %d-%d:\n", startLine, endLine);
            int ln;
            for (ln = startLine; ln <= endLine; ++ln) {
                const std::string& l = lines[(size_t)(ln - 1)];
                if (l.size() > 1000) {
                    out += StrFormat("%4d | %s ... [line truncated]\n", ln, StrTruncateUtf8(l, 1000).c_str());
                } else {
                    out += StrFormat("%4d | %s\n", ln, l.c_str());
                }
            }
            if (endLine < totalLines) {
                out += StrFormat("... (%d more lines. Call read_file with start_line=%d to read further.)\n",
                                 totalLines - endLine, endLine + 1);
            }
        }

        res.outputUtf8 = out;
        res.uiSummaryUtf8 = StrFormat("Read %s (%d-%d of %d lines)",
                                      MakeRelativeDisplay(ctx.workspaceRootUtf8, fullPath).c_str(),
                                      totalLines == 0 ? 0 : startLine, endLine, totalLines);
        res.elapsedMs = GetTickCount() - t0;
        return res;
    }
};

/* =========================================================================
 * 2. write_file
 * ========================================================================= */
class WriteFileTool : public ITool {
public:
    virtual const char* GetName() const { return "write_file"; }
    virtual const char* GetDescription() const {
        return "Create a new file or overwrite an existing file with full text content. Automatically creates parent directories.";
    }
    virtual bool IsReadOnly() const { return false; }

    virtual std::string GetParametersJsonSchema() const {
        return "{"
            "\"type\":\"object\","
            "\"properties\":{"
                "\"path\":{\"type\":\"string\",\"description\":\"Relative or absolute file path to write.\"},"
                "\"content\":{\"type\":\"string\",\"description\":\"Full text content to write.\"}"
            "},"
            "\"required\":[\"path\",\"content\"]"
        "}";
    }

    virtual std::string BuildPreview(const std::string& argsJson, const ToolContext& ctx) const {
        JsonValue args;
        if (!JsonParse(argsJson, args)) return "";
        std::string reqPath = args.GetStr("path", "");
        std::string newContent = args.GetStr("content", "");
        if (reqPath.empty()) return "";
        std::string fullPath = FsResolvePath(ctx.workspaceRootUtf8, reqPath);
        std::string rel = MakeRelativeDisplay(ctx.workspaceRootUtf8, fullPath);
        if (FsFileExists(fullPath)) {
            std::string oldContent;
            bool isBin = false, crlf = true;
            if (FsReadTextFileUtf8(fullPath, oldContent, &isBin, &crlf, NULL) && !isBin) {
                return BuildUnifiedDiff(rel, oldContent, newContent, 2, 60);
            }
        }
        std::vector<std::string> lines;
        StrSplitLines(newContent, lines);
        std::string prev = StrFormat("[New File] %s (%u lines, %u bytes)\n",
                                     rel.c_str(), (unsigned int)lines.size(), (unsigned int)newContent.size());
        size_t show = ag_min<size_t>(lines.size(), 25);
        size_t i;
        for (i = 0; i < show; ++i) {
            prev += "+ " + lines[i] + "\n";
        }
        if (lines.size() > show) {
            prev += StrFormat("... (+%u more lines)\n", (unsigned int)(lines.size() - show));
        }
        return prev;
    }

    virtual ToolExecResult Execute(const ToolCallSpec& call, const ToolContext& ctx) {
        ToolExecResult res;
        res.callId = call.id;
        res.toolName = GetName();
        DWORD t0 = GetTickCount();

        JsonValue args;
        if (!ParseArgsObject(call, args, res)) return res;

        std::string reqPath = args.GetStr("path", "");
        std::string content = args.GetStr("content", "");
        if (reqPath.empty()) {
            res.isError = true;
            res.outputUtf8 = "Error: 'path' parameter is required.";
            return res;
        }

        std::string fullPath = FsResolvePath(ctx.workspaceRootUtf8, reqPath);
        std::string rel = MakeRelativeDisplay(ctx.workspaceRootUtf8, fullPath);
        bool existed = FsFileExists(fullPath);
        std::string oldContent;
        if (existed) {
            bool isBin = false, crlf = true;
            FsReadTextFileUtf8(fullPath, oldContent, &isBin, &crlf, NULL);
        }

        /* Normalize bare LF to Windows CRLF unless content already has CRLF or is a Unix shell/Makefile */
        std::string toWrite = content;
        std::string lowName = StrToLower(FsGetFileName(fullPath));
        bool forceCrLf = StrEndsWith(lowName, ".dsp") || StrEndsWith(lowName, ".dsw") ||
                         StrEndsWith(lowName, ".bat") || StrEndsWith(lowName, ".cmd") ||
                         StrEndsWith(lowName, ".rc");
        if (forceCrLf && toWrite.find("\r\n") == std::string::npos) {
            toWrite = StrReplaceAll(toWrite, "\n", "\r\n");
        }

        std::string err;
        if (!FsWriteFileBytes(fullPath, toWrite.data(), toWrite.size(), &err)) {
            res.isError = true;
            res.outputUtf8 = "Error: " + err;
            res.uiSummaryUtf8 = err;
            return res;
        }

        std::vector<std::string> lines;
        StrSplitLines(toWrite, lines);
        res.outputUtf8 = StrFormat("Successfully %s '%s' (%u lines, %u bytes).",
                                   existed ? "updated" : "created",
                                   rel.c_str(), (unsigned int)lines.size(), (unsigned int)toWrite.size());
        if (existed && !oldContent.empty()) {
            res.uiSummaryUtf8 = BuildUnifiedDiff(rel, oldContent, toWrite, 2, 40);
        } else {
            res.uiSummaryUtf8 = StrFormat("Created %s (%u lines)", rel.c_str(), (unsigned int)lines.size());
        }
        res.elapsedMs = GetTickCount() - t0;
        return res;
    }
};

/* =========================================================================
 * 3. edit_file
 * ========================================================================= */
class EditFileTool : public ITool {
public:
    virtual const char* GetName() const { return "edit_file"; }
    virtual const char* GetDescription() const {
        return "Make surgical edits to an existing file by replacing old_text with new_text. Automatically handles CRLF/LF differences and generates a unified diff.";
    }
    virtual bool IsReadOnly() const { return false; }

    virtual std::string GetParametersJsonSchema() const {
        return "{"
            "\"type\":\"object\","
            "\"properties\":{"
                "\"path\":{\"type\":\"string\",\"description\":\"File path to modify.\"},"
                "\"old_text\":{\"type\":\"string\",\"description\":\"Exact block of existing text to replace (include 2-3 surrounding lines for uniqueness).\"},"
                "\"new_text\":{\"type\":\"string\",\"description\":\"Replacement text.\"},"
                "\"replace_all\":{\"type\":\"boolean\",\"description\":\"Optional: replace all occurrences if true (default false).\"}"
            "},"
            "\"required\":[\"path\",\"old_text\",\"new_text\"]"
        "}";
    }

    virtual std::string BuildPreview(const std::string& argsJson, const ToolContext& ctx) const {
        JsonValue args;
        if (!JsonParse(argsJson, args)) return "";
        std::string reqPath = args.GetStr("path", "");
        std::string oldText = args.GetStr("old_text", "");
        std::string newText = args.GetStr("new_text", "");
        bool replaceAll = args.GetBool("replace_all", false);
        if (reqPath.empty()) return "";

        std::string fullPath = FsResolvePath(ctx.workspaceRootUtf8, reqPath);
        std::string orig, newContent, err;
        bool isBin = false, crlf = true;
        int matches = 0;
        if (!FsReadTextFileUtf8(fullPath, orig, &isBin, &crlf, &err) || isBin) return "";
        if (!ApplySmartEdit(orig, oldText, newText, replaceAll, newContent, matches, err)) {
            return "[Edit Preview Note] " + err;
        }
        return BuildUnifiedDiff(MakeRelativeDisplay(ctx.workspaceRootUtf8, fullPath), orig, newContent, 3, 80);
    }

    virtual ToolExecResult Execute(const ToolCallSpec& call, const ToolContext& ctx) {
        ToolExecResult res;
        res.callId = call.id;
        res.toolName = GetName();
        DWORD t0 = GetTickCount();

        JsonValue args;
        if (!ParseArgsObject(call, args, res)) return res;

        std::string reqPath = args.GetStr("path", "");
        std::string oldText = args.GetStr("old_text", "");
        std::string newText = args.GetStr("new_text", "");
        bool replaceAll = args.GetBool("replace_all", false);

        std::string fullPath = FsResolvePath(ctx.workspaceRootUtf8, reqPath);
        std::string rel = MakeRelativeDisplay(ctx.workspaceRootUtf8, fullPath);

        bool isBin = false, crlf = true;
        std::string origContent, err;
        if (!FsReadTextFileUtf8(fullPath, origContent, &isBin, &crlf, &err)) {
            res.isError = true;
            res.outputUtf8 = "Error: " + err;
            res.uiSummaryUtf8 = err;
            return res;
        }
        if (isBin) {
            res.isError = true;
            res.outputUtf8 = "Error: Cannot edit binary file '" + rel + "'.";
            return res;
        }

        std::string updatedContent;
        int matchCount = 0;
        if (!ApplySmartEdit(origContent, oldText, newText, replaceAll, updatedContent, matchCount, err)) {
            res.isError = true;
            res.outputUtf8 = "Error editing '" + rel + "': " + err;
            res.uiSummaryUtf8 = err;
            return res;
        }

        if (!FsWriteFileBytes(fullPath, updatedContent.data(), updatedContent.size(), &err)) {
            res.isError = true;
            res.outputUtf8 = "Error saving '" + rel + "': " + err;
            res.uiSummaryUtf8 = err;
            return res;
        }

        std::string diff = BuildUnifiedDiff(rel, origContent, updatedContent, 3, 80);
        res.outputUtf8 = StrFormat("Successfully edited '%s' (%d replacement%s).\n%s",
                                   rel.c_str(), matchCount, matchCount == 1 ? "" : "s", diff.c_str());
        res.uiSummaryUtf8 = diff;
        res.elapsedMs = GetTickCount() - t0;
        return res;
    }
};

/* =========================================================================
 * 4. list_dir
 * ========================================================================= */
class ListDirTool : public ITool {
public:
    virtual const char* GetName() const { return "list_dir"; }
    virtual const char* GetDescription() const {
        return "List files and directories at a given path, optionally recursing up to max_depth.";
    }
    virtual bool IsReadOnly() const { return true; }

    virtual std::string GetParametersJsonSchema() const {
        return "{"
            "\"type\":\"object\","
            "\"properties\":{"
                "\"path\":{\"type\":\"string\",\"description\":\"Directory path (defaults to workspace root).\"},"
                "\"recursive\":{\"type\":\"boolean\",\"description\":\"Optional: list subdirectories recursively.\"},"
                "\"max_depth\":{\"type\":\"integer\",\"description\":\"Optional max recursion depth (default 2).\"}"
            "}"
        "}";
    }

    static void WalkDir(
        const std::string& dirPath,
        const std::string& prefix,
        int depth,
        int maxDepth,
        bool recursive,
        int& ioCount,
        std::string& out
    ) {
        if (ioCount >= 300) return;
        std::vector<FsDirEntry> entries;
        if (!FsListDir(dirPath, entries, NULL)) return;

        size_t i;
        for (i = 0; i < entries.size(); ++i) {
            if (ioCount >= 300) {
                out += prefix + "... (listing capped at 300 items)\n";
                return;
            }
            const FsDirEntry& e = entries[i];
            if (recursive && e.isDir && IsIgnoredScanDir(e.name)) {
                out += prefix + "[DIR]  " + e.name + "/ (skipped build/vcs dir)\n";
                ++ioCount;
                continue;
            }
            if (e.isDir) {
                out += prefix + "[DIR]  " + e.name + "/\n";
                ++ioCount;
                if (recursive && depth < maxDepth) {
                    WalkDir(FsResolvePath(dirPath, e.name), prefix + "  ", depth + 1, maxDepth, true, ioCount, out);
                }
            } else {
                out += prefix + StrFormat("[FILE] %-32s (" AG_FMT_U64 " bytes)\n", e.name.c_str(), e.sizeBytes);
                ++ioCount;
            }
        }
    }

    virtual ToolExecResult Execute(const ToolCallSpec& call, const ToolContext& ctx) {
        ToolExecResult res;
        res.callId = call.id;
        res.toolName = GetName();
        DWORD t0 = GetTickCount();

        JsonValue args;
        if (!ParseArgsObject(call, args, res)) return res;

        std::string reqPath = args.GetStr("path", ".");
        bool recursive = args.GetBool("recursive", false);
        int maxDepth = args.GetInt("max_depth", 2);
        if (maxDepth < 1) maxDepth = 1;
        if (maxDepth > 5) maxDepth = 5;

        std::string fullDir = FsResolvePath(ctx.workspaceRootUtf8, reqPath);
        if (!FsDirExists(fullDir)) {
            res.isError = true;
            res.outputUtf8 = "Error: Directory does not exist: " + fullDir;
            res.uiSummaryUtf8 = "Directory not found";
            return res;
        }

        std::string out = "Directory: " + fullDir + "\n";
        int count = 0;
        WalkDir(fullDir, "", 1, maxDepth, recursive, count, out);
        if (count == 0) out += "(empty directory)\n";

        res.outputUtf8 = out;
        res.uiSummaryUtf8 = StrFormat("Listed %d item(s) in %s", count, MakeRelativeDisplay(ctx.workspaceRootUtf8, fullDir).c_str());
        res.elapsedMs = GetTickCount() - t0;
        return res;
    }
};

/* =========================================================================
 * 5. glob_files
 * ========================================================================= */
class GlobFilesTool : public ITool {
public:
    virtual const char* GetName() const { return "glob_files"; }
    virtual const char* GetDescription() const {
        return "Find files matching a wildcard pattern (e.g. '*.cpp', '*.h', '*client*') recursively under the workspace.";
    }
    virtual bool IsReadOnly() const { return true; }

    virtual std::string GetParametersJsonSchema() const {
        return "{"
            "\"type\":\"object\","
            "\"properties\":{"
                "\"pattern\":{\"type\":\"string\",\"description\":\"Wildcard pattern such as '*.cpp', '*.dsp', or 'src/*http*'.\"},"
                "\"path\":{\"type\":\"string\",\"description\":\"Optional subdirectory to search under.\"}"
            "},"
            "\"required\":[\"pattern\"]"
        "}";
    }

    static void GlobRecurse(
        const std::string& workspaceRoot,
        const std::string& curDir,
        const std::string& pattern,
        bool matchRelPath,
        AgCancelToken* cancel,
        std::vector<std::string>& outMatches
    ) {
        if (outMatches.size() >= 200) return;
        if (cancel && cancel->IsCancelled()) return;

        std::vector<FsDirEntry> entries;
        if (!FsListDir(curDir, entries, NULL)) return;

        size_t i;
        for (i = 0; i < entries.size(); ++i) {
            if (outMatches.size() >= 200) return;
            const FsDirEntry& e = entries[i];
            std::string full = FsResolvePath(curDir, e.name);
            if (e.isDir) {
                if (!IsIgnoredScanDir(e.name)) {
                    GlobRecurse(workspaceRoot, full, pattern, matchRelPath, cancel, outMatches);
                }
            } else {
                std::string rel = StrReplaceAll(MakeRelativeDisplay(workspaceRoot, full), "\\", "/");
                const std::string& target = matchRelPath ? rel : e.name;
                if (FsWildcardMatch(pattern.c_str(), target.c_str(), false)) {
                    outMatches.push_back(rel);
                }
            }
        }
    }

    virtual ToolExecResult Execute(const ToolCallSpec& call, const ToolContext& ctx) {
        ToolExecResult res;
        res.callId = call.id;
        res.toolName = GetName();
        DWORD t0 = GetTickCount();

        JsonValue args;
        if (!ParseArgsObject(call, args, res)) return res;

        std::string pattern = StrReplaceAll(args.GetStr("pattern", "*"), "\\", "/");
        if (StrStartsWith(pattern, "**/")) pattern = pattern.substr(3);
        bool matchRelPath = (pattern.find('/') != std::string::npos);

        std::string baseDir = FsResolvePath(ctx.workspaceRootUtf8, args.GetStr("path", "."));
        std::vector<std::string> matches;
        GlobRecurse(ctx.workspaceRootUtf8, baseDir, pattern, matchRelPath, ctx.cancelToken, matches);

        std::string out = StrFormat("Glob '%s' found %u file(s):\n", pattern.c_str(), (unsigned int)matches.size());
        size_t i;
        for (i = 0; i < matches.size(); ++i) {
            out += matches[i] + "\n";
        }
        if (matches.size() >= 200) {
            out += "... (capped at 200 matches)\n";
        }
        res.outputUtf8 = out;
        res.uiSummaryUtf8 = StrFormat("Found %u file(s) matching '%s'", (unsigned int)matches.size(), pattern.c_str());
        res.elapsedMs = GetTickCount() - t0;
        return res;
    }
};

/* =========================================================================
 * 6. grep_search
 * ========================================================================= */
class GrepSearchTool : public ITool {
public:
    virtual const char* GetName() const { return "grep_search"; }
    virtual const char* GetDescription() const {
        return "Search text files recursively for an exact or case-insensitive substring, returning matching file paths, line numbers, and code snippets.";
    }
    virtual bool IsReadOnly() const { return true; }

    virtual std::string GetParametersJsonSchema() const {
        return "{"
            "\"type\":\"object\","
            "\"properties\":{"
                "\"query\":{\"type\":\"string\",\"description\":\"Substring or symbol to search for.\"},"
                "\"path\":{\"type\":\"string\",\"description\":\"Optional file or directory to search within.\"},"
                "\"file_pattern\":{\"type\":\"string\",\"description\":\"Optional filename filter like '*.cpp' or '*.h'.\"},"
                "\"case_sensitive\":{\"type\":\"boolean\",\"description\":\"Default false (case-insensitive) unless set true.\"}"
            "},"
            "\"required\":[\"query\"]"
        "}";
    }

    static void SearchSingleFile(
        const std::string& workspaceRoot,
        const std::string& filePath,
        const std::string& query,
        bool caseSensitive,
        int& ioHits,
        std::string& out
    ) {
        if (ioHits >= 120) return;
        bool isBin = false, crlf = true;
        std::string text;
        if (!FsReadTextFileUtf8(filePath, text, &isBin, &crlf, NULL) || isBin || text.empty()) {
            return;
        }
        if (caseSensitive) {
            if (text.find(query) == std::string::npos) return;
        } else {
            if (!StrContainsIgnoreCase(text, query)) return;
        }

        std::string rel = MakeRelativeDisplay(workspaceRoot, filePath);
        std::vector<std::string> lines;
        StrSplitLines(text, lines);
        size_t i;
        for (i = 0; i < lines.size() && ioHits < 120; ++i) {
            bool hit = caseSensitive
                ? (lines[i].find(query) != std::string::npos)
                : StrContainsIgnoreCase(lines[i], query);
            if (hit) {
                std::string snippet = StrTrim(lines[i]);
                if (snippet.size() > 200) snippet = StrTruncateUtf8(snippet, 200) + "...";
                out += StrFormat("%s:%u: %s\n", rel.c_str(), (unsigned int)(i + 1), snippet.c_str());
                ++ioHits;
            }
        }
    }

    static void SearchDirRecurse(
        const std::string& workspaceRoot,
        const std::string& curDir,
        const std::string& query,
        const std::string& filePattern,
        bool caseSensitive,
        AgCancelToken* cancel,
        int& ioHits,
        std::string& out
    ) {
        if (ioHits >= 120) return;
        if (cancel && cancel->IsCancelled()) return;

        std::vector<FsDirEntry> entries;
        if (!FsListDir(curDir, entries, NULL)) return;

        size_t i;
        for (i = 0; i < entries.size() && ioHits < 120; ++i) {
            const FsDirEntry& e = entries[i];
            std::string full = FsResolvePath(curDir, e.name);
            if (e.isDir) {
                if (!IsIgnoredScanDir(e.name)) {
                    SearchDirRecurse(workspaceRoot, full, query, filePattern, caseSensitive, cancel, ioHits, out);
                }
            } else {
                if (e.sizeBytes > 2 * 1024 * 1024) continue;
                if (IsIgnoredNoiseExt(e.name)) continue;
                if (!filePattern.empty() && !FsWildcardMatch(filePattern.c_str(), e.name.c_str(), false)) {
                    continue;
                }
                SearchSingleFile(workspaceRoot, full, query, caseSensitive, ioHits, out);
            }
        }
    }

    virtual ToolExecResult Execute(const ToolCallSpec& call, const ToolContext& ctx) {
        ToolExecResult res;
        res.callId = call.id;
        res.toolName = GetName();
        DWORD t0 = GetTickCount();

        JsonValue args;
        if (!ParseArgsObject(call, args, res)) return res;

        std::string query = args.GetStr("query", "");
        if (query.empty()) {
            res.isError = true;
            res.outputUtf8 = "Error: 'query' parameter must not be empty.";
            return res;
        }
        std::string target = FsResolvePath(ctx.workspaceRootUtf8, args.GetStr("path", "."));
        std::string filePat = args.GetStr("file_pattern", "");
        bool caseSensitive = args.GetBool("case_sensitive", false);

        int hits = 0;
        std::string matchesOut;
        if (FsFileExists(target)) {
            SearchSingleFile(ctx.workspaceRootUtf8, target, query, caseSensitive, hits, matchesOut);
        } else if (FsDirExists(target)) {
            SearchDirRecurse(ctx.workspaceRootUtf8, target, query, filePat, caseSensitive, ctx.cancelToken, hits, matchesOut);
        } else {
            res.isError = true;
            res.outputUtf8 = "Error: Path does not exist: " + target;
            return res;
        }

        if (hits == 0) {
            res.outputUtf8 = "No matches found for '" + query + "'.";
        } else {
            res.outputUtf8 = StrFormat("Found %d match(es) for '%s'%s:\n%s",
                                       hits, query.c_str(),
                                       hits >= 120 ? " (capped at 120)" : "",
                                       matchesOut.c_str());
        }
        res.uiSummaryUtf8 = StrFormat("Grep '%s' -> %d match(es)", query.c_str(), hits);
        res.elapsedMs = GetTickCount() - t0;
        return res;
    }
};

/* =========================================================================
 * 7. run_command
 * ========================================================================= */
class RunCommandTool : public ITool {
public:
    virtual const char* GetName() const { return "run_command"; }
    virtual const char* GetDescription() const {
        return "Execute a Windows CMD command (cmd.exe /c ...) in the workspace, capturing stdout, stderr, and exit code.";
    }
    virtual bool IsReadOnly() const { return false; }

    virtual std::string GetParametersJsonSchema() const {
        return "{"
            "\"type\":\"object\","
            "\"properties\":{"
                "\"command\":{\"type\":\"string\",\"description\":\"Command line to execute in cmd.exe.\"},"
                "\"cwd\":{\"type\":\"string\",\"description\":\"Optional working directory relative to workspace.\"},"
                "\"timeout_sec\":{\"type\":\"integer\",\"description\":\"Optional timeout in seconds (default 60).\"}"
            "},"
            "\"required\":[\"command\"]"
        "}";
    }

    virtual std::string BuildPreview(const std::string& argsJson, const ToolContext& ctx) const {
        JsonValue args;
        if (!JsonParse(argsJson, args)) return "";
        std::string cmd = args.GetStr("command", "");
        std::string cwd = FsResolvePath(ctx.workspaceRootUtf8, args.GetStr("cwd", "."));
        return StrFormat("Command : %s\nWorkDir : %s", cmd.c_str(), cwd.c_str());
    }

    virtual ToolExecResult Execute(const ToolCallSpec& call, const ToolContext& ctx) {
        ToolExecResult res;
        res.callId = call.id;
        res.toolName = GetName();

        JsonValue args;
        if (!ParseArgsObject(call, args, res)) return res;

        std::string cmd = args.GetStr("command", "");
        if (cmd.empty()) {
            res.isError = true;
            res.outputUtf8 = "Error: 'command' parameter is required.";
            return res;
        }
        std::string cwd = FsResolvePath(ctx.workspaceRootUtf8, args.GetStr("cwd", "."));
        int timeoutSec = args.GetInt("timeout_sec", ctx.commandTimeoutSec);
        if (timeoutSec <= 0) timeoutSec = 60;
        if (timeoutSec > 600) timeoutSec = 600;

        CmdRunResult cr = CmdRunner::Run(cmd, cwd, timeoutSec, ctx.cancelToken, ctx.observer, call.id.c_str());
        res.elapsedMs = cr.elapsedMs;

        if (!cr.launched) {
            res.isError = true;
            res.outputUtf8 = "Error launching command: " + cr.errorMsg;
            res.uiSummaryUtf8 = cr.errorMsg;
            return res;
        }
        if (cr.cancelled) {
            res.isError = true;
            res.outputUtf8 = "Command cancelled by user.\nPartial output:\n" + cr.outputUtf8;
            res.uiSummaryUtf8 = "Command cancelled";
            return res;
        }
        if (cr.timedOut) {
            res.isError = true;
            res.outputUtf8 = StrFormat("Command timed out after %d seconds and was terminated.\nOutput before timeout:\n%s",
                                       timeoutSec, cr.outputUtf8.c_str());
            res.uiSummaryUtf8 = StrFormat("Timed out after %ds", timeoutSec);
            return res;
        }

        res.isError = (cr.exitCode != 0);
        res.outputUtf8 = StrFormat("Exit code: %lu (elapsed %lu ms)\n%s",
                                   cr.exitCode, cr.elapsedMs,
                                   cr.outputUtf8.empty() ? "(no output)" : cr.outputUtf8.c_str());
        res.uiSummaryUtf8 = StrFormat("Exit code %lu (%lu ms)", cr.exitCode, cr.elapsedMs);
        return res;
    }
};

/* =========================================================================
 * 8. todo_write
 * ========================================================================= */
class TodoWriteTool : public ITool {
public:
    virtual const char* GetName() const { return "todo_write"; }
    virtual const char* GetDescription() const {
        return "Create or update the structured task checklist to track multi-step work progress. Always send the full list of todo items.";
    }
    virtual bool IsReadOnly() const { return true; /* Safe state tracking tool; no approval prompt needed */ }

    virtual std::string GetParametersJsonSchema() const {
        return "{"
            "\"type\":\"object\","
            "\"properties\":{"
                "\"todos\":{"
                    "\"type\":\"array\","
                    "\"items\":{"
                        "\"type\":\"object\","
                        "\"properties\":{"
                            "\"id\":{\"type\":\"string\"},"
                            "\"title\":{\"type\":\"string\"},"
                            "\"status\":{\"type\":\"string\",\"enum\":[\"pending\",\"in_progress\",\"completed\"]}"
                        "},"
                        "\"required\":[\"title\",\"status\"]"
                    "}"
                "}"
            "},"
            "\"required\":[\"todos\"]"
        "}";
    }

    virtual ToolExecResult Execute(const ToolCallSpec& call, const ToolContext& ctx) {
        ToolExecResult res;
        res.callId = call.id;
        res.toolName = GetName();
        DWORD t0 = GetTickCount();

        JsonValue args;
        if (!ParseArgsObject(call, args, res)) return res;

        const JsonValue& arr = args.Get("todos");
        if (!arr.IsArray()) {
            res.isError = true;
            res.outputUtf8 = "Error: 'todos' must be an array.";
            return res;
        }

        std::vector<TodoItem> items;
        int doneCount = 0;
        size_t i;
        for (i = 0; i < arr.Size(); ++i) {
            const JsonValue& el = arr.At(i);
            TodoItem item;
            item.id = el.GetStr("id", IntToStr((int)(i + 1)));
            item.title = el.GetStr("title", "");
            std::string st = StrToLower(el.GetStr("status", "pending"));
            if (st == "completed" || st == "done") {
                item.status = TODO_COMPLETED;
                ++doneCount;
            } else if (st == "in_progress" || st == "working") {
                item.status = TODO_IN_PROGRESS;
            } else {
                item.status = TODO_PENDING;
            }
            items.push_back(item);
        }

        if (ctx.todoList) {
            *ctx.todoList = items;
        }
        if (ctx.observer) {
            ctx.observer->OnTodoUpdated(items);
        }

        res.outputUtf8 = StrFormat("Updated todo list (%d/%u completed).", doneCount, (unsigned int)items.size());
        res.uiSummaryUtf8 = res.outputUtf8;
        res.elapsedMs = GetTickCount() - t0;
        return res;
    }
};

/* =========================================================================
 * ToolRegistry
 * ========================================================================= */
ToolRegistry::ToolRegistry() {}

ToolRegistry::~ToolRegistry() {
    size_t i;
    for (i = 0; i < tools_.size(); ++i) {
        delete tools_[i];
    }
    tools_.clear();
}

void ToolRegistry::RegisterTool(ITool* ownedTool) {
    if (ownedTool) tools_.push_back(ownedTool);
}

void ToolRegistry::RegisterBuiltinTools() {
    RegisterTool(new ReadFileTool());
    RegisterTool(new WriteFileTool());
    RegisterTool(new EditFileTool());
    RegisterTool(new ListDirTool());
    RegisterTool(new GlobFilesTool());
    RegisterTool(new GrepSearchTool());
    RegisterTool(new RunCommandTool());
    RegisterTool(new TodoWriteTool());
}

ITool* ToolRegistry::FindTool(const std::string& name) const {
    size_t i;
    for (i = 0; i < tools_.size(); ++i) {
        if (name == tools_[i]->GetName()) return tools_[i];
    }
    return NULL;
}

std::vector<ITool*> ToolRegistry::GetToolsForMode(PermissionMode mode) const {
    std::vector<ITool*> out;
    size_t i;
    for (i = 0; i < tools_.size(); ++i) {
        if (mode == PERM_READ_ONLY && !tools_[i]->IsReadOnly()) {
            continue;
        }
        out.push_back(tools_[i]);
    }
    return out;
}

} /* namespace agent */
