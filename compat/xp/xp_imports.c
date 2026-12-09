/*
 * xp_imports.c - functions llvm-mingw's libraries import that Windows XP SP1
 * (PiXP) doesn't have, supplied from what it does have.
 *
 * Code compiled against a DLL calls through its import-table entry,
 * __imp_<name>.  Defining __imp_<name> here, as a pointer to our own
 * function, makes the linker use it instead of importing <name>: object
 * files are linked before the import libraries are searched.  Functions
 * called directly (not through __imp_) are just defined.
 *
 * tools/check-imports.sh shows what's still missing after a link.
 *
 * Deliberately includes no CRT header: it declares msvcrt's own time() and
 * localtime() (32-bit time_t on XP), which <time.h> maps to other names.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* ── msvcrt.dll ──────────────────────────────────────────────────────────── */

struct tm;
__declspec(dllimport) long       __cdecl time(long *t);
__declspec(dllimport) struct tm *__cdecl localtime(const long *t);

/* mingw's headers call the msvcr80+ names; XP's msvcrt has the same 32-bit
 * functions under their old names. */
long       __cdecl _time32(long *t)            { return time(t); }
struct tm *__cdecl _localtime32(const long *t) { return localtime(t); }

/* winpthreads calls _setjmp(buf, frame); XP's msvcrt exports setjmp, which
 * fills the same ARM _JUMP_BUFFER (Frame, R4-R11, Sp, Pc, Fpscr, D8-D15;
 * checked against PiXP's msvcrt.dll) and ignores the second argument.
 * setjmp returns twice, so this can't be a C wrapper: it's a jump through
 * setjmp's import entry, leaving every register setjmp saves untouched. */
extern void *__imp_setjmp;
__attribute__((naked)) static void xp_setjmp(void) {
    __asm__ volatile("ldr  r12, =__imp_setjmp\n\t"
                     "ldr  r12, [r12]\n\t"
                     "bx   r12\n\t"
                     ".ltorg");
}
void *__imp__setjmp = (void *)xp_setjmp;

/* ── kernel32.dll (Vista and later; winpthreads uses them) ───────────────── */

static ULONGLONG WINAPI xp_GetTickCount64(void) {
    /* GetTickCount wraps every 49.7 days: count the wraps */
    static DWORD last, high;
    DWORD now = GetTickCount();
    if (now < last) high++;
    last = now;
    return ((ULONGLONG)high << 32) | now;
}
void *__imp_GetTickCount64 = (void *)xp_GetTickCount64;

static VOID WINAPI xp_GetSystemTimePreciseAsFileTime(LPFILETIME ft) {
    GetSystemTimeAsFileTime(ft);
}
void *__imp_GetSystemTimePreciseAsFileTime = (void *)xp_GetSystemTimePreciseAsFileTime;

/* Processor groups (Windows 7): XP has one, group 0. */
typedef struct { ULONG_PTR Mask; WORD Group; WORD Reserved[3]; } XP_GROUP_AFFINITY;

static BOOL WINAPI xp_GetProcessGroupAffinity(HANDLE process, PUSHORT count, PUSHORT groups) {
    (void)process;
    if (!count) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (*count < 1 || !groups) {
        *count = 1;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    groups[0] = 0;
    *count = 1;
    return TRUE;
}
void *__imp_GetProcessGroupAffinity = (void *)xp_GetProcessGroupAffinity;

static BOOL WINAPI xp_GetThreadGroupAffinity(HANDLE thread, XP_GROUP_AFFINITY *aff) {
    (void)thread;
    DWORD_PTR proc = 1, sys = 1;
    if (!aff) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    GetProcessAffinityMask(GetCurrentProcess(), &proc, &sys);
    aff->Mask = proc;
    aff->Group = 0;
    aff->Reserved[0] = aff->Reserved[1] = aff->Reserved[2] = 0;
    return TRUE;
}
void *__imp_GetThreadGroupAffinity = (void *)xp_GetThreadGroupAffinity;
