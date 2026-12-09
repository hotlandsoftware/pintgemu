#!/bin/bash
# gen-generated.sh - regenerate generated/ (machine and device tables) with
# upstream GEMU's configure, for the families in TARGETS (default: chip8).
# configure writes build.ninja into its source tree, so it runs on a copy in a
# temporary directory; ~/gemu itself is not touched.  With --check, only
# report whether generated/ matches what upstream would make (exit 1 if not):
# a stale table (say a ROM's address) builds fine but runs wrong.
#   GEMU=/path/to/gemu  TARGETS="chip8"
set -e
here=$(cd "$(dirname "$0")/.." && pwd)
gemu=${GEMU:-$HOME/gemu}
targets=$(echo "${TARGETS:-chip8}" | tr ' ' ',')
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
rsync -a --exclude=/reference --exclude=/snapshots --exclude='/build*' \
      --exclude='/bin*' --exclude=/.git --exclude=/roms "$gemu/" "$tmp/"
(cd "$tmp" && python3 -I configure --target-list="$targets" \
      --disable-sdl --disable-ttf --disable-crypto >/dev/null)
if [ "$1" = --check ]; then
  if diff -r "$tmp/build/generated" "$here/generated" >/dev/null; then
    echo "generated/ matches $gemu"; exit 0
  fi
  diff -rq "$tmp/build/generated" "$here/generated" | sed "s|$tmp/build/||"
  echo "generated/ is stale: run make generated"; exit 1
fi
rm -rf "$here/generated"
mkdir -p "$here/generated"
cp "$tmp"/build/generated/* "$here/generated/"
echo "generated/ updated for: $targets"
