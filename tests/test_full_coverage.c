/*
 * test_full_coverage.c - Achieve 100% test coverage for FR_Math library
 * Tests every function and every branch
 * 
 * @author M A Chatterjee <deftio [at] deftio [dot] com>
 */

#include <stdio.h>
#include <string.h>
#include <limits.h>
#include "../src/FR_math.h"

/* Disable warnings for test code */
#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wshift-count-negative"
#pragma clang diagnostic ignored "-Wshift-negative-value"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wshift-count-negative"
#pragma GCC diagnostic ignored "-Wshift-negative-value"
#endif

#define TEST_PASS 0
#define TEST_FAIL 1

static int test_count = 0;
static int fail_count = 0;

#define RUN_TEST(test_func) do { \
    printf("  %s: ", #test_func); \
    test_count++; \
    if (test_func() == TEST_PASS) { \
        printf("PASS\n"); \
    } else { \
        printf("FAIL\n"); \
        fail_count++; \
    } \
} while(0)

/* Test fr_mul - signed multiply with round-to-nearest */
int test_fixmuls() {
    s32 result;

    /* Test positive * positive: 1.0 * 2.0 = 2.0 */
    result = fr_mul(0x10000, 0x20000, 16);
    if (result != 0x20000) return TEST_FAIL;

    /* Test negative * positive: -1.0 * 2.0 = -2.0 */
    result = fr_mul(-0x10000, 0x20000, 16);
    if (result != -0x20000) return TEST_FAIL;

    /* Test positive * negative: 1.0 * -2.0 = -2.0 */
    result = fr_mul(0x10000, -0x20000, 16);
    if (result != -0x20000) return TEST_FAIL;

    /* Test negative * negative: -1.0 * -2.0 = 2.0 */
    result = fr_mul(-0x10000, -0x20000, 16);
    if (result != 0x20000) return TEST_FAIL;

    /* Rounding test: 1.5 * 1.0 at radix 16.
     * 1.5 = 0x18000. Product = 0x18000 * 0x10000 = 0x180000000.
     * + 0x8000 = 0x180008000. >> 16 = 0x18000 = 1.5 exactly. */
    result = fr_mul(0x18000, 0x10000, 16);
    if (result != 0x18000) return TEST_FAIL;

    /* Rounding matters: 3 * 3 = 9 at full precision, but at radix 16
     * 0x30000 * 0x30000 = 0x900000000, + 0x8000 = 0x900008000,
     * >> 16 = 0x90000 = 9.0 exactly. */
    result = fr_mul(0x30000, 0x30000, 16);
    if (result != 0x90000) return TEST_FAIL;

    /* Rounding edge: product whose low 16 bits are exactly 0x8000 rounds up.
     * 0x18001 * 0x10000 = 0x180010000. + 0x8000 = 0x180018000. >> 16 = 0x18001. */
    result = fr_mul(0x18001, 0x10000, 16);
    if (result != 0x18001) return TEST_FAIL;

    return TEST_PASS;
}

/* Test fr_mul_sat - saturating multiply with round-to-nearest */
int test_fixmulsat() {
    s32 result;

    /* Normal: 1.0 * 2.0 = 2.0 */
    result = fr_mul_sat(0x10000, 0x20000, 16);
    if (result != 0x20000) return TEST_FAIL;

    /* Overflow saturates to positive */
    result = fr_mul_sat(0x7FFF0000, 0x7FFF0000, 16);
    if (result != FR_OVERFLOW_POS) return TEST_FAIL;

    /* Negative * positive */
    result = fr_mul_sat(-0x10000, 0x20000, 16);
    if (result != -0x20000) return TEST_FAIL;

    /* Negative * negative */
    result = fr_mul_sat(-0x10000, -0x20000, 16);
    if (result != 0x20000) return TEST_FAIL;

    /* Non-overflowing large multiply: 0x7FFFFFFF * 2 fits after >>16 */
    result = fr_mul_sat(0x7FFFFFFF, 2, 16);
    if (result != 0x10000) return TEST_FAIL;

    /* Negative overflow saturates to negative */
    result = fr_mul_sat(0x7FFF0000, -0x7FFF0000, 16);
    if (result != FR_OVERFLOW_NEG) return TEST_FAIL;

    /* Rounding: same as FixMuls for non-overflowing inputs */
    result = fr_mul_sat(0x18000, 0x10000, 16);
    if (result != 0x18000) return TEST_FAIL;

    return TEST_PASS;
}

/* 2.1.0 saturating family: one pass through every function and branch */
int test_sat_family() {
    if (fr_sub_sat(5, 7) != -2) return TEST_FAIL;
    if (fr_sub_sat((s32)0x80000000, 1) != FR_OVERFLOW_NEG) return TEST_FAIL;
    if (fr_sub_sat(0x7fffffff, -1) != FR_OVERFLOW_POS) return TEST_FAIL;
    if (fr_neg_sat(5) != -5 || fr_neg_sat((s32)0x80000000) != FR_OVERFLOW_POS) return TEST_FAIL;
    if (fr_abs_sat(-5) != 5 || fr_abs_sat(5) != 5) return TEST_FAIL;
    if (fr_div_sat(I2FR(3, 8), I2FR(2, 8), 8) != 384) return TEST_FAIL;       /* 1.5 */
    if (fr_div_sat(-I2FR(3, 8), I2FR(2, 8), 8) != -384) return TEST_FAIL;
    if (fr_div_sat(I2FR(3, 8), 0, 8) != FR_OVERFLOW_POS) return TEST_FAIL;
    if (fr_div_sat(-1, 0, 8) != FR_OVERFLOW_NEG) return TEST_FAIL;
    if (fr_div_sat(0, 0, 8) != 0) return TEST_FAIL;
    if (fr_div_sat(0x7fffffff, 1, 8) != FR_OVERFLOW_POS) return TEST_FAIL;
    if (fr_div_sat((s32)0x80000000, 1, 8) != FR_OVERFLOW_NEG) return TEST_FAIL;
    if (fr_div_sat(1, 1, 32) != 0) return TEST_FAIL;
    if (fr_rescale_sat(I2FR(3, 4), 4, 8) != I2FR(3, 8)) return TEST_FAIL;
    if (fr_rescale_sat(24, 4, 0) != 2) return TEST_FAIL;                      /* 1.5 -> 2 */
    if (fr_rescale_sat(I2FR(1, 0), 0, 31) != FR_OVERFLOW_POS) return TEST_FAIL;
    if (fr_rescale_sat(1, 32, 0) != 0) return TEST_FAIL;
    if (fr_mul(1, 1, 40) != 0 || fr_mul_sat(1, 1, 40) != 0) return TEST_FAIL;
    if (fr_mul((s32)0x40000000, 4, 0) != 0) return TEST_FAIL;                 /* wraps */
    if (fr_pow2_mulk28(I2FR(1, 16), FR_kLOG2E_28, 40) != 0) return TEST_FAIL;
    if (fr_pow2_mulk28(I2FR(100, 16), FR_kLOG2E_28, 16) != FR_OVERFLOW_POS) return TEST_FAIL;
    if (fr_pow2_mulk28(-I2FR(100, 16), FR_kLOG2E_28, 16) != 0) return TEST_FAIL;
    return TEST_PASS;
}

/* Test fr_add_sat */  
int test_fixaddsat() {
    s32 result;
    
    /* Test normal addition */
    result = fr_add_sat(1000, 2000);
    
    /* Test positive overflow */
    result = fr_add_sat(0x7FFFFFF0, 100);
    
    /* Test negative overflow */
    result = fr_add_sat(-0x7FFFFFF0, -100);
    
    /* Test mixed signs */
    result = fr_add_sat(1000, -500);
    
    (void)result;
    return TEST_PASS;
}

/* Test FR_DIV (64-bit), FR_DIV32 (32-bit), FR_MOD */
int test_div() {
    s32 result;

    /* Basic: 10 / 2 = 5 at radix 8 */
    result = FR_DIV(I2FR(10, 8), 8, I2FR(2, 8), 8);
    if (result != I2FR(5, 8)) return TEST_FAIL;

    /* FR_DIV32 same for small values */
    result = FR_DIV32(I2FR(10, 8), 8, I2FR(2, 8), 8);
    if (result != I2FR(5, 8)) return TEST_FAIL;

    /* Fractional result: 7 / 2 = 3.5 at radix 8 */
    result = FR_DIV(I2FR(7, 8), 8, I2FR(2, 8), 8);
    if (result != I2FR(3, 8) + (1 << 7)) return TEST_FAIL;

    /* 64-bit advantage: large numerator that overflows in 32-bit.
     * 1000 / 3 at radix 16.  1000 << 16 = 65,536,000 which fits s32,
     * but 30000 << 16 = 1,966,080,000 which is near INT32_MAX.
     * Use a value that overflows 32-bit but works in 64-bit. */
    result = FR_DIV(I2FR(30000, 16), 16, I2FR(3, 16), 16);
    /* 30000 / 3 = 10000.0 exactly */
    if (result != I2FR(10000, 16)) return TEST_FAIL;

    /* Negative numerator */
    result = FR_DIV(I2FR(-10, 8), 8, I2FR(2, 8), 8);
    if (result != I2FR(-5, 8)) return TEST_FAIL;

    /* Negative denominator */
    result = FR_DIV(I2FR(10, 8), 8, I2FR(-2, 8), 8);
    if (result != I2FR(-5, 8)) return TEST_FAIL;

    /* Both negative */
    result = FR_DIV(I2FR(-10, 8), 8, I2FR(-2, 8), 8);
    if (result != I2FR(5, 8)) return TEST_FAIL;

    /* FR_MOD: 10 % 3 = 1 at radix 8 */
    result = FR_MOD(I2FR(10, 8), I2FR(3, 8));
    if (result != I2FR(1, 8)) return TEST_FAIL;

    /* FR_MOD: -10 % 3 = -1 (C semantics) */
    result = FR_MOD(I2FR(-10, 8), I2FR(3, 8));
    if (result != I2FR(-1, 8)) return TEST_FAIL;

    /* FR_DIV with different radix: x at radix 8, y at radix 4 */
    result = FR_DIV(I2FR(10, 8), 8, I2FR(2, 4), 4);
    if (result != I2FR(5, 8)) return TEST_FAIL;

    return TEST_PASS;
}

/* Test all trig functions comprehensively including edge cases */
int test_trig_complete() {
    s16 result;
    s32 result32;

    /* Test CosI with all quadrants and edge cases */
    result = FR_CosI(0);
    result = FR_CosI(45);
    result = FR_CosI(90);
    result = FR_CosI(135);
    result = FR_CosI(180);
    result = FR_CosI(225);
    result = FR_CosI(270);
    result = FR_CosI(315);
    result = FR_CosI(360);

    /* Test angles > 180 to hit the branch */
    result = FR_CosI(200);  /* > 180, will subtract 360 */
    result = FR_CosI(350);  /* > 180, will subtract 360 */

    /* Test angles < -180 to hit that branch */
    result = FR_CosI(-200); /* < -180, will add 360 */
    result = FR_CosI(-350); /* < -180, will add 360 */

    /* Test SinI */
    result = FR_SinI(0);
    result = FR_SinI(90);
    result = FR_SinI(180);
    result = FR_SinI(270);

    /* Test FR_Cos with radix (interpolated) */
    result = FR_Cos(45, 8);
    result = FR_Cos(90, 8);
    result = FR_Cos(180, 8);

    /* Test FR_Sin with radix */
    result = FR_Sin(45, 8);
    result = FR_Sin(90, 8);

    /* Test TanI with all special cases */
    result32 = FR_TanI(0);
    if (result32 != 0) return TEST_FAIL;               /* tan(0°) = 0 */
    result32 = FR_TanI(45);
    if (result32 != 65536) return TEST_FAIL;            /* tan(45°) = 1.0 = 65536 */
    result32 = FR_TanI(90);
    if (result32 != FR_TRIG_MAXVAL) return TEST_FAIL;   /* pole: +max */
    result32 = FR_TanI(135);
    if (result32 != -65536) return TEST_FAIL;           /* tan(135°) = -1.0 */
    result32 = FR_TanI(180);
    if (result32 != 0) return TEST_FAIL;                /* tan(180°) = 0 */
    result32 = FR_TanI(270);
    if (result32 != FR_TRIG_MAXVAL) return TEST_FAIL;   /* pole: +max (positive deg) */
    result32 = FR_TanI(-45);
    if (result32 != -65536) return TEST_FAIL;           /* tan(-45°) = -1.0 */
    result32 = FR_TanI(-90);
    if (result32 != -FR_TRIG_MAXVAL) return TEST_FAIL;  /* pole: -max */
    result32 = FR_TanI(200);  /* > 180 */
    result32 = FR_TanI(-200); /* < -180 */

    /* Test FR_Tan with radix */
    result32 = FR_Tan(45, 8);
    result32 = FR_Tan(30, 8);

    (void)result;
    (void)result32;
    return TEST_PASS;
}

