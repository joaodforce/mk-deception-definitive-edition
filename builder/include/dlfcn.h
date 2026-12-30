#pragma once
typedef struct { const char* dli_fname; void* dli_fbase; const char* dli_sname; void* dli_saddr; } Dl_info;
#ifdef __ANDROID__
#define RTLD_DEFAULT ((void*)0)
#else
#define RTLD_DEFAULT ((void*)-2)
#endif
#define RTLD_NOW 2
#define RTLD_LAZY 1
#ifdef __cplusplus
extern "C" {
#endif
int dladdr(const void*, Dl_info*); void *dlsym(void*, const char*), *dlopen(const char*, int);
#ifdef __cplusplus
}
#endif
