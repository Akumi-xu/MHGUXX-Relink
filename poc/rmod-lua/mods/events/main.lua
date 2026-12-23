local h, e = rm.event("host.frame", function(ev)
    rm.notify("events", "frame:" .. tostring(ev.name))
end)
if not h then error(e) end
