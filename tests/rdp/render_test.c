/*
 * render_test.c - which ways of drawing a frame work on this display (the
 * Pi's own screen vs. a Remote Desktop session)?
 *
 * Draws one 64x32 test picture (colour bars, a white arrow pointing UP,
 * a checkerboard, and a red bar moving left to right) in six panels, each
 * scaled up 4x a different way:
 *
 *   A  StretchDIBits, 32-bit top-down, COLORONCOLOR   <- what GEMU does now
 *   B  StretchDIBits, 32-bit bottom-up
 *   C  StretchDIBits, 24-bit bottom-up
 *   D  SetDIBitsToDevice, 32-bit top-down, 1:1 (no scaling)
 *   E  DIB section + StretchBlt
 *   F  StretchDIBits, 32-bit top-down, HALFTONE
 *
 * Panels are redrawn every 50 ms straight to the window (GetDC), as GEMU
 * does, so the bar should move.  Press P to switch to redrawing through
 * WM_PAINT instead (InvalidateRect), and P again to go back.  The title bar
 * shows the mode; the text at the bottom shows what the display driver says
 * it can do.
 *
 * A panel is right if: the bars read red, green, blue, white left to right,
 * the arrow points up, and the red bar moves.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define FW 64
#define FH 32
#define SCALE 4
#define PW (FW * SCALE)
#define PH (FH * SCALE)
#define GAP 24

static uint32_t frame[FW * FH];          /* 0x00RRGGBB, top row first */
static unsigned char frame24[FH * FW * 3 + FH * 4];
static int tick;
static bool via_paint;
static char caps_text[512];
static HBITMAP dib_section;
static void *dib_bits;

static void make_frame(void) {
    static const uint32_t bars[4] = { 0xFF0000, 0x00FF00, 0x0000FF, 0xFFFFFF };
    for (int y = 0; y < FH; y++)
        for (int x = 0; x < FW; x++) {
            uint32_t c;
            if (y < 8)       c = bars[x / 16];                         /* colour bars */
            else if (x < 32) c = ((x / 4 + y / 4) & 1) ? 0x808080 : 0x202020; /* checker */
            else             c = 0x000000;
            /* an arrow pointing up, in the right half */
            int ax = x - 48, ay = y - 10;
            if (ay >= 0 && ay < 8 && ax >= -ay && ax <= ay) c = 0xFFFFFF;
            if (ay >= 8 && ay < 18 && ax >= -2 && ax <= 2)  c = 0xFFFFFF;
            /* the moving bar */
            if (y >= 28 && x == tick % FW) c = 0xFF0000;
            frame[y * FW + x] = c;
        }
    /* the same picture as 24-bit bottom-up rows (each padded to 4 bytes) */
    int stride = (FW * 3 + 3) & ~3;
    for (int y = 0; y < FH; y++) {
        unsigned char *row = frame24 + (FH - 1 - y) * stride;
        for (int x = 0; x < FW; x++) {
            uint32_t c = frame[y * FW + x];
            row[x * 3 + 0] = c & 0xFF;
            row[x * 3 + 1] = (c >> 8) & 0xFF;
            row[x * 3 + 2] = (c >> 16) & 0xFF;
        }
    }
}

static BITMAPINFO bmi32(int height) {
    BITMAPINFO b = { .bmiHeader = {
        .biSize = sizeof(BITMAPINFOHEADER), .biWidth = FW, .biHeight = height,
        .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB } };
    return b;
}

static void panel_pos(int i, int *x, int *y) {
    *x = GAP + (i % 3) * (PW + GAP);
    *y = GAP + (i / 3) * (PH + GAP + 16);
}

