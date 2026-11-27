#include "base/fs_utils.h"
#include "base/encoding.h"
#include "base/str_utils.h"

namespace agent {

std::string FsNormalizeSeparators(const std::string& p) {
    std::string out = p;
    size_t i;
    for (i = 0; i < out.size(); ++i) {
        if (out[i] == '/') out[i] = '\\';
    }
    return out;
}

bool FsFileExists(const std::string& utf8Path) {
    std::wstring w = Utf8ToWide(FsNormalizeSeparators(utf8Path));
    if (w.empty()) return false;
    DWORD attr = GetFileAttributesW(w.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES) && ((attr & FILE_ATTRIBUTE_DIRECTORY) == 0);
}

bool FsDirExists(const std::string& utf8Path) {
    std::wstring w = Utf8ToWide(FsNormalizeSeparators(utf8Path));
    if (w.empty()) return false;
    DWORD attr = GetFileAttributesW(w.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES) && ((attr & FILE_ATTRIBUTE_DIRECTORY) != 0);
}

bool FsReadFileBytes(const std::string& utf8Path, std::string& outBytes, std::string* outErr, size_t maxBytes) {
    StrClear(outBytes);
    std::wstring w = Utf8ToWide(FsNormalizeSeparators(utf8Path));
    HANDLE hFile = CreateFileW(w.c_str(), GENERIC_READ,
                               FILE_SHARE_READ | FILE_SHARE_WRITE,
                               NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        if (outErr) *outErr = StrFormat("Cannot open file '%s' (Win32 error %lu)", utf8Path.c_str(), GetLastError());
        return false;
    }
    DWORD highSize = 0;
    DWORD lowSize = GetFileSize(hFile, &highSize);
    if (lowSize == INVALID_FILE_SIZE && GetLastError() != NO_ERROR) {
        CloseHandle(hFile);
        if (outErr) *outErr = StrFormat("GetFileSize failed for '%s'", utf8Path.c_str());
        return false;
    }
    ag_uint64 total64 = ((ag_uint64)highSize << 32) | (ag_uint64)lowSize;
    if (total64 > (ag_uint64)maxBytes) {
        CloseHandle(hFile);
        if (outErr) *outErr = StrFormat("File '%s' is too large (" AG_FMT_U64 " bytes, limit %u bytes)",
                                        utf8Path.c_str(), total64, (unsigned int)maxBytes);
        return false;
    }
    size_t total = (size_t)total64;
    if (total == 0) {
        CloseHandle(hFile);
        return true;
    }
    std::vector<char> buf(total, 0);
    size_t readTotal = 0;
    while (readTotal < total) {
        DWORD chunk = (DWORD)ag_min<size_t>(total - readTotal, 65536);
        DWORD got = 0;
        if (!ReadFile(hFile, &buf[readTotal], chunk, &got, NULL)) {
            CloseHandle(hFile);
            if (outErr) *outErr = StrFormat("ReadFile failed for '%s'", utf8Path.c_str());
            return false;
        }
        if (got == 0) break;
        readTotal += (size_t)got;
    }
    CloseHandle(hFile);
    outBytes.assign(&buf[0], readTotal);
    return true;
}

bool FsReadTextFileUtf8(const std::string& utf8Path, std::string& outUtf8, bool* outIsBinary, bool* outUsedCrlf, std::string* outErr) {
    std::string raw;
    if (outIsBinary) *outIsBinary = false;
    if (outUsedCrlf) *outUsedCrlf = true;
    if (!FsReadFileBytes(utf8Path, raw, outErr, 8 * 1024 * 1024)) {
        return false;
    }
    if (raw.empty()) {
        StrClear(outUtf8);
        return true;
    }
    /* Check UTF-16LE BOM before binary NUL scan */
    bool isUtf16Le = (raw.size() >= 2 &&
                      (unsigned char)raw[0] == 0xFF &&
                      (unsigned char)raw[1] == 0xFE);
    if (!isUtf16Le) {
        size_t checkLen = ag_min<size_t>(raw.size(), 8192);
        size_t i;
        for (i = 0; i < checkLen; ++i) {
            if (raw[i] == '\0') {
                if (outIsBinary) *outIsBinary = true;
                StrClear(outUtf8);
                return true;
            }
        }
    }
    outUtf8 = SmartBytesToUtf8(raw.data(), raw.size(), false);
    if (outUsedCrlf) {
        *outUsedCrlf = (outUtf8.find("\r\n") != std::string::npos);
    }
    return true;
}

std::string FsGetParentDir(const std::string& utf8Path) {
    std::string norm = FsNormalizeSeparators(utf8Path);
    while (norm.size() > 3 && norm[norm.size() - 1] == '\\') {
        norm.erase(norm.size() - 1);
    }
    size_t slash = norm.find_last_of('\\');
    if (slash == std::string::npos) return "";
    if (slash == 2 && norm.size() >= 2 && norm[1] == ':') {
        return norm.substr(0, 3);
    }
    return norm.substr(0, slash);
}

std::string FsGetFileName(const std::string& utf8Path) {
    std::string norm = FsNormalizeSeparators(utf8Path);
    size_t slash = norm.find_last_of('\\');
    if (slash == std::string::npos) return norm;
    return norm.substr(slash + 1);
}

bool FsEnsureDir(const std::string& utf8Dir) {
    if (utf8Dir.empty()) return true;
    std::string norm = FsNormalizeSeparators(utf8Dir);
    if (FsDirExists(norm)) return true;
    if (norm.size() == 2 && norm[1] == ':') return true;
    if (norm.size() == 3 && norm[1] == ':' && norm[2] == '\\') return true;

    std::string parent = FsGetParentDir(norm);
    if (!parent.empty() && parent != norm) {
        if (!FsEnsureDir(parent)) return false;
    }
    std::wstring w = Utf8ToWide(norm);
    if (CreateDirectoryW(w.c_str(), NULL)) return true;
    DWORD err = GetLastError();
    return err == ERROR_ALREADY_EXISTS || FsDirExists(norm);
}

bool FsEnsureParentDirs(const std::string& utf8FilePath) {
    std::string parent = FsGetParentDir(utf8FilePath);
    if (parent.empty()) return true;
    return FsEnsureDir(parent);
}

bool FsWriteFileBytes(const std::string& utf8Path, const char* data, size_t len, std::string* outErr) {
    std::string norm = FsNormalizeSeparators(utf8Path);
    if (!FsEnsureParentDirs(norm)) {
        if (outErr) *outErr = StrFormat("Failed to create parent directories for '%s'", utf8Path.c_str());
        return false;
    }
    std::wstring w = Utf8ToWide(norm);
    HANDLE hFile = CreateFileW(w.c_str(), GENERIC_WRITE, 0, NULL,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        if (outErr) *outErr = StrFormat("Cannot open file '%s' for writing (Win32 error %lu)", utf8Path.c_str(), GetLastError());
        return false;
    }
    size_t writtenTotal = 0;
    while (writtenTotal < len) {
        DWORD chunk = (DWORD)ag_min<size_t>(len - writtenTotal, 65536);
        DWORD wrote = 0;
        if (!WriteFile(hFile, data + writtenTotal, chunk, &wrote, NULL)) {
            CloseHandle(hFile);
            if (outErr) *outErr = StrFormat("WriteFile failed for '%s'", utf8Path.c_str());
            return false;
        }
        writtenTotal += (size_t)wrote;
    }
    CloseHandle(hFile);
    return true;
}

bool FsListDir(const std::string& utf8Dir, std::vector<FsDirEntry>& outEntries, std::string* outErr) {
    outEntries.clear();
    std::string norm = FsNormalizeSeparators(utf8Dir);
    if (!norm.empty() && norm[norm.size() - 1] != '\\') {
        StrPush(norm, '\\');
    }
    std::wstring pattern = Utf8ToWide(norm + "*");
    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW(pattern.c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) {
        if (outErr) *outErr = StrFormat("Cannot list directory '%s' (Win32 error %lu)", utf8Dir.c_str(), GetLastError());
        return false;
    }
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) {
            continue;
        }
        FsDirEntry entry;
        entry.name = WideToUtf8(fd.cFileName);
        entry.isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        entry.sizeBytes = ((ag_uint64)fd.nFileSizeHigh << 32) | (ag_uint64)fd.nFileSizeLow;
        entry.lastWriteTime = fd.ftLastWriteTime;
        outEntries.push_back(entry);
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);
    return true;
}

