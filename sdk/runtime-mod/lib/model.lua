-- Layer: L1 MHGU Gameplay Framework (model/skeleton/vertex hooks). Depends only on the L0 rm.* host API.
-- model.lua — P5 M5 model/skeleton helpers (MHGU 1.4.0 / game.model.draw).
--
-- Model layout (verified on the real game against the Forge replay-mod data; see docs/RUNTIME-MODS-REPLAY-SOURCE-NOTES.md):
--   model+0x30 parent, +0x40 position, +0xb0 4x4 world (row-major, translation at +0x30), +0xf0 resource
--   (path string at resource+0x08), +0x108 cull, +0x158 alpha, +0x190 bounds, +0x210 bounds stamp,
--   +0x490 joint count, +0x494 joint array (stride 0xa0, 4x4 world at joint+0x10; translation row at +0x30).
-- Named points: game.model.draw (canonical, AROUND), game.model.before_draw (alias, BEFORE),
--   game.model.after_draw (alias, AFTER), game.model.stage_draw (0x51bed0 stage/UKowareModel path).
--
-- Usage:
--   local model = assert(load(rm.asset_read('lib/model.lua')))()
--   local h = model.on_draw{ before = function(m, ctx) return model.shift_joints(m, 300, 0, 0) end,
--                            after  = function(m, ctx, saved) model.restore_joints(saved) end }
-- Only character/monster models have a valid joint count (the game leaves 0x490 undefined for stage models);
-- context() clamps such counts to 0 and shift_joints() refuses them.
local M = {}
M.OFF = {
    parent = 0x30, position = 0x40, world = 0xb0, resource = 0xf0, cull = 0x108, alpha = 0x158,
    bounds = 0x190, stamp = 0x210, joint_count = 0x490, joints = 0x494, palette_dirty = 0xeb0,
}
M.JOINT_STRIDE = 0xa0
M.JOINT_WORLD = 0x10
M.RESOURCE_PATH = 0x08
M.MAX_JOINTS = 128
-- 2026-12-27: hunter part models (M5 model.draw) keep a kind -> skeleton-record map at +0x498 (256 bytes), record
-- count at +0x490 and the 160-byte records at +0x494 (posed 4x4 world at record +0x10); the model root 4x4 is at +0xb0.
-- Actor part pointers (ids 0..9, id 0 = the actor itself) are at actor + 0x2384 + 4*(id-1); player slots come from the
-- game's sPlayer/sGameContext globals. Reference: MHGURecomp Multiplayer Visual Sync (external Forge plugin).
M.KIND_MAP = 0x498
M.ROOT_MATRIX = 0xb0
M.ACTOR_PARTS = 0x2384
M.MASKS = 0x110  -- 3 u32 render masks used by proxy/extra models (visual sync writes obj+0x110..0x118)
M.PLAYER_ADDR = 0x1a85b58
M.PLAYER_SLOT0 = 0x1c
M.GAME_CTX_ADDR = 0x1a8ca48
M.GAME_LOCAL_SLOT = 0x30

local function u32(a) return rm.guest_read_u32(a) or 0 end
local function fdec(a)
    local u = u32(a)
    local sign = 1
    if u >= 2147483648 then sign = -1; u = u - 2147483648 end
    local e = math.floor(u / 8388608)
    local m = u - e * 8388608
    if e == 0 then
        if m == 0 then return 0.0 end
        return sign * (m / 8388608) * (2 ^ -126)
    end
    if e == 255 then return 0.0 end
    return sign * (1 + m / 8388608) * (2 ^ (e - 127))
end
local function fenc(v)
    if v == 0 then return 0 end
    local sign = 0
    if v < 0 then sign = 2147483648; v = -v end
    local e = math.floor(math.log(v) / math.log(2))
    local m = v / (2 ^ e) - 1
    if m < 0 then m = 0 end
    local mi = math.floor(m * 8388608 + 0.5)
    if mi >= 8388608 then e = e + 1; mi = 0 end
    return sign + (e + 127) * 8388608 + mi
end
M.float_from_u32 = fdec  -- (legacy name: takes a guest ADDRESS and reads a float)
M.u32_from_float = fenc  -- float -> u32 bit pattern (for writing float fields with guest_write_u32)
-- Decode/encode IEEE-754 bits held in a Lua number (e.g. matrix words from root_words/joint_words/skeleton).
local function fdec_bits(u)
    local sign = 1
    if u >= 2147483648 then sign = -1; u = u - 2147483648 end
    local e = math.floor(u / 8388608)
    local m = u - e * 8388608
    if e == 0 then
        if m == 0 then return 0.0 end
        return sign * (m / 8388608) * (2 ^ -126)
    end
    if e == 255 then return 0.0 end
    return sign * (1 + m / 8388608) * (2 ^ (e - 127))
