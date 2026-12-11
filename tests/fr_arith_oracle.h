/* fr_arith_oracle.h - independent integer references for the 2.1.0
 * arithmetic (fr_mul, fr_div_sat, fr_rescale_sat, ...), shared by
 * tests/test_saturation.c and tests/fuzz_arith.cpp.
 *
 * Written from the contract in FR_math.h, not from FR_math.c: 64-bit
 * magnitudes with explicit rounding, so it also builds under -m32
 * (no __int128).
 */
#ifndef FR_ARITH_ORACLE_H
#define FR_ARITH_ORACLE_H
#include "FR_math.h"

#define I32MAX ((s64)0x7fffffff)
#define I32MIN (-(s64)0x7fffffff - 1)

/*---------------------------------------------------------------
 * Independent references (64-bit magnitudes, exact)
 */
static inline s64 sat(s64 v) { return v > I32MAX ? I32MAX : v < I32MIN ? I32MIN : v; }

/* low 32 bits as a signed value */
static inline s32 wrap(s64 v)
{
    u32 u = (u32)((u64)v & 0xffffffffu);
    return (u >= 0x80000000u) ? (s32)(-(s64)(0x100000000ull - u)) : (s32)u;
}

static inline u64 mag32(s32 v) { return v < 0 ? (u64)(-(s64)v) : (u64)v; }

/* round(|x|*|y| / 2^r), ties away from zero, signed. |x*y| <= 2^62. */
static inline s64 ref_mul(s32 x, s32 y, unsigned r)
{
    u64 m = mag32(x) * mag32(y);
    u64 q = (r == 0) ? m : (m + ((u64)1 << (r - 1))) >> r;
    return ((x < 0) != (y < 0)) ? -(s64)q : (s64)q;
}

/* round(x * 2^yr / y), ties away from zero, clamped; y != 0 */
static inline s64 ref_div(s32 x, s32 y, unsigned yr)
{
    u64 n = mag32(x) << yr, d = mag32(y);
    u64 q = n / d, rem = n % d;
    if (rem * 2 >= d) q++;
    return sat(((x < 0) != (y < 0)) ? -(s64)q : (s64)q);
}

/* x from radix a to radix b, rounded (ties away) and clamped */
static inline s64 ref_rescale(s32 x, unsigned a, unsigned b)
{
    if (b >= a) return sat((s64)x * ((s64)1 << (b - a)));
    {
        u64 m = mag32(x), q = (m + ((u64)1 << (a - b - 1))) >> (a - b);
        return x < 0 ? -(s64)q : (s64)q;
    }
}


#endif
