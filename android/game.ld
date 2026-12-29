/* Where the game's own variables begin and end, for snapshot.c and rewind.c. What SDL's side of the program keeps is in sections of its own (host_data.h). */
game_data_from = ADDR(.data);
game_data_to = ADDR(.data) + SIZEOF(.data);
game_bss_from = ADDR(.bss);
game_bss_to = ADDR(.bss) + SIZEOF(.bss);
