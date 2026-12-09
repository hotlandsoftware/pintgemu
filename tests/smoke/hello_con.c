#include <stdio.h>
#include <windows.h>
int main(void) {
    OSVERSIONINFOA v = { sizeof v };
    GetVersionExA(&v);
    printf("Hello from llvm-mingw on Windows %lu.%lu build %lu\n",
           v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber);
    double x = 1.5; long long y = 1234567890123LL;
    printf("float %.3f, 64-bit %lld, div %lld\n", x * 3.0, y, y / 7);
    return 0;
}
