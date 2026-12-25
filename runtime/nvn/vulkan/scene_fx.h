// Optional Runtime Mod geometry. Use the game's existing scene attachments
// and sample count. No private depth copy, additional pass or mod GPU objects.
#pragma once

#include "../../runtime_mod_scene.h"
#include "vk.h"

static bool scene_fx_color(VkFormat format) {
    // Check the actual attachment view, not the guest storage format.
    if (format != VK_FORMAT_R8G8B8A8_UNORM && format != VK_FORMAT_R8G8B8A8_SRGB &&
        format != VK_FORMAT_R16G16B16A16_UNORM && format != VK_FORMAT_R16G16B16A16_SFLOAT) return false;
    static uint8_t support[VK_FORMAT_R16G16B16A16_SFLOAT + 1];
    if (!support[format]) {
        VkFormatProperties props;
        vkGetPhysicalDeviceFormatProperties(g_vk.phys, format, &props);
        support[format] = props.optimalTilingFeatures & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT ? 1 : 2;
    }
    return support[format] == 1;
}

static VkPipeline scene_fx_pipeline(VkRenderPass rp, uint32_t samples, VkPipelineLayout layout) {
    // Render passes are interned by the executor. Cache failures too, so an
    // unsupported configuration cannot trigger a shader build every frame.
    static struct { VkRenderPass rp; VkPipeline pipe; } cache[16];
    static size_t used;
    for (size_t i = 0; i < used; i++) if (cache[i].rp == rp) return cache[i].pipe;
    if (used == sizeof cache / sizeof *cache) return VK_NULL_HANDLE;
    size_t slot = used++;
    cache[slot].rp = rp;
    static const char vert[] =
        "#version 450\n"
        "layout(location=0) in vec4 clip;\n"
        "layout(location=1) in vec2 uv;\n"
        "layout(location=2) in uint rgba;\n"
        "layout(location=0) out vec2 tex;\n"
        "layout(location=1) out vec4 tint;\n"
        "void main() { gl_Position=clip; tex=uv; tint=unpackUnorm4x8(rgba).wzyx; }\n";
    static const char frag[] =
        "#version 450\n"
        "layout(push_constant) uniform Options { uint flags; } opt;\n"
        "layout(location=0) in vec2 tex;\n"
        "layout(location=1) in vec4 tint;\n"
        "layout(location=0) out vec4 color;\n"
        "void main() {\n"
        "    float r=(opt.flags&2u)!=0u ? max(0.0,1.0-dot(tex,tex)) : 1.0;\n"
        "    float a=tint.a*r*r;\n"
        "    color=vec4(tint.rgb*a,(opt.flags&1u)!=0u ? 0.0 : a);\n"
        "}\n";
    VkPipelineShaderStageCreateInfo stages[] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT,
         .module = vk_compile_glsl(vert, STAGE_VERTEX, "rm-scene.vert"), .pName = "main"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
         .module = vk_compile_glsl(frag, STAGE_FRAGMENT, "rm-scene.frag"), .pName = "main"}};
    VkVertexInputBindingDescription binding = {0, sizeof(RmSceneVertexV1), VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription attr[] = {
        {0, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(RmSceneVertexV1, clip)},
        {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(RmSceneVertexV1, uv)},
        {2, 0, VK_FORMAT_R32_UINT, offsetof(RmSceneVertexV1, rgba)}};
    VkPipelineVertexInputStateCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = 1, .pVertexBindingDescriptions = &binding,
        .vertexAttributeDescriptionCount = 3, .pVertexAttributeDescriptions = attr};
    VkPipelineInputAssemblyStateCreateInfo ia = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    VkPipelineViewportStateCreateInfo vp = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1, .scissorCount = 1};
    VkPipelineRasterizationStateCreateInfo rs = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL, .lineWidth = 1.f};
    VkPipelineMultisampleStateCreateInfo ms = {.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = (VkSampleCountFlagBits)samples};
    VkPipelineDepthStencilStateCreateInfo ds = {.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = VK_TRUE, .depthWriteEnable = VK_FALSE, .depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL};
    // Premultiply in the shader. Output alpha zero for additive RGB. Preserve
    // destination alpha: it may carry data for the game's post-processing.
    VkPipelineColorBlendAttachmentState att = {.blendEnable = VK_TRUE, .srcColorBlendFactor = VK_BLEND_FACTOR_ONE,
        .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, .colorBlendOp = VK_BLEND_OP_ADD,
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT};
    VkPipelineColorBlendStateCreateInfo blend = {.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = 1, .pAttachments = &att};
    VkDynamicState dyn[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dy = {.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = 2, .pDynamicStates = dyn};
    VkGraphicsPipelineCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = 2, .pStages = stages, .pVertexInputState = &vi, .pInputAssemblyState = &ia,
        .pViewportState = &vp, .pRasterizationState = &rs, .pMultisampleState = &ms, .pDepthStencilState = &ds,
        .pColorBlendState = &blend, .pDynamicState = &dy, .layout = layout, .renderPass = rp};
    if (!stages[0].module || !stages[1].module ||
        vkCreateGraphicsPipelines(g_vk.dev, g_vk.pcache, 1, &pi, NULL, &cache[slot].pipe) != VK_SUCCESS)
        LOG("[vk] Runtime Mod scene pipeline unavailable\n");
    for (size_t i = 0; i < 2; i++)
        if (stages[i].module) vkDestroyShaderModule(g_vk.dev, stages[i].module, NULL);
    return cache[slot].pipe;
}

static void scene_fx_draw(const RmSceneFrame *frame, VkRenderPass rp, uint32_t samples,
                          uint32_t w, uint32_t h, VkPipelineLayout layout) {
    VkPipeline pipe = scene_fx_pipeline(rp, samples, layout);
    if (!pipe) return;
    VkCommandBuffer cb = vk_cmd();
    VkSpan data = vk_transient_copy(frame->vertices, frame->used * sizeof *frame->vertices, 16);
    VkDeviceSize offset = data.off;
    VkViewport vp = {0, (float)h, (float)w, -(float)h, 0, 1};
    VkRect2D scissor = {{0, 0}, {w, h}};
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
    vkCmdSetViewport(cb, 0, 1, &vp);
    vkCmdSetScissor(cb, 0, 1, &scissor);
    vkCmdBindVertexBuffers(cb, 0, 1, &data.buf, &offset);
    for (uint32_t i = 0; i < frame->count; i++) {
        const RmSceneDraw *d = &frame->draws[i];
        vkCmdPushConstants(cb, layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof d->flags, &d->flags);
        vkCmdDraw(cb, d->count, 1, d->first, 0);
    }
    static bool logged;
    if (!logged) {
        logged = true;
        LOG("[vk] Runtime Mod scene: %u vertices in %u batches (%ux%u, %ux)\n", frame->used, frame->count, w, h, samples);
    }
}