/* Test fr_tan_bam BAM-native tangent */
int test_tan_bam() {
    s32 result;

    /* Exact zeros: 0° and 180° */
    result = fr_tan_bam(0);                     /* 0° */
    if (result != 0) return TEST_FAIL;
    result = fr_tan_bam(0x8000);                /* 180° */
    if (result != 0) return TEST_FAIL;

    /* Exact poles: 90° and 270° */
    result = fr_tan_bam(0x4000);                /* 90° = +pole */
    if (result != FR_TRIG_MAXVAL) return TEST_FAIL;
    result = fr_tan_bam(0xC000);                /* 270° = -pole */
    if (result != -FR_TRIG_MAXVAL) return TEST_FAIL;

    /* 45° = 0x2000: tan(45°) = 1.0 = 65536 in s15.16 */
    result = fr_tan_bam(0x2000);
    if (result != 65536) return TEST_FAIL;

    /* 135° = 0x6000: tan(135°) = -1.0 */
    result = fr_tan_bam(0x6000);
    if (result != -65536) return TEST_FAIL;

    /* 225° = 0xA000: tan(225°) = 1.0 (same as 45°) */
    result = fr_tan_bam(0xA000);
    if (result != 65536) return TEST_FAIL;

    /* 315° = 0xE000: tan(315°) = -1.0 */
    result = fr_tan_bam(0xE000);
    if (result != -65536) return TEST_FAIL;

    /* 30° ≈ BAM 5461: tan(30°) = 1/sqrt(3) ≈ 0.57735 → 37837 in s15.16
     * Allow ±50 LSB for table interpolation error */
    result = fr_tan_bam(5461);
    if (result < 37700 || result > 37950) return TEST_FAIL;

    /* 60° ≈ BAM 10923: tan(60°) = sqrt(3) ≈ 1.73205 → 113512 in s15.16
     * This exercises the second-octant (reciprocal) path. Allow ±200 LSB. */
    result = fr_tan_bam(10923);
    if (result < 113200 || result > 113800) return TEST_FAIL;

    /* Near-pole: 89° ≈ BAM 16202: tan(89°) ≈ 57.29 → huge.
     * Just verify it's large and positive. */
    result = fr_tan_bam(16202);
    if (result < 3000000) return TEST_FAIL;   /* > 45.8 in s15.16 */

    /* Near-pole: 91° ≈ BAM 16566: tan(91°) ≈ -57.29 → large negative */
    result = fr_tan_bam(16566);
    if (result > -3000000) return TEST_FAIL;

    return TEST_PASS;
}

/* Test inverse trig functions */
int test_inverse_trig() {
    s32 result, input;

    /* acos/asin now return radians at out_radix. Use radix 16 (s15.16).
     * pi/2 ≈ 102944 at radix 16, pi ≈ 205887 at radix 16. */

    /* Test acos(1.0) = 0 */
    input = I2FR(1, 15);
    result = FR_acos(input, 15, 16);
    if (result < -200 || result > 200) return TEST_FAIL;

    /* Test acos(0) = pi/2 ≈ 102944 */
    result = FR_acos(0, 15, 16);
    if (result < 100000 || result > 106000) return TEST_FAIL;

    /* Test acos(-1.0) = pi ≈ 205887 */
    input = -I2FR(1, 15);
    result = FR_acos(input, 15, 16);
    if (result < 200000 || result > 210000) return TEST_FAIL;

    /* Test special case: exactly ±1.0 (clamped range) */
    input = 0x8000;
    result = FR_acos(input, 15, 16);
    result = FR_acos(-input, 15, 16);

    /* Test asin(0) = 0 */
    result = FR_asin(0, 15, 16);
    if (result < -200 || result > 200) return TEST_FAIL;

    /* Test asin(1.0) = pi/2 ≈ 102944 */
    input = I2FR(1, 15);
    result = FR_asin(input, 15, 16);
    if (result < 100000 || result > 106000) return TEST_FAIL;

    (void)result;
    return TEST_PASS;
}

/* Test log functions with all branches */
int test_log_complete() {
    s32 result;

    /* log2 of powers of 2 should be exact */
    result = FR_log2(I2FR(1, 16), 16, 16);
    if (result != 0) return TEST_FAIL;                   /* log2(1) = 0 */
    result = FR_log2(I2FR(2, 16), 16, 16);
    if (result != I2FR(1, 16)) return TEST_FAIL;         /* log2(2) = 1 */
    result = FR_log2(I2FR(4, 16), 16, 16);
    if (result != I2FR(2, 16)) return TEST_FAIL;         /* log2(4) = 2 */

    /* log2 with various radixes to hit all branches */
    result = FR_log2(I2FR(8, 8), 8, 8);
    result = FR_log2(I2FR(16, 8), 8, 8);
    result = FR_log2(I2FR(32, 8), 8, 8);
    result = FR_log2(I2FR(64, 8), 8, 8);
    result = FR_log2(I2FR(128, 8), 8, 8);
    result = FR_log2(I2FR(256, 8), 8, 8);
    result = FR_log2(1, 8, 8);

    /* Edge cases */
    result = FR_log2(0, 8, 8);
    result = FR_log2(-100, 8, 8);

    /* ln(e) ≈ 1.0. At radix 16: e ≈ 178145 (2.71828 * 65536).
     * Result should be near 65536 (1.0 at radix 16). Allow ±2 LSB. */
    result = FR_ln(178145, 16, 16);
    if (result < 65530 || result > 65542) return TEST_FAIL;

    /* log10(10) = 1.0 exactly. At radix 16: 10 = 655360.
     * Result should be 65536. Allow ±2 LSB. */
    result = FR_log10(I2FR(10, 16), 16, 16);
    if (result < 65530 || result > 65542) return TEST_FAIL;

    /* log10(100) = 2.0. Allow ±4 LSB. */
    result = FR_log10(I2FR(100, 16), 16, 16);
    if (result < 131064 || result > 131080) return TEST_FAIL;

    (void)result;
    return TEST_PASS;
}

/* Test pow2, exp, pow10 with all branches */
int test_pow2_complete() {
    s32 result;

    /* Integer exponents should be exact */
    result = FR_pow2(I2FR(0, 16), 16);
    if (result != I2FR(1, 16)) return TEST_FAIL;   /* 2^0 = 1 */
    result = FR_pow2(I2FR(1, 16), 16);
    if (result != I2FR(2, 16)) return TEST_FAIL;   /* 2^1 = 2 */
    result = FR_pow2(I2FR(2, 16), 16);
    if (result != I2FR(4, 16)) return TEST_FAIL;   /* 2^2 = 4 */
    result = FR_pow2(I2FR(3, 16), 16);
    if (result != I2FR(8, 16)) return TEST_FAIL;   /* 2^3 = 8 */

    /* Negative integer exponents */
    result = FR_pow2(I2FR(-1, 16), 16);
    if (result != I2FR(1, 16) / 2) return TEST_FAIL;   /* 2^-1 = 0.5 */

    /* FR_EXP(0) = e^0 = 1.0. At radix 16, result should be 65536. Allow ±4 LSB. */
    result = FR_EXP(0, 16);
    if (result < 65532 || result > 65540) return TEST_FAIL;

    /* FR_EXP(1.0) = e ≈ 2.71828. At radix 16 ≈ 178145. Allow ±300 LSB (~0.5%). */
    result = FR_EXP(I2FR(1, 16), 16);
    if (result < 177845 || result > 178445) return TEST_FAIL;

    /* FR_POW10(0) = 10^0 = 1.0. Allow ±4 LSB. */
    result = FR_POW10(0, 16);
    if (result < 65532 || result > 65540) return TEST_FAIL;

    /* FR_EXP_FAST and FR_POW10_FAST should also work (shift-only variants) */
    result = FR_EXP_FAST(0, 16);
    if (result < 65520 || result > 65552) return TEST_FAIL;
    result = FR_POW10_FAST(0, 16);
    if (result < 65520 || result > 65552) return TEST_FAIL;

    /* FR_MULK28 basic test: x * 1.0 ≈ x.
     * ln(2) ≈ 0.6931... at radix 28 = 186065279.
     * FR_MULK28(65536, FR_kLOG2E_28) should give 65536 * log2(e) ≈ 94548 */
    result = FR_MULK28(65536, FR_kLOG2E_28);
    if (result < 94545 || result > 94551) return TEST_FAIL;

    /* Continue hitting branch coverage at radix 8 */
    result = FR_pow2(I2FR(0, 8), 8);
    result = FR_pow2(I2FR(1, 8), 8);
    result = FR_pow2(I2FR(-1, 8), 8);
    result = FR_pow2(I2FR(-2, 8), 8);
    result = FR_pow2(I2FR(-3, 8), 8);
    
    /* Test fractional exponents to hit interpolation branches */
    result = FR_pow2(I2FR(1, 8) + 128, 8);  /* 2^1.5 */
    result = FR_pow2(I2FR(2, 8) + 200, 8);  /* 2^2.78... */
    
    /* Test to hit the else branch in interpolation */
    result = FR_pow2(I2FR(1, 8) + 200, 8);  /* Fractional part > 0.5 */
    
    /* Test edge case where radix-flr < 0 */
    result = FR_pow2(I2FR(-20, 8), 8);  /* Large negative exponent */
    
    (void)result;
    return TEST_PASS;
}

/* Test print functions */
int test_print_complete() {
    /* FR_printNumF exists but requires a function pointer */
    /* Skip for now as it's not critical for coverage */
    return TEST_PASS;
}

/* Test FR_sqrt and FR_hypot (v2 new) */
int test_sqrt_hypot() {
    s32 result;

    /* Sqrt of perfect squares */
    result = FR_sqrt(I2FR(0,   16), 16);
    if (result != 0) return TEST_FAIL;
    result = FR_sqrt(I2FR(1,   16), 16);
    if (result != I2FR(1, 16)) return TEST_FAIL;
    result = FR_sqrt(I2FR(4,   16), 16);
    if (result != I2FR(2, 16)) return TEST_FAIL;
    result = FR_sqrt(I2FR(100, 16), 16);
    if (result != I2FR(10, 16)) return TEST_FAIL;

    /* Sqrt of 2 ≈ 1.41421356... At radix 16: 1.41421356 * 65536 = 92681.9...
     * Round-to-nearest → 92682. Allow ±1 LSB for the rounding. */
    result = FR_sqrt(I2FR(2, 16), 16);
    if (result < 92681 || result > 92683) return TEST_FAIL;

    /* Sqrt of 3 ≈ 1.73205080... At radix 16: 1.73205 * 65536 = 113512.0...
     * Verifies rounding for another non-perfect square. */
    result = FR_sqrt(I2FR(3, 16), 16);
    if (result < 113511 || result > 113513) return TEST_FAIL;

    /* Negative input → INT32_MIN sentinel */
    result = FR_sqrt(-1, 16);
    if (result != (s32)0x80000000) return TEST_FAIL;

    /* Hypot 3,4 → 5 */
    result = FR_hypot(I2FR(3, 16), I2FR(4, 16), 16);
    if (result < I2FR(5, 16) - 2 || result > I2FR(5, 16) + 2) return TEST_FAIL;

    /* Hypot 0,0 → 0 */
    result = FR_hypot(0, 0, 16);
    if (result != 0) return TEST_FAIL;

    /* Hypot of -3,-4 → 5 (signs don't matter) */
    result = FR_hypot(I2FR(-3, 16), I2FR(-4, 16), 16);
    if (result < I2FR(5, 16) - 2 || result > I2FR(5, 16) + 2) return TEST_FAIL;

    /* Hypot 5,12 → 13 */
    result = FR_hypot(I2FR(5, 16), I2FR(12, 16), 16);
    if (result < I2FR(13, 16) - 2 || result > I2FR(13, 16) + 2) return TEST_FAIL;

    /* FR_hypot_fast8 (8-seg) — ~0.1% tolerance */
    result = FR_hypot_fast8(I2FR(3, 16), I2FR(4, 16));
    if (result < I2FR(5, 16) - 400 || result > I2FR(5, 16) + 400) return TEST_FAIL;

    result = FR_hypot_fast8(0, 0);
    if (result != 0) return TEST_FAIL;

    result = FR_hypot_fast8(I2FR(-3, 16), I2FR(-4, 16));
    if (result < I2FR(5, 16) - 400 || result > I2FR(5, 16) + 400) return TEST_FAIL;

    result = FR_hypot_fast8(I2FR(5, 16), I2FR(12, 16));
    if (result < I2FR(13, 16) - 1000 || result > I2FR(13, 16) + 1000) return TEST_FAIL;

    /* Edge: one axis zero — tolerance is 0.15% of expected */
    result = FR_hypot_fast8(I2FR(7, 16), 0);
    if (result < I2FR(7, 16) - 700 || result > I2FR(7, 16) + 700) return TEST_FAIL;

    /* Equal axes */
    result = FR_hypot_fast8(I2FR(1, 16), I2FR(1, 16));
    if (result < 92000 || result > 93300) return TEST_FAIL;

    return TEST_PASS;
}

