# GEMU for PiXP (Windows XP SP1 on 32-bit ARM, Raspberry Pi 2/3/4).
# Cross-built on Linux with llvm-mingw (msvcrt variant), as native ARM.
# Built like upstream's Windows build (configure --cross=...mingw32): one
# console program, build/gemu.exe, from upstream's src/main.c, with
# GEMU_NO_CURSES, -mconsole, -static and ws2_32.
#
#   make                  -> build/gemu.exe
#   make TARGETS="chip8 mos rca z80 x86" -> machine families to include (configure's --target-list)
#   make bench            -> build/nes_bench.exe (the NES core's speed alone),
#                            a26_bench.exe and pc_bench.exe (the 2600's, the 5150's)
#   make package          -> dist/GEMU/ to copy to the Pi
#   make check-imports    -> every import of gemu.exe exists in PiXP's DLLs
#   make check-upstream   -> the verbatim GEMU files still match ~/gemu
#   make sync             -> copy them again from ~/gemu (tools/sync-upstream.sh)
#   make generated        -> regenerate generated/ for TARGETS
#
# Files sit at the same paths as in upstream GEMU, copied unchanged
# (tools/upstream-files.txt); what's PiXP's own is listed under PIXP below.

LLVM_MINGW ?= $(firstword $(wildcard $(HOME)/toolchains/llvm-mingw-*-msvcrt-*))
ifeq ($(LLVM_MINGW),)
$(error llvm-mingw (msvcrt) not found: unpack it in ~/toolchains or set LLVM_MINGW=)
endif
CC      := $(LLVM_MINGW)/bin/armv7-w64-mingw32-clang
WINDRES := $(LLVM_MINGW)/bin/armv7-w64-mingw32-windres
OBJDUMP := $(LLVM_MINGW)/bin/llvm-objdump

TARGETS ?= chip8 mos rca z80 x86 mitsu other engine
BUILD   := build
DIST    := dist/GEMU

# Windows XP: the exe says it needs 5.1, as PiXP's own programs do
XP_LDFLAGS := -Wl,--major-subsystem-version,5 -Wl,--minor-subsystem-version,1 \
              -Wl,--major-os-version,5 -Wl,--minor-os-version,1

# configure's one include path for every family (less the build directory:
# generated/ is reached as "generated/..." from the top)
INCLUDES := -Icompat -I. -Icore/include -Icore/src -Icore/third_party/cjson \
            -Icpu -Ijit -Ivga -Iaudio -Icrt -Ihardware -Ihardware/machine \
            -Ihardware/device -Iwindow -Ihardware/chip8 -Ihardware/mos \
            -Ihardware/mos/nes -Ihardware/mos/a2600 -Ihardware/machine/chip8 \
            -Ihardware/machine/mos -Ihardware/machine/mos/nes \
            -Ihardware/machine/mos/a2600 -Ihardware/rca -Ihardware/machine/rca \
            -Ihardware/z80 -Ihardware/machine/z80 \
            -Ihardware/x86 -Ihardware/machine/x86 \
            -Ihardware/other -Ihardware/machine/other \
            -Ihardware/engine -Ihardware/engine/zc210 -Ihardware/machine/engine \
            -Ivga/mos -Ivga/rca -Ivga/multi -Ivga/x86 \
            -Icpu/chip8 -Icpu/mos -Icpu/other -Icpu/rca -Icpu/x86 -Icpu/z80 -Isrc \
            -Icompat/86box -Icompat/86box/include -Ithird_party/86box/v6.0/src/include

# -O3 -flto: upstream configure's optimisation.  -mcpu=cortex-a7: the Pi 2's
# core (the Pi 3's and 4's run its code too): hardware divide, its scheduling
CFLAGS  := -std=gnu11 -O3 -flto -mcpu=cortex-a7 -g -Wall -Wno-unused-parameter -Wno-sign-compare \
           -D_WIN32_WINNT=0x0501 -DWINVER=0x0501 -DGEMU_NO_CURSES \
           $(INCLUDES)