std::string FsGetCurrentDirUtf8() {
    wchar_t buf[MAX_PATH * 4];
    DWORD len = GetCurrentDirectoryW(MAX_PATH * 4, buf);
    if (len == 0) return ".";
    return WideToUtf8(std::wstring(buf, (size_t)len));
}

bool FsSetCurrentDirUtf8(const std::string& utf8Dir) {
    std::wstring w = Utf8ToWide(FsNormalizeSeparators(utf8Dir));
    return SetCurrentDirectoryW(w.c_str()) != FALSE;
}

std::string FsGetExeDirUtf8() {
    wchar_t buf[MAX_PATH * 4];
    DWORD len = GetModuleFileNameW(NULL, buf, MAX_PATH * 4);
    if (len == 0) return FsGetCurrentDirUtf8();
    std::string full = WideToUtf8(std::wstring(buf, (size_t)len));
    return FsGetParentDir(full);
}

std::string FsResolvePath(const std::string& baseDirUtf8, const std::string& targetUtf8) {
    std::string normTarget = FsNormalizeSeparators(StrTrim(targetUtf8));
    std::string combined;
    if (normTarget.empty()) {
        combined = FsNormalizeSeparators(baseDirUtf8);
    } else if ((normTarget.size() >= 2 && normTarget[1] == ':') ||
               (normTarget.size() >= 2 && normTarget[0] == '\\' && normTarget[1] == '\\')) {
        combined = normTarget;
    } else {
        std::string b = FsNormalizeSeparators(baseDirUtf8);
        if (!b.empty() && b[b.size() - 1] != '\\') StrPush(b, '\\');
        combined = b + normTarget;
    }
    std::wstring wCombined = Utf8ToWide(combined);
    wchar_t fullBuf[MAX_PATH * 4];
    wchar_t* filePart = NULL;
    DWORD n = GetFullPathNameW(wCombined.c_str(), MAX_PATH * 4, fullBuf, &filePart);
    if (n > 0 && n < MAX_PATH * 4) {
        std::string res = WideToUtf8(std::wstring(fullBuf, (size_t)n));
        while (res.size() > 3 && res[res.size() - 1] == '\\') {
            res.erase(res.size() - 1);
        }
        return res;
    }
    return combined;
}