/* Radian-native trig (fr_cos / fr_sin / fr_tan) and FR_atan.
 * These wrap fr_*_bam after a rad->BAM conversion. We don't need to
 * re-verify the BAM table here — just exercise every line so coverage
 * tools see the radian path. */
int test_radian_trig() {
    /* Use radix 13 so a full revolution (2π) ≈ 51472 fits in s32
     * and the rad->bam reciprocal multiply is well within range.
     * sin/cos now return s32 at radix 16 (s15.16). 1.0 = 65536. */
    s32 c, s, t;

    /* angle = 0: cos=65536 (exact), sin≈0, tan≈0 */
    c = fr_cos(0, 13);
    s = fr_sin(0, 13);
    t = fr_tan(0, 13);
    if (c < 65400 || c > 65536) return TEST_FAIL;
    if (s < -64 || s > 64)      return TEST_FAIL;
    if (t < -32 || t > 32)      return TEST_FAIL;

    /* angle = π/2 ≈ 12868 at radix 13: cos≈0, sin≈65536, tan saturates */
    c = fr_cos(12868, 13);
    s = fr_sin(12868, 13);
    t = fr_tan(12868, 13);
    if (c < -128  || c > 128)   return TEST_FAIL;
    if (s < 65400)              return TEST_FAIL;
    /* tan(π/2) hits the c==0 saturation branch — accept any large positive */
    (void)t;

    /* angle = π ≈ 25736: cos≈-65536, sin≈0 */
    c = fr_cos(25736, 13);
    s = fr_sin(25736, 13);
    if (c > -65400)             return TEST_FAIL;
    if (s < -128 || s > 128)    return TEST_FAIL;

    /* radix=0 path (rad as integer radians, not very meaningful but covers
     * the `if (radix > 0)` branch's else side) */
    c = fr_cos(0, 0);
    if (c < 65400)              return TEST_FAIL;

    /* FR_atan now returns radians at out_radix. Test with radix 16.
     * atan(1) = pi/4 ≈ 0.7854. At radix 16: 0.7854 * 65536 ≈ 51472. */
    s32 rad;
    rad = FR_atan(I2FR(1, 16), 16, 16);   /* atan(1) = pi/4 */
    if (rad < 50000 || rad > 53000)   return TEST_FAIL;
    rad = FR_atan(I2FR(0, 16), 16, 16);   /* atan(0) = 0 */
    if (rad < -200 || rad > 200)      return TEST_FAIL;
    rad = FR_atan(I2FR(-1, 16), 16, 16);  /* atan(-1) = -pi/4 */
    if (rad < -53000 || rad > -50000) return TEST_FAIL;

    /* FR_atan2(0,0) - undefined-but-defined branch */
    rad = FR_atan2(0, 0, 16);
    (void)rad;

    return TEST_PASS;
}

/* Test all wave generators (v2 new) */
int test_waves() {
    s16 v;

    /* Square: top half +, bottom half - */
    if (fr_wave_sqr(0)      != 32767)  return TEST_FAIL;
    if (fr_wave_sqr(0x7fff) != 32767)  return TEST_FAIL;
    if (fr_wave_sqr(0x8000) != -32767) return TEST_FAIL;
    if (fr_wave_sqr(0xffff) != -32767) return TEST_FAIL;

    /* PWM: 25% duty */
    if (fr_wave_pwm(0,      0x4000) != 32767)  return TEST_FAIL;
    if (fr_wave_pwm(0x3fff, 0x4000) != 32767)  return TEST_FAIL;
    if (fr_wave_pwm(0x4000, 0x4000) != -32767) return TEST_FAIL;
    if (fr_wave_pwm(0xffff, 0x4000) != -32767) return TEST_FAIL;
    /* Edge: 0% duty → always low */
    if (fr_wave_pwm(0, 0) != -32767) return TEST_FAIL;

    /* Triangle: peak at 0x4000 (+), trough at 0xc000 (-), zero crossings at 0 and 0x8000 */
    v = fr_wave_tri(0);
    if (v != 0) return TEST_FAIL;
    v = fr_wave_tri(0x4000);
    if (v != 32767) return TEST_FAIL;       /* clamped peak */
    v = fr_wave_tri(0x8000);
    if (v != 0) return TEST_FAIL;
    v = fr_wave_tri(0xc000);
    if (v != -32767) return TEST_FAIL;      /* clamped trough */
    /* Mid-rising at p=0x2000 should be ~16384 */
    v = fr_wave_tri(0x2000);
    if (v < 16380 || v > 16388) return TEST_FAIL;

    /* Saw: clamps -32767 at p=0, passes through 0 at 0x8000, +32767 at 0xffff */
    if (fr_wave_saw(0)      != -32767) return TEST_FAIL;
    if (fr_wave_saw(0x8000) != 0)      return TEST_FAIL;
    if (fr_wave_saw(0xffff) != 32767)  return TEST_FAIL;

    /* tri_morph: at break_point=0x8000 should match a unipolar triangle (0..32767..0) */
    v = fr_wave_tri_morph(0,      0x8000);
    if (v != 0) return TEST_FAIL;
    v = fr_wave_tri_morph(0x8000, 0x8000);
    if (v < 32760) return TEST_FAIL;        /* near peak */
    v = fr_wave_tri_morph(0xffff, 0x8000);
    if (v != 0) return TEST_FAIL;
    /* Saw-mode: break at 0xffff → ramp 0..32767 across the cycle */
    v = fr_wave_tri_morph(0,      0xffff);
    if (v != 0) return TEST_FAIL;
    v = fr_wave_tri_morph(0xffff, 0xffff);
    if (v < 32760) return TEST_FAIL;
    /* Edge: break_point=0 should be treated as 1, no crash */
    v = fr_wave_tri_morph(0x8000, 0);
    (void)v;

    /* Noise: produces non-zero, advances state */
    {
        u32 state = 0xACE1u;
        u32 prev_state;
        s16 sample;
        int i, nonzero_count = 0;

        for (i = 0; i < 16; i++) {
            prev_state = state;
            sample = fr_wave_noise(&state);
            if (state == prev_state) return TEST_FAIL;  /* must advance */
            if (sample != 0) nonzero_count++;
        }
        /* At least most samples should be non-zero (very high probability) */
        if (nonzero_count < 14) return TEST_FAIL;

        /* Null state pointer must not crash */
        sample = fr_wave_noise((u32 *)0);
        if (sample != 0) return TEST_FAIL;
    }

    /* FR_HZ2BAM_INC macro: 1Hz at 65536 sample rate → 1 BAM/sample */
    if (FR_HZ2BAM_INC(1, 65536) != 1) return TEST_FAIL;
    /* 440Hz at 48000 → 440*65536/48000 = 600.something */
    {
        u16 inc = FR_HZ2BAM_INC(440, 48000);
        if (inc < 595 || inc > 605) return TEST_FAIL;
    }

    return TEST_PASS;
}

/* Test ADSR envelope generator (v2 new) */
int test_adsr() {
    fr_adsr_t env;
    s16 v;
    int i;

    /* Init: attack 100, decay 50, sustain 16384 (0.5), release 200 */
    fr_adsr_init(&env, 100, 50, 16384, 200);
    if (env.state != FR_ADSR_IDLE) return TEST_FAIL;

    /* Idle: stepping returns 0 */
    v = fr_adsr_step(&env);
    if (v != 0) return TEST_FAIL;

    /* Trigger: rises from 0 to peak */
    fr_adsr_trigger(&env);
    if (env.state != FR_ADSR_ATTACK) return TEST_FAIL;
    /* Step until past attack */
    for (i = 0; i < 200 && env.state == FR_ADSR_ATTACK; i++)
        fr_adsr_step(&env);
    if (env.state != FR_ADSR_DECAY) return TEST_FAIL;

    /* Step until past decay */
    for (i = 0; i < 200 && env.state == FR_ADSR_DECAY; i++)
        fr_adsr_step(&env);
    if (env.state != FR_ADSR_SUSTAIN) return TEST_FAIL;

    /* Sustain holds */
    v = fr_adsr_step(&env);
    if (v < 16380 || v > 16388) return TEST_FAIL;

    /* Release: drops to 0 */
    fr_adsr_release(&env);
    if (env.state != FR_ADSR_RELEASE) return TEST_FAIL;
    for (i = 0; i < 1000 && env.state == FR_ADSR_RELEASE; i++)
        fr_adsr_step(&env);
    if (env.state != FR_ADSR_IDLE) return TEST_FAIL;
    v = fr_adsr_step(&env);
    if (v != 0) return TEST_FAIL;

    /* Init with all-zero durations should not crash and should
     * effectively be a one-step envelope */
    fr_adsr_init(&env, 0, 0, 32767, 0);
    fr_adsr_trigger(&env);
    fr_adsr_step(&env);     /* attack: jump to peak */
    fr_adsr_step(&env);     /* decay: jump to sustain */
    fr_adsr_step(&env);     /* sustain hold */

    /* Null pointer safety */
    fr_adsr_init((fr_adsr_t *)0, 1, 1, 1, 1);
    fr_adsr_trigger((fr_adsr_t *)0);
    fr_adsr_release((fr_adsr_t *)0);
    v = fr_adsr_step((fr_adsr_t *)0);
    if (v != 0) return TEST_FAIL;

    return TEST_PASS;
}

/* Test all macros and edge cases */
int test_macros_complete() {
    s32 val, result;
    
    /* Test FR_ABS with positive, negative, zero */
    result = FR_ABS(100);
    result = FR_ABS(-100);
    result = FR_ABS(0);
    /* Skip INT_MIN as it causes undefined behavior */
    
    /* Test FR_SGN */
    result = FR_SGN(100);
    result = FR_SGN(-100);
    result = FR_SGN(0);
    
    /* Test FR_MIN, FR_MAX, FR_CLAMP */
    if (FR_MIN(3, 7) != 3)   return TEST_FAIL;
    if (FR_MIN(-5, 2) != -5) return TEST_FAIL;
    if (FR_MIN(0, 0) != 0)   return TEST_FAIL;

    if (FR_MAX(3, 7) != 7)   return TEST_FAIL;
    if (FR_MAX(-5, 2) != 2)  return TEST_FAIL;
    if (FR_MAX(0, 0) != 0)   return TEST_FAIL;

    if (FR_CLAMP(5, 0, 10) != 5)   return TEST_FAIL;
    if (FR_CLAMP(-5, 0, 10) != 0)  return TEST_FAIL;
    if (FR_CLAMP(15, 0, 10) != 10) return TEST_FAIL;
    if (FR_CLAMP(0, 0, 10) != 0)   return TEST_FAIL;
    if (FR_CLAMP(10, 0, 10) != 10) return TEST_FAIL;

    /* Test FR_ADD with different radixes */
    val = I2FR(10, 4);
    FR_ADD(val, 4, I2FR(5, 8), 8);
    
    val = I2FR(10, 8);
    FR_SUB(val, 8, I2FR(5, 4), 4);
    
    /* Test FR_FLOOR and FR_CEIL with various values */
    val = I2FR(10, 8) + 100;
    result = FR_FLOOR(val, 8);
    result = FR_CEIL(val, 8);
    
    val = I2FR(-10, 8) - 100;
    result = FR_FLOOR(val, 8);
    result = FR_CEIL(val, 8);
    
    /* Test with no fractional part */
    val = I2FR(10, 8);
    result = FR_CEIL(val, 8);  /* No fraction, should stay same */
    
    /* Test all angle conversion macros */
    result = FR_DEG2RAD(I2FR(180, 8));
    result = FR_DEG2RAD(I2FR(90, 8));
    result = FR_DEG2RAD(I2FR(45, 8));
    result = FR_DEG2RAD(I2FR(360, 8));
    
    result = FR_RAD2DEG(FR_kPI >> (FR_kPREC - 8));
    /* FR_k2PI doesn't exist, use FR_kPI * 2 */
    result = FR_RAD2DEG((FR_kPI >> (FR_kPREC - 9)) << 1);
    
    /* Test FR_INTERP macro */
    result = FR_INTERP(I2FR(10, 8), I2FR(20, 8), 128, 8);
    
    /* Test radix change with all cases */
    val = I2FR(100, 8);
    result = FR_CHRDX(val, 8, 4);   /* Reduce radix */
    result = FR_CHRDX(val, 4, 8);   /* Increase radix */
    result = FR_CHRDX(val, 8, 8);   /* Same radix */
    
    (void)result;
    (void)val;
    return TEST_PASS;
}