LDFLAGS := -O3 -flto -mcpu=cortex-a7 -g -static -mconsole $(XP_LDFLAGS)
# -g: build/*.exe keep their debug information, for naming the profiles'
# source lines here; the package gets them without it (same code)
STRIP   := $(LLVM_MINGW)/bin/llvm-strip
LIBS    := -lpthread -lws2_32 -lcomctl32 -lcomdlg32 -lgdi32 -luser32 -lwinmm -lshell32 -ladvapi32

# ── Sources ──────────────────────────────────────────────────────────────────

# Upstream's core, as its configure builds it for any target list (less the
# SDL, GTK, curses and caca front ends)
CORE := src/main.c \
        core/src/args.c core/src/drive.c core/src/memory.c core/src/menu.c \
        core/src/gemu_display.c core/src/gemu_display_menu.c core/src/gemu_display_vnc.c \
        core/src/gamepad.c \
        core/src/monitor.c core/src/monitor_block.c core/src/monitor_cmds.c \
        core/src/monitor_dev.c core/src/monitor_qmp.c core/src/monitor_symbols.c \
        core/src/net.c core/src/net_ws.c core/src/netplay.c core/src/netplay_kaillera.c \
        core/src/netplay_lists.c core/src/netplay_dialog_sdl.c core/src/screendump.c core/src/sha256.c \
        core/src/tcg.c core/src/util.c core/src/vnc.c \
        core/third_party/cjson/cJSON.c jit/jit_mem.c \
        core/src/dev/device.c core/src/dev/line.c core/src/dev/option.c \
        core/src/dev/parts.c core/src/dev/scheduler.c core/src/dev/screen.c \
        core/src/dev/space.c core/src/dev/space_cache.c core/src/dev/state.c \
        core/src/dev/stream.c vga/multi/vgafont16.c \
        generated/device_types.c
# ...and its Windows window, -display win32 (configure's CORE_SRC_WIN32):
# here also -display sdl, GEMU's default, as PiXP has no SDL (GEMU_NO_SDL)
CORE += core/src/gemu_display_win32.c core/src/video_win32.c \
        core/src/gemu_menubar_win32.c core/src/win32_keys.c \
        core/src/netplay_dialog_win32.c core/src/audio_out_win32.c \
        core/src/win32_compat.c \
        core/src/input_dialog_win32.c

# PiXP's own: the window's finer frame skip and
# speed readout (GEMU_PIXP in gemu_display_win32.c: pixp_profile.c,
# xp_sleep_stats.c), the bits of SDL the upstream files use (compat/SDL2),
# and the C runtime and kernel32 functions XP lacks
PIXP := core/src/pixp_profile.c \
        compat/SDL2/SDL_keyboard.c compat/SDL2/SDL_pixp.c \
        compat/xp/xp_crt.c compat/xp/xp_imports.c compat/xp/xp_sleep_stats.c compat/xp/xp_mem.c

DEFINES := -DGEMU_PIXP -DGEMU_NO_SDL
SRCS    := $(CORE) $(PIXP)

# One block per machine family (configure's FAMILY_SRC)
ifneq ($(filter chip8,$(TARGETS)),)
DEFINES += -DHAVE_CHIP8
SRCS    += src/chip8_setup.c cpu/chip8/chip8_cpu.c cpu/chip8/chip8_dev.c \
           cpu/chip8/octo.c hardware/machine/chip8/machine_chip8.c
endif

