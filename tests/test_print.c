/* test_print.c - every-input and fuzz tests for the FR_Math print
 * functions (FR_printNumF/D/H and their _ctx forms) and FR_numstr.
 *
 * Every output is compared with an independent reference (see
 * tests/fr_print_oracle.h): the C library's exact printf conversion,
 * cut and rounded as decimal strings.
 *
 *   ./test_print                  every-input sweeps + 2,000,000 fuzz cases
 *   ./test_print --seed S         fuzz with seed S (failures print the seed)
 *   ./test_print --iters N        N fuzz cases
 *   ./test_print --s32 R          also every s32 value at radix R (minutes)
 *
 * Sections:
 *   1. Known cases (issue #20 reproductions, documented examples).
 *   2. FR_printNumF, every radix 0..31: every s16 value, and every s16
 *      pattern in the top 16 bits (with the low 16 bits zero, all ones,
 *      and mixed), at prec 0..12, truncated (FR_printNumF) and rounded
 *      (FR_printNumF_ctx), plus all 40 digits truncated.
 *   3. FR_printNumD / _ctx: every s16 value at pad 0..12, and every
 *      power of 2 and 10 (and +-1, +-2 around them) in s32.
 *   4. FR_printNumH / _ctx: every s16 value at digits 0..10, prefix on
 *      and off, and every power of 2 (+-1) in u32.
 *   5. Bad arguments: NULL f, radix outside 0..31, prec / digits too
 *      large to count, extreme pad and flags.
 *   6. FR_numstr: round trip of every value in sections 2's s16 sweep,
 *      and edge strings.
 *   7. Seeded random fuzz over all of the above, biased toward edge
 *      values, exact ties, runs of 9s and random strings.
 */
#include <stdint.h>
#include <limits.h>
#include "fr_print_oracle.h"

static long g_fail;
static long long g_checks;   /* --s32 makes over 2^32 checks */

#define CHECK(expr) do { g_checks++; if (expr) { if (++g_fail > 50) { \
    printf("Too many failures, stopping.\n"); exit(1); } } } while (0)

/*------------------------------------------------------------------
 * Random numbers (xorshift64*): fixed default seed, so a run is
 * repeatable; --seed changes it.
 */
static uint64_t g_rng = 0x9E3779B97F4A7C15ull;

static uint32_t rnd32(void)
{
    g_rng ^= g_rng >> 12;
    g_rng ^= g_rng << 25;
    g_rng ^= g_rng >> 27;
    return (uint32_t)((g_rng * 0x2545F4914F6CDD1Dull) >> 32);
}

static int rnd_range(int lo, int hi) /* inclusive */
{
    return lo + (int)(rnd32() % (uint32_t)(hi - lo + 1));
}

static s32 pow10_s32(int k) { s32 p = 1; while (k-- > 0) p *= 10; return p; }

/* A value biased toward the cases that break printers. */
static s32 rnd_value(int radix)
{
    int r = (radix >= 0 && radix <= 31) ? radix : 16;
    switch (rnd32() % 10) {
    case 0: return (s32)rnd32();
    case 1: {
        static const s32 edges[] = { 0, 1, -1, INT32_MIN, INT32_MAX,
                                     INT32_MIN + 1, INT32_MAX - 1, 2, -2 };
        return edges[rnd32() % (sizeof edges / sizeof edges[0])];
    }
    case 2: { /* +-2^k + d */
        int k = rnd_range(0, 31);
        uint32_t v = ((uint32_t)1 << k) + (uint32_t)(s32)rnd_range(-2, 2);
        return (rnd32() & 1) ? (s32)v : (s32)(0u - v);
    }
    case 3: { /* +-10^k + d */
        s32 v = pow10_s32(rnd_range(0, 9)) + rnd_range(-2, 2);
        return (rnd32() & 1) ? v : -v;
    }
    case 4: /* small magnitude */
        return (s32)rnd_range(-1000, 1000);
    case 5: { /* integer part, then a run of 1 bits: many 9s */
        uint32_t ones = (r > 0) ? (((uint32_t)1 << rnd_range(0, r)) - 1) : 0;
        uint32_t ip = (r < 31) ? (rnd32() >> (r + 1)) << r : 0;
        s32 v = (s32)(ip | ones);
        return (rnd32() & 1) ? v : (s32)(0u - (uint32_t)v);
    }
    case 6: { /* exact tie at some prec: odd m / 2^(p+1) */
        int p = rnd_range(0, r > 0 ? r - 1 : 0);
        uint32_t m = (rnd32() | 1u) & (((uint32_t)1 << (p + 1)) - 1);
        uint32_t ip = (r < 31) ? (rnd32() >> (r + 1)) << r : 0;
        uint32_t v = ip | (r > 0 ? m << (r - (p + 1)) : 0);
        return (rnd32() & 1) ? (s32)v : (s32)(0u - v);
    }
    case 7: /* near a decimal boundary: k.999... */
        return (s32)(((uint32_t)rnd_range(0, 99) << r) - (uint32_t)rnd_range(0, 3));
    case 8: /* shifted random: random magnitude */
        return (s32)(rnd32() >> rnd_range(0, 31)) * ((rnd32() & 1) ? 1 : -1);
    default:
        return (s32)rnd_range(-32768, 32767);
    }
}

