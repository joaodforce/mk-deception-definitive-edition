/* Frost's ball of ice as it is now: place and size in metres, how far what is in it has turned, ticks since it began, how much it still draws in (1 to 0), how tightly it is pressed, how much
   of its way it has flown, ticks since it burst, and how much of the streak behind it is left */
typedef struct IceBall { float at[3], from[3], size, turn, age, draws, tight, flown, gone, fade; } IceBall;
int ice_ball_now(IceBall* ball);        /* 0: there is none */
void ice_ball_draw(const float right[3], const float up[3], const float eye[3]);
