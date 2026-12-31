#ifndef PICATHUNDER_GAMEPAD_H
#define PICATHUNDER_GAMEPAD_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

/* Logical gamepad buttons (unified across XInput and winmm joyGetPosEx) */
enum {
    GP_BTN_UP     = (1u << 0),
    GP_BTN_DOWN   = (1u << 1),
    GP_BTN_LEFT   = (1u << 2),
    GP_BTN_RIGHT  = (1u << 3),
    GP_BTN_A      = (1u << 4),
    GP_BTN_B      = (1u << 5),
    GP_BTN_X      = (1u << 6),
    GP_BTN_Y      = (1u << 7),
    GP_BTN_LB     = (1u << 8),
    GP_BTN_RB     = (1u << 9),
    GP_BTN_LT     = (1u << 10),
    GP_BTN_RT     = (1u << 11),
    GP_BTN_START  = (1u << 12),
    GP_BTN_BACK   = (1u << 13)
};

typedef struct GamepadSnapshot {
    int      connected;
    unsigned buttons;       /* Currently held button bitmask */
    unsigned pressed;       /* Newly pressed OR auto-repeated button bitmask */
    float    rx;            /* Right stick X (-1.0 .. +1.0, deadzone applied) */
    float    ry;            /* Right stick Y (-1.0 .. +1.0, deadzone applied, +up) */
} GamepadSnapshot;

void gamepad_init(void);
void gamepad_shutdown(void);
int  gamepad_poll(double now_ms, GamepadSnapshot *out);

#endif /* PICATHUNDER_GAMEPAD_H */
