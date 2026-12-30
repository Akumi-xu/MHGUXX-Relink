# SPDX-License-Identifier: MulanPSL-2.0
# Federation code Copyright (c) 2026 MEKCCK / MHRelink; based on the original hub server, Copyright (c) 2026 Rokk; its MIT notice is in the repository's THIRD_PARTY_NOTICES.

import asyncio
import hashlib
import os
import struct
import tempfile
import types
import unittest

from mhgu_hub import protocol as P
from mhgu_hub.server import Hub

from tests.helpers import connect, header, host_hub, info, list_hubs, peer_to, start


def friend(secret: int) -> bytes:
    return hashlib.sha256(P.FRIEND_SALT + bytes([secret]) * 32).digest()[: P.FRIEND_LEN]


async def wait_for(pred, timeout: float = 4.0) -> bool:
    loop = asyncio.get_running_loop()
    deadline = loop.time() + timeout
    while loop.time() < deadline:
        if pred():
            return True
        await asyncio.sleep(0.05)
    return pred()


async def host_hub_mods(server, mods: bytes, room=0, session=21):
    conn = await connect(server.addr[1])
    body = info(session) + P.ZERO_CODE + struct.pack("<H", len(mods)) + mods
    await conn.send(P.T_HOST, header(P.PROTO_MODS, room), body)
    typ, payload = await conn.read()
    assert typ == P.T_HOSTED, typ
    return conn, struct.unpack("<Q", payload[:8])[0]


async def list_hubs5(server, room=0):
    conn = await connect(server.addr[1])
    try:
        await conn.send(P.T_LIST, header(P.PROTO_MODS, room))
        typ, payload = await conn.read()
        assert typ == P.T_HUBS5, typ
        count = struct.unpack("<I", payload[:4])[0]
        at = 4
        out = []
        for _ in range(count):
            hub_id = struct.unpack("<Q", payload[at : at + 8])[0]
            link_proto = struct.unpack("<H", payload[at + 8 : at + 10])[0]
            code = payload[at + 10 : at + 18]
            info_bytes = payload[at + 18 : at + 18 + P.NETINFO_SIZE]
            at += 18 + P.NETINFO_SIZE
            n = struct.unpack("<H", payload[at : at + 2])[0]
            at += 2
            mods = payload[at : at + n]
            at += n
            out.append((hub_id, link_proto, code, info_bytes, mods))
        return out
    finally:
        await conn.close()


def presence_body(secret: int, state: int = 0, friends=(), name: bytes = b"hunter") -> bytes:
    return (bytes([secret]) * 32 + bytes([state]) + P.ZERO_CODE + bytes([len(friends)])
            + b"".join(friends) + bytes([len(name)]) + name + b"\0")


def mod_list(*names: str) -> bytes:
    out = struct.pack("<BBHHHH", 1, 0, len(names), len(names), 0, 0)
    for name in names:
        raw = name.encode()
        out += bytes([len(raw)]) + raw
    return out


def mods_field(raw: bytes) -> bytes:
    return struct.pack("<H", len(raw)) + raw


class ModListTests(unittest.IsolatedAsyncioTestCase):
    async def test_mod_list_crosses_federation(self):
        mods = b"\xde\xad\xbe\xef"
        b = await start(lambda cfg: (setattr(cfg, "federation_allow", ["*"]),
                                     setattr(cfg, "federation_name", "B")))
        a = await start(lambda cfg: setattr(cfg, "federate", [peer_to(b, "B")]))
        host, hub_id = await host_hub_mods(b, mods)
        try:
            hubs = await list_hubs5(a)
            self.assertEqual(len(hubs), 1)
            alias, link_proto, code, _, remote_mods = hubs[0]
            self.assertNotEqual(alias, hub_id)
            self.assertEqual(link_proto, P.PROTO_MODS)
            self.assertEqual(code, P.ZERO_CODE)
            self.assertEqual(remote_mods, mods)
        finally:
            await host.close()
            await a.close()
            await b.close()


