// Graphics Accelerate Kit frame generation (超帧), Vulkan, INTERPOLATION mode, game-present (FG_PRESENT_BY_GAME).
//
//   MHGU_FRAMEGEN=1          turn it on (default off: with the variable unset this file resolves nothing and
//   MHGU_FRAMEGEN_PRESENT=1  logs nothing, so every other platform and every existing OHOS build is unchanged)
//
// The flow is the official one, statement for statement (华为开发者文档「超帧功能开发 > Vulkan 平台 > 内插模式」
// + the API reference of frame_generation_base.h / frame_generation_vk.h):
//
//   1. HMS_FG_CreateContext_VK            (instance / physical device / device / framesInFlight / loader)
//   2. HMS_FG_SetAlgorithmMode_VK         { FG_PREDICTION_MODE_INTERPOLATION, FG_ME_MODE_BASIC }      [必选]
//   3. HMS_FG_SetResolution_VK            inputColor == inputDepthStencil == outputColor == the real
//                                         frame's colour buffer extent
//   4. HMS_FG_SetCvvZSemantic_VK          FG_CVV_Z_SEMANTIC_ZERO_TO_ONE_FORWARD_Z
//   5. HMS_FG_SetImageFormat_VK           { colour, depth-stencil, colour } - the real formats
//   6. HMS_FG_SetDepthStencilYDirectionInverted_VK(false)
//   7. HMS_FG_SetIntegrationMode_VK       { FG_PRESENT_BY_GAME, false, false, false }
//   8. HMS_FG_Activate_VK
//   9. HMS_FG_CreateImage_VK x3           real colour, depth-stencil, predicted colour
//  10. every frame: HMS_FG_Dispatch_VK with the real frame's colour + depth + camera matrices; the predicted
//      frame is presented FIRST, the real frame second (the official frame loop's order), so the screen sees
//      N-0.5, N, N+0.5, N+1 ...
//
// What this renderer has to add to make the official contract true:
//   * The real frame's colour buffer (the texture backend_present is about to show, HUD included) is the kit's
//     inputColor - handed over as it is, no copy. Its layout is the renderer's GENERAL everywhere, so the two
//     transitions the kit's FG_ImageSync_VK declares (SHADER_READ_ONLY_OPTIMAL before and after) are made
//     true here; the kit still inserts its own barriers from the sync info.
//   * The scene depth is a 1564x880 render target while the real colour buffer is 2346x1320. The kit reads
//     colour and depth as one pixel-aligned pair, so the depth is resampled (vkCmdBlitImage, DEPTH aspect,
//     NEAREST) into our own depth image of the colour buffer's extent. The blit is the only thing that makes
//     the two agree; the frustum is the same, so the projection still describes both.
//   * The matrices fsr.c hands over are the guest's view*proj with the NVN depth-mode-0 remap folded in
//     (z' = (z + w) * 0.5), i.e. exactly the clip space the depth buffer holds - which is why step 4 is the
//     constant ZERO_TO_ONE_FORWARD_Z.

#ifdef MHGU_OHOS

#include <dlfcn.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "vk.h"
#include "vk_driver.h"
#include "../../log.h"
#include "../../overlay.h"
#include "../../config.h"
#include "framegen.h"
#include "ohos_framegen.h"  // (declares this file's vk_framegen_* entry points before their definitions)

// ============================================================ frame_generation_base.h / _vk.h, restated
// The header is not in the OHOS native sysroot, so every type is declared here from the published API
// reference (developer.huawei.com > harmonyos-references > FG_*). Field order and field types are the
// reference's, member for member.
typedef struct FG_Context_VK FG_Context_VK;
typedef struct FG_Image_VK FG_Image_VK;

typedef enum {
    FG_SUCCESS = 0,
    FG_INVALID_PARAMETER = 401,
    FG_CONTEXT_NOT_CONFIG = 1009500001,
    FG_CONTEXT_NOT_ACTIVE = 1009500002,
    FG_COLLECTING_PREVIOUS_FRAMES = 1009500003,
} FG_ErrorCode;

typedef enum { FG_PREDICTION_MODE_INTERPOLATION = 0, FG_PREDICTION_MODE_EXTRAPOLATION = 1 } FG_PredictionMode;
typedef enum { FG_ME_MODE_BASIC = 0, FG_ME_MODE_ENHANCED = 1 } FG_MeMode;
typedef enum {
    FG_CVV_Z_SEMANTIC_MINUS_ONE_TO_ONE_FORWARD_Z = 0,
    FG_CVV_Z_SEMANTIC_ZERO_TO_ONE_REVERSE_Z = 1,
    FG_CVV_Z_SEMANTIC_MINUS_ONE_TO_ONE_REVERSE_Z = 2,
    FG_CVV_Z_SEMANTIC_ZERO_TO_ONE_FORWARD_Z = 3,
} FG_CvvZSemantic;
typedef enum { FG_PRESENT_BY_GAME = 0, FG_PRESENT_BY_SYSTEM = 1 } FG_PresentMode;

typedef struct { uint32_t width, height; } FG_Dimension2D;
// data[16] = {a11, a21, a31, a41, a12, ...}: column-major.
typedef struct { float data[16]; } FG_Mat4x4;
typedef struct { FG_PredictionMode predictionMode; FG_MeMode meMode; } FG_AlgorithmModeInfo;
typedef struct {
    FG_Dimension2D inputColorResolution;
    FG_Dimension2D inputDepthStencilResolution;  // 0: the kit uses inputColorResolution
    FG_Dimension2D outputColorResolution;        // 0: the kit uses inputColorResolution
} FG_ResolutionInfo;
typedef struct {
    FG_PresentMode presentMode;
    bool textureCachedByGame;
    bool needFlipInputColor;
    bool needFlipOutputColor;
} FG_IntegrationInfo;

typedef struct {
    VkInstance vkInstance;
    VkPhysicalDevice vkPhysicalDevice;
    VkDevice vkDevice;
    uint8_t framesInFlight;  // [1, 2]
    PFN_vkGetInstanceProcAddr fnVulkanLoaderFunction;
} FG_ContextDescription_VK;

typedef struct {
    VkFormat inputColorFormat;
    VkFormat inputDepthStencilFormat;
    VkFormat outputColorFormat;
} FG_ImageFormat_VK;

