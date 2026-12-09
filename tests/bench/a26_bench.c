/*
 * a26_bench.c - how fast the Atari 2600 core runs on this machine, with no
 * window, no sound out and no waiting: only the emulation GEMU does per
 * frame (the picture built for the window included).
 *
 *   a26_bench [FRAMES] ROM...      (default 1200 frames, 20 s of 2600 time)
 *
 * Prints per ROM the milliseconds of CPU time one frame took on average
 * (the 2600 needs one every 16.7 ms), the slowest stretch of 60 frames,
 * and the frames per second it could reach.  Then the same frames again
 * under a sampling profile (core/src/pixp_profile.c), named from
 * a26_bench.sym next to the exe, all of it written to a26_profile.txt.
 * Built from the same objects as gemu.exe, with upstream's
 * machine_atari2600.c compiled in here, as its own tests/atari2600_core.c
 * does.
 */
#include "../../hardware/machine/mos/machine_atari2600.c"
#include <windows.h>
#include "pixp_profile.h"

static void discard(void *ud, const float *samples, size_t frames) {
    (void)ud; (void)samples; (void)frames;
}

static double thread_ms(void) {
    FILETIME c, e, k, u;
    GetThreadTimes(GetCurrentThread(), &c, &e, &k, &u);
    ULARGE_INTEGER kk = { .LowPart = k.dwLowDateTime, .HighPart = k.dwHighDateTime };
    ULARGE_INTEGER uu = { .LowPart = u.dwLowDateTime, .HighPart = u.dwHighDateTime };
    return (double)(kk.QuadPart + uu.QuadPart) / 1e4;
}

static double wall_ms(void) {
    static LARGE_INTEGER f;
    LARGE_INTEGER t;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1e3 / (double)f.QuadPart;
}

/* How fast this processor is at plain work, to compare with other machines:
 * a chain of dependent integer operations, and walks through memory that
 * fits in the cache and memory that doesn't.  ns per step. */
static double calib_ns(int kind) {
    enum { SMALL = 16 * 1024, BIG = 32 * 1024 * 1024 };
    static uint32_t *mem;
    uint32_t n = kind == 0 ? 50000000u : 5000000u, x = 1;
    if (kind && !mem) {
        mem = malloc(BIG);
        if (!mem) return 0;
    }
    if (kind) {   /* a random cycle through the first `size` bytes */
        uint32_t words = (kind == 1 ? SMALL : BIG) / 4, r = 12345;
        for (uint32_t i = 0; i < words; i++) mem[i] = i;
        for (uint32_t i = words - 1; i > 0; i--) {
            r = r * 1103515245u + 12345u;
            uint32_t j = (r >> 8) % (i + 1), t = mem[i];
            mem[i] = mem[j]; mem[j] = t;
        }
    }
    double t0 = wall_ms();
    if (kind == 0) for (uint32_t i = 0; i < n; i++) x = (x ^ i) + (x >> 3);
    else           for (uint32_t i = 0; i < n; i++) x = mem[x];
    double t = wall_ms() - t0;
    if (x == 0xDEADBEEF) printf(" ");   /* keep the result */
    return t * 1e6 / n;
}

/* The kinds of work an emulator leans on, each timed alone (ns per step),
 * to catch one this system does far slower than it should (a trap into
 * the kernel for every one, say): reads at odd addresses, 64-bit
 * arithmetic, floating point, calls through a pointer. */
static uint32_t xs_seed = 1;
static uint32_t step_fn(uint32_t x) { return (x ^ xs_seed) + (x >> 3); }
static uint32_t (*volatile step_ptr)(uint32_t) = step_fn;

static double kind_ns(int kind) {
    static uint8_t buf[4096 + 16];
    const uint32_t n = 5000000u;
    uint32_t x = 1;
    uint64_t q = 1;
    float f = 1.0f;
    for (int i = 0; i < (int)sizeof buf; i++) buf[i] = (uint8_t)(i * 7);
    double t0 = wall_ms();
    switch (kind) {
    case 0:   /* aligned 32-bit reads */
        for (uint32_t i = 0; i < n; i++) { uint32_t v; memcpy(&v, buf + ((x & 1023u) << 2), 4); x += v | 1u; }
        break;
    case 1:   /* the same, one byte off */
        for (uint32_t i = 0; i < n; i++) { uint32_t v; memcpy(&v, buf + 1 + ((x & 1023u) << 2), 4); x += v | 1u; }
        break;
    case 2:   /* 64-bit add and compare */
        for (uint32_t i = 0; i < n; i++) { q += (q >> 7) + i; if (q > 0xFFFFFFFFFFull) q &= 0xFFFFFF; }
        x = (uint32_t)q;
        break;
    case 3:   /* float multiply-add */
        for (uint32_t i = 0; i < n; i++) f = f * 0.999f + (float)(i & 7u);
        x = (uint32_t)(f * 1000.0f);
        break;
    case 4:   /* call through a function pointer */
        for (uint32_t i = 0; i < n; i++) x = step_ptr(x);
        break;
    }
    double t = wall_ms() - t0;
    if (x == 0xDEADBEEF) printf(" ");
    return t * 1e6 / n;
}

