-- Layer: L0 Host bridge (Forge shared-state snapshot helper). Host-adjacent; no MHGU gameplay semantics.
-- Forge ↔ Runtime Mods shared state helper (P5 M3, opt-in; read-only consumer).
-- Producer (Forge-side adapter) writes a versioned snapshot as `key=value` lines into runtime_mods/shared/<key>
-- (e.g. forge.snapshot.v1). RM mods read it with rm.shared_get + this helper; RM never advances gauge/settlement.
-- Fields (see docs/RUNTIME-MODS-SHARED-STATE.md): schema_version=1, quest_instance_id, seq, tick, actor_id,
-- move_instance_id, slot, local_frame, charge_tier, amp_active, gauge, end_reason.
local M = { SCHEMA = 1, KEY = 'forge.snapshot.v1' }
local KNOWN = {
    schema_version = true, quest_instance_id = true, seq = true, tick = true, actor_id = true,
    move_instance_id = true, slot = true, local_frame = true, charge_tier = true, amp_active = true,
    gauge = true, end_reason = true,
}

-- parse(raw) -> table, nil | nil, error
function M.parse(raw)
    if type(raw) ~= 'string' then return nil, 'not a string' end
    local t = {}
    for line in raw:gmatch('[^\r\n]+') do
        local k, v = line:match('^%s*([%w_]+)%s*=%s*(.-)%s*$')
        if k and KNOWN[k] then
            local n = tonumber(v)
            t[k] = n ~= nil and n or v
        end
    end
    if t.schema_version == nil then return nil, 'missing schema_version' end
    if t.schema_version ~= M.SCHEMA then return nil, 'unsupported schema_version ' .. tostring(t.schema_version) end
    for _, k in ipairs({'quest_instance_id', 'seq', 'tick'}) do
        if type(t[k]) ~= 'number' then return nil, 'missing or bad ' .. k end
    end
    return t
end

-- read(rm, key) -> snapshot, nil | nil, error
function M.read(rm, key)
    local raw, err = rm.shared_get(key or M.KEY)
    if not raw then return nil, err or 'missing' end
    return M.parse(raw)
end

-- is_current(snap, ctx) -> true | false, reason
-- ctx = { quest_instance_id = <expected or nil>, seq = <last seen seq>, tick = <now>, max_age_ticks = <default 60> }
-- Rejects: ended (end_reason ~= nil and ~= 0), other quest, seq not increasing, tick too old.
function M.is_current(snap, ctx)
    if not snap then return false, 'no snapshot' end
    if snap.end_reason ~= nil and snap.end_reason ~= 0 then return false, 'ended' end
    ctx = ctx or {}
    if ctx.quest_instance_id ~= nil and snap.quest_instance_id ~= ctx.quest_instance_id then return false, 'other quest' end
    if ctx.seq ~= nil and not (snap.seq > ctx.seq) then return false, 'stale seq' end
    if ctx.tick ~= nil and snap.tick + (ctx.max_age_ticks or 60) < ctx.tick then return false, 'stale tick' end
    return true
end

return M