bool FsIsSubPath(const std::string& rootDirUtf8, const std::string& candidateUtf8) {
    std::string root = StrToLower(FsResolvePath(".", rootDirUtf8));
    std::string cand = StrToLower(FsResolvePath(rootDirUtf8, candidateUtf8));
    if (cand == root) return true;
    if (!root.empty() && root[root.size() - 1] != '\\') {
        StrPush(root, '\\');
    }
    return StrStartsWith(cand, root);
}

static char FoldCase(char c, bool caseSensitive) {
    if (!caseSensitive && c >= 'A' && c <= 'Z') {
        return (char)(c - 'A' + 'a');
    }
    return c;
}

bool FsWildcardMatch(const char* pat, const char* str, bool caseSensitive) {
    const char* s = str;
    const char* p = pat;
    const char* starIdx = NULL;
    const char* matchIdx = NULL;
    while (*s) {
        if (*p == '?' || FoldCase(*p, caseSensitive) == FoldCase(*s, caseSensitive)) {
            ++p;
            ++s;
        } else if (*p == '*') {
            starIdx = p++;
            matchIdx = s;
        } else if (starIdx) {
            p = starIdx + 1;
            s = ++matchIdx;
        } else {
            return false;
        }
    }
    while (*p == '*') ++p;
    return *p == '\0';
}

} /* namespace agent */
