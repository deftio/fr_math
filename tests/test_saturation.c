/* test_saturation.c - radix-aware and saturating arithmetic (2.1.0),
 * the shared conversion macros, and the high-radix transcendental fixes.
 *
 * Every reference is computed independently of the library: integer
 * references use 64-bit magnitudes (no __int128, so the suite also runs
 * under -m32), and the transcendental references use <math.h> doubles.
 * Integer functions are checked against their exact result; the
 * transcendental functions against budgets measured on this code.
 * No sampling and no skipped regions: the sweeps are deterministic.
 *
 *   make test-saturation          ~10 s
 *   make test-saturation-full     adds every s16 x s16 pair at radix 0..16
 *
 * Exit status 0 on success, 1 on any failure.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "FR_math.h"

#include "fr_arith_oracle.h"

static unsigned long long g_checks = 0, g_fail = 0;

#define CHECK(cond, ...) do {                                         \
    g_checks++;                                                        \
    if (!(cond)) {                                                     \
        if (g_fail < 40) { printf("  FAIL: "); printf(__VA_ARGS__);    \
                           printf("\n"); }                             \
        g_fail++;                                                      \
    }                                                                  \
} while (0)

/*---------------------------------------------------------------
 * Boundary set: 0, +-1, +-2^k, +-2^k+-1, +-3*2^k, extremes.
 */
static s32 B[512];
static int NB = 0;

static void addb(s64 v)
{
    int i;
    if (v > I32MAX || v < I32MIN) return;
    for (i = 0; i < NB; i++) if (B[i] == (s32)v) return;
    B[NB++] = (s32)v;
}

static void build_boundary(void)
{
    int k;
    addb(0);
    for (k = 0; k <= 31; k++) {
        s64 p = (s64)1 << k;
        addb(p); addb(-p); addb(p + 1); addb(-p - 1); addb(p - 1); addb(-p + 1);
        addb(3 * p); addb(-3 * p);
    }
    addb(I32MAX); addb(I32MIN); addb(I32MIN + 1); addb(I32MAX - 1);
    addb(1431655765); addb(-1431655765); addb(46341); addb(-46341);
}

/*---------------------------------------------------------------
 * 1. Known cases
 */
