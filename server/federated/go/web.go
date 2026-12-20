// SPDX-License-Identifier: MulanPSL-2.0
// Federation code Copyright (c) 2026 MEKCCK / MHRelink; based on the original hub server, Copyright (c) 2026 Rokk; its MIT notice is in the repository's THIRD_PARTY_NOTICES.

// Web UI: /.well-known/mhgu-federation, a small hub status API, and a minimal admin page.
package main

import (
	"encoding/hex"
	"encoding/json"
	"fmt"
	"log"
	"net"
	"net/http"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"time"
)

func (s *Server) note(line string) {
	s.logMu.Lock()
	s.logLines = append(s.logLines, time.Now().Format("15:04:05")+" "+line)
	if len(s.logLines) > 300 {
		s.logLines = s.logLines[len(s.logLines)-300:]
	}
	s.logMu.Unlock()
}

func (s *Server) noteLines(n int) []string {
	s.logMu.Lock()
	defer s.logMu.Unlock()
	if n > len(s.logLines) {
		n = len(s.logLines)
	}
	out := make([]string, n)
	copy(out, s.logLines[len(s.logLines)-n:])
	return out
}

func (s *Server) serveWeb() {
	ln, err := net.Listen("tcp", s.cfg.Web)
	if err != nil {
		log.Printf("web: %v", err)
		return
	}
	s.webLn = ln
	mux := http.NewServeMux()
	mux.HandleFunc("/.well-known/mhgu-federation", func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "application/json; charset=utf-8")
		w.Header().Set("Cache-Control", "no-store")
		fmt.Fprint(w, s.wellKnown())
	})
	mux.HandleFunc("/api/hubs", func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "application/json; charset=utf-8")
		w.Header().Set("Cache-Control", "no-store")
		fmt.Fprint(w, s.apiJSON())
	})
	mux.HandleFunc("/admin", func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Query().Get("token") != s.webToken() {
			http.Error(w, "admin token required", http.StatusUnauthorized)
			return
		}
		if r.Method == http.MethodPost && r.URL.Path == "/admin/approve" {
			id := r.FormValue("id")
			if err := s.approveCandidate(id); err != nil {
				fmt.Fprintf(w, "approve: %v\n", err)
				return
			}
			fmt.Fprintf(w, "approved %s (the peer must approve this server too)\n", id)
			return
		}
		fmt.Fprint(w, s.adminPage())
	})
	adminBan := func(w http.ResponseWriter, r *http.Request, unban bool) {
		if r.URL.Query().Get("token") != s.webToken() {
			http.Error(w, "admin token required", http.StatusUnauthorized)
			return
		}
		if r.Method != http.MethodPost {
			http.Error(w, "POST only", http.StatusMethodNotAllowed)
			return
		}
		fc := strings.ToLower(strings.TrimSpace(r.FormValue("friend_code")))
		if len(fc) == 0 {
			fc = strings.ToLower(strings.TrimSpace(r.URL.Query().Get("friend_code")))
		}
		raw, err := hex.DecodeString(fc)
		if err != nil || len(raw) != friendLen || s.pdb == nil {
			http.Error(w, "bad friend_code (want 20 hex chars)", http.StatusBadRequest)
			return
		}
		w.Header().Set("Content-Type", "application/json; charset=utf-8")
		w.Header().Set("Cache-Control", "no-store")
		if unban {
			if err := s.pdb.unbanFriend(fc); err != nil {
				http.Error(w, err.Error(), http.StatusInternalServerError)
				return
			}
			freshBan := s.pdb.bannedIPs()
			s.mu.Lock()
			delete(s.bannedFriends, fc)
			s.banned = freshBan
			s.mu.Unlock()
			w.Write([]byte(`{"ok":true,"unbanned":"` + fc + `"}`))
			return
		}
		reason := strings.TrimSpace(r.FormValue("reason"))
		ips, err := s.pdb.banFriend(fc, reason, time.Now())
		if err != nil {
			http.Error(w, err.Error(), http.StatusInternalServerError)
			return
		}
		s.mu.Lock()
		s.bannedFriends[fc] = true
		for _, ip := range ips {
			s.banned[ip] = true
		}
		s.mu.Unlock()
		b, _ := json.Marshal(map[string]any{"ok": true, "friend_code": fc, "banned_ips": ips, "count": len(ips)})
		w.Write(b)
	}
	mux.HandleFunc("/admin/unbanip", func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Query().Get("token") != s.webToken() {
			http.Error(w, "admin token required", http.StatusUnauthorized)
			return
		}
		if r.Method != http.MethodPost {
			http.Error(w, "POST only", http.StatusMethodNotAllowed)
			return
		}
		ip := strings.TrimSpace(r.FormValue("ip"))
		if ip == "" {
			ip = strings.TrimSpace(r.URL.Query().Get("ip"))
		}
		if net.ParseIP(ip) == nil {
			http.Error(w, "bad ip", http.StatusBadRequest)
			return
		}
		fcs, err := s.pdb.unbanIP(ip)
		if err != nil {
			http.Error(w, err.Error(), http.StatusInternalServerError)
			return
		}
		s.mu.Lock()
		delete(s.banned, ip)
		s.mu.Unlock()
		w.Header().Set("Content-Type", "application/json; charset=utf-8")
		w.Header().Set("Cache-Control", "no-store")
		b, _ := json.Marshal(map[string]any{"ok": true, "ip": ip, "friend_codes": fcs})
		w.Write(b)
	})
	mux.HandleFunc("/admin/unbanips", func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Query().Get("token") != s.webToken() {
			http.Error(w, "admin token required", http.StatusUnauthorized)
			return
		}
		if r.Method != http.MethodPost {
			http.Error(w, "POST only", http.StatusMethodNotAllowed)
			return
		}
		fc := strings.ToLower(strings.TrimSpace(r.FormValue("friend_code")))
		raw, err := hex.DecodeString(fc)
		if err != nil || len(raw) != friendLen || s.pdb == nil {
			http.Error(w, "bad friend_code (want 20 hex chars)", http.StatusBadRequest)
			return
		}
		ips, err := s.pdb.unbanIPsForFriend(fc)
		if err != nil {
			http.Error(w, err.Error(), http.StatusInternalServerError)
			return
		}
		freshBan := s.pdb.bannedIPs()
		s.mu.Lock()
		s.banned = freshBan
		s.mu.Unlock()
		w.Header().Set("Content-Type", "application/json; charset=utf-8")
		w.Header().Set("Cache-Control", "no-store")
		b, _ := json.Marshal(map[string]any{"ok": true, "friend_code": fc, "unbanned_ips": ips, "count": len(ips)})
		w.Write(b)
	})
	mux.HandleFunc("/admin/ban", func(w http.ResponseWriter, r *http.Request) { adminBan(w, r, false) })
	mux.HandleFunc("/admin/unban", func(w http.ResponseWriter, r *http.Request) { adminBan(w, r, true) })
	mux.HandleFunc("/admin/bans", func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Query().Get("token") != s.webToken() {
			http.Error(w, "admin token required", http.StatusUnauthorized)
			return
		}
		w.Header().Set("Content-Type", "application/json; charset=utf-8")
		w.Header().Set("Cache-Control", "no-store")
		friends, ips := s.pdb.banList()
		b, _ := json.Marshal(map[string]any{"friends": friends, "ips": ips})
		w.Write(b)
	})
	mux.HandleFunc("/admin/propose", func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Query().Get("token") != s.webToken() {
			http.Error(w, "admin token required", http.StatusUnauthorized)
			return
		}
		if r.Method != http.MethodPost {
			http.Error(w, "POST only", http.StatusMethodNotAllowed)
			return
		}
		fc := r.FormValue("friend_code")
		reason := strings.TrimSpace(r.FormValue("reason"))
		evidence := strings.TrimSpace(r.FormValue("evidence"))
		pr, err := s.createProposal(fc, reason, evidence)
		if err != nil {
			http.Error(w, err.Error(), http.StatusBadRequest)
			return
		}
		w.Header().Set("Content-Type", "application/json; charset=utf-8")
		b, _ := json.Marshal(map[string]any{"ok": true, "proposal": pr})
		w.Write(b)
	})
	mux.HandleFunc("/admin/vote", func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Query().Get("token") != s.webToken() {
			http.Error(w, "admin token required", http.StatusUnauthorized)
			return
		}
		if r.Method != http.MethodPost {
			http.Error(w, "POST only", http.StatusMethodNotAllowed)
			return
		}
		fc := r.FormValue("friend_code")
		approve := r.FormValue("approve") != "0" && r.FormValue("approve") != "false"
		v, err := s.addVote(fc, approve)
		if err != nil {
			http.Error(w, err.Error(), http.StatusBadRequest)
			return
		}
		w.Header().Set("Content-Type", "application/json; charset=utf-8")
		b, _ := json.Marshal(map[string]any{"ok": true, "vote": v})
		w.Write(b)
	})
	mux.HandleFunc("/admin/proposals", func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Query().Get("token") != s.webToken() {
			http.Error(w, "admin token required", http.StatusUnauthorized)
			return
		}
		w.Header().Set("Content-Type", "application/json; charset=utf-8")
		w.Header().Set("Cache-Control", "no-store")
		proposals, votes := s.pdb.listProposals()
		b, _ := json.Marshal(map[string]any{"threshold": s.threshold(), "proposals": proposals, "votes": votes})
		w.Write(b)
	})
	mux.HandleFunc("/admin/players", func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Query().Get("token") != s.webToken() {
			http.Error(w, "admin token required", http.StatusUnauthorized)
			return
		}
		limit := 200
		if v, err := strconv.Atoi(r.URL.Query().Get("limit")); err == nil && v > 0 {
			limit = v
		}
		recs, err := s.pdb.search(r.URL.Query().Get("q"), limit)
		if err != nil {
			http.Error(w, "players: "+err.Error(), http.StatusInternalServerError)
			return
		}
		w.Header().Set("Content-Type", "application/json; charset=utf-8")
		w.Header().Set("Cache-Control", "no-store")
		b, _ := json.Marshal(map[string]any{"enabled": s.pdb != nil, "players": recs})
		w.Write(b)
	})
	mux.HandleFunc("/admin/log", func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Query().Get("token") != s.webToken() {
			http.Error(w, "admin token required", http.StatusUnauthorized)
			return
		}
		for _, line := range s.noteLines(300) {
			fmt.Fprintln(w, line)
		}
	})
	mux.HandleFunc("/", func(w http.ResponseWriter, r *http.Request) {
		if s.cfg.WebDir != "" {
			name := r.URL.Path
			if name == "/" {
				name = "/index.html"
			}
			if !strings.Contains(name, "..") {
				b, err := os.ReadFile(filepath.Join(s.cfg.WebDir, filepath.Clean("/"+name)))
				if err == nil {
					http.ServeContent(w, r, name, time.Time{}, strings.NewReader(string(b)))
					return
				}
			}
		}
		w.Header().Set("Content-Type", "text/html; charset=utf-8")
		fmt.Fprintf(w, "<!doctype html><meta charset=utf-8><title>mhgu-hub</title>"+
			"<h1>MHGU hub server</h1><p>%d hub(s), %d connection(s).</p>"+
			"<p><a href=\"/api/hubs\">JSON</a> · <a href=\"/admin\">admin</a> · "+
			"<a href=\"/.well-known/mhgu-federation\">well-known</a></p>", s.hubCount(), s.connCount())
	})
	srv := &http.Server{Handler: mux, ReadHeaderTimeout: 5 * time.Second}
	if err := srv.Serve(ln); err != nil && err != http.ErrServerClosed {
		log.Printf("web: %v", err)
	}
}

