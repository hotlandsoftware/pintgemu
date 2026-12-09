/*
 * pixp_agent.c - lets the development PC drive the Pi: run programs, copy
 * files both ways, look at the screen, press keys.
 *
 * Started by hand on the Pi's own desktop (so what it runs shows on the
 * Pi's monitor), it connects out to tools/remote/pixp_remote.py on the PC
 * and does what that asks, one request at a time.  pixp_agent.ini, next to
 * the exe, says where the PC is and holds the token the PC wants first:
 *
 *     host=10.42.0.1
 *     port=7878
 *     token=...
 *
 * Paths are relative to the exe's folder.  If the PC goes away it tries
 * again every few seconds; close the window to stop it.
 *
 * Messages both ways: a 4-byte little-endian length, then that many bytes -
 * a text line (the request or "OK ..." / "ERR ...") ending in \n, then any
 * data.  Requests:
 *   RUN <ms>\n<command line>    cmd /c it, wait at most ms, kill it (and
 *                               what it started) after; "OK <exit> <timed out>\n<output>"
 *   START\n<command line>       cmd /c it in the background; "OK <pid>"
 *   KILL                        end everything START started
 *   PUT <path>\n<data>          write a file (folders made as needed)
 *   GET <path>                  "OK\n<data>"
 *   SHOT                        "OK <w> <h>\n<w*h BGRX pixels, top row first>"
 *   KEY <vk> <ms>               press a key for ms (vk + 256: with Shift)
 *   UPDATE                      run pixp_agent.new.exe in place of this one
 */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char g_host[256] = "10.42.0.1", g_token[128];
static int g_port = 7878;
static char g_dir[MAX_PATH];
static HANDLE g_bg_job;                 /* what START started */

static void say(const char *fmt, ...) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    printf("%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond);
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    putchar('\n');
    fflush(stdout);
}

/* ── the connection ─────────────────────────────────────────────────────── */

static bool send_all(SOCKET s, const void *p, size_t n) {
    const char *c = p;
    while (n) {
        int k = send(s, c, n > 65536 ? 65536 : (int)n, 0);
        if (k <= 0) return false;
        c += k;
        n -= (size_t)k;
    }
    return true;
}

static bool recv_all(SOCKET s, void *p, size_t n) {
    char *c = p;
    while (n) {
        int k = recv(s, c, n > 65536 ? 65536 : (int)n, 0);
        if (k <= 0) return false;
        c += k;
        n -= (size_t)k;
    }
    return true;
}

/* one message: head (a text line, \n added) then data */
static bool reply(SOCKET s, const char *head, const void *data, size_t n) {
    size_t h = strlen(head);
    unsigned long len = (unsigned long)(h + 1 + n);
    unsigned char l4[4] = { len & 255, (len >> 8) & 255, (len >> 16) & 255, (len >> 24) & 255 };
    return send_all(s, l4, 4) && send_all(s, head, h) && send_all(s, "\n", 1) &&
           (!n || send_all(s, data, n));
}

