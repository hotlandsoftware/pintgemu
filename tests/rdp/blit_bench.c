/*
 * blit_bench.c - which way of putting a picture on the screen is fastest
 * here?  Opens a window and times each method drawing a changing NES-sized
 * picture (256x240) at 1x and 2x, printing ms per frame.  Run on the Pi's
 * own screen (Remote Desktop measures the network instead).
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    return DefWindowProcA(h, m, w, l);
}

static double now_ms(void) {
    static LARGE_INTEGER f;
    LARGE_INTEGER c;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart * 1000.0 / (double)f.QuadPart;
}

typedef struct { BITMAPINFOHEADER h; DWORD masks[3]; } Bmi;

static void make_bmi(Bmi *b, int w, int h, int bpp) {
    memset(b, 0, sizeof *b);
    b->h.biSize = sizeof(BITMAPINFOHEADER);
    b->h.biWidth = w;
    b->h.biHeight = -h;
    b->h.biPlanes = 1;
    b->h.biBitCount = (WORD)bpp;
    b->h.biCompression = bpp == 16 ? BI_BITFIELDS : BI_RGB;
    b->masks[0] = 0xF800; b->masks[1] = 0x07E0; b->masks[2] = 0x001F;
}

/* a picture that changes every frame (scrolling stripes) */
static void fill(void *p, int w, int h, int bpp, int t) {
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint32_t c = ((x + t) & 16) ? 0x5C94FC : ((y & 8) ? 0xC84C0C : 0x00A800);
            if (bpp == 16) ((uint16_t *)p)[y * w + x] = (uint16_t)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x1F));
            else ((uint32_t *)p)[y * w + x] = c;
        }
}

#define N 60

