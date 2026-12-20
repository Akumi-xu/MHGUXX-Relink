# SPDX-License-Identifier: MulanPSL-2.0
# Federation code Copyright (c) 2026 MEKCCK / MHRelink; based on the original hub server, Copyright (c) 2026 Rokk; its MIT notice is in the repository's THIRD_PARTY_NOTICES.

"""SQLite player database: hunter names (from PRESENCE), IP addresses and friend codes."""

from __future__ import annotations

import sqlite3
import threading
import time
from datetime import datetime, timezone

_SCHEMA = """
CREATE TABLE IF NOT EXISTS players (
    friend_code TEXT NOT NULL,
    name TEXT NOT NULL DEFAULT '',
    ip TEXT NOT NULL,
    first_seen INTEGER NOT NULL,
    last_seen INTEGER NOT NULL,
    count INTEGER NOT NULL DEFAULT 1,
    PRIMARY KEY (friend_code, ip)
);
CREATE INDEX IF NOT EXISTS players_name ON players(name);
CREATE INDEX IF NOT EXISTS players_last_seen ON players(last_seen);
CREATE TABLE IF NOT EXISTS player_names (
    friend_code TEXT NOT NULL,
    name TEXT NOT NULL,
    first_seen INTEGER NOT NULL,
    last_seen INTEGER NOT NULL,
    count INTEGER NOT NULL DEFAULT 1,
    PRIMARY KEY (friend_code, name)
);
CREATE TABLE IF NOT EXISTS banned_friends (
    friend_code TEXT PRIMARY KEY,
    reason TEXT NOT NULL DEFAULT '',
    created_at INTEGER NOT NULL
);
CREATE TABLE IF NOT EXISTS banned_ips (
    ip TEXT NOT NULL,
    friend_code TEXT NOT NULL DEFAULT '',
    created_at INTEGER NOT NULL,
    PRIMARY KEY (ip, friend_code)
);
CREATE TABLE IF NOT EXISTS fed_players (
    origin TEXT NOT NULL,
    friend_code TEXT NOT NULL,
    name TEXT NOT NULL DEFAULT '',
    ip TEXT NOT NULL,
    first_seen INTEGER NOT NULL,
    last_seen INTEGER NOT NULL,
    count INTEGER NOT NULL DEFAULT 1,
    PRIMARY KEY (origin, friend_code, ip)
);
CREATE TABLE IF NOT EXISTS fed_player_names (
    origin TEXT NOT NULL,
    friend_code TEXT NOT NULL,
    name TEXT NOT NULL,
    first_seen INTEGER NOT NULL,
    last_seen INTEGER NOT NULL,
    count INTEGER NOT NULL DEFAULT 1,
    PRIMARY KEY (origin, friend_code, name)
);
CREATE TABLE IF NOT EXISTS ban_proposals (
    friend_code TEXT PRIMARY KEY,
    reason TEXT NOT NULL DEFAULT '',
    evidence TEXT NOT NULL DEFAULT '',
    proposer TEXT NOT NULL DEFAULT '',
    created_at INTEGER NOT NULL,
    expires_at INTEGER NOT NULL,
    sig TEXT NOT NULL DEFAULT ''
);
CREATE TABLE IF NOT EXISTS ban_votes (
    friend_code TEXT NOT NULL,
    voter TEXT NOT NULL,
    approve INTEGER NOT NULL,
    voted_at INTEGER NOT NULL,
    sig TEXT NOT NULL DEFAULT '',
    PRIMARY KEY (friend_code, voter)
);
CREATE TABLE IF NOT EXISTS global_bans (
    friend_code TEXT PRIMARY KEY,
    reason TEXT NOT NULL DEFAULT '',
    activated_at INTEGER NOT NULL
);
"""


_ALPHABET = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"


def encode_friend_code(code_hex: str) -> str:
    """10-byte friend id (20 hex) -> 4x4 Crockford base32, e.g. KC7H-DGRC-1E5H-WSK5."""
    try:
        raw = bytes.fromhex(code_hex)
    except ValueError:
        return ""
    if len(raw) != 10:
        return ""
    n = int.from_bytes(raw, "big")
    s = "".join(_ALPHABET[(n >> (5 * (15 - i))) & 31] for i in range(16))
    return f"{s[0:4]}-{s[4:8]}-{s[8:12]}-{s[12:16]}"


