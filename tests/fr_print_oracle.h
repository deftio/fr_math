/* fr_print_oracle.h - reference outputs and checkers for the FR_Math
 * print functions and FR_numstr.
 *
 * Shared by tests/test_print.c (every-input sweeps and a seeded random
 * fuzzer, run by `make test`) and tests/fuzz_print.c (libFuzzer, run by
 * `make fuzz`). Header-only: every function is static.
 *
 * The references do not reuse any of the library's algorithms:
 *   - FR_printNumF: a value n / 2^radix (radix <= 31) is exactly a
 *     double with at most 31 fractional decimal digits, so the C
 *     library prints it exactly with "%.40f". The truncated and rounded
 *     forms are then cut and rounded as decimal strings.
 *   - FR_printNumD / FR_printNumH: "%*ld" and "%0*lx".
 *   - FR_numstr: strtod on the same prefix, with the 9-digit truncation
 *     and saturation bounds from the API contract.
 * Every checker returns 0 on a match. On a mismatch it prints the
 * arguments, the expected and the actual output, and returns 1.
 */
#ifndef FR_PRINT_ORACLE_H
#define FR_PRINT_ORACLE_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "FR_math.h"

#define PO_BUF 600          /* largest output a harness asks for */
#define PO_MAX_PREC 500     /* harness limit on prec / digits / pad */

/*------------------------------------------------------------------
 * Output sink. The callbacks return -1 (like EOF): the library must
 * ignore the return value of f.
 */
typedef struct {
    char buf[PO_BUF + 1];
    int len;        /* characters received (may exceed PO_BUF) */
} po_sink;

static po_sink po_plain_sink;       /* target of the f(c) forms */

static void po_reset(po_sink *s) { s->len = 0; s->buf[0] = 0; }

static void po_add(po_sink *s, char c)
{
    if (s->len < PO_BUF) {
        s->buf[s->len] = c;
        s->buf[s->len + 1] = 0;
    }
    s->len++;
}

static int po_put_plain(char c) { po_add(&po_plain_sink, c); return -1; }
static int po_put_ctx(void *ctx, char c) { po_add((po_sink *)ctx, c); return -1; }

/*------------------------------------------------------------------
 * References
 */

/* Exact decimal expansion of n / 2^radix: sign, integer digits, and the
 * first 40 fractional digits (exact: there are at most 31). */
static void po_exact(s32 n, int radix, int *neg, char ip[16], char fp[41])
{
    char tmp[96], *p, *dot;
    size_t k;
    snprintf(tmp, sizeof tmp, "%.40f", ldexp((double)n, -radix));
    p = tmp;
    *neg = (*p == '-');
    if (*neg) p++;
    dot = strchr(p, '.');
    k = (size_t)(dot - p);
    memcpy(ip, p, k);
    ip[k] = 0;
    memcpy(fp, dot + 1, 40);
    fp[40] = 0;
}

/* Expected FR_printNumF output from an exact expansion. round: half
 * away from zero at prec digits (first dropped digit >= 5). */
static void po_expect_F_from(int neg, const char *ip, const char *fp,
                             int pad, int prec, int round, char *out)
{
    char dig[PO_BUF + 32], body[PO_BUF + 32];
    int ni = (int)strlen(ip), nd, i, len, b = 0;

    if (prec < 0) prec = 0;
    memcpy(dig, ip, (size_t)ni);
    for (i = 0; i < prec; i++)
        dig[ni + i] = (i < 40) ? fp[i] : '0';
    nd = ni + prec;
    dig[nd] = 0;

    if (round && prec < 40 && fp[prec] >= '5') {
        for (i = nd - 1; i >= 0; i--) {
            if (dig[i] == '9') { dig[i] = '0'; continue; }
            dig[i]++;
            break;
        }
        if (i < 0) {                    /* carry out: 9.99 -> 10.00 */
            memmove(dig + 1, dig, (size_t)nd + 1);
            dig[0] = '1';
            ni++;
            nd++;
        }
    }

    if (neg) body[b++] = '-';
    memcpy(body + b, dig, (size_t)ni);
    b += ni;
    if (prec > 0) {
        body[b++] = '.';
        memcpy(body + b, dig + ni, (size_t)prec);
        b += prec;
    }
    body[b] = 0;

    len = 0;
    while (pad - len > b) out[len++] = ' ';
    memcpy(out + len, body, (size_t)b + 1);
}

