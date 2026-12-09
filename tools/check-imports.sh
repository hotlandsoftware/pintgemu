#!/bin/bash
# check-imports.sh EXE... - list every function an exe imports that PiXP
# (Windows XP SP1 on ARM) doesn't export, so it would fail to load there.
# Export lists: tools/pixp-exports/<dll>.txt, names taken from the DLLs in
# PiXP-setup-sd-BETA3.img (\arm), forwarded exports included.
# Exits 1 if anything is missing.
here=$(cd "$(dirname "$0")" && pwd)
objdump=${OBJDUMP:-$(ls ~/toolchains/llvm-mingw-*/bin/llvm-objdump 2>/dev/null | head -1)}
bad=0
for exe in "$@"; do
  while read -r dll fn; do
    list="$here/pixp-exports/$dll.txt"
    if [ ! -f "$list" ]; then echo "$exe: no export list for $dll.dll ($fn)"; bad=1
    elif ! grep -qxF "$fn" "$list"; then echo "$exe: MISSING $dll.dll!$fn"; bad=1; fi
  done < <("$objdump" -p "$exe" | awk '/DLL Name:/{d=tolower($3); sub(/\.dll$/,"",d); next}
                                       d && /^ +[0-9]+ +[A-Za-z_?@]/{print d, $2}')
done
[ $bad = 0 ] && echo "all imports found in PiXP"
exit $bad
