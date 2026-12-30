#pragma once
#include <cstdint>
namespace relink_efk {
// Reservations are per instance, even when the SDK resource is shared.
// Only the render owner publishes a plan, only under the mailbox lock.
struct GpuCost {
    static constexpr uint32_t MaxEmitters = 16, MaxParticles = 8192, MaxTrails = 65536;
    uint32_t nodes{}, particles{}, points{};
    template <class Plan> static GpuCost from(const Plan &p) { return {p.nodes, p.particles, p.points}; }
    bool consume(const GpuCost &cost) {
        if (cost.nodes > nodes || cost.particles > particles || cost.points > points) return false;
        nodes -= cost.nodes;
        particles -= cost.particles;
        points -= cost.points;
        return true;
    }
};
// Caller holds the mailbox lock. A stopped/paused/tailing slot still owns
// its reservation until retired. Never consult render-side SDK objects here.
template <class Costs, class Slots>
static bool gpuFits(bool compute, const Costs &plans, const Slots &slots, uint32_t key) {
    if (key >= plans.size()) return false;
    const auto &add = plans[key];
    if (!add.nodes) return !add.particles && !add.points;
    if (!compute) return false;
    GpuCost left{GpuCost::MaxEmitters, GpuCost::MaxParticles, GpuCost::MaxTrails};
    for (const auto &s : slots)
        if (s.id) {
            if (s.key >= plans.size() || !left.consume(plans[s.key])) return false;
        }
    return left.consume(add);
}
} // namespace relink_efk
