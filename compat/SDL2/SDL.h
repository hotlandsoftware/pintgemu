#pragma once
/*
 * GEMU for PiXP has no SDL: its window, menus and input are Win32
 * (core/src/gemu_display_win32.c, video_win32.c, gemu_menubar_win32.c).
 *
 * This header is the part of SDL2 that the upstream files built here use, so
 * they compile unchanged:
 *
 *   - SDL_Init / SDL_Quit / SDL_GetError, which the machines' setup code
 *     (src/<family>_setup.c) calls around a run: they do nothing.
 *   - SDL_Delay / SDL_GetTicks, and SDL_ShowMessageBox as a Windows message
 *     box (compat/SDL2/SDL_pixp.c).
 *   - SDL's events, which nothing ever delivers: the Win32 window handles
 *     its own messages, so SDL_PollEvent finds none.
 *   - SDL's windows and renderers, which some machines and debug windows
 *     open themselves (the Apple I terminal, the VT100, the NES Game Genie
 *     and Cartridge Pins windows): creating one fails with SDL_GetError()
 *     saying so, and the callers carry on without it.
 *   - SDL's key codes (SDL_Keycode, SDLK_*, with SDL's values) and key names
 *     (SDL_GetKeyFromName / SDL_GetKeyName, compat/SDL2/SDL_keyboard.c, with
 *     SDL's names): machines name their default keys and gemu.ini names its
 *     bindings in this vocabulary, gemu_display_vnc.c maps VNC keys to it,
 *     and the Win32 window maps Windows' virtual keys to it.
 *
 * Add to it only what an upstream file built here uses.
 */
#include <stdint.h>

#define SDL_INIT_TIMER          0x00000001u
#define SDL_INIT_AUDIO          0x00000010u
#define SDL_INIT_VIDEO          0x00000020u
#define SDL_INIT_GAMECONTROLLER 0x00002000u

static inline int         SDL_Init(uint32_t flags) { (void)flags; return 0; }
static inline int         SDL_InitSubSystem(uint32_t flags) { (void)flags; return 0; }
static inline void        SDL_QuitSubSystem(uint32_t flags) { (void)flags; }
static inline void        SDL_Quit(void) {}
static inline uint32_t    SDL_WasInit(uint32_t flags) { (void)flags; return 0; }
static inline const char *SDL_GetError(void) { return "no SDL windows in GEMU for PiXP yet"; }

#define SDLCALL __cdecl

typedef uint8_t  Uint8;
typedef int8_t   Sint8;
typedef uint16_t Uint16;
typedef int16_t  Sint16;
typedef uint32_t Uint32;
typedef int32_t  Sint32;
typedef uint64_t Uint64;
typedef int64_t  Sint64;
typedef enum { SDL_FALSE = 0, SDL_TRUE = 1 } SDL_bool;

/* ── Timer (SDL_timer.h) ─────────────────────────────────────────────────── */

void   SDL_Delay(Uint32 ms);
Uint32 SDL_GetTicks(void);

/* ── Key codes (SDL_keycode.h) ───────────────────────────────────────────── */

typedef int32_t SDL_Keycode;

#define SDLK_SCANCODE_MASK (1 << 30)
#define SDL_SCANCODE_TO_KEYCODE(sc) ((SDL_Keycode)((sc) | SDLK_SCANCODE_MASK))

enum {
    SDLK_UNKNOWN    = 0,
    SDLK_RETURN     = '\r',
    SDLK_ESCAPE     = 0x1B,
    SDLK_BACKSPACE  = '\b',
    SDLK_TAB        = '\t',
    SDLK_SPACE      = ' ',
    SDLK_QUOTE      = '\'',
    SDLK_COMMA      = ',',
    SDLK_MINUS      = '-',
    SDLK_PERIOD     = '.',
    SDLK_SLASH      = '/',
    SDLK_0 = '0', SDLK_1, SDLK_2, SDLK_3, SDLK_4, SDLK_5, SDLK_6, SDLK_7, SDLK_8, SDLK_9,
    SDLK_SEMICOLON  = ';',
    SDLK_EQUALS     = '=',
    SDLK_LEFTBRACKET  = '[',
    SDLK_BACKSLASH    = '\\',
    SDLK_RIGHTBRACKET = ']',
    SDLK_BACKQUOTE  = '`',
    SDLK_a = 'a', SDLK_b, SDLK_c, SDLK_d, SDLK_e, SDLK_f, SDLK_g, SDLK_h, SDLK_i,
    SDLK_j, SDLK_k, SDLK_l, SDLK_m, SDLK_n, SDLK_o, SDLK_p, SDLK_q, SDLK_r, SDLK_s,
    SDLK_t, SDLK_u, SDLK_v, SDLK_w, SDLK_x, SDLK_y, SDLK_z,
    SDLK_DELETE     = 0x7F,

