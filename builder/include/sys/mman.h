#pragma once
#include <stddef.h>
#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define MAP_SHARED 1
#define MAP_PRIVATE 2
#define MAP_FIXED 0x10
#ifdef __ANDROID__
#define MAP_ANON 0x20
#define MAP_NORESERVE 0x4000
#else
#define MAP_ANON 0x1000
#define MAP_NORESERVE 0x40
#endif
#define MAP_FAILED ((void*)-1)
#define MADV_DONTNEED 4
#ifdef __ANDROID__
#define MADV_FREE 8
#else
#define MADV_FREE 5
#define MADV_ZERO 11
#endif
void* mmap(void*, size_t, int, int, int, long long); int munmap(void*, size_t); int mprotect(void*, size_t, int); int madvise(void*, size_t, int);
