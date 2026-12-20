// SPDX-License-Identifier: MulanPSL-2.0
// Federation code Copyright (c) 2026 MEKCCK / MHRelink; based on the original hub server, Copyright (c) 2026 Rokk; its MIT notice is in the repository's THIRD_PARTY_NOTICES.

// Player database: local PRESENCE observations (hunter name, IP, friend code), merged
// player records pulled from federation peers, local/IP bans, and MHGF v3.5 global-ban
// proposals/votes. Stored in SQLite.
package main

import (
	"database/sql"
	"encoding/hex"
	"log"
	"math/big"
	"strings"
	"sync"
	"time"

	_ "modernc.org/sqlite"
)

// PlayerRecord is one aggregated row of the player database (local + federation).
type PlayerRecord struct {
	FriendCode string    `json:"friend_code"`
	Code       string    `json:"code"` // 4x4 Crockford base32 form, e.g. KC7H-DGRC-1E5H-WSK5
	Name       string    `json:"name"`
	IP         string    `json:"ip"`
	FirstSeen  time.Time `json:"first_seen"`
	LastSeen   time.Time `json:"last_seen"`
	Count      int64     `json:"count"`
	Names      []string  `json:"names"` // every hunter name seen for this friend code
}

// SyncPlayer / SyncName are the rows exchanged between federation peers.
type SyncPlayer struct {
	FriendCode string `json:"friend_code"`
	Name       string `json:"name"`
	IP         string `json:"ip"`
	FirstSeen  int64  `json:"first_seen"`
	LastSeen   int64  `json:"last_seen"`
	Count      int64  `json:"count"`
}

type SyncName struct {
	FriendCode string `json:"friend_code"`
	Name       string `json:"name"`
	FirstSeen  int64  `json:"first_seen"`
	LastSeen   int64  `json:"last_seen"`
	Count      int64  `json:"count"`
}

// BanProposal is a signed request to ban a friend code federation-wide.
type BanProposal struct {
	FriendCode string    `json:"friend_code"`
	Code       string    `json:"code,omitempty"`
	Reason     string    `json:"reason"`
	Evidence   string    `json:"evidence"`
	Proposer   string    `json:"proposer"`
	CreatedAt  int64     `json:"created_at"`
	ExpiresAt  int64     `json:"expires_at"`
	Sig        string    `json:"sig"`
	Active     bool      `json:"active,omitempty"`
	Votes      []BanVote `json:"votes,omitempty"`
}

// BanVote is one node's signed approval/refusal of a proposal.
type BanVote struct {
	FriendCode string `json:"friend_code"`
	Voter      string `json:"voter"`
	Approve    bool   `json:"approve"`
	VotedAt    int64  `json:"voted_at"`
	Sig        string `json:"sig"`
}

const friendCodeAlphabet = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"

// encodeFriendCode4x4 turns the 10-byte (20 hex) friend id into its 4x4 Crockford base32 form.
func encodeFriendCode4x4(hexCode string) string {
	b, err := hex.DecodeString(hexCode)
	if err != nil || len(b) != friendLen {
		return ""
	}
	n := new(big.Int).SetBytes(b)
	out := make([]byte, 16)
	mask := big.NewInt(31)
	for i := range out {
		v := new(big.Int).Rsh(n, uint(5*(15-i)))
		v.And(v, mask)
		out[i] = friendCodeAlphabet[v.Int64()]
	}
	s := string(out)
	return s[:4] + "-" + s[4:8] + "-" + s[8:12] + "-" + s[12:]
}

// decodeFriendCode4x4 turns a 4x4 (or plain 16-char) code back into the 20-hex friend id.
func decodeFriendCode4x4(code string) string {
	clean := strings.ToUpper(strings.ReplaceAll(strings.TrimSpace(code), "-", ""))
	if len(clean) != 16 {
		return ""
	}
	n := new(big.Int)
	for _, ch := range clean {
		idx := strings.IndexRune(friendCodeAlphabet, ch)
		if idx < 0 {
			return ""
		}
		n.Lsh(n, 5)
		n.Or(n, big.NewInt(int64(idx)))
	}
	b := make([]byte, friendLen)
	n.FillBytes(b)
	return hex.EncodeToString(b)
}

