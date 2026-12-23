-- Standalone Lua/LuaJIT benchmark of the same workload as the PoC benchmark.
-- n<=2,000,000: exact in Lua 5.4 integers and LuaJIT doubles; checksum 333334311957 at n=2,000,000.
local n = tonumber(arg and arg[1] or 2000000)
local function bench_logic(n)
    local sum = 0
    for i = 1, n do
        local x = (i * 1103 + 12345) % 1000003
        if x % 3 == 0 then sum = sum + x else sum = sum - 1 end
    end
    return sum
end
local t0 = os.clock()
local sum = bench_logic(n)
local t1 = os.clock()
print(string.format("n=%d sum=%d cpu=%.3f ms  %.2f ns/iter", n, sum, (t1-t0)*1000, (t1-t0)*1e9/n))