    SDLK_CAPSLOCK   = SDL_SCANCODE_TO_KEYCODE(57),
    SDLK_F1  = SDL_SCANCODE_TO_KEYCODE(58), SDLK_F2, SDLK_F3, SDLK_F4, SDLK_F5, SDLK_F6,
    SDLK_F7, SDLK_F8, SDLK_F9, SDLK_F10, SDLK_F11, SDLK_F12,
    SDLK_PRINTSCREEN = SDL_SCANCODE_TO_KEYCODE(70),
    SDLK_SCROLLLOCK  = SDL_SCANCODE_TO_KEYCODE(71),
    SDLK_PAUSE       = SDL_SCANCODE_TO_KEYCODE(72),
    SDLK_INSERT      = SDL_SCANCODE_TO_KEYCODE(73),
    SDLK_HOME        = SDL_SCANCODE_TO_KEYCODE(74),
    SDLK_PAGEUP      = SDL_SCANCODE_TO_KEYCODE(75),
    SDLK_END         = SDL_SCANCODE_TO_KEYCODE(77),
    SDLK_PAGEDOWN    = SDL_SCANCODE_TO_KEYCODE(78),
    SDLK_RIGHT       = SDL_SCANCODE_TO_KEYCODE(79),
    SDLK_LEFT        = SDL_SCANCODE_TO_KEYCODE(80),
    SDLK_DOWN        = SDL_SCANCODE_TO_KEYCODE(81),
    SDLK_UP          = SDL_SCANCODE_TO_KEYCODE(82),
    SDLK_NUMLOCKCLEAR = SDL_SCANCODE_TO_KEYCODE(83),
    SDLK_KP_DIVIDE   = SDL_SCANCODE_TO_KEYCODE(84),
    SDLK_KP_MULTIPLY = SDL_SCANCODE_TO_KEYCODE(85),
    SDLK_KP_MINUS    = SDL_SCANCODE_TO_KEYCODE(86),
    SDLK_KP_PLUS     = SDL_SCANCODE_TO_KEYCODE(87),
    SDLK_KP_ENTER    = SDL_SCANCODE_TO_KEYCODE(88),
    SDLK_KP_1 = SDL_SCANCODE_TO_KEYCODE(89), SDLK_KP_2, SDLK_KP_3, SDLK_KP_4, SDLK_KP_5,
    SDLK_KP_6, SDLK_KP_7, SDLK_KP_8, SDLK_KP_9, SDLK_KP_0,
    SDLK_KP_PERIOD   = SDL_SCANCODE_TO_KEYCODE(99),
    SDLK_APPLICATION = SDL_SCANCODE_TO_KEYCODE(101),
    SDLK_F13 = SDL_SCANCODE_TO_KEYCODE(104), SDLK_F14, SDLK_F15, SDLK_F16, SDLK_F17,
    SDLK_F18, SDLK_F19, SDLK_F20, SDLK_F21, SDLK_F22, SDLK_F23, SDLK_F24,
    SDLK_LCTRL  = SDL_SCANCODE_TO_KEYCODE(224),
    SDLK_LSHIFT = SDL_SCANCODE_TO_KEYCODE(225),
    SDLK_LALT   = SDL_SCANCODE_TO_KEYCODE(226),
    SDLK_LGUI   = SDL_SCANCODE_TO_KEYCODE(227),
    SDLK_RCTRL  = SDL_SCANCODE_TO_KEYCODE(228),
    SDLK_RSHIFT = SDL_SCANCODE_TO_KEYCODE(229),
    SDLK_RALT   = SDL_SCANCODE_TO_KEYCODE(230),
    SDLK_RGUI   = SDL_SCANCODE_TO_KEYCODE(231),
};

/* SDL's name for a key ("A", "Return", "Left Shift", "Keypad 7"), and the
 * key for a name (case-insensitive); SDLK_UNKNOWN if unknown. */
SDL_Keycode SDL_GetKeyFromName(const char *name);
const char *SDL_GetKeyName(SDL_Keycode key);