# configure's FAMILY_SRC['mos'] less window/hex_editor_sdl.c (Windows uses
# hex_editor_win32.c) and vga/multi/input_menu.c (gemu_display_sdl.c's
# in-window menu; PiXP's window has a real menu bar)
ifneq ($(filter mos,$(TARGETS)),)
DEFINES += -DHAVE_MOS
SRCS    += cpu/mos/mos6502.c cpu/mos/mos6502_dis.c cpu/mos/mos6502_state.c \
           cpu/mos/mos6502_dev.c \
           vga/mos/rp2c02.c vga/mos/rp2c02_state.c vga/mos/ppu_sh6578.c vga/mos/ppu_sh6578_state.c \
           audio/apu2a03.c audio/apu2a03_state.c audio/okim6295.c audio/okim6295_state.c \
           hardware/machine/mos/machine_mos.c hardware/machine/mos/machine_apple1.c \
           hardware/machine/mos/machine_nes.c hardware/machine/mos/nes/nes_frontend.c \
           hardware/machine/mos/nes/nes_netplay.c \
           hardware/device/cart/nes_cart.c hardware/device/cart/nes_boards.c \
           hardware/device/cart/nes_simple.c hardware/device/cart/nes_mmc1.c \
           hardware/device/cart/nes_mmc2.c hardware/device/cart/nes_mmc3.c \
           hardware/device/cart/nes_mmc5.c hardware/device/cart/nes_vrc6.c \
           hardware/device/cart/nes_cart_state.c \
           hardware/machine/mos/machine_kim1.c \
           hardware/machine/mos/machine_5clown.c hardware/device/controller/pia6821.c \
           hardware/device/controller/m6530.c \
           hardware/device/controller/pia6821_dev.c hardware/device/controller/m6530_dev.c \
           hardware/device/controller/m6530_state.c \
           hardware/machine/mos/machine_magicfly.c \
           hardware/machine/mos/machine_um6578.c \
           hardware/machine/mos/machine_atari400.c \
           hardware/machine/mos/machine_atari2600.c hardware/machine/mos/a2600/a2600_cart.c \
           hardware/machine/mos/a2600/a2600_debug.c hardware/machine/mos/a2600/a2600_bus.c \
           hardware/machine/mos/a2600/a2600_cart_state.c \
           vga/mos/tia.c vga/mos/tia_state.c audio/tia_sound.c \
           hardware/device/controller/m6532.c hardware/device/controller/m6532_state.c \
           hardware/device/controller/pia6821_state.c \
           vga/mos/antic.c vga/mos/antic_state.c audio/pokey.c audio/pokey_state.c \
           crt/ntsc_decode.c crt/nes_ntsc_encode.c crt/crt_tube.c \
           hardware/device/storage/fds.c hardware/device/storage/fds_hle.c \
           hardware/device/storage/fds_state.c \
           hardware/device/terminal/vt100.c hardware/romdb.c \
           window/hex_editor_select.c window/hex_editor_win32.c \
           hardware/machine/mos/nes/nes_cheats.c window/cheat_dialog_sdl.c \
           hardware/machine/mos/nes/nes_pins.c window/nes_pin_panel.c \
           window/nes_pin_window_sdl.c \
           window/cheat_dialog_win32.c window/nes_pin_window_win32.c \
           src/mos_setup.c
# ...and R.O.B. (configure's FAMILY_SRC_ROB_WIN32: GDI, no OpenGL); its
# model, mdl/rob/ROB.gltf and ROB.bin, goes beside gemu.exe by hand
DEFINES += -DHAVE_ROB
SRCS    += hardware/device/input/rob.c window/rob_view.c window/rob_window_win32.c
endif

# configure's FAMILY_SRC['rca'] less vga/multi/input_menu.c (as for mos) and
# hardware/romdb.c when mos has it already
ifneq ($(filter rca,$(TARGETS)),)
DEFINES += -DHAVE_RCA
SRCS    += cpu/rca/cdp1802.c cpu/rca/cdp1802_state.c cpu/rca/cdp1802_dev.c \
           vga/rca/cdp1861_dev.c vga/rca/cdp1869_dev.c hardware/device/audio/tone.c \
           vga/rca/cdp1861.c vga/rca/cdp1869.c \
           hardware/machine/rca/machine_vip.c hardware/machine/rca/machine_destroyer.c \
           hardware/machine/rca/machine_studio2.c hardware/machine/rca/machine_pecom.c \
           hardware/device/input/rca_keyboard.c hardware/device/storage/tape.c \
           $(if $(filter mos,$(TARGETS)),,hardware/romdb.c) \
           src/rca_setup.c
endif

# configure's FAMILY_SRC['z80'], less hardware/romdb.c when mos or rca has it
ifneq ($(filter z80,$(TARGETS)),)
DEFINES += -DHAVE_Z80
SRCS    += cpu/z80/z80.c cpu/z80/z80_dis.c cpu/z80/z80_state.c cpu/z80/z80_dev.c \
           vga/multi/tms9918_dev.c audio/msm5205_dev.c hardware/device/timer/mm58167_dev.c \
           hardware/device/controller/adc0809_dev.c hardware/device/controller/ppi8255_dev.c \
           hardware/machine/z80/machine_z80.c hardware/machine/z80/machine_lagonda.c \
           hardware/machine/z80/machine_pacman.c \
           audio/namco_wsg.c audio/namco_wsg_dev.c \
           vga/multi/tms9918.c audio/msm5205.c \
           hardware/device/timer/mm58167.c hardware/device/controller/adc0809.c \
           hardware/device/controller/ppi8255.c \
           $(if $(filter mos rca,$(TARGETS)),,hardware/romdb.c) \
           src/z80_setup.c
