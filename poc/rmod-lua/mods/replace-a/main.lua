local h, e = rm.hook("game.hit", rm.REPLACE, 0, function(call)
    local a0, a1, a2 = rm.call_arg(call, 0), rm.call_arg(call, 1), rm.call_arg(call, 2)
    rm.call_set_result(call, a0 * 100 + a1 * 10 + a2)
end)
if not h then error(e) end
