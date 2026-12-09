#!/usr/bin/env python3
"""profile_lines.py PROFILE [EXE] [N] - name the source lines a GEMU_STATS=2 profile hit.

PROFILE is a gemu_profile.txt (its "@ rva hits" lines, one per 16-byte bucket);
EXE the build with debug information it came from (default build/gemu.exe).
Prints the busiest functions counting inlined code where it came from, then the
busiest source lines.
"""
import collections
import glob
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
prof = sys.argv[1]
exe = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "build", "gemu.exe")
top = int(sys.argv[3]) if len(sys.argv) > 3 else 40
a2l = sorted(glob.glob(os.path.expanduser("~/toolchains/llvm-mingw-*-msvcrt-*/bin/llvm-addr2line")))[0]

buckets = []
total = None
for line in open(prof):
    if line.startswith("@ "):
        _, rva, hits = line.split()
        buckets.append((int(rva, 16), int(hits)))
    elif total is None and "samples" in line:
        total = int(line.split()[0])
hit_sum = sum(h for _, h in buckets)
total = total or hit_sum

# the middle of each bucket, as a virtual address (image base 0x400000)
addrs = "\n".join(hex(0x400000 + rva + 8) for rva, _ in buckets)
# llvm-addr2line -a: each address, then its (function, file:line) pairs, innermost first
res = subprocess.run([a2l, "-f", "-i", "-a", "-e", exe], input=addrs + "\n", capture_output=True,
                     text=True).stdout.splitlines()
frames = []
cur = None
for l in res:
    if l.startswith("0x"):
        cur = []
        frames.append(cur)
    else:
        cur.append(l)

by_func = collections.Counter()      # innermost function (inlined code counted where it came from)
by_line = collections.Counter()
for (rva, hits), fr in zip(buckets, frames):
    pairs = [(fr[i], fr[i + 1]) for i in range(0, len(fr) - 1, 2)]
    if not pairs:
        continue
    fn, loc = pairs[0]
    loc = loc.replace(ROOT + "/", "").split(" ")[0]
    chain = " < ".join(p[0] for p in pairs[:3])
    by_func[chain] += hits
    by_line[f"{loc} ({fn})"] += hits

print(f"{total} samples, {hit_sum} in the exe")
print("\nby function (innermost < caller < caller):")
for k, v in by_func.most_common(top):
    print(f"  {100.0 * v / total:5.1f}%  {k}")
print("\nby line:")
for k, v in by_line.most_common(top):
    print(f"  {100.0 * v / total:5.1f}%  {k}")
