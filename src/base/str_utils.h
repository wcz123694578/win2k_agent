#ifndef AGENT_STR_UTILS_H
#define AGENT_STR_UTILS_H

#include "agent/vc6_compat.h"
#include <string>
#include <vector>

/* Prevent Win32 shlwapi.h macro '#define StrTrim StrTrimA' from mangling agent::StrTrim */
#ifdef StrTrim
#undef StrTrim
#endif

namespace agent {

/* VC6 std::string lacks .clear() and .push_back()! Always use these helpers. */
inline void StrClear(std::string& s) {
    s.erase();
}

inline void StrPush(std::string& s, char c) {
    s.append(1, c);
}

/* Deep copy std::string to detach VC6 reference-counted COW buffer across threads */
inline std::string StrDeepCopy(const std::string& s) {
    if (s.empty()) return std::string();
    return std::string(s.data(), s.size());
}

std::string StrTrim(const std::string& s);
std::string StrTrimLeft(const std::string& s);
std::string StrTrimRight(const std::string& s);
std::string StrToLower(const std::string& s);
bool StrStartsWith(const std::string& s, const std::string& prefix);
bool StrEndsWith(const std::string& s, const std::string& suffix);
bool StrStartsWithIgnoreCase(const std::string& s, const std::string& prefix);
bool StrEndsWithIgnoreCase(const std::string& s, const std::string& suffix);
bool StrContainsIgnoreCase(const std::string& haystack, const std::string& needle);
std::string StrReplaceAll(const std::string& s, const std::string& from, const std::string& to);
void StrSplit(const std::string& s, char delim, std::vector<std::string>& outParts);
void StrSplitLines(const std::string& s, std::vector<std::string>& outLines);
std::string IntToStr(int v);
std::string Int64ToStr(ag_int64 v);
std::string Uint64ToStr(ag_uint64 v);
std::string StrFormat(const char* fmt, ...);

/* Truncate UTF-8 string to at most maxBytes without splitting multi-byte codepoints */
std::string StrTruncateUtf8(const std::string& s, size_t maxBytes);

} /* namespace agent */

#endif /* AGENT_STR_UTILS_H */
