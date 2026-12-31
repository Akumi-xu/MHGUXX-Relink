// Host-only state machine test. No GPU, SDK, game files, or real effect required.
#include "effects/mailbox.inc"
#include <cassert>
#include <limits>

// This test uses a synthetic EFKE envelope. Never pass it to a renderer.
// Material parsing belongs to the optional SDK translation unit.
namespace relink_efk {
static bool materialPairs(const Pack &pack) {
    return pack.files.size() == 1 && pack.files.count("g0/test.efkefc");
}
} // namespace relink_efk

int main() {
    const auto *fx = rm_native_effects_v1();
    static_assert(sizeof(RmNativeEffectsV1) == 8 + 17 * sizeof(void (*)()), "v1 ABI changed");
    assert(fx && fx->size == sizeof(*fx) && fx->abi == 1 && fx == rm_native_effects_v1());
    assert(fx->bank == fxlab8_bank && fx->status == fxlab8_status && fx->tick == fxlab8_tick);
    assert(fx->play == fxlab8_play && fx->edit == fxlab8_edit && fx->poll == fxlab8_poll);
    assert(fx->release == fxlab8_release && fx->dependency == fxlab19_dependency && fx->cue == fxlab19_cue);
    assert(fx->play_inputs == fxlab20_play && fx->inputs == fxlab20_inputs && fx->trigger == fxlab20_trigger);
    assert(fx->clients == fxlab21_get && fx->staging == fxlab22_get && fx->play_tinted == fxlab25_play);
    assert(fx->transform == fxlab30_transform && fx->bank_gpu == fxlab67_bank);
    assert(fx->status() == F8_EMPTY && !scene_effects_pending());
    assert(fx->release() < 0);
    F21Api api{};
    api.bytes = sizeof(api);
    assert(fx->clients(&api) < 0);
    api.abi = 1;
    assert(fx->clients(&api) == 0 && api.open() == 0);
    uint8_t bytes[32] = {'E', 'F', 'K', 'E', 0, 0,   0,   0,   'B', 'I', 'N',
                         '_', 16,  0,   0,   0, 'S', 'K', 'F', 'E', 18,  7};
    F8Asset asset{0, 1, "../test.efkefc", bytes, sizeof(bytes)};
    assert(fxlab8_bank(&asset, 1) == -3);
    asset.name = "test.efkefc";
    assert(fxlab67_bank(&asset, 1, 2) == -7);
    assert(fx->bank(&asset, 1) == 0 && scene_effects_pending());
    assert(fxlab8_bank(&asset, 1) < 0);
    bytes[0] = 0;
    auto &m = relink_efk::mail();
    assert(m.pack.files.at("g0/test.efkefc")[0] == 'E');

    F8Frame camera{};
    camera.bytes = sizeof(camera);
    assert(fxlab8_tick(&camera) < 0);
    camera.forward[2] = -1;
    camera.up[1] = 1;
    camera.nearZ = .1f;
    camera.farZ = 100;
    camera.sx = camera.sy = 1;
    camera.age = 2;
    assert(fxlab8_tick(&camera) == 0);
    camera.age = 1;
    assert(fxlab8_tick(&camera) < 0);
    F8Pose pose{0, 0, 0, 0, 1, 1, 1};
    assert(!fxlab8_play(0, 0, &pose));
    m.status = F8_READY; // Simulate completion of render-thread priming.
    uint64_t a = api.open(), b = api.open();
    assert(a && b && a != b);
    assert(api.bind(a, 0, 0) == 0);
    assert(api.bind(b, 0, 1) < 0);
    const auto id = api.play(a, 0, 7, &pose, nullptr);
    assert(id && !api.play(b, 0, 7, &pose, nullptr));
    F8Query q{};
    assert(api.edit(b, id, F8_STOP, nullptr) < 0 && fxlab8_poll(id, &q) < 0);
    assert(api.edit(a, id, F8_PAUSE, nullptr) == 0);
    assert(api.poll(a, id, &q) == 0 && q.paused);
    assert(api.edit(a, id, F8_RESUME, nullptr) == 0);
    assert(api.poll(a, id, &q) == 0 && !q.paused);
    pose.x = std::numeric_limits<float>::quiet_NaN();
    assert(api.edit(a, id, F8_MOVE, &pose) < 0);
    assert(api.edit(a, id, F8_TAIL, nullptr) == 0);
    assert(api.trigger(a, id, 0) < 0);
    assert(fx->release() < 0);
    assert(api.close(a) == 0 && api.poll(a, id, &q) < 0);
    assert(relink_efk::find(m, id)->stop);
    assert(api.close(b) == 0);
    assert(fx->release() == 0 && fxlab8_status() == F8_DRAIN);
    std::puts("PASS effects: inputs, ownership, pause/resume, tail, close and drain");
}
