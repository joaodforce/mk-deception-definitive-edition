/* What Google's files for the linker add to every library: atexit for this one alone, and telling the system when it goes. */
__attribute__((visibility("hidden"))) void* __dso_handle = &__dso_handle;
extern int __cxa_atexit(void (*)(void*), void*, void*);
extern void __cxa_finalize(void*);
__attribute__((visibility("hidden"))) int atexit(void (*f)(void)) { return __cxa_atexit((void (*)(void*))f, 0, __dso_handle); }
__attribute__((destructor)) static void gone(void) { __cxa_finalize(__dso_handle); }
