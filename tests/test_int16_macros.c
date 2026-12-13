/* test_int16_macros.c - compile-time check of the conversion macros on a
 * 16-bit-int target (AVR: Arduino Uno/Nano, also MSP430).
 *
 * Every check is a constant expression, so the file needs no runtime: it is
 * compiled for the host (`make test-int16`) and for AVR (clang --target=avr
 * in `make test-int16`, avr-gcc in CI). A failed check is a compile error
 * naming the line.
 *
 * Regression: through 2.0.13 I2FR shifted a plain int, so on AVR
 * I2FR(100, 12) was 16384 and the basic-math sketch printed a * b = 20.
 */
#include "FR_math.h"

#define FR_CT_ASSERT(name, cond) typedef char name[(cond) ? 1 : -1]

/* The values the basic-math sketch builds (radix 12). */
FR_CT_ASSERT(i2fr_100_r12, I2FR(100, 12) == 409600L);
FR_CT_ASSERT(i2fr_37_r12,  I2FR(37, 12) == 151552L);
FR_CT_ASSERT(i2fr_42_r12,  I2FR(42, 12) == 172032L);
FR_CT_ASSERT(i2fr_size,    sizeof(I2FR(1, 0)) == 4);

/* Negative and edge values: x * 2^r, no 16-bit truncation. */
FR_CT_ASSERT(i2fr_neg,     I2FR(-3, 12) == -12288L);
FR_CT_ASSERT(i2fr_neg16,   I2FR(-50, 16) == -3276800L);
FR_CT_ASSERT(i2fr_r30,     I2FR(1, 30) == 1073741824L);
FR_CT_ASSERT(i2fr_min,     I2FR(-1, 31) == (-2147483647L - 1));
FR_CT_ASSERT(i2fr_s16,     I2FR((s16)-32768, 15) == -1073741824L);
FR_CT_ASSERT(fr2i_back,    FR2I(I2FR(-37, 12), 12) == -37);

/* FR_CHRDX widening is done in 32 bits. (Narrowing is not checked here:
 * gcc 5 does not fold it as a constant, and it does not depend on int.) */
FR_CT_ASSERT(chrdx_wide,   FR_CHRDX(I2FR(42, 12), 12, 20) == 44040192L);
FR_CT_ASSERT(chrdx_s16,    FR_CHRDX((s16)100, 4, 16) == 409600L);
FR_CT_ASSERT(chrdx_neg,    FR_CHRDX((s16)-3, 4, 8) == -48);
FR_CT_ASSERT(chrdx_u16r,   FR_CHRDX(I2FR(5, 4), (u16)4, (u16)16) == 327680L);

/* FR_NUM: integer part widened, fraction scaled in 64 bits. */
FR_CT_ASSERT(num_pos,      FR_NUM(100, 5, 1, 12) == 411648L);
FR_CT_ASSERT(num_neg,      FR_NUM(-3, 5, 1, 8) == -896);
FR_CT_ASSERT(num_neg16,    FR_NUM(-3, 5, 1, 16) == -229376L);
FR_CT_ASSERT(num_frac28,   FR_NUM(0, 9999, 4, 28) == 268408612L);

/* ISO C forbids an empty translation unit; also gives the host a main. */
int main(void) { return 0; }
