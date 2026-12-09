#!/bin/bash
# make-sym.sh EXE - the exe's functions as "RVA name" lines, by address, for
# tests/bench/nes_bench.c's profile.   OBJDUMP=llvm-objdump NM=llvm-nm
set -e
base=$("$OBJDUMP" -p "$1" | awk '/^ImageBase/ {print $2}')
"$NM" -n --defined-only "$1" |
  awk -v base="$((16#$base))" 'tolower($2) == "t" { printf "%x %s\n", strtonum("0x" $1) - base, $3 }'
