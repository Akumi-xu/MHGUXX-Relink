local function denied(name, a, b)
    if a ~= nil or type(b) ~= "string" then
        error(name .. " was not denied (got " .. type(a) .. ", " .. type(b) .. ")")
    end
end
denied("hook", rm.hook("game.hit", rm.AROUND, 0, function() end))
denied("setting", rm.setting_bool{ id = "x", label = "X" })
denied("guest", rm.guest_read_u32(0))
denied("patch", rm.patch_add(0x100, "A"))
denied("event", rm.event("host.frame", function() end))
rm.log("info", "bad-perm: all sensitive calls denied")
