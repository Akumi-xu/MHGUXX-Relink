// Optional Runtime Mod geometry. Use the game's existing scene attachments
// and sample count. An opt-in silhouette filter can read existing single-
// sample depth after the scene. No private depth copy or mod GPU objects.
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

typedef struct {
    VkImage image;
    VmaAllocation mem;
    VkImageView view;
    bool tried;
} SceneAtlas;

static SceneAtlas scene_atlas[RM_SCENE_ATLASES];
static VkDescriptorSetLayout scene_ds;
static VkPipelineLayout scene_layout, scene_edge_layout;

// A closed host snapshot stays immutable until present, including a reload.
// It can be carried only across a split inside the current scene draw.
static const RmSceneFrame *scene_continuation;

void vk_scene_present(void) {
    scene_continuation = NULL;
    if (!rm_scene_present()) return;
    for (size_t i = 0; i < RM_SCENE_ATLASES; i++) {
        SceneAtlas *t = &scene_atlas[i];
        if (t->view) vk_defer_view(t->view);
        if (t->image) vk_defer_image(t->image, t->mem);
        *t = (SceneAtlas){0};
    }
}

static bool scene_fx_layout(void) {
    if (scene_layout) return true;
    static bool tried;
    if (tried) return false;
    tried = true;
    VkDescriptorSetLayoutBinding b = {0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL};
    VkDescriptorSetLayoutCreateInfo di = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 1, .pBindings = &b};
    if (vkCreateDescriptorSetLayout(g_vk.dev, &di, NULL, &scene_ds) != VK_SUCCESS) return false;
    VkPushConstantRange r = {VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 32};
    VkPipelineLayoutCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1, .pSetLayouts = &scene_ds, .pushConstantRangeCount = 1, .pPushConstantRanges = &r};
    if (vkCreatePipelineLayout(g_vk.dev, &pi, NULL, &scene_layout) == VK_SUCCESS) return true;
    vkDestroyDescriptorSetLayout(g_vk.dev, scene_ds, NULL);
    scene_layout = VK_NULL_HANDLE;
    return false;
}

// Upload on first use, via the separate command buffer submitted before the
// scene. Never record a transfer or barrier inside the game's render pass.
static bool scene_fx_upload(SceneAtlas *t, const RmSceneImage *a) {
    if (t->tried) return t->view != VK_NULL_HANDLE;
    t->tried = true;
    VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D,
        .format = VK_FORMAT_R8G8B8A8_UNORM, .extent = {a->width, a->height, 1}, .mipLevels = 1, .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT};
    VmaAllocationCreateInfo ai = {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
    if (vmaCreateImage(g_vk.vma, &ci, &ai, &t->image, &t->mem, NULL) != VK_SUCCESS) {
        t->image = VK_NULL_HANDLE;
        return false;
    }
    VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = t->image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = ci.format, .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    if (vkCreateImageView(g_vk.dev, &vi, NULL, &t->view) != VK_SUCCESS) {
        vmaDestroyImage(g_vk.vma, t->image, t->mem);
        t->image = VK_NULL_HANDLE;
        t->view = VK_NULL_HANDLE;
        return false;
    }
    // Only the transfer reads this copy. Keep large one-shot atlases
    // out of the mapped vertex and uniform ring.
    VkSpan data = vk_staging_copy(a->pixels, a->width * a->height * 4, 16);
    VkCommandBuffer upload = vk_upload_cmd();
    vk_image_init_layout(upload, t->image, VK_IMAGE_ASPECT_COLOR_BIT);
    VkBufferImageCopy copy = {.bufferOffset = data.off, .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .imageExtent = ci.extent};
    vkCmdCopyBufferToImage(upload, data.buf, t->image, VK_IMAGE_LAYOUT_GENERAL, 1, &copy);
    LOG("[vk] Runtime Mod scene atlas: %ux%u\n", a->width, a->height);
    return true;
}