typedef Uint16 SDL_Keymod;
#define KMOD_NONE   0x0000
#define KMOD_LSHIFT 0x0001
#define KMOD_RSHIFT 0x0002
#define KMOD_LCTRL  0x0040
#define KMOD_RCTRL  0x0080
#define KMOD_LALT   0x0100
#define KMOD_RALT   0x0200
#define KMOD_LGUI   0x0400
#define KMOD_RGUI   0x0800
#define KMOD_NUM    0x1000
#define KMOD_CAPS   0x2000
#define KMOD_CTRL   (KMOD_LCTRL | KMOD_RCTRL)
#define KMOD_SHIFT  (KMOD_LSHIFT | KMOD_RSHIFT)
#define KMOD_ALT    (KMOD_LALT | KMOD_RALT)
#define KMOD_GUI    (KMOD_LGUI | KMOD_RGUI)

/* ── Events (SDL_events.h): SDL's layout and values; none ever arrive ───── */

enum {
    SDL_FIRSTEVENT = 0,
    SDL_QUIT = 0x100,
    SDL_WINDOWEVENT = 0x200,
    SDL_KEYDOWN = 0x300, SDL_KEYUP, SDL_TEXTEDITING, SDL_TEXTINPUT,
    SDL_MOUSEMOTION = 0x400, SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP, SDL_MOUSEWHEEL,
    SDL_CONTROLLERAXISMOTION = 0x650, SDL_CONTROLLERBUTTONDOWN, SDL_CONTROLLERBUTTONUP,
    SDL_LASTEVENT = 0xFFFF,
};
enum {
    SDL_WINDOWEVENT_NONE, SDL_WINDOWEVENT_SHOWN, SDL_WINDOWEVENT_HIDDEN,
    SDL_WINDOWEVENT_EXPOSED, SDL_WINDOWEVENT_MOVED, SDL_WINDOWEVENT_RESIZED,
    SDL_WINDOWEVENT_SIZE_CHANGED, SDL_WINDOWEVENT_MINIMIZED, SDL_WINDOWEVENT_MAXIMIZED,
    SDL_WINDOWEVENT_RESTORED, SDL_WINDOWEVENT_ENTER, SDL_WINDOWEVENT_LEAVE,
    SDL_WINDOWEVENT_FOCUS_GAINED, SDL_WINDOWEVENT_FOCUS_LOST, SDL_WINDOWEVENT_CLOSE,
};
#define SDL_BUTTON_LEFT   1
#define SDL_BUTTON_MIDDLE 2
#define SDL_BUTTON_RIGHT  3
#define SDL_MOUSEWHEEL_NORMAL  0
#define SDL_MOUSEWHEEL_FLIPPED 1
#define SDL_PRESSED  1
#define SDL_RELEASED 0

typedef struct { int scancode; SDL_Keycode sym; Uint16 mod; Uint32 unused; } SDL_Keysym;
typedef struct { Uint32 type, timestamp, windowID; Uint8 state, repeat, padding2, padding3;
                 SDL_Keysym keysym; } SDL_KeyboardEvent;
typedef struct { Uint32 type, timestamp, windowID; char text[32]; } SDL_TextInputEvent;
typedef struct { Uint32 type, timestamp, windowID; Uint8 event, padding1, padding2, padding3;
                 Sint32 data1, data2; } SDL_WindowEvent;
typedef struct { Uint32 type, timestamp, windowID, which, state;
                 Sint32 x, y, xrel, yrel; } SDL_MouseMotionEvent;
typedef struct { Uint32 type, timestamp, windowID, which; Uint8 button, state, clicks, padding1;
                 Sint32 x, y; } SDL_MouseButtonEvent;
typedef struct { Uint32 type, timestamp, windowID, which; Sint32 x, y; Uint32 direction; } SDL_MouseWheelEvent;
typedef struct { Uint32 type, timestamp; Sint32 which; Uint8 axis, padding1, padding2, padding3;
                 Sint16 value; Uint16 padding4; } SDL_ControllerAxisEvent;
typedef struct { Uint32 type, timestamp; Sint32 which; Uint8 button, state, padding1, padding2; } SDL_ControllerButtonEvent;
typedef union SDL_Event {
    Uint32                    type;
    SDL_WindowEvent           window;
    SDL_KeyboardEvent         key;
    SDL_TextInputEvent        text;
    SDL_MouseMotionEvent      motion;
    SDL_MouseButtonEvent      button;
    SDL_MouseWheelEvent       wheel;
    SDL_ControllerAxisEvent   caxis;
    SDL_ControllerButtonEvent cbutton;
    Uint8                     padding[56];
} SDL_Event;
typedef enum { SDL_ADDEVENT, SDL_PEEKEVENT, SDL_GETEVENT } SDL_eventaction;
typedef int (SDLCALL *SDL_EventFilter)(void *userdata, SDL_Event *event);

