#ifndef AGENT_VC6_COMPAT_H
#define AGENT_VC6_COMPAT_H

#ifdef _MSC_VER
#pragma warning(disable: 4786) /* identifier truncated to 255 chars in debug info */
#pragma warning(disable: 4503) /* decorated name length exceeded */
#if (_MSC_VER >= 1400)
#pragma warning(disable: 4996) /* deprecated CRT functions on newer MSVC */
#endif
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#endif

#ifndef WINVER
#define WINVER 0x0500
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0500
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#ifndef __AFXWIN_H__
#include <winsock2.h>
#include <windows.h>
#endif
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Fixed-width integer types compatible with VC6 (_MSC_VER == 1200) and modern MSVC */
#if defined(_MSC_VER) && (_MSC_VER < 1600)
typedef signed char        ag_int8;
typedef unsigned char      ag_uint8;
typedef signed short       ag_int16;
typedef unsigned short     ag_uint16;
typedef signed int         ag_int32;
typedef unsigned int       ag_uint32;
typedef __int64            ag_int64;
typedef unsigned __int64   ag_uint64;
#else
#include <stdint.h>
typedef int8_t             ag_int8;
typedef uint8_t            ag_uint8;
typedef int16_t            ag_int16;
typedef uint16_t           ag_uint16;
typedef int32_t            ag_int32;
typedef uint32_t           ag_uint32;
typedef int64_t            ag_int64;
typedef uint64_t           ag_uint64;
#endif

#ifdef _MSC_VER
#define AG_FMT_I64 "%I64d"
#define AG_FMT_U64 "%I64u"
#define AG_I64_C(x) (x ## i64)
#define AG_U64_C(x) (x ## ui64)
#else
#define AG_FMT_I64 "%lld"
#define AG_FMT_U64 "%llu"
#define AG_I64_C(x) (x ## LL)
#define AG_U64_C(x) (x ## ULL)
#endif

#ifdef __cplusplus

template <typename T>
inline T ag_min(T a, T b) { return (a < b) ? a : b; }

template <typename T>
inline T ag_max(T a, T b) { return (a > b) ? a : b; }

/* Safe snprintf wrapper for VC6 where _vsnprintf does not guarantee NUL termination */
inline int ag_vsnprintf(char* buf, size_t size, const char* fmt, va_list ap) {
    int n;
    if (!buf || size == 0) return -1;
#ifdef _MSC_VER
    n = _vsnprintf(buf, size - 1, fmt, ap);
#else
    n = vsnprintf(buf, size, fmt, ap);
#endif
    buf[size - 1] = '\0';
    return n;
}

inline int ag_snprintf(char* buf, size_t size, const char* fmt, ...) {
    int n;
    va_list ap;
    va_start(ap, fmt);
    n = ag_vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return n;
}

/* Parse 64-bit integer cleanly on Win2000 MSVCRT / VC6 */
inline ag_int64 ag_atoi64(const char* s) {
    if (!s) return 0;
#ifdef _MSC_VER
    return _atoi64(s);
#else
    return atoll(s);
#endif
}

/* Non-copyable base class (C++98) */
class AgNonCopyable {
protected:
    AgNonCopyable() {}
    ~AgNonCopyable() {}
private:
    AgNonCopyable(const AgNonCopyable&);
    AgNonCopyable& operator=(const AgNonCopyable&);
};

/* Win32 CRITICAL_SECTION wrapper (Win2000 native) */
class AgMutex : private AgNonCopyable {
public:
    AgMutex() { InitializeCriticalSection(&cs_); }
    ~AgMutex() { DeleteCriticalSection(&cs_); }
    void Lock() { EnterCriticalSection(&cs_); }
    void Unlock() { LeaveCriticalSection(&cs_); }
private:
    CRITICAL_SECTION cs_;
};

class AgScopedLock : private AgNonCopyable {
public:
    explicit AgScopedLock(AgMutex& m) : m_(m) { m_.Lock(); }
    ~AgScopedLock() { m_.Unlock(); }
private:
    AgMutex& m_;
};

/* VC6 1998 SDK Interlocked helpers (VC6 winbase.h takes LPLONG, not volatile LONG*, and PVOID* for CompareExchange) */
inline void ag_atomic_set(volatile LONG* target, LONG value) {
    InterlockedExchange((LPLONG)target, value);
}

inline LONG ag_atomic_get(const volatile LONG* target) {
    return InterlockedExchangeAdd((LPLONG)target, 0);
}

/* Thread-safe cancellation token backed by Win32 Event + Interlocked flag */
class AgCancelToken : private AgNonCopyable {
public:
    AgCancelToken() : cancelled_(0) {
        event_ = CreateEventA(NULL, TRUE, FALSE, NULL);
    }
    ~AgCancelToken() {
        if (event_) CloseHandle(event_);
    }
    void Cancel() {
        ag_atomic_set(&cancelled_, 1);
        if (event_) SetEvent(event_);
    }
    void Reset() {
        ag_atomic_set(&cancelled_, 0);
        if (event_) ResetEvent(event_);
    }
    bool IsCancelled() const {
        return ag_atomic_get(&cancelled_) != 0;
    }
    HANDLE GetEventHandle() const { return event_; }
private:
    volatile LONG cancelled_;
    HANDLE event_;
};

#endif /* __cplusplus */

#endif /* AGENT_VC6_COMPAT_H */