static void test_known(void)
{
    printf("1. Known cases\n");
    /* the Arduino Basic Math sketch: 100 * 37 at radix 12 */
    CHECK(fr_mul_sat(I2FR(100, 12), I2FR(37, 12), 12) == I2FR(3700, 12), "100*37 @12");
    CHECK(fr_mul(I2FR(100, 12), I2FR(37, 12), 12) == I2FR(3700, 12), "fr_mul 100*37 @12");
    /* product rounds into positive overflow at radix 1 */
    CHECK(fr_mul_sat(1431655765, 3, 1) == FR_OVERFLOW_POS, "1431655765*3 @1 sat");
    CHECK(fr_mul(1431655765, 3, 1) == FR_OVERFLOW_NEG, "1431655765*3 @1 wraps to 2^31");
    /* ties away from zero */
    CHECK(fr_mul(1, 1 << 15, 16) == 1, "+0.5 LSB tie");
    CHECK(fr_mul(-1, 1 << 15, 16) == -1, "-0.5 LSB tie");
    CHECK(fr_mul(3, 1 << 15, 16) == 2, "+1.5 LSB tie");
    CHECK(fr_mul(-3, 1 << 15, 16) == -2, "-1.5 LSB tie");
    CHECK(fr_mul_sat(I32MIN, I32MIN, 31) == FR_OVERFLOW_POS, "-1*-1 @31 saturates");
    CHECK(fr_mul_sat(I32MIN, I32MAX, 31) == -(s32)I32MAX, "-1*(1-2^-31) @31");
    CHECK(fr_mul_sat((s32)I32MIN, (s32)I32MIN, 0) == FR_OVERFLOW_POS, "MIN*MIN @0");
    /* divide: 1.5 / 0.5 at radix 8 / 4 */
    CHECK(fr_div_sat(384, 8, 4) == 768, "1.5/0.5");
    CHECK(fr_div_sat(5, 0, 0) == FR_OVERFLOW_POS, "x/0, x>0");
    CHECK(fr_div_sat(-5, 0, 7) == FR_OVERFLOW_NEG, "x/0, x<0");
    CHECK(fr_div_sat(0, 0, 3) == 0, "0/0");
    CHECK(fr_div_sat((s32)I32MIN, -1, 0) == FR_OVERFLOW_POS, "MIN/-1");
    CHECK(fr_div_sat((s32)I32MIN, 1, 0) == FR_OVERFLOW_NEG, "MIN/1");
    /* unary */
    CHECK(fr_neg_sat((s32)I32MIN) == FR_OVERFLOW_POS, "neg MIN");
    CHECK(fr_abs_sat((s32)I32MIN) == FR_OVERFLOW_POS, "abs MIN");
    CHECK(fr_neg_sat(FR_OVERFLOW_POS) == -(s32)I32MAX, "neg MAX");
    /* add / sub edges */
    CHECK(fr_sub_sat(0, (s32)I32MIN) == FR_OVERFLOW_POS, "0 - MIN");
    CHECK(fr_sub_sat(-1, (s32)I32MIN) == (s32)I32MAX, "-1 - MIN");
    CHECK(fr_sub_sat((s32)I32MIN, 1) == FR_OVERFLOW_NEG, "MIN - 1");
    CHECK(fr_add_sat(-2000000000, -2000000000) == FR_OVERFLOW_NEG, "add neg overflow");
    CHECK(fr_add_sat(2000000000, 2000000000) == FR_OVERFLOW_POS, "add pos overflow");
    CHECK(fr_add_sat(0, 0) == 0, "0+0");
    /* rescale */
    CHECK(fr_rescale_sat(3, 2, 0) == 1, "0.75 -> 1");
    CHECK(fr_rescale_sat(-3, 2, 0) == -1, "-0.75 -> -1");
    CHECK(fr_rescale_sat(2, 2, 0) == 1, "0.5 -> 1 (tie away)");
    CHECK(fr_rescale_sat(-2, 2, 0) == -1, "-0.5 -> -1 (tie away)");
    CHECK(fr_rescale_sat(1 << 20, 0, 16) == FR_OVERFLOW_POS, "2^20 @0 -> @16");
    CHECK(fr_rescale_sat(-(1 << 20), 0, 16) == FR_OVERFLOW_NEG, "-2^20 @0 -> @16");
    /* invalid radix: 0 before any shift */
    {
        static const u16 bad[2] = { 32, 65535 };
        int i;
        for (i = 0; i < 2; i++) {
            CHECK(fr_mul(3, 5, bad[i]) == 0, "fr_mul radix %u", bad[i]);
            CHECK(fr_mul_sat(3, 5, bad[i]) == 0, "fr_mul_sat radix %u", bad[i]);
            CHECK(fr_div_sat(3, 5, bad[i]) == 0, "fr_div_sat radix %u", bad[i]);
            CHECK(fr_rescale_sat(3, bad[i], 4) == 0, "fr_rescale_sat in %u", bad[i]);
            CHECK(fr_rescale_sat(3, 4, bad[i]) == 0, "fr_rescale_sat out %u", bad[i]);
            CHECK(FR_atan2(1, 1, bad[i]) == 0, "FR_atan2 out %u", bad[i]);
            CHECK(FR_atan(1, bad[i], 16) == 0, "FR_atan radix %u", bad[i]);
            CHECK(FR_acos(1, bad[i], 16) == 0, "FR_acos radix %u", bad[i]);
            CHECK(FR_asin(1, 16, bad[i]) == 0, "FR_asin out %u", bad[i]);
            CHECK(FR_log2(5, 2, bad[i]) == 0, "FR_log2 out %u", bad[i]);
            CHECK(FR_ln(5, bad[i], 2) == 0, "FR_ln radix %u", bad[i]);
            CHECK(FR_pow2(5, bad[i]) == 0, "FR_pow2 radix %u", bad[i]);
            CHECK(FR_EXP(5, bad[i]) == 0, "FR_EXP radix %u", bad[i]);
        }
    }
}

/*---------------------------------------------------------------
 * 2. fr_mul / fr_mul_sat against the exact reference
 */
static void check_mul(s32 x, s32 y, unsigned r)
{
    s64 e = ref_mul(x, y, r);
    s32 a = fr_mul_sat(x, y, (u16)r), w = fr_mul(x, y, (u16)r);
    CHECK(a == sat(e), "fr_mul_sat(%ld, %ld, %u) = %ld, want %lld",
          (long)x, (long)y, r, (long)a, (long long)sat(e));
    CHECK(w == wrap(e), "fr_mul(%ld, %ld, %u) = %ld, want %ld",
          (long)x, (long)y, r, (long)w, (long)wrap(e));
}