static VkDescriptorSet scene_fx_set(VkImageView view, bool linear) {
    VkDescriptorSet set = vk_alloc_set(scene_ds);
    VkDescriptorImageInfo ii = {vk_default_sampler(linear), view, VK_IMAGE_LAYOUT_GENERAL};
    VkWriteDescriptorSet wr = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &ii};
    vkUpdateDescriptorSets(g_vk.dev, 1, &wr, 0, NULL);
    return set;
}

typedef struct {
    VkRenderPass rp;
    VkPipelineLayout layout;
    uint32_t samples;
    bool textured, filter, rim;
    VkPipeline pipe;
    _Atomic bool done;
} ScenePipeline;

// Only immutable pipeline inputs go to a worker. Never retain a frame,
// a mod pointer, an attachment view or a command buffer across present.
static void scene_fx_build(void *arg) {
    ScenePipeline *p = arg;
    bool textured = p->textured, filter = p->filter, rim = p->rim;
    // Integrate additive opacity over a short depth interval. Instancing
    // keeps the existing depth/stencil attachment, sample count and draw
    // order. No depth copy, feedback loop or extra render pass is needed.
    static const char vert[] =
        "#version 450\n"
        "layout(push_constant) uniform Options { uint flags; float span; float stepSize; } opt;\n"
        "layout(location=0) in vec4 clip;\n"
        "layout(location=1) in vec2 uv;\n"
        "layout(location=2) in uint rgba;\n"
        "layout(location=0) out vec2 tex;\n"
        "layout(location=1) out vec4 tint;\n"
        "void main() {\n"
        "    gl_Position=clip; tex=uv; tint=unpackUnorm4x8(rgba).wzyx;\n"
        "    if (opt.span>0.0 && opt.stepSize>0.0) {\n"
        "        float t=float(gl_InstanceIndex)*opt.stepSize;\n"
        "        float dz=max(0.0,min(opt.span*clip.w,min(clip.z,clip.w-clip.z)));\n"
        "        gl_Position.z+=(t+0.5*opt.stepSize)*dz;\n"
        "        tint.a*=smoothstep(0.0,1.0,t+opt.stepSize)-smoothstep(0.0,1.0,t);\n"
        "    }\n"
        "}\n";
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
    static const char atlas_frag[] =
        "#version 450\n"
        "layout(push_constant) uniform Options { uint flags; } opt;\n"
        "layout(set=0,binding=0) uniform sampler2D atlas;\n"
        "layout(location=0) in vec2 tex;\n"
        "layout(location=1) in vec4 tint;\n"
        "layout(location=0) out vec4 color;\n"
        "void main() {\n"
        "    vec4 t=texture(atlas,tex)*tint;\n"
        "    color=vec4(t.rgb*t.a,(opt.flags&1u)!=0u ? 0.0 : t.a);\n"
        "}\n";
    // CENTER_DEPTH uses just the center test (LESS_OR_EQUAL for a plain
    // texture, the same continuous fade for a positive depth span).
    // A disk of 36 neighbours at 540p. Keep the two inner gathers
    // contiguous at higher resolutions, where spreading all the taps can
    // skip thin occluders. As the last gather moves out, use it to
    // estimate a larger part of the footprint. Cap its weight at 2x
    // and apply at most a 20% reduction from any remote sample.
    // The centre is an upper bound. Limit the visible side of an edge
    // by the nearest occlusion at each radius, not only the first step.
    // Interpolation weights approximate 1/8 + 5*distance/24 for the
    // following offsets in each rotated sector:
    // inner (1,0) (1,1); rim (2,0) (2,1) (3,0) (3,1);
    // arc at r=3 (1,2) (2,2) (1,3). Depth reads clamp to the image.
    static const char edge_frag[] =
        "#version 450\n"
        "layout(push_constant) uniform Options { uint flags; float span; } opt;\n"
        "layout(set=0,binding=0) uniform sampler2D atlas;\n"
        "layout(set=1,binding=0) uniform sampler2D depthImage;\n"
        "layout(location=0) in vec2 tex;\n"
        "layout(location=1) in vec4 tint;\n"
        "layout(location=0) out vec4 color;\n"
        "float coverage(ivec2 p, float z, float width) {\n"
        "    ivec2 limit=textureSize(depthImage,0)-1;\n"
        "    float scene=texelFetch(depthImage,clamp(p,ivec2(0),limit),0).r;\n"
        "    return width>0.0 ? smoothstep(0.0,width,scene-z) : step(z,scene);\n"
        "}\n"
        "vec4 coverage4(vec2 at, float z, float width) {\n"
        "    vec2 uv=(gl_FragCoord.xy+at)/vec2(textureSize(depthImage,0));\n"
        "    vec4 gap=textureGather(depthImage,uv,0)-z;\n"
        "    return width>0.0 ? smoothstep(0.0,width,gap) : step(0.0,gap);\n"
        "}\n"
        "// Keep all four sectors in local (-,+), (+,+), (+,-), (-,-) order.\n"
        "vec4 sector(vec2 at, int turn, float z, float width) {\n"
        "    vec4 g=coverage4(at,z,width);\n"
        "    if ((turn&1)!=0) g=g.wxyz;\n"
        "    return (turn&2)!=0 ? g.zwxy : g;\n"
        "}\n"
        "void main() {\n"
        "    vec4 t=texture(atlas,tex)*tint;\n"
        "    if (t.a==0.0) discard;\n"
        "    ivec2 p=ivec2(gl_FragCoord.xy);\n"
        "    float z=gl_FragCoord.z;\n"
        "    float width=min(opt.span,min(z,1.0-z));\n"
        "    float a=coverage(p,z,width);\n"
        "    if (a==0.0) discard;\n"
        "    if ((opt.flags&16u)!=0u) {\n"
        "        float r=clamp(round(float(textureSize(depthImage,0).y)/180.0),3.0,9.0);\n"
        "        float weight=min(r/3.0,2.0);\n"
        "        float sum=0.0;\n"
        "        vec2 innerMin=vec2(a);\n"
        "        vec4 rimMin=vec4(a);\n"
        "        vec3 arcMin=vec3(a);\n"
        "        vec2 x=vec2(1,0);\n"
        "        for (int i=0;i<4;i++) {\n"
        "            vec2 y=vec2(-x.y,x.x);\n"
        "            vec2 inner=sector(0.5*(x+y),i,z,width).zy;\n"
        "            vec4 rim=sector(2.5*x+0.5*y,i,z,width).wxzy;\n"
        "            vec3 arc=sector((floor(0.5*r)+0.5)*x+(r-0.5)*y,i,z,width).wzx;\n"
        "            innerMin=min(innerMin,inner);\n"
        "            rimMin=min(rimMin,rim);\n"
        "            arcMin=min(arcMin,arc);\n"
        "            sum+=inner.x+inner.y+dot(rim,vec4(1))+weight*dot(arc,vec3(1));\n"
        "            x=y;\n"
        "        }\n"
        "        float visible=clamp(sum/((24.0+12.0*weight)*max(a,1e-7)),0.0,1.0);\n"
        "        vec2 b=mix(innerMin,vec2(a),vec2(1.0/3.0,0.42));\n"
        "        vec4 c=mix(rimMin,vec4(a),vec4(0.54,0.59,0.75,0.79));\n"
        "        b=min(b,min(c.xy,c.zw));\n"
        "        vec3 fade=r==3.0 ? vec3(0.59,0.71,0.79) : vec3(0.80,0.85,0.90);\n"
        "        vec3 f=mix(arcMin,vec3(a),fade);\n"
        "        b=min(b,min(f.xy,f.zz));\n"
        "        visible=visible*visible*mix(1.0,visible,0.2*(weight-1.0));\n"
        "        a=min(a*visible,min(b.x,b.y));\n"
        "    }\n"
        "    float opacity=t.a*a;\n"
        "    color=vec4(t.rgb*opacity,(opt.flags&1u)!=0u ? 0.0 : opacity);\n"
        "}\n";
    // Decode before interpolation so a triangle can cross the octahedral seam.
    // A surface uses the existing scene vertex stride and never needs an atlas.
    static const char rim_vert[] =
        "#version 450\n"
        "layout(push_constant) uniform Options { uint flags; float span, stepSize, power, gain, ix, iy; } opt;\n"
        "layout(location=0) in vec4 clip;\n"
        "layout(location=1) in vec2 uv;\n"
        "layout(location=2) in uint rgba;\n"
        "layout(location=0) out vec3 normal;\n"
        "layout(location=1) out vec4 tint;\n"
        "layout(location=2) out vec3 ray;\n"
        "void main() {\n"
        "    gl_Position=clip; tint=unpackUnorm4x8(rgba).wzyx;\n"
        "    vec3 n=vec3(uv,1.0-abs(uv.x)-abs(uv.y));\n"
        "    n.xy-=sign(n.xy)*max(-n.z,0.0);\n"
        "    normal=normalize(n);\n"
        "    ray=vec3(clip.xy*vec2(opt.ix,opt.iy),clip.w);\n"
        "}\n";
    static const char rim_frag[] =
        "layout(push_constant) uniform Options { uint flags; float span, stepSize, power, gain, ix, iy; } opt;\n"
        "layout(location=0) in vec3 normal;\n"
        "layout(location=1) in vec4 tint;\n"
        "layout(location=2) in vec3 ray;\n"
        "layout(location=0) out vec4 color;\n"
        "#ifdef SAMPLED_DEPTH\n"
        "layout(set=1,binding=0) uniform sampler2D depthImage;\n"
        "#endif\n"
        "void main() {\n"
        "#ifdef SAMPLED_DEPTH\n"
        "    float z=gl_FragCoord.z;\n"
        "    float tol=clamp(0.5*fwidth(z),0.000001,0.0001);\n"
        "    if(abs(z-texelFetch(depthImage,ivec2(gl_FragCoord.xy),0).r)>tol) discard;\n"
        "#endif\n"
        "    float nn=dot(normal,normal), vv=dot(ray,ray);\n"
        "    if(nn<1e-10 || vv<1e-10) discard;\n"
        "    float cosine=abs(dot(normal*inversesqrt(nn),ray*inversesqrt(vv)));\n"
        "    float rim=pow(clamp(1.0-cosine,0.0,1.0),opt.power);\n"
        "    color=vec4(tint.rgb*(tint.a*opt.gain*rim),0.0);\n"
        "}\n";
    char surface[sizeof rim_frag + 64];
    if (rim) snprintf(surface, sizeof surface, "#version 450\n%s%s", filter ? "#define SAMPLED_DEPTH\n" : "", rim_frag);
    VkPipelineShaderStageCreateInfo stages[] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT,
         .module = vk_compile_glsl(rim ? rim_vert : vert, STAGE_VERTEX, rim ? "rm-rim.vert" : "rm-scene.vert"), .pName = "main"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
         .module = vk_compile_glsl(rim ? surface : filter ? edge_frag : textured ? atlas_frag : frag, STAGE_FRAGMENT,
                                   rim ? (filter ? "rm-rim-depth.frag" : "rm-rim.frag") :
                                   filter ? "rm-edge.frag" : textured ? "rm-atlas.frag" : "rm-scene.frag"), .pName = "main"}};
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
        .rasterizationSamples = (VkSampleCountFlagBits)p->samples};
    VkPipelineDepthStencilStateCreateInfo ds = {.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = !filter, .depthWriteEnable = VK_FALSE, .depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL};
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
        .pColorBlendState = &blend, .pDynamicState = &dy, .layout = p->layout, .renderPass = p->rp};
    if (!stages[0].module || !stages[1].module ||
        vkCreateGraphicsPipelines(g_vk.dev, g_vk.pcache, 1, &pi, NULL, &p->pipe) != VK_SUCCESS) {
        p->pipe = VK_NULL_HANDLE;
        LOG("[vk] Runtime Mod scene pipeline unavailable\n");
    }
    for (size_t i = 0; i < 2; i++)
        if (stages[i].module) vkDestroyShaderModule(g_vk.dev, stages[i].module, NULL);
    atomic_store_explicit(&p->done, true, memory_order_release);
}