/* Dark-corner edge branches — each block targets a specific uncovered
 * line in FR_math.c that the main tests don't hit. These are mostly
 * saturation/overflow/domain-error paths and the "other arm" of
 * internal conditionals. */
int test_edge_branches() {
    s32 r32;
    fr_adsr_t env;

    /* FR_Tan(deg, radix) c==0 branch. At radix 0, deg=90 and deg=270
     * drive the internal BAM to exactly 16384/49152 (90°/270°), so
     * cos==0 and we hit the saturation return. */
    r32 = FR_Tan(90, 0);                     /* bam=16384 (sin>0) */
    if (r32 != FR_TRIG_MAXVAL) return TEST_FAIL;
    r32 = FR_Tan(270, 0);                    /* pole: positive deg → +MAXVAL */
    if (r32 != FR_TRIG_MAXVAL) return TEST_FAIL;

    /* FR_atan2 now returns radians at out_radix.
     * At radix 16: pi/2 ≈ 102944, pi ≈ 205887.
     * atan2(5, 1) ≈ atan(5) ≈ 1.373 rad ≈ 90025 at radix 16. */
    r32 = FR_atan2(I2FR(5, 16), I2FR(1, 16), 16);    /* near 1.373 rad */
    if (r32 < 87000 || r32 > 93000) return TEST_FAIL;
    r32 = FR_atan2(I2FR(-5, 16), I2FR(1, 16), 16);   /* near -1.373 rad */
    if (r32 < -93000 || r32 > -87000) return TEST_FAIL;
    r32 = FR_atan2(I2FR(5, 16), I2FR(-1, 16), 16);   /* near pi - 1.373 ≈ 1.768 rad */
    if (r32 < 112000 || r32 > 120000) return TEST_FAIL;
    r32 = FR_atan2(I2FR(-5, 16), I2FR(-1, 16), 16);  /* near -1.768 rad */
    if (r32 < -120000 || r32 > -112000) return TEST_FAIL;

    /* FR_pow2 with radix > 16 — hits `frac_full >>= (radix - 16)`. */
    r32 = FR_pow2(I2FR(2, 20), 20);              /* 2^2 = 4 */
    if (r32 != I2FR(4, 20))     return TEST_FAIL;
    /* 2^2.5 ≈ 5.6568; verify within ±1% */
    r32 = FR_pow2(I2FR(2, 20) + (1L << 19), 20);
    {
        s32 lo = (s32)(5.6 * (1L << 20));
        s32 hi = (s32)(5.72 * (1L << 20));
        if (r32 < lo || r32 > hi) return TEST_FAIL;
    }

    /* FR_pow2 overflow — flr >= 30 returns FR_OVERFLOW_POS. */
    r32 = FR_pow2(I2FR(30, 16), 16);
    if (r32 != FR_OVERFLOW_POS) return TEST_FAIL;
    r32 = FR_pow2(I2FR(100, 16), 16);
    if (r32 != FR_OVERFLOW_POS) return TEST_FAIL;

    /* FR_pow2 underflow — sh >= 30 returns 0. */
    r32 = FR_pow2(-I2FR(30, 16), 16);
    if (r32 != 0) return TEST_FAIL;
    r32 = FR_pow2(-I2FR(100, 16), 16);
    if (r32 != 0) return TEST_FAIL;

    /* FR_log2 with leading 1 at bit >=30 — hits `if (p >= 30)` branch
     * that right-shifts the mantissa instead of left-shifting. */
    r32 = FR_log2(0x40000000, 0, 16);            /* log2(2^30) = 30 */
    if (r32 < I2FR(30, 16) - 4 || r32 > I2FR(30, 16) + 4) return TEST_FAIL;
    r32 = FR_log2(0x7FFFFFFF, 0, 16);            /* log2(2^31-1) ≈ 31 */
    if (r32 < I2FR(30, 16) || r32 > I2FR(32, 16)) return TEST_FAIL;

    /* fr_adsr_init with sustain < 0 — must clamp to 0. There is no
     * upper clamp because the s16 parameter type already bounds the
     * value at 32767. */
    fr_adsr_init(&env, 10, 10, (s16)-5,     10);
    if (env.sustain != 0) return TEST_FAIL;
    fr_adsr_init(&env, 10, 10, (s16)-32768, 10);
    if (env.sustain != 0) return TEST_FAIL;
    /* Confirm the boundary value (exactly 32767) passes through unmodified. */
    fr_adsr_init(&env, 10, 10, (s16)32767,  10);
    if (env.sustain != ((s32)32767 << 15)) return TEST_FAIL;

    return TEST_PASS;
}

/* Test log2/ln/log10 accuracy across multiple radixes */
int test_log_multiradix() {
    s32 result;

    /* --- FR_log2 across radixes 8, 12, 16, 24 --- */
    int radixes[] = {8, 12, 16, 24};
    for (int ri = 0; ri < 4; ri++) {
        int R = radixes[ri];
        s32 scale = (s32)(1L << R);

        /* log2(1) = 0 (exact for all radixes) */
        result = FR_log2(scale, (u16)R, (u16)R);
        if (result != 0) return TEST_FAIL;

        /* log2(2) = 1.0 (exact for all radixes) */
        result = FR_log2(2 * scale, (u16)R, (u16)R);
        if (result != scale) return TEST_FAIL;

        /* log2(4) = 2.0 (exact for all radixes) */
        result = FR_log2(4 * scale, (u16)R, (u16)R);
        if (result != 2 * scale) return TEST_FAIL;

        /* log2(8) = 3.0 (exact) */
        if (R <= 16) {  /* avoid overflow at high radixes for 8*scale */
            result = FR_log2(8 * scale, (u16)R, (u16)R);
            if (result != 3 * scale) return TEST_FAIL;
        }

        /* log2(3) ≈ 1.585. The 65-entry table has ~4e-5 absolute interpolation
         * error. At radix R, that maps to 4e-5 * 2^R LSB. We allow up to
         * 2 LSB at radix 16 and scale proportionally for other radixes. */
        result = FR_log2(3 * scale, (u16)R, (u16)R);
        {
            s32 expected = (s32)(1.58496250072 * scale);
            s32 err = result - expected;
            if (err < 0) err = -err;
            /* Tolerance: 2 LSB at R≤16; for higher radixes scale by 2^(R-16)
             * since a fixed absolute error maps to more LSBs. */
            s32 tol = (R <= 16) ? 2 : (2 * (1 << (R - 16)));
            if (err > tol) return TEST_FAIL;
        }
    }

    /* --- FR_ln across radixes 8, 12, 16 --- */
    for (int ri = 0; ri < 3; ri++) {
        int R = radixes[ri];
        s32 scale = (s32)(1L << R);

        /* ln(e) ≈ 1.0. Allow ≤ 4 LSB. */
        s32 e_fp = (s32)(2.71828182845 * scale);
        result = FR_ln(e_fp, (u16)R, (u16)R);
        {
            s32 err = result - scale;
            if (err < 0) err = -err;
            if (err > 4) return TEST_FAIL;
        }

        /* ln(1) = 0.0 (exact). */
        result = FR_ln(scale, (u16)R, (u16)R);
        if (result != 0) return TEST_FAIL;
    }

    /* --- FR_log10 across radixes 8, 12, 16 --- */
    for (int ri = 0; ri < 3; ri++) {
        int R = radixes[ri];
        s32 scale = (s32)(1L << R);

        /* log10(10) = 1.0. Allow ≤ 4 LSB. */
        result = FR_log10(10 * scale, (u16)R, (u16)R);
        {
            s32 err = result - scale;
            if (err < 0) err = -err;
            if (err > 4) return TEST_FAIL;
        }

        /* log10(100) = 2.0. Allow ≤ 4 LSB. */
        result = FR_log10(100 * scale, (u16)R, (u16)R);
        {
            s32 err = result - 2 * scale;
            if (err < 0) err = -err;
            if (err > 4) return TEST_FAIL;
        }

        /* log10(1) = 0 (exact via log2(1)=0). */
        result = FR_log10(scale, (u16)R, (u16)R);
        if (result != 0) return TEST_FAIL;
    }

    /* --- Cross-radix: input radix != output radix --- */
    result = FR_log2(I2FR(8, 8), 8, 16);      /* log2(8)=3.0 at output radix 16 */
    if (result != I2FR(3, 16)) return TEST_FAIL;

    result = FR_log2(I2FR(4, 12), 12, 8);     /* log2(4)=2.0 at output radix 8 */
    if (result != I2FR(2, 8)) return TEST_FAIL;

    (void)result;
    return TEST_PASS;
}

/* Test FR_DIV round-to-nearest and FR_DIV_TRUNC across radixes */
int test_div_rounding() {
    s32 result;

    /* Exact divisions should still be exact with rounding */
    int radixes[] = {8, 12, 16, 20};
    for (int ri = 0; ri < 4; ri++) {
        int R = radixes[ri];
        s32 scale = (s32)(1L << R);

        /* 10 / 2 = 5 (exact) */
        result = FR_DIV(10 * scale, R, 2 * scale, R);
        if (result != 5 * scale) return TEST_FAIL;

        /* 10 / 5 = 2 (exact) */
        result = FR_DIV(10 * scale, R, 5 * scale, R);
        if (result != 2 * scale) return TEST_FAIL;

        /* -10 / 2 = -5 (exact) */
        result = FR_DIV(-10 * scale, R, 2 * scale, R);
        if (result != -5 * scale) return TEST_FAIL;

        /* 10 / -2 = -5 (exact) */
        result = FR_DIV(10 * scale, R, -2 * scale, R);
        if (result != -5 * scale) return TEST_FAIL;

        /* -10 / -2 = 5 (exact) */
        result = FR_DIV(-10 * scale, R, -2 * scale, R);
        if (result != 5 * scale) return TEST_FAIL;
    }

    /* Fractional: 7/3 ≈ 2.3333 — FR_DIV should be within 0.5 LSB */
    for (int ri = 0; ri < 4; ri++) {
        int R = radixes[ri];
        s32 scale = (s32)(1L << R);
        double ref = 7.0 / 3.0;

        result = FR_DIV(7 * scale, R, 3 * scale, R);
        double actual = (double)result / (double)scale;
        double err = actual - ref;
        if (err < 0) err = -err;
        /* Error must be ≤ 0.5 LSB */
        if (err > 0.50001 / (double)scale) return TEST_FAIL;

        /* Same for negative: -7/3 */
        result = FR_DIV(-7 * scale, R, 3 * scale, R);
        actual = (double)result / (double)scale;
        err = actual - (-ref);
        if (err < 0) err = -err;
        if (err > 0.50001 / (double)scale) return TEST_FAIL;
    }

    /* FR_DIV_TRUNC should match old truncating behavior */
    result = FR_DIV_TRUNC(I2FR(7, 16), 16, I2FR(3, 16), 16);
    {
        /* Truncating: 7/3 at radix 16 = floor(7*65536/3) truncated */
        s32 expected_trunc = (s32)(((s64)(7L << 16) << 16) / (s32)(3L << 16));
        if (result != expected_trunc) return TEST_FAIL;
    }

    /* 1/3 at multiple radixes: should round to nearest */
    for (int ri = 0; ri < 4; ri++) {
        int R = radixes[ri];
        s32 scale = (s32)(1L << R);
        double ref = 1.0 / 3.0;

        result = FR_DIV(scale, R, 3 * scale, R);
        double actual = (double)result / (double)scale;
        double err = actual - ref;
        if (err < 0) err = -err;
        if (err > 0.50001 / (double)scale) return TEST_FAIL;
    }

    (void)result;
    return TEST_PASS;
}

