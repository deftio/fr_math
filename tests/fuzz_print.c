/* fuzz_print.c - libFuzzer harness for the FR_Math print functions and
 * FR_numstr.
 *
 * Each input picks one function and its arguments; the output is
 * checked against the references in tests/fr_print_oracle.h, and any
 * mismatch aborts (libFuzzer then saves the input). Built with ASan and
 * UBSan, so memory errors and undefined behavior are also caught.
 *
 *   make fuzz                       60 s run (FUZZ_TIME=600 for longer)
 *   build/fuzz_print crash-<hash>   replay a saved input
 *
 * Needs clang with libFuzzer (on Linux, any clang; on macOS, Homebrew
 * llvm: Apple's clang does not ship libFuzzer). CI runs it on every push.
 *
 * Input layout: byte 0 selects the function, the next bytes give the
 * arguments (missing bytes read as 0), and for FR_numstr the rest of
 * the input is the string.
 */
#include <stdint.h>
#include <stddef.h>
#include "fr_print_oracle.h"

typedef struct { const uint8_t *p; size_t n; } fz_in;

static uint32_t fz_u32(fz_in *in)
{
    uint32_t v = 0;
    int i;
    for (i = 0; i < 4; i++) {
        v = (v << 8) | (in->n ? *in->p : 0u);
        if (in->n) { in->p++; in->n--; }
    }
    return v;
}

static int fz_u8(fz_in *in)
{
    int v = in->n ? *in->p : 0;
    if (in->n) { in->p++; in->n--; }
    return v;
}

/* Small signed ranges that cover the edges: radix -8..39, width -8..
 * 119 (pad, prec, digits). */
static int fz_radix(fz_in *in) { return fz_u8(in) % 48 - 8; }
static int fz_width(fz_in *in) { return fz_u8(in) % 128 - 8; }

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    fz_in in;
    int fail = 0;
    in.p = data;
    in.n = size;

    switch (fz_u8(&in) % 6) {
    case 0: case 1: {   /* FR_printNumF / _ctx */
        s32 n = (s32)fz_u32(&in);
        int radix = fz_radix(&in);
        int pad = fz_width(&in);
        int prec = fz_width(&in);
        int flags = (int)fz_u32(&in);
        fail = po_check_F(n, radix, pad, prec, flags, fz_u8(&in) & 1);
        if (!fail && radix >= 0 && radix <= 31)
            fail = po_check_roundtrip(n, radix);
        break;
    }
    case 2: {           /* FR_printNumD / _ctx */
        s32 n = (s32)fz_u32(&in);
        int pad = fz_width(&in);
        fail = po_check_D(n, pad, fz_u8(&in) & 1);
        break;
    }
    case 3: {           /* FR_printNumH / _ctx */
        u32 n = fz_u32(&in);
        int digits = fz_width(&in);
        int prefix = fz_u8(&in) & 1;
        fail = po_check_H(n, digits, prefix, fz_u8(&in) & 1);
        break;
    }
    default: {          /* FR_numstr on the rest of the input */
        char str[256];
        int radix = fz_u8(&in) % 40;
        size_t k = in.n < sizeof str - 1 ? in.n : sizeof str - 1;
        memcpy(str, in.p, k);
        str[k] = 0;
        fail = po_check_numstr(str, radix);
        break;
    }
    }
    if (fail)
        abort();
    return 0;
}
