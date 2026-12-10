#include <stdio.h>
#include <stdarg.h>

struct Packet {
	char flag;
	char code;
	int payload;
	float weight;
};

// Global & file-scope static structs
struct Packet g_pkt;
static struct Packet s_pkt;

// Global char array
char g_chars[5];

// 1. Verify global and static struct dot-access writes & reads
int test_global_struct() {
	g_pkt.flag = 65;      // 'A'
	g_pkt.code = 90;      // 'Z'
	g_pkt.payload = 1024;
	g_pkt.weight = 3.5;

	s_pkt.flag = 75;      // 'K'
	s_pkt.code = 77;      // 'M'
	s_pkt.payload = 2048;
	s_pkt.weight = 1.25;

	if (g_pkt.flag == 65 && g_pkt.code == 90 && g_pkt.payload == 1024 && g_pkt.weight == 3.5 &&
		s_pkt.flag == 75 && s_pkt.code == 77 && s_pkt.payload == 2048 && s_pkt.weight == 1.25) {
		printf("Test 1 (Global & Static Struct Dot-Access) PASSED\n");
		return 1;
	}
	else {
		printf("Test 1 (Global & Static Struct Dot-Access) FAILED\n");
		return 0;
	}
}

// 2. Verify char struct members do not overwrite adjacent struct fields
int test_char_struct_members() {
	struct Packet local_pkt;
	struct Packet* p_pkt;

	// Write in reverse/interleaved order to catch 32-bit dword clobbering
	local_pkt.payload = 5000;
	local_pkt.code = 66;     // 'B' (offset 1)
	local_pkt.flag = 65;     // 'A' (offset 0) - must not clobber 'code' or 'payload'!
	local_pkt.weight = 4.5;

	if (local_pkt.flag != 65 || local_pkt.code != 66 || local_pkt.payload != 5000 || local_pkt.weight != 4.5) {
		printf("Test 2a (Local Char Struct Member Dot-Access) FAILED: flag=%d, code=%d, payload=%d\n",
			local_pkt.flag, local_pkt.code, local_pkt.payload);
		return 0;
	}

	// Verify pointer arrow (->) read/write on char members
	p_pkt = &local_pkt;
	p_pkt->flag = 88;        // 'X'
	p_pkt->code = 89;        // 'Y'

	if (p_pkt->flag == 88 && p_pkt->code == 89 && local_pkt.payload == 5000 && sizeof(struct Packet) == 12) {
		printf("Test 2 (Char Struct Members & sizeof(struct Packet)==12) PASSED\n");
		return 1;
	}
	else {
		printf("Test 2b (Arrow Char Struct Member / Size) FAILED: size=%d\n", sizeof(struct Packet));
		return 0;
	}
}

// 3. Verify 1-byte stride indexing on local and global char arrays
int test_char_arrays() {
	char buf[4];

	// Write adjacent bytes in reverse order to ensure byte-granularity stores
	buf[3] = 100;
	buf[2] = 99;
	buf[1] = 98;
	buf[0] = 97;

	g_chars[4] = 5;
	g_chars[3] = 4;
	g_chars[2] = 3;
	g_chars[1] = 2;
	g_chars[0] = 1;

	int local_sum;
	int global_sum;
	local_sum = buf[0] + buf[1] + buf[2] + buf[3];
	global_sum = g_chars[0] + g_chars[1] + g_chars[2] + g_chars[3] + g_chars[4];

	if (local_sum == 394 && global_sum == 15 && sizeof(buf) == 4 && sizeof(g_chars) == 5) {
		printf("Test 3 (Local & Global Char Arrays) PASSED\n");
		return 1;
	}
	else {
		printf("Test 3 (Local & Global Char Arrays) FAILED: local=%d, global=%d\n", local_sum, global_sum);
		return 0;
	}
}

// 4. Verify runtime unary minus (-x) on float variables and expressions
int test_negative_floats() {
	float pos;
	float neg;
	float double_neg;
	float expr_neg;

	pos = 6.25;
	neg = -pos;                  // Triggers runtime AST_UNOP TOKEN_MINUS on TYPE_FLOAT
	double_neg = -neg;
	expr_neg = -(pos + 1.75);    // -8.0

	if (neg == -6.25 && double_neg == 6.25 && expr_neg == -8.0 && (pos + neg) == 0.0) {
		printf("Test 4 (Unary Float Negation) PASSED: neg=%f, expr_neg=%f\n", neg, expr_neg);
		return 1;
	}
	else {
		printf("Test 4 (Unary Float Negation) FAILED: neg=%f, double_neg=%f, expr_neg=%f\n",
			neg, double_neg, expr_neg);
		return 0;
	}
}

#define INITIAL_VALUE 42
#define STEP_INCREMENT 5

#define MULTIPLY(x, y) ((x) * (y))
#define THRESHOLD 100

#define MULTIPLY(x, y) ((x) * (y))
#define THRESHOLD 100

// Top-Level Typedef Registrations
typedef int CustomInt;
typedef char* StringPtr;

struct Point {
	int x;
	int y;
};
typedef struct Point PointType;

int macro_test() {
	int calculation;
	calculation = MULTIPLY(5, 10 + 2); // Expands to: ((5) * (10 + 2))

#undef THRESHOLD
	int THRESHOLD; // Legal C89 now, because THRESHOLD is no longer a macro!
	THRESHOLD = calculation;

	return THRESHOLD;
}

int define_test() {
	int total_score;
	int index_counter;

	total_score = INITIAL_VALUE;
	index_counter = STEP_INCREMENT;

	total_score = total_score + index_counter;
	return total_score;
}

int calc(int a, int b) {
	int x;
	x = a + b;
	return x;
}

void pointer_dereference()
{
	// ==========================================
	// 0. POINTER DEREFERENCING & ADDRESS-OF TEST
	// ==========================================
	int target_var;
	int *ptr_addr; // Act as pointer container (using standard type registers)
	int retrieved_val;

	target_var = 15;
	ptr_addr = &target_var;      // Test Address-of instruction logic (&)
	retrieved_val = *ptr_addr;   // Test Pointer Dereference register load (*)
	if (retrieved_val == 15)
		printf("Pointer Value Verification 1 PASSED with value: %d\n", retrieved_val);
	else
		printf("Pointer Value Verification 1 FAILED \n");

	*ptr_addr = 99;              // Test assignment through indirect reference pointer
	retrieved_val = target_var;  // Read directly from target_var to see if it mutated
	if (retrieved_val == 99)
		printf("Pointer Value Verification 2 (Mutated) PASSED with value: %d\n", retrieved_val);
	else
		printf("Pointer Value Verification 2 (Mutated) FAILED\n");
}

int while_sum_test()
{
	// 1. traditional while loop test
	int j;
	int while_sum;
	j = 0;
	while_sum = 0;
	while (j < 5) {
		while_sum = while_sum + j;
		j = j + 1;
	}

	if (while_sum == 10)
		printf("The loop sum total test PASSED with value: %d\n", while_sum);
	else
		printf("The loop sum total test FAILED\n");

	return while_sum;
}

int for_sum_test()
{
	// 2. Transformed for loop test
	int k;
	int for_sum;
	for_sum = 0;
	for (k = 0; k < 5; k = k + 1) {
		for_sum = for_sum + k;
	}

	if (for_sum == 10)
		printf("The transformed for loop test PASSED with value: %d\n", for_sum);
	else
		printf("The transformed for loop test FAILED \n");

	return for_sum;
}

int break_continue_test()
{
	// 3. COMPLETE BREAK & CONTINUE TEST
	int i;
	int total;
	total = 0;

	for (i = 0; i < 10; i = i + 1) {
		if (i == 3) {
			continue;
		}
		if (i == 6) {
			break;
		}
		total = total + i;
	}

	if (total == 12)
		printf("The total using break and continue test PASSED with value: %d\n", total);
	else
		printf("The total using break and continue test FAILED\n");

	return total;
}

float integer_to_float_promoting()
{
	int integer_val;
	float floating_val;
	float float_int_sum;

	integer_val = 5;
	floating_val = 3.5;

	float_int_sum = integer_val + floating_val;

	if(float_int_sum == 8.5)
		printf("Mixed mode validation test PASSED with value: %f\n", float_int_sum);
	else
		printf("Mixed mode validation test FAILED\n");

	// MIXED MODE EXPRESSION: Implicitly promotes 'integer_val' to float before adding!
	return float_int_sum;
}

struct Person {
	int id;
	int age;
	int salary;
};

int test_struct(int bonus) {
	struct Person bob;
	struct Person* ptr;
	int final_score;

	// 1. Test standard member dot-access assignments
	bob.id = 101;
	bob.age = 30;
	bob.salary = 5000;

	// 2. Test assigning a structure pointer target
	ptr = &bob;

	// 3. Test arrow-access mutation through pointer dereferencing
	ptr->age = 31;

	// 4. Test complex expressions integrating member values and local variables
	final_score = bob.salary + ptr->age + bonus;

	return final_score;
}