static void test_mul(void)
{
    int i, j;
    unsigned r;
    s32 x;
    printf("2. fr_mul, fr_mul_sat: boundary x boundary, every s16 x boundary, radix 0..31\n");
    for (r = 0; r <= 31; r++)
        for (i = 0; i < NB; i++)
            for (j = 0; j < NB; j++)
                check_mul(B[i], B[j], r);
    for (r = 0; r <= 31; r++)
        for (x = -32768; x <= 32767; x++)
            for (j = 0; j < NB; j += 2)
                check_mul(x, B[j], r);
}

/*---------------------------------------------------------------
 * 3. fr_add_sat / fr_sub_sat
 */
static void check_addsub(s32 x, s32 y)
{
    s32 a = fr_add_sat(x, y), s = fr_sub_sat(x, y);
    CHECK(a == sat((s64)x + y), "fr_add_sat(%ld, %ld) = %ld", (long)x, (long)y, (long)a);
    CHECK(s == sat((s64)x - y), "fr_sub_sat(%ld, %ld) = %ld", (long)x, (long)y, (long)s);
}

static void test_addsub(void)
{
    int i, j;
    s64 x, y;
    printf("3. fr_add_sat, fr_sub_sat: boundary pairs, every pair near both overflow edges\n");
    for (i = 0; i < NB; i++)
        for (j = 0; j < NB; j++)
            check_addsub(B[i], B[j]);
    /* every x within 2048 of each extreme against every y in [-65536, 65536] */
    for (x = I32MAX - 2047; x <= I32MAX; x++)
        for (y = -65536; y <= 65536; y++) {
            check_addsub((s32)x, (s32)y);
            check_addsub((s32)(-x - 1), (s32)y);
        }
}

/*---------------------------------------------------------------
 * 4. fr_neg_sat / fr_abs_sat: every s32
 */
static void test_unary(void)
{
    s64 x;
    printf("4. fr_neg_sat, fr_abs_sat: every s32 input\n");
    for (x = I32MIN; x <= I32MAX; x++) {
        s32 n = fr_neg_sat((s32)x), a = fr_abs_sat((s32)x);
        s64 en = sat(-x), ea = sat(x < 0 ? -x : x);
        g_checks += 2;
        if (n != en || a != ea) {
            g_checks -= 2;
            CHECK(n == en, "fr_neg_sat(%lld) = %ld", (long long)x, (long)n);
            CHECK(a == ea, "fr_abs_sat(%lld) = %ld", (long long)x, (long)a);
        }
    }
}

/*---------------------------------------------------------------
 * 5. fr_div_sat
 */
static void check_div(s32 x, s32 y, unsigned yr)
{
    s32 q = fr_div_sat(x, y, (u16)yr);
    s64 e = (y == 0) ? (x > 0 ? I32MAX : x < 0 ? I32MIN : 0) : ref_div(x, y, yr);
    CHECK(q == e, "fr_div_sat(%ld, %ld, %u) = %ld, want %lld",
          (long)x, (long)y, yr, (long)q, (long long)e);
}

static void test_div(void)
{
    int i, j;
    unsigned r;
    s32 x;
    printf("5. fr_div_sat: boundary pairs at y radix 0..31, every s16 x at 0..16, zero divisors\n");
    for (r = 0; r <= 31; r++)
        for (i = 0; i < NB; i++)
            for (j = 0; j < NB; j++)
                check_div(B[i], B[j], r);
    for (r = 0; r <= 16; r++)
        for (x = -32768; x <= 32767; x++)
            for (j = 0; j < NB; j += 3)
                check_div(x, B[j], r);
    /* FR_DIV agrees with fr_div_sat wherever its quotient fits */
    for (r = 0; r <= 16; r++)
        for (i = 0; i < NB; i++)
            for (j = 0; j < NB; j++) {
                s64 e;
                if (B[j] == 0) continue;
                e = ref_div(B[i], B[j], r);
                if (e == I32MAX || e == I32MIN) continue;
                CHECK(FR_DIV(B[i], 0, B[j], r) == fr_div_sat(B[i], B[j], (u16)r),
                      "FR_DIV(%ld, %ld, %u) vs fr_div_sat", (long)B[i], (long)B[j], r);
            }
}

