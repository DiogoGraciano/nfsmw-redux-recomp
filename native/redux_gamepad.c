/* redux_gamepad.c - native DirectInput gamepad defaults (modern Xbox/PS
 * XInputNative layout) and friendly button labels for Options -> Controls. */
#include "redux_config.h"

#include <stdio.h>
#include <string.h>

void native_0063cd80(X86 *c);
void native_006280c0(X86 *c);

#define JOYSTICK_PTR_0    0x0091f150u
#define ACTION_TABLE_BASE 0x0091f418u
#define ACTION_STRIDE     0x34u /* 52 bytes */
#define ACTION_JOY0_OFF   28u
#define ACTION_JOY1_OFF   40u

/* Binding types read by FUN_00628940 / FUN_006280c0. */
#define BIND_NONE      0u
#define BIND_BUTTON    2u
#define BIND_POV       3u
#define BIND_AXIS_LOW  4u
#define BIND_AXIS_HIGH 5u
#define BIND_ROT_LOW   6u
#define BIND_ROT_HIGH  7u

/* Action indices in 0x0091f418 table (verified against 0x008f6d80). */
enum {
    ACT_GAS = 0,
    ACT_BRAKE = 1,
    ACT_STEERLEFT = 2,
    ACT_STEERRIGHT = 3,
    ACT_HANDBRAKE = 4,
    ACT_GAMEBREAKER = 5,
    ACT_NOS = 6,
    ACT_SHIFTDOWN = 7,
    ACT_SHIFTUP = 8,
    ACT_RESET = 9,
    ACT_ENGAGE_EVENT = 10,
    ACT_HUD_DOWN = 11,
    ACT_HUD_LEFT = 12,
    ACT_HUD_RIGHT = 13,
    ACT_CAM_CHANGE = 15,
    ACT_LOOKBACK = 16,
    ACT_PULLBACK = 17,
    ACT_PAUSE = 18,
    ACT_FE_LEFT = 19,
    ACT_FE_RIGHT = 20,
    ACT_FE_UP = 21,
    ACT_FE_DOWN = 22,
    ACT_SKIPNIS = 23,
    ACT_NEXTSONG = 24,
    ACT_FE_RTRIGGER = 29,
    ACT_FE_LTRIGGER = 30,
    ACT_FE_ACCEPT = 32,
    ACT_FE_CANCEL = 33,
    ACT_FE_START = 34,
    ACT_FE_LTRIG = 35,
    ACT_FE_RTRIG = 36,
    ACT_FE_B0 = 37,
    ACT_FE_B1 = 38,
    ACT_FE_B3 = 39,
    ACT_FE_B4 = 40,
    ACT_FE_B5 = 41,
    ACT_SC_NUMPAD1 = 63,
    ACT_SC_NUMPAD2 = 64,
    ACT_SC_NUMPAD3 = 65,
    ACT_SC_NUMPAD4 = 66,
    ACT_SC_NUMPAD6 = 68,
    ACT_SC_NUMPAD7 = 69,
    ACT_SC_NUMPAD8 = 70,
    ACT_SC_NUMPAD9 = 71,
    ACT_SC_NUMPAD0 = 72,
    ACT_SC_DECIMAL = 73,
};

/* Pad button indices matching [controls.native] buttons order. */
enum {
    PAD_A = 0,
    PAD_B = 1,
    PAD_X = 2,
    PAD_Y = 3,
    PAD_LB = 4,
    PAD_RB = 5,
    PAD_BACK = 6,
    PAD_START = 7,
    PAD_LS = 8,
    PAD_RS = 9,
};

static void write_binding(uint32_t addr, uint32_t type, uint32_t index) {
    wr32(addr + 0u, type);
    wr32(addr + 4u, 0u); /* device 0 */
    wr32(addr + 8u, index);
}

static void bind_joy(uint32_t action, uint32_t type0, uint32_t idx0, uint32_t type1,
                     uint32_t idx1) {
    uint32_t base = ACTION_TABLE_BASE + action * ACTION_STRIDE;
    write_binding(base + ACTION_JOY0_OFF, type0, idx0);
    write_binding(base + ACTION_JOY1_OFF, type1, idx1);
}

/* SetJoystickDefaults (0x0063cd80): applies modern Xbox/PS XInputNative layout
 * whenever a DirectInput joystick is attached (DAT_0091f150 != 0). */