int complex_math_test() {
	int result;
	// Requires more than 3 simultaneous active evaluation states:
	result = 1 + 2 + 3 + 4 + 5 + 6;
	return result;
}

int char_test() {
	char a;
	char b;
	int result;

	a = 65; // ASCII code for 'A'
	b = 5;

	result = a + b; // Test integral promotion and addition
	return result;
}

void string_pointer_test() {
	char* message;
	message = "Hello World\n";
	printf(message);
}

int switch_test(int val) {
	int out;
	switch (val) {
	case 1:
		out = 10;
		break;
	case 2:
		out = 20;
		break;
	case 74:
		out = 47;
		break;
	default:
		out = 99;
	}
	return out;
}

int negative_test() {
	int negative_val;
	negative_val = -15; 
	return negative_val;
}

int test_div_mod() {
	int a;
	int b;
	int div_result;
	int mod_result;

	a = 47;
	b = 5;

	// Test Division: 47 / 5 should equal 9
	div_result = a / b;
	if (div_result == 9)
		printf("Division Test (47 / 5) PASSED with value: %d\n", div_result);
	else
		printf("Division Test (47 / 5) FAILED\n");

	// Test Modulo: 47 % 5 should equal 2
	mod_result = a % b;
	if (mod_result == 2)
		printf("Modulo Test (47 %% 5) PASSED with value: %d\n", mod_result);
	else
		printf("Modulo Test (47 %% 5) FAILED\n");

	// Test with a negative dividend: -23 / 4 should equal -5, -23 % 4 should equal -3
	a = -23;
	b = 4;
	div_result = a / b;
	mod_result = a % b;

	if (div_result == -5)
		printf("Negative Div Test (-23 / 4) PASSED with value: %d\n", div_result);
	else
		printf("Negative Div Test (-23 / 4) FAILED\n");

	if (mod_result == -3)
		printf("Negative Mod Test (-23 %% 4) PASSED with value: %d\n", mod_result);
	else
		printf("Negative Mod Test (-23 %% 4) FAILED\n");

	return 0;
}

int test_float_div() {
	float x;
	float y;
	float result;

	x = 10.5;
	y = 2.0;

	// Test true float / float division (10.5 / 2.0 = 5.25)
	result = x / y;
	if (result == 5.25)
		printf("Float Division Test (10.5 / 2.0) PASSED with value: %f\n", result);
	else
		printf("Float Division Test (10.5 / 2.0) FAILED\n");

	// Test promotion float / int division (10.5 / 4 = 2.625)
	int divisor;
	divisor = 4;
	result = x / divisor;
	if (result == 2.625)
		printf("Mixed Promotion Division Test (10.5 / 4) PASSED with value: %f\n", result);
	else
		printf("Mixed Promotion Division Test (10.5 / 4) FAILED\n");

	return 0;
}

int test_logic() {
	int a;
	int b;
	a = 1;
	b = 0;

	if (a && b) {
		printf("AND check failed!\n");
	}
	else {
		printf("AND check passed!\n"); // Expected
	}

	if (a || b) {
		printf("OR check passed!\n");  // Expected
	}
	else {
		printf("OR check failed!\n");
	}

	// Short-circuit confirmation: if left side is 0, execution stops 
	// without triggering division-by-zero crashes
	int zero;
	zero = 0;
	if (zero && (10 / zero == 2)) {
		printf("Short circuit broken!\n");
	}
	else {
		printf("Short circuit validation verified safely!\n");
	}

	return 0;
}

int test_not() {
	int active;
	int disabled;

	active = 1;
	disabled = 0;

	// Test inverting true (!1 -> 0)
	if (!active) {
		printf("Test 1 Failed: !1 evaluated as true.\n");
	}
	else {
		printf("Test 1 Passed: !1 evaluated correctly as false.\n");
	}

	// Test inverting false (!0 -> 1)
	if (!disabled) {
		printf("Test 2 Passed: !0 evaluated correctly as true.\n");
	}
	else {
		printf("Test 2 Failed: !0 evaluated as false.\n");
	}

	// Test nested inline algebraic usage
	int value;
	value = 0;
	if (!(!value)) {
		printf("Test 3 Failed: Double negation failed.\n");
	}
	else {
		printf("Test 3 Passed: Double negation worked cleanly.\n");
	}

	return 0;
}

void exchange_test()
{
	int arr;
	int res;
	arr = 42;
	res = arr;
	if (res == 42)
		printf("The exchange test PASSED with value: %d\n", res);
	else
		printf("The exchange test FAILED \n");
}

void two_dimensional_matrix_test()
{
	int matrix[3][5];
	int val;
	// Target a nested cell coordinate index location
	matrix[1][2] = 88;
	val = matrix[1][2];
	if (val == 88)
		printf("The 2D matrix dynamic value test PASSED with value: %d\n", val);
	else
		printf("The 2D matrix dynamic value test FAILED\n");
}

int sum_numbers(int count, ...) {
	va_list ap;
	int total_sum = 0;
	int i;
	va_start(ap, count);
	for (i = 0; i < count; i = i + 1) {
		total_sum = total_sum + va_arg(ap, int);
	}
	va_end(ap);
	return total_sum;
}

int test_typedef_pipeline() {
	// 1. Verify basic primitive alias mapping
	CustomInt score;
	score = 75;

	// 2. Verify structure type alias matching and member dot-access operations
	PointType coordinate;
	coordinate.x = 10;
	coordinate.y = 20;

	// 3. Verify pointer wrapper alignment logic
	StringPtr text_message;
	text_message = "Typedef Test PASSED\n";

	int final_calculation;
	final_calculation = score + coordinate.x + coordinate.y; // 75 + 10 + 20 = 105

	if (final_calculation == 105) {
		printf("Basic and Struct Typedef verification: PASSED\n");
		printf(text_message);
	}
	else {
		printf("Typedef implementation verification: FAILED\n");
	}

	return 0;
}

void test_sizeof() {
	int local_int;
	char local_char;
	int array_1d[10];
	int matrix_2d[3][5];
	struct Person normal_bob;
	struct Person* ptr_bob;

	printf("--- STARTING SIZEOF COMPILE-TIME VERIFICATION ---\n");

	// 1. Primitive Tests
	if (sizeof(int) == 4) printf("sizeof(int) PASSED\n"); else printf("sizeof(int) FAILED\n");
	if (sizeof(char) == 1) printf("sizeof(char) PASSED\n"); else printf("sizeof(char) FAILED\n");

	// 2. Variable Expression Tests
	if (sizeof(local_int) == 4) printf("sizeof(local_int) PASSED\n"); else printf("sizeof(local_int) FAILED\n");
	if (sizeof(local_char) == 1) printf("sizeof(local_char) PASSED\n"); else printf("sizeof(local_char) FAILED\n");

	// 3. Pointer Size Tests (Always 4-bytes in your 32-bit architecture)
	if (sizeof(int*) == sizeof(void*)) printf("sizeof(int*) PASSED\n"); else printf("sizeof(int*) FAILED\n");
	if (sizeof(ptr_bob) == sizeof(void*)) printf("sizeof(ptr_bob) PASSED\n"); else printf("sizeof(ptr_bob) FAILED\n");

	// 4. Array Dimension Boundary Tests
	if (sizeof(array_1d) == 40) printf("sizeof(array_1d) PASSED\n"); else printf("sizeof(array_1d) FAILED\n");
	if (sizeof(matrix_2d) == 60) printf("sizeof(matrix_2d) PASSED\n"); else printf("sizeof(matrix_2d) FAILED\n");

	// 5. Compound Struct & Struct Member Access Tests
	if (sizeof(struct Person) == 12) printf("sizeof(struct Person) PASSED\n"); else printf("sizeof(struct Person) FAILED\n");
	if (sizeof(normal_bob) == 12) printf("sizeof(normal_bob) PASSED\n"); else printf("sizeof(normal_bob) FAILED\n");
	if (sizeof(normal_bob.age) == 4) printf("sizeof(normal_bob.age) PASSED\n"); else printf("sizeof(normal_bob.age) FAILED\n");

	// 6. String Literal Size Tests (includes null terminator)
	char* str_ptr = "str";
	if (sizeof("str") == 4 && sizeof("") == 1 && sizeof("A\nB\0C") == 6 && sizeof(str_ptr) == 4) {
		printf("sizeof(string literal) PASSED\n");
	}
	else {
		printf("sizeof(string literal) FAILED\n");
	}

	printf("--- ENDING SIZEOF COMPILE-TIME VERIFICATION ---\n");
}