/* Game Reset to start, then the joystick and fire in a changing pattern */
static uint32_t script(int f) {
    if (f < 30) return 0;
    if (f < 40) return GEMU_ACTION(A26_ACT_RESET);
    uint32_t h = 0;
    static const int dirs[] = { A26_ACT_P1_RIGHT, A26_ACT_P1_UP, A26_ACT_P1_LEFT,
                                A26_ACT_P1_DOWN, A26_ACT_P1_RIGHT, A26_ACT_P1_RIGHT };
    if ((f / 45) % 7 != 3) h |= GEMU_ACTION(dirs[(f / 45) % 6]);
    if ((f % 37) < 6) h |= GEMU_ACTION(A26_ACT_P1_FIRE);
    return h;
}

int main(int argc, char **argv) {
    int a = 1, frames = 1200;
    if (argc > 1 && atoi(argv[1]) > 0) { frames = atoi(argv[1]); a = 2; }
    if (a >= argc) {
        fprintf(stderr, "usage: a26_bench [FRAMES] ROM...\n");
        return 2;
    }
    _putenv("SDL_AUDIODRIVER=dummy");
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    printf("processor: %.2f ns per arithmetic step, %.2f ns per cached read, %.2f ns per memory read\n",
           calib_ns(0), calib_ns(1), calib_ns(2));
    printf("  read %.2f ns, read at an odd address %.2f ns, 64-bit step %.2f ns, "
           "float step %.2f ns, call %.2f ns\n",
           kind_ns(0), kind_ns(1), kind_ns(2), kind_ns(3), kind_ns(4));
    /* first timed alone, then again with the profile watching */
    int first = a;
    for (int pass = 0; pass < 2; pass++)
    for (a = first; a < argc; a++) {
        MosConfig c;
        memset(&c, 0, sizeof c);
        c.machine = MOS_MACHINE_ATARI2600;
        c.cpu = MOS_CPU_6507;
        c.display_type = GEMU_DISPLAY_NONE;
        c.sound = MOS_SOUND_TIA;
        c.cart_path = argv[a];
        c.a2600_ports[0] = A2600_CTRL_CX40;
        c.a2600_ports[1] = A2600_CTRL_NONE;
        Atari2600State *s = atari2600_create(&c);
        if (!s) { fprintf(stderr, "%s: can't load\n", argv[a]); continue; }
        if (s->tia.sound.dev)
            gemu_mixer_set_output(s->core->machine, TIA_SOUND_RATE, 1, discard, NULL);
        double cpu0 = thread_ms(), wall0 = wall_ms(), worst = 0, mark = cpu0;
        for (int f = 0; f < frames; f++) {
            s->held = script(f);
            update_tia_inputs(s);
            a26_frame(s);
            if (f % 60 == 59) {
                double now = thread_ms();
                if ((now - mark) / 60 > worst) worst = (now - mark) / 60;
                mark = now;
            }
        }
        double cpu = (thread_ms() - cpu0) / frames, wall = (wall_ms() - wall0) / frames;
        const char *name = strrchr(argv[a], '\\');
        name = name ? name + 1 : argv[a];
        if (pass == 0)
            printf("%-32s %6.2f ms/frame CPU (worst second %6.2f), %6.2f wall: %5.1f fps possible\n",
                   name, cpu, worst, wall, 1000.0 / wall);
        atari2600_destroy(s);
        if (pass == 0 && a == argc - 1 && !pixp_profile_start())
            break;
    }
    FILE *all = fopen("a26_profile.txt", "w");
    pixp_profile_report(stdout, 15, all);
    pixp_profile_stop();
    if (all) { fclose(all); printf("(all of it in a26_profile.txt)\n"); }
    return 0;
}