void native_0063cd80(X86 *c) {
    static int s_logged = 0;
    fn_0063cd80(c);
    if (rd32(JOYSTICK_PTR_0) == 0u)
        return;

    /* Driving & Free Roam */
    bind_joy(ACT_GAS, BIND_ROT_HIGH, 2u, BIND_NONE, 0u);          /* RT / R2 */
    bind_joy(ACT_BRAKE, BIND_AXIS_HIGH, 2u, BIND_NONE, 0u);       /* LT / L2 */
    bind_joy(ACT_STEERLEFT, BIND_AXIS_LOW, 0u, BIND_NONE, 0u);    /* Left Stick Left */
    bind_joy(ACT_STEERRIGHT, BIND_AXIS_HIGH, 0u, BIND_NONE, 0u);  /* Left Stick Right */
    bind_joy(ACT_HANDBRAKE, BIND_BUTTON, PAD_A, BIND_NONE, 0u);   /* A / Cross */
    bind_joy(ACT_GAMEBREAKER, BIND_BUTTON, PAD_X, BIND_NONE, 0u); /* X / Square */
    bind_joy(ACT_NOS, BIND_BUTTON, PAD_B, BIND_NONE, 0u);         /* B / Circle */
    bind_joy(ACT_SHIFTDOWN, BIND_BUTTON, PAD_LB, BIND_NONE, 0u);  /* LB / L1 */
    bind_joy(ACT_SHIFTUP, BIND_BUTTON, PAD_RB, BIND_NONE, 0u);    /* RB / R1 */
    bind_joy(ACT_RESET, BIND_BUTTON, PAD_BACK, BIND_NONE, 0u);    /* Back / Select */
    bind_joy(ACT_ENGAGE_EVENT, BIND_POV, 0u, BIND_NONE, 0u);      /* D-pad Up */
    bind_joy(ACT_HUD_DOWN, BIND_POV, 2u, BIND_NONE, 0u);          /* D-pad Down (Blacklist) */
    bind_joy(ACT_HUD_LEFT, BIND_POV, 3u, BIND_NONE, 0u);          /* D-pad Left (World Map) */
    bind_joy(ACT_HUD_RIGHT, BIND_POV, 1u, BIND_NONE, 0u);         /* D-pad Right (SMS) */
    bind_joy(ACT_CAM_CHANGE, BIND_BUTTON, PAD_Y, BIND_NONE, 0u);  /* Y / Triangle */
    bind_joy(ACT_LOOKBACK, BIND_BUTTON, PAD_LS, BIND_NONE, 0u);   /* LS / L3 */
    bind_joy(ACT_PULLBACK, BIND_BUTTON, PAD_RS, BIND_NONE, 0u);   /* RS / R3 */
    bind_joy(ACT_PAUSE, BIND_BUTTON, PAD_START, BIND_NONE, 0u);   /* Start */
    bind_joy(ACT_SKIPNIS, BIND_BUTTON, PAD_A, BIND_BUTTON, PAD_START);
    bind_joy(ACT_NEXTSONG, BIND_ROT_HIGH, 1u, BIND_NONE, 0u); /* Right Stick Down */

    /* Front-End / Menus */
    bind_joy(ACT_FE_LEFT, BIND_POV, 3u, BIND_AXIS_LOW, 0u);
    bind_joy(ACT_FE_RIGHT, BIND_POV, 1u, BIND_AXIS_HIGH, 0u);
    bind_joy(ACT_FE_UP, BIND_POV, 0u, BIND_AXIS_LOW, 1u);
    bind_joy(ACT_FE_DOWN, BIND_POV, 2u, BIND_AXIS_HIGH, 1u);
    bind_joy(ACT_FE_RTRIGGER, BIND_ROT_HIGH, 2u, BIND_NONE, 0u);  /* RT / R2 */
    bind_joy(ACT_FE_LTRIGGER, BIND_AXIS_HIGH, 2u, BIND_NONE, 0u); /* LT / L2 */
    bind_joy(ACT_FE_ACCEPT, BIND_BUTTON, PAD_A, BIND_NONE, 0u);   /* A / Cross */
    bind_joy(ACT_FE_CANCEL, BIND_BUTTON, PAD_B, BIND_NONE, 0u);   /* B / Circle */
    bind_joy(ACT_FE_START, BIND_BUTTON, PAD_START, BIND_NONE, 0u);
    bind_joy(ACT_FE_LTRIG, BIND_BUTTON, PAD_LB, BIND_NONE, 0u);
    bind_joy(ACT_FE_RTRIG, BIND_BUTTON, PAD_RB, BIND_NONE, 0u);
    bind_joy(ACT_FE_B0, BIND_BUTTON, PAD_BACK, BIND_NONE, 0u);  /* Key 3 */
    bind_joy(ACT_FE_B1, BIND_BUTTON, PAD_BACK, BIND_NONE, 0u);  /* Key M */
    bind_joy(ACT_FE_B3, BIND_BUTTON, PAD_START, BIND_NONE, 0u); /* Key 4 */
    bind_joy(ACT_FE_B4, BIND_BUTTON, PAD_X, BIND_NONE, 0u);     /* Key 2 */
    bind_joy(ACT_FE_B5, BIND_BUTTON, PAD_Y, BIND_NONE, 0u);     /* Key 1 */

    /* Garage / Showcase Camera Orbit (SC_NUMPAD*) */
    bind_joy(ACT_SC_NUMPAD1, BIND_AXIS_HIGH, 2u, BIND_NONE, 0u); /* LT / L2 zoom */
    bind_joy(ACT_SC_NUMPAD2, BIND_ROT_HIGH, 1u, BIND_NONE, 0u);  /* Right Stick Down */
    bind_joy(ACT_SC_NUMPAD4, BIND_ROT_LOW, 0u, BIND_NONE, 0u);   /* Right Stick Left */
    bind_joy(ACT_SC_NUMPAD6, BIND_ROT_HIGH, 0u, BIND_NONE, 0u);  /* Right Stick Right */
    bind_joy(ACT_SC_NUMPAD7, BIND_ROT_HIGH, 2u, BIND_NONE, 0u);  /* RT / R2 zoom */
    bind_joy(ACT_SC_NUMPAD8, BIND_ROT_LOW, 1u, BIND_NONE, 0u);   /* Right Stick Up */
    bind_joy(ACT_SC_NUMPAD3, BIND_NONE, 0u, BIND_NONE, 0u);
    bind_joy(ACT_SC_NUMPAD9, BIND_NONE, 0u, BIND_NONE, 0u);
    bind_joy(ACT_SC_NUMPAD0, BIND_NONE, 0u, BIND_NONE, 0u);
    bind_joy(ACT_SC_DECIMAL, BIND_NONE, 0u, BIND_NONE, 0u);

    if (!s_logged) {
        s_logged = 1;
        fprintf(stderr,
                "[redux] Gamepad: applied native DirectInput controller defaults (Xbox/PS "
                "layout)\n");
    }
}

