/* Freestanding Clang adapter for the selected musl math functions.
   The bit-access macros follow musl/src/internal/libm.h in Zig's libc tree.
   See musl/COPYRIGHT in the same tree. */
#ifndef XODI_LIBM_H
#define XODI_LIBM_H
#include <stdint.h>
#include <float.h>
typedef double double_t;
extern double exp(double), sqrt(double), log(double), log1p(double);
extern double pow(double, double), ldexp(double, int), frexp(double, int *);
#define fabs(x) __builtin_fabs(x)
#define isnan(x) __builtin_isnan(x)
#define FORCE_EVAL(x)                    \
    do {                                 \
        volatile __typeof__(x) y_ = (x); \
        (void)y_;                        \
    } while (0)
#define asuint64(f)  \
    ((union {        \
        double _f;   \
        uint64_t _i; \
    }){f})           \
        ._i
#define asdouble(i)  \
    ((union {        \
        uint64_t _i; \
        double _f;   \
    }){i})           \
        ._f
#define GET_HIGH_WORD(hi, d)      \
    do {                          \
        (hi) = asuint64(d) >> 32; \
    } while (0)
#define SET_LOW_WORD(d, lo)                                                     \
    do {                                                                        \
        (d) = asdouble((asuint64(d) & 0xffffffff00000000ULL) | (uint32_t)(lo)); \
    } while (0)
#endif
