// Host-only Vulkan handoff. Views, sources and resolve are valid for this callback only.
// Never expose this struct to mods. The render owner holds the Vulkan lock, not the queue lock.
// Color = bit 0, depth = bit 1. A missing source is not readable. Record returns zero if unchanged.
#pragma once
#include <stdint.h>
#include <vulkan/vulkan.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct SceneEffectsTarget {
    VkPhysicalDevice physical;
    VkDevice dev;
    VkQueue queue;
    uint32_t family;
    VkCommandBuffer cmd;
    VkFormat color, depth;
    VkImageView views[2];
    uint32_t w, h, samples;
    uint64_t present, seq, completed;
    // Borrowed single-sample, full extent base planes. Read by transfer only within the hook.
    VkImage sources[2];
    int (*resolve)(unsigned reads);
} SceneEffectsTarget;
int scene_effects_pending(void);
int scene_effects_record(const SceneEffectsTarget *);
void scene_effects_submitted(uint64_t (*completed)(void));
void scene_effects_idle(void);
#ifdef __cplusplus
}
#endif