static bool replyf(SOCKET s, const char *fmt, ...) {
    char b[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    return reply(s, b, NULL, 0);
}

/* ── requests ───────────────────────────────────────────────────────────── */

static bool make_dirs_for(const char *path) {
    char b[MAX_PATH];
    snprintf(b, sizeof b, "%s", path);
    for (char *p = b; *p; p++) {
        if ((*p == '\\' || *p == '/') && p > b && p[-1] != ':') {
            char c = *p;
            *p = 0;
            CreateDirectoryA(b, NULL);
            *p = c;
        }
    }
    return true;
}

static void fix_slashes(char *p) {
    for (; *p; p++) if (*p == '/') *p = '\\';
}

/* cmd /c line, its output to *out; in job (made here if NULL) */
static HANDLE spawn(const char *line, HANDLE job, HANDLE out_w, DWORD *pid) {
    char cmd[8192];
    snprintf(cmd, sizeof cmd, "cmd.exe /c %s", line);
    STARTUPINFOA si = { .cb = sizeof si };
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE nul = CreateFileA("NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                             OPEN_EXISTING, 0, NULL);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = nul;
    si.hStdOutput = si.hStdError = out_w ? out_w : nul;
    PROCESS_INFORMATION pi;
    BOOL ok = CreateProcessA(NULL, cmd, NULL, NULL, TRUE, CREATE_SUSPENDED, NULL, g_dir, &si, &pi);
    CloseHandle(nul);
    if (!ok) return NULL;
    if (job) AssignProcessToJobObject(job, pi.hProcess);   /* else killed alone */
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    if (pid) *pid = pi.dwProcessId;
    return pi.hProcess;
}

#define OUT_MAX (8u << 20)

static bool do_run(SOCKET s, DWORD ms, const char *line) {
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE r, w;
    if (!CreatePipe(&r, &w, &sa, 0)) return replyf(s, "ERR CreatePipe %lu", GetLastError());
    SetHandleInformation(r, HANDLE_FLAG_INHERIT, 0);
    HANDLE job = CreateJobObjectA(NULL, NULL);
    HANDLE p = spawn(line, job, w, NULL);
    CloseHandle(w);
    if (!p) {
        DWORD e = GetLastError();
        CloseHandle(r);
        if (job) CloseHandle(job);
        return replyf(s, "ERR CreateProcess %lu", e);
    }
    say("run (%lu ms): %s", (unsigned long)ms, line);
    char *out = malloc(OUT_MAX);
    size_t n = 0;
    DWORD t0 = GetTickCount();
    bool timed_out = false, done = false;
    for (;;) {
        DWORD avail = 0;
        while (PeekNamedPipe(r, NULL, 0, NULL, &avail, NULL) && avail) {
            char b[4096];
            DWORD got = 0;
            if (!ReadFile(r, b, avail < sizeof b ? avail : sizeof b, &got, NULL) || !got) break;
            if (out && n + got <= OUT_MAX) { memcpy(out + n, b, got); n += got; }
        }
        if (done) break;
        if (WaitForSingleObject(p, 50) == WAIT_OBJECT_0) {
            done = true;          /* one more read for what's left */
            continue;
        }
        if (GetTickCount() - t0 > ms) {
            timed_out = true;
            if (job) TerminateJobObject(job, 1);
            TerminateProcess(p, 1);
            WaitForSingleObject(p, 2000);
            done = true;
        }
    }
    DWORD code = 0;
    GetExitCodeProcess(p, &code);
    CloseHandle(p);
    CloseHandle(r);
    if (job) {
        TerminateJobObject(job, 1);   /* anything it left running in the background */
        CloseHandle(job);
    }
    char head[64];
    snprintf(head, sizeof head, "OK %lu %d", (unsigned long)code, timed_out);
    bool ok = reply(s, head, out, out ? n : 0);
    free(out);
    return ok;
}

static bool do_start(SOCKET s, const char *line) {
    if (!g_bg_job) g_bg_job = CreateJobObjectA(NULL, NULL);
    DWORD pid = 0;
    HANDLE p = spawn(line, g_bg_job, NULL, &pid);
    if (!p) return replyf(s, "ERR CreateProcess %lu", GetLastError());
    CloseHandle(p);
    say("start: %s", line);
    return replyf(s, "OK %lu", (unsigned long)pid);
}

static bool do_kill(SOCKET s) {
    if (g_bg_job) {
        TerminateJobObject(g_bg_job, 1);
        CloseHandle(g_bg_job);
        g_bg_job = NULL;
    }
    say("kill");
    return replyf(s, "OK");
}

static bool do_put(SOCKET s, char *path, const char *data, size_t n) {
    fix_slashes(path);
    make_dirs_for(path);
    HANDLE f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return replyf(s, "ERR open %s: %lu", path, GetLastError());
    DWORD w = 0;
    BOOL ok = WriteFile(f, data, (DWORD)n, &w, NULL) && w == n;
    CloseHandle(f);
    if (!ok) return replyf(s, "ERR write %s", path);
    say("put %s (%lu bytes)", path, (unsigned long)n);
    return replyf(s, "OK");
}

static bool do_get(SOCKET s, char *path) {
    fix_slashes(path);
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                           OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return replyf(s, "ERR open %s: %lu", path, GetLastError());
    DWORD size = GetFileSize(f, NULL);
    char *b = malloc(size ? size : 1);
    DWORD got = 0;
    BOOL ok = b && ReadFile(f, b, size, &got, NULL) && got == size;
    CloseHandle(f);
    bool r = ok ? reply(s, "OK", b, size) : replyf(s, "ERR read %s", path);
    free(b);
    return r;
}

static bool do_shot(SOCKET s) {
    int w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN);
    HDC screen = GetDC(NULL), mem = CreateCompatibleDC(screen);
    BITMAPINFO bi = { .bmiHeader = { .biSize = sizeof(BITMAPINFOHEADER), .biWidth = w,
                                     .biHeight = -h, .biPlanes = 1, .biBitCount = 32,
                                     .biCompression = BI_RGB } };
    void *bits = NULL;
    HBITMAP bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    bool ok = false;
    if (bmp) {
        HGDIOBJ old = SelectObject(mem, bmp);
        ok = BitBlt(mem, 0, 0, w, h, screen, 0, 0, SRCCOPY);
        GdiFlush();
        SelectObject(mem, old);
    }
    bool r;
    if (ok) {
        char head[64];
        snprintf(head, sizeof head, "OK %d %d", w, h);
        r = reply(s, head, bits, (size_t)w * h * 4);
    } else {
        r = replyf(s, "ERR screen capture %lu", GetLastError());
    }
    if (bmp) DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(NULL, screen);
    return r;
}

static bool do_key(SOCKET s, int vk, int ms) {
    bool shift = vk & 0x100;   /* vk + 256: with Shift held */
    vk &= 0xFF;
    if (shift) { keybd_event(VK_SHIFT, (BYTE)MapVirtualKeyA(VK_SHIFT, 0), 0, 0); Sleep(30); }
    keybd_event((BYTE)vk, (BYTE)MapVirtualKeyA((UINT)vk, 0), 0, 0);
    Sleep((DWORD)ms);
    keybd_event((BYTE)vk, (BYTE)MapVirtualKeyA((UINT)vk, 0), KEYEVENTF_KEYUP, 0);
    if (shift) { Sleep(30); keybd_event(VK_SHIFT, (BYTE)MapVirtualKeyA(VK_SHIFT, 0), KEYEVENTF_KEYUP, 0); }
    return replyf(s, "OK");
}

/* pixp_agent.new.exe takes this one's place, then starts */
static bool do_update(SOCKET s) {
    char line[1024];
    snprintf(line, sizeof line,
             "ping -n 3 127.0.0.1 >nul & move /y pixp_agent.new.exe pixp_agent.exe >nul & "
             "start \"pixp_agent\" pixp_agent.exe");
    char cmd[1200];
    snprintf(cmd, sizeof cmd, "cmd.exe /c %s", line);
    STARTUPINFOA si = { .cb = sizeof si };
    PROCESS_INFORMATION pi;
    if (GetFileAttributesA("pixp_agent.new.exe") == INVALID_FILE_ATTRIBUTES)
        return replyf(s, "ERR no pixp_agent.new.exe");
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL, g_dir, &si, &pi))
        return replyf(s, "ERR CreateProcess %lu", GetLastError());
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    replyf(s, "OK");
    say("updating");
    ExitProcess(0);
}

