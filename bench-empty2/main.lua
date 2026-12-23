local h,e=rm.hook('game.hit', rm.BEFORE, 0, function(call) end)
if not h then error(e) end
