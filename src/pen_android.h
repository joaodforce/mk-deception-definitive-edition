/* The few of Apple's drawing calls that touchart.c needs, for Android: they are written down as words, and Signs.java draws them. Up is up,
   as with Apple's, and Java turns it round. Colours are 0 to 1. */
#include <SDL3/SDL.h>
#include <jni.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct Pen { char* said; size_t length, room; } *CGContextRef;
typedef struct CGRect { float x, y, w, h; } CGRect;
static inline CGRect CGRectMake(float x, float y, float w, float h) { return (CGRect){x, y, w, h}; }
__attribute__((format(printf, 2, 3))) static void pen_say(CGContextRef c, const char* how, ...) {
    va_list a;
    if (c->room - c->length < 256) c->said = realloc(c->said, c->room = c->room * 2 + 4096);
    va_start(a, how); c->length += vsnprintf(c->said + c->length, c->room - c->length, how, a); va_end(a);
}
#define CGContextSetRGBFillColor(c, r, g, b, a) pen_say(c, "F %g %g %g %g\n", (double)(r), (double)(g), (double)(b), (double)(a))
#define CGContextSetRGBStrokeColor(c, r, g, b, a) pen_say(c, "S %g %g %g %g\n", (double)(r), (double)(g), (double)(b), (double)(a))
#define CGContextSetLineWidth(c, w) pen_say(c, "W %g\n", (double)(w))
#define CGContextMoveToPoint(c, x, y) pen_say(c, "M %g %g\n", (double)(x), (double)(y))
#define CGContextAddLineToPoint(c, x, y) pen_say(c, "L %g %g\n", (double)(x), (double)(y))
#define CGContextClosePath(c) pen_say(c, "Z\n")
#define CGContextStrokePath(c) pen_say(c, "s\n")
#define CGContextFillPath(c) pen_say(c, "f\n")
static void CGContextAddEllipseInRect(CGContextRef c, CGRect r) { pen_say(c, "O %g %g %g %g\n", (double)r.x, (double)r.y, (double)r.w, (double)r.h); }
static void CGContextStrokeEllipseInRect(CGContextRef c, CGRect r) { CGContextAddEllipseInRect(c, r); CGContextStrokePath(c); }
static void pen_box(CGContextRef c, CGRect r) { pen_say(c, "R %g %g %g %g\n", (double)r.x, (double)r.y, (double)r.w, (double)r.h); }
static void CGContextStrokeRect(CGContextRef c, CGRect r) { pen_box(c, r); CGContextStrokePath(c); }
static void CGContextFillRect(CGContextRef c, CGRect r) { pen_box(c, r); CGContextFillPath(c); }
/* what is written down becomes a picture: across by down of the units used, w by h dots */
static int pen_done(CGContextRef c, unsigned char* pixels, int w, int h, float across, float down) {
    JNIEnv* env = SDL_GetAndroidJNIEnv();
    jobject activity = SDL_GetAndroidActivity(), room = (*env)->NewDirectByteBuffer(env, pixels, (jlong)w * h * 4);
    jmethodID draw = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, activity), "drawSigns", "(Ljava/lang/String;Ljava/nio/ByteBuffer;IIFF)V");
    jstring said = (*env)->NewStringUTF(env, c->said);
    if (draw && room && said) (*env)->CallVoidMethod(env, activity, draw, said, room, w, h, (double)across, (double)down);
    int good = draw && room && said && !(*env)->ExceptionCheck(env);
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionDescribe(env); (*env)->ExceptionClear(env); }
    (*env)->DeleteLocalRef(env, said); (*env)->DeleteLocalRef(env, room); (*env)->DeleteLocalRef(env, activity);
    free(c->said); c->said = 0;
    return good;
}