func (s *Server) webToken() string {
	if s.cfg.WebToken != "" {
		return s.cfg.WebToken
	}
	return "change-me"
}

func (s *Server) hubCount() int {
	s.mu.Lock()
	defer s.mu.Unlock()
	return len(s.hubs)
}

func (s *Server) connCount() int {
	s.mu.Lock()
	defer s.mu.Unlock()
	return s.conns
}

type hubJSON struct {
	ID           string `json:"id"`
	Players      int    `json:"players"`
	Link         uint16 `json:"link"`
	Age          uint64 `json:"age"`
	Room         string `json:"room"`
	Count        int    `json:"count"`
	Max          int    `json:"max"`
	Passcode     *int   `json:"passcode"`
	HunterSearch bool   `json:"hunter_search"`
}

type apiDoc struct {
	Uptime            uint64          `json:"uptime"`
	Conns             int             `json:"conns"`
	Players           int             `json:"players"`
	Hubs              []hubJSON       `json:"hubs"`
	Peers             []peerView      `json:"peers"`
	Candidates        []candidateView `json:"candidates"`
	FederatedJoins    uint64          `json:"federated_joins"`
	FederatedBytes    uint64          `json:"federated_bytes"`
	FederatedPresence int             `json:"federated_presence"`
	FederationVersion int             `json:"federation_version"`
	FederationMin     int             `json:"federation_min_version"`
	ControlEndpoint   string          `json:"control_endpoint"`
}

