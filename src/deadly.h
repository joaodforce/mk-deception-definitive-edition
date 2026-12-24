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
