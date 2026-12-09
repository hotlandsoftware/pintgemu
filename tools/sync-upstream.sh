#!/bin/bash
# sync-upstream.sh [--check] - copy GEMU's files listed in tools/upstream-files.txt
# into this tree, at the same paths, unchanged.  With --check, only report the
# ones that differ from upstream (exit 1 if any do).
#   GEMU=/path/to/gemu  (default: ~/gemu)
set -e
here=$(cd "$(dirname "$0")/.." && pwd)
gemu=${GEMU:-$HOME/gemu}
check=0; [ "$1" = --check ] && check=1
diffs=0
while read -r f; do
  [ -z "$f" ] && continue
  if [ ! -f "$gemu/$f" ]; then echo "missing upstream: $f"; diffs=1; continue; fi
  if [ $check = 1 ]; then
    cmp -s "$gemu/$f" "$here/$f" || { echo "differs: $f"; diffs=1; }
  else
    mkdir -p "$here/$(dirname "$f")"; cp -p "$gemu/$f" "$here/$f"
  fi
done < "$here/tools/upstream-files.txt"
[ $check = 1 ] && { [ $diffs = 0 ] && echo "all upstream files match $gemu"; exit $diffs; }
echo "copied $(grep -c . "$here/tools/upstream-files.txt") files from $gemu"
