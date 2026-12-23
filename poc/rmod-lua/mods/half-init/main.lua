local s, se = rm.setting_bool{ id = "ephemeral", label = "Ephemeral" }
if not s then error(se) end
local h, he = rm.hook("game.hit", rm.BEFORE, 0, function(call) rm.call_set_arg(call, 3, 1) end)
if not h then error(he) end
error("abort after register")
