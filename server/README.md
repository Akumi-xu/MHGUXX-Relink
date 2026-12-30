# MHGU hub servers

All hub / relay servers live here. The game-facing protocol is exactly the original Go
implementation; federation implementations share that base and differ only in MHGF.

| Directory | What |
|---|---|
| [`original/`](original/) | the original Go hub server (client protocol reference, no federation; MIT) |
| [`federated/`](federated/) | federated hub servers (MHGF v3; MulanPSL-2.0): overview, notice, examples |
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

## Blocked mods on hosts

All four servers read the host's link-protocol-5 mod list from `HOST` and `MODS`. When a listed folder is part of
[`super-wzk/mhgu-mods`](https://github.com/super-wzk/mhgu-mods) (the release pack's grouped folders such as
`0-mhgu-sdk`, `1-frontier-weapons`, `2-frontier-monsters` … or its standalone plugin folders such as
`equipment-newtype`, `magnet-spike`, `tonfa`, and the `em*` monster plugins) or names the `mhgu-sdk` runtime
(including dependent mods that load it), the server replies `ERROR 8 (MOD_BLOCKED)` and does not list the hub.
A later blocked `MODS` update on an accepted hub ends that listing the same way. Removing or uninstalling the mod
and hosting/listings again is accepted: there is no IP or permanent ban.

Federated servers also drop signed remote hub advertisements whose `mods` list names a blocked mod, so an outdated
peer cannot relay such a hub into a local list or JOIN. Detection uses only the uploaded folder-name list (the host's
own statement, normally the client's `mods/` folder names); truncated/malformed lists cannot be verified, and a
non-hosting player's list is only shared peer-to-peer (it is not sent to the hub server by the existing protocol).
The check lives only in the hub servers: no launcher/client network code is changed, so offline/LAN play and other
tools or servers are not affected.

## Build and run

### Original hub server (Go 1.22+, standard library only)

```sh
cd server/original
go build -o mhguxx-relink-hubserver .
go test ./...
./mhguxx-relink-hubserver -addr :39510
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

The hub servers in this directory are distributed under the repository's Mulan Permissive Software License,
Version 2 ([`../LICENSE`](../LICENSE)), Copyright (c) 2026 MEKCCK.

- [`original/`](original/) is the original Go hub server, Copyright (c) 2026 Rokk; its MIT License notice is
  retained in [`../THIRD_PARTY_NOTICES`](../THIRD_PARTY_NOTICES).
- [`federated/`](federated/) (Go, Python and Rust) was written by MEKCCK / MHRelink and is based on `original/`;
  its attribution and the original MIT notice of the hub server are retained in
  [`../THIRD_PARTY_NOTICES`](../THIRD_PARTY_NOTICES) (see also [`federated/NOTICE.md`](federated/NOTICE.md)).
- Third-party libraries keep their own licenses (Go module dependencies, Python `cryptography`, Rust crates).
