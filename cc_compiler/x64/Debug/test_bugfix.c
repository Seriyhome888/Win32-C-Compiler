#include <stdio.h>
#include <assert.h>
#include <math.h>
#include <stdarg.h>

/* 1. Prototype argument conversions (direct, indirect, variadic) */
static double take_double(double d) {
	return d * 2.0;
}

static float take_float(float f) {
	return f + 0.5f;
}

static int take_int(int x) {
	return x + 10;
}

static unsigned int take_uint(unsigned int u) {
	return u + 1u;
}

static int take_uchar(unsigned char c) {
	return (int)c;
}

static int take_schar(signed char c) {
	return (int)c;
}

static double mix_args(int a, unsigned int b, float c, double d) {
	return (double)a + (double)b + (double)c + d;
}

static double variadic_after_float(float fixed_f, ...) {
	va_list ap;
	double second;
	va_start(ap, fixed_f);
	second = va_arg(ap, double);
	va_end(ap);
	return (double)fixed_f + second;
}

/* 2. Implicit return value conversions */
static double ret_double_from_int(int x) { return x; }
static double ret_double_from_uint(unsigned int u) { return u; }
static double ret_double_from_float(float f) { return f; }
static float ret_float_from_int(int x) { return x; }
static float ret_float_from_uint(unsigned int u) { return u; }
static float ret_float_from_double(double d) { return d; }
static int ret_int_from_double(double d) { return d; }
static int ret_int_from_float(float f) { return f; }
static unsigned int ret_uint_from_double(double d) { return d; }
static unsigned int ret_uint_from_float(float f) { return f; }
static unsigned char ret_uchar_from_int(int x) { return x; }
static short ret_short_from_int(int x) { return x; }

/* 3. Compound assignment single-evaluation helpers */
static int g_side_effects = 0;

static int next_index(int val) {
	g_side_effects++;
	return val;
}

static int* get_int_ptr(int* p) {
	g_side_effects++;
	return p;
}

static double* get_dbl_ptr(double* p) {
	g_side_effects++;
	return p;
}

static float* get_flt_ptr(float* p) {
	g_side_effects++;
	return p;
}

/* 4. Block-scoped shadowing */
static int test_shadowing(void) {
	int x = 100;
	int sum = 0;
	{
		int x = 1;
		sum += x;
	}
	{
		int x = 2;
		sum += x;
		{
			int x = 30;
			sum += x;
		}
		sum += x;
	}
	sum += x;
	return sum; /* 1 + 2 + 30 + 2 + 100 = 135 */
}

static int test_sibling_static(void) {
	int r = 0;
	{
		static int s = 10;
		s += 1;
		r += s;
	}
	{
		static int s = 100;
		s += 5;
		r += s;
	}
	return r;
}

/* 5. Dynamic FP helpers to prevent host constant-folding masking bugs */
static double make_zero_d(void) { return 0.0; }
static float make_zero_f(void) { return 0.0f; }

