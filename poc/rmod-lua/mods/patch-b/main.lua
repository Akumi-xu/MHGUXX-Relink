local h, e = rm.patch_add(0x101, "XC", "b")
if not h then error(e) end
local ev, ee = rm.event("host.test.remove.patch-b", function() rm.patch_remove(h) end)
if not ev then error(ee) end
