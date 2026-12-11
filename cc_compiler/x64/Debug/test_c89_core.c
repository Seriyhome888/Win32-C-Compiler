#include <stdio.h>
#include <string.h>
#include <assert.h>

/* 1. Unnamed parameters in function prototypes */
int add_two(int, int);
int apply_fn(int, int, int (*)(int, int));
int deref_sum(const int*, const int*);

/* 2. Forward, inline, and anonymous struct/union declarations */
struct FwdNode;
struct FwdNode {
	int value;
	struct FwdNode* next;
};

struct InlinePair {
	int a;
	int b;
} g_inline_pair = { 10, 20 };

struct {
	int x;
	int y;
} g_anon_pt = { 3, 4 };

union InlineWord {
	unsigned int u;
	unsigned char b[4];
} g_inline_word = { 0x12345678u };

/* 3. Full integer & scalar constant expressions */
enum ConstExprEnum {
	CE_BASE = 2 + 3 * 4,
	CE_TERN = (1 < 2) ? (1 << 4) : 99,
	CE_SHORT_AND = (0 && (1 / 0)) ? 10 : 7,
	CE_SHORT_OR = (1 || (1 / 0)) ? 11 : 20,
	CE_CAST = (int)(unsigned char)0x12A,
	CE_SIZE = sizeof(int) * 3 + 1,
	CE_SHIFT = (0x80u >> 3) + (16 >> 2),
	CE_BIT = (~0 & 0x0F) ^ 0x05 | 0x20
};

int g_ce_arr[(CE_BASE == 14) ? (2 + 2) : 1] = { 10, 20, 30, 40 };
int g_ce_scalar = (CE_TERN + CE_SHORT_AND) * 2 - CE_SHORT_OR;
double g_ce_dbl = .5 + .25 + (1.5 * 2.0);

/* 4. Tentative definitions & global scalar pointer initializers */
int g_tentative;
int g_tentative = 42;
int g_tentative;

int g_tent_arr[];
int g_tent_arr[3] = { 7, 8, 9 };

int g_zero_tent;

const char* g_str_ptr = "hello " "world";
const char* g_str_comment = "alpha" /* mid comment */ "beta"
                            "gamma";
int* g_int_ptr = &g_tentative;
int* g_arr_ptr = g_tent_arr;
int (*g_fn_ptr)(int, int) = add_two;

/* 5. Bit-fields in struct and union */
struct PackedInt {
	unsigned int flag : 1;
	unsigned int mode : 3;
	int delta : 4;
	unsigned int : 2;
	unsigned int tag : 6;
	unsigned int : 0;
	unsigned int next_word : 1 + 4;
};

struct PackedChar {
	unsigned char lo : 3;
	signed char mid : 3;
	unsigned char hi : 2;
};

struct PackedShort {
	unsigned short a : 5;
	short b : 6;
	unsigned short c : 5;
};

union BitUnion {
	unsigned int raw;
	struct {
		unsigned int low4 : 4;
		unsigned int mid4 : 4;
		unsigned int top8 : 8;
	} bits;
};

static struct PackedInt g_bf_init = { 1, 5, -3, 42, 19 };
static struct PackedChar g_bfc_init = { 6, -2, 3 };

int add_two(int x, int y) {
	return x + y;
}

int apply_fn(int x, int y, int (*fn)(int, int)) {
	return fn(x, y);
}

int deref_sum(const int* a, const int* b) {
	return *a + *b;
}

static void test_comma_operator(void) {
	int a = 0;
	int b = 0;
	int r = (a = 3, b = a + 4, a * b);
	double d;
	int i, j, sum = 0;

	assert(a == 3);
	assert(b == 7);
	assert(r == 21);

	for (i = 0, j = 10; i < 5; i++, j -= 2) {
		sum += i + j;
	}
	/* i=0,j=10 -> 10; i=1,j=8 -> 9; i=2,j=6 -> 8; i=3,j=4 -> 7; i=4,j=2 -> 6 => 40 */
	assert(sum == 40);
	assert(i == 5 && j == 0);

	/* Ensure commas in argument lists stay argument separators unless parenthesized */
	assert(add_two((1, 2, 3), (4, 5)) == 8);

	d = (a = 9, .5 + .25);
	assert(a == 9);
	assert(d == 0.75);
}

