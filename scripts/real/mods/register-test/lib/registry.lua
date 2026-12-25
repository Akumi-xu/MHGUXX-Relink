-- Layer: L1 MHGU Gameplay Framework (declarative registry). Depends only on the L0 rm.* host API.
-- Runtime Mods MHGU registration registry (core, pure Lua).
--
-- This is the small "registry" half of the modding facade (see lib/mhgu.lua):
--   * namespaced IDs:        <namespace>:<path>   (namespace = mod id; like Minecraft ResourceLocation)
--   * typed registries:      weapon / style / setting / hud / recipe / item / equipment / effect / trait /
--                            monster / quest / map / locale / asset / command
--   * lifecycle:             define(...) while open -> resolve()/finalize() (validation, cross-refs, host apply)
--                            -> get/all/entries (frozen). Late define() is rejected.
--   * duplicate IDs and malformed IDs fail immediately with a clear message (fail fast, like a mod loading against a
--     frozen Minecraft registry).
--
-- The game values live in MHGU's own tables/hooks/menus, not in an engine registry, so mhgu.lua maps these entries onto
-- Runtime Mods host primitives (content.lua hooks, patch/memory, native HUD, settings, events). This file only owns
-- identity, ordering, validation state and the ready/frozen lifecycle; it has no dependency on rm.* so it can also be
-- unit-tested outside the game.
local Registry = {}
Registry.__index = Registry

local ID_PATTERN = "^([a-z0-9_][a-z0-9_%-%.]*):([a-z0-9_][a-z0-9_%-%./]*)$"
local MAX_ID_LEN = 96

local function fail(fmt, ...)
    error(string.format(fmt, ...), 0)
end

local function is_array(t)
    local n = 0
    for _ in pairs(t) do n = n + 1 end
    return n >= 1 and t[1] ~= nil and n == #t
end

-- Split a namespaced ID. Returns namespace, path or nil + reason.
function Registry.split_id(id)
    if type(id) ~= "string" then return nil, "id must be a string (namespace:path)" end
    if #id == 0 or #id > MAX_ID_LEN then return nil, "id must be 1.." .. MAX_ID_LEN .. " bytes" end
    local ns, path = id:match(ID_PATTERN)
    if not ns then return nil, "invalid namespaced id '" .. id .. "' (expected <mod-id>:<path>, lowercase [a-z0-9_.-]/[a-z0-9_./-])" end
    return ns, path
end

function Registry.new(opts)
    opts = opts or {}
    local kinds = {}
    for kind, spec in pairs(opts.kinds or {}) do kinds[kind] = spec or {} end
    return setmetatable({
        kinds = kinds,
        entries = {},      -- key "kind/id" -> entry
        by_kind = {},      -- kind -> array of entries in definition order
        order = {},        -- array of entries in definition order
        alloc = {},        -- kind -> { [numeric] = true } reserved numeric IDs
        ready_hooks = {},
        state = "open",    -- open -> resolving -> frozen
        errors = {},
        log = opts.log,    -- optional function(level, message)
    }, Registry)
end

function Registry:has_kind(kind)
    return self.kinds[kind] ~= nil
end

-- Define an entry. `def` is stored as-is (mhgu.lua applies defaults/validation in on_resolve hooks).
function Registry:define(kind, id, def)
    if self.state ~= "open" then
        fail("registry is %s: cannot define '%s' (%s) after resolve/finalize", self.state, tostring(id), tostring(kind))
    end
    local spec = self.kinds[kind]
    if not spec then fail("unknown registry kind '%s'", tostring(kind)) end
    local ns, path = Registry.split_id(id)
    if not ns then fail("%s: %s", tostring(kind), tostring(path)) end
    local key = kind .. "/" .. id
    if self.entries[key] then
        fail("duplicate registration '%s' in registry '%s'", id, kind)
    end
    if type(def) ~= "table" then fail("registration '%s' (%s): definition must be a table", id, kind) end
    for _, field in ipairs(spec.required or {}) do
        if def[field] == nil then
            fail("registration '%s' (%s): missing required field '%s'", id, kind, field)
        end
    end
    if spec.fields then
        for field in pairs(def) do
            if not spec.fields[field] and not (spec.extra or {})[field] then
                fail("registration '%s' (%s): unknown field '%s'", id, kind, tostring(field))
            end
        end
    end
    local entry = {
        kind = kind, id = id, namespace = ns, path = path, key = key,
        def = def, state = "defined", values = {},
    }
    self.entries[key] = entry
    self.order[#self.order + 1] = entry
    local list = self.by_kind[kind]
    if not list then list = {}; self.by_kind[kind] = list end
    list[#list + 1] = entry
    return entry
end

function Registry:get(kind, id)
    return self.entries[kind .. "/" .. tostring(id)]
end

function Registry:entries_of(kind)
    return self.by_kind[kind] or {}
end

function Registry:all()
    return self.order
end

function Registry:on_ready(fn)
    if type(fn) ~= "function" then fail("on_ready expects a function") end
    if self.state ~= "open" then fail("on_ready must be called before finalize") end
    self.ready_hooks[#self.ready_hooks + 1] = fn
end

-- Reserve a numeric ID for a kind (for example a custom weapon piece ID). `preferred` is honoured if free.
function Registry:alloc_numeric(kind, first, last, preferred)
    first, last = math.floor(first), math.floor(last)
    local used = self.alloc[kind]
    if not used then used = {}; self.alloc[kind] = used end
    if preferred ~= nil then
        preferred = math.floor(preferred)
        if preferred < 0 or preferred > 0xffff then fail("%s: numeric id %d out of range 0..65535", kind, preferred) end
        if used[preferred] then fail("%s: numeric id %d (0x%x) is already allocated by another registration", kind, preferred, preferred) end
        used[preferred] = true
        return preferred
    end
    for n = first, last do
        if not used[n] then used[n] = true; return n end
    end
    fail("%s: numeric id range 0x%x..0x%x is exhausted", kind, first, last)
end

function Registry:reserve_numeric(kind, n)
    local used = self.alloc[kind]
    if not used then used = {}; self.alloc[kind] = used end
    n = math.floor(n)
    if used[n] then fail("%s: numeric id %d is already allocated", kind, n) end
    used[n] = true
    return n
end

-- Run resolvers/validators and ready hooks, then freeze. `resolvers` is an array of function(registry) that may
-- mutate entry.values (never the raw def) and may add errors through registry:error().
function Registry:resolve(resolvers)
    if self.state ~= "open" then fail("registry can only be resolved once") end
    self.state = "resolving"
    for _, fn in ipairs(resolvers or {}) do fn(self) end
    if #self.errors > 0 then
        local msg = "registration failed:\n  - " .. table.concat(self.errors, "\n  - ")
        self.state = "open" -- allow the caller to inspect errors / retry in tests
        error(msg, 0)
    end
    for _, entry in ipairs(self.order) do entry.state = "ready" end
    self.state = "frozen"
    return self
end

-- Run on_ready hooks (called by mhgu.finalize after host apply so callbacks can use registered handles).
function Registry:run_ready()
    for _, fn in ipairs(self.ready_hooks) do fn(self) end
    self.ready_hooks = {}
    return self
end

function Registry:error(fmt, ...)
    local msg = string.format(fmt, ...)
    if self.log then pcall(self.log, "error", msg) end
    self.errors[#self.errors + 1] = msg
    return nil, msg
end

return Registry
