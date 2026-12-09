/*
 * SDL_keyboard.c - SDL_GetKeyFromName() and SDL_GetKeyName() for the key
 * codes in compat/SDL2/SDL.h: upstream's own table of SDL2's key names
 * (core/src/win32_keys.c, the Win32 window's), so key names in machines'
 * action tables and in gemu.ini mean the same as with SDL.
 */
#include <SDL2/SDL.h>
#include "gemu/video_win32.h"

SDL_Keycode SDL_GetKeyFromName(const char *name) { return gemu_win32_key_from_name(name); }
const char *SDL_GetKeyName(SDL_Keycode key)       { return gemu_win32_key_name(key); }
