/* Answers the game's joystick reads from the port's input. Sly Spy is played with a joystick in port 2 throughout
 * (the title, the agent code, the briefing and play); it reads no keys the port needs to send. */
#include "../c64/machine.h"
#include "../input.h"
#include "hostio.h"
#include <string.h>

static u8 read_joy2(u16 pc) { (void)pc; return input_joy(); }
static u8 read_keys(u8 col, u16 pc) { (void)col; (void)pc; return 0xFF; }

void hostio_install(void) { H.read_joy2 = read_joy2; H.read_keys = read_keys; }
int hostio_game_paused(void) { return 0; }
void hostio_frame(void) { }
int hostio_hiscores_get(uint8_t *out) { (void)out; return 0; }
int hostio_hiscores_set(const uint8_t *in) { (void)in; return 0; }
