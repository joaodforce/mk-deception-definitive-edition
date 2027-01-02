/* The signs for touch.c, drawn with the system's own fonts and lines, as sharp as the screen is. */
#ifdef __ANDROID__
#include "pen_android.h"
#else
#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>
#endif
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "host_data.h"
#include "touch.h"
#include "words.h"

enum { ACROSS = 6, CELL = 152 };        /* points; the stick is the largest */
static const float radius[SIGNS] = {[SIGN_STICK] = 72, [SIGN_KNOB] = 32, [SIGN_1] = 29, [SIGN_2] = 29, [SIGN_3] = 29, [SIGN_4] = 29, [SIGN_BLOCK] = 33, [SIGN_STYLE] = 26,
    [SIGN_THROW] = 26, [SIGN_PICK_UP] = 26, [SIGN_PAUSE] = 17, [SIGN_BACK] = 17, [SIGN_RUN] = 20, [SIGN_INTERACT] = 36, [SIGN_PUNCH] = 29, [SIGN_ITEMS] = 26, [SIGN_SKIP] = 26, [SIGN_TURN_LEFT] = 29, [SIGN_TURN_RIGHT] = 29, [SIGN_SUPER] = 29,
    [SIGN_SELECT] = 36, [SIGN_OUTFIT] = 29, [SIGN_VERSION] = 29, [SIGN_STEER] = 72, [SIGN_FIRE] = 34, [SIGN_SLIDE] = 38, [SIGN_BRAKE] = 29, [SIGN_BUMP_LEFT] = 29, [SIGN_BUMP_RIGHT] = 29, [SIGN_LOOK] = 26, [SIGN_GAS] = 38, [SIGN_DPAD] = 72};
enum { DOWN = (2 * SIGNS + ACROSS - 1) / ACROSS };

void touch_part(int sign, int pressed, float part[4]) {
    int i = sign * 2 + (pressed != 0);
    float r = radius[sign] + 2, x = (i % ACROSS + 0.5f) * CELL, y = (i / ACROSS + 0.5f) * CELL;
    part[0] = (x - r) / (ACROSS * CELL); part[1] = (y - r) / (DOWN * CELL); part[2] = 2 * r / (ACROSS * CELL); part[3] = 2 * r / (DOWN * CELL);
}

/* In the player's language: languages/ may have a shorter word for a button, its English behind TOUCH: */
static const char* sign_says(const char* english, char to[80]) {
    char key[40]; int n = 0;
    snprintf(key, sizeof key, "TOUCH:%s", english);
    const char* t = words_in(game_language(), key);
    if (t == key) t = words_in(game_language(), english);
    for (; *t && n < 77; t++) { unsigned char c = *t; if (c < 0x80) to[n++] = c; else { to[n++] = 0xC0 | c >> 6; to[n++] = 0x80 | (c & 0x3F); } }
    to[n] = 0; return to;
}
/* room: how wide the word may be; a longer one gets smaller */
#ifdef __ANDROID__
static void words(CGContextRef c, const char* english, float x, float y, float size, float grey, float room) { char text[80]; pen_say(c, "T %g %g %g %g %g %s\n", (double)x, (double)y, (double)size, (double)grey, (double)room, sign_says(english, text)); }
#else
static void words(CGContextRef c, const char* english, float x, float y, float size, float grey, float room) {
    char text[80]; sign_says(english, text);
    CGColorSpaceRef space = CGColorSpaceCreateDeviceGray();
    CGFloat color[2] = {grey, 1};
    CGColorRef ink = CGColorCreate(space, color);
    CFStringRef s = CFStringCreateWithCString(0, text, kCFStringEncodingUTF8);
    for (int again = 0; again < 2; again++) {
        CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontEmphasizedSystem, size, 0);
        const void *names[] = {kCTFontAttributeName, kCTForegroundColorAttributeName}, *values[] = {font, ink};
        CFDictionaryRef how = CFDictionaryCreate(0, names, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFAttributedStringRef a = CFAttributedStringCreate(0, s, how);
        CTLineRef line = CTLineCreateWithAttributedString(a);
        CGSize wide = CTLineGetBoundsWithOptions(line, 0).size;
        int fits = again || wide.width <= room;
        if (fits) {
            CGContextSetTextPosition(c, x - wide.width / 2, y - CTFontGetCapHeight(font) / 2);
            CTLineDraw(line, c);
        } else size *= room / wide.width;
        CFRelease(line); CFRelease(a); CFRelease(how); CFRelease(font);
        if (fits) break;
    }
    CFRelease(s); CGColorRelease(ink); CGColorSpaceRelease(space);
}
#endif