typedef struct {
    VkAccessFlagBits accessMask;
    VkImageLayout layout;
    VkPipelineStageFlagBits stages;
} FG_ImageSync_VK;

typedef struct {
    FG_Image_VK *image;
    FG_ImageSync_VK initialSync;  // the state before HMS_FG_Dispatch_VK
    FG_ImageSync_VK finalSync;    // the state after it
} FG_ImageInfo_VK;

typedef struct {
    FG_ImageInfo_VK inputColorInfo;         // the real frame's colour buffer
    FG_ImageInfo_VK inputDepthStencilInfo;  // the real frame's depth-stencil buffer
    FG_ImageInfo_VK outputColorInfo;        // the predicted frame's colour buffer
    FG_Mat4x4 viewProj;                     // world -> clip, column-major
    FG_Mat4x4 invViewProj;
    VkCommandBuffer vkCommandBuffer;        // where the kit records its commands
    uint8_t frameIdx;                       // < framesInFlight
} FG_DispatchDescription_VK;

// ============================================================ the library's entry points
typedef struct {
    void *lib;
    FG_Context_VK *(*create_context)(const FG_ContextDescription_VK *);
    FG_ErrorCode (*set_algorithm_mode)(FG_Context_VK *, const FG_AlgorithmModeInfo *);
    FG_ErrorCode (*set_resolution)(FG_Context_VK *, const FG_ResolutionInfo *);
    FG_ErrorCode (*set_cvv_z_semantic)(FG_Context_VK *, FG_CvvZSemantic);
    FG_ErrorCode (*set_image_format)(FG_Context_VK *, const FG_ImageFormat_VK *);
    FG_ErrorCode (*set_depth_stencil_y_inverted)(FG_Context_VK *, bool);
    FG_ErrorCode (*set_integration_mode)(FG_Context_VK *, const FG_IntegrationInfo *);
    FG_ErrorCode (*activate)(FG_Context_VK *);
    FG_ErrorCode (*is_active)(FG_Context_VK *, bool *);
    FG_ErrorCode (*deactivate)(FG_Context_VK *);
    FG_Image_VK *(*create_image)(FG_Context_VK *, VkImage, VkImageView);
    FG_ErrorCode (*dispatch)(FG_Context_VK *, const FG_DispatchDescription_VK *);
    FG_ErrorCode (*destroy_image)(FG_Context_VK *, FG_Image_VK *);
    FG_ErrorCode (*destroy_context)(FG_Context_VK **);
} FgApi;

// dlsym into a function pointer without the ISO C object/function pointer cast warning.
#define FG_RESOLVE(field, name)                                     \
    do {                                                            \
        *(void **)(&g_fg.field) = dlsym(g_fg.lib, name);            \
        if (!g_fg.field) {                                          \
            LOG("[framegen] off: %s missing from libframegeneration.so\n", name); \
            return false;                                           \
        }                                                           \
    } while (0)

static FgApi g_fg;
static bool g_fg_init_done;

// Resolves the library and every symbol the flow needs. False: the feature is off and the reason was logged.
static bool fg_load(void) {
    if (g_fg_init_done) return g_fg.lib != NULL;
    g_fg_init_done = true;
    g_fg.lib = dlopen("libframegeneration.so", RTLD_NOW | RTLD_LOCAL);
    if (!g_fg.lib) {
        LOG("[framegen] off: libframegeneration.so not on this device (%s)\n", dlerror() ? dlerror() : "no dlerror");
        return false;
    }
    FG_RESOLVE(create_context, "HMS_FG_CreateContext_VK");
    FG_RESOLVE(set_algorithm_mode, "HMS_FG_SetAlgorithmMode_VK");
    FG_RESOLVE(set_resolution, "HMS_FG_SetResolution_VK");
    FG_RESOLVE(set_cvv_z_semantic, "HMS_FG_SetCvvZSemantic_VK");
    FG_RESOLVE(set_image_format, "HMS_FG_SetImageFormat_VK");
    FG_RESOLVE(set_depth_stencil_y_inverted, "HMS_FG_SetDepthStencilYDirectionInverted_VK");
    FG_RESOLVE(set_integration_mode, "HMS_FG_SetIntegrationMode_VK");
    FG_RESOLVE(activate, "HMS_FG_Activate_VK");
    FG_RESOLVE(is_active, "HMS_FG_IsActive_VK");
    FG_RESOLVE(deactivate, "HMS_FG_Deactivate_VK");
    FG_RESOLVE(create_image, "HMS_FG_CreateImage_VK");
    FG_RESOLVE(dispatch, "HMS_FG_Dispatch_VK");
    FG_RESOLVE(destroy_image, "HMS_FG_DestroyImage_VK");
    FG_RESOLVE(destroy_context, "HMS_FG_DestroyContext_VK");
    LOG("[framegen] libframegeneration.so resolved (interpolation, game present)\n");
    return true;
}

// ============================================================ state
enum { FG_SLOTS = 4 };  // predicted-present slots (semaphore / fence per slot)

static struct {
    bool tried, on;                 // setup attempted / a context exists and is active
    FG_Context_VK *ctx;
    FG_Image_VK *cin, *din, *cout;  // the kit's handles over the three images
    VkImage cin_image;              // the real frame's colour image (owned by the renderer)
    VkImageView cin_view;           // our own view over it
    VkImage din_image;              // the depth the kit reads: the scene depth resampled to the colour extent
    VkImageView din_view;
    VmaAllocation din_mem;
    VkImage out_image;              // the predicted frame
    VkImageView out_view;
    VmaAllocation out_mem;
    uint32_t w, h;                  // the extent all three images have
    VkFormat cfmt, dfmt;
    bool din_written;               // the depth image has content (else its old layout is UNDEFINED)
    bool out_written;               // the predicted image has content (first use declares UNDEFINED)
    uint32_t frame_idx;             // 0 / 1, < framesInFlight
    int clean_run;                  // consecutive real frames fed to the kit (any gap resets it)
    int predicted_count;            // frames the kit has predicted so far
    bool dispatch_ok;               // the kit produced a predicted frame for THIS frame
    VkImage prev_image;             // the previous real frame (only kept around a dump: MHGU_FRAMEGEN_DUMP)
    VmaAllocation prev_mem;
    int ok_streak;                  // pacing grace frames since the last predicted frame
    int fails;                      // consecutive dispatch failures
    bool tried_but_never_ok;        // the kit refused every dispatch this session: stop
    TexBackend *last;               // this frame's colour target
    // the predicted frame's own present
    VkCommandPool pool;
    VkCommandBuffer cb;
    VkSemaphore acq[FG_SLOTS], done[FG_SLOTS];
    VkFence fence[FG_SLOTS];
    bool fence_used[FG_SLOTS];
    uint32_t slot;
} g_fgp;