end
M.float_from_bits = fdec_bits
M.bits_from_float = fenc                       -- alias of u32_from_float (float -> u32 bits)
function M.shift_words(words, dx, dy, dz)
    if type(words) ~= 'table' or #words < 16 then return false end
    words[13] = fenc(fdec_bits(words[13]) + (dx or 0))
    words[14] = fenc(fdec_bits(words[14]) + (dy or 0))
    words[15] = fenc(fdec_bits(words[15]) + (dz or 0))
    return true
end

local function cstr(a, n)
    local b = rm.guest_read_bytes(a, n)
    if not b then return '' end
    local t = {}
    for i = 1, #b do
        local c = b:byte(i)
        if c == 0 then break end
        t[#t + 1] = string.char(c)
    end
    return table.concat(t)
end

function M.context(model)
    local res = u32(model + M.OFF.resource)
    local path = res ~= 0 and cstr(res + M.RESOURCE_PATH, 64) or ''
    local jc = u32(model + M.OFF.joint_count)
    local jp = u32(model + M.OFF.joints)
    if jp == 0 or jc == 0 or jc > M.MAX_JOINTS then jc, jp = 0, 0 end
    -- Resource-side geometry hints (Wilds-Gunlance source/stake.c identifies weapon meshes by these; real game:
    -- body f_body734 res+0x88/8c/90/94/98/9c = 0x874/0x8a5/0xdd0/2/ptr/0x14c68; weapon ken171 = 0x650/0x64c/0xa12/3/ptr/0x99f4).
    -- res_nv/res_ni/res_vb are not yet proven to be vertex/index addresses; treat as read-only tags until M5-4 locates the
    -- actual vertex/index buffer objects (mhgu-mods uses 0x152960 mesh lookup + 0x3071f8 part mesh, and the transient
    -- vertex allocator at 0xb0b26c/0xb0b2a8).
    local ri = nil
    if res ~= 0 then
        ri = {
            nv = u32(res + 0x8c), ni = u32(res + 0x90), mesh_count = u32(res + 0x94),
            mesh_ptr = u32(res + 0x98), vb = u32(res + 0x9c), word88 = u32(res + 0x88),
            draw_obj = u32(res + 0x74), transform_ptr = u32(res + 0x7c),
        }
    end
    return {
        model = model, parent = u32(model + M.OFF.parent), path = path, resource = res,
        joint_count = jc, joints = jp,
        world = { x = fdec(model + M.OFF.world + 0x30), y = fdec(model + M.OFF.world + 0x34), z = fdec(model + M.OFF.world + 0x38) },
        alpha = fdec(model + M.OFF.alpha), cull = u32(model + M.OFF.cull),
        bounds_stamp = u32(model + M.OFF.stamp),
        resource_info = ri,
        res_nv = ri and ri.nv or 0, res_ni = ri and ri.ni or 0, res_mesh_count = ri and ri.mesh_count or 0,
        res_mesh_ptr = ri and ri.mesh_ptr or 0, res_vb = ri and ri.vb or 0,
    }
end

function M.joint_addr(model, i)
    local jp = u32(model + M.OFF.joints)
    if jp == 0 then return nil end
    return jp + i * M.JOINT_STRIDE + M.JOINT_WORLD
end

-- Translation of joint i's 4x4 world matrix (row 3, columns 0..2).
function M.joint_translation(model, i)
    local a = M.joint_addr(model, i)
    if not a then return nil end
    return fdec(a + 0x30), fdec(a + 0x34), fdec(a + 0x38)
end

function M.joint_words(model, i)
    local a = M.joint_addr(model, i)
    if not a then return nil end
    local t = {}
    for k = 0, 15 do t[k + 1] = u32(a + k * 4) end
    return t
end

-- Shift every joint's world translation by (dx, dy, dz); returns a restore token for restore_joints().
-- Call before rm.call_next() in an AROUND hook, or in a BEFORE hook, and restore after the draw.
function M.shift_joints(model, dx, dy, dz)
    local jc = u32(model + M.OFF.joint_count)
    local jp = u32(model + M.OFF.joints)
    if jp == 0 or jc == 0 or jc > M.MAX_JOINTS then return nil end
    local saved = {}
    for i = 0, jc - 1 do
        local base = jp + i * M.JOINT_STRIDE + M.JOINT_WORLD + 0x30
        saved[#saved + 1] = { addr = base, x = u32(base), y = u32(base + 4), z = u32(base + 8) }
        if dx and dx ~= 0 then rm.guest_write_u32(base, fenc(fdec(base) + dx)) end
        if dy and dy ~= 0 then rm.guest_write_u32(base + 4, fenc(fdec(base + 4) + dy)) end
        if dz and dz ~= 0 then rm.guest_write_u32(base + 8, fenc(fdec(base + 8) + dz)) end
    end
    return saved
end

function M.restore_joints(saved)
    if not saved then return 0 end
    local n = 0
    for _, s in ipairs(saved) do
        rm.guest_write_u32(s.addr, s.x)
        rm.guest_write_u32(s.addr + 4, s.y)
        rm.guest_write_u32(s.addr + 8, s.z)
        n = n + 1
    end
    return n
end

-- ---- kind-addressed skeleton records (hunter parts/weapons; same data the visual-sync reference plugin mirrors) ----
-- Joint index for a skeleton kind (0..255) from the model's kind map, or nil when absent/out of range.
function M.kind_index(model, kind)
    if type(model) ~= 'number' or model == 0 or type(kind) ~= 'number' or kind < 0 or kind > 255 then return nil end
    local map, count = u32(model + M.KIND_MAP), u32(model + M.OFF.joint_count)
    if map == 0 or count == 0 or count > 256 then return nil end
    local b = rm.guest_read_bytes(map + kind, 1)
    if not b or #b ~= 1 then return nil end
    local idx = b:byte(1)
    if idx == 0xff or idx >= count then return nil end
    return idx
end

-- 4x4 world matrix (16 u32 words) of skeleton kind `kind`, or nil (missing kind/invalid model).
function M.kind_words(model, kind)
    local idx = M.kind_index(model, kind)
    return idx and M.joint_words(model, idx) or nil
end

-- Write a 4x4 world matrix for skeleton kind `kind`; returns true on success.
function M.set_kind_words(model, kind, words)
    local idx = M.kind_index(model, kind)
    if not idx or type(words) ~= 'table' then return false end
    return M.set_joint_words(model, idx, words)
end

-- Write joint i's 4x4 world matrix (16 u32 words) at joint + 0x10; returns 16 on success.
function M.set_joint_words(model, i, words)
    if type(i) ~= 'number' or i < 0 or i >= M.MAX_JOINTS or type(words) ~= 'table' or #words < 16 then return 0 end
    local a = M.joint_addr(model, i)
    if not a then return 0 end
    for k = 0, 15 do rm.guest_write_u32(a + k * 4, words[k + 1] or 0) end
    return 16
end

-- Render masks at model + 0x110 (3 u32 words; used by proxy/extra models; visual-sync reference).
function M.masks(model)
    if type(model) ~= 'number' or model == 0 then return nil end
    return { u32(model + M.MASKS), u32(model + M.MASKS + 4), u32(model + M.MASKS + 8) }
end
function M.set_masks(model, m0, m1, m2)
    if type(model) ~= 'number' or model == 0 then return false end
    rm.guest_write_u32(model + M.MASKS, m0 or 0)
    rm.guest_write_u32(model + M.MASKS + 4, m1 or 0)
    rm.guest_write_u32(model + M.MASKS + 8, m2 or 0)
    return true
end

-- Root 4x4 matrix of a model (model + 0xb0), 16 u32 words.
function M.root_words(model)
    if type(model) ~= 'number' or model == 0 then return nil end
    local t = {}
    for k = 0, 15 do t[k + 1] = u32(model + M.ROOT_MATRIX + k * 4) end
    return t
end

function M.set_root_words(model, words)
    if type(model) ~= 'number' or model == 0 or type(words) ~= 'table' or #words < 16 then return false end
    for k = 0, 15 do rm.guest_write_u32(model + M.ROOT_MATRIX + k * 4, words[k + 1] or 0) end
    return true
end

-- Capture a model's root + kind-addressed joint matrices: {root={16 words}, joints={{kind=,index=,words={...}}, ...}}.
-- `joints` is ordered by kind ascending; stage models (no kind map) return an empty list. Safe on invalid models.
function M.skeleton(model)
    local sk = { root = {}, joints = {} }
    if type(model) ~= 'number' or model == 0 then return sk end
    sk.root = M.root_words(model) or {}
    local count, map, recs = u32(model + M.OFF.joint_count), u32(model + M.KIND_MAP), u32(model + M.OFF.joints)
    if count == 0 or count > 256 or map == 0 or recs == 0 then return sk end
    for kind = 0, 255 do
        local idx = M.kind_index(model, kind)
        if idx then
            local w = M.joint_words(model, idx)
            if w then sk.joints[#sk.joints + 1] = { kind = kind, index = idx, words = w } end
        end
    end
    return sk
end

-- Apply a captured skeleton to `model`: writes root (if present) and every kind whose kind map exists on the target.
-- Returns the number of joint matrices written (0 when the model has no matching kind map).
function M.apply_skeleton(model, sk)
    if type(model) ~= 'number' or model == 0 or type(sk) ~= 'table' then return 0 end
    if type(sk.root) == 'table' and #sk.root >= 16 then M.set_root_words(model, sk.root) end
    local count, map, recs = u32(model + M.OFF.joint_count), u32(model + M.KIND_MAP), u32(model + M.OFF.joints)
    if count == 0 or count > 256 or map == 0 or recs == 0 or type(sk.joints) ~= 'table' then return 0 end
    local n = 0
    for _, e in ipairs(sk.joints) do
        if type(e) == 'table' and type(e.words) == 'table' and #e.words >= 16 then
            if M.set_kind_words(model, e.kind, e.words) then n = n + 1 end
        end
    end
    return n
end

-- ---- plain joint-array skeleton (models WITHOUT the hunter kind map: extra/otomo/NPC models) ----
-- Palico/NPC/extra models keep only a joint array at +0x494 (stride 0xa0, world matrix at joint+0x10, translation at
-- +0x30); their +0x498 is not a kind map, so the kind-based skeleton()/apply_skeleton() do not apply. Use these:
--   local sk = model.plain_skeleton(real_model)      -- {root={16 words}, joints={{index=0,words={...}}, ...}}
--   model.shift_words(sk.root, 2, 0, 0); for _, e in ipairs(sk.joints) do model.shift_words(e.words, 2, 0, 0) end
--   model.apply_plain_skeleton(proxy_obj, sk)
function M.plain_skeleton(model)
    local sk = { root = {}, joints = {} }
    if type(model) ~= 'number' or model == 0 then return sk end
    sk.root = M.root_words(model) or {}
    local count = u32(model + M.OFF.joint_count)
    if count == 0 or count > M.MAX_JOINTS then return sk end
    for i = 0, count - 1 do
        local w = M.joint_words(model, i)
        if w then sk.joints[#sk.joints + 1] = { index = i, words = w } end
    end
    return sk
end
function M.apply_plain_skeleton(model, sk)
    if type(model) ~= 'number' or model == 0 or type(sk) ~= 'table' then return 0 end
    if type(sk.root) == 'table' and #sk.root >= 16 then M.set_root_words(model, sk.root) end
    if type(sk.joints) ~= 'table' then return 0 end
    local n = 0
    for _, e in ipairs(sk.joints) do
        if type(e) == 'table' and type(e.index) == 'number' and type(e.words) == 'table' and #e.words >= 16 then
            if M.set_joint_words(model, e.index, e.words) == 16 then n = n + 1 end
        end
    end
    return n
end

-- ---- actor/part model lookup (MHGU 1.4.0 globals; read-only helpers) ----
-- Hunter/actor model for a player slot 0..3 (from sPlayer + 0x1c + 4*slot), or nil.
function M.actor_for_slot(slot)
    if type(slot) ~= 'number' or slot < 0 or slot > 3 then return nil end
    local sp = u32(M.PLAYER_ADDR)
    if sp == 0 then return nil end
    local a = u32(sp + M.PLAYER_SLOT0 + 4 * slot)
    return a ~= 0 and a or nil
end
-- Local player slot 0..3 (from sGameContext + 0x30), or nil.
function M.local_slot()
    local gc = u32(M.GAME_CTX_ADDR)
    if gc == 0 then return nil end
    local s = u32(gc + M.GAME_LOCAL_SLOT)
    return s < 4 and s or nil
end
function M.actor_for_local()
    local s = M.local_slot()
    return s and M.actor_for_slot(s) or nil
end
-- Model objects of an actor: id 0 = the actor itself, ids 1..9 = actor+0x2384[] part models (deduplicated);
-- optional with_context=true adds M.context(model). Returns a list of {id=, model=, context=?}.
function M.actor_parts(actor, with_context)
    local out, seen = {}, {}
    if type(actor) ~= 'number' or actor == 0 then return out end
    local function add(id, obj)
        if obj == 0 or seen[obj] then return end
        seen[obj] = true
        local e = { id = id, model = obj }
        if with_context then e.context = M.context(obj) end
        out[#out + 1] = e
    end
    add(0, actor)
    for id = 1, 9 do add(id, u32(actor + M.ACTOR_PARTS + 4 * (id - 1))) end
    return out
end

-- Wrap the model draw: before(model, ctx) runs before the original (may return a token), after(model, ctx, token)
-- runs after it (so it can restore). Returns the hook handle.
function M.on_draw(opts)
    opts = opts or {}
    return rm.hook('game.model.draw', rm.AROUND, opts.priority or 0, function(call)
        local model = rm.call_arg(call, 0)
        local ctx = M.context(model)
        local saved = opts.before and opts.before(model, ctx) or nil
        rm.call_next(call)
        if opts.after then opts.after(model, ctx, saved) end
    end)
end

function M.before_draw(fn) return rm.hook('game.model.before_draw', rm.BEFORE, 0, fn) end
function M.after_draw(fn) return rm.hook('game.model.after_draw', rm.AFTER, 0, fn) end

return M
