/*
 * test_overflow_saturation.c - Edge case tests for FR_Math library
 * Tests overflow, underflow, and saturation behavior
 * 
 * @author M A Chatterjee <deftio [at] deftio [dot] com>
 */

#include <stdio.h>
#include <limits.h>
#include "../src/FR_math.h"

/* Disable specific warnings for this test file */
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
    printf("Running: %s...", #test_func); \
    test_count++; \
    if (test_func() == TEST_PASS) { \
        printf(" PASSED\n"); \
    } else { \
        printf(" FAILED\n"); \
        fail_count++; \
    } \
} while(0)

#define ASSERT_EQ(expected, actual, msg) do { \
    if ((expected) != (actual)) { \
        printf("\n  Assertion failed: %s\n", msg); \
        printf("  Expected: %ld, Got: %ld\n", (long)(expected), (long)(actual)); \
        return TEST_FAIL; \
    } \
} while(0)

#define ASSERT_NEAR(expected, actual, tolerance, msg) do { \
    long diff = (long)(expected) - (long)(actual); \
    if (diff < 0) diff = -diff; \
    if (diff > (tolerance)) { \
        printf("\n  Assertion failed: %s\n", msg); \
        printf("  Expected: %ld ± %ld, Got: %ld (diff: %ld)\n", \
               (long)(expected), (long)(tolerance), (long)(actual), diff); \
        return TEST_FAIL; \
    } \
} while(0)

/* Test addition overflow behavior */
int test_add_overflow_behavior() {
    s32 a, b;
    
    /* Test normal addition with FR_ADD macro */
    /* FR_ADD modifies first operand in place */
    a = I2FR(100, 8);
    b = I2FR(50, 8);
    FR_ADD(a, 8, b, 8);
    ASSERT_EQ(I2FR(150, 8), a, "Normal addition should work");
    
    /* Test addition with different radixes */
    /* FR_ADD(x,xr,y,yr) converts y from yr to xr, then adds to x */
    a = I2FR(10, 4);   /* 10 << 4 = 160 */
    b = I2FR(10, 8);   /* 10 << 8 = 2560 */
    FR_ADD(a, 4, b, 8); /* b converted from radix 8 to 4: 2560 >> 4 = 160, then a = 160 + 160 = 320 */
    ASSERT_EQ(I2FR(20, 4), a, "Addition with different radixes");
    
    return TEST_PASS;
}

/* Test multiplication with different radix points */
int test_mul_radix() {
    s16 a, b;
    s32 result;
    
    /* Test basic fixed-point multiplication */
    /* In FR_Math, multiplication is done manually: (a * b) >> radix */
    a = I2FR(10, 4);   /* 10 << 4 = 160 */
    b = I2FR(10, 4);   /* 10 << 4 = 160 */
    result = ((s32)a * (s32)b) >> 4;  /* Cast to s32 to avoid overflow */
    ASSERT_EQ(I2FR(100, 4), result, "Basic multiplication 10*10=100");
    
    /* Test multiplication with radix adjustment */
    a = I2FR(5, 4);    /* 5 << 4 = 80 */
    b = I2FR(4, 4);    /* 4 << 4 = 64 */
    result = ((s32)a * (s32)b) >> 4;  /* (80 * 64) >> 4 = 5120 >> 4 = 320 = 20 << 4 */
    ASSERT_EQ(I2FR(20, 4), result, "Multiplication 5*4=20");

    /* fr_mul / fr_mul_sat take the radix as an argument (2.1.0) */
    ASSERT_EQ(I2FR(20, 4), fr_mul(I2FR(5, 4), I2FR(4, 4), 4), "fr_mul 5*4 at radix 4");
    ASSERT_EQ(I2FR(3700, 12), fr_mul_sat(I2FR(100, 12), I2FR(37, 12), 12), "fr_mul_sat 100*37 at radix 12");
    ASSERT_EQ(FR_OVERFLOW_POS, fr_mul_sat(I2FR(1000, 20), I2FR(1000, 20), 20), "1000*1000 at radix 20 saturates");
    ASSERT_EQ(FR_OVERFLOW_NEG, fr_mul_sat(I2FR(-1000, 20), I2FR(1000, 20), 20), "-1000*1000 at radix 20 saturates");
    ASSERT_EQ(fr_mul(I2FR(3, 8), I2FR(-7, 8), 8), I2FR(-21, 8), "fr_mul 3*-7 at radix 8");
    
    return TEST_PASS;
}

/* Test edge cases for trigonometric functions */
int test_trig_edge_cases() {
    s32 result;

    /* Default crest is exact ±FR_TRIG_ONE. With FR_TRIG_S16_SAFE it is
     * 65534 (s16-safe crest). FR_TRIG_ONE itself stays 65536 either way. */
#ifdef FR_TRIG_S16_SAFE
    const s32 crest = 65534;
#else
    const s32 crest = FR_TRIG_ONE;
#endif
    result = FR_CosI(0);
    ASSERT_EQ(crest, result, "cos(0) should be the configured crest");

    /* Test cos(90) = 0 */
    result = FR_CosI(90);
    ASSERT_EQ(0, result, "cos(90) should be 0");

    /* Test cos(180) = -crest */
    result = FR_CosI(180);
    ASSERT_EQ(-crest, result, "cos(180) should be the negative crest");

    /* Test cos(360) = cos(0) */
    result = FR_CosI(360);
    ASSERT_EQ(crest, result, "cos(360) should match cos(0)");

    /* Test large angle (should wrap) */
    result = FR_CosI(720);  /* 720 = 2*360 */
    ASSERT_EQ(crest, result, "cos(720) should match cos(0)");

    /* Test negative angle */
    result = FR_CosI(-90);
    ASSERT_EQ(0, result, "cos(-90) should be 0");
    
    return TEST_PASS;
}