// fsr.c's per-frame inputs (fsr.h): the camera of this frame as view*proj and its inverse (column-major,
// the depth-mode remap folded in), and the scene depth target with its extent and format.
extern bool vk_save_png(const char *path, const uint8_t *rgba, uint32_t w, uint32_t h);
extern bool vk_fsr_framegen_camera(float *vp, float *ivp);
extern bool vk_fsr_framegen_depth(void **image, uint32_t *w, uint32_t *h, int *fmt);

// ============================================================ teardown
static void fgp_teardown(bool permanent) {
    g_fgp.on = false;
    if (permanent) g_fgp.tried = true;
    if (g_fgp.ctx) {
        if (g_fgp.cin) g_fg.destroy_image(g_fgp.ctx, g_fgp.cin);
        if (g_fgp.din) g_fg.destroy_image(g_fgp.ctx, g_fgp.din);
        if (g_fgp.cout) g_fg.destroy_image(g_fgp.ctx, g_fgp.cout);
        g_fgp.cin = g_fgp.din = g_fgp.cout = NULL;
        g_fg.deactivate(g_fgp.ctx);
        g_fg.destroy_context(&g_fgp.ctx);
        g_fgp.ctx = NULL;
    }
    if (g_fgp.cin_view) vkDestroyImageView(g_vk.dev, g_fgp.cin_view, NULL), g_fgp.cin_view = VK_NULL_HANDLE;
    if (g_fgp.din_view) vkDestroyImageView(g_vk.dev, g_fgp.din_view, NULL), g_fgp.din_view = VK_NULL_HANDLE;
    if (g_fgp.out_view) vkDestroyImageView(g_vk.dev, g_fgp.out_view, NULL), g_fgp.out_view = VK_NULL_HANDLE;
    if (g_fgp.din_image) vmaDestroyImage(g_vk.vma, g_fgp.din_image, g_fgp.din_mem), g_fgp.din_image = VK_NULL_HANDLE;
    if (g_fgp.out_image) vmaDestroyImage(g_vk.vma, g_fgp.out_image, g_fgp.out_mem), g_fgp.out_image = VK_NULL_HANDLE;
    if (g_fgp.prev_image) vmaDestroyImage(g_vk.vma, g_fgp.prev_image, g_fgp.prev_mem), g_fgp.prev_image = VK_NULL_HANDLE;
    g_fgp.cin_image = VK_NULL_HANDLE;
    g_fgp.din_written = g_fgp.out_written = false;
    g_fgp.dispatch_ok = false;
    g_fgp.clean_run = 0;
}

static void fgp_disable(const char *why) {
    LOG("[framegen] disabled: %s\n", why);
    fgp_teardown(true);
    g_fgp.tried_but_never_ok = true;
}

static void fgp_sem_make(VkSemaphore *s) {
    VkSemaphoreCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    if (vkCreateSemaphore(g_vk.dev, &ci, NULL, s) != VK_SUCCESS) *s = VK_NULL_HANDLE;
}

