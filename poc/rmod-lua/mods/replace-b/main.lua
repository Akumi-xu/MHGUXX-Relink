local h, e = rm.hook("game.hit", rm.REPLACE, 0, function(call)
    rm.call_set_result(call, 1)
end)
if not h then
    rm.log("info", "replace rejected as expected: " .. tostring(e))
    rm.notify("replace-b", tostring(e))
end