/* Test all constants */
int test_constants_complete() {
    s32 val;
    
    /* Access all constants to ensure they're covered */
    val = FR_kPI;
    val = FR_krPI;      /* Reciprocal of PI */
    val = FR_kE;
    val = FR_krE;       /* Reciprocal of E */
    val = FR_kLOG2E;
    val = FR_krLOG2E;
    val = FR_kLOG2_10;
    val = FR_krLOG2_10;
    val = FR_kSQRT2;
    val = FR_krSQRT2;
    val = FR_kSQRT3;
    val = FR_kSQRT5;
    val = FR_kSQRT10;
    val = FR_kDEG2RAD;
    val = FR_kRAD2DEG;
    val = FR_kQ2RAD;
    val = FR_kRAD2Q;
    
    /* Use the constants in calculations */
    val = FR_kPI >> (FR_kPREC - 8);
    val = FR_SLOG2E(I2FR(10, 8));
    val = FR_SLOG2_10(I2FR(10, 8));
    val = FR_SrLOG2E(I2FR(10, 8));
    val = FR_SrLOG2_10(I2FR(10, 8));
    
    (void)val;
    return TEST_PASS;
}

/*=======================================================
 * Branch-coverage completion tests
 * Each test targets a specific previously never-taken
 * branch in FR_math.c, identified by gcov -b analysis.
 *=======================================================*/

static int near_s32(s32 a, s32 b, s32 tol) {
    s32 d = a - b;
    if (d < 0) d = -d;
    return d <= tol;
}

static int cov_sink(char c) { (void)c; return 0; }

/* normalize_to_r16 radix>16 arm; reduce_to_2pi both reduction arms */
int test_cov_radian_reduction() {
    /* radix 18 input: sin(pi/6) = 0.5 */
    if (!near_s32(fr_sin(137258, 18), 32768, 80)) return TEST_FAIL;
    /* r > 4*pi: sin(5*pi) = 0 */
    if (!near_s32(fr_sin(1029435, 16), 0, 16)) return TEST_FAIL;
    /* 2*pi < r <= 4*pi: sin(3*pi) = 0 */
    if (!near_s32(fr_sin(617661, 16), 0, 16)) return TEST_FAIL;
    return TEST_PASS;
}

/* fr_deg_to_bam |d| >= 360-degree reduction, both signs */
int test_cov_deg_to_bam_reduction() {
    if (fr_deg_to_bam(23625728, 16) != fr_deg_to_bam(32768, 16))
        return TEST_FAIL;   /* 360.5 deg == 0.5 deg */
    if (fr_deg_to_bam(-23625728, 16) != fr_deg_to_bam(-32768, 16))
        return TEST_FAIL;   /* -360.5 deg == -0.5 deg */
    return TEST_PASS;
}

/* fr_cos_deg/fr_sin_deg radix==0 fast path; >=360deg reductions */
int test_cov_deg_trig_paths() {
    if (!near_s32(fr_cos_deg(45, 0), 46341, 60)) return TEST_FAIL;
    if (!near_s32(fr_sin_deg(45, 0), 46341, 60)) return TEST_FAIL;
    /* 400.5 deg reduces to 40.5 deg */
    if (fr_cos_deg(26247168, 16) != fr_cos_deg(2654208, 16)) return TEST_FAIL;
    if (fr_tan_deg(26247168, 16) != fr_tan_deg(2654208, 16)) return TEST_FAIL;
    return TEST_PASS;
}

/* fr_tan_deg non-cardinal inputs that land exactly on BAM poles */
int test_cov_tan_deg_pole_bam() {
    /* 90 + 2^-16 deg -> bam 0x4000, past the pole: large negative */
    if (fr_tan_deg(5898241, 16) != -FR_TRIG_MAXVAL) return TEST_FAIL;
    /* 270 + 2^-16 deg -> bam 0xC000 */
    if (fr_tan_deg(17694721, 16) != -FR_TRIG_MAXVAL) return TEST_FAIL;
    return TEST_PASS;
}

/* fr_add_sat overflow saturates. The negative case regression-tests the
 * signed-overflow UB bug (optimizer deleted the wrap check at -Os), and
 * the 0+0 case regression-tests the old `sum <= 0` false positive. */
int test_cov_addsat_neg_overflow() {
    if (fr_add_sat(-2000000000, -2000000000) != (s32)0x80000000)
        return TEST_FAIL;
    if (fr_add_sat(2000000000, 2000000000) != (s32)0x7fffffff)
        return TEST_FAIL;
    if (fr_add_sat(0, 0) != 0) return TEST_FAIL;
    return TEST_PASS;
}

/* FR_acos/FR_asin radix-conversion arms not hit elsewhere */
int test_cov_invtrig_radix_arms() {
    s32 v;
    /* clamp path with sign set, out_radix > 16 */
    if (FR_acos(-70000, 16, 20) != (FR_kPI << 4)) return TEST_FAIL;
    /* input radix < 15: shift-left normalization; acos(0.5) = pi/3 */
    if (!near_s32(FR_acos(128, 8, 16), 68629, 400)) return TEST_FAIL;
    /* small-angle fast path with radix >= out_radix */
    v = FR_acos(65500, 16, 16);
    if (v < 1500 || v > 2600) return TEST_FAIL;
    /* fast path, negative input, out_radix > 16 */
    v = FR_acos(-65500, 16, 20);
    if (!near_s32(v, (FR_kPI << 4) - 2172 * 16, 9000)) return TEST_FAIL;
    /* table path with out_radix <= 14: acos(0) = pi/2 at r14 */
    if (!near_s32(FR_acos(0, 16, 14), 25736, 40)) return TEST_FAIL;
    /* asin with out_radix > 16: asin(0.5) = pi/6 at r20 */
    if (!near_s32(FR_asin(32768, 16, 20), 549066, 4000)) return TEST_FAIL;
    return TEST_PASS;
}

/* FR_atan2 axis cases and fast paths at out_radix 14 and 20 */
int test_cov_atan2_radix_arms() {
    if (FR_atan2(5, 0, 20) != (FR_kQ2RAD << 4)) return TEST_FAIL;
    if (FR_atan2(-5, 0, 20) != -(FR_kQ2RAD << 4)) return TEST_FAIL;
    if (FR_atan2(0, -5, 20) != (FR_kPI << 4)) return TEST_FAIL;
    if (!near_s32(FR_atan2(1, 100, 14), 164, 30)) return TEST_FAIL;
    if (!near_s32(FR_atan2(100, 1, 20), 1636640, 6000)) return TEST_FAIL;
    if (!near_s32(FR_atan2(100, 1, 14), 25572, 80)) return TEST_FAIL;
    return TEST_PASS;
}

/* radix==0 / prec==0 arms in FR_pow2, FR_printNumF; FR_numstr edges */
int test_cov_pow2_print_numstr() {
    if (FR_pow2(3, 0) != 8) return TEST_FAIL;
    /* radix 0, prec 0: prints "42", returns char count */
    if (FR_printNumF(cov_sink, 42, 0, 0, 0) != 2) return TEST_FAIL;
    /* leading '+' sign */
    if (FR_numstr("+2.5", 16) != 163840) return TEST_FAIL;
    /* more than 9 fractional digits: extras ignored */
    if (FR_numstr("0.1234567890123", 16) != FR_numstr("0.123456789", 16))
        return TEST_FAIL;
    return TEST_PASS;
}

/* Print functions, issues #20 and #21: every branch of the _ctx forms,
 * the 32-bit digit split above radix 28, rounding carries, bad
 * arguments. tests/test_print.c checks every output against printf;
 * this pins the branches for the coverage report. */
typedef struct { char b[64]; int n; } cov_buf;
static int cov_put(void *ctx, char c)
{
    cov_buf *s = (cov_buf *)ctx;
    if (s->n < 63) { s->b[s->n] = c; s->b[s->n + 1] = 0; }
    s->n++;
    return -1;   /* ignored by the printers */
}
static const char *covF(s32 n, int radix, int pad, int prec, int flags)
{
    static cov_buf s;
    s.n = 0; s.b[0] = 0;
    if (FR_printNumF_ctx(cov_put, &s, n, radix, pad, prec, flags) != s.n) return "?";
    return s.b;
}
static const char *covD(s32 n, int pad)
{
    static cov_buf s;
    s.n = 0; s.b[0] = 0;
    if (FR_printNumD_ctx(cov_put, &s, n, pad) != s.n) return "?";
    return s.b;
}
static const char *covH(u32 n, int digits, int prefix)
{
    static cov_buf s;
    s.n = 0; s.b[0] = 0;
    if (FR_printNumH_ctx(cov_put, &s, n, digits, prefix) != s.n) return "?";
    return s.b;
}

int test_cov_print_ctx() {
    cov_buf s;
    /* #20: radix 29..31 near 1.0 (32-bit split path) */
    if (strcmp(covF(483183820, 29, 0, 4, 0), "0.8999")) return TEST_FAIL;
    if (strcmp(covF(1932735283, 31, 0, 4, 0), "0.8999")) return TEST_FAIL;
    if (strcmp(covF(1610612736, 31, 0, 4, 0), "0.7500")) return TEST_FAIL;
    /* #20: INT32_MIN in both printers */
    if (strcmp(covD((s32)0x80000000, 0), "-2147483648")) return TEST_FAIL;
    if (strcmp(covF((s32)0x80000000, 31, 0, 2, 0), "-1.00")) return TEST_FAIL;
    /* rounding: carry into the integer part, carry stopping at a digit
     * below 9, no carry, tie away from zero, radix 0 (nothing to round) */
    if (strcmp(covF(654705, 16, 0, 1, FR_PRINT_ROUND), "10.0")) return TEST_FAIL;
    if (strcmp(covF(-655098, 16, 7, 2, FR_PRINT_ROUND), " -10.00")) return TEST_FAIL;
    if (strcmp(covF(FR_NUM(1, 2994, 4, 16), 16, 0, 2, FR_PRINT_ROUND), "1.30")) return TEST_FAIL;
    if (strcmp(covF(FR_NUM(1, 25, 2, 16), 16, 0, 1, FR_PRINT_ROUND), "1.3")) return TEST_FAIL;
    if (strcmp(covF(-180224, 16, 0, 3, FR_PRINT_ROUND), "-2.750")) return TEST_FAIL;
    if (strcmp(covF(163840, 16, 0, 0, FR_PRINT_ROUND), "3")) return TEST_FAIL;
    if (strcmp(covF(-7, 0, 0, 2, FR_PRINT_ROUND), "-7.00")) return TEST_FAIL;
    if (strcmp(covF(163840, 16, 0, 0, 0), "2")) return TEST_FAIL;
    /* padding, negative pad / prec */
    if (strcmp(covF(-180224, 16, 8, 2, 0), "   -2.75")) return TEST_FAIL;
    if (strcmp(covF(-180224, 16, -5, -1, 0), "-2")) return TEST_FAIL;
    if (strcmp(covD(-7, 4), "  -7")) return TEST_FAIL;
    if (strcmp(covD(0, 0), "0")) return TEST_FAIL;
    /* hex: no leading zeros, zero-padded, more than 8 digits */
    if (strcmp(covH(0x1234, 0, 1), "0x1234")) return TEST_FAIL;
    if (strcmp(covH(0, 0, 0), "0")) return TEST_FAIL;
    if (strcmp(covH(0xab, 10, 0), "00000000ab")) return TEST_FAIL;
    if (strcmp(covH(0xffffffffu, 2, 0), "ffffffff")) return TEST_FAIL;
    /* bad arguments: -1, nothing written */
    s.n = 0;
    if (FR_printNumF_ctx(NULL, &s, 1, 16, 0, 2, 0) != -1) return TEST_FAIL;
    if (FR_printNumF_ctx(cov_put, &s, 1, 32, 0, 2, 0) != -1) return TEST_FAIL;
    if (FR_printNumF_ctx(cov_put, &s, 1, -1, 0, 2, 0) != -1) return TEST_FAIL;
    if (FR_printNumF_ctx(cov_put, &s, 1, 16, 0, 0x7fffffff, 0) != -1) return TEST_FAIL;
    if (FR_printNumD_ctx(NULL, &s, 1, 0) != -1) return TEST_FAIL;
    if (FR_printNumH_ctx(NULL, &s, 1, 0, 0) != -1) return TEST_FAIL;
    if (FR_printNumH_ctx(cov_put, &s, 1, 0x7fffffff, 0) != -1) return TEST_FAIL;
    if (s.n != 0) return TEST_FAIL;
    if (FR_printNumF(NULL, 1, 16, 0, 2) != -1) return TEST_FAIL;
    if (FR_printNumD(NULL, 1, 0) != -1) return TEST_FAIL;
    if (FR_printNumH(NULL, 1, 0) != -1) return TEST_FAIL;
    if (FR_printNumF(cov_sink, 1, 40, 0, 2) != -1) return TEST_FAIL;
    /* the f(c) forms still print as before */
    if (FR_printNumD(cov_sink, -42, 5) != 5) return TEST_FAIL;
    if (FR_printNumH(cov_sink, 0x12ab, 1) != 2 + (int)(sizeof(int) * 2)) return TEST_FAIL;
    if (FR_printNumF(cov_sink, 205887, 16, 8, 5) != 8) return TEST_FAIL;
    /* FR_numstr: radix > 31 */
    if (FR_numstr("1", 32) != 0) return TEST_FAIL;
    if (FR_numstr("1", 31) != FR_OVERFLOW_POS) return TEST_FAIL;
    return TEST_PASS;
}