// ============================================================ step 1-9: context, configuration, images
// Called on the first frame that has everything the kit needs (the real colour buffer, the scene depth and
// the camera). Everything is configured once, before Activate; nothing is reconfigured afterwards - a later
// change of the real frame's buffers tears the context down and builds a new one.
static bool fgp_create(TexBackend *b, int dfmt) {
    uint32_t w = b->width, h = b->height;
    VkFormat cf = b->format;

    // the depth resample needs BLIT_SRC on the scene depth and BLIT_DST on ours (Vulkan: depth/stencil blits
    // are NEAREST, same format, one aspect)
    VkFormatProperties fp;
    vkGetPhysicalDeviceFormatProperties(g_vk.phys, (VkFormat)dfmt, &fp);
    bool blit = (fp.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_SRC_BIT) &&
                (fp.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_DST_BIT);
    LOG("[framegen] configure: colour %ux%u fmt %d, depth fmt %d resampled to %ux%u (depth blit %s)\n", w, h, (int)cf, dfmt,
        w, h, blit ? "supported" : "NOT supported by this driver");
    if (!blit) return false;

    // 1. context
    FG_ContextDescription_VK cd;
    memset(&cd, 0, sizeof cd);
    cd.vkInstance = g_vk.inst;
    cd.vkPhysicalDevice = g_vk.phys;
    cd.vkDevice = g_vk.dev;
    // The renderer draws the next frame while the previous one is still being presented (device.c waits for
    // the timeline value of the frame FRAMES=3 slots back), which is the reference's "上一帧图像送显的同时，
    // 下一帧图像已经在进行渲染" -> 2, the largest value the kit takes.
    cd.framesInFlight = 2;
    cd.fnVulkanLoaderFunction = vk_driver_gipa();
    if (!cd.fnVulkanLoaderFunction) cd.fnVulkanLoaderFunction = vkGetInstanceProcAddr;
    FG_Context_VK *ctx = g_fg.create_context(&cd);
    if (!ctx) {
        LOG("[framegen] off: HMS_FG_CreateContext_VK refused this device\n");
        return false;
    }

    // 2-7. configuration
    FG_AlgorithmModeInfo am = {.predictionMode = FG_PREDICTION_MODE_INTERPOLATION, .meMode = FG_ME_MODE_BASIC};
    FG_ResolutionInfo ri = {.inputColorResolution = {w, h}, .inputDepthStencilResolution = {w, h}, .outputColorResolution = {w, h}};
    FG_ImageFormat_VK fmt = {.inputColorFormat = cf, .inputDepthStencilFormat = (VkFormat)dfmt, .outputColorFormat = cf};
    FG_IntegrationInfo integ = {.presentMode = FG_PRESENT_BY_GAME, .textureCachedByGame = false, .needFlipInputColor = false,
                               .needFlipOutputColor = false};
    FG_ErrorCode ec;
    if ((ec = g_fg.set_algorithm_mode(ctx, &am)) != FG_SUCCESS) { LOG("[framegen] SetAlgorithmMode failed (%d)\n", (int)ec); goto fail; }
    if ((ec = g_fg.set_resolution(ctx, &ri)) != FG_SUCCESS) { LOG("[framegen] SetResolution failed (%d)\n", (int)ec); goto fail; }
    if ((ec = g_fg.set_cvv_z_semantic(ctx, FG_CVV_Z_SEMANTIC_ZERO_TO_ONE_FORWARD_Z)) != FG_SUCCESS) {
        LOG("[framegen] SetCvvZSemantic failed (%d)\n", (int)ec);
        goto fail;
    }
    if ((ec = g_fg.set_image_format(ctx, &fmt)) != FG_SUCCESS) { LOG("[framegen] SetImageFormat failed (%d)\n", (int)ec); goto fail; }
    if ((ec = g_fg.set_depth_stencil_y_inverted(ctx, false)) != FG_SUCCESS) {
        LOG("[framegen] SetDepthStencilYDirectionInverted failed (%d)\n", (int)ec);
        goto fail;
    }
    if ((ec = g_fg.set_integration_mode(ctx, &integ)) != FG_SUCCESS) { LOG("[framegen] SetIntegrationMode failed (%d)\n", (int)ec); goto fail; }

    // 8. activate
    if ((ec = g_fg.activate(ctx)) != FG_SUCCESS) {
        LOG("[framegen] Activate failed (%d)\n", (int)ec);
        goto fail;
    }
    {   bool act = false;
        g_fg.is_active(ctx, &act);
        LOG("[framegen] context created and activated (IsActive %s)\n", act ? "true" : "false");
    }

    // our two images, at the real frame's extent and format
    VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = cf,
                            .extent = {w, h, 1}, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT,
                            .tiling = VK_IMAGE_TILING_OPTIMAL,
                            // the sample's scene/predicted colour image
                            .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
    VmaAllocationCreateInfo ai = {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
    if (vmaCreateImage(g_vk.vma, &ci, &ai, &g_fgp.out_image, &g_fgp.out_mem, NULL) != VK_SUCCESS) { LOG("[framegen] predicted image failed\n"); goto fail; }
    VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = g_fgp.out_image,
                                .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = cf,
                                .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    if (vkCreateImageView(g_vk.dev, &vi, NULL, &g_fgp.out_view) != VK_SUCCESS) { LOG("[framegen] predicted view failed\n"); goto fail; }

    VkImageCreateInfo di = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = (VkFormat)dfmt,
                            .extent = {w, h, 1}, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT,
                            .tiling = VK_IMAGE_TILING_OPTIMAL,
                            // the sample's scene depth image (DEPTH_STENCIL_ATTACHMENT | SAMPLED) plus the
                            // TRANSFER_DST our per-frame resample writes through
                            .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
    if (vmaCreateImage(g_vk.vma, &di, &ai, &g_fgp.din_image, &g_fgp.din_mem, NULL) != VK_SUCCESS) { LOG("[framegen] depth image failed\n"); goto fail; }
    VkImageViewCreateInfo dv = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = g_fgp.din_image,
                                .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = (VkFormat)dfmt,
                                // the sample's depth view: DEPTH | STENCIL
                                .subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT, 0, 1, 0, 1}};
    if (vkCreateImageView(g_vk.dev, &dv, NULL, &g_fgp.din_view) != VK_SUCCESS) { LOG("[framegen] depth view failed\n"); goto fail; }

    // the previous real frame, kept only around a dump (MHGU_FRAMEGEN_DUMP=1 or =<n>; off unset/0)
    {
        const char *dump = getenv("MHGU_FRAMEGEN_DUMP");
        if (dump && *dump && atoi(dump) != 0) {
        VkImageCreateInfo pc = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = cf,
                                .extent = {w, h, 1}, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT,
                                .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                                .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
        vmaCreateImage(g_vk.vma, &pc, &ai, &g_fgp.prev_image, &g_fgp.prev_mem, NULL);
        }
    }

    // 9. the kit's handles (CreateImage is after Activate in the official order)
    VkImageViewCreateInfo cv = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = b->image, .viewType = VK_IMAGE_VIEW_TYPE_2D,
                                .format = cf, .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    if (vkCreateImageView(g_vk.dev, &cv, NULL, &g_fgp.cin_view) != VK_SUCCESS) { LOG("[framegen] colour view failed\n"); goto fail; }
    g_fgp.cin = g_fg.create_image(ctx, b->image, g_fgp.cin_view);
    if (!g_fgp.cin) { LOG("[framegen] colour FG_CreateImage failed\n"); goto fail; }
    g_fgp.din = g_fg.create_image(ctx, g_fgp.din_image, g_fgp.din_view);
    if (!g_fgp.din) { LOG("[framegen] depth FG_CreateImage failed\n"); goto fail; }
    g_fgp.cout = g_fg.create_image(ctx, g_fgp.out_image, g_fgp.out_view);
    if (!g_fgp.cout) { LOG("[framegen] predicted FG_CreateImage failed\n"); goto fail; }

    // the predicted frame's own present: command pool / buffer, one acquire + done semaphore and fence per slot
    VkCommandPoolCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
                                  .queueFamilyIndex = g_vk.qfam};
    if (vkCreateCommandPool(g_vk.dev, &pi, NULL, &g_fgp.pool) != VK_SUCCESS) { LOG("[framegen] command pool failed\n"); goto fail; }
    VkCommandBufferAllocateInfo cbi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = g_fgp.pool,
                                       .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
    if (vkAllocateCommandBuffers(g_vk.dev, &cbi, &g_fgp.cb) != VK_SUCCESS) { LOG("[framegen] command buffer failed\n"); goto fail; }
    for (int i = 0; i < FG_SLOTS; i++) {
        fgp_sem_make(&g_fgp.acq[i]), fgp_sem_make(&g_fgp.done[i]);
        VkFenceCreateInfo fi = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        if (vkCreateFence(g_vk.dev, &fi, NULL, &g_fgp.fence[i]) != VK_SUCCESS) { LOG("[framegen] fence failed\n"); goto fail; }
    }

    g_fgp.ctx = ctx;
    g_fgp.cin_image = b->image;
    g_fgp.w = w, g_fgp.h = h, g_fgp.cfmt = cf, g_fgp.dfmt = (VkFormat)dfmt;
    g_fgp.din_written = g_fgp.out_written = false;
    g_fgp.frame_idx = 0;
    g_fgp.on = true;
    LOG("[framegen] wired: dispatch every frame, predicted frame presented before the real one\n");
    return true;