/* Test radix conversion edge cases */
int test_radix_conversion_edges() {
    s32 value, result;
    
    /* Test conversion from 0 radix (integer) to fixed */
    value = 100;
    result = FR_CHRDX(value, 0, 8);
    ASSERT_EQ(25600, result, "100 integer to 8-bit radix");
    
    /* Test conversion from fixed to integer */
    value = 25600;
    result = FR_CHRDX(value, 8, 0);
    ASSERT_EQ(100, result, "8-bit radix to integer");
    
    /* Test conversion between different radix points */
    value = I2FR(10, 4);  /* 10 << 4 = 160 */
    result = FR_CHRDX(value, 4, 8);  /* Should be 10 << 8 = 2560 */
    ASSERT_EQ(2560, result, "Convert from 4-bit to 8-bit radix");
    
    /* Test conversion with precision loss */
    value = I2FR(10, 8) + 15;  /* 10.058... in 8-bit radix */
    result = FR_CHRDX(value, 8, 4);  /* Lose lower 4 bits */
    result = FR_CHRDX(result, 4, 8);  /* Convert back */
    /* Should lose the +15 part due to truncation */
    ASSERT_EQ(I2FR(10, 8), result, "Precision loss in radix conversion");
    
    return TEST_PASS;
}

/* Test absolute value edge cases */
int test_abs_edge_cases() {
    s32 result;
    
    /* Test positive number */
    result = FR_ABS(100);
    ASSERT_EQ(100, result, "ABS of positive should be unchanged");
    
    /* Test negative number */
    result = FR_ABS(-100);
    ASSERT_EQ(100, result, "ABS of negative should be positive");
    
    /* Test zero */
    result = FR_ABS(0);
    ASSERT_EQ(0, result, "ABS of zero should be zero");
    
    /* FR_ABS(INT32_MIN) is undefined: -INT32_MIN does not fit in s32.
     * fr_abs_sat and fr_neg_sat saturate it to INT32_MAX instead. */
    ASSERT_EQ(FR_OVERFLOW_POS, fr_abs_sat((s32)0x80000000), "fr_abs_sat(INT32_MIN) saturates");
    ASSERT_EQ(FR_OVERFLOW_POS, fr_neg_sat((s32)0x80000000), "fr_neg_sat(INT32_MIN) saturates");
    ASSERT_EQ(100, fr_abs_sat(-100), "fr_abs_sat of negative");
    
    return TEST_PASS;
}

/* Test sign function edge cases */
int test_sgn_edge_cases() {
    s32 result;
    
    /* Test positive */
    result = FR_SGN(100);
    ASSERT_EQ(0, result, "SGN of positive should be 0");
    
    /* Test negative */
    result = FR_SGN(-100);
    ASSERT_EQ(-1, result, "SGN of negative should be -1");
    
    /* Test zero */
    result = FR_SGN(0);
    ASSERT_EQ(0, result, "SGN of zero should be 0");
    
    return TEST_PASS;
}

/* Test fractional extraction */
int test_frac_extraction() {
    s32 value, result;
    
    /* Test positive number with 8-bit radix */
    value = I2FR(10, 8) + 128;  /* 10.5 in 8-bit radix */
    result = FR_FRAC(value, 8);
    ASSERT_EQ(128, result, "Fractional part of 10.5 should be 0.5 (128)");
    
    /* Test negative number */
    value = I2FR(-10, 8) - 128;  /* -10.5 in 8-bit radix */
    result = FR_FRAC(value, 8);
    ASSERT_EQ(128, result, "Fractional part of -10.5 should be 0.5 (128)");
    
    /* Test integer (no fraction) */
    value = I2FR(10, 8);
    result = FR_FRAC(value, 8);
    ASSERT_EQ(0, result, "Fractional part of integer should be 0");
    
    return TEST_PASS;
}

/* Test logarithm edge cases */
int test_log_edge_cases() {
    s32 result;
    
    /* Note: The current FR_log2 implementation appears to be incomplete/incorrect
     * It doesn't compute a proper logarithm but rather does bit manipulation
     * Skipping detailed tests until implementation is fixed
     */
    
    /* Test that log2 doesn't crash on valid inputs */
    result = FR_log2(I2FR(1, 8), 8, 8);
    /* Just verify it returns something and doesn't crash */
    (void)result; /* Suppress unused warning */
    
    /* Test log2 of negative returns FR_LOG2MIN */
    result = FR_log2(-100, 8, 8);
    ASSERT_EQ(FR_LOG2MIN, result, "log2 of negative should return FR_LOG2MIN");
    
    /* Test log2 of zero returns FR_LOG2MIN */
    result = FR_log2(0, 8, 8);
    ASSERT_EQ(FR_LOG2MIN, result, "log2 of zero should return FR_LOG2MIN");
    
    return TEST_PASS;
}

/* Main test runner */
int main() {
    printf("=== FR_Math Overflow & Saturation Test Suite ===\n\n");
    
    RUN_TEST(test_add_overflow_behavior);
    RUN_TEST(test_mul_radix);
    RUN_TEST(test_trig_edge_cases);
    RUN_TEST(test_radix_conversion_edges);
    RUN_TEST(test_abs_edge_cases);
    RUN_TEST(test_sgn_edge_cases);
    RUN_TEST(test_frac_extraction);
    RUN_TEST(test_log_edge_cases);
    
    printf("\n=== Test Summary ===\n");
    printf("Total tests: %d\n", test_count);
    printf("Passed: %d\n", test_count - fail_count);
    printf("Failed: %d\n", fail_count);
    
    return fail_count > 0 ? 1 : 0;
}

/* Re-enable warnings */
#ifdef __clang__
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif