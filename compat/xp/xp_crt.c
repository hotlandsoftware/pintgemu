/*
 * xp_crt.c - C runtime functions that llvm-mingw's startup code and headers
 * expect from msvcrt.dll but that Windows XP SP1's msvcrt.dll (PiXP) lacks.
 * Defining them here makes the linker use these copies instead of importing
 * them, so the exe loads on PiXP.  Check with tools/check-imports.sh.
 */
#include <stddef.h>
#include <string.h>
#include <wchar.h>

typedef int (__cdecl *xp_pifv)(void);

/* Like _initterm, but each entry returns an int; stop at the first nonzero. */
int __cdecl _initterm_e(xp_pifv *first, xp_pifv *last) {
    for (; first < last; first++)
        if (*first) {
            int r = (**first)();
            if (r) return r;
        }
    return 0;
}

size_t __cdecl strnlen(const char *s, size_t max) {
    size_t n = 0;
    while (n < max && s[n]) n++;
    return n;
}

size_t __cdecl wcsnlen(const wchar_t *s, size_t max) {
    size_t n = 0;
    while (n < max && s[n]) n++;
    return n;
}

/* _fseeki64 (msvcr80+): XP's msvcrt has 64-bit fgetpos/fsetpos (fpos_t is
 * a 64-bit byte offset there), which seek the same way.  Upstream's drive.c
 * calls it through its import entry (__imp__fseeki64), mingw's own fseeko64
 * directly: both get this one.  (<stdio.h> declares it dllimport; the
 * #define keeps that declaration out of the way.) */
#define _fseeki64 xp_hidden_fseeki64
#include <stdio.h>
#undef _fseeki64
int __cdecl _fseeki64(FILE *f, long long off, int whence) {
    fpos_t pos;
    if (whence == SEEK_CUR || whence == SEEK_END) {
        if (whence == SEEK_END && fseek(f, 0, SEEK_END) != 0) return -1;
        if (fgetpos(f, &pos) != 0) return -1;
        off += (long long)pos;
    } else if (whence != SEEK_SET) {
        return -1;
    }
    if (off < 0) return -1;
    pos = (fpos_t)off;
    return fsetpos(f, &pos);
}
void *__imp__fseeki64 = (void *)_fseeki64;

/* localtime_s(), which the headers make _localtime32_s (time_t is 32 bits
 * here; the Lagonda's clock starts at the host's time): XP's msvcrt has
 * _localtime64, which keeps its answer in a static struct, so copy it out. */
#include <errno.h>
#include <time.h>
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winconsistent-dllimport"   /* time.h says _SECIMP */
int __cdecl _localtime32_s(struct tm *out, const __time32_t *t) {
    if (!out || !t) return EINVAL;
    __time64_t t64 = *t;
    struct tm *r = _localtime64(&t64);
    if (!r) { memset(out, 0xFF, sizeof *out); return EINVAL; }
    *out = *r;
    return 0;
}
#pragma clang diagnostic pop
void *__imp__localtime32_s = (void *)_localtime32_s;
