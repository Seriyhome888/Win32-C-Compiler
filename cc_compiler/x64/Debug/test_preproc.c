#include <stdio.h>
#include "internal.h"
#include "pragma_once_header.h"
#include "pragma_once_header.h"
#include "./pragma_once_header.h"

#define API_VERSION 200
#define FEATURE_ALPHA

#define CLAMP_ADD(a, b) \
    (((a) + (b)) > 100 ? \
     100 : ((a) + (b)))

int test_preproc_if_elif() {
    int mode = 0;

#if defined(FEATURE_BETA)
    mode = 1;
#elif defined FEATURE_ALPHA && \
      (API_VERSION >= 200) && \
      (UNDEF_SYMBOL == 0) && \
      (0x10 == 16) && \
      ('A' == 65)
    mode = 2;
#elif 1
    mode = 3;
#else
    mode = 4;
#endif

    // Nested #if 0 ensuring #elif inside inactive block does not activate
#if 0
    #if 0
        mode = 99;
    #elif 1
        mode = 88;
    #endif
#endif

    int val = CLAMP_ADD(60, 55); // Splices across 3 lines and evaluates to 100
    if (mode == 2 && val == 100) {
        return 1;
    }
    return 0;
}

int test_pragma_once() {
    struct PragmaOnceStruct item;
    item.id = 1;
    item.value = PRAGMA_ONCE_MAGIC;

    if (item.id == 1 && item.value == 42 && pragma_once_global == 77) {
        return 1;
    }
    return 0;
}

int test_predefined_macros(void) {
    int line_num = __LINE__;
    const char* file_name = __FILE__;
    const char* build_date = __DATE__;
    const char* build_time = __TIME__;

#if !defined(__STDC__) || (__STDC__ != 1)
    return 0;
#endif

    if (__STDC__ == 1 &&
        line_num > 0 &&
        file_name[0] != '\0' &&
        build_date[0] != '\0' &&
        build_time[2] == ':') {

        printf("line_num=%d\r\n", line_num);
        printf("file_name='%s'\r\n", file_name);
        printf("build_date='%s'\r\n", build_date);
        printf("build_time='%s'\r\n", build_time);

        return 1;
    }
    return 0;
}

#define STR(x) #x
#define XSTR(x) STR(x)
#define MAKE_VAR(prefix, num) prefix ## num
#define CONCAT3(a, b, c) a ## b ## c

int test_stringify_and_paste(void) {
    // 1. Token pasting (##)
    int MAKE_VAR(item_, 1) = 40;
    int CONCAT3(my_, val_, 2) = 2;

    // 2. Stringification (#) and indirect stringification (XSTR)
    const char* s1 = STR(hello   world); // "hello world"
    const char* s2 = STR("quoted");          // "\"quoted\""
    const char* s3 = XSTR(API_VERSION);      // "200"

    if (item_1 + my_val_2 == 42 &&
        s1[0] == 'h' && s1[5] == ' ' && s1[6] == 'w' && s1[11] == '\0' &&
        s2[0] == '"' && s2[1] == 'q' &&
        s3[0] == '2' && s3[1] == '0' && s3[2] == '0' && s3[3] == '\0') {

        printf("item_1 + my_val_2=%d\r\n", item_1 + my_val_2);
        printf("s1='%s'\r\n", s1);
        printf("s2='%s'\r\n", s2);
        printf("s3='%s'\r\n", s3);

        return 1;
    }
    return 0;
}

int test_pipeline() {
    int local_buffer;
    int check_limit;
    int target_metrics;

    local_buffer = BUFFER_SCALE;
    check_limit = RETRY_LIMIT;
    target_metrics = REVENUE_TARGET;

    // This statement must be dropped entirely by the conditional stack
#ifdef STACK_THRESHOLD
    local_buffer = STACK_THRESHOLD;
#endif

    if (check_limit != 5 || target_metrics != 5000) {
        return 1;
    }

    if (!test_preproc_if_elif()) {
        return 2;
    }

    if (!test_pragma_once()) {
        return 3;
    }

    if (!test_predefined_macros()) {
        return 4;
    }

    if (!test_stringify_and_paste()) {
        return 5;
    }

    printf("local_buffer=%d\r\n", local_buffer);

    return local_buffer; // Returns 128 (BUFFER_SCALE) as expected by run_tests.bat
}

int main()
{
    return test_pipeline();
}