static void test_const_exprs(void) {
	int x = 14;
	int hit = 0;

	assert(CE_BASE == 14);
	assert(CE_TERN == 16);
	assert(CE_SHORT_AND == 7);
	assert(CE_SHORT_OR == 11);
	assert(CE_CAST == 0x2A);
	assert(CE_SIZE == 13);
	assert(CE_SHIFT == 20);
	assert(CE_BIT == 0x2A);

	assert(sizeof(g_ce_arr) == 4 * sizeof(int));
	assert(g_ce_scalar == (16 + 7) * 2 - 11);
	assert(g_ce_dbl == 3.75);

	switch (x) {
	case (1 + 1) * 7:
		hit = 1;
		break;
	case (0 && (1 / 0)) ? 1 : 99:
		hit = 2;
		break;
	default:
		hit = -1;
		break;
	}
	assert(hit == 1);
}

static void test_strings_and_floats(void) {
	const char* s1 = "foo" "bar" "baz";
	const char* s2 = "ab\0" "cd";
	float f = .25f;
	double d1 = .5;
	double d2 = .5e-2;
	double d3 = .125L;

	assert(strcmp(g_str_ptr, "hello world") == 0);
	assert(strcmp(g_str_comment, "alphabetagamma") == 0);
	assert(strcmp(s1, "foobarbaz") == 0);
	assert(sizeof("ab" "cde") == 6);
	assert(s2[0] == 'a' && s2[1] == 'b' && s2[2] == '\0' && s2[3] == 'c' && s2[4] == 'd');

	assert(f == 0.25f);
	assert(d1 == 0.5);
	assert(d2 > 0.0049 && d2 < 0.0051);
	assert(d3 == 0.125);
}

static void test_sizeof_expr(void) {
	int x = 123;
	int* p = &x;
	char c = 'A';
	int arr[4];

	assert(sizeof x == sizeof(int));
	assert(sizeof *p == sizeof(int));
	assert(sizeof c == 1);
	assert(sizeof arr == 4 * sizeof(int));
	assert(sizeof "abc" == 4);
	assert(sizeof(int[4]) == 4 * sizeof(int));
	/* sizeof has unsigned result type */
	assert(sizeof x > 0);
	assert(sizeof c < sizeof x);
	/* operand of sizeof is not evaluated */
	assert(sizeof(x++) == sizeof(int));
	assert(x == 123);
}

static void test_bitfields(void) {
	struct PackedInt s = { 1, 6, -5, 33, 27 };
	struct PackedInt* ps = &s;
	struct PackedChar sc = { 5, -3, 2 };
	struct PackedShort ss = { 21, -17, 19 };
	union BitUnion bu;
	int ret;

	/* Zero-width bit-field aligns next_word into the next int unit */
	assert(sizeof(struct PackedInt) == 8);
	assert(sizeof(struct PackedChar) == 1);
	assert(sizeof(struct PackedShort) == 2);

	/* Static initialization */
	assert(g_bf_init.flag == 1);
	assert(g_bf_init.mode == 5);
	assert(g_bf_init.delta == -3);
	assert(g_bf_init.tag == 42);
	assert(g_bf_init.next_word == 19);

	assert(g_bfc_init.lo == 6);
	assert(g_bfc_init.mid == -2);
	assert(g_bfc_init.hi == 3);

	/* Local initialization */
	assert(s.flag == 1);
	assert(s.mode == 6);
	assert(s.delta == -5);
	assert(s.tag == 33);
	assert(s.next_word == 27);

	/* Assignment truncation & sign-extension without clobbering neighbors */
	ret = (s.mode = 13); /* 13 & 7 == 5 */
	assert(ret == 5);
	assert(s.mode == 5);
	assert(s.flag == 1 && s.delta == -5 && s.tag == 33 && s.next_word == 27);

	ret = (ps->delta = 9); /* 4-bit signed 9 (1001b) == -7 */
	assert(ret == -7);
	assert(s.delta == -7);
	assert(s.mode == 5 && s.tag == 33);

	/* Compound assignment */
	ret = (s.mode += 5); /* (5 + 5) & 7 == 2 */
	assert(ret == 2);
	assert(s.mode == 2);

	ret = (ps->delta += 3); /* -7 + 3 == -4 */
	assert(ret == -4);
	assert(s.delta == -4);

	/* Pre/post increment and decrement */
	assert(s.mode++ == 2);
	assert(s.mode == 3);
	assert(++s.mode == 4);
	assert(s.mode == 4);
	assert(s.mode-- == 4);
	assert(s.mode == 3);

	s.mode = 7;
	assert(++s.mode == 0);
	assert(s.mode == 0);

	/* 1-byte and 2-byte storage units */
	assert(sc.lo == 5 && sc.mid == -3 && sc.hi == 2);
	sc.mid = -4;
	assert(sc.lo == 5 && sc.mid == -4 && sc.hi == 2);
	sc.hi = 1;
	assert(sc.lo == 5 && sc.mid == -4 && sc.hi == 1);

	assert(ss.a == 21 && ss.b == -17 && ss.c == 19);
	ss.b = 15;
	assert(ss.a == 21 && ss.b == 15 && ss.c == 19);

	/* Union overlay */
	bu.raw = 0;
	bu.bits.low4 = 0xAu;
	bu.bits.mid4 = 0x5u;
	bu.bits.top8 = 0xC3u;
	assert(bu.raw == 0xC35Au);
}

