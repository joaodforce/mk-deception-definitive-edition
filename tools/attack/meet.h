/* What room.c sees of each of the eight programs that room_side.c makes of src/motornet.c. */
#include <stdint.h>
#include "../../src/motornet.h"
#include "../../src/net.h"
typedef struct Program {
    int (*host)(const char*), (*answer)(const uint8_t*, uint8_t*, int), (*answered)(const uint8_t*), (*on)(void), (*place)(void), (*people)(void), (*show)(Race*), (*started)(void);
    void (*step)(void), (*leave)(void), (*quit)(void), (*choose)(int, int, int), (*to)(int), (*remove)(int), (*loaded)(const MotorWorld*, const Race*), (*begin)(void), (*finished)(void);
    const MotorLineup* (*lineup)(void); int (*round)(void), (*certain)(void); uint32_t (*sum)(int tick); void (*check)(void);
} Program;
extern Program program0, program1, program2, program3, program4, program5, program6, program7;
