-- Lua AROUND hook at game.reaction.rank for the real-game hook-latency benchmark.
local h, e = rm.hook('game.reaction.rank', rm.AROUND, 0, function(call)
    rm.call_next(call)
end)
if not h then error(e) end
