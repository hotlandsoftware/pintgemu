#include <windows.h>
int WINAPI WinMain(HINSTANCE h, HINSTANCE p, LPSTR c, int n) {
    MessageBoxA(NULL, "llvm-mingw ARM build runs on PiXP!", "GEMU smoke test", MB_OK);
    return 0;
}