/* FR_hypot_fast8 with INT32_MIN: |x| = 2^31, the result saturates */
int test_cov_hypot_intmin() {
    if (FR_hypot_fast8((s32)0x80000000, 100) < 2140000000) return TEST_FAIL;
    if (FR_hypot_fast8(100, (s32)0x80000000) < 2140000000) return TEST_FAIL;
    return TEST_PASS;
}

/* fr_wave_noise -32768 clamp; fr_adsr_step defensive arms */
int test_cov_noise_adsr_edges() {
    fr_adsr_t env;
    u32 st = 2;  /* lsb 0 -> state 1 -> top bits 0 -> v = -32768 -> clamp */
    if (fr_wave_noise(&st) != -32767) return TEST_FAIL;

    /* idle envelope with no trigger returns 0 */
    fr_adsr_init(&env, 10, 10, 16384, 10);
    if (fr_adsr_step(&env) != 0) return TEST_FAIL;

    /* defensive default: unknown state value (struct is caller-owned) */
    env.state = 99;
    if (fr_adsr_step(&env) != 0) return TEST_FAIL;

    /* defensive out<0 clamp: force a negative level mid-attack */
    fr_adsr_init(&env, 65535, 0, 16384, 0);
    env.state = FR_ADSR_ATTACK;
    env.level = -(1 << 28);
    if (fr_adsr_step(&env) != 0) return TEST_FAIL;
    return TEST_PASS;
}

/*-----------------------------------------------------------------------
 * Regression tests: GitHub code scanning (AI Scan) alerts #9-#12, and
 * the same INT32_MIN negation in sibling functions. The value checks pin
 * the correct results; the out-of-bounds read and the signed overflows
 * themselves are caught when this suite runs under the sanitizer CI job
 * (overflow-tests).
 */
/* #9: odd multiples of 45 deg read gFR_TAN_TAB_O[65] (table has 65 entries),
 * in fr_tan_bam and in the duplicated lookup in fr_tan. */
int test_scan_tan_octant_boundary() {
    if (fr_tan_bam(0x2000) !=  FR_TRIG_ONE) return TEST_FAIL;   /*  45 deg */
    if (fr_tan_bam(0x6000) != -FR_TRIG_ONE) return TEST_FAIL;   /* 135 deg */
    if (fr_tan_bam(0xA000) !=  FR_TRIG_ONE) return TEST_FAIL;   /* 225 deg */
    if (fr_tan_bam(0xE000) != -FR_TRIG_ONE) return TEST_FAIL;   /* 315 deg */
    if (fr_rad_to_bam(51472, 16) != 0x2000) return TEST_FAIL;   /* pi/4 at r16 */
    if (fr_tan(51472, 16)  !=  FR_TRIG_ONE) return TEST_FAIL;
    if (fr_tan(-51472, 16) != -FR_TRIG_ONE) return TEST_FAIL;
    return TEST_PASS;
}

/* #10: |INT32_MIN| overflowed; the normalisation loop could hang, or an
 * angle outside [-pi, pi] came back. */
int test_scan_atan2_int32_min() {
    static const s32 v[] = { INT32_MIN, INT32_MIN + 1, -1, 1, INT32_MAX };
    const s32 pi = FR_atan2(0, -1, 16);
    int i, j;
    if (FR_atan2(INT32_MIN, INT32_MIN, 16) != FR_atan2(-1, -1, 16)) return TEST_FAIL; /* -3pi/4 */
    if (FR_atan2(INT32_MIN, 1, 16) != FR_atan2(-1, 0, 16)) return TEST_FAIL;          /* -pi/2  */
    if (FR_atan2(1, INT32_MIN, 16) != pi) return TEST_FAIL;                           /*  pi    */
    if (!near_s32(FR_atan2(INT32_MIN, INT32_MAX, 16), -51472, 2)) return TEST_FAIL;   /* -pi/4  */
    if (!near_s32(FR_atan2(INT32_MAX, INT32_MIN, 16), 154416, 2)) return TEST_FAIL;   /* 3pi/4  */
    for (i = 0; i < 5; i++)
        for (j = 0; j < 5; j++) {
            s32 a = FR_atan2(v[i], v[j], 16);
            if (a < -pi || a > pi) return TEST_FAIL;
        }
    return TEST_PASS;
}

/* FR_atan2 (table version): odd in y at every output radix, because the
 * radix change is done on the magnitude before the sign; and monotonic in
 * y across the 45-degree fold, where the two octants meet. */
int test_atan2_odd_symmetry() {
    static const u16 radix[] = { 0, 3, 8, 14, 16, 20, 24 };
    s32 y, x, prev;
    int r;
    for (r = 0; r < 7; r++)
        for (y = -300; y <= 300; y += 7)
            for (x = -300; x <= 300; x += 11)
                if (FR_atan2(-y, x, radix[r]) != -FR_atan2(y, x, radix[r]))
                    return TEST_FAIL;
    if (FR_atan2(INT32_MAX, 5, 16) != -FR_atan2(-INT32_MAX, 5, 16)) return TEST_FAIL;
    prev = FR_atan2(0, 1000, 16);
    for (y = 1; y <= 3000; y++) {
        s32 a = FR_atan2(y, 1000, 16);
        if (a < prev) return TEST_FAIL;
        prev = a;
    }
    if (FR_atan2(1000, 1000, 16) != 51472) return TEST_FAIL;   /* pi/4 exact */
    return TEST_PASS;
}

/* #11: 360 << radix overflowed s32 for radix >= 23 (a zero divisor at
 * radix 29-30). High radix must match radix 16 for the same angle, and
 * poles are resolved at the caller's full precision. */
int test_scan_tan_deg_high_radix() {
    const s32 t1 = fr_tan_deg(65536, 16);                       /* tan(1 deg) */
    u16 r;
    for (r = 23; r <= 30; r++) {
        s32 one = (s32)1 << r;
        if (fr_tan_deg(one, r)  !=  t1) return TEST_FAIL;
        if (fr_tan_deg(-one, r) != -t1) return TEST_FAIL;
    }
    if (fr_tan_deg((s32)45 << 25, 25)    !=  FR_TRIG_ONE) return TEST_FAIL;
    if (fr_tan_deg(-((s32)45 << 25), 25) != -FR_TRIG_ONE) return TEST_FAIL;
    if (fr_tan_deg(INT32_MIN, 23) != fr_tan_deg(-256 * 65536, 16)) return TEST_FAIL; /* -256 deg */
    if (fr_tan_deg((s32)90 << 23, 23)       !=  FR_TRIG_MAXVAL) return TEST_FAIL;
    if (fr_tan_deg(((s32)90 << 23) + 1, 23) != -FR_TRIG_MAXVAL) return TEST_FAIL; /* just past +90 */
    if (fr_tan_deg(-((s32)90 << 23), 23)    != -FR_TRIG_MAXVAL) return TEST_FAIL;
    if (fr_tan_deg((s32)90 << 24, 24)       !=  FR_TRIG_MAXVAL) return TEST_FAIL;
    /* radix <= 22 reduces with % now, not by negating: -32768 deg == -8 deg */
    if (fr_tan_deg(INT32_MIN, 16) != fr_tan_deg(-8 * 65536, 16)) return TEST_FAIL;
    return TEST_PASS;
}

/* #12: overflowing input wrapped (often to 0); it now saturates, as
 * fr_mul_sat does, and in-range values are unchanged. */
int test_scan_numstr_saturation() {
    if (FR_numstr("4294967296", 0)           != FR_OVERFLOW_POS) return TEST_FAIL;
    if (FR_numstr("65536", 16)               != FR_OVERFLOW_POS) return TEST_FAIL;
    if (FR_numstr("-65536", 16)              != FR_OVERFLOW_NEG) return TEST_FAIL;
    if (FR_numstr("32768", 16)               != FR_OVERFLOW_POS) return TEST_FAIL;
    if (FR_numstr("-32768.00001", 16)        != FR_OVERFLOW_NEG) return TEST_FAIL;
    if (FR_numstr("2147483648", 0)           != FR_OVERFLOW_POS) return TEST_FAIL;
    if (FR_numstr("-2147483649", 0)          != FR_OVERFLOW_NEG) return TEST_FAIL;
    if (FR_numstr("99999999999999999999", 0) != FR_OVERFLOW_POS) return TEST_FAIL;
    if (FR_numstr("1", 31)                   != FR_OVERFLOW_POS) return TEST_FAIL;
    /* exact boundaries are still representable */
    if (FR_numstr("2147483647", 0)  != INT32_MAX)  return TEST_FAIL;
    if (FR_numstr("-2147483648", 0) != INT32_MIN)  return TEST_FAIL;
    if (FR_numstr("-32768", 16)     != INT32_MIN)  return TEST_FAIL;
    if (FR_numstr("32767.99998", 16) != 2147483646) return TEST_FAIL;
    if (FR_numstr("-1", 31)         != INT32_MIN)  return TEST_FAIL;
    if (FR_numstr("0.5", 31)        != 1073741824) return TEST_FAIL;
    if (FR_numstr("3.14159", 16)    != 205887)     return TEST_FAIL;
    if (FR_numstr("-0", 16)         != 0)          return TEST_FAIL;
    return TEST_PASS;
}

/* Same class as #10, found by the sanitizer: -INT32_MIN in fr_sin_deg
 * (wrong sign), fr_cos_deg, fr_sin, fr_cos, fr_tan, fr_rad_to_bam and
 * FR_pow2. */
int test_scan_int32_min_siblings() {
    /* INT32_MIN at r16 = -32768 deg == -8 deg (mod 360) */
    if (fr_sin_deg(INT32_MIN, 16) != fr_sin_deg(-8 * 65536, 16)) return TEST_FAIL;
    if (fr_sin_deg(INT32_MIN, 16) >= 0) return TEST_FAIL;     /* was +9118 */
    if (fr_cos_deg(INT32_MIN, 16) != fr_cos_deg(-8 * 65536, 16)) return TEST_FAIL;
    /* radians: INT32_MIN agrees with its neighbour INT32_MIN + 1 */
    if (!near_s32(fr_sin(INT32_MIN, 16), fr_sin(INT32_MIN + 1, 16), 8))  return TEST_FAIL;
    if (!near_s32(fr_cos(INT32_MIN, 16), fr_cos(INT32_MIN + 1, 16), 8))  return TEST_FAIL;
    if (!near_s32(fr_tan(INT32_MIN, 16), fr_tan(INT32_MIN + 1, 16), 64)) return TEST_FAIL;
    if ((u16)(fr_rad_to_bam(INT32_MIN + 1, 16) - fr_rad_to_bam(INT32_MIN, 16)) > 1u)
        return TEST_FAIL;
    /* 2^(INT32_MIN at radix r): underflows to 0, except 2^-2 at r30 */
    if (FR_pow2(INT32_MIN, 0)  != 0) return TEST_FAIL;
    if (FR_pow2(INT32_MIN, 16) != 0) return TEST_FAIL;
    if (FR_pow2(INT32_MIN, 30) != (s32)1 << 28) return TEST_FAIL;
    /* -29.5: integer part 29 passes the early return, then sh = 30 underflows */
    if (FR_pow2(-(29 * 65536 + 32768), 16) != 0) return TEST_FAIL;
    return TEST_PASS;
}