int test_compound_operators() {
	int a;
	int b;
	float x;

	printf("--- STARTING COMPOUND ASSIGNMENT VERIFICATION ---\n");

	// 1. Test += (Integer)
	a = 10;
	a += 5; // Desugars to: a = a + 5 -> 15
	if (a == 15) printf("a += 5 PASSED with value: %d\n", a);
	else printf("a += 5 FAILED\n");

	// 2. Test -= (Integer)
	b = 20;
	b -= 7; // Desugars to: b = b - 7 -> 13
	if (b == 13) printf("b -= 7 PASSED with value: %d\n", b);
	else printf("b -= 7 FAILED\n");

	// 3. Test *= (Integer mixed with expression)
	a = 4;
	a *= (2 + 3); // Desugars to: a = a * (2 + 3) -> 20
	if (a == 20) printf("a *= (2+3) PASSED with value: %d\n", a);
	else printf("a *= (2+3) FAILED\n");

	// 4. Test /= (Integer division)
	b = 45;
	b /= 5; // Desugars to: b = b / 5 -> 9
	if (b == 9) printf("b /= 5 PASSED with value: %d\n", b);
	else printf("b /= 5 FAILED\n");

	// 5. Test Floating-Point Promotion Compatibility
	x = 10.5;
	x += 2; // Desugars to: x = x + (float)2 -> 12.5
	if (x == 12.5) printf("x += 2 (Float Promotion) PASSED with value: %f\n", x);
	else printf("x += 2 (Float Promotion) FAILED\n");

	printf("--- ENDING COMPOUND ASSIGNMENT VERIFICATION ---\n");
	return 0;
}

void cast_verification_test() {
	float pi_approximation;
	int truncated_integer;

	pi_approximation = 3.99;

	// Explicitly cast float to int (expected value: 3)
	truncated_integer = (int)pi_approximation;

	if (truncated_integer == 3) {
		printf("Explicit Float -> Int Typecast PASSED\n");
	}
	else {
		printf("Explicit Typecast FAILED\n");
	}
}

// 1. Fully dynamic variadic loop processing
int test_variadic_sum(int count, ...) {
	va_list ap;
	int total;
	int i;
	int current_val;

	total = 0;
	i = 0;
	va_start(ap, count);

	// This loop repeatedly evaluates *(int*)((ap += 4) - 4) at runtime
	while (i < count) {
		current_val = va_arg(ap, int);
		total = total + current_val;
		i = i + 1;
	}

	va_end(ap);
	return total;
}

int g_block_ext = 50;

int test_storage_classes(register int param_reg) {
	auto int a = 10;
	register int r = 20;
	extern int g_block_ext; // Block-scope extern resolving to file-scope g_block_ext

	int sum = a + r + param_reg + g_block_ext; // 10 + 20 + 5 + 50 = 85
	if (sum == 85) {
		printf("auto, register & block-scope extern PASSED\n");
		return 1;
	}
	return 0;
}

int test_inc_dec() {
	printf("--- STARTING INCREMENT & DECREMENT (++/--) VERIFICATION ---\n");

	// 1. Integers: prefix & postfix in expressions and standalone statements
	int a;
	int b;
	int pre_inc;
	int post_inc;
	int pre_dec;
	int post_dec;

	a = 10;
	pre_inc = ++a;   // a becomes 11, pre_inc = 11
	post_inc = a++;  // post_inc = 11, a becomes 12

	b = 20;
	pre_dec = --b;   // b becomes 19, pre_dec = 19
	post_dec = b--;  // post_dec = 19, b becomes 18

	a++;             // standalone postfix: a becomes 13
	--b;             // standalone prefix: b becomes 17

	if (a != 13 || b != 17 || pre_inc != 11 || post_inc != 11 || pre_dec != 19 || post_dec != 19) {
		printf("Test ++/-- (Int) FAILED: a=%d, b=%d, pre_inc=%d, post_inc=%d, pre_dec=%d, post_dec=%d\n",
			a, b, pre_inc, post_inc, pre_dec, post_dec);
		return 0;
	}

	// 2. Chars: verify 1-byte stores do not clobber adjacent variables
	char c1;
	char c2;
	char c_post;
	char c_pre;

	c1 = 65;         // 'A'
	c2 = 90;         // 'Z'
	c_post = c1++;   // c_post = 65 ('A'), c1 becomes 66 ('B')
	c_pre = --c2;    // c2 becomes 89 ('Y'), c_pre = 89 ('Y')

	if (c1 != 66 || c2 != 89 || c_post != 65 || c_pre != 89) {
		printf("Test ++/-- (Char) FAILED: c1=%d, c2=%d, c_post=%d, c_pre=%d\n",
			c1, c2, c_post, c_pre);
		return 0;
	}

	// 3. Floats: SSE2 +1.0 / -1.0 prefix & postfix
	float f1;
	float f_post;
	float f_pre;

	f1 = 2.5;
	f_post = f1++;   // f_post = 2.5, f1 becomes 3.5
	f_pre = --f1;    // f1 becomes 2.5, f_pre = 2.5
	++f1;            // f1 becomes 3.5

	if (f1 != 3.5 || f_post != 2.5 || f_pre != 2.5) {
		printf("Test ++/-- (Float) FAILED: f1=%f, f_post=%f, f_pre=%f\n",
			f1, f_post, f_pre);
		return 0;
	}

	// 4. Arrays: 1D int array & char array element indexing
	int arr[3];
	arr[0] = 10;
	arr[1] = 20;
	arr[2] = 30;

	int arr_post;
	int arr_pre;
	arr_post = arr[1]++; // arr_post = 20, arr[1] becomes 21
	arr_pre = --arr[2];  // arr[2] becomes 29, arr_pre = 29

	char carr[2];
	carr[0] = 50;
	carr[1] = 80;
	carr[0]++;           // carr[0] becomes 51, must not clobber carr[1]
	--carr[1];           // carr[1] becomes 79

	if (arr[0] != 10 || arr[1] != 21 || arr[2] != 29 || arr_post != 20 || arr_pre != 29 ||
		carr[0] != 51 || carr[1] != 79) {
		printf("Test ++/-- (Arrays) FAILED: arr[1]=%d, arr[2]=%d, carr[0]=%d, carr[1]=%d\n",
			arr[1], arr[2], carr[0], carr[1]);
		return 0;
	}

	// 5. Struct members: dot (.) and pointer arrow (->) on int, char, and float fields
	struct Packet pkt;
	struct Packet* p_pkt;
	p_pkt = &pkt;

	pkt.flag = 10;
	pkt.code = 20;
	pkt.payload = 100;
	pkt.weight = 4.5;

	int s_post;
	int s_pre;
	s_post = pkt.payload++;     // s_post = 100, pkt.payload becomes 101
	s_pre = --p_pkt->payload;   // pkt.payload becomes 100, s_pre = 100

	pkt.flag++;                 // pkt.flag becomes 11 (must not clobber pkt.code)
	--p_pkt->code;              // pkt.code becomes 19
	p_pkt->weight++;            // pkt.weight becomes 5.5

	if (pkt.flag != 11 || pkt.code != 19 || pkt.payload != 100 || pkt.weight != 5.5 ||
		s_post != 100 || s_pre != 100) {
		printf("Test ++/-- (Structs) FAILED: flag=%d, code=%d, payload=%d, weight=%f\n",
			pkt.flag, pkt.code, pkt.payload, pkt.weight);
		return 0;
	}

	// 6. Globals & Statics: verify .data label addressing
	g_pkt.payload = 500;
	g_pkt.payload++;
	--g_pkt.payload;
	if (g_pkt.payload != 500) {
		printf("Test ++/-- (Global Struct) FAILED: payload=%d\n", g_pkt.payload);
		return 0;
	}

	printf("Test ++/-- (Int, Char, Float, Array, Struct, Global) PASSED!\n");
	return 1;
}

