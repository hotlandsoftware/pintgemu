/*
 * mem_bench.c - how fast are the ways of filling a scaled picture's rows on
 * this machine?  memcpy (the C runtime's), a plain loop of words, and a
 * per-pixel fill, over a strip that stays in the cache.  MB/s each.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static double now_ms(void) {
    static LARGE_INTEGER f;
    LARGE_INTEGER c;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart * 1000.0 / (double)f.QuadPart;
}

static void __attribute__((noinline)) copy_words(uint32_t *restrict d, const uint32_t *restrict s, size_t n) {
    for (size_t i = 0; i < n; i++) d[i] = s[i];
}

static void __attribute__((noinline)) fill_runs(uint32_t *restrict o, const uint8_t *in, const uint32_t *pal,
                                                const uint8_t *run, int n) {
    for (int sx = 0; sx < n; sx++) {
        uint32_t c = pal[in[sx]];
        for (int k = run[sx]; k; k--) *o++ = c;
    }
}

static void __attribute__((noinline)) fill_xmap(uint32_t *restrict o, const uint8_t *in, const uint32_t *pal,
                                                const int *xmap, int w) {
    for (int dx = 0; dx < w; dx++) o[dx] = pal[in[xmap[dx]]];
}

int main(void) {
    enum { W = 1280, ROWS = 32, REPS = 200 };
    static uint32_t strip[W * ROWS], pal[256];
    static uint8_t in[256], run[256];
    static int xmap[W];
    for (int i = 0; i < 256; i++) { pal[i] = 0x10101u * i; in[i] = (uint8_t)(i * 7); run[i] = 5; }
    for (int i = 0; i < W; i++) xmap[i] = i * 256 / W;
    size_t row = W * 4;
    double t0, t;

    t0 = now_ms();
    for (int r = 0; r < REPS; r++)
        for (int y = 1; y < ROWS; y++) memcpy(strip + y * W, strip + (y - 1) * W, row);
    t = now_ms() - t0;
    printf("memcpy a row          %7.0f MB/s\n", (double)REPS * (ROWS - 1) * row / 1e3 / t);

    t0 = now_ms();
    for (int r = 0; r < REPS; r++)
        for (int y = 1; y < ROWS; y++) copy_words(strip + y * W, strip + (y - 1) * W, W);
    t = now_ms() - t0;
    printf("word loop a row       %7.0f MB/s\n", (double)REPS * (ROWS - 1) * row / 1e3 / t);

    t0 = now_ms();
    for (int r = 0; r < REPS; r++)
        for (int y = 0; y < ROWS; y++) fill_runs(strip + y * W, in, pal, run, 256);
    t = now_ms() - t0;
    printf("fill by runs (5x)     %7.0f MB/s\n", (double)REPS * ROWS * row / 1e3 / t);

    t0 = now_ms();
    for (int r = 0; r < REPS; r++)
        for (int y = 0; y < ROWS; y++) fill_xmap(strip + y * W, in, pal, xmap, W);
    t = now_ms() - t0;
    printf("fill by column map    %7.0f MB/s\n", (double)REPS * ROWS * row / 1e3 / t);
    return 0;
}
