-- Phase 2 example: subscribe to named-point events (game.hit / game.update) and host.frame.
local hits = 0
local function on_event(ev)
    if ev.name == 'game.hit' then
        hits = hits + 1
        rm.log('info', 'game.hit event #' .. hits)
    end
end
local e1, err = rm.event('game.hit', on_event)
if not e1 then error(err) end
local e2, err2 = rm.event('host.frame', on_event)
if not e2 then error(err2) end
local h, herr = rm.hook('game.update', rm.AROUND, 0, function(call)
    rm.call_next(call)
end)
if not h then error(herr) end
