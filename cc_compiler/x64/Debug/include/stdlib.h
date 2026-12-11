#ifndef _STDLIB_H
#define _STDLIB_H

#include <stddef.h>

typedef struct {
    int quot;
    int rem;
} div_t;

typedef struct {
    long quot;
    long rem;
} ldiv_t;

#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
#define RAND_MAX     32767
#define MB_CUR_MAX   1

double atof(const char* str);
int atoi(const char* str);
long atol(const char* str);
double strtod(const char* str, char** endptr);
long strtol(const char* str, char** endptr, int base);
unsigned long strtoul(const char* str, char** endptr, int base);

int rand(void);
void srand(unsigned int seed);

void* calloc(size_t num, size_t size);
void free(void* ptr);
void* malloc(size_t size);
void* realloc(void* ptr, size_t new_size);

void abort(void);
int atexit(void (*func)(void));
void exit(int status);
char* getenv(const char* name);
int system(const char* command);

void* bsearch(const void* key, const void* base, size_t nmemb, size_t size,
              int (*compar)(const void* a, const void* b));
void qsort(void* base, size_t nmemb, size_t size,
           int (*compar)(const void* a, const void* b));

int abs(int n);
div_t div(int numer, int denom);
long labs(long n);
ldiv_t ldiv(long numer, long denom);

int mblen(const char* s, size_t n);
int mbtowc(wchar_t* pwc, const char* s, size_t n);
int wctomb(char* s, wchar_t wchar);
size_t mbstowcs(wchar_t* pwcs, const char* s, size_t n);
size_t wcstombs(char* s, const wchar_t* pwcs, size_t n);

char* _fullpath(char* absPath, const char* relPath, size_t maxLength);

#endif
