/* fuzz_arith.cpp - libFuzzer harness for the 2.1.0 arithmetic, the
 * conversion macros, the high-radix transcendental paths and the 2D
 * matrix class.
 *
 * Each input picks one family and its arguments. Integer results are
 * checked exactly against tests/fr_arith_oracle.h and, for the 2D class,
 * against an __int128 reference (fuzz builds are 64-bit clang only).
 * Transcendental results are checked against <math.h> with the budgets
 * of tests/test_saturation.c. Any mismatch aborts, and libFuzzer saves
 * the input. Built with ASan and UBSan, so undefined behavior is caught.
 *
 *   make fuzz-arith                  60 s run (FUZZ_TIME=600 for longer)
 *   build/fuzz_arith crash-<hash>    replay a saved input
 *
 * Input layout: byte 0 selects the family; the next bytes give the
 * arguments (missing bytes read as 0).
 */
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "FR_math.h"
#include "FR_math_2D.h"
#include "fr_arith_oracle.h"

typedef struct { const uint8_t *p; size_t n; } fz_in;

static uint32_t fz_u32(fz_in *in)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) {
        v = (v << 8) | (in->n ? *in->p : 0u);
        if (in->n) { in->p++; in->n--; }
    }
    return v;
}
static unsigned fz_u8(fz_in *in)
{
    unsigned v = in->n ? *in->p : 0u;
    if (in->n) { in->p++; in->n--; }
    return v;
}
static s32 fz_s32(fz_in *in) { return (s32)fz_u32(in); }

#define FZ_CHECK(cond, ...) do { if (!(cond)) {                        \
    fprintf(stderr, "fuzz_arith mismatch: "); fprintf(stderr, __VA_ARGS__); \
    fprintf(stderr, "\n"); abort(); } } while (0)

static double clampd(double v) { return v > 2147483647.0 ? 2147483647.0 : v < -2147483648.0 ? -2147483648.0 : v; }

static void near(const char *fn, double got, double want, unsigned o, double budget, unsigned r, s32 x)
{
    double tol = 2.0 + budget * ldexp(1.0, (int)o);
    FZ_CHECK(fabs(got - want) <= tol, "%s r=%u o=%u x=%ld got %.0f want %.0f", fn, r, o, (long)x, got, want);
}

/* __int128 references for the 2D class */
typedef __int128 i128;
static s64 ref_round_shift128(i128 v, unsigned r)
{
    if (r == 0) return (s64)v;
    i128 h = (i128)1 << (r - 1);
    return (s64)(v >= 0 ? (v + h) >> r : -((-v + h) >> r));
}
static bool ref_divscale(i128 num, unsigned s, i128 den, s32 *out)
{
    bool neg = (num < 0) != (den < 0);
    unsigned __int128 n = (unsigned __int128)(num < 0 ? -num : num);
    unsigned __int128 d = (unsigned __int128)(den < 0 ? -den : den);
    /* num * 2^s may need up to 63 + 60 bits: still below 2^128 */
    n <<= s;
    unsigned __int128 q = n / d, rem = n % d;
    if (rem * 2 >= d) q++;
    if (neg ? q > (unsigned __int128)0x80000000u : q > (unsigned __int128)0x7fffffffu) return false;
    *out = neg ? (s32)(-(s64)q) : (s32)q;
    return true;
}

