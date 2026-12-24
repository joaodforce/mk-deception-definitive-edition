/* Fighters from Deadly Alliance. */
struct PlyrPdata;
int deadly_style(const struct PlyrPdata* pdata);
int deadly_disarmed(const struct PlyrPdata* pdata);        /* the weapon is in the opponent */
void deadly_scan(int button);
void deadly_call(int number);
enum { OWN_REACTIONS = 315 };
struct ReactionXferAddress;
const struct ReactionXferAddress* deadly_reactions(const struct ReactionXferAddress* own);
int deadly_voice(const struct PlyrPdata* who, int asked, unsigned int* handle);       /* 0: he is not one of them */
int deadly_here(void);                                  /* whether tools/deadly_fighters.py has made them */
extern const signed char deadly_fighters[2];
void deadly_says(int which);                            /* 0 and 1: the announcer has their names; 2: a hit is caught */
int deadly_wins(const struct PlyrPdata* who);            /* the announcer says who won; 0: he is not one of them */
float deadly_victory(void);                             /* the winner's pose */
void deadly_caught(void);                               /* the running fighter has caught a hit */
/* the character select's second page */
enum { DEADLY_NAME = 0x20000 };                         /* in place of a sound's number there: deadly_says */
struct RwTexture; struct RwTexture* deadly_picture(int slot, const char* name);     /* one of theirs as the select screen shows it; 0: not theirs */
void deadly_page_draw(void);
void deadly_page_switches(unsigned int pressed, int user);
int deadly_page_under(float x, float y);