fail:
    if (g_fgp.cin) g_fg.destroy_image(ctx, g_fgp.cin), g_fgp.cin = NULL;
    if (g_fgp.din) g_fg.destroy_image(ctx, g_fgp.din), g_fgp.din = NULL;
    if (g_fgp.cout) g_fg.destroy_image(ctx, g_fgp.cout), g_fgp.cout = NULL;
    g_fg.deactivate(ctx);
    g_fg.destroy_context(&ctx);
    if (g_fgp.cin_view) vkDestroyImageView(g_vk.dev, g_fgp.cin_view, NULL), g_fgp.cin_view = VK_NULL_HANDLE;
    if (g_fgp.din_view) vkDestroyImageView(g_vk.dev, g_fgp.din_view, NULL), g_fgp.din_view = VK_NULL_HANDLE;
    if (g_fgp.out_view) vkDestroyImageView(g_vk.dev, g_fgp.out_view, NULL), g_fgp.out_view = VK_NULL_HANDLE;
    if (g_fgp.din_image) vmaDestroyImage(g_vk.vma, g_fgp.din_image, g_fgp.din_mem), g_fgp.din_image = VK_NULL_HANDLE;
    if (g_fgp.out_image) vmaDestroyImage(g_vk.vma, g_fgp.out_image, g_fgp.out_mem), g_fgp.out_image = VK_NULL_HANDLE;
    g_fgp.cin_image = VK_NULL_HANDLE;
    g_fgp.on = false;
    return false;
}

// MHGU_FRAMEGEN_DUMP=1: dump the 30th, 60th and 90th predicted frames and their neighbours (steady state, not the
// entry transition); =<n> (n > 1): dump just the n-th; unset or =0: no dump, no extra image and no readback.
static int fgp_dump_target(void) {
    static const int targets[] = {30, 60, 90};
    const char *e = getenv("MHGU_FRAMEGEN_DUMP");
    if (!e || !*e || atoi(e) == 0) return -1;
    int n = atoi(e);
    if (n > 1) return g_fgp.predicted_count == n - 1 ? n : -1;  // the frame before: keep ITS colour as "previous"
    for (size_t i = 0; i < sizeof targets / sizeof *targets; i++)
        if (g_fgp.predicted_count == targets[i] - 1) return targets[i];
    return -1;
}
static bool fgp_dump_frame(void) {
    static const int targets[] = {30, 60, 90};
    const char *e = getenv("MHGU_FRAMEGEN_DUMP");
    if (!e || !*e || atoi(e) == 0) return false;
    int n = atoi(e);
    if (n > 1) return g_fgp.predicted_count == n;
    for (size_t i = 0; i < sizeof targets / sizeof *targets; i++)
        if (g_fgp.predicted_count == targets[i]) return true;
    return false;
}

// ============================================================ step 10: the per-frame dispatch
static VkImageMemoryBarrier img_barrier(VkImage image, VkImageAspectFlags aspect, VkImageLayout from, VkImageLayout to,
                                        VkAccessFlags src_access, VkAccessFlags dst_access, VkPipelineStageFlags src_stage,
                                        VkPipelineStageFlags dst_stage) {
    VkImageMemoryBarrier b = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .srcAccessMask = src_access, .dstAccessMask = dst_access,
                              .oldLayout = from, .newLayout = to, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                              .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = image,
                              .subresourceRange = {aspect, 0, 1, 0, 1}};
    (void)src_stage, (void)dst_stage;
    return b;
}

