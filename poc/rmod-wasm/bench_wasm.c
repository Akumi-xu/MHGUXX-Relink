typedef unsigned int u32;
typedef long long s64;
__attribute__((export_name("bench_logic")))
s64 bench_logic(int n) {
    s64 sum = 0;
    for (u32 i = 1; i <= (u32)n; i++) {
        u32 x = (i * 1103u + 12345u) % 1000003u;
        if (x % 3u == 0) sum += x;
        else sum -= 1;
    }
    return sum;
}
