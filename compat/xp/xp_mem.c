/*
 * xp_mem.c - memcmp for PiXP.  The msvcrt.dll memcmp on Windows XP for ARM
 * compares a byte at a time: on the Pi it took 3.3 ms to compare a 640x400
 * 8-bit frame with the last one, row by row (the window does that for every
 * frame it's given, and machines compare video memory to skip unchanged
 * frames).  This one compares 16 bytes a step, about 1 ms for the same.
 * Defined here, the linker uses it instead of importing msvcrt's.  Built
 * with -fno-builtin (Makefile), so the compiler can't turn it back into a
 * call to memcmp.
 */
#include <stddef.h>
#include <stdint.h>

/* a word at any address (ARMv7 loads unaligned words itself) */
typedef uint32_t xp_word __attribute__((aligned(1), may_alias));

int __cdecl memcmp(const void *a, const void *b, size_t n) {
    const uint8_t *x = a, *y = b;
    for (; n >= 16; n -= 16, x += 16, y += 16) {
        const xp_word *p = (const xp_word *)x, *q = (const xp_word *)y;
        if ((p[0] ^ q[0]) | (p[1] ^ q[1]) | (p[2] ^ q[2]) | (p[3] ^ q[3]))
            break;                  /* they differ in these 16: find where */
    }
    for (; n; n--, x++, y++)
        if (*x != *y) return *x < *y ? -1 : 1;
    return 0;
}
