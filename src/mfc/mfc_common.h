#ifndef AGENT_MFC_COMMON_H
#define AGENT_MFC_COMMON_H

#ifdef _MSC_VER
#pragma warning(disable: 4786)
#pragma warning(disable: 4503)
#if (_MSC_VER >= 1400)
#pragma warning(disable: 4996)
#endif
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#endif

/* VC6 uses WINVER=0x0500 (Windows 2000); VS2012+ ATLMFC headers require WINVER>=0x0501 at compile time */
#if defined(_MSC_VER) && (_MSC_VER < 1600)
#ifndef WINVER
#define WINVER 0x0500
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0500
#endif
#ifndef _WIN32_IE
#define _WIN32_IE 0x0500
#endif
#else
#ifndef WINVER
#define WINVER 0x0501
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

/* MFC core headers MUST precede agent/vc6_compat.h */
#include <afxwin.h>
#include <afxext.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commdlg.h>

#ifndef IDC_HAND
#define IDC_HAND MAKEINTRESOURCE(32649)
#endif

#ifndef WM_MOUSEWHEEL
#define WM_MOUSEWHEEL 0x020A
#endif

/* VC6 MFC OnTimer takes UINT; Modern MFC takes UINT_PTR */
#if defined(_MSC_VER) && (_MSC_VER < 1300)
typedef UINT AgTimerId;
#else
typedef UINT_PTR AgTimerId;
#endif

#include "agent/vc6_compat.h"
#include "base/encoding.h"
#include "base/str_utils.h"
#include "mfc/resource.h"

namespace agent_mfc {

/* Read full UTF-8 text from any HWND on Windows 2000 (NT stores Unicode internally) */
inline std::string GetWndTextUtf8(HWND hWnd) {
    int len;
    std::wstring wbuf;
    if (!hWnd || !::IsWindow(hWnd)) return std::string();
    len = ::GetWindowTextLengthW(hWnd);
    if (len <= 0) return std::string();
    wbuf.resize((size_t)len + 1, L'\0');
    ::GetWindowTextW(hWnd, &wbuf[0], len + 1);
    wbuf.resize((size_t)wcslen(wbuf.c_str()));
    return agent::WideToUtf8(wbuf);
}

/* Set UTF-8 text on any HWND losslessly on Windows 2000 */
inline void SetWndTextUtf8(HWND hWnd, const std::string& utf8) {
    std::wstring w;
    if (!hWnd || !::IsWindow(hWnd)) return;
    w = agent::Utf8ToWide(utf8);
    ::SetWindowTextW(hWnd, w.c_str());
}

/* Append UTF-8 menu item via Win2000 AppendMenuW without relying on source codepage L"" */
inline void AppendMenuUtf8(HMENU hMenu, UINT uFlags, AgTimerId uIDNewItem, const char* utf8Text) {
    if (!utf8Text) {
        ::AppendMenuW(hMenu, uFlags, uIDNewItem, NULL);
        return;
    }
    {
        std::wstring w = agent::Utf8ToWide(std::string(utf8Text));
        ::AppendMenuW(hMenu, uFlags, uIDNewItem, w.c_str());
    }
}

/* Copy UTF-8 string to Windows 2000 Clipboard as CF_UNICODETEXT */
inline bool CopyUtf8ToClipboard(HWND hOwner, const std::string& utf8) {
    std::wstring w;
    HGLOBAL hMem;
    wchar_t* dst;
    size_t bytes;
    if (!::OpenClipboard(hOwner)) return false;
    ::EmptyClipboard();
    w = agent::Utf8ToWide(utf8);
    bytes = (w.size() + 1) * sizeof(wchar_t);
    hMem = ::GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!hMem) {
        ::CloseClipboard();
        return false;
    }
    dst = (wchar_t*)::GlobalLock(hMem);
    if (dst) {
        memcpy(dst, w.c_str(), bytes);
        ::GlobalUnlock(hMem);
        ::SetClipboardData(CF_UNICODETEXT, hMem);
    } else {
        ::GlobalFree(hMem);
    }
    ::CloseClipboard();
    return true;
}

} /* namespace agent_mfc */

#endif /* AGENT_MFC_COMMON_H */