static inline int  SDL_PollEvent(SDL_Event *e) { (void)e; return 0; }
static inline int  SDL_PushEvent(SDL_Event *e) { (void)e; return -1; }
static inline void SDL_PumpEvents(void) {}
static inline int  SDL_PeepEvents(SDL_Event *e, int n, SDL_eventaction a, Uint32 lo, Uint32 hi)
    { (void)e; (void)n; (void)a; (void)lo; (void)hi; return 0; }
static inline void SDL_AddEventWatch(SDL_EventFilter f, void *ud) { (void)f; (void)ud; }
static inline void SDL_DelEventWatch(SDL_EventFilter f, void *ud) { (void)f; (void)ud; }
static inline void SDL_StartTextInput(void) {}
static inline void SDL_StopTextInput(void) {}

/* ── Message boxes (SDL_messagebox.h): a Windows message box ─────────────── */

typedef struct SDL_Window SDL_Window;
enum {
    SDL_MESSAGEBOX_ERROR = 0x10, SDL_MESSAGEBOX_WARNING = 0x20, SDL_MESSAGEBOX_INFORMATION = 0x40,
};
enum {
    SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT = 1, SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT = 2,
};
typedef struct { Uint32 flags; int buttonid; const char *text; } SDL_MessageBoxButtonData;
typedef struct SDL_MessageBoxColorScheme SDL_MessageBoxColorScheme;
typedef struct {
    Uint32 flags;
    SDL_Window *window;
    const char *title, *message;
    int numbuttons;
    const SDL_MessageBoxButtonData *buttons;
    const SDL_MessageBoxColorScheme *colorScheme;
} SDL_MessageBoxData;
/* One button: OK.  Two: Yes (the Return-key default) and No. */
int SDL_ShowMessageBox(const SDL_MessageBoxData *data, int *buttonid);

/* ── Windows and renderers (SDL_video.h, SDL_render.h): none can be made ── */

typedef struct SDL_Renderer SDL_Renderer;
typedef struct SDL_Texture  SDL_Texture;
typedef struct SDL_RWops    SDL_RWops;
typedef struct { int x, y, w, h; } SDL_Rect;
typedef struct { Uint8 r, g, b, a; } SDL_Color;
typedef struct SDL_Surface { Uint32 flags; void *format; int w, h, pitch; void *pixels; } SDL_Surface;
typedef enum { SDL_BLENDMODE_NONE = 0, SDL_BLENDMODE_BLEND = 1 } SDL_BlendMode;

#define SDL_WINDOWPOS_UNDEFINED  0x1FFF0000
#define SDL_WINDOWPOS_CENTERED   0x2FFF0000
#define SDL_WINDOW_SHOWN         0x00000004u
#define SDL_WINDOW_HIDDEN        0x00000008u
#define SDL_WINDOW_RESIZABLE     0x00000020u
#define SDL_RENDERER_SOFTWARE      0x1u
#define SDL_RENDERER_ACCELERATED   0x2u
#define SDL_RENDERER_PRESENTVSYNC  0x4u
#define SDL_PIXELFORMAT_ARGB8888   0x16362004u
#define SDL_TEXTUREACCESS_STATIC    0
#define SDL_TEXTUREACCESS_STREAMING 1

static inline SDL_Window *SDL_CreateWindow(const char *t, int x, int y, int w, int h, Uint32 f)
    { (void)t; (void)x; (void)y; (void)w; (void)h; (void)f; return 0; }
static inline void   SDL_DestroyWindow(SDL_Window *w) { (void)w; }
static inline Uint32 SDL_GetWindowID(SDL_Window *w) { (void)w; return 0; }
static inline void   SDL_SetWindowTitle(SDL_Window *w, const char *t) { (void)w; (void)t; }
static inline void   SDL_SetWindowSize(SDL_Window *w, int x, int y) { (void)w; (void)x; (void)y; }
static inline void   SDL_SetWindowMinimumSize(SDL_Window *w, int x, int y) { (void)w; (void)x; (void)y; }
static inline void   SDL_ShowWindow(SDL_Window *w) { (void)w; }
static inline void   SDL_HideWindow(SDL_Window *w) { (void)w; }
static inline void   SDL_RaiseWindow(SDL_Window *w) { (void)w; }

static inline SDL_Renderer *SDL_CreateRenderer(SDL_Window *w, int i, Uint32 f)
    { (void)w; (void)i; (void)f; return 0; }
static inline void SDL_DestroyRenderer(SDL_Renderer *r) { (void)r; }
static inline int  SDL_GetRendererOutputSize(SDL_Renderer *r, int *w, int *h)
    { (void)r; if (w) *w = 0; if (h) *h = 0; return -1; }