int test_pointer_arithmetic() {
	printf("--- STARTING TYPED POINTER ARITHMETIC VERIFICATION ---\n");

	// ==========================================
	// 1. char* (1-byte stride)
	// ==========================================
	char c_arr[4];
	c_arr[0] = 10;
	c_arr[1] = 20;
	c_arr[2] = 30;
	c_arr[3] = 40;

	char* cp1;
	char* cp2;
	cp1 = &c_arr[0];

	cp2 = cp1 + 3;          // Advances by 3 * 1 = 3 bytes -> points to c_arr[3] (40)
	if (*cp2 != 40 || (cp2 - cp1) != 3) {
		printf("Test ptr (char* + / -) FAILED: *cp2=%d, diff=%d\n", *cp2, cp2 - cp1);
		return 0;
	}

	cp2 = cp2 - 2;          // Steps back by 2 * 1 = 2 bytes -> points to c_arr[1] (20)
	cp1++;                  // Postfix ++ advances by 1 byte -> points to c_arr[1] (20)
	if (*cp1 != 20 || *cp2 != 20 || (cp1 - cp2) != 0) {
		printf("Test ptr (char* ++ / -) FAILED: *cp1=%d, *cp2=%d\n", *cp1, *cp2);
		return 0;
	}

	--cp2;                  // Prefix -- steps back by 1 byte -> points to c_arr[0] (10)
	if (*cp2 != 10 || (cp1 - cp2) != 1) {
		printf("Test ptr (char* --) FAILED: *cp2=%d, diff=%d\n", *cp2, cp1 - cp2);
		return 0;
	}

	// ==========================================
	// 2. int* (4-byte stride)
	// ==========================================
	int i_arr[5];
	i_arr[0] = 100;
	i_arr[1] = 200;
	i_arr[2] = 300;
	i_arr[3] = 400;
	i_arr[4] = 500;

	int* ip1;
	int* ip2;
	ip1 = &i_arr[0];

	ip2 = ip1 + 4;          // Advances by 4 * 4 = 16 bytes -> points to i_arr[4] (500)
	if (*ip2 != 500 || (ip2 - ip1) != 4) {
		printf("Test ptr (int* + / -) FAILED: *ip2=%d, diff=%d\n", *ip2, ip2 - ip1);
		return 0;
	}

	ip2 = ip2 - 2;          // Steps back by 2 * 4 = 8 bytes -> points to i_arr[2] (300)
	ip1++;                  // Advances by 4 bytes -> points to i_arr[1] (200)
	if (*ip1 != 200 || *ip2 != 300 || (ip2 - ip1) != 1) {
		printf("Test ptr (int* ++ / -) FAILED: *ip1=%d, *ip2=%d, diff=%d\n", *ip1, *ip2, ip2 - ip1);
		return 0;
	}

	--ip2;                  // Steps back by 4 bytes -> points to i_arr[1] (200)
	if (*ip2 != 200 || (ip2 - ip1) != 0) {
		printf("Test ptr (int* --) FAILED: *ip2=%d, diff=%d\n", *ip2, ip2 - ip1);
		return 0;
	}

	// ==========================================
	// 3. struct Packet* (10-byte stride, non-power-of-2 idiv test!)
	// ==========================================
	struct Packet pkts[3];
	pkts[0].flag = 1;
	pkts[0].payload = 1000;
	pkts[0].weight = 1.5;

	pkts[1].flag = 2;
	pkts[1].payload = 2000;
	pkts[1].weight = 2.5;

	pkts[2].flag = 3;
	pkts[2].payload = 3000;
	pkts[2].weight = 3.5;

	struct Packet* sp1;
	struct Packet* sp2;
	sp1 = &pkts[0];

	sp2 = sp1 + 2;          // Advances by 2 * 10 = 20 bytes -> points to pkts[2]
	if (sp2->payload != 3000 || sp2->flag != 3 || (sp2 - sp1) != 2) {
		printf("Test ptr (struct Packet* + / -) FAILED: payload=%d, diff=%d\n",
			sp2->payload, sp2 - sp1);
		return 0;
	}

	sp1++;                  // Advances by 10 bytes -> points to pkts[1]
	sp2 = sp2 - 1;          // Steps back by 10 bytes -> points to pkts[1]
	if (sp1->payload != 2000 || sp2->payload != 2000 || (sp2 - sp1) != 0) {
		printf("Test ptr (struct Packet* ++ / -) FAILED: sp1=%d, sp2=%d\n",
			sp1->payload, sp2->payload);
		return 0;
	}

	--sp2;                  // Steps back by 10 bytes -> points to pkts[0]
	if (sp2->payload != 1000 || sp2->weight != 1.5 || (sp1 - sp2) != 1) {
		printf("Test ptr (struct Packet* --) FAILED: payload=%d, diff=%d\n",
			sp2->payload, sp1 - sp2);
		return 0;
	}

	printf("Test Typed Pointer Arithmetic (char*, int*, struct Packet*) PASSED!\n");
	return 1;
}

int test_bitwise_and_ternary() {
	int a = 12; // 0b1100
	int b = 10; // 0b1010

	if ((a & b) != 8) {
		printf("Bitwise AND (&) FAILED: expected 8, got %d\n", a & b);
		return 0;
	}
	if ((a | b) != 14) {
		printf("Bitwise OR (|) FAILED: expected 14, got %d\n", a | b);
		return 0;
	}
	if ((a ^ b) != 6) {
		printf("Bitwise XOR (^) FAILED: expected 6, got %d\n", a ^ b);
		return 0;
	}
	if ((~0) != -1) {
		printf("Bitwise NOT (~) FAILED: expected -1, got %d\n", ~0);
		return 0;
	}
	if ((3 << 4) != 48) {
		printf("Left Shift (<<) FAILED: expected 48, got %d\n", 3 << 4);
		return 0;
	}
	if ((48 >> 2) != 12) {
		printf("Right Shift (>>) FAILED: expected 12, got %d\n", 48 >> 2);
		return 0;
	}

	// Verify precedence: & binds tighter than ^, which binds tighter than |
	// 12 | 10 ^ 6 & 3  ->  12 | (10 ^ (6 & 3))  ->  12 | (10 ^ 2)  ->  12 | 8 = 12
	int prec = 12 | 10 ^ 6 & 3;
	if (prec != 12) {
		printf("Bitwise Precedence FAILED: expected 12, got %d\n", prec);
		return 0;
	}

	// Compound assignments
	int flags = 1;
	flags |= 4;      // 5
	flags <<= 2;     // 20
	flags ^= 6;      // 18
	flags &= 10;     // 2
	flags >>= 1;     // 1
	if (flags != 1) {
		printf("Bitwise Compound Assignments FAILED: expected 1, got %d\n", flags);
		return 0;
	}

	// Ternary (including short-circuiting & nested right-associativity)
	int zero = 0;
	int safe = zero ? (10 / zero) : 42;
	int nested = (a < b) ? 1 : (a == b) ? 2 : 3;
	if (safe != 42 || nested != 3) {
		printf("Ternary Operator (?:) FAILED: safe=%d (expected 42), nested=%d (expected 3)\n", safe, nested);
		return 0;
	}

	printf("Bitwise & Ternary Operators PASSED!\n");
	return 1;
}

union DataWord {
	int as_int;
	float as_float;
	char first_byte;
};

// 1. Test void return; (early exit and trailing return;)
void early_void_return(int* out_flag, int trigger) {
	if (trigger) {
		*out_flag = 42;
		return;
	}
	*out_flag = -1;
	return;
}

// 2. Test union member access (. and ->), overlapping memory, and sizeof
int test_union_ops() {
	union DataWord u;
	union DataWord* pu;
	pu = &u;

	// Write 0x41424344 ('A'=65, 'B'=66, 'C'=67, 'D'=68 in little-endian: 0x44 is LSB)
	u.as_int = 1094861636; // 0x41424344 -> lowest byte is 0x44 (68)
	if (u.first_byte != 68 || pu->as_int != 1094861636 || sizeof(union DataWord) != 4) {
		printf("Union Test (Int/Byte Overlap) FAILED: byte=%d, size=%d\n",
			u.first_byte, sizeof(union DataWord));
		return 0;
	}

	// Overwrite same 4-byte storage via pointer arrow (->) as a float
	pu->as_float = 6.5;
	if (u.as_float != 6.5 || pu->as_float != 6.5) {
		printf("Union Test (Float Arrow Write) FAILED: val=%f\n", u.as_float);
		return 0;
	}

	printf("Union Test (. / -> / Overlap / sizeof) PASSED!\n");
	return 1;
}

// 3. Test for (;;) and for (; cond; ) empty clauses
int test_for_empty_clauses() {
	// Case A: Infinite for (;;) with break and continue
	int count;
	int sum;
	count = 0;
	sum = 0;

	for (;;) {
		count++;
		if (count == 3) {
			continue;
		}
		if (count > 5) {
			break;
		}
		sum += count; // 1 + 2 + 4 + 5 = 12
	}

	if (sum != 12 || count != 6) {
		printf("For (;;) Test FAILED: sum=%d, count=%d\n", sum, count);
		return 0;
	}

	// Case B: for (; cond; ) with omitted init and step
	int i;
	int prod;
	i = 1;
	prod = 1;

	for (; i <= 4; ) {
		prod *= i; // 1 * 2 * 3 * 4 = 24
		i++;
	}

	if (prod != 24 || i != 5) {
		printf("For (; cond; ) Test FAILED: prod=%d, i=%d\n", prod, i);
		return 0;
	}

	printf("For (;; / ;cond;) Empty Clauses Test PASSED!\n");
	return 1;
}

int do_while_test() {
	// 1. False condition on entry: body must still execute once
	int runs = 0;
	int flag = 0;
	do {
		runs++;
	} while (flag);

	// 2. Loop with continue (jumps to condition check) and break
	int i = 0;
	int sum = 0;
	do {
		i++;
		if (i == 3) {
			continue; // Must jump to while (i < 6), NOT skip the condition!
		}
		if (i == 5) {
			break;
		}
		sum += i; // 1 + 2 + 4 = 7
	} while (i < 6);

	if (runs == 1 && sum == 7 && i == 5) {
		printf("Do-While (single-run, continue, break) PASSED!\n");
		return 1;
	}
	printf("Do-While FAILED: runs=%d, sum=%d, i=%d\n", runs, sum, i);
	return 0;
}

typedef int (*MathOp)(int, int);