type playerDB struct {
	mu sync.Mutex
	db *sql.DB
}

func openPlayerDB(path string) (*playerDB, error) {
	dsn := "file:" + path + "?_pragma=busy_timeout(5000)&_pragma=journal_mode(WAL)"
	db, err := sql.Open("sqlite", dsn)
	if err != nil {
		return nil, err
	}
	db.SetMaxOpenConns(1)
	const schema = `CREATE TABLE IF NOT EXISTS players (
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
	);`
	if _, err := db.Exec(schema); err != nil {
		db.Close()
		return nil, err
	}
	if err := migrateBannedIPs(db); err != nil {
		db.Close()
		return nil, err
	}
	return &playerDB{db: db}, nil
}

// migrateBannedIPs upgrades the old single-column PRIMARY KEY (ip) to PRIMARY KEY (ip, friend_code).
func migrateBannedIPs(db *sql.DB) error {
	rows, err := db.Query(`PRAGMA table_info(banned_ips)`)
	if err != nil {
		return err
	}
	fcPK := -1
	for rows.Next() {
		var cid, notnull, pk int
		var name, ctype string
		var dflt sql.NullString
		if rows.Scan(&cid, &name, &ctype, &notnull, &dflt, &pk) == nil && name == "friend_code" {
			fcPK = pk
		}
	}
	rows.Close()
	if fcPK != 0 {
		return nil
	}
	tx, err := db.Begin()
	if err != nil {
		return err
	}
	stmts := []string{
		`ALTER TABLE banned_ips RENAME TO banned_ips_old`,
		`CREATE TABLE banned_ips (
			ip TEXT NOT NULL,
			friend_code TEXT NOT NULL DEFAULT '',
			created_at INTEGER NOT NULL,
			PRIMARY KEY (ip, friend_code)
		)`,
		`INSERT OR IGNORE INTO banned_ips(ip, friend_code, created_at)
			SELECT ip, friend_code, created_at FROM banned_ips_old`,
		`DROP TABLE banned_ips_old`,
	}
	for _, q := range stmts {
		if _, err := tx.Exec(q); err != nil {
			tx.Rollback()
			return err
		}
	}
	return tx.Commit()
}

func (p *playerDB) close() {
	if p != nil && p.db != nil {
		p.db.Close()
	}
}

// record upserts one local PRESENCE: same friend code and IP update the name (when
// non-empty), the last time seen and the counter.
func (p *playerDB) record(id [friendLen]byte, name, ip string, at time.Time) {
	if p == nil {
		return
	}
	ts := at.Unix()
	p.mu.Lock()
	defer p.mu.Unlock()
	_, err := p.db.Exec(`INSERT INTO players(friend_code, name, ip, first_seen, last_seen, count)
		VALUES(?, ?, ?, ?, ?, 1)
		ON CONFLICT(friend_code, ip) DO UPDATE SET
			name = CASE WHEN excluded.name <> '' THEN excluded.name ELSE players.name END,
			last_seen = excluded.last_seen,
			count = players.count + 1`,
		hex.EncodeToString(id[:]), name, ip, ts, ts)
	if err != nil {
		log.Printf("player db: %v", err)
	}
	if name != "" {
		if _, err := p.db.Exec(`INSERT INTO player_names(friend_code, name, first_seen, last_seen, count)
			VALUES(?, ?, ?, ?, 1)
			ON CONFLICT(friend_code, name) DO UPDATE SET
				last_seen = excluded.last_seen,
				count = player_names.count + 1`,
			hex.EncodeToString(id[:]), name, ts, ts); err != nil {
			log.Printf("player db: %v", err)
		}
	}
}

