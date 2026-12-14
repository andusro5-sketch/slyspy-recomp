#ifndef SLYSPY_HOSTIO_H
#define SLYSPY_HOSTIO_H
#include <stdint.h>
/* answers the game's joystick reads (port 2) from the port's input (src/input.h) */
void hostio_install(void);

/* once per frame before the frame runs */
void hostio_frame(void);
int  hostio_game_paused(void);
/* the high-score table: not mapped yet (both return 0) */
#define GAME_HI_BYTES 1
int  hostio_hiscores_get(uint8_t *out);
int  hostio_hiscores_set(const uint8_t *in);
#endif