int main(void) {
	/* --- 1. Parenthesized double literals (TOKEN_DOUBLE_LIT vs TOKEN_DOUBLE) --- */
	double d1 = (1.5);
	double d2 = (2.25) + (3.75);
	double inf_d = (1e308 * 1e308);
	assert(d1 == 1.5);
	assert(d2 == 6.0);
	assert(inf_d > 1e300);

	/* --- 2. Prototype argument conversions (direct & indirect) --- */
	assert(take_double(5) == 10.0);
	assert(take_double(2.5f) == 5.0);
	assert(take_double(3000000000u) == 6000000000.0);
	assert(take_float(3) == 3.5f);
	assert(take_float(4.25) == 4.75f);
	assert(take_int(7.9) == 17);
	assert(take_int(-3.9f) == 7);
	assert(take_uint(3000000000.0) == 3000000001u);
	assert(take_uchar(0x1AB) == 0xAB);
	assert(take_schar(0xFF) == -1);
	assert(mix_args(-10, 3000000000u, 2.5f, 7.5) == 3000000000.0);

	{
		float f_arg1 = 1.5f;
		float f_arg2 = 2.25f;
		assert(variadic_after_float(f_arg1, f_arg2) == 3.75);
	}

	{
		double (*fp_d)(double) = take_double;
		float (*fp_f)(float) = take_float;
		int (*fp_i)(int) = take_int;
		unsigned int (*fp_u)(unsigned int) = take_uint;
		assert(fp_d(6) == 12.0);
		assert(fp_f(2) == 2.5f);
		assert(fp_i(9.8) == 19);
		assert(fp_u(2500000000.0) == 2500000001u);
	}

	/* --- 3. Implicit return conversions --- */
	assert(ret_double_from_int(-42) == -42.0);
	assert(ret_double_from_uint(3000000000u) == 3000000000.0);
	assert(ret_double_from_float(1.25f) == 1.25);
	assert(ret_float_from_int(12) == 12.0f);
	assert(ret_float_from_uint(2147483648u) == 2147483648.0f);
	assert(ret_float_from_double(6.5) == 6.5f);
	assert(ret_int_from_double(42.9) == 42);
	assert(ret_int_from_float(-8.7f) == -8);
	assert(ret_uint_from_double(3500000000.0) == 3500000000u);
	assert(ret_uint_from_float(2147483648.0f) == 2147483648u);
	assert(ret_uchar_from_int(0x1234) == 0x34);
	assert(ret_short_from_int(0x1FFFF) == -1);

	/* --- 4. Block-scoped shadowing --- */
	assert(test_shadowing() == 135);
	assert(test_sibling_static() == 116);
	assert(test_sibling_static() == 122);

	/* --- 5. Relational vs equality operator precedence --- */
	assert((1 < 2 == 3 < 4) == 1);
	assert((1 < 2 == 4 < 3) == 0);
	assert((1 > 2 == 4 < 3) == 1);
	assert((1 < 2 != 4 < 3) == 1);
	assert((5 >= 5 == 2 <= 2) == 1);
	assert((1 == 1 > 0) == 1);
	assert((0 == 1 < 0) == 1);

	/* --- 6. Single evaluation of compound assignment LHS --- */
	{
		int arr[4];
		int idx = 0;
		int val = 10;
		double dval = 4.0;
		float fval = 2.0f;
		int* p = arr;
		unsigned int uval = 0x80000000u;

		arr[0] = 5; arr[1] = 20; arr[2] = 30; arr[3] = 40;
		arr[idx++] += 7;
		assert(idx == 1);
		assert(arr[0] == 12);
		assert(arr[1] == 20);

		g_side_effects = 0;
		arr[next_index(1)] *= 3;
		assert(g_side_effects == 1);
		assert(arr[1] == 60);

		g_side_effects = 0;
		*get_int_ptr(&val) /= 2;
		assert(g_side_effects == 1);
		assert(val == 5);

		g_side_effects = 0;
		*get_int_ptr(&val) %= 3;
		assert(g_side_effects == 1);
		assert(val == 2);

		g_side_effects = 0;
		*get_dbl_ptr(&dval) += 2.5;
		assert(g_side_effects == 1);
		assert(dval == 6.5);

		g_side_effects = 0;
		*get_flt_ptr(&fval) *= 3.5f;
		assert(g_side_effects == 1);
		assert(fval == 7.0f);

		p += 2;
		assert(*p == 30);
		p -= 1;
		assert(*p == 60);

		uval >>= 1;
		assert(uval == 0x40000000u);
		uval = 0xFFFFFFFCu;
		uval /= 2u;
		assert(uval == 0x7FFFFFFEu);

		val = 10;
		val += 2.9;
		assert(val == 12);
	}

	/* --- 7. Float/double truthiness (-0.0 and NaN) & NaN comparisons --- */
	{
		double zd = make_zero_d();
		double nzd = -zd;
		double nand = zd / zd;

		assert(!zd == 1);
		assert(!nzd == 1);
		assert(!nand == 0);
		assert((nzd ? 1 : 0) == 0);
		assert((nand ? 1 : 0) == 1);
		assert((nand && 1) == 1);
		assert((1 && nand) == 1);
		assert((nzd || 0) == 0);
		assert((0 || nzd) == 0);
		assert((nzd && 1) == 0);
		assert((nand || 0) == 1);

		assert((nand == nand) == 0);
		assert((nand != nand) == 1);
		assert((nand < 1.0) == 0);
		assert((nand <= 1.0) == 0);
		assert((nand > 1.0) == 0);
		assert((nand >= 1.0) == 0);
		assert((1.0 < nand) == 0);
		assert((1.0 <= nand) == 0);
		assert((1.0 > nand) == 0);
		assert((1.0 >= nand) == 0);
		assert((nzd == zd) == 1);
		assert((nzd != zd) == 0);

		if (nzd) { assert(0); }
		if (!nand) { assert(0); }
	}

	{
		float zf = make_zero_f();
		float nzf = -zf;
		float nanf = zf / zf;

		assert(!zf == 1);
		assert(!nzf == 1);
		assert(!nanf == 0);
		assert((nzf ? 1 : 0) == 0);
		assert((nanf ? 1 : 0) == 1);
		assert((nanf && 1) == 1);
		assert((1 && nanf) == 1);
		assert((nzf || 0) == 0);
		assert((0 || nzf) == 0);
		assert((nzf && 1) == 0);
		assert((nanf || 0) == 1);

		assert((nanf == nanf) == 0);
		assert((nanf != nanf) == 1);
		assert((nanf < 1.0f) == 0);
		assert((nanf <= 1.0f) == 0);
		assert((nanf > 1.0f) == 0);
		assert((nanf >= 1.0f) == 0);
		assert((1.0f < nanf) == 0);
		assert((1.0f <= nanf) == 0);
		assert((1.0f > nanf) == 0);
		assert((1.0f >= nanf) == 0);
		assert((nzf == zf) == 1);
		assert((nzf != zf) == 0);

		if (nzf) { assert(0); }
		if (!nanf) { assert(0); }
	}

	/* --- 8. Unsigned integer literals & uint32 <-> float/double conversions --- */
	{
		unsigned int u_hi = 0x80000000u;
		unsigned int u_max = 0xFFFFFFFFu;
		unsigned int u_dec = 3000000000u;
		double d_hi = u_hi;
		double d_max = u_max;
		double d_dec = (double)u_dec;
		float f_hi = (float)u_hi;
		unsigned int back_hi = (unsigned int)d_hi;
		unsigned int back_max = (unsigned int)d_max;
		unsigned int back_dec = d_dec;
		unsigned int back_fhi = (unsigned int)f_hi;

		assert(0x80000000 > 1);
		assert(0xFFFFFFFFu > 0u);
		assert(3000000000 > 10);
		assert(d_hi == 2147483648.0);
		assert(d_max == 4294967295.0);
		assert(d_dec == 3000000000.0);
		assert(f_hi == 2147483648.0f);
		assert(back_hi == 0x80000000u);
		assert(back_max == 0xFFFFFFFFu);
		assert(back_dec == 3000000000u);
		assert(back_fhi == 0x80000000u);
		assert((double)3000000000u == 3000000000.0);
		assert((u_hi + 0.0) == 2147483648.0);
		assert((u_hi + 0.0f) == 2147483648.0f);
	}

	printf("ALL SECTION 1 CORRECTNESS TESTS PASSED!\n");
	return 0;
}

/* 9. Block comment ending strictly at EOF with no trailing newline */