func (s *Server) apiJSON() string {
	now := time.Now()
	s.mu.Lock()
	var hubs []hubJSON
	players := 0
	for _, h := range s.hubs {
		n := 1
		for _, p := range s.pairs {
			if p.hubID == h.id {
				n++
			}
		}
		players += n
		room := "public"
		if h.room != [16]byte{} {
			if h.room == phoneRoom {
				room = "phone"
			} else {
				room = "key"
			}
		}
		hj := hubJSON{ID: fmt.Sprintf("%016x", h.id), Players: n, Link: h.proto,
			Age: uint64(now.Sub(h.created).Seconds()), Room: room,
			Count: int(h.info[niNodeCount]), Max: int(h.info[niNodeMax]),
			HunterSearch: huntSearch(h.info[:])}
		if passcoded(h.info[:]) {
			p := int(h.info[niAdv+advPasscode]) | int(h.info[niAdv+advPasscode+1])<<8
			hj.Passcode = &p
		}
		hubs = append(hubs, hj)
	}
	conns := s.conns
	joins := s.fed.joins
	bytes := s.fed.bytes.Load()
	presence := len(s.fed.remotePresence)
	s.mu.Unlock()
	version, minVersion := s.versionSummary()
	doc := apiDoc{Uptime: uint64(now.Sub(s.startedAt).Seconds()), Conns: conns, Players: players,
		Hubs: hubs, Peers: s.peerViews(), Candidates: s.candidateViews(),
		FederatedJoins: joins, FederatedBytes: bytes, FederatedPresence: presence,
		FederationVersion: version, FederationMin: minVersion, ControlEndpoint: s.advertisedControlEndpoint()}
	b, _ := json.Marshal(doc)
	return string(b)
}