/*------------------------------------------------------------------
 * 1. Known cases
 */
static void test_known(void)
{
    static const struct { s32 n; int radix, pad, prec, flags; const char *s; } c[] = {
        /* issue #20: 0.9 and 0.75 at radix 28..31 */
        { (s32)241591910,   28, 0, 4, 0, "0.8999" },
        { (s32)483183820,   29, 0, 4, 0, "0.8999" },
        { (s32)966367641,   30, 0, 4, 0, "0.8999" },
        { (s32)1932735283,  31, 0, 4, 0, "0.8999" },
        { (s32)805306368,   30, 0, 4, 0, "0.7500" },
        { (s32)1610612736,  31, 0, 4, 0, "0.7500" },
        { (s32)1932735283,  31, 0, 4, FR_PRINT_ROUND, "0.9000" },
        /* documented examples (README, docs) */
        { 205887,           16, 8, 5, 0, " 3.14158" },
        { -180224,          16, 8, 2, 0, "   -2.75" },
        /* rounding carries into the integer part and widens it */
        { 654705,           16, 0, 1, FR_PRINT_ROUND, "10.0" },
        { -655098,          16, 0, 2, FR_PRINT_ROUND, "-10.00" },
        { 32768,            16, 0, 0, FR_PRINT_ROUND, "1" },
        { 163840,           16, 0, 0, FR_PRINT_ROUND, "3" },   /* 2.5: away from 0 */
        { -163840,          16, 0, 0, FR_PRINT_ROUND, "-3" },
        { 163840,           16, 0, 0, 0, "2" },
        /* INT32 limits */
        { INT32_MIN,        0,  0, 2, 0, "-2147483648.00" },
        { INT32_MIN,        31, 0, 3, 0, "-1.000" },
        { INT32_MAX,        0,  0, 0, 0, "2147483647" },
        { INT32_MAX,        31, 0, 12, 0, "0.999999999534" },
        { INT32_MAX,        31, 0, 31, 0, "0.9999999995343387126922607421875" },
        { -1,               31, 0, 3, 0, "-0.000" },
        /* 16-bit-int targets used to truncate the integer part */
        { 100000,           0,  0, 0, 0, "100000" },
        { (s32)100000 << 8, 8,  0, 1, 0, "100000.0" },
    };
    size_t i;
    printf("1. Known cases\n");
    for (i = 0; i < sizeof c / sizeof c[0]; i++) {
        po_sink s;
        int ret;
        char what[96];
        po_reset(&s);
        ret = FR_printNumF_ctx(po_put_ctx, &s, c[i].n, c[i].radix, c[i].pad,
                               c[i].prec, c[i].flags);
        snprintf(what, sizeof what, "known case %d", (int)i);
        CHECK(po_compare(what, ret, &s, c[i].s));
        /* and the oracle agrees with the hand-written answer */
        CHECK(po_check_F(c[i].n, c[i].radix, c[i].pad, c[i].prec, c[i].flags, 1));
    }
    CHECK(po_check_D(INT32_MIN, 0, 1));
    CHECK(po_check_D(INT_MIN, 0, 0));
    CHECK(po_check_H(0xffffffffu, 8, 1, 1));
}

/*------------------------------------------------------------------
 * 2. FR_printNumF sweep
 */
