#ifndef _STDLIB_H
#define _STDLIB_H
#include <stddef.h>
void* malloc(size_t size);
void* calloc(size_t num, size_t size);
void* realloc(void* ptr, size_t new_size);
void free(void* ptr);
void exit(int status);
int atoi(const char* str);
double atof(const char* str);
unsigned long strtoul(const char* str, char** endptr, int base);
char* _fullpath(char* absPath, const char* relPath, size_t maxLength);
#endif