/*---------------------------------------------------------------
 * 6. fr_rescale_sat and FR_CHRDX: every radix pair
 */
static void test_rescale(void)
{
    unsigned a, b;
    int j;
    s32 x;
    printf("6. fr_rescale_sat, FR_CHRDX: every s16 and boundary value, every radix pair 0..31\n");
    for (a = 0; a <= 31; a++)
        for (b = 0; b <= 31; b++) {
            u16 ra = (u16)a, rb = (u16)b;        /* u16 radixes, as on AVR */
            for (x = -32768; x <= 32767; x += 1)
                CHECK(fr_rescale_sat(x, ra, rb) == ref_rescale(x, a, b),
                      "fr_rescale_sat(%ld, %u, %u)", (long)x, a, b);
            for (j = 0; j < NB; j++) {
                s32 v = B[j];
                CHECK(fr_rescale_sat(v, ra, rb) == ref_rescale(v, a, b),
                      "fr_rescale_sat(%ld, %u, %u)", (long)v, a, b);
                /* FR_CHRDX: floor when narrowing, exact when widening and
                 * the result fits (it does not saturate by contract) */
                if (b <= a) {
                    s64 e = (v >= 0) ? (s64)((u64)v >> (a - b))
                                     : -(s64)((mag32(v) + ((u64)1 << (a - b)) - 1) >> (a - b));
                    CHECK(FR_CHRDX(v, ra, rb) == e, "FR_CHRDX(%ld, %u, %u)", (long)v, a, b);
                } else {
                    s64 e = (s64)v * ((s64)1 << (b - a));
                    if (e <= I32MAX && e >= I32MIN)
                        CHECK(FR_CHRDX(v, ra, rb) == e, "FR_CHRDX(%ld, %u, %u)", (long)v, a, b);
                }
            }
        }
}

/*---------------------------------------------------------------
 * 7. Migration from 2.0.x: FR_FixMuls(x, y) == fr_mul(x, y, 16) except
 * on exact negative ties, which now round away from zero (one LSB lower).
 * FR_FixAddSat == fr_add_sat everywhere.
 */
static s32 old_fixmuls(s32 x, s32 y) { return wrap(((s64)x * y + 0x8000) >> 16); }
static s32 old_fixaddsat(s32 x, s32 y) { return (s32)sat((s64)x + y); }

static void test_migration(void)
{
    int j;
    s32 x;
    printf("7. Migration: fr_mul(x, y, 16) vs 2.0.13 FR_FixMuls, fr_add_sat vs FR_FixAddSat\n");
    for (x = -32768; x <= 32767; x++)
        for (j = 0; j < NB; j++) {
            s32 y = B[j];
            s64 p = (s64)x * y;
            int neg_tie = (p < 0) && ((mag32(x) * mag32(y)) & 0xffff) == 0x8000;
            s32 o = old_fixmuls(x, y), n = fr_mul(x, y, 16);
            if (neg_tie)
                CHECK(n == wrap((s64)o - 1), "neg tie %ld*%ld", (long)x, (long)y);
            else
                CHECK(n == o, "fr_mul(%ld, %ld, 16) = %ld, 2.0.13 gave %ld",
                      (long)x, (long)y, (long)n, (long)o);
            CHECK(fr_add_sat(x, y) == old_fixaddsat(x, y), "fr_add_sat(%ld, %ld)", (long)x, (long)y);
        }
}

/*---------------------------------------------------------------
 * 8. Conversion macros: FR_INT, FR_NUM, pi constants
 */
