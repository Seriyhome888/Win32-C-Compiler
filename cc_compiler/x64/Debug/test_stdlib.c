#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct SampleLayout {
    char tag;
    short count;
    int value;
};

static jmp_buf g_jmp;
static volatile sig_atomic_t g_sig_flag = 0;

static void handle_sig(int sig) {
    g_sig_flag = sig;
}

static int cmp_ints(const void* a, const void* b) {
    int ia = *(const int*)a;
    int ib = *(const int*)b;
    return (ia > ib) - (ia < ib);
}

static double sum_doubles(int count, ...) {
    va_list ap;
    double total = 0.0;
    int i;
    va_start(ap, count);
    for (i = 0; i < count; i++) {
        total += va_arg(ap, double);
    }
    va_end(ap);
    return total;
}

int main(void) {
    /* assert.h (active) */
    assert(1 + 1 == 2);

    /* stddef.h */
    size_t off = offsetof(struct SampleLayout, value);
    wchar_t wc = 'A';
    assert(off == 4);
    assert(sizeof(wchar_t) == 2);
    assert(wc == 65);

    /* limits.h & float.h */
    assert(CHAR_BIT == 8);
    assert(MB_LEN_MAX >= 1);
    assert(FLT_RADIX == 2);
    assert(FLT_DIG == 6);
    assert(DBL_DIG == 15);
    assert(LDBL_DIG == DBL_DIG);

    /* ctype.h */
    assert(isupper('Z'));
    assert(islower('a'));
    assert(toupper('k') == 'K');
    assert(ispunct('!'));

    /* errno.h & math.h */
    errno = 0;
    double r = fmod(7.5, 2.0);
    assert(r == 1.5);
    assert(HUGE_VAL > DBL_MAX);

    /* stdlib.h */
    int nums[4] = { 30, 10, 40, 20 };
    qsort(nums, 4, sizeof(int), cmp_ints);
    assert(nums[0] == 10 && nums[3] == 40);
    div_t qr = div(17, 5);
    assert(qr.quot == 3 && qr.rem == 2);
    assert(abs(-42) == 42);

    /* string.h */
    char buf[16];
    strcpy(buf, "hello");
    strncat(buf, " world", 6);
    assert(strcmp(buf, "hello world") == 0);
    assert(memcmp(buf, "hello", 5) == 0);

    /* stdarg.h (8-byte double slot alignment) */
    double dsum = sum_doubles(3, 1.5, 2.25, 3.25);
    assert(dsum == 7.0);

    /* locale.h */
    setlocale(LC_ALL, "C");
    struct lconv* lc = localeconv();
    assert(lc != NULL);

    /* signal.h */
    void (*prev)(int) = signal(SIGINT, handle_sig);
    assert(prev != SIG_ERR);
    raise(SIGINT);
    assert(g_sig_flag == SIGINT);

    /* setjmp.h */
    int jumped = setjmp(g_jmp);
    if (jumped == 0) {
        longjmp(g_jmp, 7);
    }
    assert(jumped == 7);

    /* time.h */
    time_t now = time(NULL);
    double dt = difftime(now, now);
    assert(dt == 0.0);

    /* assert.h re-inclusion with NDEBUG */
#define NDEBUG
#include <assert.h>
    assert(0);

    puts("ALL C89 STDLIB TESTS PASSED!");
    return EXIT_SUCCESS;
}
