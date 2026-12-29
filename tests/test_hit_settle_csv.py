#!/usr/bin/env python3
"""Feedback #3 issue 2: hit-settle-log compact v17 rows survive the 500-char log limit; CSV export never silently drops rows."""
import csv
import io
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCRIPT = os.path.join(ROOT, "scripts", "hit_settle_csv.py")
FIELDS_LEN = 29
values = [7, 1, 2, 4821, 4830, 0x12002000, True, 0, True, 0x12006000, 1234, 3, 30,
          True, True, 100, 70, 30, True, True, False, 1,
          0x12008c00, 1, 45, 1, 18, 0, "matched"]
assert len(values) == FIELDS_LEN

def compact(vals=None):
    v = values if vals is None else vals
    parts = []
    for i, x in enumerate(v):
        if isinstance(x, bool):
            parts.append("true" if x else "false")
        elif x is None:
            parts.append("null")
        elif isinstance(x, str):
            parts.append('"%s"' % x)
        else:
            parts.append(str(x))
    return "settle_v17 [%s]" % ",".join(parts)

def legacy(vals=None):
    v = values if vals is None else vals
    names = ["settle_id", "attack_instance_id", "hit_index", "contact_tick", "settle_tick", "attacker",
             "attacker_is_player", "attacker_slot", "is_local", "target", "target_id", "part", "damage",
             "hp_known", "hp_confirmed", "hp_before", "hp_after", "hp_loss", "positive", "settled", "aggregate",
             "pending_count", "attack", "attack_number", "motion_value", "attack_kind", "attack_type",
             "attack_shooter", "attribution"]
    def val(x):
        if isinstance(x, bool):
            return "true" if x else "false"
        if x is None:
            return "null"
        if isinstance(x, str):
            return '"%s"' % x
        return str(x)
    return "settle {%s}" % ",".join('"%s":%s' % (n, val(x)) for n, x in zip(names, v))

def run(log_text):
    with tempfile.NamedTemporaryFile("w", suffix=".log", delete=False, encoding="utf-8") as f:
        f.write(log_text)
        path = f.name
    try:
        p = subprocess.run([sys.executable, SCRIPT, path], capture_output=True)
    finally:
        os.unlink(path)
    check(b"\r\r\n" not in p.stdout, "stdout translated the CSV writer's CRLF twice")
    rows = list(csv.reader(io.StringIO(p.stdout.decode("utf-8"), newline="")))
    return p.returncode, rows, p.stderr.decode("utf-8")

checks = 0
def check(cond, msg):
    global checks
    checks += 1
    if not cond:
        raise AssertionError(msg)

# 1. compact v17 row, wrapped in a realistic log prefix, exports one row and returns 0.
line = "[18:22:01.123] [rm:hit-settle-log] %s" % compact()
check(len(line[line.index("settle_v17"):]) < 500, "compact v17 line must stay below the 500-char message limit")
rc, rows, err = run(line + "\n")
check(rc == 0 and len(rows) == 2 and len(rows[0]) == FIELDS_LEN, "compact v17 export: %r %r" % (rc, rows[:1]))
check(rows[1][0] == "7" and rows[1][2] == "2" and rows[1][12] == "30" and rows[1][-1] == "matched", "compact row values")

# 2. legacy full JSON object still exports.
rc, rows, err = run("[18:22:01.123] [rm:hit-settle-log] %s\n" % legacy())
check(rc == 0 and len(rows) == 2 and rows[1][0] == "7" and rows[1][-1] == "matched", "legacy JSON export")

# 3. truncated line (the old 500-byte cut before attribution) is reported and returns 1; valid rows are kept.
trunc = "[18:22:01.123] [rm:hit-settle-log] settle {\"settle_id\":7,\"attack_instance_id\":1,\"hit_index\":2," \
        "\"attribution\""
rc, rows, err = run("[18:22:01.123] [rm:hit-settle-log] %s\n%s\n" % (compact(), trunc))
check(rc == 1 and len(rows) == 2 and "Skipped 1 incomplete" in err, "truncated line must be reported (%r, %r)" % (rc, err))

# 4. wrong field count in compact array is rejected and reported.
bad = values[:-1]
rc, rows, err = run("[18:22:01.123] [rm:hit-settle-log] %s\n" % compact(bad))
check(rc == 1 and len(rows) == 1 and "Skipped 1 incomplete" in err, "short v17 row must be rejected")

# 5. unrelated log lines are ignored without an error.
rc, rows, err = run("[18:22:01.123] [other] hello\n[rm:hit-settle-log] installed\n")
check(rc == 0 and len(rows) == 1, "unrelated lines ignored")
print("hit-settle-csv: %d checks, 0 failures" % checks)
