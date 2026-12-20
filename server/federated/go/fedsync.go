// SPDX-License-Identifier: MulanPSL-2.0
// Federation code Copyright (c) 2026 MEKCCK / MHRelink; based on the original hub server, Copyright (c) 2026 Rokk; its MIT notice is in the repository's THIRD_PARTY_NOTICES.

// MHGF v3.5 federation data sync: merged player observations (full snapshot pull every
// minute) and signed global-ban proposals/votes (2-of-N approval, no unilateral global bans).
package main

import (
	"crypto/ed25519"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"net"
	"strings"
	"time"
)

const (
	tFedSyncReq     = 66
	tFedSyncData    = 67
	tFedBanPush     = 68
	syncMaxFrame    = 8 << 20
	proposalTTL     = 72 * time.Hour
	proposalRateDay = 20
)

type syncPayload struct {
	ServerID  string        `json:"server_id,omitempty"`
	Players   []SyncPlayer  `json:"players,omitempty"`
	Names     []SyncName    `json:"names,omitempty"`
	Proposals []BanProposal `json:"proposals,omitempty"`
	Votes     []BanVote     `json:"votes,omitempty"`
}

func (s *Server) threshold() int {
	if s.cfg.BanThreshold <= 0 {
		return 2
	}
	return s.cfg.BanThreshold
}

func proposalMsg(pr BanProposal) []byte {
	rh := sha256.Sum256([]byte(pr.Reason))
	eh := sha256.Sum256([]byte(pr.Evidence))
	return []byte(fmt.Sprintf("MHGU ban proposal v1|%s|%s|%x|%x|%d|%d",
		pr.FriendCode, pr.Proposer, rh[:], eh[:], pr.CreatedAt, pr.ExpiresAt))
}

func voteMsg(v BanVote) []byte {
	ap := "0"
	if v.Approve {
		ap = "1"
	}
	return []byte(fmt.Sprintf("MHGU ban vote v1|%s|%s|%s|%d", v.FriendCode, v.Voter, ap, v.VotedAt))
}

