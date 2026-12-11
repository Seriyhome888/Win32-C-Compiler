#ifndef _SELFHOST_STDIO_H
#define _SELFHOST_STDIO_H

#include <stddef.h>
#include <stdarg.h>

typedef struct _iobuf {
    char* _ptr;
    int   _cnt;
    char* _base;
    int   _flag;
    int   _file;
    int   _charbuf;
    int   _bufsiz;
    char* _tmpfname;
} FILE;

typedef struct _fpos_t {
    long _lo;
    long _hi;
} fpos_t;

#define _IOFBF       0x0000
#define _IOLBF       0x0040
#define _IONBF       0x0004
#define BUFSIZ       512
#define EOF          (-1)
#define FOPEN_MAX    20
#define FILENAME_MAX 260
#define L_tmpnam     14
#define SEEK_SET     0
#define SEEK_CUR     1
#define SEEK_END     2
#define TMP_MAX      32767

FILE* __acrt_iob_func(unsigned index);
#define stdin  (__acrt_iob_func(0))
#define stdout (__acrt_iob_func(1))
#define stderr (__acrt_iob_func(2))

int remove(const char* filename);
int rename(const char* oldname, const char* newname);
FILE* tmpfile(void);
char* tmpnam(char* str);

int fclose(FILE* stream);
int fflush(FILE* stream);
FILE* fopen(const char* filename, const char* mode);
FILE* freopen(const char* filename, const char* mode, FILE* stream);
void setbuf(FILE* stream, char* buffer);
int setvbuf(FILE* stream, char* buffer, int mode, size_t size);

int fprintf(FILE* stream, const char* format, ...);
int fscanf(FILE* stream, const char* format, ...);
int printf(const char* format, ...);
int scanf(const char* format, ...);
int sprintf(char* str, const char* format, ...);
int snprintf(char* str, size_t size, const char* format, ...);
int sscanf(const char* str, const char* format, ...);
int vfprintf(FILE* stream, const char* format, va_list arg);
int vprintf(const char* format, va_list arg);
int vsprintf(char* str, const char* format, va_list arg);

int fgetc(FILE* stream);
char* fgets(char* str, int n, FILE* stream);
int fputc(int c, FILE* stream);
int fputs(const char* str, FILE* stream);
int getc(FILE* stream);
int getchar(void);
char* gets(char* str);
int putc(int c, FILE* stream);
int putchar(int c);
int puts(const char* str);
int ungetc(int c, FILE* stream);

size_t fread(void* ptr, size_t size, size_t count, FILE* stream);
size_t fwrite(const void* ptr, size_t size, size_t count, FILE* stream);

int fgetpos(FILE* stream, fpos_t* pos);
int fseek(FILE* stream, long offset, int origin);
int fsetpos(FILE* stream, const fpos_t* pos);
long ftell(FILE* stream);
void rewind(FILE* stream);

void clearerr(FILE* stream);
int feof(FILE* stream);
int ferror(FILE* stream);
void perror(const char* str);

int _fileno(FILE* stream);

#endif
