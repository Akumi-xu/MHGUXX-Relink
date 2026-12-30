// Pure descriptor inspection at preload. A null GPU resource is a supported SDK path.
// Reparse only requested entries into a private candidate before publishing them.
struct Demand final : E::GpuParticleFactory {
    static constexpr uint32_t MaxEmitters = GpuCost::MaxEmitters, MaxParticles = GpuCost::MaxParticles,
                              MaxTrails = GpuCost::MaxTrails;
    struct Plan {
        uint32_t nodes{}, trails{}, models{}, particles{}, points{}, modelEnd{};
        bool bad{};
        bool same(const Plan &p) const {
            return nodes == p.nodes && trails == p.trails && models == p.models && particles == p.particles &&
                   points == p.points && modelEnd == p.modelEnd && !bad && !p.bad;
        }
    };
    std::array<Plan, F8_MAX_EFFECTS> plans{};
    std::array<bool, F8_MAX_EFFECTS> ready{};
    E::GpuParticleFactoryRef real;
    Plan scan;
    bool armed{};
    uint32_t activated{}, dispatchFrames{};
    E::GpuParticles::ResourceRef CreateResource(const E::GpuParticles::ParamSet &p,
                                                const E::Effect *owner) override {
        using Shape = E::GpuParticles::RenderShapeT;
        auto &a = scan;
        const double n = std::round(double(p.Basic.LifeTime[0]) * p.Basic.EmitPerFrame);
        const auto len = p.RenderShape.Data;
        const auto shape = p.RenderShape.Type;
        if (++a.nodes > MaxEmitters || !std::isfinite(n) || n < 1 || n > 2147483647. ||
            p.Basic.EmitPerFrame < 1 || p.Basic.EmitCount == 0 || p.Basic.EmitCount < -1 ||
            (shape == Shape::Trail && (!len || len > 255)) || (shape == Shape::Model && len >= 65536) ||
            (shape != Shape::Model && shape != Shape::Trail && shape != Shape::Sprite)) {
            a.bad = true;
            return nullptr;
        }
        const uint32_t count = (std::min(uint32_t(n), uint32_t(p.Basic.EmitCount)) + 255u) & ~255u;
        if (count > MaxParticles - a.particles) {
            a.bad = true;
            return nullptr;
        }
        a.particles += count;
        if (shape == Shape::Trail) {
            a.trails++;
            a.points += count * len;
        }
        if (shape == Shape::Model) {
            a.models++;
            a.modelEnd = std::max(a.modelEnd, len + 1u);
        }
        if (a.points > MaxTrails) a.bad = true;
        if (!armed || a.bad) return nullptr;
        auto r = real->CreateResource(p, owner);
        if (!r) a.bad = true;
        return r;
    }
};