func (s *Server) peerPubKey(id string) (ed25519.PublicKey, bool) {
	if id == s.identity.ID {
		pub := make(ed25519.PublicKey, ed25519.PublicKeySize)
		copy(pub, s.identity.Public[:])
		return pub, true
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	for _, p := range s.fed.peers {
		if p.cfg.Key == id && p.havePub {
			pub := make(ed25519.PublicKey, ed25519.PublicKeySize)
			copy(pub, p.public[:])
			return pub, true
		}
	}
	if c := s.fed.candidates[id]; c != nil && c.public != ([32]byte{}) {
		pub := make(ed25519.PublicKey, ed25519.PublicKeySize)
		copy(pub, c.public[:])
		return pub, true
	}
	return nil, false
}

func (s *Server) verifyProposalSig(pr BanProposal) bool {
	pub, ok := s.peerPubKey(pr.Proposer)
	if !ok {
		return false
	}
	sig, err := hex.DecodeString(pr.Sig)
	if err != nil || len(sig) != ed25519.SignatureSize {
		return false
	}
	return ed25519.Verify(pub, proposalMsg(pr), sig)
}

func (s *Server) verifyVoteSig(v BanVote) bool {
	pub, ok := s.peerPubKey(v.Voter)
	if !ok {
		return false
	}
	sig, err := hex.DecodeString(v.Sig)
	if err != nil || len(sig) != ed25519.SignatureSize {
		return false
	}
	return ed25519.Verify(pub, voteMsg(v), sig)
}

func validFriendHex(fc string) bool {
	b, err := hex.DecodeString(fc)
	return err == nil && len(b) == friendLen
}

// applyBanData verifies and stores proposals/votes from a peer, then activates any that
// reached the approval threshold.
func (s *Server) applyBanData(proposals []BanProposal, votes []BanVote) {
	if s.pdb == nil {
		return
	}
	touched := map[string]bool{}
	for _, pr := range proposals {
		fc := strings.ToLower(pr.FriendCode)
		if !validFriendHex(fc) || pr.Proposer == "" || !s.verifyProposalSig(pr) {
			continue
		}
		pr.FriendCode = fc
		s.pdb.saveProposal(pr)
		touched[fc] = true
	}
	for _, v := range votes {
		fc := strings.ToLower(v.FriendCode)
		if !validFriendHex(fc) || v.Voter == "" || !s.verifyVoteSig(v) {
			continue
		}
		v.FriendCode = fc
		s.pdb.saveVote(v)
		touched[fc] = true
	}
	for fc := range touched {
		s.tryActivateGlobalBan(fc)
	}
}

func (s *Server) tryActivateGlobalBan(fc string) {
	if s.pdb == nil {
		return
	}
	approvals := s.pdb.approvals(fc)
	if len(approvals) < s.threshold() {
		return
	}
	// proposal must exist and not be expired
	proposals, _ := s.pdb.listProposals()
	var reason string
	found := false
	for _, pr := range proposals {
		if pr.FriendCode == fc {
			reason = pr.Reason
			if pr.ExpiresAt > 0 && time.Now().Unix() > pr.ExpiresAt {
				return
			}
			found = true
			break
		}
	}
	if !found {
		return
	}
	ips, fresh := s.pdb.activateGlobalBan(fc, reason, time.Now())
	if !fresh {
		return
	}
	s.mu.Lock()
	s.bannedFriends[fc] = true
	for _, ip := range ips {
		s.banned[ip] = true
	}
	s.mu.Unlock()
	s.note("federation: global ban activated for " + fc + " (" + strings.Join(approvals, ", ") + ")")
}

func (s *Server) activateGlobalBanNow(fc, reason string) {
	ips, fresh := s.pdb.activateGlobalBan(fc, reason, time.Now())
	if fresh {
		s.mu.Lock()
		s.bannedFriends[fc] = true
		for _, ip := range ips {
			s.banned[ip] = true
		}
		s.mu.Unlock()
	}
}

// createProposal is called by the local admin API: creates the signed proposal and counts
// the proposer's own approval vote (still needs one more node for the default 2-of-N).
func (s *Server) createProposal(fc, reason, evidence string) (BanProposal, error) {
	fc = strings.ToLower(strings.TrimSpace(fc))
	if !validFriendHex(fc) {
		return BanProposal{}, errors.New("bad friend_code")
	}
	if s.pdb == nil {
		return BanProposal{}, errors.New("player db disabled")
	}
	if reason == "" {
		reason = "global ban proposal"
	}
	now := time.Now()
	if s.pdb.proposalCountBy(s.identity.ID, now.Unix()-86400) >= proposalRateDay {
		return BanProposal{}, errors.New("too many proposals in 24h")
	}
	pr := BanProposal{FriendCode: fc, Reason: reason, Evidence: evidence, Proposer: s.identity.ID,
		CreatedAt: now.Unix(), ExpiresAt: now.Add(proposalTTL).Unix()}
	pr.Sig = hex.EncodeToString(s.identity.sign(proposalMsg(pr)))
	s.pdb.saveProposal(pr)
	vote := BanVote{FriendCode: fc, Voter: s.identity.ID, Approve: true, VotedAt: now.Unix()}
	vote.Sig = hex.EncodeToString(s.identity.sign(voteMsg(vote)))
	s.pdb.saveVote(vote)
	s.broadcastBanData([]BanProposal{pr}, []BanVote{vote})
	s.tryActivateGlobalBan(fc)
	return pr, nil
}

func (s *Server) addVote(fc string, approve bool) (BanVote, error) {
	fc = strings.ToLower(strings.TrimSpace(fc))
	if !validFriendHex(fc) {
		return BanVote{}, errors.New("bad friend_code")
	}
	if s.pdb == nil || !s.pdb.proposalExists(fc) {
		return BanVote{}, errors.New("no such proposal")
	}
	v := BanVote{FriendCode: fc, Voter: s.identity.ID, Approve: approve, VotedAt: time.Now().Unix()}
	v.Sig = hex.EncodeToString(s.identity.sign(voteMsg(v)))
	s.pdb.saveVote(v)
	s.broadcastBanData(nil, []BanVote{v})
	s.tryActivateGlobalBan(fc)
	return v, nil
}

func (s *Server) broadcastBanData(proposals []BanProposal, votes []BanVote) {
	payload, _ := json.Marshal(syncPayload{Proposals: proposals, Votes: votes})
	s.broadcastSyncPayload(tFedBanPush, payload)
}

func (s *Server) broadcastSyncPayload(typ byte, payload []byte) {
	s.mu.Lock()
	n := len(s.fed.peers)
	skip := make([]bool, n)
	for i, p := range s.fed.peers {
		skip[i] = p.noSync
	}
	s.mu.Unlock()
	for idx := 0; idx < n; idx++ {
		if skip[idx] {
			continue
		}
		go func(idx int) {
			p, err := s.peerSnapshot(idx)
			if err != nil {
				return
			}
			err = s.withPeer(p, fedTimeout+3*time.Second, func(c net.Conn, version int) (bool, error) {
				if version < fedVersion3 {
					return false, errors.New("old peer")
				}
				if err := writeFrame(c, frame(typ, payload)); err != nil {
					return true, err
				}
				t, rp, err := readFrame(c, fedMaxFrame)
				if err != nil {
					return true, err
				}
				if t == tError {
					return false, errors.New("peer refused sync")
				}
				_ = rp
				return false, nil
			})
			if err != nil {
				s.markNoSync(idx)
			}
		}(idx)
	}
}

func (s *Server) markNoSync(idx int) {
	s.mu.Lock()
	if idx >= 0 && idx < len(s.fed.peers) {
		s.fed.peers[idx].noSync = true
	}
	s.mu.Unlock()
}

func (s *Server) fedSyncLoop() {
	time.Sleep(10 * time.Second)
	for {
		if s.pdb != nil {
			s.mu.Lock()
			n := len(s.fed.peers)
			skip := make([]bool, n)
			for i, p := range s.fed.peers {
				skip[i] = p.noSync
			}
			s.mu.Unlock()
			for idx := 0; idx < n; idx++ {
				if skip[idx] {
					continue
				}
				s.syncFromPeer(idx)
			}
		}
		time.Sleep(60 * time.Second)
	}
}

func (s *Server) syncFromPeer(idx int) {
	p, err := s.peerSnapshot(idx)
	if err != nil {
		return
	}
	origin := p.cfg.Key
	if origin == "" {
		origin = p.name
	}
	if origin == "" || origin == s.identity.ID {
		return
	}
	var data syncPayload
	err = s.withPeer(p, fedTimeout+10*time.Second, func(c net.Conn, version int) (bool, error) {
		if version < fedVersion3 {
			return false, errors.New("old peer")
		}
		if err := writeFrame(c, frame(tFedSyncReq)); err != nil {
			return true, err
		}
		t, payload, err := readFrame(c, syncMaxFrame)
		if err != nil {
			return true, err
		}
		if t != tFedSyncData {
			return false, fmt.Errorf("sync answer %d", t)
		}
		return false, json.Unmarshal(payload, &data)
	})
	if err != nil {
		if strings.Contains(err.Error(), "sync answer") || strings.Contains(err.Error(), "refused") {
			s.markNoSync(idx)
		}
		return
	}
	if s.pdb != nil {
		s.pdb.replaceOrigin(origin, data.Players, data.Names)
	}
	s.applyBanData(data.Proposals, data.Votes)
}

// serveSyncRequest builds this node's own snapshot for a federation peer.
func (s *Server) serveSyncRequest() []byte {
	doc := syncPayload{ServerID: s.identity.ID}
	if s.pdb != nil {
		doc.Players, doc.Names = s.pdb.localSnapshot()
		doc.Proposals, doc.Votes = s.pdb.listProposals()
	}
	b, _ := json.Marshal(doc)
	return b
}
