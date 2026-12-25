#pragma once
typedef int jmp_buf[48];
#ifdef __cplusplus
extern "C" {
#endif
int setjmp(jmp_buf) __attribute__((returns_twice)); int _setjmp(jmp_buf) __attribute__((returns_twice)); __attribute__((noreturn)) void longjmp(jmp_buf, int); __attribute__((noreturn)) void _longjmp(jmp_buf, int);
#ifdef __cplusplus
}
#endif
