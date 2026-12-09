/*
 * pc_bench.c - how fast the IBM 5150 core runs on this machine, with no
 * window, no sound out and no waiting.
 *
 *   pc_bench [FRAMES] ROMDIR DISKDIR     (default 2400 frames, 40 s of PC time)
 *
 * Boots DOS 3.30 (256K, CGA) from copies of DISKDIR's DISK01.IMG and
 * DISK02.IMG, types through the date and time, then has GW-BASIC draw in
 * each CGA mode.  Prints the milliseconds a frame took on average, by the
 * wall clock (the PC needs one every 16.7 ms), for the emulation alone and
 * for the picture the window is given (cga_render_px: drawn every frame here,
 * where the window only has it drawn when it changed), then the same
 * frames again under a sampling profile (core/src/pixp_profile.c), named
 * from pc_bench.sym next to the exe, all of it written to pc_profile.txt.
 * Built from the same objects as gemu.exe, with upstream's
 * machine_ibm5150.c compiled in here.
 */
#include "../../hardware/machine/x86/machine_ibm5150.c"
#include <windows.h>
#include "pixp_profile.h"

static void discard(void *ud, const float *samples, size_t frames) {
    (void)ud; (void)samples; (void)frames;
}

/* wall time (the thread's own CPU time only counts in 15.6 ms steps) */
static double wall_ms(void) {
    static LARGE_INTEGER f;
    LARGE_INTEGER t;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1e3 / (double)f.QuadPart;
}

static unsigned scan_of(char ch) {
    static const char *rows[] = { "1234567890-=", "qwertyuiop[]", "asdfghjkl;'`", "zxcvbnm,./" };
    static const unsigned base[] = { 0x02, 0x10, 0x1E, 0x2C };
    static const char *shifted[] = { "!@#$%^&*()_+", "QWERTYUIOP{}", "ASDFGHJKL:\"~", "ZXCVBNM<>?" };
    if (ch == ' ') return 0x39;
    if (ch == '\n') return 0x1C;
    for (int r = 0; r < 4; r++) {
        const char *p = strchr(rows[r], ch);
        if (p) return base[r] + (unsigned)(p - rows[r]);
        p = strchr(shifted[r], ch);
        if (p) return 0x80 | (base[r] + (unsigned)(p - shifted[r]));
    }
    return 0x39;
}
static void type(Ibm5150State *s, const char *t) {
    for (; *t; t++) {
        unsigned c = scan_of(*t);
        if (c & 0x80) kb_queue(s, 0x2A);
        kb_queue(s, (uint8_t)(c & 0x7F));
        kb_queue(s, (uint8_t)((c & 0x7F) | 0x80));
        if (c & 0x80) kb_queue(s, 0xAA);
    }
}
static const struct { int frame; const char *text; } script[] = {
    { 1300, "\n" }, { 1400, "\n" },
    { 1500, "b:gwbasic\n" },
    { 1900, "screen 1:color 1,0:circle(160,100),80,2:line(0,0)-(319,199),3\n" },
    { 2050, "screen 2:line(0,0)-(639,199):circle(320,100),200\n" },
    { 2200, "screen 0:width 80:for i=1 to 3000:print i;:next\n" },
};

int main(int argc, char **argv) {
    int a = 1, frames = 2400;
    if (argc > 1 && atoi(argv[1]) > 0) { frames = atoi(argv[1]); a = 2; }
    if (a + 1 >= argc) {
        fprintf(stderr, "usage: pc_bench [FRAMES] ROMDIR DISKDIR\n");
        return 2;
    }
    _putenv("SDL_AUDIODRIVER=dummy");
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    static char bios[MAX_PATH], basic[MAX_PATH], src[MAX_PATH];
    snprintf(bios, sizeof bios, "%s\\BIOS_IBM5150_27OCT82_1501476_U33.bin", argv[a]);
    snprintf(basic, sizeof basic, "%s\\ibm-basic-1.00.rom", argv[a]);
    for (int pass = 0; pass < 2; pass++) {
        snprintf(src, sizeof src, "%s\\DISK01.IMG", argv[a + 1]);
        CopyFileA(src, "pc_a.img", FALSE);
        snprintf(src, sizeof src, "%s\\DISK02.IMG", argv[a + 1]);
        CopyFileA(src, "pc_b.img", FALSE);
        SetFileAttributesA("pc_a.img", FILE_ATTRIBUTE_NORMAL);
        SetFileAttributesA("pc_b.img", FILE_ATTRIBUTE_NORMAL);
        if (pass == 0 && (!gemu_drive_add("file=pc_a.img,if=floppy,index=0,format=raw") ||
                          !gemu_drive_add("file=pc_b.img,if=floppy,index=1,format=raw")))
            return 1;
        X86Config c;
        memset(&c, 0, sizeof c);
        c.machine = X86_MACHINE_IBM5150;
        c.vga = X86_VGA_CGA;
        c.ram_size = 256 * 1024;
        c.roms[0] = (X86RomLoad){ bios, "bios" };
        c.roms[1] = (X86RomLoad){ basic, "basic" };
        c.n_roms = 2;
        c.display_type = GEMU_DISPLAY_NONE;
        Ibm5150State *s = ibm5150_create(&c);
        if (!s) { fprintf(stderr, "can't start the PC\n"); return 1; }
        gemu_mixer_set_output(s->machine, 48000, 1, discard, NULL);
        double emu = 0, pic = 0, worst = 0;
        for (int f = 0; f < frames; f++) {
            for (size_t i = 0; i < sizeof script / sizeof *script; i++)
                if (script[i].frame == f) type(s, script[i].text);
            double t0 = wall_ms();
            run_frame(s);
            double t1 = wall_ms();
            static uint8_t px[IBM5150_CGA_FB_W * IBM5150_CGA_FB_H];   /* what the window gets */
            cga_render_px(s->cga, px, IBM5150_CGA_FB_W, IBM5150_CGA_FB_H, cgafont8x8);
            double t2 = wall_ms();
            emu += t1 - t0;
            pic += t2 - t1;
            if (f % 60 == 59) {
                static double mark;
                double sec = (emu + pic - mark) / 60;
                if (sec > worst) worst = sec;
                mark = emu + pic;
            }
        }
        if (pass == 0)
            printf("emulation %6.2f ms/frame, picture %6.2f ms/frame (worst second %6.2f in all): "
                   "%5.1f fps possible\n", emu / frames, pic / frames, worst,
                   1000.0 * frames / (emu + pic));
        ibm5150_destroy(s);
        if (pass == 0 && !pixp_profile_start())
            break;
    }
    FILE *all = fopen("pc_profile.txt", "w");
    pixp_profile_report(stdout, 20, all);
    pixp_profile_stop();
    if (all) { fclose(all); printf("(all of it in pc_profile.txt)\n"); }
    return 0;
}
