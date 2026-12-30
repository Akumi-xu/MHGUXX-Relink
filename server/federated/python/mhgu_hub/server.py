# SPDX-License-Identifier: MulanPSL-2.0
# Federation code Copyright (c) 2026 MEKCCK / MHRelink; based on the original hub server, Copyright (c) 2026 Rokk; its MIT notice is in the repository's THIRD_PARTY_NOTICES.

"""The hub server: client protocol, TCP splice, UDP relay and PRESENCE."""

from __future__ import annotations

import asyncio
import hashlib
import json
import logging
import os
import random
import socket
import struct
import time
from dataclasses import dataclass, field

from . import protocol as P
from .config import Config, Settings
from .identity import Identity
from .federation import Federation
from .players_db import PlayerDB
from .tls import ControlTLS

log = logging.getLogger("mhgu_hub")


def rand64() -> int:
    return int.from_bytes(os.urandom(8), "little")


def rand32() -> int:
    return int.from_bytes(os.urandom(4), "little")


def split_addr(addr: str) -> tuple[str | None, int]:
    if addr.startswith("["):
        host, _, port = addr[1:].partition("]:")
        return host, int(port)
    if addr.startswith(":"):
        return None, int(addr[1:])
    host, _, port = addr.rpartition(":")
    if not host:
        return None, int(port)
    return host, int(port)


def format_addr(addr: tuple) -> str:
    return f"{addr[0]}:{addr[1]}"


class Bucket:
    def __init__(self, rate: float, burst: float):
        self.rate, self.burst = rate, burst
        self.tokens = burst
        self.last = time.monotonic()

    def _refill(self):
        now = time.monotonic()
        self.tokens = min(self.burst, self.tokens + (now - self.last) * self.rate)
        self.last = now

    def take(self, n: float) -> bool:
        self._refill()
        if self.tokens < n:
            return False
        self.tokens -= n
        return True

    def wait(self, n: float) -> float:
        self._refill()
        self.tokens -= n
        if self.tokens >= 0:
            return 0.0
        return -self.tokens / self.rate


@dataclass
class Hub:
    id: int
    room: bytes
    link_proto: int
    code: bytes
    info: bytes
    writer: asyncio.StreamWriter
    out: asyncio.Queue
    ip: str
    created: float = field(default_factory=time.monotonic)
    joins: int = 0
    mods: bytes = b""


@dataclass
class Pending:
    hub: Hub
    host: asyncio.Future
    finished: asyncio.Event = field(default_factory=asyncio.Event)


@dataclass
class Pair:
    id: int
    secrets: list[int]
    dkey: int
    lim: Bucket
    hub_id: int
    player: str
    peer: int = -1
    addrs: list = field(default_factory=lambda: [None, None])
    direct: list = field(default_factory=lambda: [False, False])
    fed_player: bool = False


@dataclass
class Presence:
    friends: set
    removed: set
    state: int
    code: bytes
    name: str
    seen: float


@dataclass
class IpState:
    conns: int = 0
    hubs: int = 0
    req: Bucket | None = None
    seen: float = field(default_factory=time.monotonic)


ListEntry = P.ListEntry


class ClientConn:
    def __init__(self, reader: asyncio.StreamReader, writer: asyncio.StreamWriter, ip: str):
        self.reader = reader
        self.writer = writer
        self.ip = ip
        self.owned = True

    async def close(self):
        if self.writer.is_closing():
            return
        self.writer.close()
        try:
            await self.writer.wait_closed()
        except (ConnectionError, OSError):
            pass


class UDPProtocol(asyncio.DatagramProtocol):
    def __init__(self, server: "Server"):
        self.server = server

    def connection_made(self, transport):
        self.server.udp_transport = transport

    def datagram_received(self, data: bytes, addr):
        self.server.on_udp(data, addr)