int fp_add(int a, int b) { return a + b; }
int fp_mul(int a, int b) { return a * b; }
float fp_half(int x) { return x / 2.0; }

int apply_op(int x, int y, int (*op)(int, int)) {
	return op(x, y);
}

struct Handler {
	int id;
	MathOp callback;
};

int test_function_pointers() {
	// 1. Direct assignment & address-of (&) assignment
	int (*fn)(int, int);
	fn = fp_add;
	int r1 = fn(10, 20);          // 30

	fn = &fp_mul;
	int r2 = (*fn)(6, 7);         // 42

	// 2. Passing function pointer as callback argument
	int r3 = apply_op(8, 9, fp_add); // 17

	// 3. Array of function pointers
	MathOp ops[2];
	ops[0] = fp_add;
	ops[1] = fp_mul;
	int r4 = ops[0](3, 4) + ops[1](3, 4); // 7 + 12 = 19

	// 4. Function pointer inside a struct & float return
	struct Handler h;
	h.id = 1;
	h.callback = fp_mul;
	int r5 = h.callback(5, 5);    // 25

	float (*f_ptr)(int);
	f_ptr = fp_half;
	float rf = f_ptr(9);          // 4.5

	if (r1 == 30 && r2 == 42 && r3 == 17 && r4 == 19 && r5 == 25 && rf == 4.5) {
		printf("Function Pointers (direct, (*fp), callbacks, arrays, structs, float) PASSED!\n");
		return 1;
	}
	printf("Function Pointers FAILED: r1=%d, r2=%d, r3=%d, r4=%d, r5=%d, rf=%f\n", r1, r2, r3, r4, r5, rf);
	return 0;
}

int test_char_literals() {
	char c_plain = 'A';       // 65
	char c_nl = '\n';         // 10
	char c_tab = '\t';        // 9
	char c_null = '\0';       // 0
	char c_quote = '\'';      // 39
	char c_slash = '\\';      // 92
	char c_hex = '\x41';      // 65 ('A')
	char c_oct = '\101';      // 65 ('A')
	char c_oct_zero = '\07';  // 7 ('\a')

	if (c_plain != 65 || c_nl != 10 || c_tab != 9 || c_null != 0 ||
		c_quote != 39 || c_slash != 92 || c_hex != 'A' || c_oct != 'A' || c_oct_zero != '\a') {
		printf("Char Literals Test FAILED!\n");
		return 0;
	}

	// Verify C89 rule: sizeof('A') == sizeof(int) == 4, and 'Z' - 'A' == 25
	int diff = 'Z' - 'A';
	int matched = 0;
	switch (c_hex) {
	case 'A':
		matched = 1;
		break;
	default:
		matched = 0;
	}

	if (diff == 25 && sizeof('A') == 4 && matched == 1) {
		printf("Char Literals & Escape Sequences ('A', '\\n', '\\x41', '\\101') PASSED!\n");
		return 1;
	}
	printf("Char Literals Arithmetic/Switch FAILED!\n");
	return 0;
}

int test_string_and_char_escapes() {
	// 1. Single-quoted character constants & escapes
	char c_plain = 'A';       // 65
	char c_nl = '\n';         // 10
	char c_tab = '\t';        // 9
	char c_cr = '\r';         // 13
	char c_null = '\0';       // 0
	char c_quote = '\'';      // 39
	char c_slash = '\\';      // 92
	char c_hex = '\x41';      // 65 ('A')
	char c_oct = '\101';      // 65 ('A')

	if (c_plain != 65 || c_nl != 10 || c_tab != 9 || c_cr != 13 ||
		c_null != 0 || c_quote != 39 || c_slash != 92 || c_hex != 'A' || c_oct != 'A') {
		printf("Char Escapes FAILED!\n");
		return 0;
	}

	// 2. String literal with \t, \r, \n, \", \\, \x41, \101, and embedded \0
	char* s = "A\tB\r\n\"\\C\x44\105\0Z";

	// Verify every byte in memory via *(s + offset)
	if (*(s + 0) != 'A' ||   // 65
		*(s + 1) != '\t' ||   // 9
		*(s + 2) != 'B' ||   // 66
		*(s + 3) != '\r' ||   // 13
		*(s + 4) != '\n' ||   // 10
		*(s + 5) != '"' ||   // 34
		*(s + 6) != '\\' ||   // 92
		*(s + 7) != 'C' ||   // 67
		*(s + 8) != 'D' ||   // 68 (\x44)
		*(s + 9) != 'E' ||   // 69 (\105)
		*(s + 10) != '\0' ||  // 0  (\0)
		*(s + 11) != 'Z') {   // 90 (byte after embedded null)
		printf("String Escapes Byte Check FAILED!\n");
		return 0;
	}

	// 3. Empty string literal "" -> DB 0
	char* empty = "";
	if (*empty != '\0') {
		printf("Empty String Literal FAILED!\n");
		return 0;
	}

	// 4. Print formatted output containing \t, \", and \\ to verify printf + MASM DB
	printf("String & Char Escapes PASSED:\t\"Quoted\" \\ Backslash\n");
	return 1;
}

int test_pointer_subscripting() {
	// 1. char* subscripting (reads & writes)
	char buf[5];
	char* s = "Hello";
	buf[0] = s[0]; // 'H'
	buf[1] = s[1]; // 'e'
	buf[2] = s[4]; // 'o'
	buf[3] = '\0';

	char* p = &buf[0];
	p[1] = 'a';    // Mutates buf[1] from 'e' to 'a' -> "Hao"
	p[2]++;        // Mutates buf[2] from 'o' to 'p' -> "Hap"

	if (p[0] != 'H' || buf[1] != 'a' || p[2] != 'p' || p[3] != '\0') {
		printf("Pointer Subscripting (char*) FAILED: %c%c%c\n", p[0], p[1], p[2]);
		return 0;
	}

	// 2. int* subscripting (4-byte stride) & &ptr[i]
	int nums[3];
	nums[0] = 10;
	nums[1] = 20;
	nums[2] = 30;

	int* ip = nums; // Note: if array decay isn't enabled yet, use &nums[0]
	ip[1] += 5;     // nums[1] becomes 25
	int* third = &ip[2];
	*third = 35;

	if (ip[0] != 10 || ip[1] != 25 || nums[2] != 35) {
		printf("Pointer Subscripting (int*) FAILED: %d, %d, %d\n", ip[0], ip[1], nums[2]);
		return 0;
	}

	// 3. struct Packet* subscripting (10-byte stride)
	struct Packet pkts[2];
	pkts[0].payload = 111;
	pkts[1].payload = 222;
	struct Packet* sp = &pkts[0];

	if (sp[0].payload != 111 || sp[1].payload != 222) {
		printf("Pointer Subscripting (struct*) FAILED: %d, %d\n", sp[0].payload, sp[1].payload);
		return 0;
	}

	printf("Pointer Subscripting (char*, int*, struct*, &ptr[i]) PASSED!\n");
	return 1;
}

int test_numeric_literals() {
	// 1. Hexadecimal literals (lowercase, uppercase, full 32-bit mask)
	int h1 = 0xFF;          // 255
	int h2 = 0X1A2b;        // 6699
	int h_mask = 0xFFFFFFFF; // -1

	// 2. Octal literals
	int o1 = 0755;          // 493
	int o2 = 0100;          // 64
	int o_zero = 00;        // 0

	// 3. Integer suffixes (U, L, UL, lu)
	int s1 = 100U;          // 100
	int s2 = 200L;          // 200
	int s3 = 300UL;         // 300
	int s4 = 0x10lu;        // 16
	int s5 = 077u;          // 63

	if (h1 != 255 || h2 != 6699 || h_mask != -1 ||
		o1 != 493 || o2 != 64 || o_zero != 0 ||
		s1 != 100 || s2 != 200 || s3 != 300 || s4 != 16 || s5 != 63) {
		printf("Hex/Octal/Suffix Integer Literals FAILED!\n");
		return 0;
	}

	// 4. Floating-point suffixes (f, F, L) and scientific notation
	float f1 = 3.25f;
	float f2 = 2.5F;
	float f3 = 1.5L;
	float f4 = 0.5f;
	float f_exp = 2.5e2f;   // 250.0

	if (f1 != 3.25 || f2 != 2.5 || f3 != 1.5 || f4 != 0.5 || f_exp != 250.0) {
		printf("Float Suffixes & Exponent Literals FAILED!\n");
		return 0;
	}

	printf("Numeric Literals (0xFF, 0755, 100U/L/UL, 3.25f, 2.5e2f) PASSED!\n");
	return 1;
}

enum Status {
	STATUS_OK,
	STATUS_ERR = -1,
	STATUS_RETRY = 10,
	STATUS_MAX
};

typedef struct {
	int id;
	char code;
} AnonymousRecord;

typedef struct NamedNode {
	int value;
	struct NamedNode* next;
} NamedNode;

