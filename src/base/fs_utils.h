#ifndef AGENT_FS_UTILS_H
#define AGENT_FS_UTILS_H

#include "agent/vc6_compat.h"
#include <string>
#include <vector>

#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#endif
#ifndef INVALID_FILE_SIZE
#define INVALID_FILE_SIZE ((DWORD)0xFFFFFFFF)
#endif

namespace agent {

struct FsDirEntry {
    std::string name;       /* UTF-8 filename */
    bool isDir;
    ag_uint64 sizeBytes;
    FILETIME lastWriteTime;
    FsDirEntry() : isDir(false), sizeBytes(0) {
        lastWriteTime.dwLowDateTime = 0;
        lastWriteTime.dwHighDateTime = 0;
    }
};

bool FsFileExists(const std::string& utf8Path);
bool FsDirExists(const std::string& utf8Path);
bool FsReadFileBytes(const std::string& utf8Path, std::string& outBytes, std::string* outErr = NULL, size_t maxBytes = 16 * 1024 * 1024);
bool FsReadTextFileUtf8(const std::string& utf8Path, std::string& outUtf8, bool* outIsBinary, bool* outUsedCrlf, std::string* outErr = NULL);
bool FsWriteFileBytes(const std::string& utf8Path, const char* data, size_t len, std::string* outErr = NULL);
bool FsEnsureDir(const std::string& utf8Dir);
bool FsEnsureParentDirs(const std::string& utf8FilePath);
bool FsListDir(const std::string& utf8Dir, std::vector<FsDirEntry>& outEntries, std::string* outErr = NULL);

std::string FsGetCurrentDirUtf8();
bool FsSetCurrentDirUtf8(const std::string& utf8Dir);
std::string FsGetExeDirUtf8();
std::string FsResolvePath(const std::string& baseDirUtf8, const std::string& targetUtf8);
std::string FsNormalizeSeparators(const std::string& p);
bool FsIsSubPath(const std::string& rootDirUtf8, const std::string& candidateUtf8);
std::string FsGetParentDir(const std::string& utf8Path);
std::string FsGetFileName(const std::string& utf8Path);
bool FsWildcardMatch(const char* pattern, const char* str, bool caseSensitive = false);

} /* namespace agent */

#endif /* AGENT_FS_UTILS_H */