// From backend_present, after the frame's draws (and after vk_ms_resolve, so the colour buffer is final) and
// before the window pass that shows the real frame. The kit's commands ride the game's own submit.
void vk_framegen_record(VkCommandBuffer cb, TexBackend *b) {
    g_fgp.dispatch_ok = false;
    if (!vk_framegen_wants_fg() || g_fgp.tried_but_never_ok || !b || !b->image) { g_fgp.clean_run = 0; return; }
    static int calls, cam_miss, collecting, ok;
    if ((++calls % 240) == 1)
        LOG("[framegen] frames %d (camera misses %d, kit collecting %d, predicted %d)\n", calls, cam_miss, collecting, ok);

    float vp[16], ivp[16];
    if (!vk_fsr_framegen_camera(vp, ivp)) { cam_miss++; g_fgp.clean_run = 0; return; }  // menus / event cameras
    void *dimg;
    uint32_t dw = 0, dh = 0;
    int dfmt = 0;
    if (!vk_fsr_framegen_depth(&dimg, &dw, &dh, &dfmt)) { g_fgp.clean_run = 0; return; }  // no scene depth this frame

    if (!g_fgp.ctx) {
        if (!fgp_create(b, dfmt)) { g_fgp.tried_but_never_ok = true; return; }
    } else if (b->width != g_fgp.w || b->height != g_fgp.h || b->format != g_fgp.cfmt || (VkFormat)dfmt != g_fgp.dfmt) {
        // the geometry/format changed: the kit is configured once per context, so build a new one
        LOG("[framegen] the real frame's size/format changed (%ux%u fmt %d) - rebuilding the context\n", b->width, b->height,
            (int)b->format);
        fgp_teardown(false);
        if (!fgp_create(b, dfmt)) { g_fgp.tried_but_never_ok = true; return; }
    } else if (b->image != g_fgp.cin_image) {
        // The renderer's colour texture can be one of several images of the same size (MSAA resolve / a
        // stand-in): the kit's colour handle is re-registered, the context stays (rebuilding it per frame
        // would restart the kit's 3-frame history and predict nothing - the "super frame only lowers the fps"
        // case).
        if (g_fgp.cin_view) vkDestroyImageView(g_vk.dev, g_fgp.cin_view, NULL), g_fgp.cin_view = VK_NULL_HANDLE;
        if (g_fgp.cin) g_fg.destroy_image(g_fgp.ctx, g_fgp.cin), g_fgp.cin = NULL;
        VkImageViewCreateInfo cv = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = b->image, .viewType = VK_IMAGE_VIEW_TYPE_2D,
                                    .format = g_fgp.cfmt, .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
        if (vkCreateImageView(g_vk.dev, &cv, NULL, &g_fgp.cin_view) != VK_SUCCESS) { fgp_disable("colour view failed"); return; }
        g_fgp.cin = g_fg.create_image(g_fgp.ctx, b->image, g_fgp.cin_view);
        if (!g_fgp.cin) { fgp_disable("colour FG_CreateImage failed"); return; }
        g_fgp.cin_image = b->image;
    }

    // (dump) keep this frame's colour as "the previous real frame" for the next frame's dump
    if (g_fgp.prev_image && fgp_dump_target() > 0) {
        VkImageMemoryBarrier pre[2] = {
            img_barrier(g_fgp.cin_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                        VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, 0, 0),
            img_barrier(g_fgp.prev_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0,
                        VK_ACCESS_TRANSFER_WRITE_BIT, 0, 0)};
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 2, pre);
        VkImageCopy rg = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                          .extent = {g_fgp.w, g_fgp.h, 1}};
        vkCmdCopyImage(cb, g_fgp.cin_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, g_fgp.prev_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &rg);
        VkImageMemoryBarrier post[2] = {
            img_barrier(g_fgp.cin_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL,
                        VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, 0, 0),
            img_barrier(g_fgp.prev_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, 0, 0)};
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, NULL, 0, NULL, 2, post);
    }

    // (a) the depth the kit reads: the scene depth resampled to the colour buffer's extent
    {   VkImageMemoryBarrier pre[2] = {
            img_barrier((VkImage)dimg, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                        VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, 0, 0),
            img_barrier(g_fgp.din_image, VK_IMAGE_ASPECT_DEPTH_BIT, g_fgp.din_written ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
                                                                                    : VK_IMAGE_LAYOUT_UNDEFINED,
                        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, g_fgp.din_written ? VK_ACCESS_SHADER_READ_BIT : 0,
                        VK_ACCESS_TRANSFER_WRITE_BIT, 0, 0)};
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 2, pre);
        VkImageBlit blit = {.srcSubresource = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 0, 1},
                            .srcOffsets = {{0, 0, 0}, {(int32_t)dw, (int32_t)dh, 1}},
                            .dstSubresource = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 0, 1},
                            .dstOffsets = {{0, 0, 0}, {(int32_t)g_fgp.w, (int32_t)g_fgp.h, 1}}};
        vkCmdBlitImage(cb, (VkImage)dimg, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, g_fgp.din_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                       1, &blit, VK_FILTER_NEAREST);
        VkImageMemoryBarrier post[2] = {
            img_barrier((VkImage)dimg, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL,
                        VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, 0, 0),
            img_barrier(g_fgp.din_image, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, 0, 0)};
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, NULL, 0, NULL, 2, post);
        g_fgp.din_written = true;
    }

    // (b) the states the dispatch description declares: all three images SHADER_READ_ONLY_OPTIMAL, shader-read,
    //     fragment stage (the sample's FG_ImageSync_VK). The predicted image is UNDEFINED on its first use.
    const FG_ImageSync_VK sync = {VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                                  VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT};
    const FG_ImageSync_VK undefined = {(VkAccessFlagBits)0, VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT};
    {   VkImageMemoryBarrier to_read[2] = {
            img_barrier(g_fgp.cin_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                        VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, 0, 0),
            img_barrier(g_fgp.out_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                        VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, 0, 0)};
        int n = g_fgp.out_written ? 2 : 1;  // (the predicted image is UNDEFINED until the kit has written it once)
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, NULL, 0, NULL, n,
                             to_read);
    }

    // (c) the dispatch
    FG_DispatchDescription_VK dd;
    memset(&dd, 0, sizeof dd);
    dd.inputColorInfo.image = g_fgp.cin, dd.inputColorInfo.initialSync = sync, dd.inputColorInfo.finalSync = sync;
    dd.inputDepthStencilInfo.image = g_fgp.din, dd.inputDepthStencilInfo.initialSync = sync, dd.inputDepthStencilInfo.finalSync = sync;
    dd.outputColorInfo.image = g_fgp.cout;
    dd.outputColorInfo.initialSync = g_fgp.out_written ? sync : undefined;
    dd.outputColorInfo.finalSync = sync;
    memcpy(dd.viewProj.data, vp, sizeof vp);
    memcpy(dd.invViewProj.data, ivp, sizeof ivp);
    dd.vkCommandBuffer = cb;
    g_fgp.frame_idx = (g_fgp.frame_idx + 1) & 1;  // framesInFlight 2: 0, 1, 0, 1 ...
    dd.frameIdx = (uint8_t)g_fgp.frame_idx;
    FG_ErrorCode ec = g_fg.dispatch(g_fgp.ctx, &dd);

    // (d) back to the renderer's own layouts: the colour buffer is sampled by the window pass with a GENERAL
    //     descriptor, the predicted image by the predicted present
    {   VkImageMemoryBarrier home[2] = {
            img_barrier(g_fgp.cin_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL,
                        VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, 0, 0),
            img_barrier(g_fgp.out_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL,
                        VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, 0, 0)};
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, NULL, 0, NULL, 2, home);
    }
    if (ec == FG_SUCCESS) {
        g_fgp.out_written = true;
        g_fgp.dispatch_ok = true;
        g_fgp.fails = 0;
        g_fgp.clean_run++;
        g_fgp.predicted_count++;
        if (++ok == 1) LOG("[framegen] first predicted frame: %ux%u (colour fmt %d, depth fmt %d)\n", g_fgp.w, g_fgp.h, (int)g_fgp.cfmt,
                           (int)g_fgp.dfmt);
    } else if (ec == FG_COLLECTING_PREVIOUS_FRAMES) {
        collecting++;  // the kit is still gathering history (interpolation needs 3 real frames): nothing to show
        g_fgp.out_written = true;
        g_fgp.clean_run++;
    } else {
        g_fgp.clean_run = 0;
        static int err_log;
        if (++err_log <= 3 || err_log % 240 == 0) LOG("[framegen] dispatch error %d (fail #%d)\n", (int)ec, err_log);
        if (++g_fgp.fails >= 5) fgp_disable("HMS_FG_Dispatch_VK keeps failing");
    }
}