def decode_friend_code(code: str) -> str:
    """4x4 (or plain 16-char) code -> 20-hex friend id; '' if not one."""
    clean = code.strip().replace("-", "").upper()
    if len(clean) != 16 or any(c not in _ALPHABET for c in clean):
        return ""
    n = 0
    for c in clean:
        n = (n << 5) | _ALPHABET.index(c)
    return n.to_bytes(10, "big").hex()


def _iso(ts: int) -> str:
    return datetime.fromtimestamp(ts, timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


class PlayerDB:
    def __init__(self, path: str):
        self._lock = threading.Lock()
        self._db = sqlite3.connect(path, check_same_thread=False)
        self._db.execute("PRAGMA busy_timeout = 5000")
        self._db.execute("PRAGMA journal_mode = WAL")
        self._db.executescript(_SCHEMA)
        self._migrate_banned_ips()
        self._db.commit()

    def _migrate_banned_ips(self):
        """Old schema had PRIMARY KEY (ip); upgrade to PRIMARY KEY (ip, friend_code)."""
        rows = self._db.execute("PRAGMA table_info(banned_ips)").fetchall()
        fc_pk = next((r[5] for r in rows if r[1] == "friend_code"), -1)
        if fc_pk != 0:
            return
        self._db.executescript("""
            BEGIN;
            ALTER TABLE banned_ips RENAME TO banned_ips_old;
            CREATE TABLE banned_ips (
                ip TEXT NOT NULL,
                friend_code TEXT NOT NULL DEFAULT '',
                created_at INTEGER NOT NULL,
                PRIMARY KEY (ip, friend_code)
            );
            INSERT OR IGNORE INTO banned_ips(ip, friend_code, created_at)
                SELECT ip, friend_code, created_at FROM banned_ips_old;
            DROP TABLE banned_ips_old;
            COMMIT;
        """)

    def close(self):
        with self._lock:
            self._db.close()

    def record(self, friend_code: str, name: str, ip: str, at: float | None = None):
        ts = int(at if at is not None else time.time())
        with self._lock:
            self._db.execute(
                """INSERT INTO players(friend_code, name, ip, first_seen, last_seen, count)
                   VALUES(?, ?, ?, ?, ?, 1)
                   ON CONFLICT(friend_code, ip) DO UPDATE SET
                       name = CASE WHEN excluded.name <> '' THEN excluded.name ELSE players.name END,
                       last_seen = excluded.last_seen,
                       count = players.count + 1""",
                (friend_code, name, ip, ts, ts),
            )
            if name:
                self._db.execute(
                    """INSERT INTO player_names(friend_code, name, first_seen, last_seen, count)
                       VALUES(?, ?, ?, ?, 1)
                       ON CONFLICT(friend_code, name) DO UPDATE SET
                           last_seen = excluded.last_seen,
                           count = player_names.count + 1""",
                    (friend_code, name, ts, ts),
                )
            self._db.commit()

    def search(self, q: str = "", limit: int = 200) -> list[dict]:
        try:
            limit = int(limit)
        except (TypeError, ValueError):
            limit = 200
        limit = max(1, min(limit, 1000))
        where = ""
        args: list = []
        if q:
            like = "%" + q.replace("\\", "\\\\").replace("%", "\\%").replace("_", "\\_") + "%"
            conds = ["name LIKE ? ESCAPE '\\'", "friend_code LIKE ? ESCAPE '\\'", "ip LIKE ? ESCAPE '\\'",
                     "(friend_code IN (SELECT friend_code FROM player_names WHERE name LIKE ? ESCAPE '\\')"
                     " OR friend_code IN (SELECT friend_code FROM fed_player_names WHERE name LIKE ? ESCAPE '\\'))"]
            args += [like, like, like, like, like]
            dec = decode_friend_code(q)
            if dec:
                conds.append("friend_code = ?")
                args.append(dec)
            where = " WHERE " + " OR ".join(conds)
        sql = ("SELECT friend_code, name, ip, first_seen, last_seen, count FROM players" + where
               + " UNION ALL SELECT friend_code, name, ip, first_seen, last_seen, count FROM fed_players" + where)
        with self._lock:
            rows = self._db.execute(sql, args + args).fetchall()
            alias_rows = self._db.execute(
                "SELECT friend_code, name, MAX(last_seen) AS ls FROM ("
                " SELECT friend_code, name, last_seen FROM player_names"
                " UNION ALL SELECT friend_code, name, last_seen FROM fed_player_names)"
                " GROUP BY friend_code, name ORDER BY ls DESC").fetchall()
            aliases: dict[str, list[str]] = {}
            for fc, name, _ in alias_rows:
                aliases.setdefault(fc, []).append(name)
        agg: dict[tuple[str, str], dict] = {}
        for fc, name, ip, first, last, count in rows:
            key = (fc, ip)
            a = agg.get(key)
            if a is None:
                a = {"friend_code": fc, "code": encode_friend_code(fc), "name": "", "ip": ip,
                     "first": first, "last": last, "count": 0, "name_last": -1}
                agg[key] = a
            if first < a["first"]:
                a["first"] = first
            if last > a["last"]:
                a["last"] = last
            a["count"] += count
            if name and last > a["name_last"]:
                a["name_last"] = last
                a["name"] = name
        out = []
        for a in agg.values():
            out.append({"friend_code": a["friend_code"], "code": a["code"], "name": a["name"], "ip": a["ip"],
                        "first_seen": _iso(a["first"]), "last_seen": _iso(a["last"]), "count": a["count"],
                        "names": aliases.get(a["friend_code"], [])})
        out.sort(key=lambda x: x["last_seen"], reverse=True)
        return out[:limit]

    # ---- friend-code bans -------------------------------------------------

    def ips_of_friend(self, friend_code: str) -> list[str]:
        with self._lock:
            return self._ips_of_friend_locked(friend_code)

    def _ips_of_friend_locked(self, friend_code: str) -> list[str]:
        return [r[0] for r in self._db.execute(
            "SELECT DISTINCT ip FROM (SELECT ip FROM players WHERE friend_code = ?1"
            " UNION ALL SELECT ip FROM fed_players WHERE friend_code = ?1) ORDER BY ip",
            (friend_code,)).fetchall()]

    def ban_friend(self, friend_code: str, reason: str = "", at: float | None = None) -> list[str]:
        ts = int(at if at is not None else time.time())
        with self._lock:
            ips = self._ips_of_friend_locked(friend_code)
            self._db.execute(
                """INSERT INTO banned_friends(friend_code, reason, created_at) VALUES(?, ?, ?)
                   ON CONFLICT(friend_code) DO UPDATE SET reason = excluded.reason, created_at = excluded.created_at""",
                (friend_code, reason, ts))
            for ip in ips:
                self._db.execute(
                    """INSERT INTO banned_ips(ip, friend_code, created_at) VALUES(?, ?, ?)
                       ON CONFLICT(ip, friend_code) DO NOTHING""",
                    (ip, friend_code, ts))
            self._db.commit()
            return ips

    def ban_ip(self, ip: str, friend_code: str, at: float | None = None):
        if not ip:
            return
        ts = int(at if at is not None else time.time())
        with self._lock:
            self._db.execute(
                "INSERT INTO banned_ips(ip, friend_code, created_at) VALUES(?, ?, ?) ON CONFLICT(ip, friend_code) DO NOTHING",
                (ip, friend_code, ts))
            self._db.commit()

    def banned_ips_of_friend_locked(self, friend_code: str) -> list[str]:
        return [r[0] for r in self._db.execute(
            "SELECT ip FROM banned_ips WHERE friend_code = ? ORDER BY ip", (friend_code,)).fetchall()]

    def unban_ip(self, ip: str) -> list[str]:
        with self._lock:
            fcs = [r[0] for r in self._db.execute(
                "SELECT friend_code FROM banned_ips WHERE ip = ? ORDER BY friend_code", (ip,)).fetchall()]
            self._db.execute("DELETE FROM banned_ips WHERE ip = ?", (ip,))
            self._db.commit()
            return fcs

    def unban_ips_for_friend(self, friend_code: str) -> list[str]:
        with self._lock:
            ips = self.banned_ips_of_friend_locked(friend_code)
            self._db.execute("DELETE FROM banned_ips WHERE friend_code = ?", (friend_code,))
            self._db.commit()
            return ips

    def unban_friend(self, friend_code: str) -> list[str]:
        with self._lock:
            ips = self._ips_of_friend_locked(friend_code)
            self._db.execute("DELETE FROM banned_ips WHERE friend_code = ?", (friend_code,))
            self._db.execute("DELETE FROM global_bans WHERE friend_code = ?", (friend_code,))
            self._db.execute("DELETE FROM banned_friends WHERE friend_code = ?", (friend_code,))
            self._db.commit()
            return ips

    def banned_friends(self) -> set[str]:
        with self._lock:
            return {r[0] for r in self._db.execute("SELECT friend_code FROM banned_friends").fetchall()}

    def banned_ips(self) -> set[str]:
        with self._lock:
            return {r[0] for r in self._db.execute("SELECT DISTINCT ip FROM banned_ips").fetchall()}

    def ban_list(self) -> tuple[list[dict], list[dict]]:
        with self._lock:
            friends = []
            for fc, reason, ts in self._db.execute(
                    "SELECT friend_code, reason, created_at FROM banned_friends ORDER BY created_at DESC").fetchall():
                friends.append({"friend_code": fc, "code": encode_friend_code(fc), "reason": reason,
                                "created_at": _iso(ts), "ips": self.banned_ips_of_friend_locked(fc)})
            ips = [{"ip": ip, "friend_code": fc, "created_at": _iso(ts)}
                   for ip, fc, ts in self._db.execute(
                       "SELECT ip, friend_code, created_at FROM banned_ips ORDER BY created_at DESC").fetchall()]
            return friends, ips

    # ---- federation player sync + global ban voting -----------------------

    def local_snapshot(self) -> tuple[list[dict], list[dict]]:
        with self._lock:
            players = [{"friend_code": r[0], "name": r[1], "ip": r[2], "first_seen": r[3],
                        "last_seen": r[4], "count": r[5]}
                       for r in self._db.execute(
                           "SELECT friend_code, name, ip, first_seen, last_seen, count FROM players").fetchall()]
            names = [{"friend_code": r[0], "name": r[1], "first_seen": r[2], "last_seen": r[3], "count": r[4]}
                     for r in self._db.execute(
                         "SELECT friend_code, name, first_seen, last_seen, count FROM player_names").fetchall()]
        return players, names

    def replace_origin(self, origin: str, players: list[dict], names: list[dict]):
        if not origin:
            return
        with self._lock:
            self._db.execute("DELETE FROM fed_players WHERE origin = ?", (origin,))
            self._db.execute("DELETE FROM fed_player_names WHERE origin = ?", (origin,))
            for r in players or []:
                try:
                    self._db.execute(
                        "INSERT OR REPLACE INTO fed_players(origin, friend_code, name, ip, first_seen, last_seen, count)"
                        " VALUES(?, ?, ?, ?, ?, ?, ?)",
                        (origin, str(r["friend_code"]), str(r.get("name", "")), str(r["ip"]),
                         int(r["first_seen"]), int(r["last_seen"]), int(r.get("count", 1))))
                except Exception:
                    continue
            for r in names or []:
                try:
                    self._db.execute(
                        "INSERT OR REPLACE INTO fed_player_names(origin, friend_code, name, first_seen, last_seen, count)"
                        " VALUES(?, ?, ?, ?, ?, ?)",
                        (origin, str(r["friend_code"]), str(r["name"]), int(r["first_seen"]),
                         int(r["last_seen"]), int(r.get("count", 1))))
                except Exception:
                    continue
            self._db.commit()

    def save_proposal(self, pr: dict):
        with self._lock:
            self._db.execute(
                """INSERT INTO ban_proposals(friend_code, reason, evidence, proposer, created_at, expires_at, sig)
                   VALUES(?, ?, ?, ?, ?, ?, ?)
                   ON CONFLICT(friend_code) DO UPDATE SET
                     reason = CASE WHEN excluded.created_at >= ban_proposals.created_at THEN excluded.reason ELSE ban_proposals.reason END,
                     evidence = CASE WHEN excluded.created_at >= ban_proposals.created_at THEN excluded.evidence ELSE ban_proposals.evidence END,
                     proposer = CASE WHEN excluded.created_at >= ban_proposals.created_at THEN excluded.proposer ELSE ban_proposals.proposer END,
                     created_at = CASE WHEN excluded.created_at >= ban_proposals.created_at THEN excluded.created_at ELSE ban_proposals.created_at END,
                     expires_at = CASE WHEN excluded.created_at >= ban_proposals.created_at THEN excluded.expires_at ELSE ban_proposals.expires_at END,
                     sig = CASE WHEN excluded.created_at >= ban_proposals.created_at THEN excluded.sig ELSE ban_proposals.sig END""",
                (str(pr["friend_code"]), str(pr.get("reason", "")), str(pr.get("evidence", "")),
                 str(pr.get("proposer", "")), int(pr["created_at"]), int(pr["expires_at"]), str(pr.get("sig", ""))))
            self._db.commit()

    def save_vote(self, v: dict):
        if not v.get("friend_code") or not v.get("voter"):
            return
        with self._lock:
            self._db.execute(
                """INSERT INTO ban_votes(friend_code, voter, approve, voted_at, sig) VALUES(?, ?, ?, ?, ?)
                   ON CONFLICT(friend_code, voter) DO UPDATE SET approve = excluded.approve, voted_at = excluded.voted_at, sig = excluded.sig
                   WHERE excluded.voted_at >= ban_votes.voted_at""",
                (str(v["friend_code"]), str(v["voter"]), 1 if v.get("approve") else 0,
                 int(v["voted_at"]), str(v.get("sig", ""))))
            self._db.commit()

    def proposal_exists(self, friend_code: str) -> bool:
        with self._lock:
            return bool(self._db.execute("SELECT 1 FROM ban_proposals WHERE friend_code = ?", (friend_code,)).fetchone())

    def approvals(self, friend_code: str) -> list[str]:
        with self._lock:
            return [r[0] for r in self._db.execute(
                "SELECT voter FROM ban_votes WHERE friend_code = ? AND approve = 1 ORDER BY voter", (friend_code,)).fetchall()]

    def proposal_count_by(self, proposer: str, since: int) -> int:
        with self._lock:
            return int(self._db.execute(
                "SELECT COUNT(*) FROM ban_proposals WHERE proposer = ? AND created_at >= ?", (proposer, since)).fetchone()[0])

    def activate_global_ban(self, friend_code: str, reason: str, at: float | None = None) -> tuple[list[str], bool]:
        ts = int(at if at is not None else time.time())
        with self._lock:
            if self._db.execute("SELECT 1 FROM global_bans WHERE friend_code = ?", (friend_code,)).fetchone():
                return [], False
            ips = self._ips_of_friend_locked(friend_code)
            self._db.execute("INSERT OR IGNORE INTO global_bans(friend_code, reason, activated_at) VALUES(?, ?, ?)",
                             (friend_code, reason, ts))
            self._db.execute(
                """INSERT INTO banned_friends(friend_code, reason, created_at) VALUES(?, ?, ?)
                   ON CONFLICT(friend_code) DO UPDATE SET reason = excluded.reason, created_at = excluded.created_at""",
                (friend_code, "global: " + reason, ts))
            for ip in ips:
                self._db.execute(
                    "INSERT OR IGNORE INTO banned_ips(ip, friend_code, created_at) VALUES(?, ?, ?)",
                    (ip, friend_code, ts))
            self._db.commit()
            return ips, True

    def list_proposals(self) -> tuple[list[dict], list[dict]]:
        with self._lock:
            proposals = []
            by_fc = {}
            active = {r[0] for r in self._db.execute("SELECT friend_code FROM global_bans").fetchall()}
            for fc, reason, evidence, proposer, created, expires, sig in self._db.execute(
                    "SELECT friend_code, reason, evidence, proposer, created_at, expires_at, sig"
                    " FROM ban_proposals ORDER BY created_at DESC LIMIT 500").fetchall():
                pr = {"friend_code": fc, "code": encode_friend_code(fc), "reason": reason, "evidence": evidence,
                      "proposer": proposer, "created_at": created, "expires_at": expires, "sig": sig,
                      "active": fc in active, "votes": []}
                by_fc[fc] = pr
                proposals.append(pr)
            votes = []
            for fc, voter, approve, voted_at, sig in self._db.execute(
                    "SELECT friend_code, voter, approve, voted_at, sig FROM ban_votes ORDER BY voted_at").fetchall():
                v = {"friend_code": fc, "voter": voter, "approve": bool(approve), "voted_at": voted_at, "sig": sig}
                votes.append(v)
                if fc in by_fc:
                    by_fc[fc]["votes"].append(v)
            return proposals, votes
