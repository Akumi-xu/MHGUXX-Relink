// SPDX-License-Identifier: MulanPSL-2.0
// Federation code Copyright (c) 2026 MEKCCK / MHRelink; based on the original hub server, Copyright (c) 2026 Rokk; its MIT notice is in the repository's THIRD_PARTY_NOTICES.

//! Player database: hunter names (from PRESENCE), IP addresses and friend codes, in SQLite.

use std::sync::Mutex;
use std::time::Duration;

use rusqlite::{params, Connection};

#[derive(Clone, Debug)]
pub struct PlayerRecord {
    pub friend_code: String,
    pub code: String,
    pub name: String,
    pub ip: String,
    pub first_seen: i64,
    pub last_seen: i64,
    pub count: i64,
    pub names: Vec<String>,
}

#[derive(Clone, Debug)]
pub struct BannedFriend {
    pub friend_code: String,
    pub code: String,
    pub reason: String,
    pub created_at: i64,
    pub ips: Vec<String>,
}

#[derive(Clone, Debug)]
pub struct BannedIP {
    pub ip: String,
    pub friend_code: String,
    pub created_at: i64,
}

const FRIEND_ALPHABET: &[u8; 32] = b"0123456789ABCDEFGHJKMNPQRSTVWXYZ";

/// 10-byte friend id (20 hex) -> 4x4 Crockford base32 (e.g. KC7H-DGRC-1E5H-WSK5).
pub fn encode_friend_code(hex_code: &str) -> String {
    let Ok(bytes) = decode_hex(hex_code) else { return String::new() };
    if bytes.len() != 10 { return String::new(); }
    let mut out = String::with_capacity(19);
    for i in 0..16 {
        let mut v: u8 = 0;
        for j in 0..5 {
            let bit = i * 5 + j;
            let b = (bytes[bit / 8] >> (7 - (bit % 8))) & 1;
            v = (v << 1) | b;
        }
        if i > 0 && i % 4 == 0 { out.push('-'); }
        out.push(FRIEND_ALPHABET[v as usize] as char);
    }
    out
}

/// 4x4 (or plain 16-char) code -> 20-hex friend id; empty when invalid.
pub fn decode_friend_code(code: &str) -> String {
    let clean: Vec<u8> = code.trim().bytes().filter(|b| *b != b'-').map(|b| b.to_ascii_uppercase()).collect();
    if clean.len() != 16 { return String::new(); }
    let mut bits = vec![0u8; 80];
    for (i, ch) in clean.iter().enumerate() {
        let Some(idx) = FRIEND_ALPHABET.iter().position(|c| c == ch) else { return String::new() };
        for j in 0..5 {
            bits[i * 5 + j] = ((idx >> (4 - j)) & 1) as u8;
        }
    }
    let mut out = [0u8; 10];
    for (i, bit) in bits.iter().enumerate() {
        if *bit == 1 { out[i / 8] |= 1 << (7 - (i % 8)); }
    }
    out.iter().map(|b| format!("{b:02x}")).collect()
}

fn decode_hex(s: &str) -> Result<Vec<u8>, ()> {
    if s.len() % 2 != 0 { return Err(()); }
    (0..s.len()).step_by(2).map(|i| u8::from_str_radix(&s[i..i+2], 16).map_err(|_| ())).collect()
}

pub struct PlayerDB {
    db: Mutex<Connection>,
}

