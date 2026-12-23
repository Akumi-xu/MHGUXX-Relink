rm.log("info", "oom about to allocate")
local t = {}
for i = 1, 100000 do
    t[i] = string.rep("x", 4096)
end