static const char *binding_label(uint32_t type, uint32_t index) {
    static const char *const kXboxButtons[10] = {
        "A", "B", "X", "Y", "LB", "RB", "Back", "Start", "LS", "RS",
    };
    static const char *const kPsButtons[10] = {
        "Cross", "Circle", "Square", "Triangle", "L1", "R1", "Share", "Options", "L3", "R3",
    };
    static const char *const kPovNames[4] = {
        "D-pad Up", "D-pad Right", "D-pad Down", "D-pad Left",
    };
    static const char *const kLeftStick[2][2] = {
        {"Left Stick Left", "Left Stick Right"},
        {"Left Stick Up", "Left Stick Down"},
    };
    static const char *const kRightStick[2][2] = {
        {"Right Stick Left", "Right Stick Right"},
        {"Right Stick Up", "Right Stick Down"},
    };

    uint32_t icon_cfg = rd32(SLOT_GAMEPAD_ICONS);
    int ps = 0;
    if (icon_cfg == 0u)
        ps = (host_pad_controller_kind() == 2);
    else
        ps = (icon_cfg == 2u);
    const char *const *buttons = ps ? kPsButtons : kXboxButtons;
    const char *lt = ps ? "L2" : "LT";
    const char *rt = ps ? "R2" : "RT";

    switch (type) {
    case BIND_BUTTON:
        return index < 10u ? buttons[index] : NULL;
    case BIND_POV:
        return index < 4u ? kPovNames[index] : NULL;
    case BIND_AXIS_LOW:
    case BIND_AXIS_HIGH:
        if (index == 2u)
            return type == BIND_AXIS_HIGH ? lt : NULL;
        return index < 2u ? kLeftStick[index][type == BIND_AXIS_HIGH] : NULL;
    case BIND_ROT_LOW:
    case BIND_ROT_HIGH:
        if (index == 2u)
            return type == BIND_ROT_HIGH ? rt : NULL;
        return index < 2u ? kRightStick[index][type == BIND_ROT_HIGH] : NULL;
    default:
        return NULL;
    }
}

/* GetBindingName (0x006280c0): cdecl void(char *text, uint32_t size,
 * int deviceType, Binding *binding). */
void native_006280c0(X86 *c) {
    uint32_t esp = c->r[R_ESP];
    uint32_t text = rd32(esp + 4u);
    uint32_t size = rd32(esp + 8u);
    uint32_t dev_type = rd32(esp + 12u);
    uint32_t binding = rd32(esp + 16u);

    if (dev_type == 3u && text != 0u && size > 1u && binding != 0u) {
        const char *label = binding_label(rd32(binding + 0u), rd32(binding + 8u));
        if (label) {
            redux_write_guest_cstr(text, label, size);
            c->r[R_EAX] = text;
            c->r[R_ESP] = esp + 4u; /* cdecl: pop return address only */
            return;
        }
    }
    fn_006280c0(c);
}
