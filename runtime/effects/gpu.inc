// GPU timestamps become available only after the host has retired this submission.
// Measure intervals on the original graphics queue. Never wait or reset an in-flight query.
struct ClockGPU {
    VkQueryPool pool{};
    double ns = 0;
    uint64_t mask = 0;
    struct Group {
        uint64_t seq = 0;
        int key = 0;
        unsigned ms = 0, reads = 0;
        double cpu = 0;
    };
    std::array<Group, 4> live{};
    unsigned ready = 0, miss = 0;
    void init(const SceneEffectsTarget &t) {
        uint32_t n = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(t.physical, &n, nullptr);
        if (n <= t.family) return;
        std::vector<VkQueueFamilyProperties> q(n);
        vkGetPhysicalDeviceQueueFamilyProperties(t.physical, &n, q.data());
        uint32_t bits = q[t.family].timestampValidBits;
        VkPhysicalDeviceProperties p{};
        vkGetPhysicalDeviceProperties(t.physical, &p);
        ns = p.limits.timestampPeriod;
        if (!bits || ns <= 0) return;
        mask = bits == 64 ? ~uint64_t(0) : (uint64_t(1) << bits) - 1;
        VkQueryPoolCreateInfo c{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        c.queryType = VK_QUERY_TYPE_TIMESTAMP;
        c.queryCount = 12;
        if (vkCreateQueryPool(t.dev, &c, nullptr, &pool) != VK_SUCCESS) {
            pool = {};
            return;
        }
        EFK_LOG("GPU clock bits=%u periodNS=%.6f", bits, ns);
    }
    void collect(VkDevice device, uint64_t completed) {
        if (!pool) return;
        for (unsigned i = 0; i < live.size(); ++i) {
            auto &s = live[i];
            if (!s.seq || s.seq > completed) continue;
            uint64_t t[3]{};
            auto rc = vkGetQueryPoolResults(device, pool, i * 3, 3, sizeof(t), t, sizeof(uint64_t),
                                            VK_QUERY_RESULT_64_BIT);
            if (rc == VK_SUCCESS) {
                auto span = [&](int a, int b) { return double((t[b] - t[a]) & mask) * ns / 1000.; };
                EFK_LOG("GPU sample seq=%llu key=%d msaa=%u mask=%u copyUs=%.3f passUs=%.3f totalUs=%.3f "
                        "cpuUs=%.3f",
                        (unsigned long long)s.seq, s.key, s.ms, s.reads, span(0, 1), span(1, 2), span(0, 2),
                        s.cpu);
                ++ready;
            } else
                ++miss;
            s = {};
        }
    }
    void start(const SceneEffectsTarget &t, unsigned i, int key, unsigned reads) {
        if (!pool) return;
        EFK_REQUIRE(!live[i].seq);
        live[i] = {t.seq, key, t.samples, reads, 0};
        vkCmdResetQueryPool(t.cmd, pool, i * 3, 3);
        vkCmdWriteTimestamp(t.cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, pool, i * 3);
    }
    void stamp(const SceneEffectsTarget &t, unsigned i, unsigned mark) {
        if (pool) vkCmdWriteTimestamp(t.cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, pool, 3 * i + mark);
    }
    void close(VkDevice dev) {
        if (!pool) return;
        collect(dev, UINT64_MAX);
        vkDestroyQueryPool(dev, pool, nullptr);
        pool = {};
        EFK_LOG("GPU retired=%u unavailable=%u", ready, miss);
    }
};