// localSnapshot returns this node's own observations for federation sync.
func (p *playerDB) localSnapshot() ([]SyncPlayer, []SyncName) {
	players := []SyncPlayer{}
	names := []SyncName{}
	if p == nil {
		return players, names
	}
	p.mu.Lock()
	defer p.mu.Unlock()
	rows, err := p.db.Query(`SELECT friend_code, name, ip, first_seen, last_seen, count FROM players ORDER BY friend_code, ip`)
	if err == nil {
		for rows.Next() {
			var r SyncPlayer
			if rows.Scan(&r.FriendCode, &r.Name, &r.IP, &r.FirstSeen, &r.LastSeen, &r.Count) == nil {
				players = append(players, r)
			}
		}
		rows.Close()
	}
	rows2, err := p.db.Query(`SELECT friend_code, name, first_seen, last_seen, count FROM player_names ORDER BY friend_code, name`)
	if err == nil {
		for rows2.Next() {
			var r SyncName
			if rows2.Scan(&r.FriendCode, &r.Name, &r.FirstSeen, &r.LastSeen, &r.Count) == nil {
				names = append(names, r)
			}
		}
		rows2.Close()
	}
	return players, names
}

// replaceOrigin replaces all imported rows that came from one federation peer.
func (p *playerDB) replaceOrigin(origin string, players []SyncPlayer, names []SyncName) {
	if p == nil || origin == "" {
		return
	}
	p.mu.Lock()
	defer p.mu.Unlock()
	tx, err := p.db.Begin()
	if err != nil {
		return
	}
	if _, err := tx.Exec(`DELETE FROM fed_players WHERE origin = ?`, origin); err != nil {
		tx.Rollback()
		return
	}
	if _, err := tx.Exec(`DELETE FROM fed_player_names WHERE origin = ?`, origin); err != nil {
		tx.Rollback()
		return
	}
	for _, r := range players {
		if _, err := tx.Exec(`INSERT OR REPLACE INTO fed_players(origin, friend_code, name, ip, first_seen, last_seen, count)
			VALUES(?, ?, ?, ?, ?, ?, ?)`, origin, r.FriendCode, r.Name, r.IP, r.FirstSeen, r.LastSeen, r.Count); err != nil {
			tx.Rollback()
			return
		}
	}
	for _, r := range names {
		if _, err := tx.Exec(`INSERT OR REPLACE INTO fed_player_names(origin, friend_code, name, first_seen, last_seen, count)
			VALUES(?, ?, ?, ?, ?, ?)`, origin, r.FriendCode, r.Name, r.FirstSeen, r.LastSeen, r.Count); err != nil {
			tx.Rollback()
			return
		}
	}
	tx.Commit()
}

// search returns records whose name, friend code or IP contains q (empty: the most
// recently seen players), newest first, aggregated across local and federation data.
func (p *playerDB) search(q string, limit int) ([]PlayerRecord, error) {
	if p == nil {
		return []PlayerRecord{}, nil
	}
	if limit <= 0 {
		limit = 200
	}
	if limit > 1000 {
		limit = 1000
	}
	p.mu.Lock()
	defer p.mu.Unlock()
	where := ""
	args := []any{}
	if q != "" {
		pat := "%" + escapeLike(q) + "%"
		conds := []string{
			`name LIKE ? ESCAPE '\'`, `friend_code LIKE ? ESCAPE '\'`, `ip LIKE ? ESCAPE '\'`,
			`friend_code IN (SELECT friend_code FROM player_names WHERE name LIKE ? ESCAPE '\')
			 OR friend_code IN (SELECT friend_code FROM fed_player_names WHERE name LIKE ? ESCAPE '\')`,
		}
		args = append(args, pat, pat, pat, pat, pat)
		if dec := decodeFriendCode4x4(q); dec != "" {
			conds = append(conds, `friend_code = ?`)
			args = append(args, dec)
		}
		where = " WHERE " + strings.Join(conds, " OR ")
	}
	query := `SELECT friend_code, name, ip, first_seen, last_seen, count FROM players` + where +
		` UNION ALL SELECT friend_code, name, ip, first_seen, last_seen, count FROM fed_players` + where
	// duplicate args for the second SELECT
	allArgs := append(append([]any{}, args...), args...)
	rows, err := p.db.Query(query, allArgs...)
	if err != nil {
		return nil, err
	}
	type agg struct {
		r        PlayerRecord
		first    int64
		last     int64
		nameLast int64
	}
	byKey := map[string]*agg{}
	for rows.Next() {
		var fc, name, ip string
		var first, last, count int64
		if err := rows.Scan(&fc, &name, &ip, &first, &last, &count); err != nil {
			rows.Close()
			return nil, err
		}
		key := fc + "|" + ip
		a := byKey[key]
		if a == nil {
			a = &agg{r: PlayerRecord{FriendCode: fc, IP: ip}, first: first, last: last, nameLast: -1}
			byKey[key] = a
		}
		if first < a.first {
			a.first = first
		}
		if last > a.last {
			a.last = last
		}
		a.r.Count += count
		if name != "" && last > a.nameLast {
			a.nameLast = last
			a.r.Name = name
		}
	}
	rows.Close()
	if err := rows.Err(); err != nil {
		return nil, err
	}
	// aliases from local + federation name tables
	aliasQuery := `SELECT friend_code, name, MAX(last_seen) AS ls FROM (
		SELECT friend_code, name, last_seen FROM player_names
		UNION ALL
		SELECT friend_code, name, last_seen FROM fed_player_names
	) GROUP BY friend_code, name ORDER BY ls DESC`
	aliasRows, err := p.db.Query(aliasQuery)
	aliases := map[string][]string{}
	if err == nil {
		for aliasRows.Next() {
			var fc, name string
			var ls int64
			if aliasRows.Scan(&fc, &name, &ls) == nil {
				aliases[fc] = append(aliases[fc], name)
			}
		}
		aliasRows.Close()
	}
	out := []PlayerRecord{}
	for _, a := range byKey {
		a.r.FirstSeen = time.Unix(a.first, 0).UTC()
		a.r.LastSeen = time.Unix(a.last, 0).UTC()
		a.r.Code = encodeFriendCode4x4(a.r.FriendCode)
		a.r.Names = aliases[a.r.FriendCode]
		if a.r.Names == nil {
			a.r.Names = []string{}
		}
		out = append(out, a.r)
	}
	for i := 1; i < len(out); i++ {
		for j := i; j > 0 && out[j].LastSeen.After(out[j-1].LastSeen); j-- {
			out[j], out[j-1] = out[j-1], out[j]
		}
	}
	if len(out) > limit {
		out = out[:limit]
	}
	return out, nil
}