static void fuzz_2d(fz_in *in)
{
    u16 r = (u16)(fz_u8(in) % 31), r2 = (u16)(fz_u8(in) % 31);
    s32 m[6], n[6];
    for (int i = 0; i < 6; i++) m[i] = fz_s32(in);
    for (int i = 0; i < 6; i++) n[i] = fz_s32(in);
    unsigned op = fz_u8(in) % 4;
    FR_Matrix2D_CPT A(r), B(r2), C(r);
    A.set(m[0], m[1], m[2], m[3], m[4], m[5], r);
    B.set(n[0], n[1], n[2], n[3], n[4], n[5], r2);
    i128 d = (i128)m[0] * m[4] - (i128)m[1] * m[3];
    if (op == 0) {
        s64 e = sat(ref_round_shift128(d, r));
        FZ_CHECK(A.det() == e, "det r=%u", r);
    } else if (op == 1) {
        s32 a[6];
        bool ok = d != 0
            && ref_divscale((i128)m[4], 2u * r, d, &a[0])
            && ref_divscale(-(i128)m[1], 2u * r, d, &a[1])
            && ref_divscale((i128)m[1] * m[5] - (i128)m[2] * m[4], r, d, &a[2])
            && ref_divscale(-(i128)m[3], 2u * r, d, &a[3])
            && ref_divscale((i128)m[0], 2u * r, d, &a[4])
            && ref_divscale((i128)m[2] * m[3] - (i128)m[0] * m[5], r, d, &a[5]);
        C.set(1, 2, 3, 4, 5, 6, r);
        bool got = A.inv(&C);
        FZ_CHECK(got == ok, "inv success r=%u got %d want %d", r, (int)got, (int)ok);
        if (ok) {
            FZ_CHECK(C.m00 == a[0] && C.m01 == a[1] && C.m02 == a[2] &&
                     C.m10 == a[3] && C.m11 == a[4] && C.m12 == a[5] && C.radix == r,
                     "inv entries r=%u", r);
        } else {
            FZ_CHECK(C.m00 == 1 && C.m01 == 2 && C.m02 == 3 && C.m10 == 4 &&
                     C.m11 == 5 && C.m12 == 6, "inv failure changed the output");
        }
    } else {
        /* add / sub with mixed radix: B aligned to A's radix */
        s32 before[6] = { A.m00, A.m01, A.m02, A.m10, A.m11, A.m12 };
        if (op == 2) A.add(&B); else A.sub(&B);
        s32 after[6] = { A.m00, A.m01, A.m02, A.m10, A.m11, A.m12 };
        for (int i = 0; i < 6; i++) {
            i128 b = (r2 > r) ? (i128)ref_round_shift128((i128)n[i], (unsigned)(r2 - r))
                              : (i128)n[i] * ((i128)1 << (r - r2));
            i128 e = (op == 2) ? (i128)before[i] + b : (i128)before[i] - b;
            s64 es = e > I32MAX ? I32MAX : e < I32MIN ? I32MIN : (s64)e;
            FZ_CHECK(after[i] == es, "%s entry %d r=%u r2=%u", op == 2 ? "add" : "sub", i, r, r2);
        }
    }
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    fz_in in = { data, size };
    unsigned sel = fz_u8(&in) % 9;
    s32 x = fz_s32(&in), y = fz_s32(&in);
    unsigned a = fz_u8(&in), b = fz_u8(&in);

    switch (sel) {
    case 0: {                                   /* multiply, radix 0..39 */
        unsigned r = a % 40;
        s32 s = fr_mul_sat(x, y, (u16)r), w = fr_mul(x, y, (u16)r);
        if (r > 31) { FZ_CHECK(s == 0 && w == 0, "mul invalid radix %u", r); break; }
        s64 e = ref_mul(x, y, r);
        FZ_CHECK(s == sat(e), "fr_mul_sat(%ld,%ld,%u)", (long)x, (long)y, r);
        FZ_CHECK(w == wrap(e), "fr_mul(%ld,%ld,%u)", (long)x, (long)y, r);
        break;
    }
    case 1:
        FZ_CHECK(fr_add_sat(x, y) == sat((s64)x + y), "fr_add_sat");
        FZ_CHECK(fr_sub_sat(x, y) == sat((s64)x - y), "fr_sub_sat");
        FZ_CHECK(fr_neg_sat(x) == sat(-(s64)x), "fr_neg_sat");
        FZ_CHECK(fr_abs_sat(x) == sat(x < 0 ? -(s64)x : (s64)x), "fr_abs_sat");
        break;
    case 2: {                                   /* divide, radix 0..39 */
        unsigned r = a % 40;
        s32 q = fr_div_sat(x, y, (u16)r);
        s64 e = (r > 31) ? 0 : (y == 0) ? (x > 0 ? I32MAX : x < 0 ? I32MIN : 0) : ref_div(x, y, r);
        FZ_CHECK(q == e, "fr_div_sat(%ld,%ld,%u)", (long)x, (long)y, r);
        break;
    }
    case 3: {                                   /* rescale and FR_CHRDX */
        u16 ra = (u16)(a % 40), rb = (u16)(b % 40);
        s32 g = fr_rescale_sat(x, ra, rb);
        if (ra > 31 || rb > 31) { FZ_CHECK(g == 0, "rescale invalid"); break; }
        FZ_CHECK(g == ref_rescale(x, ra, rb), "fr_rescale_sat(%ld,%u,%u)", (long)x, ra, rb);
        if (rb <= ra) {
            s64 e = (x >= 0) ? (s64)((u64)x >> (ra - rb))
                             : -(s64)((mag32(x) + ((u64)1 << (ra - rb)) - 1) >> (ra - rb));
            FZ_CHECK(FR_CHRDX(x, ra, rb) == e, "FR_CHRDX narrow");
        } else if (mag32(x) < ((u64)1 << (31 - (rb - ra)))) {
            FZ_CHECK(FR_CHRDX(x, ra, rb) == (s64)x * ((s64)1 << (rb - ra)), "FR_CHRDX widen");
        }
        {
            unsigned r = a % 32;
            s64 e = (x < 0) ? -(s64)(mag32(x) >> r) : (s64)(x >> r);
            FZ_CHECK(FR_INT(x, r) == e, "FR_INT(%ld,%u)", (long)x, r);
        }
        break;
    }
    case 4: {                                   /* inverse trig */
        unsigned r = a % 32, o = b % 32;
        double sc = ldexp(1.0, (int)r), so = ldexp(1.0, (int)o), xr = x / sc;
        double c = fmax(-1.0, fmin(1.0, xr));
        near("acos", FR_acos(x, (u16)r, (u16)o), clampd(acos(c) * so), o, 6e-4, r, x);
        near("asin", FR_asin(x, (u16)r, (u16)o), clampd(asin(c) * so), o, 6e-4, r, x);
        near("atan", FR_atan(x, (u16)r, (u16)o), clampd(atan(xr) * so), o, 6e-5, r, x);
        break;
    }
    case 5: {                                   /* atan2: accuracy and odd symmetry */
        unsigned o = a % 32;
        s32 g = FR_atan2(y, x, (u16)o);
        near("atan2", g, clampd(((x || y) ? atan2((double)y, (double)x) : 0.0) * ldexp(1.0, (int)o)), o, 6e-5, 0, y);
        if (y != 0 && y != (s32)I32MIN)
            FZ_CHECK(FR_atan2(-y, x, (u16)o) == -g, "atan2 symmetry");
        break;
    }
    case 6: {                                   /* logs */
        unsigned r = a % 32, o = b % 32;
        if (x <= 0) {
            FZ_CHECK(FR_log2(x, (u16)r, (u16)o) == FR_LOG2MIN, "log2 domain");
            break;
        }
        double xr = x / ldexp(1.0, (int)r), so = ldexp(1.0, (int)o);
        near("log2", FR_log2(x, (u16)r, (u16)o), clampd(log2(xr) * so), o, 8e-5, r, x);
        near("ln", FR_ln(x, (u16)r, (u16)o), clampd(log(xr) * so), o, 6e-5, r, x);
        near("log10", FR_log10(x, (u16)r, (u16)o), clampd(log10(xr) * so), o, 3e-5, r, x);
        break;
    }
    case 7: {                                   /* powers */
        unsigned r = a % 32;
        double sc = ldexp(1.0, (int)r), xr = x / sc;
        double we = clampd(exp(xr) * sc), wp = clampd(pow(10.0, xr) * sc), w2 = clampd(pow(2.0, xr) * sc);
        FZ_CHECK(fabs(FR_EXP(x, (u16)r) - we) <= 2.0 + 4e-5 * we, "FR_EXP(%ld,%u)=%ld want %.0f", (long)x, r, (long)FR_EXP(x, (u16)r), we);
        FZ_CHECK(fabs(FR_POW10(x, (u16)r) - wp) <= 2.0 + 4e-5 * wp, "FR_POW10(%ld,%u)", (long)x, r);
        FZ_CHECK(fabs(FR_pow2(x, (u16)r) - w2) <= 2.0 + 4e-5 * w2, "FR_pow2(%ld,%u)=%ld want %.0f", (long)x, r, (long)FR_pow2(x, (u16)r), w2);
        break;
    }
    default:
        in.p = data + (size > 1 ? 1 : size);
        in.n = size > 1 ? size - 1 : 0;
        fuzz_2d(&in);
        break;
    }
    return 0;
}
