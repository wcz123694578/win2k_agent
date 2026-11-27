#include "base/encoding.h"
#include "base/str_utils.h"
#include <vector>

namespace agent {

bool IsValidUtf8(const char* data, size_t len) {
    const unsigned char* bytes = (const unsigned char*)data;
    size_t i = 0;
    while (i < len) {
        unsigned char c = bytes[i];
        if (c < 0x80) {
            ++i;
        } else if ((c & 0xE0) == 0xC0) {
            if (i + 1 >= len) return false;
            unsigned char c1 = bytes[i + 1];
            if ((c1 & 0xC0) != 0x80) return false;
            ag_uint32 cp = ((ag_uint32)(c & 0x1F) << 6) | (ag_uint32)(c1 & 0x3F);
            if (cp < 0x80) return false; /* overlong */
            i += 2;
        } else if ((c & 0xF0) == 0xE0) {
            if (i + 2 >= len) return false;
            unsigned char c1 = bytes[i + 1];
            unsigned char c2 = bytes[i + 2];
            if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80) return false;
            ag_uint32 cp = ((ag_uint32)(c & 0x0F) << 12) |
                           ((ag_uint32)(c1 & 0x3F) << 6) |
                           (ag_uint32)(c2 & 0x3F);
            if (cp < 0x800) return false;
            if (cp >= 0xD800 && cp <= 0xDFFF) return false; /* UTF-16 surrogates invalid in UTF-8 */
            i += 3;
        } else if ((c & 0xF8) == 0xF0) {
            if (i + 3 >= len) return false;
            unsigned char c1 = bytes[i + 1];
            unsigned char c2 = bytes[i + 2];
            unsigned char c3 = bytes[i + 3];
            if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80 || (c3 & 0xC0) != 0x80) return false;
            ag_uint32 cp = ((ag_uint32)(c & 0x07) << 18) |
                           ((ag_uint32)(c1 & 0x3F) << 12) |
                           ((ag_uint32)(c2 & 0x3F) << 6) |
                           (ag_uint32)(c3 & 0x3F);
            if (cp < 0x10000 || cp > 0x10FFFF) return false;
            i += 4;
        } else {
            return false;
        }
    }
    return true;
}

static std::wstring MultiByteToWideHelper(UINT codePage, const char* data, size_t len) {
    int needed;
    if (!data || len == 0) return std::wstring();
    needed = MultiByteToWideChar(codePage, 0, data, (int)len, NULL, 0);
    if (needed <= 0) return std::wstring();
    std::vector<wchar_t> buf((size_t)needed, 0);
    MultiByteToWideChar(codePage, 0, data, (int)len, &buf[0], needed);
    return std::wstring(&buf[0], (size_t)needed);
}

static std::string WideToMultiByteHelper(UINT codePage, const wchar_t* data, size_t len) {
    int needed;
    if (!data || len == 0) return std::string();
    needed = WideCharToMultiByte(codePage, 0, data, (int)len, NULL, 0, NULL, NULL);
    if (needed <= 0) return std::string();
    std::vector<char> buf((size_t)needed, 0);
    WideCharToMultiByte(codePage, 0, data, (int)len, &buf[0], needed, NULL, NULL);
    return std::string(&buf[0], (size_t)needed);
}

std::wstring Utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) return std::wstring();
    if (IsValidUtf8(utf8.data(), utf8.size())) {
        return MultiByteToWideHelper(CP_UTF8, utf8.data(), utf8.size());
    }
    return MultiByteToWideHelper(CP_ACP, utf8.data(), utf8.size());
}

std::string WideToUtf8(const std::wstring& wide) {
    if (wide.empty()) return std::string();
    return WideToMultiByteHelper(CP_UTF8, wide.data(), wide.size());
}

std::string Utf8ToAcp(const std::string& utf8) {
    std::wstring w = Utf8ToWide(utf8);
    if (w.empty()) return std::string();
    return WideToMultiByteHelper(CP_ACP, w.data(), w.size());
}

std::string AcpToUtf8(const std::string& acp) {
    std::wstring w = MultiByteToWideHelper(CP_ACP, acp.data(), acp.size());
    if (w.empty()) return std::string();
    return WideToMultiByteHelper(CP_UTF8, w.data(), w.size());
}

std::string OemToUtf8(const std::string& oem) {
    std::wstring w = MultiByteToWideHelper(CP_OEMCP, oem.data(), oem.size());
    if (w.empty()) return std::string();
    return WideToMultiByteHelper(CP_UTF8, w.data(), w.size());
}

std::string SmartBytesToUtf8(const char* data, size_t len, bool preferOem) {
    if (!data || len == 0) return std::string();
    /* UTF-8 BOM */
    if (len >= 3 &&
        (unsigned char)data[0] == 0xEF &&
        (unsigned char)data[1] == 0xBB &&
        (unsigned char)data[2] == 0xBF) {
        return std::string(data + 3, len - 3);
    }
    /* UTF-16LE BOM */
    if (len >= 2 &&
        (unsigned char)data[0] == 0xFF &&
        (unsigned char)data[1] == 0xFE) {
        size_t wlen = (len - 2) / 2;
        if (wlen == 0) return std::string();
        return WideToMultiByteHelper(CP_UTF8, (const wchar_t*)(data + 2), wlen);
    }
    if (IsValidUtf8(data, len)) {
        return std::string(data, len);
    }
    UINT cp = preferOem ? CP_OEMCP : CP_ACP;
    std::wstring w = MultiByteToWideHelper(cp, data, len);
    if (w.empty() && preferOem) {
        w = MultiByteToWideHelper(CP_ACP, data, len);
    }
    return WideToMultiByteHelper(CP_UTF8, w.data(), w.size());
}

void AppendCodepointUtf8(std::string& out, ag_uint32 cp) {
    if (cp <= 0x7F) {
        StrPush(out, (char)cp);
    } else if (cp <= 0x7FF) {
        StrPush(out, (char)(0xC0 | ((cp >> 6) & 0x1F)));
        StrPush(out, (char)(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        StrPush(out, (char)(0xE0 | ((cp >> 12) & 0x0F)));
        StrPush(out, (char)(0x80 | ((cp >> 6) & 0x3F)));
        StrPush(out, (char)(0x80 | (cp & 0x3F)));
    } else if (cp <= 0x10FFFF) {
        StrPush(out, (char)(0xF0 | ((cp >> 18) & 0x07)));
        StrPush(out, (char)(0x80 | ((cp >> 12) & 0x3F)));
        StrPush(out, (char)(0x80 | ((cp >> 6) & 0x3F)));
        StrPush(out, (char)(0x80 | (cp & 0x3F)));
    } else {
        AppendCodepointUtf8(out, 0xFFFD);
    }
}

} /* namespace agent */
