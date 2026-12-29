#ifndef MKD_DATAFILE_H
#define MKD_DATAFILE_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
/* The files in data/. They are files beside the program, except on Android, where they can also be inside the app (android_host.c). */
#ifdef __cplusplus
extern "C" {
#endif
FILE* data_open(const char* path);                  /* path begins with data/; only to be read */
int data_there(const char* path);
void* data_load(const char* path, size_t* size);     /* the whole file, from malloc; 0 if it is not there */
int data_list(void (*each)(void* user, const char* name, uint64_t size), void* user);        /* what lies in data/ itself, in any order; 0 if that cannot be read */
#ifdef __cplusplus
}
#endif
#endif
