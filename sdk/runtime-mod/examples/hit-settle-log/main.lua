-- P5 M2 read-only hit settlement logger (feedback v1 #2, apply-stage confirmation).
-- game.hit.settle is the confirmed positive-damage event at 0x297ddc (game.monster.apply): HP before/after/loss
-- are measured around the actual HP application. game.hit.damage (0x29d6f8) is per-hit accumulation only (HP not
-- changed yet; optional pending log). No UI, no input capture, no damage/part changes: safe to run with Forge.
-- Emits `settle_v17 [...]` (29 fields in FIELDS order; short enough for the 500-char rm.log limit) by default;
-- scripts/hit_settle_csv.py also still reads older `settle {...}` JSON lines and rejects truncated rows.
-- Fields: settle_id, attack_instance_id, hit_index, contact_tick, settle_tick, attacker/attacker_is_player/
-- attacker_slot/is_local, target/target_id, part, damage, hp_known/hp_confirmed/hp_before/hp_after/hp_loss,
-- positive, settled, aggregate, pending_count, attack/attack_number/motion_value/attack_kind/attack_type/
-- attack_shooter, attribution (matched/ambiguous/unknown). Aggregate=true means >1 pending hits in one apply:
-- attacker/attack/hit_index are 0 and hp_loss is the total, not attributable to one hit (do not split it).
local count = 0
local limit = tonumber(os.getenv('RM_HIT_LOG_LIMIT') or '') or 200
local function val(v)
    if v == nil then return 'null' end
    if type(v) == 'boolean' then return v and 'true' or 'false' end
    return tostring(v)
end
local h1, err = rm.hook('game.hit.settle', rm.AFTER, 0, function(call)
    if count >= limit then return end
    local h = rm.hit_context(call)
    if not h or not h.positive then return end
    count = count + 1
    -- Short v17 array in scripts/hit_settle_csv.py FIELDS order. The host's rm.log keeps only 500 characters of
    -- one message (runtime/runtime_mod_lua.c l_log: "%.500s"); the old JSON object was exactly 500 bytes for three
    -- fields of a settled hit and got cut before "attribution", so the exporter silently wrote no rows. This compact
    -- form is ~145-180 bytes and stays valid JSON (numbers/true/false/null/string). If fields are ever added, bump
    -- both this format and FIELDS in hit_settle_csv.py together (and keep the legacy "settle {json}" parser).
    rm.log('info', string.format(
        'settle_v17 [%d,%d,%d,%d,%d,'
        .. '%d,%s,%d,%s,'
        .. '%d,%d,%d,%d,'
        .. '%s,%s,%s,%s,%s,'
        .. '%s,%s,%s,%d,'
        .. '%d,%d,%d,%d,%d,%d,'
        .. '"%s"]',
        h.settle_id, h.attack_instance_id, h.hit_index, h.contact_tick, h.settle_tick,
        h.attacker, val(h.attacker_is_player), h.attacker_slot, val(h.is_local),
        h.target, h.target_id, h.part, h.damage,
        val(h.hp_known), val(h.hp_confirmed), val(h.hp_before), val(h.hp_after), val(h.hp_loss),
        val(h.positive), val(h.settled), val(h.aggregate), h.pending_count,
        h.attack, h.attack_number, h.motion_value, h.attack_kind, h.attack_type, h.attack_shooter,
        h.attribution or 'unknown'))
end)
if not h1 then error(err) end
rm.log('info', 'hit-settle-log installed: read-only game.hit.settle (apply-stage) logger (limit=' .. tostring(limit) .. ')')
