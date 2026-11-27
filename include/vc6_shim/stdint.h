#ifndef VC6_SHIM_STDINT_H
#define VC6_SHIM_STDINT_H

/*
 * Compatibility <stdint.h> for Microsoft Visual C++ 6.0 (_MSC_VER == 1200)
 * and older MSVC toolchains (< VS2010).
 * On VS2010+ (_MSC_VER >= 1600), do NOT add include/vc6_shim to INCLUDE,
 * or let it fall back cleanly.
 */
#if defined(_MSC_VER) && (_MSC_VER < 1600)

#if !defined(__cplusplus) && (_MSC_VER < 1800)
#ifndef inline
#define inline __inline
#endif
#endif

typedef signed char        int8_t;
typedef unsigned char      uint8_t;
typedef signed short       int16_t;
typedef unsigned short     uint16_t;
typedef signed int         int32_t;
typedef unsigned int       uint32_t;
typedef __int64            int64_t;
typedef unsigned __int64   uint64_t;

typedef int32_t            intptr_t;
typedef uint32_t           uintptr_t;

#ifndef INT8_MIN
#define INT8_MIN   (-127 - 1)
#define INT8_MAX   127
#define UINT8_MAX  0xFFU
#define INT16_MIN  (-32767 - 1)
#define INT16_MAX  32767
#define UINT16_MAX 0xFFFFU
#define INT32_MIN  (-2147483647 - 1)
#define INT32_MAX  2147483647
#define UINT32_MAX 0xFFFFFFFFU
#define INT64_MIN  (-9223372036854775807i64 - 1)
#define INT64_MAX  9223372036854775807i64
#define UINT64_MAX 0xFFFFFFFFFFFFFFFFui64
#endif

#else
/* Modern compilers shouldn't include vc6_shim, but just in case: */
#include <crtdefs.h>
#endif

#endif /* VC6_SHIM_STDINT_H */