int main(void) {
    HINSTANCE inst = GetModuleHandleA(NULL);
    WNDCLASSA wc = { .lpfnWndProc = wndproc, .hInstance = inst, .lpszClassName = "blitbench",
                     .hCursor = LoadCursor(NULL, IDC_ARROW) };
    RegisterClassA(&wc);
    RECT r = { 0, 0, 512, 480 };
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    HWND hwnd = CreateWindowA("blitbench", "blit_bench", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40,
                              r.right - r.left, r.bottom - r.top, NULL, NULL, inst, NULL);
    MSG msg;
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
    HDC dc = GetDC(hwnd);
    int screen_bpp = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES);
    printf("screen: %dx%d, %d bits per pixel\n", GetSystemMetrics(SM_CXSCREEN),
           GetSystemMetrics(SM_CYSCREEN), screen_bpp);

    static uint8_t buf[512 * 480 * 4];
    printf("remote session: %d\n", GetSystemMetrics(SM_REMOTESESSION));
    {   /* 8-bit palette indices with the colours as the DIB's colour table */
        struct { BITMAPINFOHEADER h; RGBQUAD pal[256]; } b8;
        memset(&b8, 0, sizeof b8);
        b8.h.biSize = sizeof(BITMAPINFOHEADER);
        b8.h.biWidth = 256; b8.h.biHeight = -240; b8.h.biPlanes = 1; b8.h.biBitCount = 8;
        b8.h.biCompression = BI_RGB; b8.h.biClrUsed = 64;
        for (int i = 0; i < 64; i++) { b8.pal[i].rgbRed = (BYTE)(i * 4); b8.pal[i].rgbGreen = (BYTE)(255 - i * 4); b8.pal[i].rgbBlue = (BYTE)(i * 2); }
        double t = 0, t0;
        for (int i = 0; i < N; i++) {
            for (int y = 0; y < 240; y++) for (int x = 0; x < 256; x++) buf[y * 256 + x] = (uint8_t)(((x + i) >> 4) & 63);
            t0 = now_ms();
            SetDIBitsToDevice(dc, 0, 0, 256, 240, 0, 0, 0, 240, buf, (BITMAPINFO *)&b8, DIB_RGB_COLORS);
            GdiFlush();
            t += now_ms() - t0;
        }
        printf(" 8-bit SetDIBitsToDevice 1x      %6.2f ms\n", t / N);
        SetStretchBltMode(dc, COLORONCOLOR);
        t = 0;
        for (int i = 0; i < N; i++) {
            for (int y = 0; y < 240; y++) for (int x = 0; x < 256; x++) buf[y * 256 + x] = (uint8_t)(((x + i) >> 4) & 63);
            t0 = now_ms();
            StretchDIBits(dc, 0, 0, 512, 480, 0, 0, 256, 240, buf, (BITMAPINFO *)&b8, DIB_RGB_COLORS, SRCCOPY);
            GdiFlush();
            t += now_ms() - t0;
        }
        printf(" 8-bit StretchDIBits 1x->2x      %6.2f ms\n", t / N);
        t = 0;
        for (int i = 0; i < N; i++) {
            for (int y = 0; y < 240; y++) for (int x = 0; x < 256; x++) buf[y * 256 + x] = (uint8_t)(((x + i) >> 4) & 63);
            t0 = now_ms();
            StretchDIBits(dc, 0, 0, 768, 720 > 480 ? 480 : 720, 0, 0, 256, 160, buf, (BITMAPINFO *)&b8, DIB_RGB_COLORS, SRCCOPY);
            GdiFlush();
            t += now_ms() - t0;
        }
        printf(" 8-bit StretchDIBits 1x->3x      %6.2f ms (part)\n", t / N);
    }
    static const int bpps[2] = { 16, 32 };
    for (int bi = 0; bi < 2; bi++) {
        int bpp = bpps[bi];
        Bmi b1, b2;
        make_bmi(&b1, 256, 240, bpp);
        make_bmi(&b2, 512, 480, bpp);
        double t0, fill1 = 0, fill2 = 0;

        /* SetDIBitsToDevice 1x and 2x (what GEMU does now) */
        double t = 0;
        for (int i = 0; i < N; i++) {
            t0 = now_ms(); fill(buf, 256, 240, bpp, i); fill1 += now_ms() - t0;
            t0 = now_ms();
            SetDIBitsToDevice(dc, 0, 0, 256, 240, 0, 0, 0, 240, buf, (BITMAPINFO *)&b1, DIB_RGB_COLORS);
            GdiFlush();
            t += now_ms() - t0;
        }
        printf("%2d-bit SetDIBitsToDevice 1x      %6.2f ms\n", bpp, t / N);
        t = 0;
        for (int i = 0; i < N; i++) {
            t0 = now_ms(); fill(buf, 512, 480, bpp, i); fill2 += now_ms() - t0;
            t0 = now_ms();
            SetDIBitsToDevice(dc, 0, 0, 512, 480, 0, 0, 0, 480, buf, (BITMAPINFO *)&b2, DIB_RGB_COLORS);
            GdiFlush();
            t += now_ms() - t0;
        }
        printf("%2d-bit SetDIBitsToDevice 2x      %6.2f ms\n", bpp, t / N);

        /* StretchDIBits 1x -> 2x */
        SetStretchBltMode(dc, COLORONCOLOR);
        t = 0;
        for (int i = 0; i < N; i++) {
            fill(buf, 256, 240, bpp, i);
            t0 = now_ms();
            StretchDIBits(dc, 0, 0, 512, 480, 0, 0, 256, 240, buf, (BITMAPINFO *)&b1, DIB_RGB_COLORS, SRCCOPY);
            GdiFlush();
            t += now_ms() - t0;
        }
        printf("%2d-bit StretchDIBits 1x->2x      %6.2f ms\n", bpp, t / N);

        /* DIB section + BitBlt 2x, and StretchBlt 1x -> 2x */
        void *bits1 = NULL, *bits2 = NULL;
        HBITMAP s1 = CreateDIBSection(dc, (BITMAPINFO *)&b1, DIB_RGB_COLORS, &bits1, NULL, 0);
        HBITMAP s2 = CreateDIBSection(dc, (BITMAPINFO *)&b2, DIB_RGB_COLORS, &bits2, NULL, 0);
        HDC mem = CreateCompatibleDC(dc);
        if (s2 && bits2) {
            HGDIOBJ old = SelectObject(mem, s2);
            t = 0;
            for (int i = 0; i < N; i++) {
                fill(bits2, 512, 480, bpp, i);
                GdiFlush();
                t0 = now_ms();
                BitBlt(dc, 0, 0, 512, 480, mem, 0, 0, SRCCOPY);
                GdiFlush();
                t += now_ms() - t0;
            }
            printf("%2d-bit DIB section BitBlt 2x     %6.2f ms\n", bpp, t / N);
            SelectObject(mem, old);
        }
        if (s1 && bits1) {
            HGDIOBJ old = SelectObject(mem, s1);
            t = 0;
            for (int i = 0; i < N; i++) {
                fill(bits1, 256, 240, bpp, i);
                GdiFlush();
                t0 = now_ms();
                StretchBlt(dc, 0, 0, 512, 480, mem, 0, 0, 256, 240, SRCCOPY);
                GdiFlush();
                t += now_ms() - t0;
            }
            printf("%2d-bit DIB section StretchBlt 2x %6.2f ms\n", bpp, t / N);
            SelectObject(mem, old);
        }
        /* a device-format bitmap (CreateCompatibleBitmap) BitBlt 2x */
        HBITMAP cb = CreateCompatibleBitmap(dc, 512, 480);
        if (cb) {
            HGDIOBJ old = SelectObject(mem, cb);
            t = 0;
            for (int i = 0; i < N; i++) {
                fill(buf, 512, 480, bpp, i);
                SetDIBits(mem, cb, 0, 480, buf, (BITMAPINFO *)&b2, DIB_RGB_COLORS);
                t0 = now_ms();
                BitBlt(dc, 0, 0, 512, 480, mem, 0, 0, SRCCOPY);
                GdiFlush();
                t += now_ms() - t0;
            }
            printf("%2d-bit compatible bitmap BitBlt  %6.2f ms (plus SetDIBits)\n", bpp, t / N);
            SelectObject(mem, old);
            DeleteObject(cb);
        }
        DeleteDC(mem);
        if (s1) DeleteObject(s1);
        if (s2) DeleteObject(s2);
        printf("%2d-bit (making the picture: 1x %.2f ms, 2x %.2f ms)\n", bpp, fill1 / N, fill2 / N);
        fflush(stdout);
    }
    ReleaseDC(hwnd, dc);
    DestroyWindow(hwnd);
    return 0;
}
