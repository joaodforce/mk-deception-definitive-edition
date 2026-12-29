#ifndef MKD_ANDROID_HOST_H
#define MKD_ANDROID_HOST_H
#include <stdint.h>
#include <stdio.h>
/* What only an Android device needs (android_host.c). */
void android_start(void);                   /* first of all: where the disc's files are */
int android_inside(void);                   /* they are in the app itself, and not in a folder */
FILE* android_open(const char* path);
int android_list(void (*each)(void* user, const char* name, uint64_t size), void* user);
int android_left(void);                     /* MB of memory that the device can still give */
uint64_t android_beat(void);                /* waits for the screen's next refresh: nanoseconds since the last */
void android_sixty(void* window);           /* tells the screen that there are 60 pictures a second */
#endif