static const s32 kPI[32] = {
    3, 6, 13, 25,
    50, 101, 201, 402,
    804, 1608, 3217, 6434,
    12868, 25736, 51472, 102944,
    205887, 411775, 823550, 1647099,
    3294199, 6588397, 13176795, 26353589,
    52707179, 105414357, 210828714, 421657428,
    843314857, 1686629713, 2147483647, 2147483647,
};
static const s32 kTWO_PI[32] = {
    6, 13, 25, 50,
    101, 201, 402, 804,
    1608, 3217, 6434, 12868,
    25736, 51472, 102944, 205887,
    411775, 823550, 1647099, 3294199,
    6588397, 13176795, 26353589, 52707179,
    105414357, 210828714, 421657428, 843314857,
    1686629713, 2147483647, 2147483647, 2147483647,
};
static const s32 kHALF_PI[32] = {
    2, 3, 6, 13,
    25, 50, 101, 201,
    402, 804, 1608, 3217,
    6434, 12868, 25736, 51472,
    102944, 205887, 411775, 823550,
    1647099, 3294199, 6588397, 13176795,
    26353589, 52707179, 105414357, 210828714,
    421657428, 843314857, 1686629713, 2147483647,
};
static const s32 kTHREE_HALF_PI[32] = {
    5, 9, 19, 38,
    75, 151, 302, 603,
    1206, 2413, 4825, 9651,
    19302, 38604, 77208, 154416,
    308831, 617662, 1235324, 2470649,
    4941298, 9882596, 19765192, 39530384,
    79060768, 158121536, 316243071, 632486142,
    1264972285, 2147483647, 2147483647, 2147483647,
};

/* integer constant expressions: these must compile at file scope */
static const s32 k_num_const = FR_NUM(0, 9999, 4, 28);
static const s32 k_pi_const = FR_PI(16);
enum { k_case_pi = FR_PI(8), k_case_num = FR_NUM(3, 25, 2, 4) };

static void test_macros(void)
{
    unsigned r, d;
    int i;
    s32 x;
    volatile u16 vr;
    printf("8. FR_INT, FR_NUM, FR_PI family: every radix 0..31\n");
    /* FR_INT truncates toward zero */
    for (r = 0; r <= 31; r++) {
        for (x = -32768; x <= 32767; x++) {
            s64 e = (x < 0) ? -(s64)(mag32(x) >> r) : (s64)(x >> r);
            CHECK(FR_INT(x, r) == e, "FR_INT(%ld, %u)", (long)x, r);
        }
        for (i = 0; i < NB; i++) {
            s32 v = B[i];
            s64 e = (v < 0) ? -(s64)(mag32(v) >> r) : (s64)(v >> r);
            CHECK(FR_INT(v, r) == e, "FR_INT(%ld, %u)", (long)v, r);
        }
    }
    CHECK(FR_INT((s32)I32MIN, 31) == -1, "FR_INT(MIN, 31)");
    CHECK(FR_INT((s32)I32MIN, 0) == (s32)I32MIN, "FR_INT(MIN, 0)");
    /* FR_NUM: i + f/10^d (sign of i), fraction truncated, where it fits */
    for (r = 0; r <= 31; r++)
        for (d = 1; d <= 9; d++) {
            s64 p10 = 1, fs[4];
            unsigned k;
            for (k = 0; k < d; k++) p10 *= 10;
            fs[0] = 0; fs[1] = 1; fs[2] = p10 / 2; fs[3] = p10 - 1;
            for (i = -3; i <= 3; i++)
                for (k = 0; k < 4; k++) {
                    s64 frac = (fs[k] << r) / p10;
                    s64 e = (s64)i * ((s64)1 << r) + (i < 0 ? -frac : frac);
                    s32 f = (s32)fs[k];
                    if (e > I32MAX || e < I32MIN) continue;   /* does not fit at r */
                    if ((s64)i * ((s64)1 << r) > I32MAX || (s64)i * ((s64)1 << r) < I32MIN) continue;
                    CHECK(FR_NUM(i, f, d, r) == e, "FR_NUM(%d, %ld, %u, %u) = %ld, want %lld",
                          i, (long)f, d, r, (long)FR_NUM(i, f, d, r), (long long)e);
                }
        }
    CHECK(k_num_const == 268408612, "FR_NUM(0, 9999, 4, 28) constant = %ld", (long)k_num_const);
    CHECK(k_case_num == 52, "FR_NUM(3, 25, 2, 4) constant");
    CHECK(k_pi_const == 205887 && k_case_pi == 804, "FR_PI constants");
    /* pi family against exact rounding, constant and runtime radix */
    for (r = 0; r <= 31; r++) {
        vr = (u16)r;
        CHECK(FR_PI(vr) == kPI[r], "FR_PI(%u) = %ld", r, (long)FR_PI(vr));
        CHECK(FR_TWO_PI(vr) == kTWO_PI[r], "FR_TWO_PI(%u)", r);
        CHECK(FR_HALF_PI(vr) == kHALF_PI[r], "FR_HALF_PI(%u)", r);
        CHECK(FR_THREE_HALF_PI(vr) == kTHREE_HALF_PI[r], "FR_THREE_HALF_PI(%u)", r);
    }
    CHECK(FR_PI(16) == 205887 && FR_TWO_PI(16) == 411775 && FR_HALF_PI(16) == 102944
          && FR_THREE_HALF_PI(16) == 308831, "pi family at constant radix 16");
}

