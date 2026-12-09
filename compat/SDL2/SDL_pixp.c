/*
 * SDL_pixp.c - the SDL functions of compat/SDL2/SDL.h that do something:
 * timers and message boxes, on Win32.
 */
#include <SDL2/SDL.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

void SDL_Delay(Uint32 ms) { Sleep(ms); }

Uint32 SDL_GetTicks(void) {
    static DWORD start;
    static int started;
    if (!started) { start = GetTickCount(); started = 1; }
    return (Uint32)(GetTickCount() - start);
}

int SDL_ShowMessageBox(const SDL_MessageBoxData *data, int *buttonid) {
    if (!data) return -1;
    UINT type = data->flags & SDL_MESSAGEBOX_ERROR   ? MB_ICONERROR
              : data->flags & SDL_MESSAGEBOX_WARNING ? MB_ICONWARNING : MB_ICONINFORMATION;
    const SDL_MessageBoxButtonData *yes = NULL, *no = NULL;
    for (int i = 0; i < data->numbuttons; i++) {
        const SDL_MessageBoxButtonData *b = &data->buttons[i];
        if (!yes && (b->flags & SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT)) yes = b;
        else if (!no) no = b;
    }
    if (!yes) { yes = no; no = NULL; }
    if (no) type |= MB_YESNO;
    wchar_t title[256], text[1024];
    if (!MultiByteToWideChar(CP_UTF8, 0, data->title ? data->title : "GEMU", -1, title, 256))
        title[0] = 0;
    if (!MultiByteToWideChar(CP_UTF8, 0, data->message ? data->message : "", -1, text, 1024))
        text[0] = 0;
    int r = MessageBoxW(GetActiveWindow(), text, title, type | MB_SETFOREGROUND);
    if (buttonid)
        *buttonid = (r == IDNO && no) ? no->buttonid : yes ? yes->buttonid : -1;
    return 0;
}
