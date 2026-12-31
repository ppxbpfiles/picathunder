#include "gamepad.h"
#include <stdint.h>
#include <string.h>
#include <math.h>

/* Dynamic XInput structures (no static link dependency on xinput*.lib) */
typedef struct {
    WORD  wButtons;
    BYTE  bLeftTrigger;
    BYTE  bRightTrigger;
    SHORT sThumbLX;
    SHORT sThumbLY;
    SHORT sThumbRX;
    SHORT sThumbRY;
} GP_XINPUT_GAMEPAD;

typedef struct {
    DWORD             dwPacketNumber;
    GP_XINPUT_GAMEPAD Gamepad;
} GP_XINPUT_STATE;

typedef DWORD (WINAPI *PFN_XInputGetState)(DWORD dwUserIndex, GP_XINPUT_STATE *pState);

/* Dynamic winmm joyGetPosEx fallback structures */
typedef struct {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwXpos;
    DWORD dwYpos;
    DWORD dwZpos;
    DWORD dwRpos;
    DWORD dwUpos;
    DWORD dwVpos;
    DWORD dwButtons;
    DWORD dwButtonNumber;
    DWORD dwPOV;
    DWORD dwReserved1;
    DWORD dwReserved2;
} GP_JOYINFOEX;

typedef UINT (WINAPI *PFN_joyGetPosEx)(UINT uJoyID, GP_JOYINFOEX *pji);

#define GP_JOY_RETURNALL 0x000000FFu
#define GP_XINPUT_DPAD_UP    0x0001
#define GP_XINPUT_DPAD_DOWN  0x0002
#define GP_XINPUT_DPAD_LEFT  0x0004
#define GP_XINPUT_DPAD_RIGHT 0x0008
#define GP_XINPUT_START      0x0010
#define GP_XINPUT_BACK       0x0020
#define GP_XINPUT_LB         0x0100
#define GP_XINPUT_RB         0x0200
#define GP_XINPUT_A          0x1000
#define GP_XINPUT_B          0x2000
#define GP_XINPUT_X          0x4000
#define GP_XINPUT_Y          0x8000

static HMODULE            g_xinput_mod = NULL;
static PFN_XInputGetState g_xinput_get_state = NULL;
static HMODULE            g_winmm_mod = NULL;
static PFN_joyGetPosEx    g_joy_get_pos_ex = NULL;
static int                g_gp_inited = 0;

static unsigned g_prev_btns = 0;
static double   g_repeat_next_ms[14];

void gamepad_init(void)
{
    if (g_gp_inited) return;
    g_gp_inited = 1;
    memset(g_repeat_next_ms, 0, sizeof(g_repeat_next_ms));

    g_xinput_mod = LoadLibraryW(L"xinput1_4.dll");
    if (!g_xinput_mod) g_xinput_mod = LoadLibraryW(L"xinput9_1_0.dll");
    if (!g_xinput_mod) g_xinput_mod = LoadLibraryW(L"xinput1_3.dll");
    if (g_xinput_mod) {
        g_xinput_get_state = (PFN_XInputGetState)GetProcAddress(g_xinput_mod, "XInputGetState");
    }

    g_winmm_mod = LoadLibraryW(L"winmm.dll");
    if (g_winmm_mod) {
        g_joy_get_pos_ex = (PFN_joyGetPosEx)GetProcAddress(g_winmm_mod, "joyGetPosEx");
    }
}

void gamepad_shutdown(void)
{
    if (g_xinput_mod) { FreeLibrary(g_xinput_mod); g_xinput_mod = NULL; }
    if (g_winmm_mod)  { FreeLibrary(g_winmm_mod);  g_winmm_mod = NULL; }
    g_xinput_get_state = NULL;
    g_joy_get_pos_ex = NULL;
    g_gp_inited = 0;
    g_prev_btns = 0;
}

static float apply_deadzone(float v, float dz)
{
    if (v > -dz && v < dz) return 0.0f;
    if (v > 0.0f) return (v - dz) / (1.0f - dz);
    return (v + dz) / (1.0f - dz);
}

