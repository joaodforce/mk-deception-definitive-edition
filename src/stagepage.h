/* The page where one picks a stage (src/stagepage.c). */
#ifndef STAGEPAGE_H
#define STAGEPAGE_H
#include "runtime/fonts.h"
#include "rw/rwcore_types.h"
int stage_page_up(void);
void stage_page_step(unsigned int held[2]), stage_page_draw(void);
void stage_page_between(void), stage_page_forget(void);
unsigned int stage_page_click(float x, float y);
/* what the page online is made of too (src/stagepick.c), on the menus' 640 by 480; a card is a stage by its place in the list, 23 is RANDOM */
typedef struct { float l, t, r, b; } StageBox;
void stage_piece(const RwTexture* t, StageBox at, float u0, float v0, float u1, float v1, const unsigned char* c, int above, int below);
void stage_rim(StageBox b, float thick, const unsigned char* c), stage_plate(StageBox b), stage_title(const char* text), stage_card_picture(int card, StageBox b, int bright), stage_features(int card, float top);
void stage_behind(int card, float drift, const unsigned char* c, int alpha);
PfxFontSlot* stage_small_font(void);
float p_stage_page(void);               /* runs beside the character select */
#endif
