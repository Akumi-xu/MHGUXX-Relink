rm.log("info", "bonus-round init")

local h1, e1 = rm.hook("game.hit", rm.BEFORE, 10, function(call)
    rm.call_set_arg(call, 2, rm.call_arg(call, 2) + 2)
end)
if not h1 then error(e1) end

local h2, e2 = rm.hook("game.hit", rm.AROUND, 10, function(call)
    rm.call_set_arg(call, 0, rm.call_arg(call, 0) + 10)
    rm.call_next(call)
    rm.call_set_result(call, rm.call_result(call) * 2)
end)
if not h2 then error(e2) end

local h3, e3 = rm.hook("game.hit", rm.AFTER, 10, function(call)
    rm.call_set_result(call, rm.call_result(call) + 5)
end)
if not h3 then error(e3) end
