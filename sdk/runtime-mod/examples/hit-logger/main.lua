-- Hook example: wraps the hit dispatch (game.hit) without replacing the port's hitsync detour or Forge's hooks.
-- BEFORE may change arguments; AROUND calls rm.call_next(call) once (later calls return the cached result); AFTER
-- runs even when an AROUND handler short-circuits. The port's hitsync detour still runs (AROUND wraps it).
local logged = 0
local function note(phase, call)
    if logged >= 5 then return end
    logged = logged + 1
    rm.log('info', string.format('%s: r0=%d r1=%d r2=%d', phase,
        rm.call_arg(call, 0), rm.call_arg(call, 1), rm.call_arg(call, 2)))
end

local before, err = rm.hook('game.hit', rm.BEFORE, 0, function(call)
    note('hit before', call)
end)
if not before then error(err) end

local around, err2 = rm.hook('game.hit', rm.AROUND, -10, function(call)
    rm.call_next(call)
    note('hit around', call)
end)
if not around then error(err2) end

local after, err3 = rm.hook('game.hit', rm.AFTER, 0, function(call)
    note('hit after', call)
end)
if not after then error(err3) end

rm.log('info', 'hit-logger installed ' .. tostring(rm.api_version()) .. ' hooks')
