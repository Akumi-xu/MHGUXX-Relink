#!/usr/bin/env python3
"""Check that an MHGF federation node answers the MHXX 1.5.1 lobby protocol.

Usage: python3 tools/federation_check.py [host[:port]] [--key KEY]

It sends the same S_LIST request as the MHXX runtime (lobby protocol 2, link protocol 0x5802)
and prints the hub count, latency, or the server's error code. No game files are needed.
"""
import hashlib
import os
import socket
import struct
import sys
import time

DEFAULT_SERVER = "hub.mekcck.online"
DEFAULT_PORT = 39510
LOBBY_PROTO = 2
LINK_PROTO = 0x5802
S_LIST, S_HUBS, S_ERROR = 1, 16, 20
HEADER = 40


def room_for(key: str) -> bytes:
    key = key.strip()
    if not key:
        return b"\0" * 16
    digest = hashlib.sha256(("MHXXRecomp matchmaking key:" + key).encode()).digest()
    return digest[:16]


def request(key: str) -> bytes:
    header = b"MHGS" + struct.pack("<HH", LOBBY_PROTO, LINK_PROTO) + room_for(key) + os.urandom(16)
    return struct.pack("<I", 1 + len(header)) + bytes([S_LIST]) + header


def recv_exact(sock: socket.socket, n: int) -> bytes:
    data = b""
    while len(data) < n:
        part = sock.recv(n - len(data))
        if not part:
            raise ConnectionError("server closed the connection")
        data += part
    return data


def main() -> int:
    args = sys.argv[1:]
    server, key = DEFAULT_SERVER, ""
    if "--key" in args:
        i = args.index("--key")
        if i + 1 >= len(args):
            print("--key needs a value", file=sys.stderr)
            return 2
        key = args[i + 1]
        del args[i:i + 2]
    if args:
        server = args[0]
    host, _, port = server.rpartition(":")
    if not host:
        host, port = port, str(DEFAULT_PORT)
    port = int(port)

    t0 = time.monotonic()
    try:
        with socket.create_connection((host, port), timeout=5) as sock:
            sock.settimeout(5)
            sock.sendall(request(key))
            size = struct.unpack("<I", recv_exact(sock, 4))[0]
            if size < 1 or size > (1 << 20) + 1:
                print(f"bad frame size {size}")
                return 1
            frame = recv_exact(sock, size)
    except OSError as error:
        print(f"{host}:{port}: {error}")
        return 1
    ms = (time.monotonic() - t0) * 1000
    kind = frame[0]
    if kind == S_ERROR and len(frame) >= 5:
        code = struct.unpack("<I", frame[1:5])[0]
        print(f"{host}:{port}: MHXX error code {code} ({ms:.1f} ms)")
        return 1
    if kind != S_HUBS or len(frame) < 5:
        print(f"{host}:{port}: unexpected answer type {kind} ({ms:.1f} ms)")
        return 1
    count = struct.unpack("<I", frame[1:5])[0]
    print(f"{host}:{port}: MHXX lobby OK, {count} hub(s), {ms:.1f} ms")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
