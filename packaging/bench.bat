@echo off
rem How fast GEMU's NES core runs on this machine, and where the time goes.
rem Double-click it.  Takes about a minute.  Everything it prints is also
rem kept in bench.txt (and the full profile in nes_profile.txt).
cd /d "%~dp0"
echo Running the NES benchmark, please wait about a minute...
echo.
tests\nes_bench.exe roms\nes\smb.nes roms\nes\SMB3.nes > bench.txt 2>&1
type bench.txt
rem Remote Desktop with this folder's drive shared: hand the results back
if exist \\tsclient\gemu\ (
    copy /y bench.txt \\tsclient\gemu\bench.txt >nul
    copy /y nes_profile.txt \\tsclient\gemu\nes_profile.txt >nul
    echo.
    echo bench.txt and nes_profile.txt copied to \\tsclient\gemu
)
echo.
pause
