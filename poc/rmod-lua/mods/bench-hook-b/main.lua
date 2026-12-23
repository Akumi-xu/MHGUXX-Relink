local h, e = rm.hook("game.hit", rm.AROUND, 1, function(call)
    rm.call_next(call)
    rm.call_set_result(call, rm.call_result(call) + 2)
end)
if not h then error(e) end
