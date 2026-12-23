rm.log("info", "hit-info init")

local a, e = rm.setting_bool{ id = "show_damage", page = "mods", key = "show_damage",
    label = "Show damage numbers", help = "Show the damage each hit dealt above the monster.", default = true }
if not a then error("setting_bool: " .. tostring(e)) end
local b, e2 = rm.setting_choice{ id = "style", page = "mods", key = "style",
    label = "Damage style", help = "Compact or full damage readout.",
    choices = { "Compact", "Full" }, default = "Compact" }
if not b then error("setting_choice: " .. tostring(e2)) end
assert(rm.config_get_bool("show_damage") == true)
assert(rm.config_get_choice("style") == "Compact")

local ev, e3 = rm.event("host.settings_save", function(ev)
    rm.notify("Hit Info", "settings saved")
end)
if not ev then error("event: " .. tostring(e3)) end

local h1, e4 = rm.hook("game.hit", rm.BEFORE, 0, function(call)
    rm.call_set_arg(call, 2, rm.call_arg(call, 2) + 1)
end)
if not h1 then error("before hook: " .. tostring(e4)) end

local h2, e5 = rm.hook("game.hit", rm.AROUND, 0, function(call)
    local def = rm.call_arg(call, 1)
    rm.call_next(call)
    rm.call_next(call) -- second call must return the cached result, not re-run the original
    if def ~= 0 then rm.call_set_result(call, rm.call_result(call) + 1) end
end)
if not h2 then error("around hook: " .. tostring(e5)) end

local h3, e6 = rm.hook("game.hit", rm.AFTER, 0, function(call)
    rm.call_set_result(call, rm.call_result(call) + 1)
end)
if not h3 then error("after hook: " .. tostring(e6)) end

local gv, ge = rm.guest_read_u32(0)
if type(gv) ~= "number" then error("guest read: " .. tostring(ge)) end
