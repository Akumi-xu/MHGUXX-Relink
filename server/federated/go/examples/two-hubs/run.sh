#!/bin/sh
# SPDX-License-Identifier: MulanPSL-2.0
# Federation code Copyright (c) 2026 MEKCCK / MHRelink; based on the original hub server, Copyright (c) 2026 Rokk; its MIT notice is in the repository's THIRD_PARTY_NOTICES.

# Start two federated v3 Go hub servers on this machine and wait for Ctrl-C.
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
root=$(CDPATH= cd -- "$here/../.." && pwd)
work=$(mktemp -d)
pids=

cleanup() {
  trap - INT TERM EXIT
  [ -n "$pids" ] && kill $pids 2>/dev/null || true
  wait $pids 2>/dev/null || true
  rm -rf "$work"
}
trap cleanup INT TERM EXIT

cd "$root"
go build -o "$work/mhgu-hub-go" .

# A first, then B points at A; both use the v3 TLS control port and accept any valid identity (demo only).
# Each points at the other's web/well-known URL, which publishes its identity and control endpoint.
"$work/mhgu-hub-go" -addr 127.0.0.1:39510 -web 127.0.0.1:39511 \
  -control-addr 127.0.0.1:39514 \
  -player-db "$work/a.players.db" \
  -identity "$work/a.identity" -federation-state "$work/a.federation" \
  -federation-name A -federation-allow '*' \
  -federate 'http://127.0.0.1:39521' &
pids="$!"
sleep 0.5
"$work/mhgu-hub-go" -addr 127.0.0.1:39520 -web 127.0.0.1:39521 \
  -control-addr 127.0.0.1:39524 \
  -player-db "$work/b.players.db" \
  -identity "$work/b.identity" -federation-state "$work/b.federation" \
  -federation-name B -federation-allow '*' \
  -federate 'http://127.0.0.1:39511' &
pids="$pids $!"

echo
echo "A: game 127.0.0.1:39510  control 127.0.0.1:39514  web http://127.0.0.1:39511"
echo "B: game 127.0.0.1:39520  control 127.0.0.1:39524  web http://127.0.0.1:39521"
echo "Ctrl-C stops both."
wait
