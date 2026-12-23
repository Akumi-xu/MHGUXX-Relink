local h, e = rm.hook("game.hit", rm.AROUND, 5, function(call)
    error("deliberate failure before call_next")
end)
if not h then error(e) end