class BlockedModTests(unittest.IsolatedAsyncioTestCase):
    async def test_blocked_mod_host_and_uninstall(self):
        b = await start(lambda cfg: setattr(cfg, "federation_allow", ["*"]))
        try:
            for bad in ("0-mhgu-sdk", "1-frontier-weapons", "magnet-spike", "mod-depends-on-mhgu-sdk"):
                c = await connect(b.addr[1])
                body = info(7) + P.ZERO_CODE + mods_field(mod_list(bad))
                await c.send(P.T_HOST, header(5, 0), body)
                typ, payload = await c.read()
                self.assertEqual(typ, P.T_ERROR)
                self.assertEqual(struct.unpack("<I", payload[:4])[0], P.ERR_MOD_BLOCKED)
                await c.close()
            self.assertEqual(await list_hubs5(b), [])

            host = await connect(b.addr[1])
            try:
                body = info(21) + P.ZERO_CODE + mods_field(mod_list("HD Textures", "Another Mod"))
                await host.send(P.T_HOST, header(5, 0), body)
                typ, payload = await host.read()
                self.assertEqual(typ, P.T_HOSTED)
                self.assertEqual(len(await list_hubs5(b)), 1)
                await host.send(P.T_MODS, mods_field(mod_list("HD Textures", "mhgu-sdk")))
                typ, payload = await host.read()
                self.assertEqual(typ, P.T_ERROR)
                self.assertEqual(struct.unpack("<I", payload[:4])[0], P.ERR_MOD_BLOCKED)
            finally:
                await host.close()
            await asyncio.sleep(0.05)
            self.assertEqual(await list_hubs5(b), [])
        finally:
            await b.close()

    async def test_remote_hub_with_blocked_mod_is_dropped(self):
        b = await start(lambda cfg: (setattr(cfg, "federation_allow", ["*"]),
                                     setattr(cfg, "federation_name", "B")))
        a = await start(lambda cfg: setattr(cfg, "federate", [peer_to(b, "B")]))
        dummy = types.SimpleNamespace(close=lambda: None)
        b.hubs[0x1001] = Hub(0x1001, b"\0" * 16, P.PROTO_MODS, P.ZERO_CODE, info(21), dummy,
                             asyncio.Queue(), "127.0.0.1", mods=mod_list("0-mhgu-sdk"))
        b.hubs[0x1002] = Hub(0x1002, b"\0" * 16, P.PROTO_MODS, P.ZERO_CODE, info(22), dummy,
                             asyncio.Queue(), "127.0.0.1", mods=mod_list("HD Textures"))
        try:
            hubs = await list_hubs5(a)
            self.assertEqual(len(hubs), 1)
            self.assertEqual(hubs[0][4], mod_list("HD Textures"))
        finally:
            await a.close()
            await b.close()


class FriendBanTests(unittest.IsolatedAsyncioTestCase):
    async def test_federated_join_rejects_banned_friend_code(self):
        secret = 0x44
        banned = friend(secret).hex()
        b = await start(lambda cfg: (setattr(cfg, "federation_allow", ["*"]),
                                     setattr(cfg, "federation_name", "B")))
        a = await start(lambda cfg: setattr(cfg, "federate", [peer_to(b, "B")]))
        host, hub_id = await host_hub(b, session=7)
        try:
            b.banned_friends.add(banned)
            hubs = await list_hubs(a)
            self.assertEqual(len(hubs), 1)
            alias = hubs[0][0]
            self.assertNotEqual(alias, hub_id)

            # The joining player announced this friend code from the same IP.
            pres = await connect(a.addr[1])
            await pres.send(P.T_PRESENCE, header(4, 0), presence_body(secret))
            typ, _ = await pres.read()
            self.assertEqual(typ, P.T_FRIENDS)
            await pres.close()

            player = await connect(a.addr[1])
            try:
                await player.send(P.T_JOIN, header(4, 0), struct.pack("<Q", alias))
                typ, payload = await player.read()
            finally:
                await player.close()
            self.assertEqual(typ, P.T_ERROR)
            self.assertEqual(struct.unpack("<I", payload[:4])[0], P.ERR_BUSY)
        finally:
            await host.close()
            await a.close()
            await b.close()


class DataFederationTests(unittest.IsolatedAsyncioTestCase):
    async def test_player_sync_and_two_node_ban_vote(self):
        remote_fc = friend(0x11).hex()
        cheater_fc = friend(0x77).hex()
        with tempfile.TemporaryDirectory() as tmp:
            b = await start(lambda cfg: (
                setattr(cfg, "federation_allow", ["*"]),
                setattr(cfg, "federation_name", "B"),
                setattr(cfg, "player_db", os.path.join(tmp, "b.db")),
                setattr(cfg, "sync_initial", 60.0),
            ))
            a = await start(lambda cfg: (
                setattr(cfg, "federation_allow", ["*"]),
                setattr(cfg, "federation_name", "A"),
                setattr(cfg, "federate", [peer_to(b, "B")]),
                setattr(cfg, "player_db", os.path.join(tmp, "a.db")),
                setattr(cfg, "sync_initial", 0.1),
            ))
            try:
                b.fed.add_peer(peer_to(a, "A"))
                b.player_db.record(remote_fc, "RemoteHunter", "10.0.0.1")
                self.assertTrue(await wait_for(lambda: bool(a.player_db.search("RemoteHunter", 10))),
                                "A never pulled B's player observations")
                imported = a.player_db.search("RemoteHunter", 10)
                self.assertEqual(imported[0]["ip"], "10.0.0.1")

                b.player_db.record(cheater_fc, "Cheater", "10.0.0.2")
                a.create_proposal(cheater_fc, "cheat", "evidence")
                self.assertTrue(await wait_for(lambda: b.player_db.proposal_exists(cheater_fc)),
                                "B never received A's proposal")
                b.add_vote(cheater_fc, True)
                self.assertTrue(
                    await wait_for(lambda: cheater_fc in a.banned_friends and cheater_fc in b.banned_friends),
                    "the two signed approvals did not activate the ban on both nodes",
                )
                self.assertIn("10.0.0.2", b.banned_ips)
            finally:
                await a.close()
                await b.close()
