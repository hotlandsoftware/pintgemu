/* sysmetrics_bench.c - what one GetSystemMetrics(SM_REMOTESESSION) costs here */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
int main(void) {
    LARGE_INTEGER f, a, b;
    QueryPerformanceFrequency(&f);
    volatile int sink = 0;
    enum { N = 200000 };
    QueryPerformanceCounter(&a);
    for (int i = 0; i < N; i++) sink += GetSystemMetrics(SM_REMOTESESSION);
    QueryPerformanceCounter(&b);
    double us = (double)(b.QuadPart - a.QuadPart) * 1e6 / (double)f.QuadPart / N;
    printf("GetSystemMetrics(SM_REMOTESESSION): %.3f us a call (remote: %d)\n", us, GetSystemMetrics(SM_REMOTESESSION));
    return 0;
}