// Render thread only. Render passes are interned. Keep failures in the
// cache too. Speculative filters never displace an in-pass pipeline.
static VkPipeline scene_fx_pipeline(VkRenderPass rp, uint32_t samples, VkPipelineLayout layout,
                                    bool textured, bool rim, bool ahead) {
    bool filter = layout == scene_edge_layout && layout != VK_NULL_HANDLE;
    static ScenePipeline in_pass[48], edge[8];  // four scene colors x atlas/rim
    ScenePipeline *cache = filter ? edge : in_pass;
    size_t count = filter ? sizeof edge / sizeof *edge : sizeof in_pass / sizeof *in_pass;
    for (size_t i = 0; i < count; i++) {
        ScenePipeline *p = &cache[i];
        if (!p->rp) {
            p->rp = rp;
            p->samples = samples;
            p->layout = layout;
            p->textured = textured;
            p->filter = filter;
            p->rim = rim;
            if (ahead) run_job(scene_fx_build, p);
            else scene_fx_build(p);
        }
        if (p->rp == rp && p->textured == textured && p->rim == rim)
            return atomic_load_explicit(&p->done, memory_order_acquire) ? p->pipe : VK_NULL_HANDLE;
    }
    return VK_NULL_HANDLE;
}

// Preflight each requested color-only pipeline
// before ending the main pass, so the original depth test remains available
// if this device cannot use the optional path.
static VkRenderPass scene_fx_filter_pass(const RmSceneFrame *frame, VkFormat color) {
    bool mixed = !rm_scene_can_filter(frame);
    bool atlas = false, rim = false, sampled = false;
    for (uint32_t i = 0; i < frame->count; i++) {
        const RmSceneDraw *d = &frame->draws[i];
        atlas |= d->atlas != 0;
        rim |= (d->flags & RM_SCENE_RIM_V1) != 0;
        sampled |= (d->flags & (RM_SCENE_SOFT_EDGE_V1 | RM_SCENE_CENTER_DEPTH_V1)) != 0;
    }
    // A mixed frame has to stay in the main pass. It is also a chance to
    // prepare the same materials for a later, all-opted-in frame.
    if (mixed) {
        static uint8_t warmed[VK_FORMAT_R16G16B16A16_SFLOAT + 1];
        unsigned mask = (atlas ? 1 : 0) | (rim ? 2 : 0);
        if ((!sampled && !rim) || (unsigned)color >= sizeof warmed || !(mask & ~warmed[color]) ||
            !shader_prewarm_enabled()) return VK_NULL_HANDLE;
        warmed[color] |= mask;
    }
    if (!scene_fx_layout()) return VK_NULL_HANDLE;
    if (!scene_edge_layout) {
        static bool tried;
        if (tried) return VK_NULL_HANDLE;
        tried = true;
        VkDescriptorSetLayout ds[] = {scene_ds, scene_ds};
        VkPushConstantRange r = {VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 32};
        VkPipelineLayoutCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
            .setLayoutCount = 2, .pSetLayouts = ds, .pushConstantRangeCount = 1, .pPushConstantRanges = &r};
        if (vkCreatePipelineLayout(g_vk.dev, &pi, NULL, &scene_edge_layout) != VK_SUCCESS) {
            scene_edge_layout = VK_NULL_HANDLE;
            return VK_NULL_HANDLE;
        }
    }
    VkRenderPass rp = vk_render_pass(&color, 1, VK_FORMAT_UNDEFINED, 1);
    if (!rp) return VK_NULL_HANDLE;
    bool ready = true;
    if (atlas && !scene_fx_pipeline(rp, 1, scene_edge_layout, true, false, mixed)) ready = false;
    if (rim && !scene_fx_pipeline(rp, 1, scene_edge_layout, false, true, mixed)) ready = false;
    // A mod may draw a rim several frames before registering its atlas.
    // The sprite pipeline only needs the pass and layout. Warm it once
    // per cache entry without delaying or changing a rim-only frame.
    if (!atlas && rim && shader_prewarm_enabled())
        scene_fx_pipeline(rp, 1, scene_edge_layout, true, false, true);
    // Pending or failed: keep the whole frame in the hardware depth path.
    return !mixed && ready ? rp : VK_NULL_HANDLE;
}