/* The D-pad's outline: twelve corners, the eight outer ones round. */
static void cross(CGContextRef c, float x, float y, float r) {
    static const float ROUND = 9; const float a = DPAD_ARM / 2;
    for (int arm = 0; arm < 4; arm++) {
        const float ox = arm == 0 ? 1 : arm == 2 ? -1 : 0, oy = arm == 1 ? 1 : arm == 3 ? -1 : 0;       /* out along the arm; to its left is (-oy, ox) */
        for (int side = -1; side <= 1; side += 2) for (int k = 0; k <= 6; k++) {
            float turn = (side < 0 ? k : 6 - k) * (float)M_PI / 12, along = r - ROUND + ROUND * sinf(turn), off = side * (a - ROUND + ROUND * cosf(turn));
            float px = x + ox * along - oy * off, py = y + oy * along + ox * off;
            if (arm == 0 && side < 0 && k == 0) CGContextMoveToPoint(c, px, py); else CGContextAddLineToPoint(c, px, py);
        }
        CGContextAddLineToPoint(c, x + ox * a - oy * a, y + oy * a + ox * a);       /* the inner corner to the next arm */
    }
    CGContextClosePath(c);
}

unsigned char* touch_picture(float dots, int* w, int* h) {
    static const char* const said[SIGNS] = {[SIGN_BLOCK] = "BLOCK", [SIGN_STYLE] = "STYLE", [SIGN_THROW] = "THROW", [SIGN_PICK_UP] = "PICK", [SIGN_RUN] = "RUN", [SIGN_INTERACT] = "INTERACT", [SIGN_PUNCH] = "PUNCH", [SIGN_ITEMS] = "ITEMS", [SIGN_SKIP] = "SKIP", [SIGN_SUPER] = "SUPER",
        [SIGN_SELECT] = "SELECT", [SIGN_OUTFIT] = "OUTFIT", [SIGN_VERSION] = "VERSION", [SIGN_FIRE] = "FIRE", [SIGN_SLIDE] = "SLIDE", [SIGN_BRAKE] = "BRAKE", [SIGN_BUMP_LEFT] = "BUMP", [SIGN_BUMP_RIGHT] = "BUMP", [SIGN_LOOK] = "BACK", [SIGN_GAS] = "GAS"};
    *w = (int)(ACROSS * CELL * dots); *h = (int)(DOWN * CELL * dots);
    unsigned char* pixels = calloc(*w * *h, 4);
#ifdef __ANDROID__
    struct Pen pen = {0}; CGContextRef c = &pen;
    if (pixels == 0) return 0;
#else
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef c = pixels ? CGBitmapContextCreate(pixels, *w, *h, 8, *w * 4, space, kCGImageAlphaPremultipliedLast) : 0;
    CGColorSpaceRelease(space);
    if (c == 0) { free(pixels); return 0; }
    CGContextScaleCTM(c, *w / (float)(ACROSS * CELL), *h / (float)(DOWN * CELL));
    CGContextSetLineJoin(c, kCGLineJoinRound); CGContextSetLineCap(c, kCGLineCapRound);
#endif
    for (int i = 0; i < 2 * SIGNS; i++) {
        int sign = i / 2, lit = i & 1;
        float x = (i % ACROSS + 0.5f) * CELL, y = (DOWN - i / ACROSS - 0.5f) * CELL, r = radius[sign], q = r * 0.4f, ink = lit ? 0.05f : 1;      /* here up is up */
        CGContextSetRGBFillColor(c, lit || sign == SIGN_KNOB, lit || sign == SIGN_KNOB, lit || sign == SIGN_KNOB, lit ? 0.85f : sign == SIGN_STICK || sign == SIGN_STEER ? 0.27f : 0.37f);
        CGContextSetRGBStrokeColor(c, 1, 1, 1, 0.85f);
        CGContextSetLineWidth(c, 1.7f);
        if (sign == SIGN_DPAD) cross(c, x, y, r); else CGContextAddEllipseInRect(c, CGRectMake(x - r, y - r, 2 * r, 2 * r));
#ifdef __ANDROID__
        pen_say(c, "b\n");
#else
        CGContextDrawPath(c, kCGPathFillStroke);
#endif
        CGContextSetRGBStrokeColor(c, ink, ink, ink, 0.92f); CGContextSetRGBFillColor(c, ink, ink, ink, 0.92f);
        CGContextSetLineWidth(c, 3);
        if (sign == SIGN_1) CGContextStrokeRect(c, CGRectMake(x - q, y - q, 2 * q, 2 * q));
        if (sign == SIGN_2) { CGContextMoveToPoint(c, x, y + q * 1.15f); CGContextAddLineToPoint(c, x + q * 1.1f, y - q * 0.75f); CGContextAddLineToPoint(c, x - q * 1.1f, y - q * 0.75f); CGContextClosePath(c); CGContextStrokePath(c); }
        if (sign == SIGN_3) { CGContextMoveToPoint(c, x - q, y - q); CGContextAddLineToPoint(c, x + q, y + q); CGContextMoveToPoint(c, x - q, y + q); CGContextAddLineToPoint(c, x + q, y - q); CGContextStrokePath(c); }
        if (sign == SIGN_4) CGContextStrokeEllipseInRect(c, CGRectMake(x - q * 1.05f, y - q * 1.05f, 2.1f * q, 2.1f * q));
        if (sign == SIGN_PAUSE) for (int k = -1; k <= 1; k += 2) CGContextFillRect(c, CGRectMake(x + k * 4 - 1.75f, y - 6.5f, 3.5f, 13));
        if (sign == SIGN_BACK) { CGContextMoveToPoint(c, x + 3, y + 7); CGContextAddLineToPoint(c, x - 4, y); CGContextAddLineToPoint(c, x + 3, y - 7); CGContextStrokePath(c); }
        if (sign == SIGN_TURN_LEFT || sign == SIGN_TURN_RIGHT) {       /* most of a circle, with the arrow's head at the top */
            float way = sign == SIGN_TURN_RIGHT ? 1 : -1, round = 11.5f;
            for (int k = 0; k <= 40; k++) {
                float a = (0.95f - 1.45f * k / 40) * (float)M_PI, px = x - way * round * cosf(a), py = y - round * sinf(a);
                if (k) CGContextAddLineToPoint(c, px, py); else CGContextMoveToPoint(c, px, py);
            }
            CGContextStrokePath(c);
            CGContextMoveToPoint(c, x + way * 9, y + round); CGContextAddLineToPoint(c, x, y + round + 6.5f); CGContextAddLineToPoint(c, x, y + round - 6.5f); CGContextClosePath(c); CGContextFillPath(c);
        }
        if (sign == SIGN_STEER) for (int k = -1; k <= 1; k += 2) { CGContextMoveToPoint(c, x + k * 50, y + 9); CGContextAddLineToPoint(c, x + k * 59, y); CGContextAddLineToPoint(c, x + k * 50, y - 9); CGContextStrokePath(c); }
        if (sign == SIGN_DPAD) for (int k = 0; k < 4; k++) {      /* an arrow's head at the end of each arm */
            float ox = k == 0 ? 1 : k == 2 ? -1 : 0, oy = k == 1 ? 1 : k == 3 ? -1 : 0;
            CGContextMoveToPoint(c, x + ox * 58, y + oy * 58); CGContextAddLineToPoint(c, x + ox * 46 - oy * 9, y + oy * 46 + ox * 9); CGContextAddLineToPoint(c, x + ox * 46 + oy * 9, y + oy * 46 - ox * 9); CGContextClosePath(c); CGContextFillPath(c);
        }
        if (sign == SIGN_BUMP_LEFT || sign == SIGN_BUMP_RIGHT) {      /* an arrow under the word */
            float way = sign == SIGN_BUMP_RIGHT ? 1 : -1;
            CGContextMoveToPoint(c, x - way * 9, y - 9); CGContextAddLineToPoint(c, x + way * 9, y - 9);
            CGContextMoveToPoint(c, x + way * 4, y - 4); CGContextAddLineToPoint(c, x + way * 9, y - 9); CGContextAddLineToPoint(c, x + way * 4, y - 14); CGContextStrokePath(c);
        }
        if (sign == SIGN_LOOK) words(c, "LOOK", x, y + 7, 12.5f, ink, 2 * r - 9);
        if (said[sign]) words(c, said[sign], x, y + (sign == SIGN_PICK_UP ? 7 : sign == SIGN_LOOK ? -7 : sign == SIGN_BUMP_LEFT || sign == SIGN_BUMP_RIGHT ? 7 : 0), sign == SIGN_INTERACT || sign == SIGN_RUN || sign == SIGN_VERSION || sign == SIGN_OUTFIT ? 11.5f : r > 30 ? 14 : 12.5f, ink, 2 * r - 9);
        if (sign == SIGN_PICK_UP) words(c, "UP", x, y - 7, 12.5f, ink, 2 * r - 9);
    }
#ifdef __ANDROID__
    if (!pen_done(c, pixels, *w, *h, ACROSS * CELL, DOWN * CELL)) { free(pixels); return 0; }
#else
    CGContextRelease(c);
#endif
    return pixels;          /* the colours are already less where the picture is see-through */
}