static void sweep_F_value(s32 n, int radix)
{
    int neg, prec;
    char ip[16], fp[41], expect[PO_BUF + 64], what[120];
    po_sink cs;
    int ret;

    po_exact(n, radix, &neg, ip, fp);
    for (prec = 0; prec <= 12; prec++) {
        /* truncated, f(c) form */
        po_reset(&po_plain_sink);
        ret = FR_printNumF(po_put_plain, n, radix, 0, prec);
        po_expect_F_from(neg, ip, fp, 0, prec, 0, expect);
        g_checks++;
        if (ret != (int)strlen(expect) || strcmp(po_plain_sink.buf, expect) != 0) {
            snprintf(what, sizeof what, "FR_printNumF(n=%ld, radix=%d, prec=%d)",
                     (long)n, radix, prec);
            CHECK(po_compare(what, ret, &po_plain_sink, expect));
        }
        /* rounded, ctx form */
        po_reset(&cs);
        ret = FR_printNumF_ctx(po_put_ctx, &cs, n, radix, 0, prec, FR_PRINT_ROUND);
        po_expect_F_from(neg, ip, fp, 0, prec, 1, expect);
        g_checks++;
        if (ret != (int)strlen(expect) || strcmp(cs.buf, expect) != 0) {
            snprintf(what, sizeof what, "FR_printNumF_ctx(n=%ld, radix=%d, prec=%d, ROUND)",
                     (long)n, radix, prec);
            CHECK(po_compare(what, ret, &cs, expect));
        }
    }
    /* every digit of the expansion, and past it */
    po_reset(&cs);
    ret = FR_printNumF_ctx(po_put_ctx, &cs, n, radix, 0, 40, 0);
    po_expect_F_from(neg, ip, fp, 0, 40, 0, expect);
    g_checks++;
    if (ret != (int)strlen(expect) || strcmp(cs.buf, expect) != 0) {
        snprintf(what, sizeof what, "FR_printNumF_ctx(n=%ld, radix=%d, prec=40)",
                 (long)n, radix);
        CHECK(po_compare(what, ret, &cs, expect));
    }
}

static void test_sweep_F(void)
{
    int radix;
    long k;
    printf("2. FR_printNumF: radix 0..31, 4 x 65536 values, prec 0..12 and 40\n");
    for (radix = 0; radix <= 31; radix++) {
        for (k = -32768; k <= 32767; k++) {
            uint32_t hi = (uint32_t)k << 16;
            sweep_F_value((s32)k, radix);                    /* every s16 */
            sweep_F_value((s32)hi, radix);                   /* top bits  */
            sweep_F_value((s32)(hi | 0xffffu), radix);       /* + ones    */
            sweep_F_value((s32)(hi | (((uint32_t)k * 40503u) & 0xffffu)), radix);
        }
    }
    /* padding: every width 0..30 on a spread of values */
    for (k = -32768; k <= 32767; k += 257) {
        int pad;
        for (pad = 0; pad <= 30; pad++) {
            CHECK(po_check_F((s32)k << 8, 8, pad, 3, 0, 0));
            CHECK(po_check_F((s32)k << 8, 8, pad, 3, FR_PRINT_ROUND, 1));
            CHECK(po_check_F((s32)k, 4, pad, 0, FR_PRINT_ROUND, 1));
        }
    }
}

/*------------------------------------------------------------------
 * 3. FR_printNumD
 */
static void test_D(void)
{
    long k;
    int pad, i, d;
    printf("3. FR_printNumD: every s16 at pad 0..12, s32 powers of 2 and 10\n");
    for (k = -32768; k <= 32767; k++)
        for (pad = 0; pad <= 12; pad++) {
            CHECK(po_check_D((s32)k, pad, 0));
            CHECK(po_check_D((s32)k, pad, 1));
        }
    for (i = 0; i <= 31; i++)
        for (d = -2; d <= 2; d++) {
            uint32_t v = ((uint32_t)1 << i) + (uint32_t)(s32)d;
            for (pad = 0; pad <= 12; pad += 4) {
                CHECK(po_check_D((s32)v, pad, 1));
                CHECK(po_check_D((s32)(0u - v), pad, 1));
                CHECK(po_check_D((s32)v, pad, 0));
            }
        }
    for (i = 0; i <= 9; i++)
        for (d = -2; d <= 2; d++) {
            s32 v = pow10_s32(i) + d;
            CHECK(po_check_D(v, 0, 1));
            CHECK(po_check_D(-v, 11, 1));
        }
    CHECK(po_check_D(INT32_MAX, 0, 1));
    CHECK(po_check_D(INT32_MIN, 12, 1));
}

