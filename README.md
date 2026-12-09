# GEMU for PiXP
A port of GEMU (Generic EMUlator) to PiXP, a project that ports Windows XP SP1 to Raspberry Pi 2, 3, 4, etc.

Main repo: https://github.com/hotlandsoftware/gemu

## Building (Linux)
Needs llvm-mingw, the **msvcrt** variant (XP has no UCRT), unpacked in `~/toolchains`.
```
make                  # build/gemu.exe
make package          # dist/GEMU/ to copy to the Pi
make TARGETS="chip8 mos"  # machine families to include (default: both)
make check-upstream   # verbatim GEMU files still match ~/gemu
make sync generated   # re-copy them from ~/gemu, regenerate generated/
```