int test_enum_and_typedef_struct() {
	enum Status st = STATUS_RETRY;
	int table[STATUS_MAX]; // Size 11
	table[STATUS_OK] = 100;
	table[STATUS_RETRY] = 200;

	int matched = 0;
	switch (st) {
	case STATUS_OK:
		matched = 1;
		break;
	case STATUS_RETRY:
		matched = 2;
		break;
	case STATUS_ERR:
		matched = 3;
		break;
	}

	AnonymousRecord rec;
	rec.id = 42;
	rec.code = 'Z';

	NamedNode n1;
	NamedNode n2;
	n1.value = 10;
	n2.value = 25;
	n1.next = &n2;
	n2.next = (NamedNode*)0;

	if (STATUS_OK == 0 && STATUS_ERR == -1 && STATUS_MAX == 11 &&
		sizeof(table) == 44 && matched == 2 &&
		rec.id == 42 && rec.code == 'Z' &&
		n1.next->value == 25 && sizeof(AnonymousRecord) == 8) {
		printf("Enum & Typedef Struct (Named, Anonymous, Self-Ref) PASSED!\n");
		return 1;
	}
	printf("Enum & Typedef Struct FAILED!\n");
	return 0;
}

int test_bugfix_verify() {
	// 1. Block-scope extern prototype (both int and float return types)
	extern float fp_half(int x);
	float half_val = fp_half(11); // Direct call, expects 5.5

	// 2. Address-of (&) and ++/-- on array-of-struct members
	struct Packet arr[2];
	arr[0].payload = 100;
	arr[1].payload = 200;

	int* p_pay = &arr[1].payload;
	*p_pay += 50;          // arr[1].payload becomes 250
	arr[1].payload++;      // arr[1].payload becomes 251

	if (half_val == 5.5 && arr[1].payload == 251 && arr[0].payload == 100) {
		printf("Bugfix Verification (Block-Scope Extern Float & &arr[i].member) PASSED!\n");
		return 1;
	}
	printf("Bugfix Verification FAILED: half=%f, payload=%d\n", half_val, arr[1].payload);
	return 0;
}

int g_m1 = 10, g_m2 = 20, * g_mp, g_marr[2];

struct MultiMember {
	int x, y;
	char a, b;
};

int test_multi_declarators() {
	int a = 1, b = 2, * p = &a, arr[2];
	*p = 10;
	arr[0] = 3;
	arr[1] = 4;

	static int s1 = 100, s2 = 200;
	s1 += 1;
	s2 += 2;

	g_mp = &g_m1;
	*g_mp += 5;
	g_marr[1] = 30;

	struct MultiMember mm;
	mm.x = 7;
	mm.y = 8;
	mm.a = 'A';
	mm.b = 'B';

	if (a == 10 && b == 2 && (arr[0] + arr[1]) == 7 &&
		s1 == 101 && s2 == 202 &&
		g_m1 == 15 && g_m2 == 20 && g_marr[1] == 30 &&
		mm.x == 7 && mm.y == 8 && mm.a == 'A' && mm.b == 'B' &&
		sizeof(struct MultiMember) == 12) {
		printf("Multi-Declarators (local, pointer, static, global, struct) PASSED!\n");
		return 1;
	}
	printf("Multi-Declarators FAILED!\n");
	return 0;
}

int g_init_arr[4] = { 10, 20 }; // Trailing elements must zero-init to 0
int g_unsized[] = { 3, 6, 9 };
char g_greeting[] = "Hi!";
struct Packet g_init_pkt = { 'A', 'B', 777, 2.5 };

int test_initializer_lists() {
	// 1. Global arrays, strings, and structs
	if (g_init_arr[0] != 10 || g_init_arr[1] != 20 || g_init_arr[2] != 0 || g_init_arr[3] != 0 ||
		sizeof(g_unsized) != 12 || g_unsized[2] != 9 ||
		sizeof(g_greeting) != 4 || g_greeting[0] != 'H' || g_greeting[3] != '\0' ||
		g_init_pkt.flag != 'A' || g_init_pkt.code != 'B' ||
		g_init_pkt.payload != 777 || g_init_pkt.weight != 2.5) {
		printf("Initializer Lists (Global) FAILED!\n");
		return 0;
	}

	// 2. Local 1D, 2D (nested & flat), unsized, and partial zero-filled arrays
	int local_arr[4] = { 5, 15 };
	int mat[2][3] = { { 1, 2, 3 },{ 4, 5, 6 } };
	int flat_mat[2][2] = { 10, 20, 30, 40 };
	char word[5] = "OK";

	// 3. Local struct and static array initializers
	struct Packet lp = { 70, 71, 4096, 1.25 };
	static int s_vals[3] = { 100, 200, 300 };
	s_vals[1] += 50;

	if (local_arr[0] == 5 && local_arr[1] == 15 && local_arr[2] == 0 && local_arr[3] == 0 &&
		mat[1][2] == 6 && flat_mat[1][0] == 30 &&
		word[0] == 'O' && word[1] == 'K' && word[2] == '\0' && word[4] == '\0' &&
		lp.flag == 70 && lp.code == 71 && lp.payload == 4096 && lp.weight == 1.25 &&
		s_vals[1] == 250) {
		printf("Initializer Lists (Global, Local, 2D, Struct, Static, Zero-Fill) PASSED!\n");
		return 1;
	}
	printf("Initializer Lists (Local) FAILED!\n");
	return 0;
}

#define FORMAT_PAIR(x, y) printf("x=%d, y=%d\n", x, y)

int test_spill_and_chain_fixes() {
	// 1. Deep expression tree forcing nested register spills across all 3 GPRs (eax, ecx, edx)
	int a = 2, b = 3, c = 4, d = 5, e = 6, f = 7, g = 8, h = 9;
	// ((2+3)*(4+5)) + ((6+7)*(8+9)) - ((2*3) + (4*5)) = (5*9) + (13*17) - (6 + 20) = 45 + 221 - 26 = 240
	int deep = ((a + b) * (c + d)) + ((e + f) * (g + h)) - ((a * b) + (c * d));

	// 2. Chained address-of pointer assignment (p2 = p1 = &target)
	int target = 123;
	int* p1;
	int* p2;
	p2 = p1 = &target;
	*p2 += 7; // target becomes 130

	// 3. Macro parameter name inside string literal ("x=%d, y=%d" must NOT expand x or y inside quotes)
	FORMAT_PAIR(10, 20);

	if (deep == 240 && *p1 == 130 && target == 130) {
		printf("Spill Stack, Chained & Assign & Macro String Safety PASSED!\n");
		return 1;
	}
	printf("Spill/Chain/Macro Test FAILED: deep=%d, target=%d\n", deep, target);
	return 0;
}

struct MixedNumbers {
	signed char sc;
	unsigned char uc;
	short s;
	unsigned short us;
	long l;
	unsigned long ul;
	double d;
};

double g_dbl = 12.75;
unsigned short g_ushort = 60000;
short g_short_arr[3] = { -10, 20, -30 };
double g_dbl_arr[2] = { 1.5, 2.25 };

double compute_double_mix(double a, int scale, float offset) {
	return (a * scale) + offset;
}

