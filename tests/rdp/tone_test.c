/*
 * tone_test.c - does the sound crackle with a perfectly clean signal?
 * Plays a sine wave several ways (rate, buffer size and count), each at
 * its own pitch, rising, with a pause between, and prints what each was and
 * how the device handed buffers back.  Whichever way plays clean is how GEMU
 * should feed this device.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int rate, frames, nbufs; double hz; const char *what; } Config;

static const Config configs[] = {
    { 44100, 1024,  8, 440.0, "44100 Hz, 8 buffers of 1024 (186 ms in all)" },
    { 44100, 1024,  4, 523.3, "44100 Hz, 4 buffers of 1024 (93 ms in all)" },
    { 44100, 2048,  4, 659.3, "44100 Hz, 4 buffers of 2048 (186 ms in all)" },
    { 44100,  512, 16, 784.0, "44100 Hz, 16 buffers of 512 (186 ms in all)" },
};

static double now_ms(void) {
    static LARGE_INTEGER f;
    LARGE_INTEGER c;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart * 1000.0 / (double)f.QuadPart;
}

static void play(int n, const Config *c, double secs) {
    HANDLE ev = CreateEventW(NULL, FALSE, FALSE, NULL);
    WAVEFORMATEX fmt = { .wFormatTag = WAVE_FORMAT_PCM, .nChannels = 1, .nSamplesPerSec = (DWORD)c->rate,
                         .wBitsPerSample = 16, .nBlockAlign = 2, .nAvgBytesPerSec = (DWORD)c->rate * 2 };
    HWAVEOUT wo;
    MMRESULT mr = waveOutOpen(&wo, WAVE_MAPPER, &fmt, (DWORD_PTR)ev, 0, CALLBACK_EVENT);
    printf("tone %d (%.0f Hz): %s\n", n, c->hz, c->what);
    if (mr != MMSYSERR_NOERROR) { printf("  waveOutOpen failed: %u\n", (unsigned)mr); fflush(stdout); return; }
    WAVEHDR *h = calloc((size_t)c->nbufs, sizeof *h);
    int16_t *pcm = calloc((size_t)c->nbufs * c->frames, sizeof *pcm);
    double phase = 0, step = 2.0 * 3.14159265358979 * c->hz / c->rate;
    long total = (long)(secs * c->rate), made = 0;
    int dry = 0, completions = 0;
    double last = now_ms(), max_gap = 0;
    for (int i = 0; i < c->nbufs; i++) {
        h[i].lpData = (LPSTR)(pcm + (size_t)i * c->frames);
        h[i].dwBufferLength = (DWORD)c->frames * 2;
        waveOutPrepareHeader(wo, &h[i], sizeof h[i]);
    }
    for (int i = 0; i < c->nbufs; i++) {
        for (int k = 0; k < c->frames; k++) { pcm[(size_t)i * c->frames + k] = (int16_t)(sin(phase) * 9000.0); phase += step; }
        made += c->frames;
        waveOutWrite(wo, &h[i], sizeof h[i]);
    }
    while (made < total) {
        WaitForSingleObject(ev, 50);
        int done = 0;
        for (int i = 0; i < c->nbufs; i++) if (h[i].dwFlags & WHDR_DONE) done++;
        if (!done) continue;
        double t = now_ms();
        if (t - last > max_gap) max_gap = t - last;
        last = t;
        if (done == c->nbufs) dry++;
        for (int i = 0; i < c->nbufs && made < total; i++) {
            if (!(h[i].dwFlags & WHDR_DONE)) continue;
            completions++;
            for (int k = 0; k < c->frames; k++) { pcm[(size_t)i * c->frames + k] = (int16_t)(sin(phase) * 9000.0); phase += step; }
            if (phase > 1e6) phase = fmod(phase, 2.0 * 3.14159265358979);
            made += c->frames;
            h[i].dwFlags &= ~WHDR_DONE;
            waveOutWrite(wo, &h[i], sizeof h[i]);
        }
    }
    for (;;) {   /* let it finish */
        int done = 0;
        for (int i = 0; i < c->nbufs; i++) if (h[i].dwFlags & WHDR_DONE) done++;
        if (done == c->nbufs) break;
        Sleep(10);
    }
    printf("  longest gap between buffers back %.1f ms, all back at once %d times\n", max_gap, dry);
    fflush(stdout);
    waveOutReset(wo);
    for (int i = 0; i < c->nbufs; i++) waveOutUnprepareHeader(wo, &h[i], sizeof h[i]);
    waveOutClose(wo);
    CloseHandle(ev);
    free(h);
    free(pcm);
}

int main(int argc, char **argv) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    timeBeginPeriod(1);
    double secs = argc > 1 ? atof(argv[1]) : 6.0;
    for (int i = 0; i < (int)(sizeof configs / sizeof *configs); i++) {
        play(i + 1, &configs[i], secs);
        Sleep(1500);
    }
    timeEndPeriod(1);
    return 0;
}
