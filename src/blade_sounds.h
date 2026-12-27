enum { BLADES_LIGHT, BLADES_HUM, BLADE_SWING, BLADE_CUT = BLADE_SWING + 3, BLADES_DIE = BLADE_CUT + 3, BLADE_BLOW, BLADES_DRAW = BLADE_BLOW + 3, BLADE_SOUNDS };
enum { BLADES_FIRST, BLADES_BOTH, BLADES_VWOOM, BLADE_KINDS };
void* blade_sounds(int kind);                       /* a bank for mslBankPlayVolPanPitch */
int blades_by_turns(void);                          /* 0, 1, 2, 0 ... for comparing */
