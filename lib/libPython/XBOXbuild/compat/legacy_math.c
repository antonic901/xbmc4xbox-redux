/* Double-precision C99 operations using the VC7.1 x86 CRT and IEEE binary64. */
#include "libm.h"

_Static_assert(sizeof(double) == 8 && DBL_MANT_DIG == 53 && DBL_MAX_EXP == 1024,
               "requires IEEE binary64");

#define SIGN_BIT (UINT64_C(1) << 63)

/* Select the non-NaN argument. Equal numbers differ in bits only for the
   two signed zeros, where the minimum is -0 and the maximum is +0. */
double fmin(double x, double y)
{
    if (x == y)
        return asdouble(asuint64(x) | asuint64(y));
    return x < y || isnan(y) ? x : y;
}

double fmax(double x, double y)
{
    if (x == y)
        return asdouble(asuint64(x) & asuint64(y));
    return x > y || isnan(y) ? x : y;
}

/* FYL2X computes 1 * log2(x) directly, including exact powers of two. */
double log2(double x)
{
    double result;
    __asm__("fyl2x" : "=t"(result) : "0"(x), "u"(1.0) : "st(1)");
    return result;
}

/* Xodi can run with 24-bit x87 arithmetic. Use binary64 precision for
   musl's software FMA and round the result before restoring the host mode. */
extern unsigned short _Py_get_387controlword(void);
extern void _Py_set_387controlword(unsigned short);
extern double musl_fma(double, double, double);
double fma(double x, double y, double z)
{
    unsigned short saved = _Py_get_387controlword();
    unsigned short precision = (saved & ~0x0300) | 0x0200;
    if (saved != precision)
        _Py_set_387controlword(precision);
    volatile double result = musl_fma(x, y, z);
    /* With a zero addend musl uses plain multiplication. On x87 a tiny
       product can round twice, first in the register and again on store.
       Shift it into [DBL_MIN, 2*DBL_MIN] with the same spacing, round once
       there, then subtract exactly and preserve the sign of underflow. */
    if (z == 0 && x != 0 && y != 0 && fabs(result) <= DBL_MIN) {
        double shifted = musl_fma(-fabs(x), fabs(y), 2 * DBL_MIN);
        double magnitude = 2 * DBL_MIN - shifted;
        result = __builtin_copysign(magnitude, x * y);
    }
    if (saved != precision)
        _Py_set_387controlword(saved);
    return result;
}

/* Avoid cancellation in musl's x < 2 expression for large negative x. */
extern double musl_acosh(double);
double acosh(double x)
{
    return x < 1.0 ? sqrt(-1.0) : musl_acosh(x);
}

/* Clear fractional bits. For round, increment the magnitude by one integer
   unit if the highest discarded bit is set, including exact halfway cases. */
static double integer_part(double x, int nearest)
{
    uint64_t bits = asuint64(x);
    int e = (int)((bits >> 52) & 2047) - 1023;
    if (e >= 52)
        return x;
    if (e < 0) {
        uint64_t one = (nearest && e == -1) ? UINT64_C(0x3ff0000000000000) : 0;
        return asdouble((bits & SIGN_BIT) | one);
    }
    uint64_t unit = UINT64_C(1) << (52 - e);
    if (nearest && (bits & (unit >> 1)))
        bits += unit;
    return asdouble(bits & ~(unit - 1));
}

double round(double x)
{
    return integer_part(x, 1);
}
double trunc(double x)
{
    return integer_part(x, 0);
}

/* Use a rounded binary64 sum and compensate the part lost to rounding.
   This also preserves tiny inputs, including negative zero. */
double log1p(double x)
{
    if (x != x || x == __builtin_huge_val())
        return x;
    if (x <= -1.0)
        return log(1.0 + x);
    volatile double u = 1.0 + x;
    if (u == 1.0)
        return x;
    return log(u) + (x - (u - 1.0)) / u;
}

double exp2(double x)
{
    if (x == -__builtin_huge_val())
        return 0;
    return pow(2.0, x);
}

/* Reduce |x| to [0.5,4), refine the positive root, then restore its scale.
   The small-argument refinement avoids overflow and underflow. */
double cbrt(double x)
{
    if (!__builtin_isfinite(x) || x == 0.0)
        return x;
    int e;
    double m = frexp(fabs(x), &e);
    int r = e % 3;
    if (r < 0)
        r += 3;
    m *= 1 << r;
    double y = pow(m, 1.0 / 3.0);
    y += (m / (y * y) - y) / 3.0;
    return ldexp(x < 0 ? -y : y, (e - r) / 3);
}
