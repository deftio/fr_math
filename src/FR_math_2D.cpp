/**
 *
 *	@file FR_math_2D.cpp - c++ implementation file for fixed radix math
 *                       - 2D simple matrices
 *
 *	@copy Copyright (C) <2001-2026>  <M. A. Chatterjee>
 *  @author M A Chatterjee <deftio [at] deftio [dot] com>
 *	@version 2.1.0 M. A. Chatterjee, cleaned up naming
 *
 *  This file contains integer math settable fixed point radix math routines for
 *  use on systems in which floating point is not desired or unavailable.
 *
 *	This software is provided 'as-is', without any express or implied
 *	warranty. In no event will the authors be held liable for any damages
 *	arising from the use of this software.
 *
 *	Permission is granted to anyone to use this software for any purpose,
 *	including commercial applications, and to alter it and redistribute it
 *	freely, subject to the following restrictions:
 *
 *	1. The origin of this software must not be misrepresented; you must not
 *	claim that you wrote the original software. If you use this software
 *	in a product, please place an acknowledgment in the product documentation.
 *
 *	2. Altered source versions must be plainly marked as such, and must not be
 *	misrepresented as being the original software.
 *
 *	3. This notice may not be removed or altered from any source
 *	distribution.
 *
 */

#include "FR_math_2D.h"
#include "FR_math.h"
// namespace FR_MATH {
//=======================================================
//  Matrix Functions

void FR_Matrix2D_CPT::ID()
{
	m00 = I2FR(1, radix);
	m01 = 0;
	m02 = 0;

	m10 = 0;
	m11 = I2FR(1, radix);
	m12 = 0;

	fast = checkfast();
}

//=======================================================
// Wide-arithmetic helpers. Matrix products are kept in s64 and rounded
// and clamped once, so cancellation between terms is exact.

static s32 fr2d_clamp(s64 v)
{
	if (v > (s64)0x7fffffff)
		return FR_OVERFLOW_POS;
	if (v < -(s64)0x7fffffff - 1)
		return FR_OVERFLOW_NEG;
	return (s32)v;
}

// v / 2^r rounded to nearest, ties away from zero (r <= 62, |v| < 2^63 - 2^62)
static s64 fr2d_round_shift(s64 v, u16 r)
{
	s64 half;
	if (r == 0)
		return v;
	half = (s64)1 << (r - 1);
	if (v >= 0)
		return (v + half) >> r;
	return -((-v + half) >> r);
}

// round(num * 2^s / den), ties away from zero, by binary long division
// (num * 2^s can exceed 64 bits). Returns false when the quotient does not
// fit in s32. |num| and |den| are below 2^63; den != 0.
static bool fr2d_div_scaled(s64 num, u16 s, s64 den, s32 *out)
{
	u64 un = (num < 0) ? (u64)0 - (u64)num : (u64)num;
	u64 ud = (den < 0) ? (u64)0 - (u64)den : (u64)den;
	u64 lim = ((num < 0) != (den < 0)) ? (u64)0x80000000u : (u64)0x7fffffffu;
	u64 q = un / ud;
	u64 rem = un % ud;
	u16 i;
	if (q > lim)
		return false;
	for (i = 0; i < s; i++)
	{
		q <<= 1;
		rem <<= 1;                 // rem < ud < 2^63, so no overflow
		if (rem >= ud)
		{
			rem -= ud;
			q |= 1;
		}
		if (q > lim)
			return false;
	}
	if (rem >= ud - rem)           // 2*rem >= ud: round away from zero
		q++;
	if (q > lim)
		return false;
	*out = ((num < 0) != (den < 0)) ? (s32)(0 - (s64)q) : (s32)q;
	return true;
}

// v (at radix rv) aligned to radix r: rounded when narrowing, exact when widening
static s64 fr2d_align(s32 v, u16 rv, u16 r)
{
	if (rv > r)
		return fr2d_round_shift((s64)v, (u16)(rv - r));
	return (s64)v * ((s64)1 << (r - rv));
}