/*------------------------------------------------------------------
 * 4. FR_printNumH
 */
static void test_H(void)
{
    long k;
    int digits, i, d;
    printf("4. FR_printNumH: every s16 at digits 0..10, u32 powers of 2\n");
    for (k = -32768; k <= 32767; k++) {
        CHECK(po_check_H((u32)k, 0, (int)(k & 1), 0));
        for (digits = 0; digits <= 10; digits++) {
            CHECK(po_check_H((u32)k, digits, 0, 1));
            CHECK(po_check_H((u32)k & 0xffffu, digits, 1, 1));
        }
    }
    for (i = 0; i <= 31; i++)
        for (d = -1; d <= 1; d++)
            for (digits = 0; digits <= 9; digits += 3) {
                u32 v = ((u32)1 << i) + (u32)(s32)d;
                CHECK(po_check_H(v, digits, 1, 1));
                CHECK(po_check_H(v, digits, 0, 0));
            }
    CHECK(po_check_H(0, 0, 0, 1));
    CHECK(po_check_H(0xffffffffu, 0, 0, 1));
    CHECK(po_check_H(0xffffffffu, 0, 1, 0));
}

/*------------------------------------------------------------------
 * 5. Bad arguments
 */
static void test_bad_args(void)
{
    static const int bad_radix[] = { -1, -31, 32, 33, 64, INT_MIN, INT_MAX };
    po_sink s;
    size_t i;
    printf("5. Bad arguments\n");

    CHECK(FR_printNumF(NULL, 1, 16, 0, 2) != -1);
    CHECK(FR_printNumD(NULL, 1, 0) != -1);
    CHECK(FR_printNumH(NULL, 1, 1) != -1);
    CHECK(FR_printNumF_ctx(NULL, &s, 1, 16, 0, 2, 0) != -1);
    CHECK(FR_printNumD_ctx(NULL, &s, 1, 0) != -1);
    CHECK(FR_printNumH_ctx(NULL, &s, 1, 0, 1) != -1);

    for (i = 0; i < sizeof bad_radix / sizeof bad_radix[0]; i++) {
        CHECK(po_check_F(12345, bad_radix[i], 0, 3, 0, 0));
        CHECK(po_check_F(-12345, bad_radix[i], 5, 3, FR_PRINT_ROUND, 1));
    }

    /* prec or digits too large to count in an int: -1, nothing written */
    po_reset(&s);
    CHECK(po_compare_bad("FR_printNumF_ctx prec=INT_MAX",
          FR_printNumF_ctx(po_put_ctx, &s, 1, 16, 0, INT_MAX, 0), &s));
    po_reset(&s);
    CHECK(po_compare_bad("FR_printNumF_ctx prec=INT_MAX-12",
          FR_printNumF_ctx(po_put_ctx, &s, 1, 16, 0, INT_MAX - 12, 0), &s));
    po_reset(&s);
    CHECK(po_compare_bad("FR_printNumH_ctx digits=INT_MAX",
          FR_printNumH_ctx(po_put_ctx, &s, 1, INT_MAX, 1), &s));
    po_reset(&s);
    CHECK(po_compare_bad("FR_printNumH_ctx digits=INT_MAX-1",
          FR_printNumH_ctx(po_put_ctx, &s, 1, INT_MAX - 1, 0), &s));

    /* negative pad / prec / digits mean none; extreme pad does not
     * overflow the width arithmetic */
    CHECK(po_check_F(-12345, 8, INT_MIN, 3, 0, 1));
    CHECK(po_check_F(-12345, 8, -1, -5, FR_PRINT_ROUND, 1));
    CHECK(po_check_F(-12345, 8, 3, INT_MIN, 0, 0));
    CHECK(po_check_D(-12345, INT_MIN, 1));
    CHECK(po_check_D(-12345, -7, 0));
    CHECK(po_check_H(0xabcu, INT_MIN, 1, 1));
    CHECK(po_check_H(0xabcu, -3, 0, 1));

    /* flags: only FR_PRINT_ROUND matters */
    CHECK(po_check_F(654705, 16, 0, 1, ~FR_PRINT_ROUND, 1));
    CHECK(po_check_F(654705, 16, 0, 1, -1, 1));
    CHECK(po_check_F(654705, 16, 0, 1, INT_MIN, 1));
}

