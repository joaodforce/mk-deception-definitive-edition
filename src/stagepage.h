/* The page where one picks a stage (src/stagepage.c). */
#ifndef STAGEPAGE_H
#define STAGEPAGE_H
int stage_page_up(void);
void stage_page_step(unsigned int held[2]), stage_page_draw(void);
void stage_page_between(void), stage_page_forget(void);
unsigned int stage_page_click(float x, float y);
float p_stage_page(void);               /* runs beside the character select */
#endif
