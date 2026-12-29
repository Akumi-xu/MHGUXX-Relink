#!/usr/bin/env python3
"""Convert hit-settle-log lines from log.txt to CSV (for comparing with the modder's 23-window table).

Usage: scripts/hit_settle_csv.py log.txt [> settles.csv]
Reads lines written by sdk/runtime-mod/examples/hit-settle-log:
  - new compact `[rm:hit-settle-log] settle_v17 [29 fields in FIELDS order]` (stays below the host's 500-char log
    message limit; JSON array with numbers/true/false/null and a quoted attribution), and
  - older `[rm:hit-settle-log] settle {json object}` lines (for existing logs / v16).
Prints one CSV row per confirmed positive game.hit.settle (apply-stage) event. A truncated/incomplete row is never
silently dropped: it is counted, reported on stderr, and the script exits 1 (the CSV still contains the valid rows).
Unknown optional fields (motion_id/motion_frame/hitzone/target_kind/world_pos) are not emitted; attribution is
matched/ambiguous/unknown; aggregate=true rows combine >1 pending hits in one apply (do not attribute hp_loss to one).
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
V17_FIELDS = len(FIELDS)
PREFIXES = ("[rm:hit-settle-log] settle {", "[rm:hit-settle-log] settle_v17 [")

def parse_line(line):
    """Return (obj, invalid): obj is a dict or None; invalid is True for a hit-settle-log line we could not read."""
    m = re.search(r"settle_v17 (\[.*\])\s*$", line)
    compact = m is not None
    if not m:
        m = re.search(r"settle (\{.*\})\s*$", line)
    if not m:
        return None, any(p in line for p in PREFIXES)
    try:
        obj = json.loads(m.group(1))
    except ValueError:
        return None, True
    if compact:
        if not isinstance(obj, list) or len(obj) != V17_FIELDS:
            return None, True
        obj = dict(zip(FIELDS, obj))
    elif not isinstance(obj, dict):
        return None, True
    return obj, False

def main(argv):
    if len(argv) != 2:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    rows = []
    invalid = 0
    with open(argv[1], "r", encoding="utf-8", errors="replace") as f:
        for line in f:
            obj, bad = parse_line(line)
            if bad:
                invalid += 1
            elif obj is not None:
                rows.append(obj)
    w = csv.writer(sys.stdout)
    w.writerow(FIELDS)
    for r in rows:
        w.writerow(["" if r.get(k) is None else r.get(k) for k in FIELDS])
    if invalid:
        print(f"Skipped {invalid} incomplete or invalid hit-settle records", file=sys.stderr)
        return 1
    return 0

if __name__ == "__main__":
    # csv.writer supplies CRLF. Windows text-mode translation would make it CRCRLF.
    sys.stdout.reconfigure(newline="")
    sys.exit(main(sys.argv))