static void po_expect_F(s32 n, int radix, int pad, int prec, int round, char *out)
{
    int neg;
    char ip[16], fp[41];
    po_exact(n, radix, &neg, ip, fp);
    po_expect_F_from(neg, ip, fp, pad, prec, round, out);
}

static void po_expect_D(s32 n, int pad, char *out)
{
    snprintf(out, PO_BUF + 1, "%*ld", pad < 0 ? 0 : pad, (long)n);
}

static void po_expect_H(u32 n, int digits, int prefix, char *out)
{
    snprintf(out, PO_BUF + 1, "%s%0*lx", prefix ? "0x" : "",
             digits < 0 ? 0 : digits, (unsigned long)n);
}

/*------------------------------------------------------------------
 * Checkers
 */

static int po_compare(const char *what, int ret, const po_sink *s,
                      const char *expect)
{
    int elen = (int)strlen(expect);
    if (ret == elen && s->len == elen && strcmp(s->buf, expect) == 0)
        return 0;
    printf("  FAIL %s\n    expect \"%s\" (len %d)\n    got    \"%s\" (len %d, returned %d)\n",
           what, expect, elen, s->len <= PO_BUF ? s->buf : "<overflow>", s->len, ret);
    return 1;
}

static int po_compare_bad(const char *what, int ret, const po_sink *s)
{
    if (ret == -1 && s->len == 0)
        return 0;
    printf("  FAIL %s\n    expect -1 and no output, got %d and %d chars\n",
           what, ret, s->len);
    return 1;
}

/* FR_printNumF (form 0, truncates) or FR_printNumF_ctx (form 1, flags). */
static int po_check_F(s32 n, int radix, int pad, int prec, int flags, int form)
{
    char expect[PO_BUF + 64], what[160];
    po_sink cs, *s = form ? &cs : &po_plain_sink;
    int ret, round = form ? (flags & FR_PRINT_ROUND) : 0;

    po_reset(s);
    ret = form ? FR_printNumF_ctx(po_put_ctx, &cs, n, radix, pad, prec, flags)
               : FR_printNumF(po_put_plain, n, radix, pad, prec);
    snprintf(what, sizeof what, "%s(n=%ld, radix=%d, pad=%d, prec=%d, flags=%d)",
             form ? "FR_printNumF_ctx" : "FR_printNumF", (long)n, radix, pad, prec,
             form ? flags : 0);
    if (radix < 0 || radix > 31)
        return po_compare_bad(what, ret, s);
    po_expect_F(n, radix, pad, prec, round, expect);
    return po_compare(what, ret, s, expect);
}

/* FR_printNumD (form 0, int) or FR_printNumD_ctx (form 1, s32). */
static int po_check_D(s32 n, int pad, int form)
{
    char expect[PO_BUF + 64], what[120];
    po_sink cs, *s = form ? &cs : &po_plain_sink;
    int ret;

    po_reset(s);
    ret = form ? FR_printNumD_ctx(po_put_ctx, &cs, n, pad)
               : FR_printNumD(po_put_plain, (int)n, pad);
    snprintf(what, sizeof what, "%s(n=%ld, pad=%d)",
             form ? "FR_printNumD_ctx" : "FR_printNumD", (long)n, pad);
    po_expect_D(form ? n : (s32)(int)n, pad, expect);
    return po_compare(what, ret, s, expect);
}

/* FR_printNumH (form 0: int, sizeof(int) * 2 digits) or
 * FR_printNumH_ctx (form 1: u32, digits). */