// a + b or a - b, with b (at radix rb) aligned to radix r, saturated.
// One out-of-line helper for add() and sub() keeps them small.
static s32 fr2d_addsub(s32 a, s32 b, u16 rb, u16 r, bool neg)
{
	s64 t = fr2d_align(b, rb, r);
	return fr2d_clamp(neg ? (s64)a - t : (s64)a + t);
}

// a Q16.16 trig value at the matrix radix (floor when narrowing, as 2.0.x)
static s32 fr2d_from_r16(s32 v, u16 r)
{
	if (r <= FR_TRIG_OUT_PREC)
		return v >> (FR_TRIG_OUT_PREC - r);
	return (s32)((s64)v * ((s64)1 << (r - FR_TRIG_OUT_PREC)));
}

// det() computes the determinant based on the assumption that these are
// coordinate x-form matrices and not general purpose 3x3 matrices.
// det = m00 * m11 - m01 * m10, both products in s64 (the difference
// stays below 2^63), then one rounding to the matrix radix and one clamp.
s32 FR_Matrix2D_CPT ::det()
{
	s64 d = (s64)m00 * m11 - (s64)m01 * m10;
	return fr2d_clamp(fr2d_round_shift(d, radix));
}

// inv() computes inverse of a coordinate transform matrix
// actual representation is as below:
// m00	m01	m02
// m10	m11	m12
// 0	0	1
// The 2x2 part is the adjugate over the determinant; the translation is
// -A^-1 t. Every entry divides a wide numerator by the unrounded
// determinant (at radix 2*radix), so a determinant that would round to
// zero at the matrix radix still inverts. The result is built in a
// temporary: on failure (singular, aliased, or an entry that does not fit
// in s32) *npI is left unchanged.
// This is not a performance issue as it only runs when the user changes
// the zoom or rotation etc.  This fn is not called in the rendering loop.

bool FR_Matrix2D_CPT ::inv(FR_Matrix2D_CPT *npI)
{
	s64 d, n02, n12;
	s32 a00, a01, a02, a10, a11, a12;
	u16 r2 = (u16)(radix * 2);

	if (npI == this)
		return false;

	d = (s64)m00 * m11 - (s64)m01 * m10;
	if (0 == d)
		return false;

	n02 = (s64)m01 * m12 - (s64)m02 * m11;
	n12 = (s64)m02 * m10 - (s64)m00 * m12;

	if (!fr2d_div_scaled((s64)m11, r2, d, &a00) ||
		!fr2d_div_scaled(-(s64)m01, r2, d, &a01) ||
		!fr2d_div_scaled(n02, radix, d, &a02) ||
		!fr2d_div_scaled(-(s64)m10, r2, d, &a10) ||
		!fr2d_div_scaled((s64)m00, r2, d, &a11) ||
		!fr2d_div_scaled(n12, radix, d, &a12))
		return false;

	npI->m00 = a00;
	npI->m01 = a01;
	npI->m02 = a02;
	npI->m10 = a10;
	npI->m11 = a11;
	npI->m12 = a12;
	npI->radix = radix;
	npI->checkfast();

	return true;
}
//===============================================================
// compute inverse of self, note some matrices not invertable
bool FR_Matrix2D_CPT ::inv()
{
	FR_Matrix2D_CPT n;
	if (!inv(&n))
		return false;
	*this = n;
	return true;
}
//================================================================
// set up an integer rotation in degrees.
void FR_Matrix2D_CPT ::setrotate(s16 deg)
{
	m00 = fr2d_from_r16(FR_CosI(deg), radix);
	m01 = fr2d_from_r16(-(FR_SinI(deg)), radix);
	m10 = fr2d_from_r16(FR_SinI(deg), radix);
	m11 = fr2d_from_r16(FR_CosI(deg), radix);
	checkfast();
}
//================================================================
// set up a rotation with fixed radix input precision
void FR_Matrix2D_CPT ::setrotate(s16 deg, u16 deg_radix)
{
	m00 = fr2d_from_r16(FR_Cos(deg, deg_radix), radix);
	m01 = fr2d_from_r16(-(FR_Sin(deg, deg_radix)), radix);
	m10 = fr2d_from_r16(FR_Sin(deg, deg_radix), radix);
	m11 = fr2d_from_r16(FR_Cos(deg, deg_radix), radix);
	checkfast();
}
//================================================================
// Add two matrices together

