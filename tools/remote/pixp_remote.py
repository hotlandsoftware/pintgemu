#!/usr/bin/env python3
"""pixp_remote.py - drive the Pi through pixp_agent.exe (tools/remote/pixp_agent.c).

    pixp_remote.py serve              keep running: wait for the agent, pass requests on
    pixp_remote.py status             is the agent connected?
    pixp_remote.py run [-t S] CMD...  cmd /c CMD on the Pi (in the agent's folder), at
                                      most S seconds (default 60), then killed; prints
                                      its output, exits with its code
    pixp_remote.py start CMD...       cmd /c CMD in the background
    pixp_remote.py kill               end everything start started
    pixp_remote.py put LOCAL REMOTE   copy a file to the Pi
    pixp_remote.py get REMOTE LOCAL   copy a file from the Pi
    pixp_remote.py shot OUT.png       the Pi's screen
    pixp_remote.py key VK [MS]        press a key (Windows virtual-key code; + 256:
                                      with Shift)
    pixp_remote.py deploy             copy dist/GEMU's changed files over (the agent
                                      itself as pixp_agent.new.exe, then it restarts)

serve writes dist/GEMU/pixp_agent.ini (where the PC is, and a token the agent must
give first), listens for the agent on HOST:PORT (the Pi's network link only) and
for the other commands on a socket only this user can open.
"""
import hashlib
import json
import os
import socket
import struct
import sys
import threading
import zlib
from pathlib import Path

HOST = os.environ.get("PIXP_HOST", "10.42.0.1")   # this PC on the Pi's ethernet
PORT = int(os.environ.get("PIXP_PORT", "7878"))
ROOT = Path(__file__).resolve().parents[2]       # ~/pintgemu
DIST = ROOT / "dist" / "GEMU"
CONF = Path.home() / ".config" / "pixp_remote"
SOCK = Path(os.environ.get("XDG_RUNTIME_DIR", str(CONF))) / "pixp_remote.sock"


def send_msg(s, head, data=b""):
    body = head.encode() + b"\n" + data
    s.sendall(struct.pack("<I", len(body)) + body)


def recv_exact(s, n):
    b = bytearray()
    while len(b) < n:
        c = s.recv(min(n - len(b), 1 << 20))
        if not c:
            raise ConnectionError("connection closed")
        b += c
    return bytes(b)


def recv_msg(s):
    (n,) = struct.unpack("<I", recv_exact(s, 4))
    body = recv_exact(s, n)
    i = body.find(b"\n")
    return (body.decode(errors="replace"), b"") if i < 0 else (body[:i].decode(errors="replace"), body[i + 1:])


# ── serve ─────────────────────────────────────────────────────────────────────

def token():
    CONF.mkdir(parents=True, exist_ok=True)
    f = CONF / "token"
    if not f.exists():
        f.write_text(os.urandom(16).hex())
        f.chmod(0o600)
    return f.read_text().strip()


class Agent:
    def __init__(self):
        self.sock = None
        self.name = None
        self.lock = threading.Lock()

    def request(self, head, data):
        with self.lock:
            if not self.sock:
                return "ERR the agent isn't connected", b""
            try:
                send_msg(self.sock, head, data)
                return recv_msg(self.sock)
            except OSError as e:
                self.sock = None
                return f"ERR lost the agent: {e}", b""


def serve():
    tok = token()
    DIST.mkdir(parents=True, exist_ok=True)
    (DIST / "pixp_agent.ini").write_text(f"host={HOST}\r\nport={PORT}\r\ntoken={tok}\r\n")
    agent = Agent()

    def accept_agents():
        ls = socket.socket()
        ls.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        ls.bind((HOST, PORT))
        ls.listen(2)
        print(f"waiting for pixp_agent on {HOST}:{PORT}", flush=True)
        while True:
            c, addr = ls.accept()
            try:
                c.settimeout(10)
                head, _ = recv_msg(c)
                parts = head.split()
                if len(parts) < 2 or parts[0] != "HELLO" or parts[1] != tok:
                    print(f"refused {addr[0]}: wrong token", flush=True)
                    c.close()
                    continue
                c.settimeout(None)
                c.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                c.setsockopt(socket.SOL_SOCKET, socket.SO_KEEPALIVE, 1)
                with agent.lock:
                    if agent.sock:
                        agent.sock.close()
                    agent.sock, agent.name = c, f"{parts[2] if len(parts) > 2 else '?'} ({addr[0]})"
                print(f"agent connected: {agent.name}", flush=True)
            except (OSError, ConnectionError) as e:
                print(f"agent hello failed: {e}", flush=True)
                c.close()

    threading.Thread(target=accept_agents, daemon=True).start()

    if SOCK.exists():
        SOCK.unlink()
    us = socket.socket(socket.AF_UNIX)
    old = os.umask(0o077)
    us.bind(str(SOCK))
    os.umask(old)
    us.listen(4)
    while True:
        c, _ = us.accept()

        def client(c=c):
            try:
                head, data = recv_msg(c)
                if head == "STATUS":
                    send_msg(c, f"OK {agent.name}" if agent.sock else "ERR the agent isn't connected")
                else:
                    h, d = agent.request(head, data)
                    send_msg(c, h, d)
            except (OSError, ConnectionError):
                pass
            finally:
                c.close()

        threading.Thread(target=client, daemon=True).start()