static int po_check_H(u32 n, int digits, int prefix, int form)
{
    char expect[PO_BUF + 64], what[120];
    po_sink cs, *s = form ? &cs : &po_plain_sink;
    int ret;

    po_reset(s);
    if (form) {
        ret = FR_printNumH_ctx(po_put_ctx, &cs, n, digits, prefix);
        po_expect_H(n, digits, prefix, expect);
    } else {
        ret = FR_printNumH(po_put_plain, (int)n, prefix);
        po_expect_H((u32)(unsigned int)(int)n, (int)(sizeof(int) * 2), prefix, expect);
    }
    snprintf(what, sizeof what, "%s(n=0x%lx, digits=%d, prefix=%d)",
             form ? "FR_printNumH_ctx" : "FR_printNumH", (unsigned long)n,
             form ? digits : (int)(sizeof(int) * 2), prefix);
    return po_compare(what, ret, s, expect);
}

/*------------------------------------------------------------------
 * FR_numstr
 *
 * Contract: skip ' ' and '\t', optional sign, decimal digits, optional
 * '.' and digits; the first 9 fractional digits are used, and the
 * result is (integer + fraction) * 2^radix truncated toward zero,
 * saturated to [INT32_MIN, INT32_MAX]. NULL, "" and radix > 31 give 0.
 * The reference is strtod on the same prefix; the allowed difference
 * is the 9-digit truncation (2^radix * 1e-9) plus 1 LSB.
 */
static int po_check_numstr(const char *str, int radix)
{
    char pre[PO_BUF + 1];
    const char *p = str;
    size_t k = 0;
    double ref, tol;
    s32 got = FR_numstr(str, (u16)radix);

    if (!str || !*str || radix > 31) {
        if (got == 0) return 0;
        printf("  FAIL FR_numstr(\"%s\", %d): expect 0, got %ld\n",
               str ? str : "(null)", radix, (long)got);
        return 1;
    }

    /* The prefix FR_numstr consumes. */
    while (*p == ' ' || *p == '\t') p++;
    if ((*p == '-' || *p == '+') && k < PO_BUF) pre[k++] = *p++;
    while (*p >= '0' && *p <= '9' && k < PO_BUF) pre[k++] = *p++;
    if (*p == '.' && k < PO_BUF) {
        pre[k++] = *p++;
        while (*p >= '0' && *p <= '9' && k < PO_BUF) pre[k++] = *p++;
    }
    pre[k] = 0;

    ref = ldexp(strtod(pre, NULL), radix);
    tol = ldexp(1e-9, radix) + 1.0;

    if (ref >= 2147483647.0 + tol) {
        if (got == FR_OVERFLOW_POS) return 0;
    } else if (ref <= -2147483648.0 - tol) {
        if (got == FR_OVERFLOW_NEG) return 0;
    } else {
        double clamped = ref > 2147483647.0 ? 2147483647.0
                       : ref < -2147483648.0 ? -2147483648.0 : ref;
        /* Truncation toward zero: |got| <= |ref|, within tol. */
        if (fabs((double)got - clamped) <= tol &&
            fabs((double)got) <= fabs(clamped) + 1e-6)
            return 0;
    }
    printf("  FAIL FR_numstr(\"%s\", %d) = %ld, reference %.3f\n",
           str, radix, (long)got, ref);
    return 1;
}

/* Round trip: FR_numstr(FR_printNumF(n, radix, prec 9)) is n truncated
 * toward zero at 9 decimal digits: off by at most 2^radix * 1e-9 + 1
 * LSB, toward zero. INT32_MIN at radix 0 parses back exactly (the
 * negative limit is 2^31). */
static int po_check_roundtrip(s32 n, int radix)
{
    po_sink cs;
    s32 back;
    double diff, tol;

    if (radix < 0 || radix > 31) return 0;
    po_reset(&cs);
    FR_printNumF_ctx(po_put_ctx, &cs, n, radix, 0, 9, 0);
    back = FR_numstr(cs.buf, (u16)radix);
    diff = (double)n - (double)back;
    tol = ldexp(1e-9, radix) + 1.0;
    if ((n >= 0 ? (diff >= 0 && diff <= tol) : (diff <= 0 && -diff <= tol)))
        return 0;
    printf("  FAIL round trip n=%ld radix=%d: printed \"%s\", parsed %ld\n",
           (long)n, radix, cs.buf, (long)back);
    return 1;
}

#endif /* FR_PRINT_ORACLE_H */
