/* input.h - modern controls -> the C64 joystick in port 2, the only control Sly Spy reads.
 *
 * Left/right walk, up jumps, down crouches, fire shoots (in the title, the agent code and the briefing, fire
 * confirms and left/right choose). All returned joystick values are C64-style active-low: bit0 up, bit1 down,
 * bit2 left, bit3 right, bit4 fire; 0 = pressed. Upper bits are 1.
 */
#ifndef SLYSPY_INPUT_H
#define SLYSPY_INPUT_H
#include <stdint.h>

/* Abstract device state, filled by the platform layer (SDL) every frame. */
typedef struct {
    int dpad_up, dpad_down, dpad_left, dpad_right;
    int btn_jump;      /* = up; default: B / Circle ; keyboard W, Up */
    int btn_fire;      /* = fire; default: A / Cross, X / Square ; keyboard Space, Ctrl, Enter */
    int btn_menu;      /* the port's pause menu (Esc / Start); not seen by the game */
    int stick_x, stick_y;   /* analogue, -32768..32767 (SDL range) */
} InputDevice;

typedef struct {
    int stick_deadzone;      /* default 8000 (~25%) */
} InputConfig;

void input_default_config(InputConfig *c);
void input_update(const InputDevice *d);       /* call once per frame */

uint8_t input_joy(void);            /* the joystick as the game sees it */
int     input_confirm_held(void);   /* fire, as the port's own screens use it */

extern InputConfig input_cfg;
#endif
