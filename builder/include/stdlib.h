#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#define EXIT_FAILURE 1
#define EXIT_SUCCESS 0
#define RAND_MAX 0x7fffffff
#define alloca(n) __builtin_alloca(n)
void *malloc(size_t), *calloc(size_t, size_t), *realloc(void*, size_t); void free(void*);
int posix_memalign(void**, size_t, size_t); void* aligned_alloc(size_t, size_t);
__attribute__((noreturn)) void abort(void); __attribute__((noreturn)) void exit(int); int atexit(void (*)(void)); char* getenv(const char*); int setenv(const char*, const char*, int);
int atoi(const char*); long atol(const char*); double atof(const char*); double strtod(const char*, char**); float strtof(const char*, char**);
long strtol(const char*, char**, int); unsigned long strtoul(const char*, char**, int); long long strtoll(const char*, char**, int); unsigned long long strtoull(const char*, char**, int);
int abs(int); long labs(long); int rand(void); void srand(unsigned); void qsort(void*, size_t, size_t, int (*)(const void*, const void*));
void* bsearch(const void*, const void*, size_t, size_t, int (*)(const void*, const void*)); unsigned arc4random(void); int system(const char*);
#ifdef __cplusplus
}
#endif