static void test_decls_and_globals(void) {
	struct FwdNode n2 = { 99, NULL };
	struct FwdNode n1 = { 11, &n2 };
	struct LocalFwd;
	struct LocalFwd {
		int k;
	};
	struct LocalFwd lf;
	lf.k = 77;

	assert(n1.value + n1.next->value == 110);
	assert(lf.k == 77);
	assert(g_inline_pair.a == 10 && g_inline_pair.b == 20);
	assert(g_anon_pt.x == 3 && g_anon_pt.y == 4);
	assert(g_inline_word.b[0] == 0x78u);

	assert(g_tentative == 42);
	assert(g_zero_tent == 0);
	assert(g_tent_arr[0] == 7 && g_tent_arr[1] == 8 && g_tent_arr[2] == 9);
	assert(*g_int_ptr == 42);
	assert(g_arr_ptr[2] == 9);
	assert(g_fn_ptr(6, 7) == 13);
	assert(apply_fn(8, 9, add_two) == 17);
	assert(deref_sum(&g_inline_pair.a, &g_inline_pair.b) == 30);
}

static int nested_switch_fn(int sel, int inner) {
	int out = 0;
	switch (sel) {
	{
		case 1:
			out = 10;
			break;
		case 2:
			switch (inner) {
			case 1:
				out = 21;
				break;
			default:
				out = 29;
				break;
			}
			break;
	}
	if (0) {
		case 3:
			out = 30;
			break;
	}
	default:
		out = 99;
		break;
	}
	return out;
}

static int duff_sum(const int* src, int count) {
	int sum = 0;
	int n = (count + 3) / 4;
	switch (count % 4) {
	case 0:
		do {
			sum += *src++;
	case 3:
			sum += *src++;
	case 2:
			sum += *src++;
	case 1:
			sum += *src++;
		} while (--n > 0);
	}
	return sum;
}

static void test_recursive_switch(void) {
	int vals[7] = { 1, 2, 3, 4, 5, 6, 7 };
	assert(nested_switch_fn(1, 0) == 10);
	assert(nested_switch_fn(2, 1) == 21);
	assert(nested_switch_fn(2, 5) == 29);
	assert(nested_switch_fn(3, 0) == 30);
	assert(nested_switch_fn(4, 0) == 99);
	assert(duff_sum(vals, 7) == 28);
	assert(duff_sum(vals, 4) == 10);
	assert(duff_sum(vals, 1) == 1);
}

int main(void) {
	test_comma_operator();
	test_const_exprs();
	test_strings_and_floats();
	test_sizeof_expr();
	test_bitfields();
	test_decls_and_globals();
	test_recursive_switch();
	printf("ALL CORE C89 LANGUAGE TESTS PASSED!\n");
	return 0;
}
