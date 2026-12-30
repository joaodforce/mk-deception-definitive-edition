#pragma once
#include <stddef.h>
#include <stdarg.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct __sFILE FILE; typedef long long fpos_t;
#ifdef __ANDROID__
extern FILE *stdin, *stdout, *stderr;
#else
extern FILE *__stdinp, *__stdoutp, *__stderrp;
#define stdin __stdinp
#define stdout __stdoutp
#define stderr __stderrp
#endif
#define EOF (-1)
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#define BUFSIZ 1024
#define _IOLBF 1
#define _IONBF 2
int printf(const char*, ...), fprintf(FILE*, const char*, ...), sprintf(char*, const char*, ...), snprintf(char*, size_t, const char*, ...);
int vprintf(const char*, va_list), vfprintf(FILE*, const char*, va_list), vsprintf(char*, const char*, va_list), vsnprintf(char*, size_t, const char*, va_list);
int sscanf(const char*, const char*, ...), fscanf(FILE*, const char*, ...);
FILE *fopen(const char*, const char*), *freopen(const char*, const char*, FILE*); int fclose(FILE*), fflush(FILE*), fseek(FILE*, long, int), feof(FILE*), ferror(FILE*), fgetc(FILE*), getc(FILE*), getchar(void), ungetc(int, FILE*), fputc(int, FILE*), putc(int, FILE*), putchar(int), puts(const char*), fputs(const char*, FILE*), remove(const char*), rename(const char*, const char*), setvbuf(FILE*, char*, int, size_t);
long ftell(FILE*); void rewind(FILE*), perror(const char*); size_t fread(void*, size_t, size_t, FILE*), fwrite(const void*, size_t, size_t, FILE*); char* fgets(char*, int, FILE*);
#ifdef __cplusplus
}
#endif