int test_c89_numeric_types() {
	printf("--- STARTING SHORT, LONG, SIGNED, UNSIGNED & DOUBLE VERIFICATION ---\n");

	// 1. Sizes & struct alignment (char(1) + uchar(1) + short(2) + ushort(2) + pad(2) + long(4) + ulong(4) + double(8) = 24)
	if (sizeof(short) != 2 || sizeof(unsigned short) != 2 ||
		sizeof(long) != 4 || sizeof(unsigned long) != 4 ||
		sizeof(double) != 8 || sizeof(struct MixedNumbers) != 24) {
		printf("Test C89 Types (sizeof) FAILED: short=%d, long=%d, double=%d, struct=%d\n",
			sizeof(short), sizeof(long), sizeof(double), sizeof(struct MixedNumbers));
		return 0;
	}

	// 2. Signed vs. Unsigned char & short sign/zero extension
	signed char sc = -5;
	unsigned char uc = 250;
	short s1 = -1200;
	short s2 = 300;
	unsigned short us = 50000;

	if ((sc + 10) != 5 || (uc + 10) != 260 || (s1 + s2) != -900 || (us + 10000) != 60000 || g_ushort != 60000) {
		printf("Test C89 Types (short/char extension) FAILED: sc=%d, uc=%d, s1+s2=%d, us=%d\n",
			sc, uc, s1 + s2, us);
		return 0;
	}

	// 3. Short ++/-- without clobbering adjacent variables
	short adj_a = 100;
	short adj_b = 200;
	short post_s = adj_a++; // post_s = 100, adj_a = 101
	short pre_s = --adj_b;  // adj_b = 199, pre_s = 199
	if (adj_a != 101 || adj_b != 199 || post_s != 100 || pre_s != 199) {
		printf("Test C89 Types (short ++/--) FAILED\n");
		return 0;
	}

	// 4. Unsigned vs. Signed division, modulo, comparisons, and right-shift
	unsigned int u_big = 0xFFFFFFF0; // 4294967280U (negative if interpreted as signed!)
	int s_neg = -16;

	unsigned int u_div = u_big / 16;          // Unsigned div: 0x0FFFFFFF (268435455)
	unsigned int u_shr = u_big >> 4;          // Logical shr:  0x0FFFFFFF (268435455)
	int s_shr = s_neg >> 2;                   // Arithmetic sar: -4
	int u_cmp = (u_big > 100);                // Unsigned seta: 1 (signed setg would give 0!)
	int s_cmp = (s_neg < 100);                // Signed setl: 1

	if (u_div != 0x0FFFFFFF || u_shr != 0x0FFFFFFF || s_shr != -4 || u_cmp != 1 || s_cmp != 1) {
		printf("Test C89 Types (unsigned div/shr/cmp) FAILED: u_div=%u, u_shr=%u, s_shr=%d, u_cmp=%d\n",
			u_div, u_shr, s_shr, u_cmp);
		return 0;
	}

	// 5. Long & multi-keyword specifier permutations
	unsigned long int uli = 100000UL;
	long signed int lsi = -50000L;
	short int si = -42;
	if ((uli + lsi) != 50000 || si != -42) {
		printf("Test C89 Types (long / multi-keyword) FAILED\n");
		return 0;
	}

	// 6. 64-bit Double arithmetic, negation, casts, compound assign, ++/--, and calls
	double d1 = 10.5;
	double d2 = -2.25;
	double d_sum = d1 + d2;          // 8.25
	double d_mul = d1 * 2;           // 21.0 (int -> double promotion)
	double d_div = d_mul / 4.0;      // 5.25
	double d_neg = -d2;              // 2.25
	d_div += 1.75;                   // 7.0
	double d_post = d_div++;         // d_post = 7.0, d_div = 8.0
	double d_pre = --d_div;          // d_div = 7.0, d_pre = 7.0

	float f_from_d = (float)d1;      // 10.5f
	int i_from_d = (int)(-9.85);     // -9
	double d_call = compute_double_mix(3.5, 4, 1.25f); // (3.5 * 4) + 1.25 = 15.25

	if (d_sum != 8.25 || d_mul != 21.0 || d_neg != 2.25 ||
		d_post != 7.0 || d_pre != 7.0 || d_div != 7.0 ||
		f_from_d != 10.5f || i_from_d != -9 || d_call != 15.25 || g_dbl != 12.75) {
		printf("Test C89 Types (double math/cast/call) FAILED: d_sum=%f, d_call=%f, i_from_d=%d\n",
			d_sum, d_call, i_from_d);
		return 0;
	}

	// 7. Arrays & Structs containing short and double
	struct MixedNumbers mn;
	mn.sc = -10;
	mn.uc = 250;
	mn.s = -320;
	mn.us = 65000;
	mn.l = -100000;
	mn.ul = 3000000000UL;
	mn.d = 99.125;

	double arr_total = g_dbl_arr[0] + g_dbl_arr[1] + g_short_arr[0] + g_short_arr[1] + g_short_arr[2]; // 3.75 - 20 = -16.25
	if (mn.sc != -10 || mn.uc != 250 || mn.s != -320 || mn.us != 65000 ||
		mn.l != -100000 || mn.d != 99.125 || arr_total != -16.25) {
		printf("Test C89 Types (struct & array members) FAILED: arr_total=%f\n", arr_total);
		return 0;
	}

	printf("Test C89 Types (short, long, signed, unsigned, double) PASSED!\n");
	return 1;
}

signed char ret_neg_char(void) { return -5; }
unsigned short ret_big_ushort(void) { return 60000; }

int sum_row(const int* row, int cols) {
	int s = 0;
	for (int i = 0; i < cols; i++) s += row[i];
	return s;
}

int test_compiler_bugfixes(void) {
	// 1. continue inside switch nested inside a for loop
	int sum = 0;
	for (int i = 0; i < 6; i++) {
		switch (i) {
		case 2:
		case 4:
			continue; // Must jump to loop step (i++), not $$L-1
		default:
			sum += i; // 0 + 1 + 3 + 5 = 9
			break;
		}
	}

	// 2. Partial 2D array decay (passing mat[1] as const int*)
	int mat[2][3] = { { 1, 2, 3 },{ 10, 20, 30 } };
	int row_sum = sum_row(mat[1], 3); // 60

	// 3. Narrow signed/unsigned function return extension
	int c_ext = ret_neg_char();       // -5
	int us_ext = ret_big_ushort();    // 60000

	// 4. const / volatile qualifiers
	const volatile int cv_val = 42;
	const int* const p_cv = (const int*)&cv_val;

	if (sum == 9 && row_sum == 60 && c_ext == -5 && us_ext == 60000 && *p_cv == 42) {
		printf("Compiler Bugfixes (switch-continue, 2D decay, narrow return, const) PASSED!\n");
		return 1;
	}
	printf("Compiler Bugfixes FAILED: sum=%d, row=%d, c=%d, us=%d\n", sum, row_sum, c_ext, us_ext);
	return 0;
}

int test_double_conditions(void) {
	// 1. while (d) with bare double countdown to 0.0
	double w = 3.0;
	int w_iters = 0;
	while (w) {
		w -= 1.0;
		w_iters++;
	}

	// 2. do { ... } while (d); with non-zero and negative zero (-0.0)
	double dw = 2.5;
	int dw_iters = 0;
	do {
		dw -= 1.25;
		dw_iters++;
	} while (dw);

	double neg_zero = -0.0;
	int nz_runs = 0;
	do {
		nz_runs++;
	} while (neg_zero); // Must execute body once and exit on -0.0

	// 3. for (; d; ) with bare double condition
	double f = 4.0;
	int f_iters = 0;
	for (; f; f -= 2.0) {
		f_iters++;
	}

	// 4. if (d) and ternary (d ? a : b) with bare double conditions
	double d_true = -0.5;
	double d_false = 0.0;
	int if_ok = 0;
	if (d_true) {
		if (!d_false) {
			if_ok = 1;
		}
	}
	int tern_val = d_false ? 100 : (d_true ? 200 : 300);

	if (w_iters == 3 && dw_iters == 2 && nz_runs == 1 &&
		f_iters == 2 && if_ok == 1 && tern_val == 200) {
		printf("Bare Double Conditions (while, do-while, for, if, ?:, -0.0) PASSED!\n");
		return 1;
	}

	printf("Bare Double Conditions FAILED: w=%d, dw=%d, nz=%d, f=%d, if=%d, tern=%d\n",
		w_iters, dw_iters, nz_runs, f_iters, if_ok, tern_val);
	return 0;
}

// <= 4 bytes (returned in EAX)
struct Tiny4 {
	short a;
	char b;
	char c;
};

// 5..8 bytes (returned in EAX:EDX)
struct Pair8 {
	int a;
	int b;
};

// > 8 bytes (returned via hidden sret pointer at [ebp + 8])
struct Big16 {
	int w;
	int x;
	int y;
	int z;
};

union WordUnion4 {
	int i;
	short s[2];
};

struct Tiny4 transform_tiny4(struct Tiny4 in_val, int delta) {
	struct Tiny4 out;
	out.a = in_val.a + delta;
	out.b = in_val.b + 1;
	out.c = in_val.c + 2;
	return out;
}

struct Pair8 swap_and_scale_pair8(struct Pair8 p, int factor) {
	struct Pair8 res;
	res.a = p.b * factor;
	res.b = p.a * factor;
	return res;
}

struct Big16 add_big16(struct Big16 lhs, struct Big16 rhs) {
	struct Big16 sum;
	sum.w = lhs.w + rhs.w;
	sum.x = lhs.x + rhs.x;
	sum.y = lhs.y + rhs.y;
	sum.z = lhs.z + rhs.z;
	return sum;
}

union WordUnion4 bump_union4(union WordUnion4 u, short add_lo, short add_hi) {
	u.s[0] += add_lo;
	u.s[1] += add_hi;
	return u;
}