endif

# configure's FAMILY_SRC['x86'] (with its 86Box layer and ports) less
# vga/multi/input_menu.c (as for mos), audio/pcspk.c (an SDL speaker nothing
# calls) and hardware/romdb.c when another family has it
ifneq ($(filter x86,$(TARGETS)),)
DEFINES += -DHAVE_X86
SRCS    += cpu/x86/i8086.c \
           hardware/device/controller/i8237.c hardware/device/controller/i8259.c \
           hardware/device/storage/upd765.c hardware/device/timer/i8253.c \
           hardware/device/controller/i8255.c hardware/device/storage/ibm_hdc.c \
           hardware/device/serial/ins8250.c hardware/device/input/msmouse.c \
           vga/x86/pc_video_dev.c hardware/device/audio/pc_speaker.c \
           hardware/device/controller/i8237_dev.c hardware/device/controller/i8259_dev.c \
           hardware/device/controller/i8259_state.c hardware/device/timer/i8253_state.c \
           hardware/device/serial/ins8250_state.c \
           hardware/device/storage/upd765_dev.c hardware/device/timer/i8253_dev.c \
           hardware/device/controller/i8255_dev.c hardware/device/storage/ibm_hdc_dev.c \
           hardware/device/serial/ins8250_dev.c \
           hardware/machine/x86/machine_ibm5150.c \
           vga/x86/cga.c vga/x86/cgafont8x8.c vga/x86/mda.c vga/x86/mdafont8x14.c vga/x86/hercules.c \
           $(if $(filter mos rca z80,$(TARGETS)),,hardware/romdb.c) \
           src/x86_setup.c \
           compat/86box/device.c compat/86box/io.c compat/86box/timer.c \
           compat/86box/pic.c compat/86box/sound.c compat/86box/fm.c \
           compat/86box/dma.c compat/86box/absent.c compat/86box/mem.c \
           compat/86box/ports/novell_cardkey.c compat/86box/ports/snd_adlib.c \
           compat/86box/ports/snd_opl2_nuked.c compat/86box/ports/snd_cms.c \
           compat/86box/ports/snd_sb.c compat/86box/ports/snd_sb_dsp.c \
           compat/86box/ports/fifo.c compat/86box/ports/isarom.c
endif

# configure's FAMILY_SRC['mitsu']: the Nintendo Color TV-Game 6
ifneq ($(filter mitsu,$(TARGETS)),)
DEFINES += -DHAVE_MITSU
SRCS    += hardware/machine/other/machine_tvgame6.c \
           src/mitsu_setup.c
endif

# configure's FAMILY_SRC['other']: the Manchester Baby
ifneq ($(filter other,$(TARGETS)),)
DEFINES += -DHAVE_OTHER
SRCS    += cpu/other/ssem.c cpu/other/ssem_dev.c \
           hardware/machine/other/machine_baby.c \
           src/other_setup.c
endif

# configure's FAMILY_SRC['engine']: Zelda Classic 2.10, with the MIDI synth
# its music plays on
ifneq ($(filter engine,$(TARGETS)),)
DEFINES += -DHAVE_ENGINE
SRCS    += hardware/engine/zc210/zc210.c hardware/engine/zc210/zc210_qst.c \
           hardware/engine/zc210/zc210_link2.c hardware/engine/zc210/zc210_subscr.c \
           hardware/engine/zc210/zc210_dat.c hardware/engine/zc210/zc210_game.c \
           hardware/engine/zc210/zc210_spr.c hardware/engine/zc210/zc210_guydata.c \
           hardware/engine/zc210/zc210_guys.c hardware/engine/zc210/zc210_wpn.c \
           hardware/engine/zc210/zc210_en1.c hardware/engine/zc210/zc210_en2.c \
           hardware/engine/zc210/zc210_en3.c \
           hardware/engine/zc210/zc210_sound.c hardware/engine/zc210/zc210_title.c \
           hardware/engine/zc210/zc210_lens.c hardware/engine/zc210/zc210_ending.c \
           hardware/engine/zc210/zc210_math.c hardware/engine/zc210/zc210_net.c \
           audio/sf2.c audio/midisynth.c audio/smf.c \
           hardware/machine/engine/machine_zc210.c \
           src/engine_setup.c
