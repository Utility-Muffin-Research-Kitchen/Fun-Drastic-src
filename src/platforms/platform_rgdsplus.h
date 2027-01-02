// Fun Drastic platform: rgdsplus (RK3568, two 1024x768 panels, Wayland).
// Anbernic RG DS Plus under Leaf on xylem: the "Leaf Gamepad" and a
// kiosk compositor that shows one fullscreen window per panel.

#ifndef PLATFORM_H
#define PLATFORM_H

#define PLATFORM_NAME       "rgdsplus"

// One DS screen per panel. DraStic's own window goes on the panel with the
// touch screen; a second one shows the other DS screen. Names are the
// compositor's connector names; FUN_PANEL_MAIN and FUN_PANEL_TOP override.
#define FUN_DUAL_PANEL      1
#define FUN_PANEL_MAIN_NAME "DSI-1"
#define FUN_PANEL_TOP_NAME  "DSI-2"
#define FUN_LCD_MASK        1

// DraStic r2.5.2.2 (drastic64 dab3275e): the live fast-forward flag and the
// frame-sync resync flag update_input sets with it, relative to its system
// struct (disassembly-verified).
#define NDS_NATIVE_FF_OFF   0x85a04
#define NDS_NATIVE_FF_SYNC  0x3b2a9a3
// The sound ring's read end (audio_sync); the write end is 4 bytes on, the
// latency 16.
#define NDS_SOUND_RING_OFF  0x15c7008

// The compositor grants input focus to fullscreen toplevels only.
#define FUN_FORCE_FULLSCREEN 1

#define NDS_PACING_VALVE    1
#define NDS_NO_VSYNC        1

// Panel-native canvas: exactly 4x a DS screen.
#define FB_W                1024
#define FB_H                768
#define VFB_W               1024
#define VFB_H               768
#define ROT_DST_INIT        {0, 0, 1024, 768}
#define ROT_ANGLE           0.0

// Pixel-perfect scales (recomputed at runtime; these are fallbacks).
#define PP_SCALE_MAIN       4
#define PP_SCALE_FOCUS      3
#define PP_SCALE_PIP        1

// The Leaf Gamepad (4c46:0001), the same numbering on every board. The dpad
// arrives as HAT events: JOY_UP..RIGHT = -1 selects the hook's hat mode.
#define JOY_UP              -1
#define JOY_DOWN            -1
#define JOY_LEFT            -1
#define JOY_RIGHT           -1
#define JOY_A               1
#define JOY_B               0
#define JOY_X               2
#define JOY_Y               3
#define JOY_L1              4
#define JOY_R1              5
#define JOY_L2              6
#define JOY_R2              7
#define JOY_SELECT          8
#define JOY_START           9
#define JOY_MENU            10
#define JOY_PLUS            -1
#define JOY_MINUS           -1
#define JOY_L3              11
#define JOY_R3              -1

// One stick, axes 0 and 1; L2 and R2 are buttons.
#define AXIS_LX             0
#define AXIS_LY             1
#define CURSOR_PRESS_BTN    11

#endif // PLATFORM_H
