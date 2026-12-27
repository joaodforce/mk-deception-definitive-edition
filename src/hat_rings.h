/* The light in which Kung Lao's hat comes back to him, as in Mortal Kombat: Shaolin Monks: thin rings as wide as the brim. `from` and the two directions are the hat's; `age` in ticks */
typedef struct HatRings { float at[3], right[3], ahead[3], age; int used, which; } HatRings;
enum { RINGS_LAST = 44, MOST_RINGS = 4 };
extern HatRings hat_rings[MOST_RINGS];
void hat_rings_draw(const float eye[3]);
