function bench_logic(n)
    local sum = 0
    for i = 1, n do
        local x = (i * 1103 + 12345) % 1000003
        if x % 3 == 0 then
            sum = sum + x
        else
            sum = sum - 1
        end
    end
    return sum
end
