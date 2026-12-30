// The copies belong to the guarded Vulkan bridge, never to the RM caller.
// Copy directly between GPU images. Source attachments stay in GENERAL.
// The SDK owns only its view. All storage outlives that SDK view and command list.
enum SceneNeed : unsigned { Background = 1, Depth = 2 };
static unsigned reads(E::EffectNode *n, unsigned level = 0) {
    EFK_REQUIRE(level < 64 && n);
    auto p = n->GetBasicRenderParameter();
    unsigned mask = p.MaterialType == E::RendererMaterialType::BackDistortion ? unsigned(Background) : 0u;
    if (p.SoftParticleDistanceFar || p.SoftParticleDistanceNear || p.SoftParticleDistanceNearOffset)
        mask |= Depth;
    for (int i = 0; i < n->GetChildrenCount(); i++)
        mask |= reads(n->GetChild(i), level + 1);
    return mask;
}
struct Plane {
    VkImage image{};
    VkDeviceMemory memory{};
    VkDeviceSize bytes{};
    uint32_t width{}, height{};
    VkFormat format{};
    VkImageAspectFlags aspect{}, all{};
    E::Backend::TextureRef view;
    void prepare(const SceneEffectsTarget &t, unsigned i, const E::Backend::GraphicsDeviceRef &gd) {
        EFK_REQUIRE(t.w && t.h && t.w <= 4096 && t.h <= 4096 && t.sources[i]);
        if (image) {
            EFK_REQUIRE(width == t.w && height == t.h && view);
            return;
        }
        format = i ? t.depth : t.color;
        aspect = i ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
        all = aspect;
        if (i && format != VK_FORMAT_D32_SFLOAT) all |= VK_IMAGE_ASPECT_STENCIL_BIT;
        width = t.w;
        height = t.h;
        VkFormatProperties props{};
        vkGetPhysicalDeviceFormatProperties(t.physical, format, &props);
        EFK_REQUIRE(props.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT);
        if (!i) EFK_REQUIRE(props.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT);
        VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        ci.imageType = VK_IMAGE_TYPE_2D;
        ci.format = format;
        ci.extent = {width, height, 1};
        ci.mipLevels = 1;
        ci.arrayLayers = 1;
        ci.samples = VK_SAMPLE_COUNT_1_BIT;
        ci.tiling = VK_IMAGE_TILING_OPTIMAL;
        ci.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        EFK_REQUIRE(vkCreateImage(t.dev, &ci, nullptr, &image) == VK_SUCCESS);
        VkMemoryRequirements req{};
        vkGetImageMemoryRequirements(t.dev, image, &req);
        VkPhysicalDeviceMemoryProperties mem{};
        vkGetPhysicalDeviceMemoryProperties(t.physical, &mem);
        VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        ai.allocationSize = bytes = req.size;
        unsigned type = 0;
        while (type < mem.memoryTypeCount &&
               (!(req.memoryTypeBits & (1u << type)) ||
                !(mem.memoryTypes[type].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)))
            ++type;
        EFK_REQUIRE(type < mem.memoryTypeCount);
        ai.memoryTypeIndex = type;
        EFK_REQUIRE(vkAllocateMemory(t.dev, &ai, nullptr, &memory) == VK_SUCCESS);
        EFK_REQUIRE(vkBindImageMemory(t.dev, image, memory, 0) == VK_SUCCESS);
        view = V::CreateTexture(gd, V::VulkanImageInfo{image, aspect, format});
        EFK_REQUIRE(view);
    }
    void record(const SceneEffectsTarget &t, unsigned index) {
        // Slot retired before reuse. Discard previous contents and order the transfer
        // after every attachment store, then make the copy readable by the fragment shader.
        VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b.image = image;
        b.subresourceRange = {all, 0, 1, 0, 1};
        b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        VkMemoryBarrier m{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
        m.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
        m.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        vkCmdPipelineBarrier(t.cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1,
                             &m, 0, nullptr, 1, &b);
        VkImageCopy region{};
        region.srcSubresource = region.dstSubresource = {aspect, 0, 0, 1};
        region.extent = {width, height, 1};
        vkCmdCopyImage(t.cmd, t.sources[index], VK_IMAGE_LAYOUT_GENERAL, image,
                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
        b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        b.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        m.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        m.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
        vkCmdPipelineBarrier(t.cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT, 0, 1,
                             &m, 0, nullptr, 1, &b);
    }
    bool unshared() const {
        if (!view) return true;
        if (view->GetRef() != 1) return false;
        auto &native = static_cast<EffekseerRendererLLGI::Backend::Texture *>(view.Get())->GetTexture();
        return native && native.use_count() == 1 && native->GetRef() == 1;
    }
    void close(VkDevice dev) {
        view.Reset();
        if (image) vkDestroyImage(dev, image, nullptr);
        if (memory) vkFreeMemory(dev, memory, nullptr);
        image = {};
        memory = {};
        bytes = 0;
        width = height = 0;
    }
};
struct SceneCopies {
    Plane planes[4][2];
    unsigned counters[2]{};
    // A copy is private to one slot. Keep the old image until the host has
    // acknowledged the slot AND the SDK and LLGI no longer retain a view.
    // Small pool for reversals during a resize. No object here can still
    // be in flight. A matching pair may be rebound without discarding its view.
    Plane retiring[32]{};
    unsigned reused{};
    uint64_t peakBytes{};
    unsigned removed{}, reclaimed{}, waits{}, allocations{}, peakPending{};
    uint32_t lastW{}, lastH{};
    void collect(VkDevice dev) {
        unsigned n = 0;
        for (auto &old : retiring)
            if (old.image) {
                if (old.unshared()) {
                    old.close(dev);
                    ++reclaimed;
                } else
                    ++n;
            }
        peakPending = std::max(peakPending, n);
    }
    void trim(const SceneEffectsTarget &t, const uint64_t *lastUse) {
        EFK_REQUIRE(t.w && t.h && t.w <= 4096 && t.h <= 4096);
        collect(t.dev);
        for (unsigned i = 0; i < 4; i++)
            for (auto &p : planes[i]) {
                if (!p.image || (p.width == t.w && p.height == t.h)) continue;
                if (lastUse[i] > t.completed) {
                    ++waits;
                    continue;
                }
                if (p.unshared()) {
                    p.close(t.dev);
                    ++reclaimed;
                } else {
                    auto *dst = std::find_if(std::begin(retiring), std::end(retiring),
                                             [](auto &a) { return !a.image; });
                    EFK_REQUIRE(dst != std::end(retiring));
                    std::swap(*dst, p);
                }
                ++removed;
            }
        if (t.w != lastW || t.h != lastH) {
            EFK_LOG("snapshot extent old=%ux%u new=%ux%u completed=%llu", lastW, lastH, t.w, t.h,
                    (unsigned long long)t.completed);
            lastW = t.w;
            lastH = t.h;
        }
    }
    void bind(unsigned slot, const uint64_t *lastUse, unsigned mask, const SceneEffectsTarget &t,
              const E::Backend::GraphicsDeviceRef &gd, const R::RendererRef &renderer,
              const E::Matrix44 &proj) {
        EFK_REQUIRE(slot < 4 && lastUse[slot] <= t.completed);
        trim(t, lastUse);
        auto &p = planes[slot];
        for (unsigned i = 0; i < 2; i++)
            if (mask & (1u << i)) {
                if (!p[i].image) {
                    for (auto &old : retiring)
                        if (old.image && old.width == t.w && old.height == t.h &&
                            old.format == (i ? t.depth : t.color)) {
                            std::swap(old, p[i]);
                            ++reused;
                            break;
                        }
                    if (!p[i].image) ++allocations;
                }
                p[i].prepare(t, i, gd);
            }
        R::DepthReconstructionParameter z{};
        z.DepthBufferScale = 1;
        z.DepthBufferOffset = 0;
        z.ProjectionMatrix33 = proj.Values[2][2];
        z.ProjectionMatrix34 = proj.Values[3][2];
        z.ProjectionMatrix43 = proj.Values[2][3];
        z.ProjectionMatrix44 = proj.Values[3][3];
        E::Backend::TextureRef none;
        renderer->SetBackground(mask & Background ? p[0].view : none);
        renderer->SetDepth(mask & Depth ? p[1].view : none, z);
        collect(t.dev);
        uint64_t alive = 0;
        for (auto &pair : planes)
            for (auto &a : pair)
                alive += a.bytes;
        for (auto &a : retiring)
            alive += a.bytes;
        peakBytes = std::max(alive, peakBytes);
        for (unsigned i = 0; i < 2; i++)
            if (mask & (1u << i)) {
                p[i].record(t, i);
                ++counters[i];
            }
    }
    void close(VkDevice dev) {
        collect(dev);
        const unsigned idlePending = removed - reclaimed - reused;
        for (auto &a : retiring)
            if (a.image) {
                a.close(dev);
                ++reclaimed;
            }
        EFK_LOG("resize allocated=%u removed=%u reclaimed=%u reused=%u waits=%u held=%u idlePending=%u "
                "peakBytes=%llu",
                allocations, removed, reclaimed, reused, waits, peakPending, idlePending,
                (unsigned long long)peakBytes);
        uint64_t total = 0;
        for (auto &slot : planes)
            for (auto &pixel : slot) {
                total += pixel.bytes;
                pixel.close(dev);
            }
        EFK_LOG("snapshots color=%u depth=%u reservedBytes=%llu", counters[0], counters[1],
                (unsigned long long)total);
    }
};