class Server:
    def __init__(self, cfg: Config):
        self.cfg = cfg
        self.identity: Identity = Identity.load(cfg.identity_file)
        if cfg.web and not cfg.web_token:
            cfg.web_token = os.urandom(12).hex()
        self.tcp_server = None
        self.control_server = None
        self.control_port = 0
        self.control_host = ""
        self.tls = ControlTLS(self.identity)
        self.udp_transport = None
        self.conns = 0
        self.hubs: dict[int, Hub] = {}
        self.codes: dict[bytes, Hub] = {}
        self.pending: dict[int, Pending] = {}
        self.pairs: dict[int, Pair] = {}
        self.ips: dict[str, IpState] = {}
        self.online: dict[bytes, Presence] = {}
        self.ip_friends: dict[str, dict[bytes, float]] = {}
        self.listed_by: dict[bytes, dict[bytes, float]] = {}
        self.bridges: dict[int, "Bridge"] = {}
        self.bridge_by_remote: dict[tuple[int, int], int] = {}
        self._writers: set[asyncio.StreamWriter] = set()
        self.presence_subs: list["PresenceSub"] = []
        self.next_sub = 0
        self._settings = cfg.settings()
        self.started = time.monotonic()
        self.tasks: list[asyncio.Task] = []
        self.fed = Federation(self)
        self.fed.load_state()
        self.player_db: PlayerDB | None = None
        self.banned_friends: set[str] = set()
        self.banned_ips: set[str] = set()
        if cfg.player_db:
            try:
                self.player_db = PlayerDB(cfg.player_db)
                self.banned_friends = self.player_db.banned_friends()
                self.banned_ips = self.player_db.banned_ips()
            except Exception as exc:
                log.warning("player db %s: %s", cfg.player_db, exc)

    # ---- lifecycle -------------------------------------------------------

    @property
    def settings(self) -> Settings:
        return self._settings

    async def start(self):
        host, port = split_addr(self.cfg.addr)
        self.tcp_server = await asyncio.start_server(self.handle_client, host or "0.0.0.0", port, reuse_address=True)
        actual = self.tcp_server.sockets[0].getsockname()
        self.port = actual[1]
        loop = asyncio.get_running_loop()
        await loop.create_datagram_endpoint(
            lambda: UDPProtocol(self), local_addr=(host or "0.0.0.0", self.port)
        )
        if self.cfg.control_addr:
            control_host, control_port = split_addr(self.cfg.control_addr)
            self.control_server = await asyncio.start_server(
                self.handle_control, control_host or "0.0.0.0", control_port,
                ssl=self.tls.server_context(), ssl_handshake_timeout=self.cfg.handshake,
                reuse_address=True,
            )
            actual = self.control_server.sockets[0].getsockname()
            self.control_host, self.control_port = actual[0], actual[1]
        self.tasks.append(asyncio.create_task(self.janitor()))
        if self.cfg.web:
            from .web import serve_web

            self.tasks.append(asyncio.create_task(serve_web(self)))
        if self.cfg.federation_presence:
            self.tasks.append(asyncio.create_task(self.fed.presence_supervisor()))
        if self.player_db is not None:
            self.tasks.append(asyncio.create_task(self.fed_sync_loop()))
        if self.cfg.discover_lan:
            self.tasks.append(asyncio.create_task(self.fed.discovery()))
        if self.cfg.federate:
            self.tasks.append(asyncio.create_task(self.fed.gossip_loop()))
        return self

    @property
    def addr(self) -> tuple[str, int]:
        return self.tcp_server.sockets[0].getsockname()[:2]

    @property
    def control_addr(self) -> tuple[str, int]:
        return (self.control_host, self.control_port)

    async def close(self):
        if self.tcp_server:
            self.tcp_server.close()
        if self.control_server:
            self.control_server.close()
        self.fed.close()
        for writer in list(self._writers):
            writer.close()
        if self.udp_transport:
            self.udp_transport.close()
        for task in self.tasks + self.fed._presence_tasks:
            task.cancel()
        await asyncio.gather(*self.tasks, *self.fed._presence_tasks, return_exceptions=True)
        for hub in list(self.hubs.values()):
            hub.writer.close()
        for writer in list(self._writers):
            try:
                await asyncio.wait_for(writer.wait_closed(), 0.5)
            except (asyncio.TimeoutError, ConnectionError, OSError):
                pass
        if self.tcp_server:
            # 3.12+ waits for active connections; they were closed above/with the tasks.
            try:
                await asyncio.wait_for(self.tcp_server.wait_closed(), 2)
            except asyncio.TimeoutError:
                pass
        if self.control_server:
            try:
                await asyncio.wait_for(self.control_server.wait_closed(), 2)
            except asyncio.TimeoutError:
                pass
        self.tls.close()

    # ---- logging and limits ---------------------------------------------

    def note(self, line: str):
        log.info(line)
        if not hasattr(self, "log_lines"):
            self.log_lines: list[str] = []
        self.log_lines.append(time.strftime("%H:%M:%S ") + line)
        del self.log_lines[:-300]

    def vlog(self, fmt: str, *args):
        if self.cfg.verbose:
            log.info(fmt, *args)

    def key_mismatch(self, room: bytes) -> bool:
        return bool(self.cfg.key) and room != P.room_from_key(self.cfg.key)

    def _ip(self, ip: str) -> IpState:
        st = self.ips.get(ip)
        if st is None:
            st = IpState(req=Bucket(self.cfg.req_rate, self.cfg.req_burst))
            self.ips[ip] = st
        st.seen = time.monotonic()
        return st

    def admit(self, ip: str) -> bool:
        st = self._ip(ip)
        if self.conns >= self.cfg.max_conns or st.conns >= self.cfg.max_conns_per_ip:
            return False
        self.conns += 1
        st.conns += 1
        return True

    def release(self, ip: str):
        self.conns -= 1
        st = self.ips.get(ip)
        if st:
            st.conns -= 1
            st.seen = time.monotonic()

    def allow_request(self, ip: str) -> bool:
        st = self.ips.get(ip)
        return bool(st and st.req and st.req.take(1))

    # ---- client dispatch ------------------------------------------------

    async def handle_client(self, reader: asyncio.StreamReader, writer: asyncio.StreamWriter):
        peer = writer.get_extra_info("peername")
        ip = peer[0] if peer else "?"
        if ip in self.banned_ips:
            writer.close()
            return
        if not self.admit(ip):
            writer.close()
            return
        self._writers.add(writer)
        conn = ClientConn(reader, writer, ip)
        try:
            try:
                typ, payload = await asyncio.wait_for(P.read_frame(reader), self.cfg.handshake)
            except (asyncio.TimeoutError, asyncio.IncompleteReadError, ConnectionError, ValueError):
                return
            if typ in (P.T_FED_HELLO, P.T_FED_HELLO2):
                conn.owned = False
                await self.fed.serve_peer(conn, typ, payload, tls=False)
                return
            try:
                header = P.parse_header(payload)
            except ValueError as exc:
                if str(exc) == "version":
                    await P.send_error(writer, P.ERR_VERSION)
                return
            room = self.meet(header.room)
            if self.key_mismatch(room):
                await P.send_error(writer, P.ERR_NOT_FOUND)
                return
            if not self.settings.serves(header.link_proto):
                if typ == P.T_HOST:
                    self.vlog("hub refused (protocol %s, %s)", header.link_proto, P.room_name(room))
                await P.send_error(writer, P.ERR_VERSION)
                return
            body = payload[header.size :]
            # Session codes, HUBS4, FIND and PRESENCE are MHGU's (lobby protocol 1, link protocol 4 up to 0x3401).
            # MHXX (0x5802), MH Rise (0x5201/0x5202) and MH3U/MH4U (0x3401/0x3402/0x3501/0x3502) use the old HUBS form.
            v4 = (header.server_proto == P.SERVER_PROTO
                  and P.PROTO_SESSIONS <= header.link_proto < P.PROTO_MH4U_US)
            if typ == P.T_LIST:
                if not self.allow_request(ip):
                    await P.send_error(writer, P.ERR_BUSY)
                    return
                await self.list(conn, header.link_proto, room, v4)
            elif typ == P.T_HOST:
                code = b""
                if v4 and len(body) >= P.NETINFO_SIZE + P.CODE_LEN:
                    raw = body[P.NETINFO_SIZE : P.NETINFO_SIZE + P.CODE_LEN]
                    if raw != P.ZERO_CODE:
                        if not P.code_ok(raw):
                            await P.send_error(writer, P.ERR_BAD_REQ)
                            return
                        code = raw
                mods = b""
                if header.link_proto >= P.PROTO_MODS and len(body) > P.NETINFO_SIZE + P.CODE_LEN:
                    mods = P.mods_of(body[P.NETINFO_SIZE + P.CODE_LEN :])
                if len(body) < P.NETINFO_SIZE or not P.info_ok(body[: P.NETINFO_SIZE]):
                    await P.send_error(writer, P.ERR_BAD_REQ)
                    return
                await self.host(conn, header.link_proto, room, body[: P.NETINFO_SIZE], code, mods)
            elif typ == P.T_ATTACH:
                if len(body) < 8:
                    return
                await self.attach(conn, struct.unpack("<Q", body[:8])[0])
            elif typ == P.T_JOIN:
                if len(body) < 8:
                    return
                code = None
                if v4 and len(body) >= 8 + P.CODE_LEN and body[8 : 8 + P.CODE_LEN] != P.ZERO_CODE:
                    code = body[8 : 8 + P.CODE_LEN]
                if not self.allow_request(ip):
                    await P.send_error(writer, P.ERR_BUSY)
                    return
                await self.join(conn, header.link_proto, room, struct.unpack("<Q", body[:8])[0], code, False, -1)
            elif typ == P.T_FIND:
                if not v4 or len(body) < P.CODE_LEN:
                    await P.send_error(writer, P.ERR_BAD_REQ)
                    return
                if not self.allow_request(ip):
                    await P.send_error(writer, P.ERR_BUSY)
                    return
                await self.find(conn, header.link_proto, body[: P.CODE_LEN])
            elif typ == P.T_PRESENCE:
                if not v4:
                    await P.send_error(writer, P.ERR_BAD_REQ)
                    return
                if not self.allow_request(ip):
                    await P.send_error(writer, P.ERR_BUSY)
                    return
                await self.presence(conn, body)
        except (ConnectionError, asyncio.IncompleteReadError, OSError):
            pass
        except Exception:
            log.exception("connection error from %s", ip)
        finally:
            if conn.owned:
                await conn.close()
            self._writers.discard(writer)
            self.release(ip)

    async def handle_control(self, reader: asyncio.StreamReader, writer: asyncio.StreamWriter):
        """TLS control plane: only MHGF v3 frames, never game traffic."""
        peer = writer.get_extra_info("peername")
        ip = peer[0] if peer else "?"
        if not self.admit(ip):
            writer.close()
            return
        self._writers.add(writer)
        conn = ClientConn(reader, writer, ip)
        try:
            try:
                typ, payload = await asyncio.wait_for(
                    P.read_frame(reader, P.FED_MAX_FRAME), self.cfg.handshake
                )
            except (asyncio.TimeoutError, asyncio.IncompleteReadError, ConnectionError, ValueError):
                return
            if typ != P.T_FED_HELLO3 or P.hello_version(payload) != P.FED_VERSION3:
                await P.send_error(writer, P.ERR_VERSION)
                return
            conn.owned = False
            await self.fed.serve_peer(conn, typ, payload, tls=True)
        except (ConnectionError, asyncio.IncompleteReadError, OSError):
            pass
        except Exception:
            log.exception("control connection error from %s", ip)
        finally:
            if conn.owned:
                await conn.close()
            self._writers.discard(writer)
            self.release(ip)

    def meet(self, room: bytes) -> bytes:
        if room == P.PHONE_ROOM and not self.settings.separate_phones:
            return P.PUBLIC_ROOM
        return room

    # ---- LIST / FIND ----------------------------------------------------

    def pick(self, entries: list[ListEntry], maximum: int) -> list[ListEntry]:
        for e in entries:
            e.rank = (0 if e.info[P.NI_NODE_COUNT] < e.info[P.NI_NODE_MAX] else 2) + (
                1 if P.passcoded(e.info) else 0
            )
        maximum = max(maximum, 0)
        if len(entries) > maximum:
            random.shuffle(entries)
            entries.sort(key=lambda e: e.rank)
            entries = entries[:maximum]
        entries.sort(key=lambda e: (e.rank, -e.info[P.NI_NODE_COUNT], -e.created))
        return entries

    def write_hubs(self, writer, session: bool, proto: int, entries: list[ListEntry]):
        mods_cap = session and proto >= P.PROTO_MODS
        out = bytearray(P.u32(len(entries)))
        for e in entries:
            out += P.u64(e.id)
            if session:
                out += struct.pack("<H", e.link_proto)
                out += e.code
            out += e.info
            if mods_cap:
                out += struct.pack("<H", len(e.mods))
                out += e.mods
        t = P.T_HUBS5 if mods_cap else (P.T_HUBS4 if session else P.T_HUBS)
        return P.write_frame(writer, P.frame(t, bytes(out)))

    async def list(self, conn: ClientConn, link_proto: int, room: bytes, session: bool):
        group = self.settings.group(link_proto)
        hubs: list[ListEntry] = []
        searches: list[ListEntry] = []
        for h in self.hubs.values():
            hroom = self.meet(h.room)
            if self.settings.group(h.link_proto) != group or hroom != room:
                continue
            entry = ListEntry(h.id, h.info, h.created, h.link_proto, h.code, h.mods)
            (searches if P.hunt_search(h.info) else hubs).append(entry)
        if not self.key_mismatch(room):
            await self.fed.refresh(room)
            local = hubs + searches
            for e in self.fed.list_entries(room, link_proto, local):
                (searches if P.hunt_search(e.info) else hubs).append(e)
        entries = self.pick(hubs, self.cfg.list_max) + self.pick(searches, self.cfg.list_search_max)
        await self.write_hubs(conn.writer, session, link_proto, entries)

    async def find(self, conn: ClientConn, link_proto: int, code: bytes):
        group = self.settings.group(link_proto)
        entries = []
        h = self.codes.get(code)
        if h and self.settings.group(h.link_proto) == group:
            entries.append(ListEntry(h.id, h.info, h.created, h.link_proto, h.code, h.mods))
        if not entries:
            remote = await self.fed.find(code)
            if remote:
                entries.append(ListEntry(remote.alias, remote.info, remote.created, remote.link_proto, remote.code,
                                         remote.ad.mods if remote.ad is not None else b""))
        await self.write_hubs(conn.writer, True, link_proto, entries)

    # ---- HOST -----------------------------------------------------------

    async def host(self, conn: ClientConn, link_proto: int, room: bytes, info: bytes, code: bytes, mods: bytes = b""):
        blocked = P.blocked_mod(mods)
        if blocked:
            self.vlog("hub refused: blocked mod %s", blocked)
            await P.send_error(conn.writer, P.ERR_MOD_BLOCKED)
            return
        hub = None
        has_code = bool(code)
        try:
            if not self.settings.serves(link_proto):
                await P.send_error(conn.writer, P.ERR_VERSION)
                return
            st = self._ip(conn.ip)
            if len(self.hubs) >= self.cfg.max_hubs or st.hubs >= self.cfg.max_hubs_per_ip:
                await P.send_error(conn.writer, P.ERR_BUSY)
                return
            stale = None
            if has_code:
                old = self.codes.get(code)
                if old is not None:
                    if old.ip != conn.ip or not P.same_hub(old.info, info):
                        await P.send_error(conn.writer, P.ERR_CODE_TAKEN)
                        return
                    stale = old
            hub_id = 0
            while hub_id == 0 or hub_id in self.hubs:
                hub_id = rand64()
            if stale is not None:
                stale.writer.close()
                self.hubs.pop(stale.id, None)
            hub = Hub(hub_id, room, link_proto, code, info, conn.writer, asyncio.Queue(maxsize=16), conn.ip)
            hub.mods = mods
            self.hubs[hub_id] = hub
            if has_code:
                self.codes[code] = hub
            st.hubs += 1
            self.vlog("hub %016x up (%d players, protocol %d, %s)", hub_id, info[P.NI_NODE_COUNT], link_proto, P.room_name(room))
            hosted_payload = P.u64(hub_id) + (bytes([P.HOSTED_MODS]) if link_proto >= P.PROTO_MODS else b"")
            await P.write_frame(conn.writer, P.frame(P.T_HOSTED, hosted_payload))

            async def writer_task():
                while True:
                    try:
                        data = await asyncio.wait_for(hub.out.get(), self.cfg.ping_every)
                    except asyncio.TimeoutError:
                        data = P.frame(P.T_PING)
                    try:
                        await P.write_frame(hub.writer, data)
                    except (ConnectionError, OSError):
                        conn.writer.close()
                        return

            wt = asyncio.create_task(writer_task())
            try:
                while True:
                    try:
                        typ, payload = await asyncio.wait_for(P.read_frame(conn.reader), self.cfg.ping_every * 3)
                    except (asyncio.TimeoutError, asyncio.IncompleteReadError, ConnectionError, ValueError):
                        break
                    if typ == P.T_UPDATE:
                        if not P.info_ok(payload) or not P.same_hub(hub.info, payload):
                            break
                        hub.info = payload
                    elif typ == P.T_MODS:
                        if link_proto < P.PROTO_MODS:
                            break
                        m = P.mods_of(payload)
                        blocked = P.blocked_mod(m)
                        if blocked:
                            self.vlog("hub refused: blocked mod %s in MODS", blocked)
                            await P.send_error(conn.writer, P.ERR_MOD_BLOCKED)
                            break
                        hub.mods = m
                    elif typ == P.T_PING:
                        continue
                    else:
                        break
            finally:
                wt.cancel()
                await asyncio.gather(wt, return_exceptions=True)
        except (ConnectionError, OSError):
            pass
        finally:
            if hub is not None:
                self.hubs.pop(hub.id, None)
                if has_code and self.codes.get(code) is hub:
                    self.codes.pop(code, None)
                st = self.ips.get(conn.ip)
                if st:
                    st.hubs = max(0, st.hubs - 1)
                conn.writer.close()
                self.vlog("hub %016x down", hub.id)

    # ---- JOIN / ATTACH --------------------------------------------------

    async def join(self, conn: ClientConn, link_proto: int, room: bytes, hub_id: int, code: bytes | None,
                   fed_player: bool, peer_idx: int = -1):
        hub = self.hubs.get(hub_id)
        if hub is None:
            remote = self.fed.get(hub_id)
            if remote is not None:
                friends = [] if fed_player else self.friend_codes_for_ip(conn.ip)
                await self.fed.federated_join(conn, remote, room, link_proto, code, remote.hops, fed_player,
                                              friends=friends)
            else:
                await P.send_error(conn.writer, P.ERR_NOT_FOUND)
            return
        invited = bool(code and P.code_ok(code) and hub.code and code[:P.CODE_LEN] == hub.code)
        if (not invited and self.meet(hub.room) != self.meet(room)) or self.settings.group(hub.link_proto) != self.settings.group(link_proto):
            await P.send_error(conn.writer, P.ERR_NOT_FOUND)
            return
        if hub.joins >= P.MAX_NODES - 1:
            await P.send_error(conn.writer, P.ERR_BUSY)
            return
        ticket = 0
        while ticket == 0 or ticket in self.pending:
            ticket = rand64()
        pending = Pending(hub, asyncio.get_running_loop().create_future())
        self.pending[ticket] = pending
        hub.joins += 1
        try:
            try:
                hub.out.put_nowait(P.frame(P.T_INCOMING, P.u64(ticket)))
            except asyncio.QueueFull:
                await P.send_error(conn.writer, P.ERR_BUSY)
                return
            host_conn = None
            try:
                host_conn = await asyncio.wait_for(asyncio.shield(pending.host), self.cfg.handshake)
            except asyncio.TimeoutError:
                waiting = self.pending.pop(ticket, None) is not None
                if waiting:
                    await P.send_error(conn.writer, P.ERR_NO_ANSWER)
                    return
                try:
                    host_conn = await asyncio.wait_for(asyncio.shield(pending.host), 2.0)
                except asyncio.TimeoutError:
                    return
            pair_id = 0
            while pair_id == 0 or pair_id in self.pairs:
                pair_id = rand32()
            pair = Pair(pair_id, [rand64(), rand64()], rand64() or 1,
                        Bucket(self.cfg.bandwidth, self.cfg.bandwidth), hub_id, conn.ip, peer_idx,
                        fed_player=fed_player)
            self.pairs[pair_id] = pair
            try:
                ok = await P.write_frame(host_conn.writer, P.frame(P.T_SPLICED, P.u32(pair_id), P.u64(pair.secrets[0])))
                if ok is None:
                    await P.write_frame(conn.writer, P.frame(P.T_SPLICED, P.u32(pair_id), P.u64(pair.secrets[1])))
                self.vlog("hub %016x: player joined (pair %08x)", hub_id, pair_id)
                await self.splice(host_conn, conn)
            finally:
                self.pairs.pop(pair_id, None)
                self.fed.punches.pop((pair.id, pair.secrets[1]), None)
                self.vlog("hub %016x: player left (pair %08x)", hub_id, pair_id)
        finally:
            hub.joins = max(0, hub.joins - 1)
            self.pending.pop(ticket, None)
            pending.finished.set()

    async def attach(self, conn: ClientConn, ticket: int):
        pending = self.pending.pop(ticket, None)
        if pending is None:
            await P.send_error(conn.writer, P.ERR_NOT_FOUND)
            return
        if not pending.host.done():
            pending.host.set_result(conn)
        await pending.finished.wait()
        conn.owned = False

    async def splice(self, a: ClientConn, b: ClientConn):
        async def pipe(src: ClientConn, dst: ClientConn):
            lim = Bucket(self.cfg.bandwidth, self.cfg.bandwidth)
            try:
                while True:
                    data = await src.reader.read(16 << 10)
                    if not data:
                        break
                    delay = lim.wait(len(data))
                    if delay:
                        await asyncio.sleep(min(delay, 5.0))
                    dst.writer.write(data)
                    await dst.writer.drain()
            except (ConnectionError, OSError, asyncio.CancelledError):
                pass

        t1 = asyncio.create_task(pipe(a, b))
        t2 = asyncio.create_task(pipe(b, a))
        done, pending = await asyncio.wait({t1, t2}, return_when=asyncio.FIRST_COMPLETED)
        for t in pending:
            t.cancel()
        a.writer.close()
        b.writer.close()
        await asyncio.gather(t1, t2, return_exceptions=True)

    # ---- PRESENCE -------------------------------------------------------

    async def presence(self, conn: ClientConn, body: bytes):
        fixed = P.SECRET_LEN + 1 + P.CODE_LEN + 1
        if len(body) < fixed:
            await P.send_error(conn.writer, P.ERR_BAD_REQ)
            return
        n = body[fixed - 1]
        end = fixed + n * P.FRIEND_LEN
        if len(body) < end:
            await P.send_error(conn.writer, P.ERR_BAD_REQ)
            return
        secret = body[: P.SECRET_LEN]
        state = body[P.SECRET_LEN]
        code = body[P.SECRET_LEN + 1 : P.SECRET_LEN + 1 + P.CODE_LEN]
        if not P.code_ok(code):
            code = P.ZERO_CODE
        name = ""
        removed: set[bytes] = set()
        if len(body) > end:
            nl = body[end]
            if len(body) >= end + 1 + nl:
                name = P.clean_name(body[end + 1 : end + 1 + nl])
                at = end + 1 + nl
                if len(body) > at:
                    m = min(body[at], (len(body) - at - 1) // P.FRIEND_LEN, P.MAX_FRIENDS)
                    for i in range(m):
                        removed.add(body[at + 1 + i * P.FRIEND_LEN : at + 1 + (i + 1) * P.FRIEND_LEN])
        idx = P.friend_id(secret)
        if idx.hex() in self.banned_friends:
            self.banned_ips.add(conn.ip)
            if self.player_db is not None:
                self.player_db.ban_ip(conn.ip, idx.hex())
            await P.send_error(conn.writer, P.ERR_BUSY)
            return
        if self.player_db is not None:
            self.player_db.record(idx.hex(), name, conn.ip)
        friends = set()
        for i in range(min(n, P.MAX_FRIENDS)):
            f = body[fixed + i * P.FRIEND_LEN : fixed + (i + 1) * P.FRIEND_LEN]
            if f != idx:
                friends.add(f)
        now = time.monotonic()
        old = self.online.get(idx)
        if old is None and len(self.online) >= self.cfg.max_presence:
            self.prune_presence(now)
            if len(self.online) >= self.cfg.max_presence:
                await P.send_error(conn.writer, P.ERR_BUSY)
                return
        if old is not None:
            self.unlist(idx, old.friends, friends)
        for f in friends:
            self.listed_by.setdefault(f, {}).setdefault(idx, now)
        me = Presence(friends, removed, state, code, name, now)
        self.online[idx] = me
        self.ip_friends.setdefault(conn.ip, {})[idx] = now
        self.broadcast_presence(
            P.PresenceUpdate(idx, state, code, sorted(friends), sorted(removed), name, self.identity.id), False
        )
        out = bytearray()
        gone = bytearray()
        count = 0
        answered = set()
        ttl = self.cfg.presence_ttl
        for f in friends:
            other = self.online.get(f)
            if other is None or now - other.seen > ttl:
                continue
            answered.add(f)
            if idx in other.removed:
                gone += f
                continue
            if idx not in other.friends or other.state == P.STATE_HIDDEN:  # (appearing offline: as if it weren't online)
                continue
            out += f + bytes([other.state]) + other.code
            count += 1
        for f in friends:
            if f in answered:
                continue
            r = self.fed.remote_presence.get(f)
            if r is None or r.hops > self.cfg.federation_transitive or now - r.seen > ttl:
                continue
            if idx in r.removed:
                gone += f
                continue
            if idx not in r.friends or r.state == P.STATE_HIDDEN:  # (the same, from a federation peer)
                continue
            out += f + bytes([r.state]) + r.code
            count += 1
        reqs = []
        request_ids = set()
        for rid, since in self.listed_by.get(idx, {}).items():
            other = self.online.get(rid)
            if rid in friends or other is None or now - other.seen > ttl:
                continue
            request_ids.add(rid)
            reqs.append((rid, other.name, since))
        for rid, r in self.fed.remote_presence.items():
            if rid == idx or rid in friends or rid in request_ids or rid in self.online:
                continue
            if r.hops > self.cfg.federation_transitive or now - r.seen > ttl:
                continue
            if idx in r.removed or idx not in r.friends:
                continue
            reqs.append((rid, r.name, r.seen))
        reqs.sort(key=lambda x: -x[2])
        reqs = reqs[: P.MAX_REQUESTS]
        tail = bytearray([len(reqs)])
        for rid, rname, _ in reqs:
            nb = rname.encode()[:255]
            tail += rid + bytes([len(nb)]) + nb
        if gone:
            tail.append(len(gone) // P.FRIEND_LEN)
            tail += gone
        await P.write_frame(conn.writer, P.frame(P.T_FRIENDS, bytes([count]), bytes(out), bytes(tail)))

    def friend_codes_for_ip(self, ip: str) -> list[bytes]:
        now = time.monotonic()
        ttl = self.cfg.presence_ttl
        d = self.ip_friends.get(ip)
        if not d:
            return []
        return [fid for fid, seen in d.items() if now - seen <= ttl][:8]

    def any_friend_banned(self, codes) -> bool:
        return any(c.hex() in self.banned_friends for c in codes)

    def unlist(self, who: bytes, old: set, keep: set):
        for f in old:
            if f in keep:
                continue
            m = self.listed_by.get(f)
            if m is not None:
                m.pop(who, None)
                if not m:
                    self.listed_by.pop(f, None)

    def prune_presence(self, now: float | None = None) -> list[P.PresenceUpdate]:
        now = now or time.monotonic()
        gone = []
        for idx, p in list(self.online.items()):
            if now - p.seen > self.cfg.presence_ttl:
                self.unlist(idx, p.friends, set())
                del self.online[idx]
                gone.append(P.PresenceUpdate(idx, origin=self.identity.id, gone=True))
        return gone

    def broadcast_presence(self, update: P.PresenceUpdate, tombstones_only: bool):
        for sub in self.presence_subs:
            if tombstones_only and not sub.ext:
                continue
            try:
                sub.queue.put_nowait(update)
            except asyncio.QueueFull:
                pass

    def forward_remote(self, update: P.PresenceUpdate, source: str):
        if not update.origin or update.origin == self.identity.id:
            return
        maximum = self.cfg.federation_transitive
        if maximum == 0:
            return
        for sub in self.presence_subs:
            if not sub.ext:
                continue
            if sub.requester in (update.origin, source) or sub.source_tag in (source, update.origin):
                continue
            hops = update.hops + 1
            if hops > sub.depth or hops > maximum:
                continue
            copy = P.PresenceUpdate(**{**update.__dict__, "hops": hops})
            try:
                sub.queue.put_nowait(copy)
            except asyncio.QueueFull:
                pass

    # ---- UDP relay ------------------------------------------------------

    def on_udp(self, data: bytes, addr):
        if len(data) < P.UDP_HEADER or len(data) > P.UDP_MAX or data[:4] != P.UDP_MAGIC:
            return
        pair_id = struct.unpack("<I", data[4:8])[0]
        secret = struct.unpack("<Q", data[8:16])[0]
        bridge = self.bridges.get(pair_id)
        from_peer = False
        if bridge is None or bridge.local_secret != secret:
            from_peer = True
            local = self.bridge_by_remote.get((pair_id, secret))
            bridge = self.bridges.get(local) if local is not None else None
        if bridge is not None:
            if from_peer:
                if bridge.peer_ip != addr[0] or len(data) <= P.UDP_HEADER:
                    return
                if bridge.player is not None and bridge.down.take(len(data)):
                    if bridge.player_is_peer:
                        out = self._prefix(bridge.local, bridge.local_secret) + data[P.UDP_HEADER :]
                        self.udp_transport.sendto(out, bridge.player)
                    else:
                        self.udp_transport.sendto(data[P.UDP_HEADER :], bridge.player)
                    bridge.bytes_down += len(data)
                    self.fed.bytes += len(data)
            else:
                bridge.player = addr
                if len(data) == P.UDP_QUERY_SIZE and data[P.UDP_HEADER : P.UDP_HEADER + 4] == P.PEER_QUERY:
                    # The player's game asks for the host's address: tell the peer only that we asked.
                    self.fed.start_local_punch((bridge.remote, bridge.remote_secret), bridge.local,
                                               bridge.local_secret, addr, bridge.hops, bridge.peer)
                    return
                if len(data) > P.UDP_HEADER and bridge.up.take(len(data)):
                    out = self._prefix(bridge.remote, bridge.remote_secret) + data[P.UDP_HEADER :]
                    self.udp_transport.sendto(out, bridge.peer_udp)
                    bridge.bytes_up += len(data)
                    self.fed.bytes += len(data)
            return
        pair = self.pairs.get(pair_id)
        if pair is None or secret not in pair.secrets:
            return
        side = pair.secrets.index(secret)
        query = len(data) == P.UDP_QUERY_SIZE and data[P.UDP_HEADER : P.UDP_HEADER + 4] == P.PEER_QUERY
        pair.addrs[side] = addr
        if query:
            pair.direct[side] = True
        if query and pair.fed_player:
            # The host asked its own server: the pair's player side is another hub server.
            if side == 0 and pair.addrs[0] is not None:
                self.fed.start_local_punch((pair.id, pair.secrets[1]), pair.id, pair.secrets[0], pair.addrs[0], 0, pair.peer)
            return
        to = pair.addrs[1 - side]
        both = pair.direct[0] and pair.direct[1]
        if query:
            if both and to is not None and pair.lim.take(len(data)):
                ip = to[0]
                try:
                    packed = socket.inet_aton(ip)
                except OSError:
                    return
                answer = (
                    P.PEER_ANSWER
                    + P.u32(pair_id)
                    + P.u64(secret)
                    + packed
                    + struct.pack(">H", to[1])
                    + b"\0\0"
                    + P.u64(pair.dkey)
                )
                self.udp_transport.sendto(answer, addr)
            return
        if len(data) > P.UDP_HEADER and to is not None and pair.lim.take(len(data)):
            if side == 0 and pair.fed_player:
                out = self._prefix(pair_id, pair.secrets[1]) + data[P.UDP_HEADER :]
                self.udp_transport.sendto(out, to)
            else:
                self.udp_transport.sendto(data[P.UDP_HEADER :], to)

    @staticmethod
    def _prefix(pair: int, secret: int) -> bytes:
        return P.UDP_MAGIC + P.u32(pair) + P.u64(secret)

    # ---- housekeeping ---------------------------------------------------

    async def janitor(self):
        while True:
            await asyncio.sleep(10)
            now = time.monotonic()
            for t in self.prune_presence(now):
                self.broadcast_presence(t, True)
            for t in self.fed.prune():
                self.forward_remote(t, "")
            self.ips = {
                ip: st for ip, st in self.ips.items() if not (st.conns == 0 and st.hubs == 0 and now - st.seen > 300)
            }

    def apply(self, settings: Settings) -> int:
        old = self._settings
        self._settings = settings
        batch = [h for h in self.hubs.values() if not settings.serves(h.link_proto)]
        for h in batch:
            h.writer.close()
        if old != settings:
            log.info(
                "settings: min-proto %s -> %s, max-proto %s -> %s, link-pool %s -> %s, separate-phones %s -> %s",
                old.min_proto, settings.min_proto, old.max_proto, settings.max_proto,
                old.pool_text(), settings.pool_text(), old.separate_phones, settings.separate_phones,
            )
        return len(batch)

    # ---- MHGF v3.5 federation sync + global ban voting --------------------

    @property
    def ban_threshold(self) -> int:
        return self.cfg.ban_threshold if self.cfg.ban_threshold > 0 else 2

    def peer_pub_key(self, ident: str) -> bytes | None:
        if ident == self.identity.id:
            return self.identity.public
        for p in self.fed.peers:
            if p.cfg.key == ident and len(p.public) == 32:
                return p.public
        c = self.fed.candidates.get(ident)
        if c is not None and len(c.public) == 32:
            return c.public
        return None

    @staticmethod
    def proposal_msg(pr: dict) -> bytes:
        rh = hashlib.sha256(str(pr.get("reason", "")).encode()).hexdigest()
        eh = hashlib.sha256(str(pr.get("evidence", "")).encode()).hexdigest()
        return (f"MHGU ban proposal v1|{pr['friend_code']}|{pr['proposer']}|{rh}|{eh}|"
                f"{int(pr['created_at'])}|{int(pr['expires_at'])}").encode()

    @staticmethod
    def vote_msg(v: dict) -> bytes:
        return (f"MHGU ban vote v1|{v['friend_code']}|{v['voter']}|{'1' if v.get('approve') else '0'}|"
                f"{int(v['voted_at'])}").encode()

    @staticmethod
    def _valid_fc(fc: str) -> bool:
        return len(fc) == 20 and all(c in "0123456789abcdef" for c in fc)

    def _verify_sig(self, ident: str, sighex: str, msg: bytes) -> bool:
        pub = self.peer_pub_key(ident)
        try:
            sig = bytes.fromhex(sighex)
        except ValueError:
            return False
        if pub is None or len(sig) != 64:
            return False
        from .identity import Identity
        return Identity.verify(pub, sig, msg)

    def apply_ban_data(self, proposals, votes):
        if self.player_db is None:
            return
        touched = set()
        for pr in proposals or []:
            try:
                fc = str(pr["friend_code"]).lower()
                if not self._valid_fc(fc) or not pr.get("proposer") or not self._verify_sig(
                        pr["proposer"], str(pr.get("sig", "")), self.proposal_msg(pr)):
                    continue
                pr = dict(pr); pr["friend_code"] = fc
                self.player_db.save_proposal(pr); touched.add(fc)
            except Exception:
                continue
        for v in votes or []:
            try:
                fc = str(v["friend_code"]).lower()
                if not self._valid_fc(fc) or not v.get("voter") or not self._verify_sig(
                        v["voter"], str(v.get("sig", "")), self.vote_msg(v)):
                    continue
                v = dict(v); v["friend_code"] = fc
                self.player_db.save_vote(v); touched.add(fc)
            except Exception:
                continue
        for fc in touched:
            self.try_activate_global_ban(fc)

    def try_activate_global_ban(self, fc: str):
        if self.player_db is None:
            return
        approvals = self.player_db.approvals(fc)
        if len(approvals) < self.ban_threshold:
            return
        proposals, _ = self.player_db.list_proposals()
        pr = next((x for x in proposals if x["friend_code"] == fc), None)
        if pr is None or (pr.get("expires_at") and time.time() > pr["expires_at"]):
            return
        ips, fresh = self.player_db.activate_global_ban(fc, pr.get("reason", ""), time.time())
        if not fresh:
            return
        self.banned_friends.add(fc); self.banned_ips.update(ips)
        log.warning("federation: global ban activated for %s (%s)", fc, ", ".join(approvals))

    def create_proposal(self, fc: str, reason: str, evidence: str) -> dict:
        fc = fc.strip().lower()
        if not self._valid_fc(fc):
            raise ValueError("bad friend_code")
        if self.player_db is None:
            raise ValueError("player db disabled")
        reason = reason.strip() or "global ban proposal"
        now = int(time.time())
        if self.player_db.proposal_count_by(self.identity.id, now - 86400) >= 20:
            raise ValueError("too many proposals in 24h")
        pr = {"friend_code": fc, "reason": reason, "evidence": evidence.strip(),
              "proposer": self.identity.id, "created_at": now, "expires_at": now + 72 * 3600}
        pr["sig"] = self.identity.sign(self.proposal_msg(pr)).hex()
        self.player_db.save_proposal(pr)
        vote = {"friend_code": fc, "voter": self.identity.id, "approve": True, "voted_at": now}
        vote["sig"] = self.identity.sign(self.vote_msg(vote)).hex()
        self.player_db.save_vote(vote)
        self.broadcast_ban_data([pr], [vote])
        self.try_activate_global_ban(fc)
        return pr

    def add_vote(self, fc: str, approve: bool) -> dict:
        fc = fc.strip().lower()
        if not self._valid_fc(fc):
            raise ValueError("bad friend_code")
        if self.player_db is None or not self.player_db.proposal_exists(fc):
            raise ValueError("no such proposal")
        v = {"friend_code": fc, "voter": self.identity.id, "approve": bool(approve), "voted_at": int(time.time())}
        v["sig"] = self.identity.sign(self.vote_msg(v)).hex()
        self.player_db.save_vote(v)
        self.broadcast_ban_data([], [v])
        self.try_activate_global_ban(fc)
        return v

    def broadcast_ban_data(self, proposals, votes):
        body = json.dumps({"proposals": proposals, "votes": votes}).encode()
        self._spawn(self.broadcast_sync_payload(P.T_FED_BAN_PUSH, body))

    def _spawn(self, coro):
        try:
            self.tasks.append(asyncio.create_task(coro))
        except RuntimeError:
            coro.close()

    async def broadcast_sync_payload(self, typ: int, payload: bytes):
        for idx, peer in enumerate(list(self.fed.peers)):
            if getattr(peer, "no_sync", False):
                continue
            try:
                async with self.fed.peer_control(peer, 4.0) as (reader, writer, version):
                    if version < 3:
                        continue
                    await P.write_frame(writer, P.frame(typ, payload))
                    rt, _ = await asyncio.wait_for(P.read_frame(reader, P.FED_MAX_FRAME), 4.0)
                    if rt == P.T_ERROR:
                        peer.no_sync = True
            except Exception:
                pass

    async def fed_sync_loop(self):
        await asyncio.sleep(self.cfg.sync_initial)
        while True:
            try:
                for idx, peer in enumerate(list(self.fed.peers)):
                    if getattr(peer, "no_sync", False):
                        continue
                    await self.sync_from_peer(peer)
            except asyncio.CancelledError:
                raise
            except Exception:
                log.exception("federation sync")
            await asyncio.sleep(60)

    async def sync_from_peer(self, peer):
        origin = peer.cfg.key or peer.name
        if not origin or origin == self.identity.id:
            return
        try:
            async with self.fed.peer_control(peer, 12.0) as (reader, writer, version):
                if version < 3:
                    return
                await P.write_frame(writer, P.frame(P.T_FED_SYNC_REQ, b""))
                typ, payload = await asyncio.wait_for(
                    P.read_frame(reader, P.FED_SYNC_MAX_FRAME), 12.0)
                if typ != P.T_FED_SYNC_DATA:
                    peer.no_sync = True
                    return
                data = json.loads(payload.decode("utf-8"))
        except Exception:
            return
        if self.player_db is not None:
            self.player_db.replace_origin(origin, data.get("players") or [], data.get("names") or [])
        self.apply_ban_data(data.get("proposals") or [], data.get("votes") or [])

    def serve_sync_request(self) -> dict:
        doc = {"server_id": self.identity.id, "players": [], "names": [], "proposals": [], "votes": []}
        if self.player_db is not None:
            players, names = self.player_db.local_snapshot()
            proposals, votes = self.player_db.list_proposals()
            doc.update(players=players, names=names, proposals=proposals, votes=votes)
        return doc
