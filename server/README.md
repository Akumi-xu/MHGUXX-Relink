# MHGU hub servers

All hub / relay servers live here. The game-facing protocol is exactly the original Go
implementation; federation implementations share that base and differ only in MHGF.

| Directory | What |
|---|---|
| [`original/`](original/) | the original Go hub server (client protocol reference, no federation; MIT) |
| [`federated/`](federated/) | federated hub servers (MHGF v3; GPL-3.0-only): overview, shared license/notice, examples |
| [`federated/go/`](federated/go/) | Go federation implementation (MHGF v3) |
| [`federated/python/`](federated/python/) | Python/asyncio federation implementation (MHGF v3) |
| [`federated/rust/`](federated/rust/) | Rust/tokio federation implementation (MHGF v3) |

Documentation:

- Federation wire format (current): [`../docs/FEDERATION.md`](../docs/FEDERATION.md)
- MHGF v3 design: [`../docs/FEDERATION-V3.md`](../docs/FEDERATION-V3.md)
- MHGF v3 release notes: [`../docs/RELEASE-V3.md`](../docs/RELEASE-V3.md)

The original client protocol never changes with the federation version: `MHGS`, `MHGR`,
LIST/HOST/JOIN/ATTACH, HUBS4, session codes, PRESENCE, TCP splice and UDP relay stay as in
`original/server.go`.

## Build and run

### Original hub server (Go 1.22+, standard library only)

```sh
cd server/original
go build -o mhgurecomp-hubserver .
go test ./...
./mhgurecomp-hubserver -addr :39510
```

Flags, settings, Docker, systemd and the protocol reference (including link protocols 4 and 5):
[`original/README.md`](original/README.md).

### Federated servers (MHGF v3)

Each implementation has its own README with flags, run examples, Docker and tests:

- Go: [`federated/go/README.md`](federated/go/README.md) — `cd server/federated/go && go test ./...`
- Python: [`federated/python/README.md`](federated/python/README.md) — `cd server/federated/python && python3 -m unittest discover -s tests -t . -v`
  (standard-library `unittest`; install `requirements.txt` first; `python -m pytest` also runs the same suite if pytest is installed)
- Rust: [`federated/rust/README.md`](federated/rust/README.md) — `cd server/federated/rust && cargo test`

Overview and two-hub examples: [`federated/README.md`](federated/README.md).

## License

- [`original/`](original/) is the original Go hub server, Copyright (c) 2026 Rokk, under the MIT License; its MIT
  notice is kept in [`federated/LICENSE-MIT`](federated/LICENSE-MIT) as attribution.
- [`federated/`](federated/) is under the GNU General Public License, version 3 only (`GPL-3.0-only`):
  see [`federated/LICENSE`](federated/LICENSE), [`federated/NOTICE.md`](federated/NOTICE.md) and
  [`federated/LICENSE-MIT`](federated/LICENSE-MIT) (the upstream MIT notice, kept as attribution).
- The rest of this fork keeps its own licenses: the fork's code is under MulanPSL-2.0
  (see [`../LICENSE`](../LICENSE)); the original upstream project's attribution is retained in
  [`../THIRD_PARTY_NOTICES`](../THIRD_PARTY_NOTICES).