endif

CFLAGS += $(DEFINES)

# The XP shims define __imp_ pointers and a naked trampoline in place of
# imports: keep them real objects, out of link-time optimisation
$(BUILD)/compat/xp/%.o: CFLAGS += -fno-lto
$(BUILD)/compat/xp/xp_mem.o: CFLAGS += -fno-builtin
OBJS   := $(patsubst %.c,$(BUILD)/%.o,$(SRCS))
RES    := $(BUILD)/gemu.res.o

# ── Rules ────────────────────────────────────────────────────────────────────

.PHONY: all bench clean package check-imports check-upstream sync generated
all: $(BUILD)/gemu.exe $(BUILD)/gemu.sym

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

# The exe's version resource takes GEMU's version from gemu.h, through a
# generated header (llvm-windres loses quotes in -D values, and llvm-rc
# can't join strings, so the text is written whole; a release, STAGE "",
# is just the numbers)
GEMU_H  := core/include/gemu/gemu.h
VER_H   := $(BUILD)/gemu_version.rc.h
gemu_ver = $(shell sed -n 's/^\#define GEMU_VERSION_$(1) *"*\([^ "]*\).*/\1/p' $(GEMU_H))

$(VER_H): $(GEMU_H)
	@mkdir -p $(dir $@)
	@printf '#define GEMU_MAJOR %s\n#define GEMU_MINOR %s\n#define GEMU_PATCH %s\n#define GEMU_VERSION_TEXT "%s.%s.%s%s"\n' \
	  $(call gemu_ver,MAJOR) $(call gemu_ver,MINOR) $(call gemu_ver,PATCH) \
	  $(call gemu_ver,MAJOR) $(call gemu_ver,MINOR) $(call gemu_ver,PATCH) \
	  '$(if $(call gemu_ver,STAGE), $(call gemu_ver,STAGE))' > $@

$(RES): packaging/windows/gemu.rc packaging/windows/gemu.ico $(VER_H)
	@mkdir -p $(dir $@)
	$(WINDRES) -I packaging/windows -I $(BUILD) $< -o $@

$(BUILD)/gemu.exe: $(OBJS) $(RES)
	$(CC) -o $@ $^ $(LDFLAGS) $(LIBS)
	@OBJDUMP=$(OBJDUMP) tools/check-imports.sh $@

# tests/bench/nes_bench.exe: the NES core's speed alone (no window, no sound),
# from gemu.exe's objects with machine_nes.c compiled into the tool itself
BENCH_OBJS := $(filter-out $(BUILD)/src/main.o $(BUILD)/hardware/machine/mos/machine_nes.o,$(OBJS))
$(BUILD)/nes_bench.exe: $(BUILD)/tests/bench/nes_bench.o $(BENCH_OBJS)
	$(CC) -o $@ $^ $(LDFLAGS) $(LIBS)
	@OBJDUMP=$(OBJDUMP) tools/check-imports.sh $@
# its function names for the profile: "RVA name", by address
# function names for the profiles (GEMU_STATS=2, nes_bench): "RVA name"
$(BUILD)/%.sym: $(BUILD)/%.exe tools/make-sym.sh
	@OBJDUMP=$(OBJDUMP) NM=$(LLVM_MINGW)/bin/llvm-nm tools/make-sym.sh $< > $@
# tests/bench/a26_bench.exe: the same for the Atari 2600
A26_BENCH_OBJS := $(filter-out $(BUILD)/src/main.o $(BUILD)/hardware/machine/mos/machine_atari2600.o,$(OBJS))
$(BUILD)/a26_bench.exe: $(BUILD)/tests/bench/a26_bench.o $(A26_BENCH_OBJS)
	$(CC) -o $@ $^ $(LDFLAGS) $(LIBS)
	@OBJDUMP=$(OBJDUMP) tools/check-imports.sh $@