int test_struct_by_value(void) {
	// 1. <= 4 bytes struct pass & return (EAX)
	struct Tiny4 t_in = { 100, 10, 20 };
	struct Tiny4 t_out = transform_tiny4(t_in, 50);
	// Verify caller copy was NOT mutated (true pass-by-value)
	if (t_in.a != 100 || t_out.a != 150 || t_out.b != 11 || t_out.c != 22) {
		printf("Struct By-Value (<=4 bytes) FAILED: in.a=%d, out=(%d,%d,%d)\n",
			t_in.a, t_out.a, t_out.b, t_out.c);
		return 0;
	}

	// 2. 5..8 bytes struct pass, return (EAX:EDX), and chained member access
	struct Pair8 p_in = { 3, 7 };
	struct Pair8 p_out = swap_and_scale_pair8(p_in, 10);
	int direct_b = swap_and_scale_pair8(p_in, 4).b; // 3 * 4 = 12
	if (p_in.a != 3 || p_out.a != 70 || p_out.b != 30 || direct_b != 12) {
		printf("Struct By-Value (5..8 bytes) FAILED: out=(%d,%d), direct_b=%d\n",
			p_out.a, p_out.b, direct_b);
		return 0;
	}

	// 3. > 8 bytes struct pass & hidden sret return ([ebp + 8])
	struct Big16 b1 = { 1, 2, 3, 4 };
	struct Big16 b2 = { 10, 20, 30, 40 };
	struct Big16 b_sum = add_big16(b1, b2);
	int direct_z = add_big16(b1, b2).z; // 44
	if (b1.w != 1 || b_sum.w != 11 || b_sum.x != 22 || b_sum.y != 33 || b_sum.z != 44 || direct_z != 44) {
		printf("Struct By-Value (>8 bytes sret) FAILED: sum=(%d,%d,%d,%d), direct_z=%d\n",
			b_sum.w, b_sum.x, b_sum.y, b_sum.z, direct_z);
		return 0;
	}

	// 4. Union pass-by-value & return-by-value
	union WordUnion4 u_in;
	u_in.s[0] = 5;
	u_in.s[1] = 8;
	union WordUnion4 u_out = bump_union4(u_in, 10, 20);
	if (u_in.s[0] != 5 || u_out.s[0] != 15 || u_out.s[1] != 28) {
		printf("Union By-Value FAILED: out=(%d,%d)\n", u_out.s[0], u_out.s[1]);
		return 0;
	}

	printf("Struct & Union By-Value (<=4B, 5..8B, >8B sret) PASSED!\n");
	return 1;
}

int goto_helper(int trigger) {
	int x = 10;
	if (trigger) {
		x = 77;
		goto done;
	}
	x = 0;
done:
	return x;
}

int test_goto(void) {
	// 1. Forward goto
	int val = 1;
	goto skip_assign;
	val = 999;
skip_assign:
	if (val != 1) {
		printf("Goto Test (Forward) FAILED: val=%d\n", val);
		return 0;
	}

	// 2. Backward goto loop
	int count = 0;
	int sum = 0;
loop_top:
	if (count < 5) {
		sum += count;
		count++;
		goto loop_top;
	}
	if (sum != 10 || count != 5) {
		printf("Goto Test (Backward Loop) FAILED: sum=%d, count=%d\n", sum, count);
		return 0;
	}

	// 3. Escape deeply nested loops
	int found_i = -1;
	int found_j = -1;
	for (int i = 0; i < 4; i++) {
		for (int j = 0; j < 4; j++) {
			if (i == 2 && j == 3) {
				found_i = i;
				found_j = j;
				goto found_target;
			}
		}
	}
found_target:
	if (found_i != 2 || found_j != 3) {
		printf("Goto Test (Nested Loop Escape) FAILED: i=%d, j=%d\n", found_i, found_j);
		return 0;
	}

	// 4. Separate namespace (variable 'done' vs label 'done:') & cross-function label reuse
	int done = 5;
	int helper_res = goto_helper(1);
	if (helper_res != 77) {
		printf("Goto Test (Helper Label Isolation) FAILED: helper_res=%d\n", helper_res);
		return 0;
	}
	goto done;
	done = 0;
done:
	done += 10;
	if (done != 15) {
		printf("Goto Test (Label/Var Namespace) FAILED: done=%d\n", done);
		return 0;
	}

	// 5. Empty labeled statement (label: ;)
	int tail = 1;
	goto end_lbl;
	tail = 0;
end_lbl:;
	if (tail != 1) {
		printf("Goto Test (Empty Labeled Stmt) FAILED: tail=%d\n", tail);
		return 0;
	}

	printf("Goto & Labels (Forward, Backward, Nested Escape, Isolation, Empty) PASSED!\n");
	return 1;
}

int main()
{
	int result;
	result = calc(2, 3);
	if (result == 5)
		printf("Test calc() PASSED with the result: %d\n", result);
	else
		printf("Test calc() FAILED \n");

	if (result < 6) {
		printf("Condition True: X (%d) is less than Y (%d)\n", result, 6);
	}
	else {
		printf("Condition False: X (%d) is greater or equal\n", result);
	}

	exchange_test();

	pointer_dereference();
	
	while_sum_test();	
	
	for_sum_test();	
	
	break_continue_test();	

	two_dimensional_matrix_test();
	
	integer_to_float_promoting();	

	int final_score;
	final_score = test_struct(10);
	if (final_score == 5041)
		printf("Test structs PASSED with value: %d\n", final_score);
	else
		printf("Test structs FAILED\n");

	float a;
	float b;
	a = 4.5;
	b = 2.1;

	// Triggers SSE2 comiss jump pipeline evaluation!
	if (a > b) {
		printf("Float Verification PASSED: 4.5 is greater than 2.1 via SSE2!\n");
	}
	else {
		printf("Float Verification FAILED\n");
	}

	int total_score;
	total_score = define_test();
	if (total_score == 47)
		printf("sum of defined test is PASSED with value: %d\n", total_score);
	else
		printf("sum of defined test is FAILED\n");

	int threshold;
	threshold = macro_test();
	if (threshold == 60)
		printf("macro test PASSED with value: %d\n", threshold);
	else
		printf("macro test FAILED\n");

	int complex_math_test_result;
	complex_math_test_result = complex_math_test();
	if (complex_math_test_result == 21)
		printf("complex math test PASSED with value: %d\n", complex_math_test_result);
	else
		printf("complex math test FAILED\n");

	int char_test_result;
	char_test_result = char_test();
	if (char_test_result == 70)
		printf("char test PASSED with value: %d\n", char_test_result);
	else
		printf("char test FAILED\n");

	string_pointer_test();

	printf("switch test result for 2 (should be 20) is: %d\n", switch_test(2));
	printf("switch test result for 12 (should be 99) is: %d\n", switch_test(12));
	printf("switch test result for 74 (should be 47) is: %d\n", switch_test(74));
	printf("switch test result for negative_test() (should be 99) is: %d\n", switch_test(negative_test()));

	printf("negative numbers operation 45 - 60 = %d\n", 45 - 60);

	test_div_mod();
	test_float_div();

	test_logic();
	test_not();

	int total;
	/* We pass '4' because we are providing four numbers to sum up */
	total = sum_numbers(4, 11, 22, 33, 44);

	if (total == 110) {
		printf("Variadic call test PASSED with value: %d\n", total);
	}
	else {
		printf("Variadic call test FAILED\n");
	}

	test_typedef_pipeline();

	test_sizeof();

	test_compound_operators();

	cast_verification_test();

	// Update the verification assertions
	int var_res1;
	int var_res2;

	// Test 1: Dynamic compilation check passing 3 values
	var_res1 = test_variadic_sum(3, 10, 20, 30);
	// Test 2: Dynamic compilation check passing 6 values
	var_res2 = test_variadic_sum(6, 1, 2, 3, 4, 5, 6);

	if (var_res1 == 60) {
		printf("Dynamic Variadic Test 1 (3 args) PASSED: %d\n", var_res1);
	}
	else {
		printf("Dynamic Variadic Test 1 (3 args) FAILED\n");
	}

	if (var_res2 == 21) {
		printf("Dynamic Variadic Test 2 (6 args) PASSED: %d\n", var_res2);
	}
	else {
		printf("Dynamic Variadic Test 2 (6 args) FAILED\n");
	}

	test_inc_dec();
	test_pointer_arithmetic();
	test_bitwise_and_ternary();

	printf("--- STARTING REGRESSION & BUGFIX VERIFICATION ---\n");

	int passed;
	passed = 0;
	passed += test_global_struct();
	passed += test_char_struct_members();
	passed += test_char_arrays();
	passed += test_negative_floats();

	passed += test_storage_classes(5);

	do_while_test();

	passed += test_function_pointers();

	test_char_literals();
	passed += test_string_and_char_escapes();
	passed += test_pointer_subscripting();

	// Verify void return;
	int flag;
	flag = 0;
	early_void_return(&flag, 1);
	if (flag == 42) {
		printf("Void return; Test PASSED!\n");
		passed += 1;
	}
	else {
		printf("Void return; Test FAILED: flag=%d\n", flag);
	}

	passed += test_union_ops();
	passed += test_for_empty_clauses();
	passed += test_numeric_literals();
	passed += test_enum_and_typedef_struct();
	passed += test_bugfix_verify();
	passed += test_multi_declarators();
	passed += test_initializer_lists();
	passed += test_spill_and_chain_fixes();
	passed += test_c89_numeric_types();
	passed += test_compiler_bugfixes();
	passed += test_double_conditions();
	passed += test_struct_by_value();
	passed += test_goto();

	if (passed == 22) {
		printf("ALL 22 BUGFIX TESTS PASSED!\n");
		return 0;
	}
	else {
		printf("SOME TESTS FAILED (%d / 22 passed)\n", passed);
		return 1;
	}

	return 0;
}
