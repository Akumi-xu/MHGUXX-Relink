// Member functions of Stage. Only the render thread mutates Pack::files and SDK resources.
std::array<uint64_t, F8_MAX_EFFECTS> externalUse{};
void forget22(uint32_t k, uint64_t ticket) {
    auto &p = mail().pack;
    const auto prefix = "h" + std::to_string(ticket) + "/";
    for (auto it = p.files.begin(); it != p.files.end();) {
        if (!it->first.compare(0, prefix.size(), prefix))
            it = p.files.erase(it);
        else
            ++it;
    }
    p.entry[k].clear();
    effects[k].Reset();
    canonical[k] = k;
    inputs[k] = 0;
    demand->ready[k] = false;
    demand->plans[k] = {};
    demand->armed = false;
    externalUse[k] = 0;
}
void hot22(uint64_t completed) {
    auto &m = mail();
    uint32_t free = F8_MAX_EFFECTS;
    std::array<uint64_t, F8_MAX_EFFECTS> drop{};
    Incoming in{};
    bool pending = false;
    {
        std::lock_guard<std::mutex> l(m.mu);
        if (m.status != F8_READY) return;
        for (uint32_t k = m.pack.groups; k < F8_MAX_EFFECTS; ++k) {
            auto &b = m.external[k];
            if (b.ticket) {
                auto *c = client(m, b.owner);
                if (c && std::find(c->routes.begin(), c->routes.end(), k) != c->routes.end()) continue;
                if (std::any_of(m.slots.begin(), m.slots.end(),
                                [k](const Slot &s) { return s.id && s.key == k; }))
                    continue;
                if (externalUse[k] > completed) continue;
                drop[k] = b.ticket;
                m.bankBytes -= b.bytes;
                m.bankFiles -= b.files;
                EFK_LOG("hot reclaimed ticket=%llu key=%u last=%llu completed=%llu bytes=%zu",
                        (unsigned long long)b.ticket, k, (unsigned long long)externalUse[k],
                        (unsigned long long)completed, b.bytes);
                b = {};
                m.blocked[k] = 0;
                m.costs[k] = {};
                pending = true;
            }
            if (free == F8_MAX_EFFECTS) free = k;
        }
        if (m.busy && m.job.ticket) {
            if (client(m, m.job.owner)) {
                in = std::move(m.job);
                pending = true;
            } else {
                EFK_LOG("hot cancelled ticket=%llu", (unsigned long long)m.job.ticket);
                m.busy = false;
            }
            m.job = Incoming{};
        }
    }
    if (!pending) return;
    QueueLock guard;
    for (uint32_t k = 0; k < F8_MAX_EFFECTS; ++k)
        if (drop[k]) forget22(k, drop[k]);
    if (!in.ticket) return;
    const auto k = free;
    int status = -20;
    if (k < F8_MAX_EFFECTS) {
        try {
            // Stable paths in the original bank. Fresh generations get distinct SDK cache keys.
            const auto prefix = "h" + std::to_string(in.ticket) + "/";
            auto &pack = m.pack;
            canonical[k] = k;
            pack.entry[k] = prefix + in.pack.entry[0].substr(3);
            for (auto &f : in.pack.files) {
                auto inserted = pack.files.emplace(prefix + f.first.substr(3), std::move(f.second));
                EFK_REQUIRE(inserted.second);
            }
            read(k, false);
            status = effects[k] ? 1 : -21;
        } catch (const std::exception &e) {
            EFK_LOG("hot validation ticket=%llu reason=%s", (unsigned long long)in.ticket, e.what());
            status = -22;
        } catch (...) {
            status = -23;
        }
    }
    {
        std::lock_guard<std::mutex> l(m.mu);
        auto *c = client(m, in.owner);
        if (!c || c->ticket != in.ticket || m.status != F8_READY) status = -24;
        if (status == 1) {
            m.costs[k] = GpuCost::from(demand->plans[k]);
            m.external[k] = {in.ticket, in.owner, in.bytes, in.pack.files.size()};
            m.bankBytes += in.bytes;
            m.bankFiles += in.pack.files.size();
            c->routes[in.port] = k;
            c->destination = k;
        } else if (k < F8_MAX_EFFECTS)
            m.blocked[k] = 0;
        if (c && c->ticket == in.ticket) c->answer = status;
        EFK_LOG("hot %s ticket=%llu owner=%llu port=%u key=%u status=%d bytes=%zu",
                status == 1 ? "commit" : "rollback", (unsigned long long)in.ticket,
                (unsigned long long)in.owner, in.port, k, status, in.bytes);
        m.busy = false;
    }
    if (status != 1 && k < F8_MAX_EFFECTS) forget22(k, in.ticket);
}
