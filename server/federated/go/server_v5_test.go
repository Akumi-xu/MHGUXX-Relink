// SPDX-License-Identifier: MulanPSL-2.0
// Federation code Copyright (c) 2026 MEKCCK / MHRelink; based on the original hub server, Copyright (c) 2026 Rokk; its MIT notice is in the repository's THIRD_PARTY_NOTICES.

package main

import (
	"bytes"
	"encoding/binary"
	"net"
	"testing"
	"time"
)

func readHubs5(t *testing.T, c net.Conn) (uint64, []byte, []byte) {
	t.Helper()
	typ, p, err := readFrame(c, 1<<20)
	if err != nil {
		t.Fatal(err)
	}
	if typ != tHubs5 {
		t.Fatalf("frame %d, want HUBS5 (%d)", typ, tHubs5)
	}
	n := int(binary.LittleEndian.Uint32(p))
	if n != 1 {
		t.Fatalf("HUBS5 count %d", n)
	}
	at := 4
	id := binary.LittleEndian.Uint64(p[at:])
	at += 8 + 2 + codeLen
	info := p[at : at+netInfoSize]
	at += netInfoSize
	mn := int(binary.LittleEndian.Uint16(p[at:]))
	at += 2
	if at+mn != len(p) {
		t.Fatalf("HUBS5 mods length %d in %d bytes", mn, len(p))
	}
	return id, info, p[at : at+mn]
}

func TestProtocol5Mods(t *testing.T) {
	s := start(t, nil)
	c := dial(t, s)
	info := infoWith(1)
	code := []byte("ABCD5555")
	mods := []byte{0xde, 0xad, 0xbe, 0xef}
	body := append(append([]byte{}, info...), code...)
	body = append(body, byte(len(mods)), 0)
	body = append(body, mods...)
	send(t, c, tHost, header4(5, [16]byte{}), body)
	p := expect(t, c, tHosted)
	if len(p) != 9 || p[8] != hostedMods {
		t.Fatalf("HOSTED to a protocol 5 host: %x (want flags byte %d)", p, hostedMods)
	}
	id := binary.LittleEndian.Uint64(p)

	lc := dial(t, s)
	send(t, lc, tList, header4(5, [16]byte{}))
	gotID, gotInfo, gotMods := readHubs5(t, lc)
	if gotID != id || !bytes.Equal(gotInfo, info) || !bytes.Equal(gotMods, mods) {
		t.Fatalf("HUBS5 entry: id %x info %v mods %x", gotID, gotInfo, gotMods)
	}

	// A protocol 4 game gets HUBS4 without the list.
	c4 := dial(t, s)
	send(t, c4, tList, header4(4, [16]byte{}))
	if l := readHubs4(t, c4); len(l) != 1 || !bytes.Equal(l[0].info, info) {
		t.Fatalf("protocol 4 list: %+v", l)
	}

	// MODS replaces the list.
	newMods := []byte{0x01, 0x02}
	send(t, c, tMods, []byte{byte(len(newMods)), 0}, newMods)
	time.Sleep(50 * time.Millisecond)
	lc2 := dial(t, s)
	send(t, lc2, tList, header4(5, [16]byte{}))
	_, _, gotMods = readHubs5(t, lc2)
	if !bytes.Equal(gotMods, newMods) {
		t.Fatalf("after MODS: %x, want %x", gotMods, newMods)
	}
}