# tests/bench/pc_bench.exe: the same for the IBM 5150 (with x86 in TARGETS)
PC_BENCH_OBJS := $(filter-out $(BUILD)/src/main.o $(BUILD)/hardware/machine/x86/machine_ibm5150.o,$(OBJS))
$(BUILD)/pc_bench.exe: $(BUILD)/tests/bench/pc_bench.o $(PC_BENCH_OBJS)
	$(CC) -o $@ $^ $(LDFLAGS) $(LIBS)
	@OBJDUMP=$(OBJDUMP) tools/check-imports.sh $@
PC_BENCH := $(if $(filter x86,$(TARGETS)),$(BUILD)/pc_bench.exe $(BUILD)/pc_bench.sym)
bench: $(BUILD)/nes_bench.exe $(BUILD)/nes_bench.sym $(BUILD)/a26_bench.exe $(BUILD)/a26_bench.sym $(PC_BENCH)

# pixp_agent.exe: lets the PC drive the Pi (tools/remote/pixp_remote.py)
$(BUILD)/pixp_agent.exe: $(BUILD)/tools/remote/pixp_agent.o $(BUILD)/compat/xp/xp_crt.o
	$(CC) -o $@ $^ $(LDFLAGS) -lws2_32 -lgdi32 -luser32
	@OBJDUMP=$(OBJDUMP) tools/check-imports.sh $@

check-imports: all
	@OBJDUMP=$(OBJDUMP) tools/check-imports.sh $(BUILD)/gemu.exe

# Extra CHIP-8 programs for the package (default: the Wii port's SD folder)
CHIP8_ROMS ?= $(wildcard $(HOME)/wiigemu/sd/gemu/chip8)
# Folder whose .nes games go in the package (default: upstream's roms/)
NES_ROMS   ?= $(wildcard $(HOME)/gemu/roms)

# Files are written over in place, not the folder made anew: a Remote
# Desktop session sharing dist/ may go on serving files it had open from a
# deleted folder.  (make clean empties it.)
package: all bench $(BUILD)/pixp_agent.exe
	@mkdir -p $(DIST)/roms/chip8
	$(STRIP) --strip-debug -o $(DIST)/gemu.exe $(BUILD)/gemu.exe
	cp $(BUILD)/gemu.sym packaging/README-PIXP.TXT packaging/bench.bat packaging/profile.bat $(DIST)/
	cp $(BUILD)/pixp_agent.exe $(DIST)/
	@mkdir -p $(DIST)/tests
	$(STRIP) --strip-debug -o $(DIST)/tests/nes_bench.exe $(BUILD)/nes_bench.exe
	$(STRIP) --strip-debug -o $(DIST)/tests/a26_bench.exe $(BUILD)/a26_bench.exe
	$(if $(PC_BENCH),$(STRIP) --strip-debug -o $(DIST)/tests/pc_bench.exe $(BUILD)/pc_bench.exe)
	cp $(BUILD)/nes_bench.sym $(BUILD)/a26_bench.sym $(if $(PC_BENCH),$(BUILD)/pc_bench.sym) \
	   $(wildcard tests/rdp/render_test.exe) $(DIST)/tests/
	cp roms/chip8/* $(DIST)/roms/chip8/
	$(if $(CHIP8_ROMS),cp -r "$(CHIP8_ROMS)"/. $(DIST)/roms/chip8/)
	$(if $(NES_ROMS),@mkdir -p $(DIST)/roms/nes)
	$(if $(NES_ROMS),cp "$(NES_ROMS)"/*.nes $(DIST)/roms/nes/)
	@echo "-> $(DIST)/"

check-upstream:
	@tools/sync-upstream.sh --check
	@TARGETS="$(TARGETS)" tools/gen-generated.sh --check

sync:
	@tools/sync-upstream.sh

generated:
	@TARGETS="$(TARGETS)" tools/gen-generated.sh

clean:
	rm -rf $(BUILD) dist

-include $(OBJS:.o=.d) $(BUILD)/tests/bench/nes_bench.d $(BUILD)/tests/bench/a26_bench.d \
         $(BUILD)/tests/bench/pc_bench.d