// The predicted frames that reached the screen so far (the overlay's FPS readout adds them to the game's own
// presents: with generation running the screen shows real + predicted, not the game's render rate).
static uint64_t g_pred_presented;
uint64_t vk_framegen_presented(void) { return g_pred_presented; }

// The frames that actually reached the screen: every successful real present (device.c's frame_end already
// counts those into g_present_count) plus every successful predicted present. Both are stamped by the same
// monotonic clock, so the overlay's readout is the true output rate rather than a sum of two different clocks.
uint64_t vk_framegen_shown(void) {
    extern volatile uint64_t g_present_count;
    return (uint64_t)g_present_count + g_pred_presented;
}

// ============================================================ a look at both frames (MHGU_FRAMEGEN_DUMP=<n>)
// The first n predicted frames are written next to the real frame they were predicted from
// (shots/fg_pred_NNN.png / shots/fg_real_NNN.png), with the non-black bounding box of each: the only way to
// tell "the predicted frame is not the upscaled picture" from "the interpolation is soft" without eyes on
// the screen.

static void fgp_dump_png(const char *path, const uint8_t *bgra, uint32_t w, uint32_t h, const char *what) {
    uint64_t n = (uint64_t)w * h;
    uint8_t *px = malloc(n * 4);
    if (!px) return;
    uint32_t x0 = w, y0 = h, x1 = 0, y1 = 0;
    for (uint64_t i = 0; i < n; i++) {
        px[i * 4] = bgra[i * 4 + 2], px[i * 4 + 1] = bgra[i * 4 + 1], px[i * 4 + 2] = bgra[i * 4], px[i * 4 + 3] = 255;
        if (bgra[i * 4] | bgra[i * 4 + 1] | bgra[i * 4 + 2]) {
            uint32_t x = (uint32_t)(i % w), y = (uint32_t)(i / w);
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (y < y0) y0 = y;
            if (y > y1) y1 = y;
        }
    }
    vk_save_png(path, px, w, h);
    free(px);
    LOG("[framegen] dump %s -> %s (%ux%u, non-black box %u,%u - %u,%u)\n", what, path, w, h, x0, y0, x1, y1);
}