func (s *Server) adminPage() string {
	var b strings.Builder
	b.WriteString("<!doctype html><meta charset=utf-8><title>mhgu-hub admin</title><h1>mhgu-hub</h1>")
	b.WriteString("<p>identity <code>" + s.identity.ID + "</code></p>")
	b.WriteString(fmt.Sprintf("<p>MHGF v%d (min version %d), control %s</p>",
		s.fedVersionMax(), s.cfg.FederationMinVersion, html(s.controlLogLine())))
	b.WriteString("<h2>Federation peers</h2><table border=1 cellpadding=4><tr><th>name</th><th>address</th><th>control</th><th>version</th><th>online</th><th>rtt</th><th>hubs</th><th>error</th></tr>")
	for _, p := range s.peerViews() {
		v := fmt.Sprintf("v%d", p.Version)
		if p.Version == 0 {
			v = "-"
		}
		if p.Degraded {
			v += " (degraded)"
		}
		b.WriteString(fmt.Sprintf("<tr><td>%s</td><td>%s</td><td>%s</td><td>%s</td><td>%v</td><td>%d ms</td><td>%d</td><td>%s</td></tr>",
			html(p.Name), html(p.Addr), html(p.Control), v, p.Online, p.RTTMS, p.Hubs, html(p.Error)))
	}
	b.WriteString("</table><h2>Discovered peers (LAN)</h2><table border=1 cellpadding=4><tr><th>id</th><th>name</th><th>address</th><th>age</th><th>approved</th><th></th></tr>")
	for _, c := range s.candidateViews() {
		b.WriteString(fmt.Sprintf("<tr><td><code>%s</code></td><td>%s</td><td>%s</td><td>%ds</td><td>%v</td><td>",
			html(c.ID), html(c.Name), html(c.Addr), c.Age, c.Configured))
		if !c.Configured {
			b.WriteString(fmt.Sprintf("<form method=post action=\"/admin/approve?token=%s\"><input type=hidden name=id value=\"%s\"><button>Approve</button></form>",
				html(s.webToken()), html(c.ID)))
		}
		b.WriteString("</td></tr>")
	}
	b.WriteString("</table><p><a href=\"/api/hubs\">/api/hubs</a> · <a href=\"/admin/log?token=" + html(s.webToken()) + "\">log</a> · <a href=\"/admin/players?token=" + html(s.webToken()) + "\">players</a> · <a href=\"/admin/bans?token=" + html(s.webToken()) + "\">bans</a> · <a href=\"/admin/proposals?token=" + html(s.webToken()) + "\">proposals</a></p>")
	return b.String()
}

func html(s string) string {
	r := strings.NewReplacer("&", "&amp;", "<", "&lt;", ">", "&gt;", "\"", "&quot;")
	return r.Replace(s)
}