static inline int  SDL_RenderSetLogicalSize(SDL_Renderer *r, int w, int h) { (void)r; (void)w; (void)h; return -1; }
static inline int  SDL_SetRenderDrawColor(SDL_Renderer *r, Uint8 cr, Uint8 g, Uint8 b, Uint8 a)
    { (void)r; (void)cr; (void)g; (void)b; (void)a; return -1; }
static inline int  SDL_SetRenderDrawBlendMode(SDL_Renderer *r, SDL_BlendMode m) { (void)r; (void)m; return -1; }
static inline int  SDL_RenderClear(SDL_Renderer *r) { (void)r; return -1; }
static inline int  SDL_RenderFillRect(SDL_Renderer *r, const SDL_Rect *rc) { (void)r; (void)rc; return -1; }
static inline int  SDL_RenderDrawLine(SDL_Renderer *r, int a, int b, int c, int d)
    { (void)r; (void)a; (void)b; (void)c; (void)d; return -1; }
static inline int  SDL_RenderCopy(SDL_Renderer *r, SDL_Texture *t, const SDL_Rect *s, const SDL_Rect *d)
    { (void)r; (void)t; (void)s; (void)d; return -1; }
static inline void SDL_RenderPresent(SDL_Renderer *r) { (void)r; }

static inline SDL_Texture *SDL_CreateTexture(SDL_Renderer *r, Uint32 f, int a, int w, int h)
    { (void)r; (void)f; (void)a; (void)w; (void)h; return 0; }
static inline SDL_Texture *SDL_CreateTextureFromSurface(SDL_Renderer *r, SDL_Surface *s)
    { (void)r; (void)s; return 0; }
static inline void SDL_DestroyTexture(SDL_Texture *t) { (void)t; }
static inline int  SDL_UpdateTexture(SDL_Texture *t, const SDL_Rect *r, const void *p, int pitch)
    { (void)t; (void)r; (void)p; (void)pitch; return -1; }
static inline int  SDL_SetTextureBlendMode(SDL_Texture *t, SDL_BlendMode m) { (void)t; (void)m; return -1; }
static inline int  SDL_SetTextureColorMod(SDL_Texture *t, Uint8 r, Uint8 g, Uint8 b)
    { (void)t; (void)r; (void)g; (void)b; return -1; }

static inline SDL_Surface *SDL_CreateRGBSurfaceWithFormat(Uint32 f, int w, int h, int d, Uint32 fmt)
    { (void)f; (void)w; (void)h; (void)d; (void)fmt; return 0; }
static inline void SDL_FreeSurface(SDL_Surface *s) { (void)s; }
static inline SDL_RWops *SDL_RWFromConstMem(const void *p, int n) { (void)p; (void)n; return 0; }

/* ── Mouse (SDL_mouse.h) ─────────────────────────────────────────────────── */

typedef struct SDL_Cursor SDL_Cursor;
typedef enum { SDL_SYSTEM_CURSOR_ARROW, SDL_SYSTEM_CURSOR_IBEAM, SDL_SYSTEM_CURSOR_WAIT,
               SDL_SYSTEM_CURSOR_CROSSHAIR, SDL_SYSTEM_CURSOR_WAITARROW,
               SDL_SYSTEM_CURSOR_SIZENWSE, SDL_SYSTEM_CURSOR_SIZENESW,
               SDL_SYSTEM_CURSOR_SIZEWE, SDL_SYSTEM_CURSOR_SIZENS } SDL_SystemCursor;
#define SDL_BUTTON(x)    (1u << ((x) - 1))
#define SDL_BUTTON_LMASK SDL_BUTTON(SDL_BUTTON_LEFT)
#define SDL_BUTTON_RMASK SDL_BUTTON(SDL_BUTTON_RIGHT)
static inline SDL_Cursor *SDL_CreateSystemCursor(SDL_SystemCursor c) { (void)c; return 0; }
static inline void   SDL_FreeCursor(SDL_Cursor *c) { (void)c; }
static inline void   SDL_SetCursor(SDL_Cursor *c) { (void)c; }
static inline Uint32 SDL_GetMouseState(int *x, int *y) { if (x) *x = 0; if (y) *y = 0; return 0; }

/* ── Game controllers (SDL_gamecontroller.h) ─────────────────────────────── */

typedef int SDL_GameControllerAxis;
typedef int SDL_GameControllerButton;
static inline const char *SDL_GameControllerGetStringForAxis(SDL_GameControllerAxis a) { (void)a; return 0; }
static inline const char *SDL_GameControllerGetStringForButton(SDL_GameControllerButton b) { (void)b; return 0; }