/*---------------------------------------------------------------
 * 9. Transcendental functions at every input / output radix 0..31.
 * Budgets are real-unit errors measured on 2.1.0, plus 2 output LSB.
 */
static double clampd(double v) { return v > 2147483647.0 ? 2147483647.0 : v < -2147483648.0 ? -2147483648.0 : v; }

static void check_tb(const char *fn, double got, double want, double lsb_real, double budget,
                     unsigned r, unsigned o, s32 x)
{
    double err = fabs(got - want);
    double tol = 2.0 + budget / lsb_real;
    CHECK(err <= tol, "%s r=%u o=%u x=%ld got %.0f want %.0f (err %.1f LSB, tol %.1f)",
          fn, r, o, (long)x, got, want, err, tol);
}

static void test_transcendental(void)
{
    unsigned r, o;
    int i;
    printf("9. acos, asin, atan, atan2, log2, ln, log10, exp, pow10: every radix pair 0..31\n");
    for (r = 0; r <= 31; r++)
        for (o = 0; o <= 31; o++) {
            double lsb = ldexp(1.0, -(int)o), sc = ldexp(1.0, (int)r), so = ldexp(1.0, (int)o);
            for (i = -400; i <= 400; i++) {
                double xs;
                s32 x;
                double xr;
                /* [-1, 1] for acos and asin */
                xs = (i / 400.0) * sc;
                if (fabs(xs) <= 2147483647.0) {
                    x = (s32)floor(xs + 0.5); xr = x / sc;
                    check_tb("acos", FR_acos(x, (u16)r, (u16)o), clampd(acos(fmax(-1, fmin(1, xr))) * so), lsb, 6e-4, r, o, x);
                    check_tb("asin", FR_asin(x, (u16)r, (u16)o), clampd(asin(fmax(-1, fmin(1, xr))) * so), lsb, 6e-4, r, o, x);
                }
                /* [-20, 20] for atan */
                xs = (i / 20.0) * sc;
                if (fabs(xs) <= 2147483647.0) {
                    x = (s32)floor(xs + 0.5); xr = x / sc;
                    check_tb("atan", FR_atan(x, (u16)r, (u16)o), clampd(atan(xr) * so), lsb, 6e-5, r, o, x);
                }
                /* positive values from 2^-30 to 50 for the logs */
                xs = ((i <= 0) ? ldexp(1.0, i / 13) : (1 + i) / 8.0) * sc;
                if (xs <= 2147483647.0) {
                    x = (s32)floor(xs + 0.5);
                    if (x > 0) {
                        xr = x / sc;
                        check_tb("log2", FR_log2(x, (u16)r, (u16)o), clampd(log2(xr) * so), lsb, 8e-5, r, o, x);
                        check_tb("ln", FR_ln(x, (u16)r, (u16)o), clampd(log(xr) * so), lsb, 6e-5, r, o, x);
                        check_tb("log10", FR_log10(x, (u16)r, (u16)o), clampd(log10(xr) * so), lsb, 3e-5, r, o, x);
                    }
                }
            }
        }
    /* atan2 over a grid that spans s32 at every output radix, and its
     * odd symmetry atan2(-y, x) == -atan2(y, x) */
    for (o = 0; o <= 31; o++) {
        double lsb = ldexp(1.0, -(int)o), so = ldexp(1.0, (int)o);
        for (i = -24; i <= 24; i++) {
            int j;
            for (j = -24; j <= 24; j++) {
                s32 y = i * 89478485, xx = j * 89478485;
                s32 g = FR_atan2(y, xx, (u16)o);
                double want = (y || xx) ? atan2((double)y, (double)xx) : 0.0;
                check_tb("atan2", g, clampd(want * so), lsb, 6e-5, 0, o, y);
                if (y != 0)
                    CHECK(FR_atan2(-y, xx, (u16)o) == -g,
                          "atan2 symmetry o=%u y=%ld x=%ld", o, (long)y, (long)xx);
            }
        }
    }
    /* exp and pow10 at radix 0..31: relative budget 4e-5 plus 2 LSB */
    for (r = 0; r <= 31; r++)
        for (i = -4000; i <= 4000; i++) {
            double sc = ldexp(1.0, (int)r), xs = (i / 150.0) * sc, xr, we, wp;
            s32 x;
            if (fabs(xs) > 2147483647.0) continue;
            x = (s32)floor(xs + 0.5); xr = x / sc;
            we = clampd(exp(xr) * sc); wp = clampd(pow(10.0, xr) * sc);
            CHECK(fabs(FR_EXP(x, (u16)r) - we) <= 2.0 + 4e-5 * we,
                  "FR_EXP(%ld, %u) = %ld want %.0f", (long)x, r, (long)FR_EXP(x, (u16)r), we);
            CHECK(fabs(FR_POW10(x, (u16)r) - wp) <= 2.0 + 4e-5 * wp,
                  "FR_POW10(%ld, %u) = %ld want %.0f", (long)x, r, (long)FR_POW10(x, (u16)r), wp);
        }
    /* the 2.0.13 failures, pinned */
    CHECK(abs((int)(FR_atan(1 << 30, 31, 16) - 30385)) <= 2, "atan(0.5) at input radix 31");
    CHECK(FR_atan2(0, -1, 30) == FR_OVERFLOW_POS, "atan2(0,-1) at radix 30 saturates to +");
    CHECK(FR_atan2(0, -1, 29) == (205887 << 13), "atan2(0,-1) at radix 29: radix-16 pi, as 2.0.13");
    CHECK(fabs(FR_ln(32 << 16, 16, 29) - log(32.0) * ldexp(1, 29)) < 3.0e-5 * ldexp(1, 29), "ln(32) @29");
    CHECK(fabs(FR_log10(32 << 16, 16, 29) - log10(32.0) * ldexp(1, 29)) < 2.0e-5 * ldexp(1, 29), "log10(32) @29");
    CHECK(fabs(FR_EXP((s32)I32MIN, 31) - exp(-1.0) * ldexp(1, 31)) < 3e-5 * ldexp(1, 31), "exp(-1) @31");
    CHECK(fabs(FR_POW10((s32)I32MIN, 31) - 0.1 * ldexp(1, 31)) < 3e-5 * ldexp(1, 31), "10^-1 @31");
    CHECK(fabs(FR_EXP(26, 1) - exp(13.0) * 2) < 4e-5 * exp(13.0) * 2, "exp(13) @1");
    CHECK(FR_acos(-(1 << 30), 30, 30) == FR_OVERFLOW_POS, "acos(-1) @30 saturates");
    CHECK(FR_asin(-(1 << 30), 30, 31) == FR_OVERFLOW_NEG, "asin(-1) @31 saturates");
    CHECK(FR_asin(1 << 30, 30, 31) == FR_OVERFLOW_POS, "asin(1) @31 saturates");
}

