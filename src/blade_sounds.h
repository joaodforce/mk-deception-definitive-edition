enum { BLADES_LIGHT, BLADES_HUM, BLADE_SWING, BLADE_CUT = BLADE_SWING + 3, BLADES_DIE = BLADE_CUT + 3, BLADE_SOUNDS };
void* blade_sounds(int dark);                       /* a bank for mslBankPlayVolPanPitch; `dark`: deeper, rougher and with sparks in it */
int blades_by_turns(void);                          /* 0, 1, 0 ... for comparing */