/* ── main loop ──────────────────────────────────────────────────────────── */

static void serve(SOCKET s) {
    char hello[256], name[MAX_COMPUTERNAME_LENGTH + 1] = "pi";
    DWORD nl = sizeof name;
    GetComputerNameA(name, &nl);
    snprintf(hello, sizeof hello, "HELLO %s %s", g_token, name);
    if (!reply(s, hello, NULL, 0)) return;
    say("connected to %s:%d", g_host, g_port);
    for (;;) {
        unsigned char l4[4];
        if (!recv_all(s, l4, 4)) break;
        size_t len = l4[0] | l4[1] << 8 | l4[2] << 16 | (size_t)l4[3] << 24;
        if (len > (256u << 20)) break;
        char *m = malloc(len + 1);
        if (!m || !recv_all(s, m, len)) { free(m); break; }
        m[len] = 0;
        char *nlp = memchr(m, '\n', len);
        char *data = nlp ? nlp + 1 : m + len;
        size_t dn = (size_t)(m + len - data);
        if (nlp) *nlp = 0;
        bool ok;
        unsigned long a = 0;
        int vk = 0, ms = 0;
        if (sscanf(m, "RUN %lu", &a) == 1)         ok = do_run(s, (DWORD)a, data);
        else if (!strcmp(m, "START"))              ok = do_start(s, data);
        else if (!strcmp(m, "KILL"))               ok = do_kill(s);
        else if (!strncmp(m, "PUT ", 4))           ok = do_put(s, m + 4, data, dn);
        else if (!strncmp(m, "GET ", 4))           ok = do_get(s, m + 4);
        else if (!strcmp(m, "SHOT"))               ok = do_shot(s);
        else if (sscanf(m, "KEY %d %d", &vk, &ms) == 2) ok = do_key(s, vk, ms);
        else if (!strcmp(m, "UPDATE"))             ok = do_update(s);
        else if (!strcmp(m, "PING"))               ok = replyf(s, "OK");
        else                                       ok = replyf(s, "ERR unknown request");
        free(m);
        if (!ok) break;
    }
    say("disconnected");
}

static void read_ini(void) {
    FILE *f = fopen("pixp_agent.ini", "r");
    if (!f) { say("no pixp_agent.ini next to the exe"); return; }
    char line[512];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!strncmp(line, "host=", 5)) snprintf(g_host, sizeof g_host, "%s", line + 5);
        else if (!strncmp(line, "port=", 5)) g_port = atoi(line + 5);
        else if (!strncmp(line, "token=", 6)) snprintf(g_token, sizeof g_token, "%s", line + 6);
    }
    fclose(f);
}

int main(void) {
    GetModuleFileNameA(NULL, g_dir, sizeof g_dir);
    char *slash = strrchr(g_dir, '\\');
    if (slash) *slash = 0;
    SetCurrentDirectoryA(g_dir);
    SetConsoleTitleA("pixp_agent - the PC can run programs here");
    read_ini();
    WSADATA wd;
    WSAStartup(MAKEWORD(2, 2), &wd);
    say("pixp_agent in %s, PC at %s:%d", g_dir, g_host, g_port);
    bool told = false;
    for (;;) {
        SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons((u_short)g_port) };
        a.sin_addr.s_addr = inet_addr(g_host);
        if (a.sin_addr.s_addr == INADDR_NONE) {
            struct hostent *he = gethostbyname(g_host);
            if (he) memcpy(&a.sin_addr, he->h_addr, 4);
        }
        if (connect(s, (struct sockaddr *)&a, sizeof a) == 0) {
            told = false;
            int one = 1;
            setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof one);
            serve(s);
        } else if (!told) {
            say("waiting for the PC (error %d)...", WSAGetLastError());
            told = true;
        }
        closesocket(s);
        Sleep(3000);
    }
}