# ── commands ──────────────────────────────────────────────────────────────────

def ask(head, data=b""):
    s = socket.socket(socket.AF_UNIX)
    try:
        s.connect(str(SOCK))
    except OSError:
        sys.exit("pixp_remote: the server isn't running (pixp_remote.py serve)")
    send_msg(s, head, data)
    h, d = recv_msg(s)
    s.close()
    if h.startswith("ERR"):
        sys.exit(f"pixp_remote: {h[4:]}")
    return h, d


def write_png(path, w, h, bgrx):
    raw = bytearray()
    for y in range(h):
        row = bgrx[y * w * 4:(y + 1) * w * 4]
        rgb = bytearray(w * 3)
        rgb[0::3] = row[2::4]
        rgb[1::3] = row[1::4]
        rgb[2::3] = row[0::4]
        raw += b"\0" + rgb

    def chunk(t, b):
        return struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b) & 0xFFFFFFFF)

    Path(path).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
                           chunk(b"IDAT", zlib.compress(bytes(raw), 6)) + chunk(b"IEND", b""))


# what the Pi writes (results copied back by hand earlier): never sent over
RESULTS = {"gemu_profile.txt", "gemu_stats.txt", "bench.txt", "nes_profile.txt", "stats.txt"}


def deploy():
    CONF.mkdir(parents=True, exist_ok=True)
    seen_f = CONF / "deployed.json"
    seen = json.loads(seen_f.read_text()) if seen_f.exists() else {}
    status = ask("STATUS")[0]
    seen = seen.get(status, {})
    new_agent = False
    sent = 0
    for f in sorted(DIST.rglob("*")):
        if not f.is_file():
            continue
        rel = f.relative_to(DIST).as_posix()
        if rel in RESULTS:
            continue
        data = f.read_bytes()
        h = hashlib.sha1(data).hexdigest()
        if seen.get(rel) == h:
            continue
        remote = "pixp_agent.new.exe" if rel == "pixp_agent.exe" else rel
        ask(f"PUT {remote}", data)
        print(f"  {rel} ({len(data)} bytes)")
        seen[rel] = h
        sent += 1
        new_agent |= rel == "pixp_agent.exe"
    allseen = json.loads(seen_f.read_text()) if seen_f.exists() else {}
    allseen[status] = seen
    seen_f.write_text(json.dumps(allseen, indent=1))
    print(f"{sent} files sent")
    if new_agent:
        ask("UPDATE")
        print("the agent is restarting with its new copy")


def main(argv):
    if not argv:
        sys.exit(__doc__)
    cmd, args = argv[0], argv[1:]
    if cmd == "serve":
        serve()
    elif cmd == "status":
        print(ask("STATUS")[0][3:])
    elif cmd == "run":
        t = 60.0
        if args[:1] == ["-t"]:
            t, args = float(args[1]), args[2:]
        h, d = ask(f"RUN {int(t * 1000)}", " ".join(args).encode())
        sys.stdout.write(d.decode("cp437", errors="replace").replace("\r\n", "\n"))
        _, code, timed_out = h.split()
        if timed_out == "1":
            print(f"[killed after {t:g} s]")
        sys.exit(int(code) & 255)
    elif cmd == "start":
        print("pid", ask("START", " ".join(args).encode())[0].split()[1])
    elif cmd == "kill":
        ask("KILL")
    elif cmd == "put":
        ask(f"PUT {args[1]}", Path(args[0]).read_bytes())
    elif cmd == "get":
        Path(args[1]).write_bytes(ask(f"GET {args[0]}")[1])
    elif cmd == "shot":
        h, d = ask("SHOT")
        _, w, hh = h.split()
        write_png(args[0], int(w), int(hh), d)
        print(f"{args[0]}: {w}x{hh}")
    elif cmd == "key":
        ask(f"KEY {int(args[0], 0)} {int(args[1]) if len(args) > 1 else 100}")
    elif cmd == "deploy":
        deploy()
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
