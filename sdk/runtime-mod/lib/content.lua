-- Runtime Mods P4 content/equipment helper (Lua): local hunter record, equipment lookup, and a "mod weapon" that the
-- game recognises through game.equip.lookup (new piece ID, cloned from a base weapon of the hunter's own class) and
-- can be equipped by patching the local player's weapon piece id (managed patch: restored when the mod is removed).
--
-- Load from a mod:  local content = assert(load(rm.asset_read('lib/content.lua')))()
-- Requires the mod to bundle lib/content.lua (copy sdk/runtime-mod/lib/content.lua into the mod dir).
-- Threading: local_player()/lookup()/register_weapon() hooks run on the game thread (hooks); weapon_equip() writes guest
-- memory + adds a data patch, so call it from a game-thread hook/UI callback, or set a flag handled in game.update.
local M = {}

M.ADDR = {
    PLAYERS = 0x1a85b58,     -- sPlayer * (mgr of the 4 player slots at +0x1c)
    GAMECONTROL = 0x1a8ca48, -- game control; +0x30 local player's slot
    GOT_OFF = 0x46ee4c,      -- offset into the GOT used by f_46ec84/equipcheck
    GOT = 0x46ece8,          -- + GOT_OFF -> slot holding &manager; manager = [that]
    REC_BASE = 0x5dc,        -- sPlayer + REC_BASE + REC_STRIDE*slot: hunter record (0x560 bytes)
    REC_STRIDE = 0x560,
    REC_WEAPON = 0x18,       -- weapon piece in the record: +4 u16 kind (7..21), +6 u16 id, +8 u16 look
    REC_CLASS = 0x4d4,       -- u8 weapon class (0..13, 15 Palico)
    REC_STYLE = 0x4d9,       -- u8 hunting style
    PL_INFO = 0x13c4,        -- player -> equipment record pointer (falls back to sPlayer + REC_BASE + stride*slot)
    KINDS = { [7] = true, [8] = true, [9] = true, [10] = true, [11] = true, [12] = true, [13] = true,
              [14] = true, [15] = true, [16] = true, [17] = true, [18] = true, [19] = true, [20] = true, [21] = true },
    LOOKUP = 0x33c208,       -- game.equip.lookup(manager, kind, id) -> piece data or 0
}

local function r32(a)
    local v = rm.guest_read_u32(a)
    if v == nil then return nil end
    return v
end
local function r16(a)
    local b = rm.guest_read_bytes(a, 2)
    if not b or #b < 2 then return nil end
    return b:byte(1) + b:byte(2) * 256
end
local function r8(a)
    local b = rm.guest_read_bytes(a, 1)
    if not b or #b < 1 then return nil end
    return b:byte(1)
end
local function w16(a, v)
    v = math.floor(v) % 65536
    return rm.guest_write_bytes(a, string.char(v % 256, math.floor(v / 256) % 256))
end
M.read_u32, M.read_u16, M.read_u8, M.write_u16 = r32, r16, r8, w16

-- The equipment manager pointer the game's own lookup uses (GOT slot: GOT + LD32(GOT_OFF) -> &manager -> manager).
function M.manager()
    local off = r32(M.ADDR.GOT_OFF)
    if not off or off == 0 then return nil, "equipment manager GOT offset unreadable" end
    local got = r32(M.ADDR.GOT + off)
    if not got or got == 0 then return nil, "equipment manager GOT slot unreadable" end
    local mgr = r32(got)
    if not mgr or mgr == 0 then return nil, "equipment manager not ready" end
    return mgr
end

-- The local hunter's record and weapon piece, or nil + reason (e.g. title screen / Prowler).
function M.local_player()
    local sp = r32(M.ADDR.PLAYERS)
    local gc = r32(M.ADDR.GAMECONTROL)
    if not sp or sp == 0 then return nil, "sPlayer manager not ready (title screen?)" end
    if not gc or gc == 0 then return nil, "game control not ready" end
    local slot = r32(gc + 0x30)
    if not slot or slot < 0 or slot >= 4 then return nil, "local player slot not ready" end
    local pl = r32(sp + 0x1c + 4 * slot)
    if not pl or pl == 0 then return nil, "local player not loaded" end
    local rec = r32(pl + M.ADDR.PL_INFO)
    if not rec or rec == 0 then rec = sp + M.ADDR.REC_BASE + M.ADDR.REC_STRIDE * slot end
    local piece = rec + M.ADDR.REC_WEAPON
    local raw = r16(piece + 4)
    return {
        manager = sp, slot = slot, player = pl, record = rec, piece = piece,
        -- piece+4 u16 = (weapon upgrade level << 5) | kind (kind 7..21): 0x004e => kind 14, level 2 (UI "LV 3").
        kind = raw and (raw % 32) or nil,
        level = raw and math.floor(raw / 32) or nil,  -- 0-based: UI LV = level + 1
        piece_raw = raw,
        id = r16(piece + 6), look = r16(piece + 8),
        class = r8(rec + M.ADDR.REC_CLASS), style = r8(rec + M.ADDR.REC_STYLE),
    }
end

-- Weapon upgrade level (0-based) stored in piece+4 u16 high bits; UI shows level+1 and attack/defense/name depend on it
-- (real game: level 0/1/2/3 -> UI LV1/2/3/4, attack 310/320/330/310, name method vtable+0xbc receives r1=level).
function M.weapon_level(piece)
    local raw = r16(piece + 4) or 0
    return math.floor(raw / 32)
end

-- game.equip.lookup(manager, kind, id) from inside a game-thread hook/event/action; returns the data pointer or nil.
function M.lookup(kind, id)
    local mgr, err = M.manager()
    if not mgr then return nil, err end
    local ptr, e = rm.guest_call(M.ADDR.LOOKUP, mgr, kind, id)
    if ptr == nil then return nil, e or "guest_call failed" end
    if ptr == 0 then return nil, "piece not found by this game's data" end
    return ptr
end

local function write_patch(data, p)
    local off = p.offset or p[1]
    if not off then return nil, "patch needs offset" end
    if p.u32 ~= nil then
        local v = math.floor(p.u32) % 0x100000000
        return rm.guest_write_bytes(data + off, string.char(v % 256, math.floor(v / 256) % 256,
            math.floor(v / 65536) % 256, math.floor(v / 16777216) % 256))
    elseif p.u16 ~= nil then
        return rm.guest_write_bytes(data + off, string.char(p.u16 % 256, math.floor(p.u16 / 256) % 256))
    elseif p.u8 ~= nil then
        return rm.guest_write_bytes(data + off, string.char(p.u8 % 256))
    elseif p.bytes then
        return rm.guest_write_bytes(data + off, p.bytes)
    end
    return nil, "patch needs u32/u16/u8/bytes"
end

-- Register a new weapon piece id recognised by game.equip.lookup for the hunter weapon kinds (7..21). The game's
-- lookup for (kind, new_id) is rewritten to the base id, then its result is cloned into guest memory, patched, and
-- returned as the new weapon's data. base_id defaults to 1 (the first weapon of the hunter's own class).
-- opts: { id=<new piece id, 1..0xffff, e.g. 0x7f01>, base_id=1, base_kind=nil (any hunter class), name=, size=0x200,
--         model_id=<existing weapon model id for entry+0x08>, patches={{offset=0x10,u32=0x...}, ...},
--         base_ptr=nil, kind=7..21 (restrict to one class), on_base_error=fn }
function M.register_weapon(opts)
    opts = opts or {}
    local id = math.floor(opts.id or 0)
    if id < 1 or id > 0xffff then return nil, "register_weapon: id must be 1..65535 (0xffff)" end
    if id == (opts.base_id or 1) then return nil, "register_weapon: id must differ from base_id" end
    local layout = opts.layout or "auto"  -- "auto" | "direct" | "slot": what game.equip.lookup returns for this kind
    local slot_size = math.floor(opts.slot_size or 8)
    -- model_id (0..65535): an existing weapon model id for entry+0x08 (the game loads weapon\w##\swo<id>\ken<id>
    -- and saya<id>; verified on the real game: 171 -> 170 swaps the Long Sword model when the quest loads). It is
    -- applied before opts.patches, so a later patch to offset 8 wins.
    local patches = {}
    if opts.model_id then patches[#patches + 1] = {offset = 8, u16 = math.floor(opts.model_id)} end
    for _, p in ipairs(opts.patches or {}) do patches[#patches + 1] = p end
    local state = {
        id = id, base_id = math.floor(opts.base_id or 1), kind = opts.kind, name = opts.name or ("Mod weapon " .. id),
        size = math.floor(opts.size or 0x200), patches = patches, clones = {}, objects = {}, hooks = {},
        pending = {}, errors = 0, layout = layout, slot_size = slot_size,
    }
    local function ours(kind, pid)
        if pid ~= id then return false end
        if opts.kind then return kind == opts.kind end
        return M.ADDR.KINDS[kind] == true
    end
    -- Some lookups return a pointer to an object slot whose first word is the object pointer (e.g. the Great Sword table
    -- [manager+0x38] + id*8): clone the slot + the object, patch the object, point the slot at the clone. Others return
    -- the data pointer itself: clone that directly. "auto" guesses from the first word (a plausible aligned pointer).
    local function slot_like(base, pid)
        -- Weapon data entries are C++ objects whose first word is a vtable pointer and whose +4 is the weapon id.
        -- If +4 matches the requested/base id, treat the lookup result as the object itself (direct), not a slot.
        local w0, w4 = r32(base), r32(base + 4)
        if w4 ~= nil and pid ~= nil and w4 == pid then return false end
        return w0 ~= nil and w0 ~= 0 and w0 ~= base and (w0 % 4) == 0 and w0 >= 0x100000 and w0 < 0x80000000
    end
    local function copy_block(dst, src, n, what)
        local off = 0
        while off < n do
            local k = math.min(256, n - off)
            local b, e = rm.guest_read_bytes(src + off, k)
            if not b then return nil, what .. " read failed at +" .. off .. ": " .. tostring(e) end
            local ok, we = rm.guest_write_bytes(dst + off, b)
            if not ok then return nil, what .. " write failed at +" .. off .. ": " .. tostring(we) end
            off = off + k
        end
        return true
    end
    local function clone(kind, base)
        if state.clones[kind] then return state.clones[kind] end
        if not base or base == 0 then return nil, "base weapon lookup returned 0" end
        local slot = (layout == "slot") or (layout == "auto" and slot_like(base, state.base_id))
        local obj = base
        if slot then
            local p = r32(base)
            if not p or p == 0 then return nil, "slot pointer at base is 0" end
            obj = p
        end
        local data = rm.guest_alloc(state.size)
        if not data then return nil, "guest_alloc failed" end
        local ok, err = copy_block(data, obj, state.size, "clone")
        if not ok then rm.guest_free(data); return nil, err end
        for i, p in ipairs(state.patches) do
            local pok, e = write_patch(data, p)
            if not pok then rm.guest_free(data); return nil, "patch " .. i .. ": " .. tostring(e) end
        end
        local ret = data
        if slot then
            local sl = rm.guest_alloc(state.slot_size)
            if not sl then rm.guest_free(data); return nil, "guest_alloc slot failed" end
            local sok, serr = copy_block(sl, base, state.slot_size, "slot clone")
            if not sok then rm.guest_free(data); rm.guest_free(sl); return nil, serr end
            local w = rm.guest_write_u32(sl, data)
            if w == nil then rm.guest_free(data); rm.guest_free(sl); return nil, "slot write failed" end
            state.objects[kind] = data
            ret = sl
        end
        state.clones[kind] = ret
        -- Native display name: weapon entries are C++ objects; vtable +0xbc returns the display name string (the game
        -- calls it with r0 = entry). Override it after the original for our cloned object only. (+0xc0 is the
        -- description string; left to the base weapon unless a separate option is added.)
        if opts.name and not state.name_obj then
            local obj = slot and data or ret
            local vt = r32(obj)
            local nfn = vt and vt ~= 0 and r32(vt + 0xbc) or 0
            if nfn and nfn ~= 0 then
                local nptr = rm.guest_alloc(#opts.name + 1)
                if nptr then
                    rm.guest_write_bytes(nptr, opts.name .. "\0")
                    state.name_obj = obj
                    state.name_ptr = nptr
                    state.name_hook = rm.hook(nfn, rm.AFTER, 0, function(call)
                        if rm.call_arg(call, 0) == obj then rm.call_set_result(call, nptr) end
                    end)
                end
            end
        end
        rm.log("info", "content: cloned base weapon kind=" .. tostring(kind) .. " -> mod id " .. string.format("0x%x", id) ..
            " layout=" .. (slot and "slot" or "direct") .. " data=0x" .. string.format("%x", ret))
        return ret
    end
    state.arg_hook = rm.hook(M.ADDR.LOOKUP, rm.BEFORE, 100, function(call)
        local k = rm.call_arg(call, 1)
        local pid = rm.call_arg(call, 2)
        if ours(k, pid) then
            state.pending[call] = k
            rm.call_set_arg(call, 2, state.base_id)
        end
    end)
    if not state.arg_hook then return nil, "register_weapon: cannot hook game.equip.lookup (BEFORE)" end
    state.res_hook = rm.hook(M.ADDR.LOOKUP, rm.AFTER, 0, function(call)
        local k = state.pending[call]
        if not k then return end
        state.pending[call] = nil
        local base = rm.call_result(call)
        local data, err = clone(k, base)
        if data then
            rm.call_set_result(call, data)
        else
            state.errors = state.errors + 1
            if state.errors <= 3 then rm.log("error", "content: register_weapon: " .. tostring(err)) end
        end
    end)
    if not state.res_hook then rm.hook_remove(state.arg_hook); return nil, "register_weapon: cannot hook game.equip.lookup (AFTER)" end
    function state.unregister()
        if state.arg_hook then rm.hook_remove(state.arg_hook); state.arg_hook = nil end
        if state.res_hook then rm.hook_remove(state.res_hook); state.res_hook = nil end
        for k, p in pairs(state.clones) do
            rm.guest_free(p)
            state.clones[k] = nil
        end
        for k, p in pairs(state.objects) do
            rm.guest_free(p)
            state.objects[k] = nil
        end
    end
    function state.data(kind)
        return kind and state.clones[kind] or nil
    end
    return state
end

-- Equip the registered weapon on the local hunter by patching the weapon piece id (+6) with a managed 2-byte patch
-- (restored automatically when the mod unloads/shuts down). kind/look/class/style are untouched: the lookup hook maps
-- the new id to the hunter's own weapon class data. Call on the game thread.
function M.weapon_equip(reg, opts)
    if not reg or not reg.id then return nil, "weapon_equip: no registered weapon" end
    local p, err = M.local_player()
    if not p then return nil, err or "local player not available" end
    if not p.kind or not M.ADDR.KINDS[p.kind] then return nil, "local hunter has no hunter weapon (kind " .. tostring(p.kind) .. ")" end
    if reg.kind and p.kind ~= reg.kind then return nil, "weapon class mismatch (weapon kind " .. tostring(p.kind) .. " vs " .. tostring(reg.kind) .. ")" end
    local want_level = opts and opts.level and math.floor(opts.level)
    local change_id = p.id ~= reg.id
    local change_level = want_level and want_level >= 0 and want_level ~= p.level
    if not change_id and not change_level then return true, p end
    if reg.equip_patch then rm.patch_remove(reg.equip_patch); reg.equip_patch = nil end
    if reg.level_patch then rm.patch_remove(reg.level_patch); reg.level_patch = nil end
    if opts and opts.look and opts.look >= 0 then
        local lh = rm.patch_add(p.piece + 8, string.char(opts.look % 256, math.floor(opts.look / 256) % 256), "mod-weapon look " .. reg.name)
        if lh then reg.look_patch = lh end
    end
    if change_id then
        local h, e = rm.patch_add(p.piece + 6, string.char(reg.id % 256, math.floor(reg.id / 256) % 256), "mod-weapon id " .. reg.name)
        if not h then return nil, e or "patch_add failed" end
        reg.equip_patch = h
    end
    -- Weapon upgrade level is the high bits of piece+4 u16: (level << 5) | kind. UI LV = level+1; attack/defense/name
    -- shown by the game follow this level (real game: level 0/1/2/3 -> LV1/2/3/4, attack 310/320/330/310).
    if change_level then
        local raw = r16(p.piece + 4) or 0
        local kind = raw % 32
        local lvl = want_level % 32
        local nraw = lvl * 32 + kind
        local lh, le = rm.patch_add(p.piece + 4, string.char(nraw % 256, math.floor(nraw / 256) % 256), "mod-weapon level " .. reg.name)
        if not lh then return nil, le or "level patch_add failed" end
        reg.level_patch = lh
    end
    reg.equipped_piece = p.piece
    reg.old_id = p.id
    rm.log("info", "content: equipped " .. reg.name .. " (id 0x" .. string.format("%x", reg.id) .. ") on hunter kind " .. p.kind .. " base id " .. p.id)
    return true, p
end

function M.weapon_unequip(reg)
    if not reg then return false end
    if reg.equip_patch then rm.patch_remove(reg.equip_patch); reg.equip_patch = nil end
    if reg.look_patch then rm.patch_remove(reg.look_patch); reg.look_patch = nil end
    if reg.level_patch then rm.patch_remove(reg.level_patch); reg.level_patch = nil end
    reg.equipped_piece = nil
    return true
end

function M.weapon_equipped(reg)
    if not reg or not reg.id then return false end
    local p = M.local_player()
    return p ~= nil and p.id == reg.id
end

return M