impl PlayerDB {
    pub fn open(path: &str) -> rusqlite::Result<Self> {
        let db = Connection::open(path)?;
        db.busy_timeout(Duration::from_secs(5))?;
        let _: String = db.query_row("PRAGMA journal_mode=WAL", [], |r| r.get(0))?;
        db.execute_batch(
            "CREATE TABLE IF NOT EXISTS players (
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
                origin TEXT NOT NULL, friend_code TEXT NOT NULL, name TEXT NOT NULL DEFAULT '',
                ip TEXT NOT NULL, first_seen INTEGER NOT NULL, last_seen INTEGER NOT NULL,
                count INTEGER NOT NULL DEFAULT 1, PRIMARY KEY (origin, friend_code, ip)
            );
            CREATE TABLE IF NOT EXISTS fed_player_names (
                origin TEXT NOT NULL, friend_code TEXT NOT NULL, name TEXT NOT NULL,
                first_seen INTEGER NOT NULL, last_seen INTEGER NOT NULL, count INTEGER NOT NULL DEFAULT 1,
                PRIMARY KEY (origin, friend_code, name)
            );
            CREATE TABLE IF NOT EXISTS ban_proposals (
                friend_code TEXT PRIMARY KEY, reason TEXT NOT NULL DEFAULT '', evidence TEXT NOT NULL DEFAULT '',
                proposer TEXT NOT NULL DEFAULT '', created_at INTEGER NOT NULL, expires_at INTEGER NOT NULL,
                sig TEXT NOT NULL DEFAULT ''
            );
            CREATE TABLE IF NOT EXISTS ban_votes (
                friend_code TEXT NOT NULL, voter TEXT NOT NULL, approve INTEGER NOT NULL,
                voted_at INTEGER NOT NULL, sig TEXT NOT NULL DEFAULT '', PRIMARY KEY (friend_code, voter)
            );
            CREATE TABLE IF NOT EXISTS global_bans (
                friend_code TEXT PRIMARY KEY, reason TEXT NOT NULL DEFAULT '', activated_at INTEGER NOT NULL
            );",
        )?;
        Self::migrate_banned_ips(&db)?;
        Ok(Self { db: Mutex::new(db) })
    }

    fn migrate_banned_ips(db: &Connection) -> rusqlite::Result<()> {
        let mut fc_pk: i64 = -1;
        {
            let mut st = db.prepare("PRAGMA table_info(banned_ips)")?;
            let it = st.query_map([], |r| Ok((r.get::<_, String>(1)?, r.get::<_, i64>(5)?)))?;
            for (name, pk) in it.flatten() {
                if name == "friend_code" { fc_pk = pk; }
            }
        }
        if fc_pk == 0 {
            db.execute_batch(
                "BEGIN;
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
                 COMMIT;",
            )?;
        }
        Ok(())
    }

    pub fn record(&self, friend_code: &str, name: &str, ip: &str, ts: i64) {
        let Ok(db) = self.db.lock() else { return };
        if let Err(e) = db.execute(
            "INSERT INTO players(friend_code, name, ip, first_seen, last_seen, count)
             VALUES(?, ?, ?, ?, ?, 1)
             ON CONFLICT(friend_code, ip) DO UPDATE SET
                 name = CASE WHEN excluded.name <> '' THEN excluded.name ELSE players.name END,
                 last_seen = excluded.last_seen,
                 count = players.count + 1",
            params![friend_code, name, ip, ts, ts],
        ) {
            eprintln!("player db: {e}");
        }
        if !name.is_empty() {
            if let Err(e) = db.execute(
                "INSERT INTO player_names(friend_code, name, first_seen, last_seen, count)
                 VALUES(?, ?, ?, ?, 1)
                 ON CONFLICT(friend_code, name) DO UPDATE SET
                     last_seen = excluded.last_seen,
                     count = player_names.count + 1",
                params![friend_code, name, ts, ts],
            ) {
                eprintln!("player db: {e}");
            }
        }
    }

    pub fn search(&self, q: &str, limit: usize) -> Vec<PlayerRecord> {
        let limit = limit.clamp(1, 1000);
        let Ok(db) = self.db.lock() else { return Vec::new() };
        let mut where_ = String::new();
        let mut args: Vec<String> = Vec::new();
        if !q.is_empty() {
            let like = format!("%{}%", q.replace('\\', "\\\\").replace('%', "\\%").replace('_', "\\_"));
            let decoded = decode_friend_code(q);
            where_ = " WHERE name LIKE ? ESCAPE '\\' OR friend_code LIKE ? ESCAPE '\\' OR ip LIKE ? ESCAPE '\\' \
                OR friend_code IN (SELECT friend_code FROM player_names WHERE name LIKE ? ESCAPE '\\') \
                OR friend_code IN (SELECT friend_code FROM fed_player_names WHERE name LIKE ? ESCAPE '\\') \
                OR friend_code = ?"
                .to_string();
            args = vec![like.clone(), like.clone(), like.clone(), like.clone(), like, decoded];
        }
        let sql = format!(
            "SELECT friend_code, name, ip, first_seen, last_seen, count FROM players{} \
             UNION ALL SELECT friend_code, name, ip, first_seen, last_seen, count FROM fed_players{}",
            where_, where_
        );
        let all_args: Vec<&dyn rusqlite::ToSql> = args.iter().chain(args.iter()).map(|x| x as &dyn rusqlite::ToSql).collect();
        let mut agg: std::collections::HashMap<(String, String), (String, String, i64, i64, i64, i64)> = std::collections::HashMap::new();
        if let Ok(mut st) = db.prepare(&sql) {
            if let Ok(it) = st.query_map(all_args.as_slice(), |r| {
                Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?, r.get::<_, String>(2)?,
                    r.get::<_, i64>(3)?, r.get::<_, i64>(4)?, r.get::<_, i64>(5)?))
            }) {
                for (fc, name, ip, first, last, count) in it.flatten() {
                    let e = agg.entry((fc.clone(), ip.clone())).or_insert((String::new(), ip, first, last, 0, -1));
                    if first < e.2 { e.2 = first; }
                    if last > e.3 { e.3 = last; }
                    e.4 += count;
                    if !name.is_empty() && last > e.5 { e.0 = name; e.5 = last; }
                }
            }
        }
        let mut aliases: std::collections::HashMap<String, Vec<String>> = std::collections::HashMap::new();
        if let Ok(mut st) = db.prepare(
            "SELECT friend_code, name, MAX(last_seen) AS ls FROM (\
             SELECT friend_code, name, last_seen FROM player_names UNION ALL \
             SELECT friend_code, name, last_seen FROM fed_player_names) GROUP BY friend_code, name ORDER BY ls DESC") {
            if let Ok(it) = st.query_map([], |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?))) {
                for (fc, name) in it.flatten() { aliases.entry(fc).or_default().push(name); }
            }
        }
        let mut out: Vec<PlayerRecord> = agg.into_iter().map(|((fc, _ip), (name, ip, first, last, count, _))| {
            PlayerRecord { code: encode_friend_code(&fc), names: aliases.get(&fc).cloned().unwrap_or_default(),
                friend_code: fc, name, ip, first_seen: first, last_seen: last, count }
        }).collect();
        out.sort_by(|a, b| b.last_seen.cmp(&a.last_seen));
        out.truncate(limit);
        out
    }
}