/*-----------------------------------------------------------------------
 * Regression tests for the range and accuracy fixes found by the
 * every-input sweeps (tests/test_exhaustive.c). Expected values are
 * round(exact * 65536) computed in 40-digit arithmetic.
 */
static int near_rel(s32 got, double want, double rel)
{
    double d = (double)got - want;
    if (d < 0) d = -d;
    return d <= rel * (want < 0 ? -want : want);
}

/* Angles whose r16 form does not fit in s32 (radix < 16), and large
 * angles at r16, are reduced exactly (2*pi to 64 bits / 360 exactly). */
int test_angle_range_reduction() {
    if (!near_s32(fr_sin(32767, 0), 12288, 8)) return TEST_FAIL;           /* sin(32767 rad) */
    if (!near_s32(fr_sin(INT32_MAX, 0), -47508, 8)) return TEST_FAIL;      /* sin(2^31-1 rad) */
    if (!near_s32(fr_sin(-32767, 0), -12288, 8)) return TEST_FAIL;
    if (!near_s32(fr_cos(INT32_MAX, 16), 24442, 8)) return TEST_FAIL;      /* drift-free at r16 */
    if (fr_rad_to_bam(INT32_MAX, 0) != fr_rad_to_bam(INT32_MAX - 1, 0) &&
        (u16)(fr_rad_to_bam(INT32_MAX, 0) - fr_rad_to_bam(INT32_MAX - 1, 0)) > 10431u)
        return TEST_FAIL;
    /* degrees, radix 1..15: reduced mod 360 at the caller's radix */
    if (fr_cos_deg(40000 << 3, 3) != fr_cos_deg(40 << 3, 3)) return TEST_FAIL;
    if (fr_sin_deg(-(40000 << 3), 3) != fr_sin_deg(-(40 << 3), 3)) return TEST_FAIL;
    if (fr_deg_to_bam(INT32_MAX, 15) != fr_deg_to_bam(INT32_MAX % (360 << 15), 15)) return TEST_FAIL;
    /* radix 0 (integer degrees), beyond the FR_DEG2BAM_I range */
    if (fr_cos_deg(40000, 0) != fr_cos_deg(40, 0)) return TEST_FAIL;
    if (!near_s32(fr_cos_deg(40000, 0), 50203, 8)) return TEST_FAIL;
    if (fr_sin_deg(INT32_MIN, 0) != fr_sin_deg(INT32_MIN % 360, 0)) return TEST_FAIL;
    if (FR_TanI(INT32_MAX) != FR_TanI(INT32_MAX % 180)) return TEST_FAIL;
    /* FR_DEG2BAM_I: same result as before for |deg| < 2^15, valid to 2^18 */
    if (FR_DEG2BAM_I(45) != 0x2000 || FR_DEG2BAM_I(-90) != 0xC000) return TEST_FAIL;
    if (FR_DEG2BAM_I(262143) != FR_DEG2BAM_I(262143 % 360)) return TEST_FAIL;
    return TEST_PASS;
}

/* tan near its poles: cot of the exact distance (was up to 70% off in
 * fr_tan_deg, 0.58% in fr_tan_bam). */
int test_tan_near_pole() {
    if (!near_rel(fr_tan_deg(5897585, 16), 375699995.0, 5e-4)) return TEST_FAIL;  /* 89.99 deg */
    if (!near_rel(fr_tan_deg(-5897585, 16), -375699995.0, 5e-4)) return TEST_FAIL;
    if (!near_rel(FR_TanI(89), 3754555.0, 5e-4)) return TEST_FAIL;
    if (!near_rel(FR_TanI(-89), -3754555.0, 5e-4)) return TEST_FAIL;
    if (!near_rel(FR_TanI(91), -3754555.0, 5e-4)) return TEST_FAIL;               /* past the pole */
    if (!near_rel(fr_tan_bam(0x3FFF), 683565273.0, 5e-4)) return TEST_FAIL;
    if (!near_rel(fr_tan(102937, 16), 640268433.0, 5e-4)) return TEST_FAIL;        /* 1.5707 rad */
    if (fr_tan(102944, 16) >= 0) return TEST_FAIL;          /* just past pi/2: -> -inf */
    if (fr_tan_deg(90 << 16, 16) != FR_TRIG_MAXVAL) return TEST_FAIL;
    if (fr_tan_deg(((s32)90 << 16) + 1, 16) >= -(s32)(1 << 28)) return TEST_FAIL;
    return TEST_PASS;
}

/* pow2/exp at low radix (the result used to go through r16 and overflow),
 * and exponents that do not fit in s32. */
int test_pow_range() {
    if (FR_pow2(20, 0) != 1048576) return TEST_FAIL;          /* was 0 */
    if (FR_pow2(30, 0) != (s32)1 << 30) return TEST_FAIL;     /* was FR_OVERFLOW_POS */
    if (FR_pow2(31, 0) != FR_OVERFLOW_POS) return TEST_FAIL;
    if (FR_pow2(15 << 4, 4) != (s32)1 << 19) return TEST_FAIL;
    if (FR_pow2((s32)15 << 16, 16) != FR_OVERFLOW_POS) return TEST_FAIL;   /* was INT32_MIN */
    if (FR_pow2((s32)14 << 17, 17) != FR_OVERFLOW_POS) return TEST_FAIL;
    if (FR_EXP(INT32_MIN, 0) != 0) return TEST_FAIL;          /* was FR_OVERFLOW_POS */
    if (FR_EXP(INT32_MAX, 0) != FR_OVERFLOW_POS) return TEST_FAIL;
    if (FR_POW10(INT32_MIN, 4) != 0) return TEST_FAIL;
    if (FR_EXP_FAST(INT32_MIN, 0) != 0) return TEST_FAIL;
    if (FR_EXP_FAST(INT32_MAX, 0) != FR_OVERFLOW_POS) return TEST_FAIL;
    if (FR_POW10_FAST(-0x30000000, 0) != 0) return TEST_FAIL;
    if (FR_POW10_FAST(0x30000000, 0) != FR_OVERFLOW_POS) return TEST_FAIL;
    if (FR_EXP(65536, 16) != FR_pow2(fr_pow2_arg_k28(65536, FR_kLOG2E_28), 16)) return TEST_FAIL;
    if (fr_pow2_arg_k28(65536, FR_kLOG2E_28) != FR_MULK28(65536, FR_kLOG2E_28)) return TEST_FAIL;
    return TEST_PASS;
}

/* Sentinels and edges: acos/asin at INT32_MIN, ln/log10 of x <= 0,
 * hypot results beyond s32. */
int test_edge_sentinels() {
    if (FR_acos(INT32_MIN, 16, 16) != FR_acos(-65536, 16, 16)) return TEST_FAIL;  /* pi */
    if (FR_asin(INT32_MIN, 16, 16) != FR_asin(-65536, 16, 16)) return TEST_FAIL;  /* -pi/2 */
    if (FR_acos(INT32_MIN, 0, 16) != FR_acos(-1, 0, 16)) return TEST_FAIL;
    if (FR_ln(0, 16, 16) != FR_LOG2MIN) return TEST_FAIL;
    if (FR_ln(-5, 16, 16) != FR_LOG2MIN) return TEST_FAIL;
    if (FR_log10(0, 16, 16) != FR_LOG2MIN) return TEST_FAIL;
    if (FR_log10(INT32_MIN, 8, 16) != FR_LOG2MIN) return TEST_FAIL;
    if (FR_hypot(INT32_MAX, INT32_MAX, 16) != FR_OVERFLOW_POS) return TEST_FAIL;
    if (FR_hypot(INT32_MIN, 0, 16) != FR_OVERFLOW_POS) return TEST_FAIL;       /* 2^31 */
    if (FR_hypot(INT32_MAX, 0, 16) != INT32_MAX) return TEST_FAIL;
    if (FR_hypot_fast8(INT32_MIN, INT32_MIN) != FR_OVERFLOW_POS) return TEST_FAIL;
    if (FR_hypot_fast8(INT32_MAX, 0) < 2140000000) return TEST_FAIL;
    if (!near_rel(FR_hypot_fast8(3 << 16, 4 << 16), 5 << 16, 0.0015)) return TEST_FAIL;
    return TEST_PASS;
}

/* Default crest is exact ±FR_TRIG_ONE (±65536). With FR_TRIG_S16_SAFE the
 * crest is 65534 so (s16)(x >> 1) does not wrap. Return type stays s15.16.
 */
int test_trig_exact_codes() {
#ifdef FR_TRIG_S16_SAFE
    const s32 peak = 65534;
    const s16 pos_s16 = 32767;
    const s16 neg_s16 = -32767;
#else
    const s32 peak = FR_TRIG_ONE;     /* 65536 */
    /* (s16)(65536 >> 1) wraps to -32768; -65536 >> 1 is already -32768. */
    const s16 pos_s16 = (s16)-32768;
    const s16 neg_s16 = (s16)-32768;
#endif
    int bam;

    if (fr_sin_bam(0)      != 0)     return TEST_FAIL;
    if (fr_sin_bam(0x4000) != peak)  return TEST_FAIL;
    if (fr_sin_bam(0x8000) != 0)     return TEST_FAIL;
    if (fr_sin_bam(0xC000) != -peak) return TEST_FAIL;

    if (fr_cos_bam(0)      != peak)  return TEST_FAIL;
    if (fr_cos_bam(0x4000) != 0)     return TEST_FAIL;
    if (fr_cos_bam(0x8000) != -peak) return TEST_FAIL;
    if (fr_cos_bam(0xC000) != 0)     return TEST_FAIL;

    /* Wrappers that return the crest without a table walk. */
    if (fr_cos(0, 16) != peak) return TEST_FAIL;
    if (fr_cos_deg(0, 16) != peak) return TEST_FAIL;
    if (fr_cos_deg(180 << 16, 16) != -peak) return TEST_FAIL;
    if (fr_sin_deg(90 << 16, 16) != peak) return TEST_FAIL;
    if (fr_sin_deg(((s32)-90) << 16, 16) != -peak) return TEST_FAIL;

    for (bam = 0; bam < 65536; bam++) {
        s32 v = fr_sin_bam((u16)bam);
        s32 sh = v >> 1;
        if (v > peak || v < -peak) return TEST_FAIL;
#ifdef FR_TRIG_S16_SAFE
        if (sh > 32767 || sh < -32767) return TEST_FAIL;
        if ((s16)sh != sh) return TEST_FAIL;
#else
        if (v == peak) {
            if ((s16)sh != pos_s16) return TEST_FAIL;
        } else if (v == -peak) {
            if ((s16)sh != neg_s16) return TEST_FAIL;
        } else if ((s16)sh != sh) {
            return TEST_FAIL;
        }
#endif

        v = fr_cos_bam((u16)bam);
        sh = v >> 1;
        if (v > peak || v < -peak) return TEST_FAIL;
#ifdef FR_TRIG_S16_SAFE
        if (sh > 32767 || sh < -32767) return TEST_FAIL;
        if ((s16)sh != sh) return TEST_FAIL;
#else
        if (v == peak) {
            if ((s16)sh != pos_s16) return TEST_FAIL;
        } else if (v == -peak) {
            if ((s16)sh != neg_s16) return TEST_FAIL;
        } else if ((s16)sh != sh) {
            return TEST_FAIL;
        }
#endif
    }

    /* 256-sample grid (waveform-synth style: phase step 256). */
    {
        u16 phase = 0;
        int i;
        for (i = 0; i < 256; i++) {
            s32 raw = fr_sin_bam(phase);
            s32 sh = raw >> 1;
            s16 stored = (s16)sh;
            if (i == 63 || i == 65) {
                if (raw != 65516 || stored != 32758) return TEST_FAIL;
            }
            if (i == 64) {
                if (raw != peak || stored != pos_s16) return TEST_FAIL;
            }
            if (i == 191 || i == 193) {
                if (raw != -65516 || stored != (s16)-32758) return TEST_FAIL;
            }
            if (i == 192) {
                if (raw != -peak || stored != neg_s16) return TEST_FAIL;
            }
            phase = (u16)(phase + 256);
        }
    }

    return TEST_PASS;
}

