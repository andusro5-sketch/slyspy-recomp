#ifndef SLYSPY_GAME_H
#define SLYSPY_GAME_H
#include "../assets/tape.h"

/* start the game from the captured state: the machine as the resident loader first starts reading (part 0) */
void game_boot_tape(const TapeAssets *A);
extern int game_parts_loaded, game_last_part;   /* how many parts the native loader has applied, and the last one */
extern int game_start_part;                     /* testing: when the game asks for part 1, give this part instead */
#endif
