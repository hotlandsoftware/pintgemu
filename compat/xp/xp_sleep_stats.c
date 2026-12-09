/*
 * xp_sleep_stats.c - for GEMU_STATS (core/src/gemu_display_win32.c): every
 * Sleep() the exe makes goes through here (as __imp_Sleep, the pointer a
 * call to an imported Sleep loads), so the speed readout can tell how long
 * the emulator thread asked to sleep and how long it really slept.  Sleep
 * itself is done with SleepEx.  Built without link-time optimisation (see
 * the Makefile), like the other __imp_ shims.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* Read by gemu_display_win32.c; counting only while thread is set.
 * gemu_sleep_count is never reset: the frame skip asks whether the
 * emulator waited since the last frame (then it isn't behind). */
volatile DWORD    gemu_sleep_stats_thread;
volatile LONGLONG gemu_sleep_stats_asked_ms, gemu_sleep_stats_slept_qpc;
volatile LONG     gemu_sleep_stats_calls, gemu_sleep_count;

static void WINAPI xp_sleep(DWORD ms) {
    if (!gemu_sleep_stats_thread || GetCurrentThreadId() != gemu_sleep_stats_thread) {
        SleepEx(ms, FALSE);
        return;
    }
    LARGE_INTEGER t0, t1;
    QueryPerformanceCounter(&t0);
    SleepEx(ms, FALSE);
    QueryPerformanceCounter(&t1);
    gemu_sleep_stats_asked_ms += ms;
    gemu_sleep_stats_slept_qpc += t1.QuadPart - t0.QuadPart;
    gemu_sleep_stats_calls++;
    gemu_sleep_count++;
}
void *__imp_Sleep = (void *)xp_sleep;
