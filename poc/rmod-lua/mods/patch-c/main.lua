local h, e = rm.patch_add(0x100, "A", "c")
if not h then error(e) end
local ev, ee = rm.event("host.test.remove.patch-c", function() rm.patch_remove(h) end)
if not ev then error(ee) end