/* Reference shift-and-subtract isqrt64 for bit-exact parity checks */
static u32 ref_isqrt64_parity(uint64_t n) {
    uint64_t root = 0;
    uint64_t bit = (uint64_t)1 << 62;
    while (bit > n) bit >>= 2;
    while (bit != 0) {
        uint64_t trial = root + bit;
        if (n >= trial) {
            n -= trial;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    if (n > root) root++;
    return (u32)root;
}

/* Regression / parity test for CLZ bit-scan paths in sqrt, hypot, log, atan2 */
int test_clz_bitscan_parity(void) {
    u32 rng = 0x9e3779b9u;
    int k, i;
    u16 r;

    /* 1. FR_sqrt parity against reference across edges and all 2^k +/- 1 */
    if (FR_sqrt(-1, 16) != FR_DOMAIN_ERROR) return TEST_FAIL;
    if (FR_sqrt(INT32_MIN, 16) != FR_DOMAIN_ERROR) return TEST_FAIL;
    if (FR_sqrt(0, 16) != 0) return TEST_FAIL;

    for (r = 0; r <= 30; r++) {
        s32 edges[6] = { 0, 1, 2, 3, 4, INT32_MAX };
        for (i = 0; i < 6; i++) {
            s32 x = edges[i];
            s32 expected = (x == 0) ? 0 : (s32)ref_isqrt64_parity((uint64_t)(u32)x << r);
            if (FR_sqrt(x, r) != expected) return TEST_FAIL;
        }
        for (k = 0; k <= 30; k++) {
            u32 p2 = (u32)1 << k;
            u32 cands[3];
            int c;
            cands[0] = (p2 > 1u) ? (p2 - 1u) : 1u;
            cands[1] = p2;
            cands[2] = (p2 < 0x7fffffffu) ? (p2 + 1u) : 0x7fffffffu;
            for (c = 0; c < 3; c++) {
                s32 expected = (s32)ref_isqrt64_parity((uint64_t)cands[c] << r);
                if (FR_sqrt((s32)cands[c], r) != expected) return TEST_FAIL;
            }
        }
    }

    /* Seeded PRNG sweep covering every MSB position for FR_sqrt */
    for (i = 0; i < 4096; i++) {
        u32 bits, val;
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        bits = rng % 31u;
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        val = ((u32)1 << bits) | (rng & (((u32)1 << bits) - 1u));
        r = (u16)(rng % 31u);
        if (FR_sqrt((s32)val, r) != (s32)ref_isqrt64_parity((uint64_t)val << r))
            return TEST_FAIL;
    }

    /* 2. FR_hypot parity across edges (including 0 and INT32_MIN) and 64-bit range */
    {
        static const s32 hvals[] = {
            0, 1, -1, 2, 3, 4, 32767, 32768, 65535, 65536,
            (s32)0x3fffffff, (s32)0x40000000, INT32_MAX, INT32_MIN
        };
        int nvals = (int)(sizeof(hvals) / sizeof(hvals[0]));
        int a, b;
        for (a = 0; a < nvals; a++) {
            for (b = 0; b < nvals; b++) {
                uint64_t xx = (uint64_t)((int64_t)hvals[a] * (int64_t)hvals[a]);
                uint64_t yy = (uint64_t)((int64_t)hvals[b] * (int64_t)hvals[b]);
                u32 d = ref_isqrt64_parity(xx + yy);
                s32 expected = (d > 0x7fffffffu) ? FR_OVERFLOW_POS : (s32)d;
                if (FR_hypot(hvals[a], hvals[b], 16) != expected)
                    return TEST_FAIL;
            }
        }
    }
    for (i = 0; i < 2048; i++) {
        u32 ba, bb, va, vb;
        s32 x, y;
        uint64_t xx, yy;
        u32 d;
        s32 expected;
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        ba = rng % 31u;
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        va = ((u32)1 << ba) | (rng & (((u32)1 << ba) - 1u));
        x = (rng & 0x80000000u) ? -(s32)va : (s32)va;
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        bb = rng % 31u;
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        vb = ((u32)1 << bb) | (rng & (((u32)1 << bb) - 1u));
        y = (rng & 0x80000000u) ? -(s32)vb : (s32)vb;
        xx = (uint64_t)((int64_t)x * (int64_t)x);
        yy = (uint64_t)((int64_t)y * (int64_t)y);
        d = ref_isqrt64_parity(xx + yy);
        expected = (d > 0x7fffffffu) ? FR_OVERFLOW_POS : (s32)d;
        if (FR_hypot(x, y, 16) != expected) return TEST_FAIL;
    }

    /* 3. FR_log2 / FR_ln / FR_log10 exact power-of-2 & shift-invariance across MSB 0..30 */
    if (FR_log2(0, 16, 16) != FR_LOG2MIN) return TEST_FAIL;
    if (FR_log2(-1, 16, 16) != FR_LOG2MIN) return TEST_FAIL;
    if (FR_log2(INT32_MIN, 16, 16) != FR_LOG2MIN) return TEST_FAIL;

    for (k = 0; k <= 30; k++) {
        s32 p2 = (s32)((u32)1 << k);
        for (r = 0; r <= 31; r++) {
            s32 expected_r16 = ((s32)k - (s32)r) * 65536;
            if (FR_log2(p2, r, 16) != expected_r16) return TEST_FAIL;
        }
    }
    /* Shifting x and radix by the same amount must produce identical output */
    for (i = 0; i < 256; i++) {
        u32 base = (u32)(i + 1);
        int sh;
        s32 base_l2 = FR_log2((s32)base, 0, 16);
        s32 base_ln = FR_ln((s32)base, 0, 16);
        s32 base_l10 = FR_log10((s32)base, 0, 16);
        for (sh = 1; sh <= 22; sh++) {
            s32 shifted = (s32)(base << sh);
            if (FR_log2(shifted, (u16)sh, 16) != base_l2) return TEST_FAIL;
            if (FR_ln(shifted, (u16)sh, 16) != base_ln) return TEST_FAIL;
            if (FR_log10(shifted, (u16)sh, 16) != base_l10) return TEST_FAIL;
        }
    }
    /* Check bit-30 boundary (2^30 - 1, 2^30, 2^30 + 1, INT32_MAX) */
    {
        s32 a = FR_log2(0x3fffffff, 16, 16);
        s32 b = FR_log2(0x40000000, 16, 16);
        s32 c = FR_log2(0x40000001, 16, 16);
        s32 d = FR_log2(INT32_MAX, 16, 16);
        if (!(a <= b && b <= c && c <= d)) return TEST_FAIL;
        if (b != 14 * 65536) return TEST_FAIL;
    }

    /* 4. FR_atan2 / FR_atan scale-invariance across mx < 2^15, [2^15, 2^16), >= 2^16 */
    {
        static const s32 pairs[][2] = {
            { 1, 1 }, { 1, 2 }, { 2, 1 }, { 3, 5 }, { 7, 11 },
            { 13, 31 }, { 100, 257 }, { 511, 513 }, { 1023, 2049 },
            { 32767, 16384 }, { 32768, 16384 }, { 32769, 16384 },
            { 65535, 32768 }, { 65536, 32768 }, { 65537, 32768 }
        };
        int np = (int)(sizeof(pairs) / sizeof(pairs[0]));
        for (i = 0; i < np; i++) {
            s32 y0 = pairs[i][0];
            s32 x0 = pairs[i][1];
            s32 ref_pp = FR_atan2(y0, x0, 16);
            s32 ref_pn = FR_atan2(y0, -x0, 16);
            s32 ref_np = FR_atan2(-y0, x0, 16);
            s32 ref_nn = FR_atan2(-y0, -x0, 16);
            int sh;
            for (sh = 1; sh <= 14; sh++) {
                if ((uint64_t)(u32)y0 << sh > (uint64_t)INT32_MAX) break;
                if ((uint64_t)(u32)x0 << sh > (uint64_t)INT32_MAX) break;
                {
                    s32 ys = (s32)((u32)y0 << sh);
                    s32 xs = (s32)((u32)x0 << sh);
                    if (FR_atan2(ys, xs, 16) != ref_pp) return TEST_FAIL;
                    if (FR_atan2(ys, -xs, 16) != ref_pn) return TEST_FAIL;
                    if (FR_atan2(-ys, xs, 16) != ref_np) return TEST_FAIL;
                    if (FR_atan2(-ys, -xs, 16) != ref_nn) return TEST_FAIL;
                }
            }
        }
        /* FR_atan consistency with FR_atan2(x, 1 << r, out_r) across radices */
        for (r = 0; r <= 30; r++) {
            s32 one = (s32)((u32)1 << r);
            if (FR_atan(one, r, 16) != FR_atan2(one, one, 16)) return TEST_FAIL;
            if (FR_atan(-one, r, 16) != FR_atan2(-one, one, 16)) return TEST_FAIL;
        }
    }

    return TEST_PASS;
}

/* Main test runner */
int main() {
    printf("\n=== FR_Math Full Coverage Test Suite ===\n\n");
    
    printf("Fixed Point Multiplication:\n");
    RUN_TEST(test_fixmuls);
    RUN_TEST(test_fixmulsat);
    RUN_TEST(test_fixaddsat);
    RUN_TEST(test_sat_family);

    printf("\nDivision & Modulo:\n");
    RUN_TEST(test_div);
    
    printf("\nTrigonometry (Complete):\n");
    RUN_TEST(test_trig_complete);
    RUN_TEST(test_tan_bam);
    RUN_TEST(test_inverse_trig);
    
    printf("\nLogarithms & Powers (Complete):\n");
    RUN_TEST(test_log_complete);
    RUN_TEST(test_pow2_complete);
    
    printf("\nMacros & Edge Cases:\n");
    RUN_TEST(test_macros_complete);
    
    printf("\nConstants:\n");
    RUN_TEST(test_constants_complete);
    
    printf("\nPrint Functions:\n");
    RUN_TEST(test_print_complete);

    printf("\nSqrt and Hypot (v2):\n");
    RUN_TEST(test_sqrt_hypot);

    printf("\nRadian-native trig (v2):\n");
    RUN_TEST(test_radian_trig);

    printf("\nExact trig codes (s15.16):\n");
    RUN_TEST(test_trig_exact_codes);

    printf("\nWave Generators (v2):\n");
    RUN_TEST(test_waves);

    printf("\nADSR Envelope (v2):\n");
    RUN_TEST(test_adsr);

    printf("\nMulti-Radix Log Accuracy:\n");
    RUN_TEST(test_log_multiradix);

    printf("\nDivision Rounding:\n");
    RUN_TEST(test_div_rounding);

    printf("\nDark-Corner Edge Branches:\n");
    RUN_TEST(test_edge_branches);

    printf("\nBranch-Coverage Completion:\n");
    RUN_TEST(test_cov_radian_reduction);
    RUN_TEST(test_cov_deg_to_bam_reduction);
    RUN_TEST(test_cov_deg_trig_paths);
    RUN_TEST(test_cov_tan_deg_pole_bam);
    RUN_TEST(test_cov_addsat_neg_overflow);
    RUN_TEST(test_cov_invtrig_radix_arms);
    RUN_TEST(test_cov_atan2_radix_arms);
    RUN_TEST(test_cov_pow2_print_numstr);
    RUN_TEST(test_cov_print_ctx);
    RUN_TEST(test_cov_hypot_intmin);
    RUN_TEST(test_cov_noise_adsr_edges);

    printf("\n--- Code scanning regressions ---\n");
    RUN_TEST(test_scan_tan_octant_boundary);
    RUN_TEST(test_scan_atan2_int32_min);
    RUN_TEST(test_atan2_odd_symmetry);
    RUN_TEST(test_scan_tan_deg_high_radix);
    RUN_TEST(test_scan_numstr_saturation);
    RUN_TEST(test_scan_int32_min_siblings);

    printf("\n--- Every-input sweep regressions ---\n");
    RUN_TEST(test_angle_range_reduction);
    RUN_TEST(test_tan_near_pole);
    RUN_TEST(test_pow_range);
    RUN_TEST(test_edge_sentinels);
    RUN_TEST(test_clz_bitscan_parity);

    printf("\n=== Test Summary ===\n");
    printf("Total: %d, Passed: %d, Failed: %d\n", 
           test_count, test_count - fail_count, fail_count);
    
    return fail_count > 0 ? 1 : 0;
}

/* Re-enable warnings */
#ifdef __clang__
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif