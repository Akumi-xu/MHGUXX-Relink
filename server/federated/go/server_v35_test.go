// SPDX-License-Identifier: MulanPSL-2.0
// Federation code Copyright (c) 2026 MEKCCK / MHRelink; based on the original hub server, Copyright (c) 2026 Rokk; its MIT notice is in the repository's THIRD_PARTY_NOTICES.

package main

import (
	"bytes"
	"encoding/binary"
	"encoding/hex"
	"net"
	"path/filepath"
	"testing"
	"time"
)

func testModList(names ...string) []byte {
	b := []byte{1, 0}
	for _, v := range []uint16{uint16(len(names)), uint16(len(names)), 0, 0} {
		b = binary.LittleEndian.AppendUint16(b, v)
	}
	for _, name := range names {
		b = append(b, byte(len(name)))
		b = append(b, name...)
	}
	return b
}

func fedModsField(m []byte) []byte {
	return append(binary.LittleEndian.AppendUint16(nil, uint16(len(m))), m...)
}

func hostFedModList(t *testing.T, ts *fedTestServer, info []byte, mods []byte) (*net.TCPConn, uint64) {
	t.Helper()
	c := dialFed(t, ts.addr)
	body := append([]byte{}, info...)
	body = append(body, make([]byte, codeLen)...)
	body = append(body, fedModsField(mods)...)
	if err := writeFrame(c, frame(tHost, fedHeader(protoMods, 0), body)); err != nil {
		t.Fatal(err)
	}
	typ, p := readFedFrame(t, c)
	if typ != tHosted || len(p) < 8 {
		t.Fatalf("HOST with mod list answer type %d (%x)", typ, p)
	}
	return c, binary.LittleEndian.Uint64(p)
}

func TestFederationBlockedModHost(t *testing.T) {
	b := startFedTest(t, func(c *Config) { c.FederationAllow = []string{"*"} })
	for _, name := range []string{"0-mhgu-sdk", "1-frontier-weapons", "magnet-spike", "equipment-newtype",
		"mod-depends-on-mhgu-sdk"} {
		c := dialFed(t, b.addr)
		body := append(append([]byte{}, fedInfo(1, 7)...), make([]byte, codeLen)...)
		body = append(body, fedModsField(testModList(name))...)
		if err := writeFrame(c, frame(tHost, fedHeader(protoMods, 0), body)); err != nil {
			t.Fatal(err)
		}
		typ, p := readFedFrame(t, c)
		if typ != tError || len(p) < 4 || binary.LittleEndian.Uint32(p) != errModBlocked {
			t.Fatalf("%q: answer type %d payload %x, want errModBlocked", name, typ, p)
		}
		c.Close()
	}
	if hubs := listFedHubs(t, b, 0); len(hubs) != 0 {
		t.Fatalf("blocked hosts are listed: %+v", hubs)
	}
	// Removing the mod lets the same server accept the next HOST.
	host, id := hostFedModList(t, b, fedInfo(1, 7), testModList("HD Textures", "Another Mod"))
	defer host.Close()
	if hubs := listFedHubs(t, b, 0); len(hubs) != 1 || hubs[0].id != id {
		t.Fatalf("clean host list: %+v", hubs)
	}
	// Enabling a blocked mod while hosting ends the listing and sends the error.
	if err := writeFrame(host, frame(tMods, fedModsField(testModList("mhgu-sdk")))); err != nil {
		t.Fatal(err)
	}
	typ, p := readFedFrame(t, host)
	if typ != tError || len(p) < 4 || binary.LittleEndian.Uint32(p) != errModBlocked {
		t.Fatalf("MODS answer type %d payload %x, want errModBlocked", typ, p)
	}
	time.Sleep(50 * time.Millisecond)
	if hubs := listFedHubs(t, b, 0); len(hubs) != 0 {
		t.Fatalf("hub stays listed after blocked MODS: %+v", hubs)
	}
}

func TestFederationDropsBlockedRemoteHub(t *testing.T) {
	b := startFedTest(t, func(c *Config) { c.FederationAllow = []string{"*"} })
	a := startFedTest(t, func(c *Config) { c.Federate = []Peer{fedPeer(b, "B")} })
	put := func(id uint64, session byte, mods []byte) {
		var info [netInfoSize]byte
		copy(info[:], fedInfo(1, session))
		b.s.mu.Lock()
		b.s.hubs[id] = &hub{id: id, proto: protoMods, mods: mods, info: info, created: time.Now(),
			out: make(chan []byte, 1), done: make(chan struct{})}
		b.s.mu.Unlock()
	}
	put(0x1001, 21, testModList("0-mhgu-sdk"))
	put(0x1002, 22, testModList("HD Textures"))
	list := dialFed(t, a.addr)
	defer list.Close()
	if err := writeFrame(list, frame(tList, fedHeader(protoMods, 0))); err != nil {
		t.Fatal(err)
	}
	typ, p := readFedFrame(t, list)
	if typ != tHubs4 && typ != tHubs5 {
		t.Fatalf("list answer type %d", typ)
	}
	if n := binary.LittleEndian.Uint32(p); n != 1 {
		t.Fatalf("A listed %d remote hubs, want only the clean one", n)
	}
}