/*------------------------------------------------------------------
 * 6. FR_numstr
 */
static void test_numstr(void)
{
    static const char *strs[] = {
        "", " ", "\t", "-", "+", ".", "-.", "+.", "0", "-0", "0.0", ".5", "-.5",
        "5.", "007", "  \t 12.5x", "1e5", "0x10", "--1", "+-1", "1..2", "1.2.3",
        "2147483647", "2147483648", "-2147483648", "-2147483649",
        "99999999999999999999999", "-99999999999999999999999",
        "0.0000000001", "0.999999999999", "-0.999999999999",
        "32767.99998", "-32768", "-32768.00001", "1.000000001",
        "000000000000000000000000000001.5",
        "3.14159265358979323846264338327950288419716939937510"
    };
    size_t i;
    int radix;
    long k;
    printf("6. FR_numstr: edge strings at radix 0..31, round trip of s16 sweep\n");
    CHECK(FR_numstr(NULL, 16) != 0);
    CHECK(FR_numstr("1", 32) != 0);
    CHECK(FR_numstr("1", 65535) != 0);
    CHECK(FR_numstr("-0.5", 1) != -1);
    for (i = 0; i < sizeof strs / sizeof strs[0]; i++)
        for (radix = 0; radix <= 33; radix++)
            CHECK(po_check_numstr(strs[i], radix));
    for (radix = 0; radix <= 31; radix++)
        for (k = -32768; k <= 32767; k++) {
            CHECK(po_check_roundtrip((s32)k, radix));
            CHECK(po_check_roundtrip((s32)((uint32_t)k << 16), radix));
        }
    CHECK(po_check_roundtrip(INT32_MIN, 0));
    CHECK(po_check_roundtrip(INT32_MAX, 0));
}

/*------------------------------------------------------------------
 * 7. Random fuzz
 */
static void rnd_string(char *buf, int max)
{
    static const char alpha[] = " \t+-.0123456789";
    static const char junk[]  = "eE x,;-+.\n9";
    int n = rnd_range(0, max), i;
    for (i = 0; i < n; i++)
        buf[i] = (rnd32() % 8) ? alpha[rnd32() % (sizeof alpha - 1)]
                               : junk[rnd32() % (sizeof junk - 1)];
    buf[n] = 0;
}

static int rnd_radix(void)
{
    return (rnd32() % 16) ? rnd_range(0, 31) : rnd_range(-4, 40);
}

static void test_fuzz(long iters, uint64_t seed)
{
    long it;
    char str[80];
    printf("7. Random fuzz: %ld cases, seed 0x%llx\n", iters, (unsigned long long)seed);
    g_rng = seed ? seed : 1;
    for (it = 0; it < iters; it++) {
        long before = g_fail;
        switch (rnd32() % 8) {
        case 0: case 1: case 2: {
            int radix = rnd_radix();
            s32 n = rnd_value(radix);
            int pad = (rnd32() % 4) ? rnd_range(0, 24) : rnd_range(-3, 60);
            int prec = (rnd32() % 4) ? rnd_range(0, 14) : rnd_range(-3, 45);
            int flags = (rnd32() % 4) ? (int)(rnd32() & 1) : (int)rnd32();
            CHECK(po_check_F(n, radix, pad, prec, flags, (int)(rnd32() & 1)));
            /* rounded output also matches printf("%.*f") except on ties */
            if (radix >= 0 && radix <= 31 && prec >= 0 && prec <= 30) {
                int neg;
                char ip[16], fp[41];
                po_exact(n, radix, &neg, ip, fp);
                if (!(fp[prec] == '5' && strspn(fp + prec + 1, "0") == strlen(fp + prec + 1))) {
                    char expect[96];
                    po_sink cs;
                    int ret;
                    snprintf(expect, sizeof expect, "%.*f", prec, ldexp((double)n, -radix));
                    /* printf drops the sign of a value that rounds to 0 only for
                     * +0; for negative values it keeps "-0.00", as we do. */
                    po_reset(&cs);
                    ret = FR_printNumF_ctx(po_put_ctx, &cs, n, radix, 0, prec, FR_PRINT_ROUND);
                    CHECK(po_compare("FR_printNumF_ctx vs printf %.*f", ret, &cs, expect));
                }
            }
            break;
        }
        case 3: {
            s32 n = rnd_value(16);
            int pad = (rnd32() % 4) ? rnd_range(0, 14) : rnd_range(-3, 60);
            CHECK(po_check_D(n, pad, (int)(rnd32() & 1)));
            break;
        }
        case 4: {
            u32 n = (u32)rnd_value(16);
            int digits = (rnd32() % 4) ? rnd_range(0, 10) : rnd_range(-3, 40);
            CHECK(po_check_H(n, digits, (int)(rnd32() & 1), (int)(rnd32() & 1)));
            break;
        }
        case 5: {
            int radix = rnd_range(0, 33);
            rnd_string(str, 40);
            CHECK(po_check_numstr(str, radix));
            break;
        }
        case 6: {
            int radix = rnd_range(0, 31);
            CHECK(po_check_roundtrip(rnd_value(radix), radix));
            break;
        }
        default: { /* printed value, mangled, parsed back */
            int radix = rnd_range(0, 31);
            po_sink cs;
            po_reset(&cs);
            FR_printNumF_ctx(po_put_ctx, &cs, rnd_value(radix), radix,
                             rnd_range(0, 12), rnd_range(0, 14), (int)(rnd32() & 1));
            if (cs.len > 0 && (rnd32() & 1))
                cs.buf[rnd32() % (u32)cs.len] = "x.-+ 9"[rnd32() % 6];
            CHECK(po_check_numstr(cs.buf, radix));
            break;
        }
        }
        if (g_fail != before)
            printf("    (fuzz case %ld; rerun with --seed 0x%llx)\n",
                   it, (unsigned long long)seed);
    }
}