/// Unix seconds to an ISO-8601 UTC timestamp (`2026-12-16T14:00:00Z`), same as Go/Python.
pub fn iso_time(secs: i64) -> String {
    let days = secs.div_euclid(86_400);
    let sod = secs.rem_euclid(86_400);
    let (h, m, s) = (sod / 3600, (sod % 3600) / 60, sod % 60);
    let z = days + 719_468;
    let era = if z >= 0 { z } else { z - 146_096 } / 146_097;
    let doe = (z - era * 146_097) as u64;
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146_096) / 365;
    let y = yoe as i64 + era * 400;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let d = doy - (153 * mp + 2) / 5 + 1;
    let mth = if mp < 10 { mp + 3 } else { mp - 9 };
    let yy = y + if mth <= 2 { 1 } else { 0 };
    format!("{yy:04}-{mth:02}-{d:02}T{h:02}:{m:02}:{s:02}Z")
}

impl PlayerDB {
    fn ips_of_friend_locked(db: &Connection, friend_code: &str) -> Vec<String> {
        let Ok(mut st) = db.prepare("SELECT DISTINCT ip FROM (SELECT ip FROM players WHERE friend_code = ?1 UNION ALL SELECT ip FROM fed_players WHERE friend_code = ?1) ORDER BY ip") else {
            return Vec::new();
        };
        st.query_map(params![friend_code], |r| r.get::<_, String>(0))
            .map(|it| it.filter_map(|r| r.ok()).collect())
            .unwrap_or_default()
    }