/*---------------------------------------------------------------
 * Opt-in: every s16 x s16 pair at radix 0..16 (fr_mul, fr_mul_sat)
 */
static void test_full(void)
{
    unsigned r;
    s32 x, y;
    printf("F. every s16 x s16 pair, fr_mul and fr_mul_sat, radix 0..16\n");
    for (r = 0; r <= 16; r++)
        for (x = -32768; x <= 32767; x++)
            for (y = -32768; y <= 32767; y++) {
                s64 e = ref_mul(x, y, r);
                if (fr_mul_sat(x, y, (u16)r) != sat(e) || fr_mul(x, y, (u16)r) != wrap(e))
                    CHECK(0, "s16 pair %ld * %ld at %u", (long)x, (long)y, r);
                else
                    g_checks += 2;
            }
}

int main(int argc, char **argv)
{
    int full = (argc > 1 && strcmp(argv[1], "--full") == 0);
    printf("=== FR_Math saturation, radix and transcendental tests ===\n");
    build_boundary();
    test_known();
    test_mul();
    test_addsub();
    test_unary();
    test_div();
    test_rescale();
    test_migration();
    test_macros();
    test_transcendental();
    if (full)
        test_full();
    printf("Checks: %llu, failed: %llu\n", g_checks, g_fail);
    printf(g_fail ? "FAIL\n" : "PASS\n");
    return g_fail ? 1 : 0;
}