void FR_Matrix2D_CPT ::add(const FR_Matrix2D_CPT *pAdd)
{
	// align pAdd to this radix in s64, then add and clamp once
	u16 r = pAdd->radix;
	m00 = fr2d_addsub(m00, pAdd->m00, r, radix, false);
	m01 = fr2d_addsub(m01, pAdd->m01, r, radix, false);
	m02 = fr2d_addsub(m02, pAdd->m02, r, radix, false);
	m10 = fr2d_addsub(m10, pAdd->m10, r, radix, false);
	m11 = fr2d_addsub(m11, pAdd->m11, r, radix, false);
	m12 = fr2d_addsub(m12, pAdd->m12, r, radix, false);
	checkfast();
}
//=======================================================
// Sub two matrices this -= pSub

void FR_Matrix2D_CPT ::sub(const FR_Matrix2D_CPT *pSub)
{
	// align pSub to this radix in s64, then subtract and clamp once
	u16 r = pSub->radix;
	m00 = fr2d_addsub(m00, pSub->m00, r, radix, true);
	m01 = fr2d_addsub(m01, pSub->m01, r, radix, true);
	m02 = fr2d_addsub(m02, pSub->m02, r, radix, true);
	m10 = fr2d_addsub(m10, pSub->m10, r, radix, true);
	m11 = fr2d_addsub(m11, pSub->m11, r, radix, true);
	m12 = fr2d_addsub(m12, pSub->m12, r, radix, true);
	checkfast();
}

//=======================================================
// set a matrix with the provided data

void FR_Matrix2D_CPT ::set(s32 a00, s32 a01, s32 a02, s32 a10, s32 a11, s32 a12, u16 nRadix)
{
	m00 = a00;
	m01 = a01;
	m02 = a02;
	m10 = a10;
	m11 = a11;
	m12 = a12;
	radix = (nRadix <= FR_MAT_MAXRADIX) ? nRadix : (u16)FR_MAT_DEFPREC;
	checkfast();
}
//=======================================================
// standard matrix operators

FR_Matrix2D_CPT &FR_Matrix2D_CPT ::operator+=(const FR_Matrix2D_CPT &nM)
{
	add(&nM);
	return *this;
}

FR_Matrix2D_CPT &FR_Matrix2D_CPT ::operator-=(const FR_Matrix2D_CPT &nM)
{
	sub(&nM);
	return *this;
}

FR_Matrix2D_CPT &FR_Matrix2D_CPT ::operator*=(const s32 &X)
{
	m00 = fr_mul_sat(m00, X, radix);
	m01 = fr_mul_sat(m01, X, radix);
	m02 = fr_mul_sat(m02, X, radix);
	m10 = fr_mul_sat(m10, X, radix);
	m11 = fr_mul_sat(m11, X, radix);
	m12 = fr_mul_sat(m12, X, radix);
	checkfast();
	return *this;
}

FR_Matrix2D_CPT &FR_Matrix2D_CPT ::operator=(const FR_Matrix2D_CPT &nM)
{
	m00 = nM.m00;
	m01 = nM.m01;
	m02 = nM.m02;
	m10 = nM.m10;
	m11 = nM.m11;
	m12 = nM.m12;
	radix = nM.radix;
	checkfast();
	return *this;
}
//} //end namespace FR_MATH
