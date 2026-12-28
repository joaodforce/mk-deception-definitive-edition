/* lessons.c: the training of Deadly Alliance's Konquest, with fighters who stand in Deception's */
#ifndef LESSONS_H
#define LESSONS_H
struct ScriptSlot;
int lessons_there(void);       /* 0: without that game's disc */
void lessons_load(void), lessons_tick(void), lessons_step(unsigned int held[2]), lessons_draw(void);
int lessons_press(void), lessons_up(void);
int lessons_sign(int region, int n, float* x, float* z);     /* 0: there are no more */
const char* lessons_name(int n);
/* in the fight, for konquest_missions.c */
int lessons_part(void);        /* and it is one with parts to do, not the fight at the end */
int lessons_fight(void);       /* 1: the fight that is on is a lesson, and must leave no mark on the story */
int lessons_region(void);
void lessons_run(int function);        /* one of the lesson's functions */
void lessons_music(void), lessons_passed(void);
const char* lessons_words(int id, const char* usual);
void lessons_move(struct ScriptSlot* script, const char* name);
#endif
