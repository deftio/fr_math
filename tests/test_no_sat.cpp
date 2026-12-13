/*
 * test_no_sat.cpp - checks the FR_NO_SAT build.
 *
 * FR_math.c and FR_math_2D.cpp are compiled with -DFR_NO_SAT (see the
 * test-no-sat make target). fr_mul and fr_mul_sat must still work, and
 * the 2D class, which uses fr_mul_sat, must still saturate. The make
 * target also checks with nm that the six optional _sat functions are
 * absent from the object.
 */
#include <stdio.h>
#include "FR_math.h"
#include "FR_math_2D.h"

static int failures = 0;

static void check(int cond, const char *what)
{
	if (!cond) {
		printf("  FAIL: %s\n", what);
		failures++;
	}
}

int main(void)
{
	/* 1.5 * 2.25 = 3.375 at radix 16 */
	check(fr_mul(98304, 147456, 16) == 221184, "fr_mul radix 16");
	/* 1.5 * 2.25 at radix 8 */
	check(fr_mul(384, 576, 8) == 864, "fr_mul radix 8");
	check(fr_mul_sat(0x7fffffff, 0x7fffffff, 16) == FR_OVERFLOW_POS,
	      "fr_mul_sat saturates high");
	check(fr_mul_sat(0x7fffffff, -0x7fffffff, 16) == FR_OVERFLOW_NEG,
	      "fr_mul_sat saturates low");
	check(fr_mul_sat(5, 7, 40) == 0, "fr_mul_sat invalid radix");

	FR_Matrix2D_CPT m(16);           /* identity: m00 = m11 = 1.0 */
	m *= 0x7fffffff;                 /* 1.0 * huge saturates */
	check(m.m00 == FR_OVERFLOW_POS, "2D *= saturates with FR_NO_SAT");

	printf("  FR_NO_SAT build: %s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