/*------------------------------------------------------------------
 * --s32 R: every s32 value at radix R. Slow (snprintf per value).
 */
static void test_s32(int radix)
{
    int64_t v;
    printf("8. Every s32 at radix %d (prec 10 truncated and rounded, D)\n", radix);
    for (v = INT32_MIN; v <= INT32_MAX; v++) {
        int neg;
        char ip[16], fp[41], expect[96];
        po_sink cs;
        int ret;
        s32 n = (s32)v;
        po_exact(n, radix, &neg, ip, fp);
        po_reset(&cs);
        ret = FR_printNumF_ctx(po_put_ctx, &cs, n, radix, 0, 10, 0);
        po_expect_F_from(neg, ip, fp, 0, 10, 0, expect);
        g_checks++;
        if (ret != (int)strlen(expect) || strcmp(cs.buf, expect) != 0)
            CHECK(po_compare("every-s32 truncated", ret, &cs, expect));
        po_reset(&cs);
        ret = FR_printNumF_ctx(po_put_ctx, &cs, n, radix, 0, 10, FR_PRINT_ROUND);
        po_expect_F_from(neg, ip, fp, 0, 10, 1, expect);
        g_checks++;
        if (ret != (int)strlen(expect) || strcmp(cs.buf, expect) != 0)
            CHECK(po_compare("every-s32 rounded", ret, &cs, expect));
        if (radix == 0)
            CHECK(po_check_D(n, 0, 1));
        if ((v & 0xfffffff) == 0)
            printf("    %lld...\n", (long long)v), fflush(stdout);
    }
}

int main(int argc, char **argv)
{
    long iters = 2000000;
    uint64_t seed = 0x5EED2013ull;
    int s32_radix = -1, i;

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--seed") && i + 1 < argc)
            seed = strtoull(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--iters") && i + 1 < argc)
            iters = strtol(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--s32") && i + 1 < argc)
            s32_radix = (int)strtol(argv[++i], NULL, 0);
        else {
            printf("usage: %s [--seed S] [--iters N] [--s32 RADIX]\n", argv[0]);
            return 2;
        }
    }

    printf("=== FR_Math print and parse tests ===\n");
    test_known();
    test_sweep_F();
    test_D();
    test_H();
    test_bad_args();
    test_numstr();
    test_fuzz(iters, seed);
    if (s32_radix >= 0 && s32_radix <= 31)
        test_s32(s32_radix);

    printf("Checks: %lld, failed: %ld\n", g_checks, g_fail);
    if (g_fail) {
        printf("FAIL\n");
        return 1;
    }
    printf("PASS\n");
    return 0;
}
