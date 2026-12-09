/* A sampling profile of one thread - see pixp_profile.h. */
#include "pixp_profile.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define SHIFT 4                       /* 16-byte buckets */

typedef struct { uintptr_t rva; char name[60]; uint32_t hits; } Sym;

static uint32_t     *hist;             /* samples per bucket of the exe's image */
static size_t        n_buckets;
static uintptr_t     base;
static HANDLE        target, sampler;
static volatile LONG stop;
static volatile LONG total, outside;   /* outside: in Windows' own DLLs */
static Sym          *syms;
static size_t        n_syms;

static DWORD WINAPI sample_loop(void *ud) {
    (void)ud;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    while (!stop) {
        Sleep(1);
        if (SuspendThread(target) == (DWORD)-1) continue;
        CONTEXT c;
        memset(&c, 0, sizeof c);
        c.ContextFlags = CONTEXT_CONTROL;
        if (GetThreadContext(target, &c)) {
#if defined(_M_ARM) || defined(__arm__)
            uintptr_t pc = (uintptr_t)c.Pc & ~(uintptr_t)1;
#elif defined(_M_X64) || defined(__x86_64__)
            uintptr_t pc = (uintptr_t)c.Rip;
#else
            uintptr_t pc = (uintptr_t)c.Eip;
#endif
            uintptr_t b = (pc - base) >> SHIFT;
            if (b < n_buckets) hist[b]++;
            else InterlockedIncrement(&outside);
            InterlockedIncrement(&total);
        }
        ResumeThread(target);
    }
    return 0;
}

static void load_syms(void) {
    char path[MAX_PATH];
    GetModuleFileNameA(NULL, path, sizeof path);
    char *dot = strrchr(path, '.');
    if (dot) strcpy(dot, ".sym");
    FILE *f = fopen(path, "r");
    if (!f) return;
    size_t cap = 4096;
    syms = malloc(cap * sizeof *syms);
    unsigned long rva;
    char name[256];
    while (syms && fscanf(f, "%lx %255s", &rva, name) == 2) {
        if (n_syms == cap) {
            Sym *p = realloc(syms, (cap *= 2) * sizeof *syms);
            if (!p) break;
            syms = p;
        }
        syms[n_syms].rva = rva & ~1ul;
        snprintf(syms[n_syms].name, sizeof syms[n_syms].name, "%s", name);
        n_syms++;
    }
    fclose(f);
}

bool pixp_profile_start(void) {
    if (sampler) return true;
    base = (uintptr_t)GetModuleHandleW(NULL);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    n_buckets = nt->OptionalHeader.SizeOfImage >> SHIFT;
    hist = calloc(n_buckets, sizeof *hist);
    if (!hist) return false;
    load_syms();
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &target,
                         0, FALSE, DUPLICATE_SAME_ACCESS))
        return false;
    timeBeginPeriod(1);
    stop = 0;
    sampler = CreateThread(NULL, 0, sample_loop, NULL, 0, NULL);
    return sampler != NULL;
}

static int by_hits(const void *a, const void *b) {
    uint32_t x = ((const Sym *)a)->hits, y = ((const Sym *)b)->hits;
    return x < y ? 1 : x > y ? -1 : 0;
}

void pixp_profile_report(FILE *f, int top, FILE *all) {
    if (!hist) return;
    LONG n = total, out = outside;
    if (!syms || !n_syms) {
        fprintf(f, "profile: %ld samples, but no .sym file next to the exe to name them\n", n);
        return;
    }
    /* by function: the bucket's address within the last symbol at or before it */
    Sym *s = malloc(n_syms * sizeof *s);
    if (!s) return;
    memcpy(s, syms, n_syms * sizeof *s);
    for (size_t i = 0; i < n_syms; i++) s[i].hits = 0;
    size_t k = 0;
    for (size_t b = 0; b < n_buckets; b++) {
        if (!hist[b]) continue;
        uintptr_t a = (uintptr_t)b << SHIFT;
        while (k + 1 < n_syms && s[k + 1].rva <= a) k++;
        s[k].hits += hist[b];
    }
    qsort(s, n_syms, sizeof *s, by_hits);
    fprintf(f, "where the time went (%ld samples, %.1f%% in Windows itself):\n", n,
            n ? 100.0 * out / n : 0.0);
    if (all) fprintf(all, "%ld samples, %ld outside the exe\n", n, out);
    for (size_t i = 0; i < n_syms && s[i].hits; i++) {
        double pct = n ? 100.0 * s[i].hits / n : 0.0;
        if ((int)i < top) fprintf(f, "  %5.1f%%  %s\n", pct, s[i].name);
        if (all) fprintf(all, "%6.2f%% %6u %s\n", pct, s[i].hits, s[i].name);
    }
    free(s);
    /* and every bucket that was hit, for tools/remote/profile-lines.sh to
     * name source lines with (from the exe's debug information) */
    if (all)
        for (size_t b = 0; b < n_buckets; b++)
            if (hist[b]) fprintf(all, "@ %lx %u\n", (unsigned long)(b << SHIFT), hist[b]);
    memset(hist, 0, n_buckets * sizeof *hist);
    total = outside = 0;
}

void pixp_profile_stop(void) {
    if (!sampler) return;
    stop = 1;
    WaitForSingleObject(sampler, INFINITE);
    CloseHandle(sampler);
    sampler = NULL;
    timeEndPeriod(1);
}