static void scene_fx_draw(const RmSceneFrame *frame, VkRenderPass rp, uint32_t samples,
                          uint32_t w, uint32_t h, VkPipelineLayout layout, VkImageView depth) {
    VkDescriptorSet sets[RM_SCENE_ATLASES] = {0};
    VkPipeline current = VK_NULL_HANDLE;
    VkCommandBuffer cb = vk_cmd();
    VkSpan data = vk_transient_copy(frame->vertices, frame->used * sizeof *frame->vertices, 16);
    VkDeviceSize offset = data.off;
    VkViewport vp = {0, (float)h, (float)w, -(float)h, 0, 1};
    VkRect2D scissor = {{0, 0}, {w, h}};
    vkCmdSetViewport(cb, 0, 1, &vp);
    vkCmdSetScissor(cb, 0, 1, &scissor);
    vkCmdBindVertexBuffers(cb, 0, 1, &data.buf, &offset);
    if (depth) {
        VkDescriptorSet set = scene_fx_set(depth, false);
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, scene_edge_layout, 1, 1, &set, 0, NULL);
        static bool logged;
        if (!logged) {
            logged = true;
            LOG("[vk] Runtime Mod scene: filtered depth edges (%ux%u)\n", w, h);
        }
    }
    for (uint32_t i = 0; i < frame->count; i++) {
        const RmSceneDraw *d = &frame->draws[i];
        VkPipelineLayout l = layout;
        if (d->atlas) {
            if (!scene_fx_layout()) continue;
            l = depth ? scene_edge_layout : scene_layout;
            uint32_t index = d->atlas - 1;
            SceneAtlas *t = &scene_atlas[index];
            if (!sets[index]) {
                if (!scene_fx_upload(t, &frame->image[index])) continue;
                sets[index] = scene_fx_set(t->view, true);
            }
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, l, 0, 1, &sets[index], 0, NULL);
        }
        bool rim = (d->flags & RM_SCENE_RIM_V1) != 0;
        VkPipeline pipe = scene_fx_pipeline(rp, samples, l, d->atlas != 0, rim, false);
        if (!pipe) continue;
        if (pipe != current) {
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
            current = pipe;
        }
        uint32_t instances = d->depth_span > 0 && !depth ? 8 : 1;
        struct { uint32_t flags; float span, step, power, gain, ix, iy; } options = {
            d->flags, d->depth_span, depth ? 0.f : 1.0f / instances,
            d->power, d->gain, d->inv_projection[0], d->inv_projection[1]};
        vkCmdPushConstants(cb, l, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof options, &options);
        vkCmdDraw(cb, d->count, instances, d->first, 0);
    }
    static bool logged;
    if (current && !logged) {
        logged = true;
        LOG("[vk] Runtime Mod scene: %u vertices in %u batches (%ux%u, %ux)\n", frame->used, frame->count, w, h, samples);
    }
}
