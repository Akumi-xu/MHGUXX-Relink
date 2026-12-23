local h1, e1 = rm.hook("game.hit", rm.AROUND, 100, function(call)
    -- intentionally does not call rm.call_next: skips inner handlers + original
    rm.call_set_result(call, 999)
end)
if not h1 then error(e1) end
local h2, e2 = rm.hook("game.hit", rm.AFTER, 20, function(call)
    rm.call_set_result(call, rm.call_result(call) + 7)
end)
if not h2 then error(e2) end
