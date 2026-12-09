@echo off
rem Play Super Mario Bros. with the speed readout and the profile on.
rem Play for half a minute or so, then close the GEMU window.
cd /d "%~dp0"
set GEMU_STATS=2
gemu.exe -M nes -cartridge roms\nes\smb.nes 2> gemu_stats.txt
type gemu_stats.txt
rem Remote Desktop with this folder's drive shared: hand the results back
if exist \\tsclient\gemu\ (
    copy /y gemu_stats.txt \\tsclient\gemu\gemu_stats.txt >nul
    if exist gemu_profile.txt copy /y gemu_profile.txt \\tsclient\gemu\gemu_profile.txt >nul
    echo.
    echo gemu_stats.txt and gemu_profile.txt copied to \\tsclient\gemu
)
echo.
pause