    pub fn ban_friend(&self, friend_code: &str, reason: &str, ts: i64) -> Vec<String> {
        let Ok(db) = self.db.lock() else { return Vec::new() };
        let ips = Self::ips_of_friend_locked(&db, friend_code);
        let _ = db.execute(
            "INSERT INTO banned_friends(friend_code, reason, created_at) VALUES(?1, ?2, ?3)
             ON CONFLICT(friend_code) DO UPDATE SET reason = excluded.reason, created_at = excluded.created_at",
            params![friend_code, reason, ts],
        );
        for ip in &ips {
            let _ = db.execute(
                "INSERT INTO banned_ips(ip, friend_code, created_at) VALUES(?1, ?2, ?3)
                 ON CONFLICT(ip, friend_code) DO NOTHING",
                params![ip, friend_code, ts],
            );
        }
        ips
    }

    pub fn ban_ip(&self, ip: &str, friend_code: &str, ts: i64) {
        if ip.is_empty() {
            return;
        }
        if let Ok(db) = self.db.lock() {
            let _ = db.execute(
                "INSERT INTO banned_ips(ip, friend_code, created_at) VALUES(?1, ?2, ?3) ON CONFLICT(ip, friend_code) DO NOTHING",
                params![ip, friend_code, ts],
            );
        }
    }

    fn banned_ips_of_friend_locked(db: &Connection, friend_code: &str) -> Vec<String> {
        let Ok(mut st) = db.prepare("SELECT ip FROM banned_ips WHERE friend_code = ?1 ORDER BY ip") else {
            return Vec::new();
        };
        st.query_map(params![friend_code], |r| r.get::<_, String>(0))
            .map(|it| it.filter_map(|r| r.ok()).collect())
            .unwrap_or_default()
    }

    pub fn unban_ip(&self, ip: &str) -> Vec<String> {
        let Ok(db) = self.db.lock() else { return Vec::new() };
        let fcs: Vec<String> = db
            .prepare("SELECT friend_code FROM banned_ips WHERE ip = ?1 ORDER BY friend_code")
            .and_then(|mut st| st.query_map(params![ip], |r| r.get::<_, String>(0)).map(|it| it.filter_map(|x| x.ok()).collect()))
            .unwrap_or_default();
        let _ = db.execute("DELETE FROM banned_ips WHERE ip = ?1", params![ip]);
        fcs
    }

    pub fn unban_ips_for_friend(&self, friend_code: &str) -> Vec<String> {
        let Ok(db) = self.db.lock() else { return Vec::new() };
        let ips = Self::banned_ips_of_friend_locked(&db, friend_code);
        let _ = db.execute("DELETE FROM banned_ips WHERE friend_code = ?1", params![friend_code]);
        ips
    }

    pub fn unban_friend(&self, friend_code: &str) -> Vec<String> {
        let Ok(db) = self.db.lock() else { return Vec::new() };
        let ips = Self::ips_of_friend_locked(&db, friend_code);
        let _ = db.execute("DELETE FROM banned_ips WHERE friend_code = ?1", params![friend_code]);
        let _ = db.execute("DELETE FROM global_bans WHERE friend_code = ?1", params![friend_code]);
        let _ = db.execute("DELETE FROM banned_friends WHERE friend_code = ?1", params![friend_code]);
        ips
    }

