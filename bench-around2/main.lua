local h,e=rm.hook('game.hit', rm.AROUND, 0, function(call) rm.call_next(call) end)
if not h then error(e) end
