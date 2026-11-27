#ifndef AGENT_ENCODING_H
#define AGENT_ENCODING_H

#include "agent/vc6_compat.h"
#include <string>

#ifndef CP_UTF8
#define CP_UTF8 65001
#endif

namespace agent {

bool IsValidUtf8(const char* data, size_t len);
std::wstring Utf8ToWide(const std::string& utf8);
std::string WideToUtf8(const std::wstring& wide);
std::string Utf8ToAcp(const std::string& utf8);
std::string AcpToUtf8(const std::string& acp);
std::string OemToUtf8(const std::string& oem);

/*
 * Smart decoder for child process output (cmd.exe) or local text files on Win2000:
 * Strips UTF-8 BOM if present, keeps valid UTF-8, or converts OEM/ACP (e.g. GBK CP936) to UTF-8.
 */
std::string SmartBytesToUtf8(const char* data, size_t len, bool preferOem = false);

/* Encode single Unicode codepoint (0..0x10FFFF) to UTF-8 and append to out */
void AppendCodepointUtf8(std::string& out, ag_uint32 cp);

} /* namespace agent */

#endif /* AGENT_ENCODING_H */