static void draw_panels(HDC dc) {
    static const char *names[6] = {
        "A StretchDIBits 32 top-down", "B StretchDIBits 32 bottom-up",
        "C StretchDIBits 24 bottom-up", "D SetDIBitsToDevice 1:1",
        "E DIB section + StretchBlt", "F StretchDIBits HALFTONE",
    };
    static uint32_t flipped[FW * FH];
    for (int y = 0; y < FH; y++) memcpy(&flipped[(FH - 1 - y) * FW], &frame[y * FW], FW * 4);

    SetBkColor(dc, RGB(0, 0, 0));
    SetTextColor(dc, RGB(255, 255, 255));
    for (int i = 0; i < 6; i++) {
        int x, y;
        panel_pos(i, &x, &y);
        TextOutA(dc, x, y - 16, names[i], (int)strlen(names[i]));
        BITMAPINFO td = bmi32(-FH), bu = bmi32(FH);
        SetStretchBltMode(dc, COLORONCOLOR);
        switch (i) {
        case 0: StretchDIBits(dc, x, y, PW, PH, 0, 0, FW, FH, frame, &td, DIB_RGB_COLORS, SRCCOPY); break;
        case 1: StretchDIBits(dc, x, y, PW, PH, 0, 0, FW, FH, flipped, &bu, DIB_RGB_COLORS, SRCCOPY); break;
        case 2: {
            BITMAPINFO b = bu;
            b.bmiHeader.biBitCount = 24;
            StretchDIBits(dc, x, y, PW, PH, 0, 0, FW, FH, frame24, &b, DIB_RGB_COLORS, SRCCOPY);
            break;
        }
        case 3: SetDIBitsToDevice(dc, x, y, FW, FH, 0, 0, 0, FH, frame, &td, DIB_RGB_COLORS); break;
        case 4: {
            memcpy(dib_bits, frame, sizeof(frame));
            GdiFlush();
            HDC mem = CreateCompatibleDC(dc);
            HGDIOBJ old = SelectObject(mem, dib_section);
            StretchBlt(dc, x, y, PW, PH, mem, 0, 0, FW, FH, SRCCOPY);
            SelectObject(mem, old);
            DeleteDC(mem);
            break;
        }
        case 5:
            SetStretchBltMode(dc, HALFTONE);
            SetBrushOrgEx(dc, 0, 0, NULL);
            StretchDIBits(dc, x, y, PW, PH, 0, 0, FW, FH, frame, &td, DIB_RGB_COLORS, SRCCOPY);
            break;
        }
    }
    int x, y;
    panel_pos(3, &x, &y);
    RECT r = { GAP, y + PH + 12, GAP + 3 * (PW + GAP), y + PH + 80 };
    DrawTextA(dc, caps_text, -1, &r, DT_LEFT | DT_WORDBREAK);
}

static void set_title(HWND w) {
    SetWindowTextA(w, via_paint ? "render test - via WM_PAINT (P: direct)"
                                : "render test - direct GetDC, like GEMU (P: WM_PAINT)");
}

static LRESULT CALLBACK wndproc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_TIMER:
        tick++;
        make_frame();
        if (via_paint) InvalidateRect(w, NULL, FALSE);
        else { HDC dc = GetDC(w); draw_panels(dc); ReleaseDC(w, dc); }
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        draw_panels(dc);
        EndPaint(w, &ps);
        return 0;
    }
    case WM_ERASEBKGND: {
        RECT r;
        GetClientRect(w, &r);
        FillRect((HDC)wp, &r, GetStockObject(BLACK_BRUSH));
        return 1;
    }
    case WM_KEYDOWN:
        if (wp == 'P') { via_paint = !via_paint; set_title(w); InvalidateRect(w, NULL, TRUE); }
        if (wp == VK_ESCAPE) DestroyWindow(w);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(w, m, wp, lp);
}

int main(void) {
    HDC screen = GetDC(NULL);
    int bpp = GetDeviceCaps(screen, BITSPIXEL) * GetDeviceCaps(screen, PLANES);
    int rc = GetDeviceCaps(screen, RASTERCAPS);
    snprintf(caps_text, sizeof(caps_text),
             "Display: %dx%d, %d bits/pixel, remote session: %s.  "
             "Driver can: StretchDIBits %s, SetDIBitsToDevice %s, StretchBlt %s, "
             "bitmaps over 64K %s, palette %s.",
             GetDeviceCaps(screen, HORZRES), GetDeviceCaps(screen, VERTRES), bpp,
             GetSystemMetrics(SM_REMOTESESSION) ? "YES" : "no",
             rc & RC_STRETCHDIB ? "yes" : "NO", rc & RC_DIBTODEV ? "yes" : "NO",
             rc & RC_STRETCHBLT ? "yes" : "NO", rc & RC_BITMAP64 ? "yes" : "no",
             rc & RC_PALETTE ? "yes" : "no");
    printf("%s\n", caps_text);
    ReleaseDC(NULL, screen);

    BITMAPINFO td = bmi32(-FH);
    dib_section = CreateDIBSection(NULL, &td, DIB_RGB_COLORS, &dib_bits, NULL, 0);
    make_frame();

    WNDCLASSA wc = { .lpfnWndProc = wndproc, .hInstance = GetModuleHandleA(NULL),
                     .hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW),
                     .lpszClassName = "RenderTest" };
    RegisterClassA(&wc);
    RECT r = { 0, 0, GAP + 3 * (PW + GAP), 2 * (PH + GAP + 16) + 100 };
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    HWND w = CreateWindowA("RenderTest", "", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                           CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
                           NULL, NULL, wc.hInstance, NULL);
    set_title(w);
    SetTimer(w, 1, 50, NULL);
    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return 0;
}