func escapeLike(s string) string {
	return strings.NewReplacer(`\`, `\\`, `%`, `\%`, `_`, `\_`).Replace(s)
}

// BannedFriend is a friend-code ban (all IPs seen for it are banned too).
type BannedFriend struct {
	FriendCode string    `json:"friend_code"`
	Code       string    `json:"code"`
	Reason     string    `json:"reason"`
	CreatedAt  time.Time `json:"created_at"`
	IPs        []string  `json:"ips"`
}

// BannedIP is one banned address.
type BannedIP struct {
	IP         string    `json:"ip"`
	FriendCode string    `json:"friend_code"`
	CreatedAt  time.Time `json:"created_at"`
}

func (p *playerDB) bannedIPsOfFriendLocked(friendCode string) []string {
	rows, err := p.db.Query(`SELECT ip FROM banned_ips WHERE friend_code = ? ORDER BY ip`, friendCode)
	if err != nil {
		return []string{}
	}
	defer rows.Close()
	ips := []string{}
	for rows.Next() {
		var ip string
		if rows.Scan(&ip) == nil {
			ips = append(ips, ip)
		}
	}
	return ips
}

// unbanIP lifts one banned IP (returns the friend codes it was tied to).
func (p *playerDB) unbanIP(ip string) ([]string, error) {
	if p == nil || ip == "" {
		return []string{}, nil
	}
	p.mu.Lock()
	defer p.mu.Unlock()
	fcs := []string{}
	rows, err := p.db.Query(`SELECT friend_code FROM banned_ips WHERE ip = ? ORDER BY friend_code`, ip)
	if err == nil {
		for rows.Next() {
			var fc string
			if rows.Scan(&fc) == nil {
				fcs = append(fcs, fc)
			}
		}
		rows.Close()
	}
	_, err = p.db.Exec(`DELETE FROM banned_ips WHERE ip = ?`, ip)
	return fcs, err
}

// unbanIPsForFriend lifts the IP bans belonging to a friend code while keeping it banned.
func (p *playerDB) unbanIPsForFriend(friendCode string) ([]string, error) {
	if p == nil {
		return []string{}, nil
	}
	p.mu.Lock()
	defer p.mu.Unlock()
	ips := p.bannedIPsOfFriendLocked(friendCode)
	if _, err := p.db.Exec(`DELETE FROM banned_ips WHERE friend_code = ?`, friendCode); err != nil {
		return nil, err
	}
	return ips, nil
}

func (p *playerDB) ipsOfFriendLocked(friendCode string) []string {
	rows, err := p.db.Query(`SELECT DISTINCT ip FROM (
		SELECT ip FROM players WHERE friend_code = ?1
		UNION ALL SELECT ip FROM fed_players WHERE friend_code = ?1) ORDER BY ip`, friendCode)
	if err != nil {
		return nil
	}
	defer rows.Close()
	ips := []string{}
	for rows.Next() {
		var ip string
		if rows.Scan(&ip) == nil {
			ips = append(ips, ip)
		}
	}
	return ips
}

// banFriend bans a friend code and every IP recorded for it (past and current).
func (p *playerDB) banFriend(friendCode, reason string, at time.Time) ([]string, error) {
	if p == nil {
		return nil, nil
	}
	ts := at.Unix()
	p.mu.Lock()
	defer p.mu.Unlock()
	ips := p.ipsOfFriendLocked(friendCode)
	tx, err := p.db.Begin()
	if err != nil {
		return nil, err
	}
	if _, err := tx.Exec(`INSERT INTO banned_friends(friend_code, reason, created_at) VALUES(?, ?, ?)
		ON CONFLICT(friend_code) DO UPDATE SET reason = excluded.reason, created_at = excluded.created_at`,
		friendCode, reason, ts); err != nil {
		tx.Rollback()
		return nil, err
	}
	for _, ip := range ips {
		if _, err := tx.Exec(`INSERT INTO banned_ips(ip, friend_code, created_at) VALUES(?, ?, ?)
			ON CONFLICT(ip, friend_code) DO NOTHING`, ip, friendCode, ts); err != nil {
			tx.Rollback()
			return nil, err
		}
	}
	if err := tx.Commit(); err != nil {
		return nil, err
	}
	return ips, nil
}

func (p *playerDB) banIP(ip, friendCode string, at time.Time) {
	if p == nil || ip == "" {
		return
	}
	p.mu.Lock()
	defer p.mu.Unlock()
	p.db.Exec(`INSERT INTO banned_ips(ip, friend_code, created_at) VALUES(?, ?, ?) ON CONFLICT(ip, friend_code) DO NOTHING`, ip, friendCode, at.Unix())
}

func (p *playerDB) unbanFriend(friendCode string) error {
	if p == nil {
		return nil
	}
	p.mu.Lock()
	defer p.mu.Unlock()
	if _, err := p.db.Exec(`DELETE FROM banned_ips WHERE friend_code = ?`, friendCode); err != nil {
		return err
	}
	if _, err := p.db.Exec(`DELETE FROM global_bans WHERE friend_code = ?`, friendCode); err != nil {
		return err
	}
	_, err := p.db.Exec(`DELETE FROM banned_friends WHERE friend_code = ?`, friendCode)
	return err
}

func (p *playerDB) bannedFriends() map[string]bool {
	out := map[string]bool{}
	if p == nil {
		return out
	}
	p.mu.Lock()
	defer p.mu.Unlock()
	rows, err := p.db.Query(`SELECT friend_code FROM banned_friends`)
	if err != nil {
		return out
	}
	defer rows.Close()
	for rows.Next() {
		var fc string
		if rows.Scan(&fc) == nil {
			out[fc] = true
		}
	}
	return out
}

func (p *playerDB) bannedIPs() map[string]bool {
	out := map[string]bool{}
	if p == nil {
		return out
	}
	p.mu.Lock()
	defer p.mu.Unlock()
	rows, err := p.db.Query(`SELECT DISTINCT ip FROM banned_ips`)
	if err != nil {
		return out
	}
	defer rows.Close()
	for rows.Next() {
		var ip string
		if rows.Scan(&ip) == nil {
			out[ip] = true
		}
	}
	return out
}

func (p *playerDB) banList() ([]BannedFriend, []BannedIP) {
	friends := []BannedFriend{}
	ips := []BannedIP{}
	if p == nil {
		return friends, ips
	}
	p.mu.Lock()
	defer p.mu.Unlock()
	rows, err := p.db.Query(`SELECT friend_code, reason, created_at FROM banned_friends ORDER BY created_at DESC`)
	type banRow struct {
		fc, reason string
		ts         int64
	}
	pending := []banRow{}
	if err == nil {
		for rows.Next() {
			var br banRow
			if rows.Scan(&br.fc, &br.reason, &br.ts) == nil {
				pending = append(pending, br)
			}
		}
		rows.Close()
	}
	for _, br := range pending {
		friends = append(friends, BannedFriend{FriendCode: br.fc, Code: encodeFriendCode4x4(br.fc), Reason: br.reason,
			CreatedAt: time.Unix(br.ts, 0).UTC(), IPs: p.bannedIPsOfFriendLocked(br.fc)})
	}
	rows2, err := p.db.Query(`SELECT ip, friend_code, created_at FROM banned_ips ORDER BY created_at DESC`)
	if err == nil {
		for rows2.Next() {
			var b BannedIP
			var ts int64
			if rows2.Scan(&b.IP, &b.FriendCode, &ts) == nil {
				b.CreatedAt = time.Unix(ts, 0).UTC()
				ips = append(ips, b)
			}
		}
		rows2.Close()
	}
	return friends, ips
}

// ---- MHGF v3.5 global ban proposals / votes ---------------------------------

func (p *playerDB) saveProposal(pr BanProposal) {
	if p == nil {
		return
	}
	p.mu.Lock()
	defer p.mu.Unlock()
	p.db.Exec(`INSERT INTO ban_proposals(friend_code, reason, evidence, proposer, created_at, expires_at, sig)
		VALUES(?, ?, ?, ?, ?, ?, ?)
		ON CONFLICT(friend_code) DO UPDATE SET
			reason = CASE WHEN excluded.created_at >= ban_proposals.created_at THEN excluded.reason ELSE ban_proposals.reason END,
			evidence = CASE WHEN excluded.created_at >= ban_proposals.created_at THEN excluded.evidence ELSE ban_proposals.evidence END,
			proposer = CASE WHEN excluded.created_at >= ban_proposals.created_at THEN excluded.proposer ELSE ban_proposals.proposer END,
			created_at = CASE WHEN excluded.created_at >= ban_proposals.created_at THEN excluded.created_at ELSE ban_proposals.created_at END,
			expires_at = CASE WHEN excluded.created_at >= ban_proposals.created_at THEN excluded.expires_at ELSE ban_proposals.expires_at END,
			sig = CASE WHEN excluded.created_at >= ban_proposals.created_at THEN excluded.sig ELSE ban_proposals.sig END`,
		pr.FriendCode, pr.Reason, pr.Evidence, pr.Proposer, pr.CreatedAt, pr.ExpiresAt, pr.Sig)
}

func (p *playerDB) saveVote(v BanVote) {
	if p == nil || v.FriendCode == "" || v.Voter == "" {
		return
	}
	p.mu.Lock()
	defer p.mu.Unlock()
	p.db.Exec(`INSERT INTO ban_votes(friend_code, voter, approve, voted_at, sig) VALUES(?, ?, ?, ?, ?)
		ON CONFLICT(friend_code, voter) DO UPDATE SET approve = excluded.approve, voted_at = excluded.voted_at, sig = excluded.sig
		WHERE excluded.voted_at >= ban_votes.voted_at`,
		v.FriendCode, v.Voter, boolInt(v.Approve), v.VotedAt, v.Sig)
}

func boolInt(b bool) int {
	if b {
		return 1
	}
	return 0
}

func (p *playerDB) proposalExists(friendCode string) bool {
	if p == nil {
		return false
	}
	p.mu.Lock()
	defer p.mu.Unlock()
	var n int
	p.db.QueryRow(`SELECT COUNT(*) FROM ban_proposals WHERE friend_code = ?`, friendCode).Scan(&n)
	return n > 0
}

func (p *playerDB) approvals(friendCode string) []string {
	out := []string{}
	if p == nil {
		return out
	}
	p.mu.Lock()
	defer p.mu.Unlock()
	rows, err := p.db.Query(`SELECT voter FROM ban_votes WHERE friend_code = ? AND approve = 1 ORDER BY voter`, friendCode)
	if err != nil {
		return out
	}
	defer rows.Close()
	for rows.Next() {
		var v string
		if rows.Scan(&v) == nil {
			out = append(out, v)
		}
	}
	return out
}

func (p *playerDB) proposalCountBy(proposer string, since int64) int {
	if p == nil {
		return 0
	}
	p.mu.Lock()
	defer p.mu.Unlock()
	var n int
	p.db.QueryRow(`SELECT COUNT(*) FROM ban_proposals WHERE proposer = ? AND created_at >= ?`, proposer, since).Scan(&n)
	return n
}

// activateGlobalBan records the settled global ban and applies it like a normal friend-code ban.
func (p *playerDB) activateGlobalBan(friendCode, reason string, at time.Time) ([]string, bool) {
	if p == nil {
		return nil, false
	}
	ts := at.Unix()
	p.mu.Lock()
	defer p.mu.Unlock()
	var n int
	p.db.QueryRow(`SELECT COUNT(*) FROM global_bans WHERE friend_code = ?`, friendCode).Scan(&n)
	if n > 0 {
		return nil, false
	}
	ips := p.ipsOfFriendLocked(friendCode)
	tx, err := p.db.Begin()
	if err != nil {
		return nil, false
	}
	tx.Exec(`INSERT OR IGNORE INTO global_bans(friend_code, reason, activated_at) VALUES(?, ?, ?)`, friendCode, reason, ts)
	tx.Exec(`INSERT INTO banned_friends(friend_code, reason, created_at) VALUES(?, ?, ?)
		ON CONFLICT(friend_code) DO UPDATE SET reason = excluded.reason, created_at = excluded.created_at`,
		friendCode, "global: "+reason, ts)
	for _, ip := range ips {
		tx.Exec(`INSERT INTO banned_ips(ip, friend_code, created_at) VALUES(?, ?, ?)
			ON CONFLICT(ip, friend_code) DO NOTHING`, ip, friendCode, ts)
	}
	if err := tx.Commit(); err != nil {
		return nil, false
	}
	return ips, true
}

func (p *playerDB) listProposals() ([]BanProposal, []BanVote) {
	proposals := []BanProposal{}
	votes := []BanVote{}
	if p == nil {
		return proposals, votes
	}
	p.mu.Lock()
	defer p.mu.Unlock()
	rows, err := p.db.Query(`SELECT friend_code, reason, evidence, proposer, created_at, expires_at, sig
		FROM ban_proposals ORDER BY created_at DESC LIMIT 500`)
	pm := map[string]int{}
	if err == nil {
		for rows.Next() {
			var pr BanProposal
			if rows.Scan(&pr.FriendCode, &pr.Reason, &pr.Evidence, &pr.Proposer, &pr.CreatedAt, &pr.ExpiresAt, &pr.Sig) == nil {
				pr.Code = encodeFriendCode4x4(pr.FriendCode)
				pm[pr.FriendCode] = len(proposals)
				proposals = append(proposals, pr)
			}
		}
		rows.Close()
	}
	vr, err := p.db.Query(`SELECT v.friend_code, v.voter, v.approve, v.voted_at, v.sig,
		CASE WHEN g.friend_code IS NULL THEN 0 ELSE 1 END
		FROM ban_votes v LEFT JOIN global_bans g ON g.friend_code = v.friend_code ORDER BY v.voted_at`)
	if err == nil {
		for vr.Next() {
			var v BanVote
			var ap, active int
			if vr.Scan(&v.FriendCode, &v.Voter, &ap, &v.VotedAt, &v.Sig, &active) == nil {
				v.Approve = ap != 0
				votes = append(votes, v)
				if i, ok := pm[v.FriendCode]; ok {
					proposals[i].Votes = append(proposals[i].Votes, v)
					proposals[i].Active = active != 0
				}
			}
		}
		vr.Close()
	}
	for i := range proposals {
		// active flag from global_bans even when there are no votes loaded
		var n int
		p.db.QueryRow(`SELECT COUNT(*) FROM global_bans WHERE friend_code = ?`, proposals[i].FriendCode).Scan(&n)
		proposals[i].Active = proposals[i].Active || n > 0
	}
	return proposals, votes
}
