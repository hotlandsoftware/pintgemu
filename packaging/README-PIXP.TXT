GEMU for PiXP - Generic EMUlator on Windows XP for ARM (Raspberry Pi 2, 3, 4)
Native ARM build. Machine families in this build: chip8, mos (NES, Famicom, Atari 2600, ...).

GEMU runs from a command prompt, exactly as on Linux or Windows:

  gemu -M ?                                       list the machines
  gemu -M chip8 -h                                a machine's options
  gemu -M chip8 -scale 8 -rom roms\chip8\demo.8o   run a CHIP-8 program
  gemu -M nes -cartridge game.nes                  run an NES game

The monitor is on the console (type "help"); the window has GEMU's menu bar
(Alt, F10 or Ctrl+Shift+Tab opens it). -vnc :0 serves the screen over VNC.
Key bindings are in %APPDATA%\gemu\gemu.ini
(C:\Documents and Settings\<you>\Application Data\gemu), as on Windows.

Sound plays through the Windows wave output (over Remote Desktop too, if the
client plays remote audio). GEMU keeps about 186 ms in the wave
output (16 buffers of 512 samples); set GEMU_AUDIO_BUFS to change the count
(2-32) if the sound breaks up.

When the Pi can't keep up, GEMU draws only every other frame (the machine
itself still runs every frame); set GEMU_FRAMESKIP=0 to draw them all.

Speed: set GEMU_STATS=1 for frames per second and where the time goes every
two seconds, GEMU_STATS=2 to add the busiest functions (gemu_profile.txt).
profile.bat plays Super Mario Bros. that way; bench.bat times the NES core
alone (tests\nes_bench.exe).

Not yet in this build: the Input binding screen, detached monitor windows,
game controllers, the GTK Machine Manager, and the windows machines open for
themselves: the NES Game Genie and Cartridge Pins windows, the netplay
dialog, and the Apple I and VT100 terminals.
