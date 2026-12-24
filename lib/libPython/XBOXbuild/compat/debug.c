/* The Win32 headers use extern inline for these helpers. At -O0 Clang
 * can emit real calls, but MSVCR71 does not provide the MinGW symbols. */
#define __CRT__NO_INLINE
#include <math.h>
#include <stddef.h>

int __fpclassify(double x)
{
    return __builtin_fpclassify(FP_NAN, FP_INFINITE, FP_NORMAL, FP_SUBNORMAL, FP_ZERO, x);
}

int __fpclassifyf(float x)
{
    return __builtin_fpclassify(FP_NAN, FP_INFINITE, FP_NORMAL, FP_SUBNORMAL, FP_ZERO, x);
}

int __isnan(double x) { return __builtin_isnan(x); }
int __isnanf(float x) { return __builtin_isnan(x); }
int __signbit(double x) { return __builtin_signbit(x); }
double copysign(double x, double y) { return __builtin_copysign(x, y); }

wchar_t *wmemchr(const wchar_t *s, wchar_t c, size_t n)
{
    for (size_t i = 0; i < n; ++i)
        if (s[i] == c)
            return (wchar_t *)(s + i);
    return NULL;
}

void *__stdcall RtlSecureZeroMemory(void *ptr, size_t n)
{
    volatile unsigned char *out = ptr;
    while (n--)
        *out++ = 0;
    return ptr;
}
