// SDK sound notifications are observations, not an audio mixer. No OS device is opened.
struct Wave final : E::SoundData {
    uint32_t channels{}, rate{}, frames{};
    std::string path;
};
static std::string narrow19(const char16_t *path) {
    std::string s;
    if (!path) return {};
    while (*path) {
        if (*path > 127 || s.size() >= 95) return {};
        s.push_back(*path == u'\\' ? '/' : char(*path));
        ++path;
    }
    return s;
}
struct WaveLoader final : E::SoundLoader {
    E::FileInterfaceRef io;
    explicit WaveLoader(E::FileInterfaceRef f) : io(std::move(f)) {}
    E::SoundDataRef Load(const char16_t *path) override {
        auto s = narrow19(path);
        auto r = io->OpenRead(path);
        if (!r || s.empty()) return nullptr;
        auto n = r->GetLength();
        unsigned char a[44]{};
        if (n <= 44 || n > 4194304 || r->Read(a, sizeof a) != sizeof a) return nullptr;
        auto u16 = [&](int o) { return uint32_t(a[o]) | (uint32_t(a[o + 1]) << 8); };
        auto u32 = [&](int o) { return u16(o) | (u16(o + 2) << 16); };
        const auto ch = u16(22), hz = u32(24), align = u16(32);
        if (memcmp(a, "RIFF", 4) || memcmp(a + 8, "WAVEfmt ", 8) || memcmp(a + 36, "data", 4) ||
            u32(4) + 8 != n || u32(16) != 16 || u16(20) != 1 || !(ch == 1 || ch == 2) || u16(34) != 16 ||
            align != ch * 2 || u32(28) != hz * align || hz < 8000 || hz > 96000 || u32(40) != n - 44 ||
            (n - 44) % align)
            return nullptr;
        auto w = E::MakeRefPtr<Wave>();
        w->channels = ch;
        w->rate = hz;
        w->frames = uint32_t(n - 44) / align;
        w->path = s;
        return w;
    }
    void Unload(E::SoundDataRef) override {}
};
struct Cues final : E::SoundPlayer {
    E::SoundHandle Play(E::SoundTag, const InstanceParameter &a) override {
        // Warmup handles have no cookie and can never emit to a plugin.
        if (!a.UserData || !a.Data) return nullptr;
        auto id = *static_cast<const uint64_t *>(a.UserData);
        const auto &w = *static_cast<const Wave *>(a.Data.Get());
        auto &m = mail();
        std::lock_guard<std::mutex> lock(m.mu);
        auto slot = find(m, id);
        if (!slot || slot->stop || m.status != F8_READY) return nullptr;
        auto *q = events(m, slot->owner);
        if (!q) return nullptr;
        if (q->pending == q->cues.size()) {
            ++q->lost;
            return nullptr;
        }
        auto &e = q->cues[(q->head + q->pending) % q->cues.size()];
        e = {};
        e.bytes = sizeof(e);
        e.key = slot->key;
        e.id = id;
        e.rate = w.rate;
        e.frames = w.frames;
        e.channels = w.channels;
        e.spatial = a.Mode3D ? 1 : 0;
        e.volume = a.Volume;
        e.pitch = a.Pitch;
        e.pan = a.Pan;
        e.distance = a.Distance;
        e.x = a.Position.X;
        e.y = a.Position.Y;
        e.z = a.Position.Z;
        std::memcpy(e.resource, w.path.c_str(), w.path.size() + 1);
        if (e.resource[0] == 'g' && e.resource[2] == '/') e.resource[1] = char('0' + slot->key);
        ++q->pending;
        ++q->posted;
        EFK_LOG("cue id=%llu key=%u file=%s frames=%u rate=%u output=event", (unsigned long long)e.id, e.key,
                e.resource, e.frames, e.rate);
        return nullptr;
    }
    void Stop(E::SoundHandle, E::SoundTag) override {}
    void Pause(E::SoundHandle, E::SoundTag, bool) override {}
    bool CheckPlaying(E::SoundHandle, E::SoundTag) override { return false; }
    void StopTag(E::SoundTag) override {}
    void PauseTag(E::SoundTag, bool) override {}
    bool CheckPlayingTag(E::SoundTag) override { return false; }
    void StopAll() override {}
};
static bool curveOK(E::CurveRef c) {
    if (!c || !c->GetIsValid() || c->GetLength() <= 1.e-6f || !std::isfinite(c->GetLength())) return false;
    const auto n = c->GetControllPointCount(), k = c->GetKnotCount(), d = c->GetOrder();
    if (n < 2 || n > 1024 || d < 1 || d > 8 || d >= n || k != n + d || c->GetStep() > 65536 ||
        c->GetKnotValue(0) != 0 || c->GetKnotValue(k - 1) <= 0)
        return false;
    for (int i = 0; i < n; ++i) {
        auto p = c->GetControllPoint(i);
        if (!(p.W > 0 && p.W <= 1.e6 && std::abs(p.X) <= 1.e6 && std::abs(p.Y) <= 1.e6 &&
              std::abs(p.Z) <= 1.e6))
            return false;
    }
    for (int i = 1; i < k; ++i)
        if (!(c->GetKnotValue(i) >= c->GetKnotValue(i - 1) && c->GetKnotValue(i) <= 1.e6)) return false;
    return true;
}