func TestFederationV35HubMods(t *testing.T) {
	mods := []byte{0xde, 0xad, 0xbe, 0xef}
	b := startFedTest(t, func(c *Config) { c.FederationAllow = []string{"*"} })
	a := startFedTest(t, func(c *Config) { c.Federate = []Peer{fedPeer(b, "B")} })

	host := dialFed(t, b.addr)
	defer host.Close()
	body := fedInfo(1, 21)
	body = append(body, make([]byte, codeLen)...)
	body = append(body, byte(len(mods)), byte(len(mods)>>8))
	body = append(body, mods...)
	if err := writeFrame(host, frame(tHost, fedHeader(protoMods, 0), body)); err != nil {
		t.Fatal(err)
	}
	typ, p := readFedFrame(t, host)
	if typ != tHosted || len(p) < 8 {
		t.Fatalf("host answer type %d", typ)
	}
	if len(p) < 9 || p[8] != hostedMods {
		t.Fatalf("protocol 5 HOSTED lacks the mod flag: %x", p)
	}
	hubID := binary.LittleEndian.Uint64(p)

	list := dialFed(t, a.addr)
	defer list.Close()
	if err := writeFrame(list, frame(tList, fedHeader(protoMods, 0))); err != nil {
		t.Fatal(err)
	}
	typ, p = readFedFrame(t, list)
	if typ != tHubs5 || len(p) < 4 {
		t.Fatalf("protocol 5 list answer type %d", typ)
	}
	if n := binary.LittleEndian.Uint32(p); n != 1 {
		t.Fatalf("list has %d hubs, want 1", n)
	}
	alias := binary.LittleEndian.Uint64(p[4:])
	if alias == hubID {
		t.Fatal("remote hub was listed under its origin id")
	}
	at := 4 + 8 + 2 + codeLen + netInfoSize
	if len(p) < at+2 {
		t.Fatalf("short HUBS5 entry: %d bytes", len(p))
	}
	n := int(binary.LittleEndian.Uint16(p[at:]))
	if len(p) < at+2+n || !bytes.Equal(p[at+2:at+2+n], mods) {
		t.Fatalf("mod list %x at %d in %d bytes", p[at:], at, len(p))
	}
}

func TestFederationV35JoinRejectsBannedFriend(t *testing.T) {
	id := idOf(0x44)
	dbPath := filepath.Join(t.TempDir(), "players.db")
	db, err := openPlayerDB(dbPath)
	if err != nil {
		t.Fatal(err)
	}
	db.record(id, "Cheater", "9.9.9.9", time.Now())
	if _, err := db.banFriend(hex.EncodeToString(id[:]), "test", time.Now()); err != nil {
		t.Fatal(err)
	}
	db.close()

	b := startFedTest(t, func(c *Config) {
		c.FederationAllow = []string{"*"}
		c.PlayerDB = dbPath
	})
	a := startFedTest(t, func(c *Config) { c.Federate = []Peer{fedPeer(b, "B")} })
	host, _ := hostFedHub(t, b, 0, 7)
	defer host.Close()

	hubs := listFedHubs(t, a, 0)
	if len(hubs) != 1 {
		t.Fatalf("A sees %d hubs, want 1", len(hubs))
	}
	askPresence(t, a.s, presenceBody(0x44, 0, ""))

	j := dialFed(t, a.addr)
	defer j.Close()
	var join [8]byte
	binary.LittleEndian.PutUint64(join[:], hubs[0].id)
	if err := writeFrame(j, frame(tJoin, fedHeader(4, 0), join[:])); err != nil {
		t.Fatal(err)
	}
	typ, p := readFedFrame(t, j)
	if typ != tError || len(p) < 4 || binary.LittleEndian.Uint32(p) != errBusy {
		t.Fatalf("banned friend join answer type %d payload %x", typ, p)
	}
}

func TestFederationV35DataSync(t *testing.T) {
	b := startFedTest(t, func(c *Config) {
		c.FederationAllow = []string{"*"}
		c.PlayerDB = filepath.Join(t.TempDir(), "b.db")
	})
	a := startFedTest(t, func(c *Config) {
		c.PlayerDB = filepath.Join(t.TempDir(), "a.db")
		c.Federate = []Peer{fedPeer(b, "B")}
	})
	b.s.pdb.record(idOf(0x11), "RemoteHunter", "10.0.0.1", time.Now())
	a.s.syncFromPeer(0)
	rows, err := a.s.pdb.search("RemoteHunter", 10)
	if err != nil {
		t.Fatal(err)
	}
	if len(rows) != 1 || rows[0].IP != "10.0.0.1" {
		t.Fatalf("synced rows: %+v", rows)
	}
}

func TestFederationV35BanVote(t *testing.T) {
	id := idOf(0x77)
	fc := hex.EncodeToString(id[:])
	b := startFedTest(t, func(c *Config) {
		c.FederationAllow = []string{"*"}
		c.PlayerDB = filepath.Join(t.TempDir(), "b.db")
	})
	a := startFedTest(t, func(c *Config) {
		c.FederationAllow = []string{"*"}
		c.PlayerDB = filepath.Join(t.TempDir(), "a.db")
		c.Federate = []Peer{fedPeer(b, "B")}
	})
	b.s.addPeer(fedPeer(a, "A"))

	if _, err := a.s.createProposal(fc, "cheat", "evidence"); err != nil {
		t.Fatal(err)
	}
	deadline := time.Now().Add(4 * time.Second)
	voted := false
	for time.Now().Before(deadline) {
		if _, err := b.s.addVote(fc, true); err == nil {
			voted = true
			break
		}
		time.Sleep(50 * time.Millisecond)
	}
	if !voted {
		t.Fatal("B never accepted its vote on A's proposal")
	}
	deadline = time.Now().Add(4 * time.Second)
	for time.Now().Before(deadline) {
		if a.s.isFriendBanned(id) && b.s.isFriendBanned(id) {
			return
		}
		time.Sleep(50 * time.Millisecond)
	}
	t.Fatal("the two signed approvals did not activate the ban on both nodes")
}