    pub fn banned_friends(&self) -> std::collections::HashSet<String> {
        let mut out = std::collections::HashSet::new();
        if let Ok(db) = self.db.lock() {
            if let Ok(mut st) = db.prepare("SELECT friend_code FROM banned_friends") {
                if let Ok(it) = st.query_map([], |r| r.get::<_, String>(0)) {
                    for x in it.flatten() { out.insert(x); }
                }
            }
        }
        out
    }

    pub fn banned_ips(&self) -> std::collections::HashSet<String> {
        let mut out = std::collections::HashSet::new();
        if let Ok(db) = self.db.lock() {
            if let Ok(mut st) = db.prepare("SELECT DISTINCT ip FROM banned_ips") {
                if let Ok(it) = st.query_map([], |r| r.get::<_, String>(0)) {
                    for x in it.flatten() { out.insert(x); }
                }
            }
        }
        out
    }

    pub fn ban_list(&self) -> (Vec<BannedFriend>, Vec<BannedIP>) {
        let mut friends = Vec::new();
        let mut ips = Vec::new();
        let Ok(db) = self.db.lock() else { return (friends, ips) };
        if let Ok(mut st) = db.prepare("SELECT friend_code, reason, created_at FROM banned_friends ORDER BY created_at DESC") {
            if let Ok(it) = st.query_map([], |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?, r.get::<_, i64>(2)?))) {
                for (fc, reason, ts) in it.flatten() {
                    let list = Self::banned_ips_of_friend_locked(&db, &fc);
                    friends.push(BannedFriend { code: encode_friend_code(&fc), friend_code: fc, reason, created_at: ts, ips: list });
                }
            }
        }
        if let Ok(mut st) = db.prepare("SELECT ip, friend_code, created_at FROM banned_ips ORDER BY created_at DESC") {
            if let Ok(it) = st.query_map([], |r| Ok(BannedIP { ip: r.get(0)?, friend_code: r.get(1)?, created_at: r.get(2)? })) {
                ips = it.flatten().collect();
            }
        }
        (friends, ips)
    }
}

