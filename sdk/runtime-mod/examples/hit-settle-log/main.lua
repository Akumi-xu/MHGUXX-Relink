-- P5 M2 read-only hit settlement logger (feedback v1 #2, apply-stage confirmation).
-- game.hit.settle is the confirmed positive-damage event at 0x297ddc (game.monster.apply): HP before/after/loss
-- are measured around the actual HP application. game.hit.damage (0x29d6f8) is per-hit accumulation only (HP not
-- changed yet; optional pending log). No UI, no input capture, no damage/part changes: safe to run with Forge.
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
    rm.log('info', string.format(
        'settle {"settle_id":%d,"attack_instance_id":%d,"hit_index":%d,"contact_tick":%d,"settle_tick":%d,'
        .. '"attacker":%d,"attacker_is_player":%s,"attacker_slot":%d,"is_local":%s,'
        .. '"target":%d,"target_id":%d,"part":%d,"damage":%d,'
        .. '"hp_known":%s,"hp_confirmed":%s,"hp_before":%s,"hp_after":%s,"hp_loss":%s,'
        .. '"positive":%s,"settled":%s,"aggregate":%s,"pending_count":%d,'
        .. '"attack":%d,"attack_number":%d,"motion_value":%d,"attack_kind":%d,"attack_type":%d,"attack_shooter":%d,'
        .. '"attribution":"%s"}',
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
