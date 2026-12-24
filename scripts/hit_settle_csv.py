#!/usr/bin/env python3
"""Convert hit-settle-log lines from log.txt to CSV (for comparing with the modder's 23-window table).

Usage: scripts/hit_settle_csv.py log.txt [> settles.csv]
Reads `[rm:hit-settle-log] settle {...}` lines written by sdk/runtime-mod/examples/hit-settle-log and prints one
CSV row per confirmed positive game.hit.settle (apply-stage) event. Unknown optional fields (motion_id/motion_frame/
hitzone/target_kind/world_pos) are not emitted; attribution is matched/ambiguous/unknown; aggregate=true rows combine
>1 pending hits in one apply (do not attribute hp_loss to one hit).
"""
import csv
import json
import re
import sys

FIELDS = ["settle_id", "attack_instance_id", "hit_index", "contact_tick", "settle_tick",
          "attacker", "attacker_is_player", "attacker_slot", "is_local", "target", "target_id",
          "part", "damage", "hp_known", "hp_confirmed", "hp_before", "hp_after", "hp_loss",
          "positive", "settled", "aggregate", "pending_count",
          "attack", "attack_number", "motion_value", "attack_kind", "attack_type", "attack_shooter",
          "attribution"]

def main(argv):
    if len(argv) != 2:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    pat = re.compile(r"settle (\{.*\})\s*$")
    rows = []
    with open(argv[1], "r", encoding="utf-8", errors="replace") as f:
        for line in f:
            m = pat.search(line)
            if not m:
                continue
            try:
                obj = json.loads(m.group(1))
            except ValueError:
                continue
            rows.append(obj)
    w = csv.writer(sys.stdout)
    w.writerow(FIELDS)
    for r in rows:
        w.writerow(["" if r.get(k) is None else r.get(k) for k in FIELDS])
    return 0

if __name__ == "__main__":
    sys.exit(main(sys.argv))