// ============================================================ the predicted frame's present
// Called from device.c's frame_end BETWEEN the game's submit and the game's present: the official frame loop
// shows the predicted frame first and the real frame second.
void vk_framegen_predicted_present(void) {
    // Only with an unbroken run of real frames behind it: the kit interpolates between the last frames it was
    // given, so after a gap (menu, event camera, a frame without scene depth) its first prediction would be a
    // blend across that gap. The reference says interpolation needs 3 history frames; ask for exactly that.
    if (!vk_framegen_wants_present() || !g_fgp.on || !g_fgp.dispatch_ok || g_fgp.tried_but_never_ok || g_fgp.clean_run < 3) {
        if (g_fgp.ok_streak > 0) g_fgp.ok_streak--;
        return;
    }
    uint32_t slot = g_fgp.slot = (g_fgp.slot + 1) % FG_SLOTS;
    if (!g_fgp.acq[slot] || !g_fgp.done[slot]) { fgp_disable("semaphores missing"); return; }
    if (g_fgp.fence_used[slot]) {
        VkResult fr = vkWaitForFences(g_vk.dev, 1, &g_fgp.fence[slot], VK_FALSE, 33 * 1000 * 1000ull);
        if (fr != VK_SUCCESS) { if (g_fgp.ok_streak > 0) g_fgp.ok_streak--; return; }
        vkResetFences(g_vk.dev, 1, &g_fgp.fence[slot]);
        g_fgp.fence_used[slot] = false;
    }
    uint32_t img = 0;
    VkResult r = vkAcquireNextImageKHR(g_vk.dev, g_vk.swapchain, 50 * 1000 * 1000ull, g_fgp.acq[slot], VK_NULL_HANDLE, &img);
    if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR) {
        if (g_fgp.ok_streak > 0) g_fgp.ok_streak--;
        return;  // (the real frame's present still has to happen: this is not an error)
    }
    g_fgp.ok_streak = 30;

    // the same geometry as the real frame's window draw: as large as fits with its aspect ratio, centred
    uint32_t ww = g_vk.sc_extent.width, wh = g_vk.sc_extent.height;
    double sc = fmin((double)ww / g_fgp.w, (double)wh / g_fgp.h);
    float vw = (float)(g_fgp.w * sc), vh = (float)(g_fgp.h * sc), ox = (float)((ww - vw) / 2), oy = (float)((wh - vh) / 2);

    extern VkFramebuffer vk_window_fb(uint32_t img2);
    extern VkRenderPass vk_window_pass(void);
    extern VkDescriptorSet vk_present_persistent_set(VkImageView view);
    extern void vk_present_draw_set(VkCommandBuffer cb2, VkDescriptorSet set2, uint32_t w2, uint32_t h2, float vx, float vy, float vw,
                                    float vh);
    VkCommandBuffer cb = g_fgp.cb;
    VK_CHECK(vkResetCommandBuffer(cb, 0));
    VkCommandBufferBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    VK_CHECK(vkBeginCommandBuffer(cb, &bi));
    // MHGU_FRAMEGEN_DUMP=1/<n>: copy the predicted image and the real frame it was predicted from to the CPU
    bool dump = g_fgp.prev_image && fgp_dump_frame();
    VkSpan rb = {0};
    if (dump) {
        uint64_t size = (uint64_t)g_fgp.w * g_fgp.h * 4;
        rb = vk_readback(size * 3);
        VkImageMemoryBarrier to_src[3] = {
            img_barrier(g_fgp.out_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                        VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, 0, 0),
            img_barrier(g_fgp.cin_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                        VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, 0, 0),
            img_barrier(g_fgp.prev_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_TRANSFER_READ_BIT, 0, 0)};
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 3, to_src);
        VkBufferImageCopy rg = {.bufferOffset = 0, .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {g_fgp.w, g_fgp.h, 1}};
        vkCmdCopyImageToBuffer(cb, g_fgp.out_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &rg);  // predicted
        rg.bufferOffset = size;
        vkCmdCopyImageToBuffer(cb, g_fgp.cin_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &rg);  // this real frame
        rg.bufferOffset = size * 2;
        vkCmdCopyImageToBuffer(cb, g_fgp.prev_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &rg);  // the previous real frame
        VkImageMemoryBarrier home[3] = {
            img_barrier(g_fgp.out_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL,
                        VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, 0, 0),
            img_barrier(g_fgp.cin_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL,
                        VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, 0, 0),
            img_barrier(g_fgp.prev_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_SHADER_READ_BIT, 0, 0)};
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, NULL, 0, NULL, 3, home);
    }
    VkRenderPassBeginInfo rbi = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, .renderPass = vk_window_pass(),
                                 .framebuffer = vk_window_fb(img), .renderArea = {{0, 0}, {ww, wh}},
                                 .clearValueCount = 1, .pClearValues = &(VkClearValue){.color = {.float32 = {0, 0, 0, 1}}}};
    vkCmdBeginRenderPass(cb, &rbi, VK_SUBPASS_CONTENTS_INLINE);
    vk_present_draw_set(cb, vk_present_persistent_set(g_fgp.out_view), ww, wh, ox, oy, vw, vh);
    // the UI on the predicted frame as well, like the sample draws its UI on both frames
    OverlayTarget ot = {g_vk.inst, g_vk.phys, g_vk.dev, g_vk.qfam, g_vk.queue, g_vk.pcache, vk_window_pass(), ww, wh};
    overlay_draw(cb, &ot);
    vkCmdEndRenderPass(cb);
    VK_CHECK(vkEndCommandBuffer(cb));

    VkPipelineStageFlags stages = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .waitSemaphoreCount = 1, .pWaitSemaphores = &g_fgp.acq[slot],
                       .pWaitDstStageMask = &stages, .commandBufferCount = 1, .pCommandBuffers = &cb, .signalSemaphoreCount = 1,
                       .pSignalSemaphores = &g_fgp.done[slot]};
    VkResult sr = vkQueueSubmit(g_vk.queue, 1, &si, g_fgp.fence[slot]);
    if (sr != VK_SUCCESS) {
        LOG("[framegen] predicted submit failed (%d)\n", (int)sr);
        if (g_fgp.ok_streak > 0) g_fgp.ok_streak--;
        return;
    }
    g_fgp.fence_used[slot] = true;
    if (dump) {  // (the copies are in this submit: wait for it, then read)
        vkWaitForFences(g_vk.dev, 1, &g_fgp.fence[slot], VK_TRUE, 200 * 1000 * 1000ull);
        vkResetFences(g_vk.dev, 1, &g_fgp.fence[slot]);
        g_fgp.fence_used[slot] = false;
        mkdir("shots", 0755);
        char path[300];
        uint64_t size = (uint64_t)g_fgp.w * g_fgp.h * 4;
        int n = g_fgp.predicted_count;
        snprintf(path, sizeof path, "shots/fg_pred_%03d.png", n);
        fgp_dump_png(path, (const uint8_t *)rb.ptr, g_fgp.w, g_fgp.h, "predicted");
        snprintf(path, sizeof path, "shots/fg_real_%03d.png", n);
        fgp_dump_png(path, (const uint8_t *)rb.ptr + size, g_fgp.w, g_fgp.h, "this real frame");
        snprintf(path, sizeof path, "shots/fg_prev_%03d.png", n);
        fgp_dump_png(path, (const uint8_t *)rb.ptr + size * 2, g_fgp.w, g_fgp.h, "previous real frame");
    }
    VkPresentInfoKHR pi = {.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, .waitSemaphoreCount = 1, .pWaitSemaphores = &g_fgp.done[slot],
                           .swapchainCount = 1, .pSwapchains = &g_vk.swapchain, .pImageIndices = &img};
    r = vkQueuePresentKHR(g_vk.queue, &pi);
    if (r == VK_SUCCESS || r == VK_SUBOPTIMAL_KHR) g_pred_presented++;
    else {
        static int pres_log;
        if (++pres_log <= 3 || pres_log % 240 == 0) LOG("[framegen] predicted present failed (%d)\n", (int)r);
    }
}

// ============================================================ the rest of the interface
NvnTexture *vk_framegen_present(NvnTexture *t) {
    TexBackend *tb = t ? (TexBackend *)t->backend : NULL;
    if (!tb || !tb->image) return t;
    if (!vk_framegen_wants_fg()) return t;
    g_fgp.tried = true;
    g_fgp.last = tb;
    return t;
}

int vk_framegen_pacing(void) {
    // Half the render rate only while a predicted frame is really being presented: the half-speed cadence
    // exists to make room for it, and without one it just makes the game render half as often.
    return vk_framegen_wants_present() && g_fgp.on && g_fgp.dispatch_ok;
}

int vk_framegen_wants_fifo(void) {
    return vk_framegen_wants_fg();
}

int vk_framegen_wants_fg(void) {
    // The independent [Graphics] FrameGen switch (settings panel / ini / MHGU_FRAMEGEN env override).
    // When it is on, all frame-generation presents are enabled; no separate PRESENT env is needed.
    return g_config.ohos_framegen != 0;
}

int vk_framegen_wants_present(void) {
    return g_config.ohos_framegen != 0;  // the single FrameGen switch enables both dispatch and presenting
}

void vk_framegen_probe(void) {
    if (!vk_framegen_wants_fg()) return;
    if (!g_vk.inst || !g_vk.phys || !g_vk.dev) {
        LOG("[framegen] off: no Vulkan device yet\n");
        return;
    }
    fg_load();  // the context is created on the first frame that has colour, depth and camera
}

#endif  // MHGU_OHOS
