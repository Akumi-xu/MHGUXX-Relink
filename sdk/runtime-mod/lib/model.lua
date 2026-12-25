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
M.float_from_u32 = fdec
M.u32_from_float = fenc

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
