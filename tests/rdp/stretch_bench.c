/*
 * stretch_bench.c - at a big window's size, is it faster to hand GDI the
 * finished picture or let it stretch a small one?  (On the Pi's own screen:
 * GDI's stretching draws nothing over Remote Desktop on PiXP.)
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }
static double now_ms(void) {
    static LARGE_INTEGER f; LARGE_INTEGER c;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart * 1000.0 / (double)f.QuadPart;
}
typedef struct { BITMAPINFOHEADER h; DWORD masks[3]; } Bmi;
static void bmi(Bmi *b, int w, int h) {
    memset(b, 0, sizeof *b);
    b->h.biSize = sizeof b->h; b->h.biWidth = w; b->h.biHeight = -h; b->h.biPlanes = 1;
    b->h.biBitCount = 32; b->h.biCompression = BI_RGB;
}
#define N 30
int main(void) {
    HINSTANCE inst = GetModuleHandleA(NULL);
    WNDCLASSA wc = { .lpfnWndProc = wndproc, .hInstance = inst, .lpszClassName = "sb" };
    RegisterClassA(&wc);
    const int W = 1280, H = 960;
    HWND hwnd = CreateWindowA("sb", "stretch_bench", WS_POPUP | WS_VISIBLE, 0, 0, W, H, NULL, NULL, inst, NULL);
    MSG msg;
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
    HDC dc = GetDC(hwnd);
    SetStretchBltMode(dc, COLORONCOLOR);
    uint32_t *big = malloc((size_t)W * H * 4), *small = malloc(256 * 240 * 4), *wide = malloc((size_t)W * 240 * 4);
    for (int i = 0; i < W * H; i++) big[i] = (uint32_t)i * 2654435761u;
    for (int i = 0; i < 256 * 240; i++) small[i] = (uint32_t)i * 2654435761u;
    for (int i = 0; i < W * 240; i++) wide[i] = (uint32_t)i * 2654435761u;
    Bmi b; double t0, t;

    bmi(&b, W, H); t0 = now_ms();
    for (int i = 0; i < N; i++) { SetDIBitsToDevice(dc, 0, 0, W, H, 0, 0, 0, H, big, (BITMAPINFO *)&b, DIB_RGB_COLORS); GdiFlush(); }
    t = now_ms() - t0; printf("SetDIBitsToDevice 1280x960 finished picture  %6.2f ms\n", t / N);

    bmi(&b, 256, 240); t0 = now_ms();
    for (int i = 0; i < N; i++) { StretchDIBits(dc, 0, 0, W, H, 0, 0, 256, 240, small, (BITMAPINFO *)&b, DIB_RGB_COLORS, SRCCOPY); GdiFlush(); }
    t = now_ms() - t0; printf("StretchDIBits 256x240 -> 1280x960             %6.2f ms\n", t / N);

    bmi(&b, W, 240); t0 = now_ms();
    for (int i = 0; i < N; i++) { StretchDIBits(dc, 0, 0, W, H, 0, 0, W, 240, wide, (BITMAPINFO *)&b, DIB_RGB_COLORS, SRCCOPY); GdiFlush(); }
    t = now_ms() - t0; printf("StretchDIBits 1280x240 -> 1280x960 (rows)     %6.2f ms\n", t / N);

    /* rows drawn 4 times each by SetDIBitsToDevice, 240 x 4 calls */
    bmi(&b, W, 1); t0 = now_ms();
    for (int i = 0; i < 5; i++) {
        for (int y = 0; y < 240; y++)
            for (int k = 0; k < 4; k++)
                SetDIBitsToDevice(dc, 0, y * 4 + k, W, 1, 0, 0, 0, 1, wide + (size_t)y * W, (BITMAPINFO *)&b, DIB_RGB_COLORS);
        GdiFlush();
    }
    t = now_ms() - t0; printf("SetDIBitsToDevice row by row, 960 calls        %6.2f ms\n", t / 5);
    fflush(stdout);
    ReleaseDC(hwnd, dc);
    DestroyWindow(hwnd);
    return 0;
}