impl PlayerDB {
    pub fn local_snapshot(&self) -> (Vec<serde_json::Value>, Vec<serde_json::Value>) {
        let mut players = Vec::new();
        let mut names = Vec::new();
        let Ok(db) = self.db.lock() else { return (players, names) };
        if let Ok(mut st) = db.prepare("SELECT friend_code, name, ip, first_seen, last_seen, count FROM players") {
            if let Ok(it) = st.query_map([], |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?, r.get::<_, String>(2)?,
                r.get::<_, i64>(3)?, r.get::<_, i64>(4)?, r.get::<_, i64>(5)?))) {
                for (fc, name, ip, first, last, count) in it.flatten() {
                    players.push(serde_json::json!({"friend_code": fc, "name": name, "ip": ip,
                        "first_seen": first, "last_seen": last, "count": count}));
                }
            }
        }
        if let Ok(mut st) = db.prepare("SELECT friend_code, name, first_seen, last_seen, count FROM player_names") {
            if let Ok(it) = st.query_map([], |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?,
                r.get::<_, i64>(2)?, r.get::<_, i64>(3)?, r.get::<_, i64>(4)?))) {
                for (fc, name, first, last, count) in it.flatten() {
                    names.push(serde_json::json!({"friend_code": fc, "name": name,
                        "first_seen": first, "last_seen": last, "count": count}));
                }
            }
        }
        (players, names)
    }

    pub fn replace_origin(&self, origin: &str, players: &[serde_json::Value], names: &[serde_json::Value]) {
        if origin.is_empty() { return; }
        let Ok(db) = self.db.lock() else { return };
        let vs = |v: &serde_json::Value, k: &str| -> String {
            v.get(k).and_then(|x| x.as_str()).unwrap_or("").to_string()
        };
        let vi = |v: &serde_json::Value, k: &str| -> i64 { v.get(k).and_then(|x| x.as_i64()).unwrap_or(0) };
        let _ = db.execute("DELETE FROM fed_players WHERE origin = ?1", params![origin]);
        let _ = db.execute("DELETE FROM fed_player_names WHERE origin = ?1", params![origin]);
        for v in players {
            let _ = db.execute("INSERT OR REPLACE INTO fed_players(origin, friend_code, name, ip, first_seen, last_seen, count) VALUES(?1,?2,?3,?4,?5,?6,?7)",
                params![origin, vs(v, "friend_code"), vs(v, "name"), vs(v, "ip"), vi(v, "first_seen"), vi(v, "last_seen"), vi(v, "count")]);
        }
        for v in names {
            let _ = db.execute("INSERT OR REPLACE INTO fed_player_names(origin, friend_code, name, first_seen, last_seen, count) VALUES(?1,?2,?3,?4,?5,?6)",
                params![origin, vs(v, "friend_code"), vs(v, "name"), vi(v, "first_seen"), vi(v, "last_seen"), vi(v, "count")]);
        }
    }

    pub fn save_proposal(&self, pr: &serde_json::Value) {
        let Ok(db) = self.db.lock() else { return };
        let gs = |k: &str| pr.get(k).and_then(|x| x.as_str()).unwrap_or("").to_string();
        let gi = |k: &str| pr.get(k).and_then(|x| x.as_i64()).unwrap_or(0);
        let _ = db.execute("INSERT INTO ban_proposals(friend_code, reason, evidence, proposer, created_at, expires_at, sig) VALUES(?1,?2,?3,?4,?5,?6,?7)
            ON CONFLICT(friend_code) DO UPDATE SET
              reason = CASE WHEN excluded.created_at >= ban_proposals.created_at THEN excluded.reason ELSE ban_proposals.reason END,
              evidence = CASE WHEN excluded.created_at >= ban_proposals.created_at THEN excluded.evidence ELSE ban_proposals.evidence END,
              proposer = CASE WHEN excluded.created_at >= ban_proposals.created_at THEN excluded.proposer ELSE ban_proposals.proposer END,
              created_at = CASE WHEN excluded.created_at >= ban_proposals.created_at THEN excluded.created_at ELSE ban_proposals.created_at END,
              expires_at = CASE WHEN excluded.created_at >= ban_proposals.created_at THEN excluded.expires_at ELSE ban_proposals.expires_at END,
              sig = CASE WHEN excluded.created_at >= ban_proposals.created_at THEN excluded.sig ELSE ban_proposals.sig END",
            params![gs("friend_code"), gs("reason"), gs("evidence"), gs("proposer"), gi("created_at"), gi("expires_at"), gs("sig")]);
    }

    pub fn save_vote(&self, v: &serde_json::Value) {
        let fc = v.get("friend_code").and_then(|x| x.as_str()).unwrap_or("");
        let voter = v.get("voter").and_then(|x| x.as_str()).unwrap_or("");
        if fc.is_empty() || voter.is_empty() { return; }
        let Ok(db) = self.db.lock() else { return };
        let ap = if v.get("approve").and_then(|x| x.as_bool()).unwrap_or(false) { 1i64 } else { 0 };
        let _ = db.execute("INSERT INTO ban_votes(friend_code, voter, approve, voted_at, sig) VALUES(?1,?2,?3,?4,?5)
            ON CONFLICT(friend_code, voter) DO UPDATE SET approve=excluded.approve, voted_at=excluded.voted_at, sig=excluded.sig
            WHERE excluded.voted_at >= ban_votes.voted_at",
            params![fc, voter, ap, v.get("voted_at").and_then(|x| x.as_i64()).unwrap_or(0),
                    v.get("sig").and_then(|x| x.as_str()).unwrap_or("")]);
    }

    pub fn proposal_exists(&self, fc: &str) -> bool {
        let Ok(db) = self.db.lock() else { return false };
        db.query_row("SELECT COUNT(*) FROM ban_proposals WHERE friend_code = ?1", params![fc], |r| r.get::<_, i64>(0)).unwrap_or(0) > 0
    }

    pub fn approvals(&self, fc: &str) -> Vec<String> {
        let Ok(db) = self.db.lock() else { return Vec::new() };
        db.prepare("SELECT voter FROM ban_votes WHERE friend_code = ?1 AND approve = 1 ORDER BY voter")
            .and_then(|mut st| st.query_map(params![fc], |r| r.get::<_, String>(0)).map(|it| it.flatten().collect()))
            .unwrap_or_default()
    }

    pub fn proposal_count_by(&self, proposer: &str, since: i64) -> i64 {
        let Ok(db) = self.db.lock() else { return 0 };
        db.query_row("SELECT COUNT(*) FROM ban_proposals WHERE proposer = ?1 AND created_at >= ?2", params![proposer, since], |r| r.get::<_, i64>(0)).unwrap_or(0)
    }

    pub fn activate_global_ban(&self, fc: &str, reason: &str, ts: i64) -> (Vec<String>, bool) {
        let Ok(db) = self.db.lock() else { return (Vec::new(), false) };
        if db.query_row("SELECT COUNT(*) FROM global_bans WHERE friend_code = ?1", params![fc], |r| r.get::<_, i64>(0)).unwrap_or(0) > 0 {
            return (Vec::new(), false);
        }
        let ips = Self::ips_of_friend_locked(&db, fc);
        let _ = db.execute("INSERT OR IGNORE INTO global_bans(friend_code, reason, activated_at) VALUES(?1,?2,?3)", params![fc, reason, ts]);
        let _ = db.execute("INSERT INTO banned_friends(friend_code, reason, created_at) VALUES(?1,?2,?3)
            ON CONFLICT(friend_code) DO UPDATE SET reason=excluded.reason, created_at=excluded.created_at",
            params![fc, format!("global: {reason}"), ts]);
        for ip in &ips {
            let _ = db.execute("INSERT OR IGNORE INTO banned_ips(ip, friend_code, created_at) VALUES(?1,?2,?3)", params![ip, fc, ts]);
        }
        (ips, true)
    }

    pub fn list_proposals(&self) -> (Vec<serde_json::Value>, Vec<serde_json::Value>) {
        let mut proposals: Vec<serde_json::Value> = Vec::new();
        let mut votes: Vec<serde_json::Value> = Vec::new();
        let Ok(db) = self.db.lock() else { return (proposals, votes) };
        if let Ok(mut st) = db.prepare("SELECT friend_code, reason, evidence, proposer, created_at, expires_at, sig FROM ban_proposals ORDER BY created_at DESC LIMIT 500") {
            if let Ok(it) = st.query_map([], |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?, r.get::<_, String>(2)?,
                r.get::<_, String>(3)?, r.get::<_, i64>(4)?, r.get::<_, i64>(5)?, r.get::<_, String>(6)?))) {
                for (fc, reason, evidence, proposer, created, expires, sig) in it.flatten() {
                    let active = db.query_row("SELECT COUNT(*) FROM global_bans WHERE friend_code = ?1", params![fc], |r| r.get::<_, i64>(0)).unwrap_or(0) > 0;
                    proposals.push(serde_json::json!({"friend_code": fc, "code": encode_friend_code(&fc),
                        "reason": reason, "evidence": evidence, "proposer": proposer,
                        "created_at": created, "expires_at": expires, "sig": sig, "active": active, "votes": []}));
                }
            }
        }
        if let Ok(mut st) = db.prepare("SELECT friend_code, voter, approve, voted_at, sig FROM ban_votes ORDER BY voted_at") {
            if let Ok(it) = st.query_map([], |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?, r.get::<_, i64>(2)?,
                r.get::<_, i64>(3)?, r.get::<_, String>(4)?))) {
                for (fc, voter, approve, at, sig) in it.flatten() {
                    votes.push(serde_json::json!({"friend_code": fc, "voter": voter, "approve": approve != 0, "voted_at": at, "sig": sig}));
                }
            }
        }
        (proposals, votes)
    }
}