int gamepad_poll(double now_ms, GamepadSnapshot *out)
{
    unsigned btns = 0;
    float rx = 0.0f, ry = 0.0f;
    int connected = 0;

    if (!out) return 0;
    memset(out, 0, sizeof(*out));
    if (!g_gp_inited) gamepad_init();

    /* 1. Try XInput (controllers 0..3) */
    if (g_xinput_get_state) {
        DWORD i;
        for (i = 0; i < 4; i++) {
            GP_XINPUT_STATE st;
            memset(&st, 0, sizeof(st));
            if (g_xinput_get_state(i, &st) == 0) {
                WORD wb = st.Gamepad.wButtons;
                float lx = (float)st.Gamepad.sThumbLX / 32767.0f;
                float ly = (float)st.Gamepad.sThumbLY / 32767.0f;
                connected = 1;
                if ((wb & GP_XINPUT_DPAD_UP)    || ly >  0.55f) btns |= GP_BTN_UP;
                if ((wb & GP_XINPUT_DPAD_DOWN)  || ly < -0.55f) btns |= GP_BTN_DOWN;
                if ((wb & GP_XINPUT_DPAD_LEFT)  || lx < -0.55f) btns |= GP_BTN_LEFT;
                if ((wb & GP_XINPUT_DPAD_RIGHT) || lx >  0.55f) btns |= GP_BTN_RIGHT;
                if (wb & GP_XINPUT_A)     btns |= GP_BTN_A;
                if (wb & GP_XINPUT_B)     btns |= GP_BTN_B;
                if (wb & GP_XINPUT_X)     btns |= GP_BTN_X;
                if (wb & GP_XINPUT_Y)     btns |= GP_BTN_Y;
                if (wb & GP_XINPUT_LB)    btns |= GP_BTN_LB;
                if (wb & GP_XINPUT_RB)    btns |= GP_BTN_RB;
                if (wb & GP_XINPUT_START) btns |= GP_BTN_START;
                if (wb & GP_XINPUT_BACK)  btns |= GP_BTN_BACK;
                if (st.Gamepad.bLeftTrigger  > 90) btns |= GP_BTN_LT;
                if (st.Gamepad.bRightTrigger > 90) btns |= GP_BTN_RT;
                rx = apply_deadzone((float)st.Gamepad.sThumbRX / 32767.0f, 0.24f);
                ry = apply_deadzone((float)st.Gamepad.sThumbRY / 32767.0f, 0.24f);
                break;
            }
        }
    }

    /* 2. Fallback to winmm joyGetPosEx (DirectInput / generic USB gamepads) */
    if (!connected && g_joy_get_pos_ex) {
        GP_JOYINFOEX ji;
        memset(&ji, 0, sizeof(ji));
        ji.dwSize = sizeof(ji);
        ji.dwFlags = GP_JOY_RETURNALL;
        if (g_joy_get_pos_ex(0, &ji) == 0) {
            float lx = ((float)ji.dwXpos - 32767.5f) / 32767.5f;
            float ly = ((float)ji.dwYpos - 32767.5f) / 32767.5f; /* +down */
            connected = 1;
            if (ly < -0.55f) btns |= GP_BTN_UP;
            if (ly >  0.55f) btns |= GP_BTN_DOWN;
            if (lx < -0.55f) btns |= GP_BTN_LEFT;
            if (lx >  0.55f) btns |= GP_BTN_RIGHT;
            if (ji.dwPOV != 0xFFFFu && ji.dwPOV < 36000u) {
                DWORD pov = ji.dwPOV;
                if (pov <= 4500u || pov >= 31500u) btns |= GP_BTN_UP;
                if (pov >= 4500u && pov <= 13500u) btns |= GP_BTN_RIGHT;
                if (pov >= 13500u && pov <= 22500u) btns |= GP_BTN_DOWN;
                if (pov >= 22500u && pov <= 31500u) btns |= GP_BTN_LEFT;
            }
            if (ji.dwButtons & (1u << 0)) btns |= GP_BTN_A;
            if (ji.dwButtons & (1u << 1)) btns |= GP_BTN_B;
            if (ji.dwButtons & (1u << 2)) btns |= GP_BTN_X;
            if (ji.dwButtons & (1u << 3)) btns |= GP_BTN_Y;
            if (ji.dwButtons & (1u << 4)) btns |= GP_BTN_LB;
            if (ji.dwButtons & (1u << 5)) btns |= GP_BTN_RB;
            if (ji.dwButtons & (1u << 6)) btns |= GP_BTN_BACK;
            if (ji.dwButtons & (1u << 7)) btns |= GP_BTN_START;
            if (ji.dwButtons & (1u << 8)) btns |= GP_BTN_LT;
            if (ji.dwButtons & (1u << 9)) btns |= GP_BTN_RT;
            rx = apply_deadzone(((float)ji.dwZpos - 32767.5f) / 32767.5f, 0.28f);
            ry = apply_deadzone(-((float)ji.dwRpos - 32767.5f) / 32767.5f, 0.28f);
        }
    }

    if (!connected) {
        g_prev_btns = 0;
        return 0;
    }

    /* Edge + auto-repeat for navigation buttons */
    {
        unsigned pressed = 0;
        const unsigned repeat_mask = GP_BTN_UP | GP_BTN_DOWN | GP_BTN_LEFT | GP_BTN_RIGHT | GP_BTN_LB | GP_BTN_RB;
        int b;
        for (b = 0; b < 14; b++) {
            unsigned bit = (1u << b);
            int cur = (btns & bit) ? 1 : 0;
            int prv = (g_prev_btns & bit) ? 1 : 0;
            if (cur && !prv) {
                pressed |= bit;
                g_repeat_next_ms[b] = now_ms + 360.0;
            } else if (cur && (bit & repeat_mask) && now_ms >= g_repeat_next_ms[b]) {
                pressed |= bit;
                g_repeat_next_ms[b] = now_ms + 115.0;
            }
        }
        g_prev_btns = btns;
        out->connected = 1;
        out->buttons = btns;
        out->pressed = pressed;
        out->rx = rx;
        out->ry = ry;
    }
    return 1;
}
