# 鸿蒙 GPU 加速移植经验：超帧（帧生成）/ 超分 / VRS

> 来源：MHGUXX-Relink（NVN→Vulkan 的 Switch 游戏模拟器）OHOS 移植，2026-12-26 ~ 2026-12-28 真机收敛。
> 设备：华为 SGT-AL10（Maleoon 935），屏幕 2848×1320 @ 120Hz，HarmonyOS 5.x，SDK 26.0.0（HMS）。
> 本文按「可移植」写：凡是与本渲染器强相关的部分都标了 **【本渲染器特有】**，其余可直接照抄。

---

## 0. TL;DR — 最终配方

**超帧（能用、已验证）**
1. 走 **内插模式 + 游戏送显（`FG_PRESENT_BY_GAME`）**，不要走系统送显（见 §2.6）。
2. 颜色输入**直接给「即将送显的那张纹理」**（含 HUD），不要再拷贝、不要再缩放。
3. 深度和颜色**必须同尺寸**：尺寸不同就把深度 `vkCmdBlitImage`（DEPTH aspect、NEAREST）重采样到颜色尺寸。
4. 相机矩阵**原样拷贝，不要转置**（guest 行向量 → kit 列主序，见 §2.3.3，**这是最大的坑**）。
5. CvvZ 固定 `FG_CVV_Z_SEMANTIC_ZERO_TO_ONE_FORWARD_Z`(=3)；NVN depth-mode-0 的 `z=(z+w)*0.5` 要折进矩阵的 **z 列**。
6. 帧序：**预测帧先送显、真实帧后送显**（挂在「游戏 submit」与「游戏 present」之间）。
7. 节奏：游戏渲染率 = 显示率的一半；显示率跟随配置目标（上限 120）；present 模式**必须 FIFO**。
8. 每一帧都 dispatch（不要跳帧）；连续喂满 3 帧才送显预测帧；`FG_COLLECTING_PREVIOUS_FRAMES` 时不送显。
9. `module.json5` 里**不要**留 `GraphicsAccelerateKit_FusionAware`（那是系统送显才需要的）。
10. 悬浮 FPS 读数要 **加上预测帧送显数**，否则显示的是渲染率不是屏幕帧率。
11. 做成**独立开关**（与超分解耦）：设置面板 HMOS 页最上方「超帧（帧生成）」/ ini `[Graphics] FrameGen = On|Off`
    （默认 Off），`MHGU_FRAMEGEN` 可作 env 覆盖；dispatch、预测帧送显、FIFO、半速节奏**全部由这一个开关统一门控**，
    关掉时连 FIFO 一起恢复。超分是另一个开关「超分（XEngine）」/ `[Graphics] Upscale`（默认 On）。不要把开关硬编码在启动器里。
12. 合并上游时：上游已有自己的 `framegen.c/.h`（AMD FSR/Light 帧生成）。**不要覆盖它**——把 OHOS GA 实现改名
    `ohos_framegen.c/.h`、整体 `#ifdef MHGU_OHOS`，开关用独立 config 字段 `ohos_framegen`；上游 `device.c`/`fsr.c`/`exec.c`
    里的挂点全部加 `#ifdef MHGU_OHOS` 守卫，Linux/Android 零影响。

**超分**：XEngine 空域超分，dlopen `libxengine.so`，接在「送显前最后一帧全屏图」上；OHOS 全路由；**jitter 必须关**。

**VRS**：rate image 的 usage / tiling / texel / pass 布局四件套严格照官方 codelab。

---

## 1. 环境与前提

| 项 | 值 |
|---|---|
| 库（都只能 dlopen，**不能链接**） | `libframegeneration.so`（超帧）、`libxengine.so`（超分 + VRS） |
| 系统能力 | `SystemCapability.GraphicsGame.RenderAccelerate` |
| 头文件 | SDK sysroot 里**没有** `graphics_game_sdk/frame_generation_vk.h`，必须自己按 API 参考镜像结构体 |
| manifest | 权限按官方；BY_GAME 不需要任何 meta-data |
| 调试 | `hdc`（`tools/hdc-oh/hdc.exe`，`tconn <ip>:45957`）、游戏日志落盘、录屏 |

**为什么必须 dlopen**：这些库在很多镜像上不存在（TV、2in1、境外版），写进 `DT_NEEDED` 会让主 so 直接加载失败。

---

## 2. 超帧（Graphics Accelerate Kit，Vulkan，内插模式）

### 2.1 官方契约（逐条，权威原文）

出处：华为开发者文档「超帧功能开发 > Vulkan 平台 > 内插模式」+ API 参考 `frame_generation_base.h` /
`frame_generation_vk.h` / 各 `FG_*` 结构体页。**抓取方法见 §8**（文档站 servlet + objectId）。

**调用顺序（激活后不再改配置）**

| # | 调用 | 要点 |
|---|---|---|
| 1 | `HMS_FG_CreateContext_VK` | instance / physicalDevice / device / `framesInFlight`∈[1,2] / `fnVulkanLoaderFunction` 非空。语义：**上一帧送显的同时下一帧已在渲染 → 2** |
| 2 | `HMS_FG_SetAlgorithmMode_VK`（必选） | `{FG_PREDICTION_MODE_INTERPOLATION=0, FG_ME_MODE_BASIC=0}` |
| 3 | `HMS_FG_SetResolution_VK`（必选） | inputColor / inputDepthStencil / outputColor；官方示例三者都等于真实帧缓冲区尺寸 |
| 4 | `HMS_FG_SetCvvZSemantic_VK` | 官方示例固定 `FG_CVV_Z_SEMANTIC_ZERO_TO_ONE_FORWARD_Z`(=3) |
| 5 | `HMS_FG_SetImageFormat_VK` | 颜色 / 深度模板 / 颜色，填**真实**格式（默认是 R8G8B8A8 + D24S8） |
| 6 | `HMS_FG_SetDepthStencilYDirectionInverted_VK(ctx,false)` | 颜色与深度绘制方向一致 → false |
| 7 | `HMS_FG_SetIntegrationMode_VK` | `{FG_PRESENT_BY_GAME=0, false, false, false}`；仅内插模式生效 |
| 8 | `HMS_FG_Activate_VK` | 激活前必须已完成 2、3 |
| 9 | `HMS_FG_CreateImage_VK` ×3 | 真实帧颜色、深度模板、预测帧（**Activate 之后**） |
| 10 | 每帧 `HMS_FG_Dispatch_VK` | 见下 |

**dispatch 契约**
- 三个 `FG_ImageInfo_VK` 的 `initialSync`/`finalSync` 都是
  `{VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT}`；
  **预测帧首次使用** `initialSync = {0, VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT}`。
- `viewProj` / `invViewProj`：世界→裁剪空间，**4×4 列主序**（`FG_Mat4x4.data[16] = {a11,a21,a31,a41,a12,…}`）。
- `frameIdx`：**`uint8_t`**，必须 < `framesInFlight`。
- 返回 `FG_COLLECTING_PREVIOUS_FRAMES`（内插需 **3 帧**历史）时**没有预测帧**，不能送显。
- 错误码：`FG_SUCCESS=0`、`FG_INVALID_PARAMETER=401`、`FG_CONTEXT_NOT_CONFIG=1009500001`、
  `FG_CONTEXT_NOT_ACTIVE=1009500002`、`FG_COLLECTING_PREVIOUS_FRAMES=1009500003`。

**帧循环顺序（官方）**：渲染真实帧 → dispatch → **预测帧画 UI 并送显** → 真实帧画 UI 并送显 →
渲染下一真实帧。也就是屏幕上看到 `N-0.5, N, N+0.5, N+1 …`（单调）。**两帧都要画 UI。**

**结构体镜像（我们踩过的类型错）**

```c
typedef struct { FG_ImageInfo_VK inputColorInfo, inputDepthStencilInfo, outputColorInfo;
                 FG_Mat4x4 viewProj, invViewProj; VkCommandBuffer vkCommandBuffer;
                 uint8_t frameIdx; } FG_DispatchDescription_VK;      // frameIdx 是 uint8_t！
typedef struct { FG_Image_VK *image; FG_ImageSync_VK initialSync, finalSync; } FG_ImageInfo_VK;
typedef struct { VkAccessFlagBits accessMask; VkImageLayout layout; VkPipelineStageFlagBits stages; } FG_ImageSync_VK;
typedef struct { FG_PresentMode presentMode; bool textureCachedByGame, needFlipInputColor, needFlipOutputColor; } FG_IntegrationInfo;
enum { FG_PRESENT_BY_GAME = 0, FG_PRESENT_BY_SYSTEM = 1 };
enum { FG_CVV_Z_SEMANTIC_MINUS_ONE_TO_ONE_FORWARD_Z = 0, FG_CVV_Z_SEMANTIC_ZERO_TO_ONE_REVERSE_Z = 1,
       FG_CVV_Z_SEMANTIC_MINUS_ONE_TO_ONE_REVERSE_Z = 2, FG_CVV_Z_SEMANTIC_ZERO_TO_ONE_FORWARD_Z = 3 };
```

### 2.2 最终实现结构（照这个骨架移植）

```
首帧（颜色 + 深度 + 相机都齐备时）：
  CreateContext(framesInFlight=2) → SetAlgorithmMode → SetResolution(三者同尺寸)
  → SetCvvZSemantic(3) → SetImageFormat → SetDepthStencilYDirectionInverted(false)
  → SetIntegrationMode(BY_GAME) → Activate → CreateImage×3
  （真实帧缓冲区变化时整体重建 context，不要运行中重配）

每帧（在主 command buffer 里，riding 游戏自己的 submit）：
  1) 深度重采样：场景深度 → 自建深度图（颜色尺寸），vkCmdBlitImage(DEPTH, NEAREST)
  2) 把三张图转到 dispatch 声明的布局（我们渲染器全局 GENERAL，所以要显式转换）
  3) Dispatch（frameIdx 0/1 轮换）
  4) 转回渲染器自己的布局（颜色/预测图 → GENERAL，供后续采样）

送显（挂在游戏 submit 与 present 之间）：
  acquire 第二张 swapchain 图 → 用 present 管线把预测图按真实帧同样的 letterbox 画进去 → 画 UI
  → submit → present（预测帧先上屏，真实帧随后）
```

失败降级：dlopen 失败 / Activate 拒绝 / dispatch 连续 5 次失败 / 预测帧 present 失败 → 全部回落到「只显示真实帧」，不影响游戏。

### 2.3 移植适配要点（逐条，都是这次真正踩出来的）

#### 2.3.1 颜色输入：直接给送显纹理
【本渲染器特有】早期版本把真实帧（2346×1320）用 present 管线**拉伸**进一张 2848×1320 的拷贝再喂 kit，
而且采样用的 image view **从未赋值（VK_NULL_HANDLE）** → 送给 kit 的颜色是黑的 → 「超出来是黑帧」。
**教训：不要拷贝、不要缩放、不要自建中间颜色图**；kit 要的就是「真实帧颜色缓冲区」本身。

#### 2.3.2 深度必须和颜色同尺寸
【本渲染器特有】3D 场景渲染在 1564×880（FSR/XEG 超分前），而送显纹理是 2346×1320。
kit 把颜色和深度当**逐像素对齐**的一对读，尺寸不一致运动估计就废。
做法：自建深度图（真实深度格式，usage `DEPTH_STENCIL_ATTACHMENT | SAMPLED | TRANSFER_DST`，
view aspect **`DEPTH | STENCIL`**，与官方示例一致），每帧
`vkCmdBlitImage(DEPTH aspect, NEAREST)` 拉伸到颜色尺寸；启动时用
`vkGetPhysicalDeviceFormatProperties` 检查 `BLIT_SRC/BLIT_DST`，不支持就明确关闭超帧并打日志。

#### 2.3.3 相机矩阵：**原样拷贝，不要转置**（最大的坑）
- guest 的矩阵是**行向量**约定：`clip = world · view · proj`（jitter 改 `m[8]/m[9]` 也印证）。
- kit 要的是**列向量矩阵的列主序数组**。官方 sample 的转换函数是
  `ret.data[4*i + j] = glm[i][j]`（GLM 的 `[]` 取列，`[j]` 取行）→ `data[4*col+row] = A[row][col]`。
- 行向量矩阵 M 的等价列向量矩阵是 **Mᵀ**，而 **Mᵀ 的列主序内存恰好等于 M 的行主序内存** →
  **直接 memcpy，不要转置**。
- 我们原来写了 `vp[r*4+k] = vpd[k*4+r]`（转置），等于把 Mᵀ 又转置一次。
  **症状极具辨识度：相机不动时预测帧与真实帧完全一致，相机一动预测帧就变成真实帧的稳定扭曲版**
  （实测：中位位移 6.4px、仿射约 1.3~1.6% 缩放 + (−12,−7)px 平移，相邻两对位移场相关系数 0.95/0.99；
  而真实帧之间几乎不动，平均差仅 2.8/255）。
- 深度模式重映射方向：行向量约定下 `clip.z` 是**第 2 列**，所以
  `M[i][2] = 0.5*M[i][2] + 0.5*M[i][3]`（不是第 2 行）。
- `invViewProj` 同理：矩阵求逆后原样拷贝。

#### 2.3.4 帧序与送显
- 官方顺序是**预测帧先、真帧后**。我们原来真帧先、预测帧后 → 屏幕顺序 `N, N-0.5, N+1 …` 时间倒流 → 抖动。
- 挂点：在 `frame_end` 里 **submit 之后、present 之前** 送显预测帧（同队列顺序保证 kit 输出已完成）。
- 预测帧用**第二张 swapchain 图**（自己的 acquire/submit/present），几何与真实帧完全一致
  （同一个 letterbox 视口计算：`s = min(ww/w, wh/h)`）。
- present 模式**必须 FIFO**：MAILBOX 只保留最新一帧，两帧交替被丢 → 闪烁。

#### 2.3.5 节奏（否则两帧抢同一个 vsync）
- 目标：`真实帧率 = 显示率 / 2`，预测帧补另一半 → 屏幕正好等于显示率。
- 我们的实现：`vk_framegen_pacing()` 返回 1 时，引擎限帧写 `目标/2`，DisplaySoloist hint 保持显示率。
- **上限要跟随面板**（120），不要写死 60（我们曾写死 60，导致设置 120 也只跑出 30+30=60）。

#### 2.3.6 喂帧连续性
- 官方流程**每个真实帧都 dispatch**。我们曾「相机没重算就整帧跳过」，kit 历史断档，
  下一个预测帧就跨缺口混合（发暗/重影）。
  修法：相机新鲜度放宽到 16 帧（静止相机不再断档，事件相机仍进不来）。
- 加 `clean_run` 计数：任何缺口（无相机 / 无深度 / dispatch 失败）清零，**连续喂满 3 帧**才送显预测帧。

#### 2.3.7 相机识别（残余风险，移植时优先查）
【本渲染器特有】XEG 超分模式下 jitter 关闭，原有「用 jitter 后的 m8/m9 在 draw 的 uniform buffer 里
匹配出到底哪个 capture 被渲染用」的机制失效（`matched_seq` 恒为 0），我们一直喂「最后一次捕获」。
如果游戏一帧内会为**多个相机**算投影，就可能喂错相机 → 运动场仍然错。
移植时建议：把匹配改成「用未 jitter 的投影矩阵在场景 draw 的顶点 uniform buffer 里逐帧匹配」，
并每帧重新匹配（现在的实现只匹配一次就固定下来）。

#### 2.3.8 悬浮 FPS 读数
读数要 `游戏送显数 + 预测帧送显数`，否则插帧后显示的是渲染率（30）而不是屏幕帧率（60/120）。

#### 2.3.9 manifest
`GraphicsAccelerateKit_FusionAware=Vulkan` **只在系统送显模式需要**；游戏送显模式留着会让系统
对我们送显的两帧再插一次（闪烁 / 生成帧观感不对的嫌疑）。BY_GAME 去掉它。

### 2.4 踩坑清单（现象 → 根因 → 修法）

| # | 现象 | 根因 | 修法 |
|---|---|---|---|
| 1 | dispatch 全部 accepted 但系统侧永不插帧 | 缺 `GraphicsAccelerateKit_FusionAware`（**系统送显**才需要） | BY_SYSTEM 加；BY_GAME 去掉 |
| 2 | dispatch 每次返回 `1009500002 FG_CONTEXT_NOT_ACTIVE`（`IsActive` 却是 true） | 系统送显路径在本机/调试包上没就绪 | 改 BY_GAME |
| 3 | 「超出来是黑帧」+ 闪 | 颜色输入采样了 `VK_NULL_HANDLE` 的 view，且被横向拉伸 | 直接给送显纹理，不拷贝不缩放 |
| 4 | 生成帧发虚/发暗 | 颜色 2848×1320（还被拉伸）、深度 1564×880，像素不对应 | 深度重采样到颜色尺寸 |
| 5 | 相机一动预测帧就扭曲（静止时完美） | **矩阵被转置**（行向量 → 列主序） | 原样拷贝 |
| 6 | CvvZ 传错 | 在 probe 阶段读 `nvn_depth_mode()`（游戏还没设成 1） | 固定传 3；depth-mode-0 的重映射折进矩阵 z 列 |
| 7 | 抖动/时间倒流 | 真帧先送显、预测帧后送显 | 预测帧先送显（submit 与 present 之间） |
| 8 | 进场/过场时半暗闪烁 | kit 历史里混进了黑屏帧；跳帧导致跨缺口混合 | 每帧都喂 + 连续 3 帧才送显 |
| 9 | 1FPS / 每 3 秒 surface 重建 | 第二 present 先 acquire 再跳过 dispatch，吞掉 swapchain 图 | 先 dispatch 再 acquire；任何失败都要把图还给 swapchain |
| 10 | 双 present 闪烁 | MAILBOX 丢帧 + 游戏 240fps 限帧 | 强制 FIFO + 渲染率降到显示率一半 |
| 11 | 设置 120 只跑出 60 | 我们把节奏上限写死 60 | 上限跟随面板 120 |
| 12 | 悬浮帧率显示 30 | 只数了游戏送显 | 加预测帧送显数 |
| 13 | 结构体布局隐患 | `frameIdx` 镜像成 `uint32_t` | 按参考改回 `uint8_t` |
| 14 | **开了超帧帧率反而更低**（log 里 `predicted 0`、`kit collecting` 一直涨、`rebuilding the context` 刷屏） | 渲染器在 MSAA resolve 与替身图之间切换同尺寸颜色纹理，被当成“缓冲区变了”每帧重建 context → kit 3 帧历史每帧清零 → 永远 COLLECTING（无预测帧），但渲染率和 dispatch 开销照付 | **只有尺寸/格式变化才重建 context**；同尺寸换颜色图只销毁并重建 `cin` 的 `FG_Image`+view，context 保持 |
| 15 | 仅开超帧（不开超分/加速预设 Off）时 `captures 0`、全程 camera miss、predicted 0 | 相机挂钩 `camjit_init()`、draw 捕获 `FsrDraw` 填充、`fsr.c vk_fsr_init()` 都只在 `g_config.fsr` 时启用；且 `g_fsr_output` 只在 FSR 分支设置 | 三处条件加上“开超帧”判断；仅开超帧时 `vk_fsr_init` 初始化 rw/rh/ow/oh（用渲染尺寸）并 `camjit_capture_only(true)` + `camjit_set(true,...)`，开启相机/深度追踪但不启用任何缩放 |
| 16 | 没开超分时 `rw/rh = 0x0`，追踪尺寸为 0 | 同尺寸赋值顺序写错（先 log/早退，后取 `g_render_size`） | 先取 `rw= g_render_size[0]…` 再判断早退 |
| 17 | 没有预测帧时也被半速（更显得掉帧） | pacing 用 `dispatch_ok || ok_streak>0`，`ok_streak` 会在无预测帧时继续衰减 30 帧 | pacing 只认 `dispatch_ok`（真有预测帧才减半）；FPS 用单一计数 `vk_framegen_shown()` = 真实送显 + 预测送显 |
| 18 | 合并上游时冲突大片、Linux/安卓行为被改 | 上游已有同名 `framegen.c/.h`（AMD FSR/Light 帧生成，Windows/安卓/Linux） | OHOS GA 实现改名 `ohos_framegen.c/.h` 并整体 `#ifdef MHGU_OHOS`；上游 `framegen.c/.h` 一行不动；开关用独立 config 字段 `ohos_framegen`（不与 `[Upscaler] FrameGeneration` 的 `framegen` 冲突）；上游 `device/fsr/exec/vi` 的挂点全加 `#ifdef MHGU_OHOS` |

### 2.4.1 开关设计（与加速预设解耦）

把超帧做成**一个独立开关**，不要让启动器硬编码 env、也不要与超分/VRS 预设捆绑：

| 层 | 实现 |
|---|---|
| Config | `g_config.ohos_framegen`（默认 0，**独立字段**，不与上游 `[Upscaler] FrameGeneration` 的 `g_config.framegen` 冲突）；ini `[Graphics] FrameGen = Off|On`；`MHGU_FRAMEGEN` env 覆盖 |
| 超分开关 | `g_config.upscale`（默认 1）；ini `[Graphics] Upscale`；写 `fsr` + `accel_preset`（on → ACCEL_BALANCED，off → ACCEL_OFF），旧 `AccelPreset` 仅留 ini 兼容，UI 不再有预设 |
| 设置面板 | **HMOS 页最上方**：「超分（XEngine）」「超帧（帧生成）」两个独立开关（中文），不再叫「加速预设」 |
| 源文件 | 我们的实现在 `runtime/nvn/vulkan/ohos_framegen.c/.h`；上游通用 `framegen.c/.h`（AMD FSR/Light 帧生成，Windows/Android/Linux）**完全不动**；本实现整体包在 `#ifdef MHGU_OHOS` 里，其它平台为零影响 |
| 门控 | `vk_framegen_wants_fg()` / `wants_present()` / `wants_fifo()` **三者统一读 `g_config.ohos_framegen`**；关掉时 FIFO 也立即恢复 |
| 启动器 | 只把 ini 交给 native，不 `setEnv('MHGU_FRAMEGEN', '1')` |

**为什么**：超帧改的是整个送显节奏（半速渲染 + 双 present + FIFO），和超分/VRS 是两条独立的取舍；
捆绑在一起会导致「只想开超分」的用户被迫接受超帧的节奏变化，且排查时无法单独 A/B。

### 2.5 诊断方法论（这次真正起作用的三招）

**① 三图 dump（最有用）**
每 N 个预测帧把 **预测帧 / 本帧真实帧 / 上一帧真实帧** 都存成 PNG，并打印非黑像素包围盒：

```
[framegen] dump predicted -> shots/fg_pred_030.png (2346x1320, non-black box 0,0 - 2345,1319)
[framegen] dump real      -> shots/fg_real_030.png (...)
[framegen] dump previous  -> shots/fg_prev_030.png (...)
```
离线量化（numpy/PIL）：平均绝对差、梯度能量、拉普拉斯能量比、逐 cell 亮度比。
判据：`pred≈real`（静止）→ 正常；`pred = 0.5×real`（大片像素）→ 与黑帧/旧帧混合；
`pred` 是 `real` 的稳定缩放/位移版 → 矩阵或深度错。

**② 计数器日志**（每 240 帧一行）
```
[framegen] frames N (camera misses M, kit collecting C, predicted P)
```
相邻两行做差除以时间差，直接得到 **渲染帧率 / 预测帧率 / 屏幕总帧率**。

**③ 录屏定量分析**
- `d(i,i+1)` vs `d(i,i+2)`：真实帧之间 vs 真实↔预测帧。**正常时 `d1 < d2`**（预测帧夹在中间）；
  `d1 ≫ d2` 就是预测帧离真实帧很远（矩阵/深度错）。
- LK 光流位移场 + 相位相关 + ORB 仿射拟合：判断是**全局缩放/位移**（矩阵错）还是**逐物体位移**（深度错）。
- 位移场在相邻两对之间的相关系数：接近 1 = 稳定系统性错误；接近 0 = 噪声。
- 按奇偶帧统计亮度/锐度：交替 = 真实/预测交替；亮度交替 = 混合了黑帧。

**关键日志行清单**：`libframegeneration.so resolved`、`configure: colour … resampled to …`、
`context created and activated (IsActive true)`、`first predicted frame`、`dump …`、`dispatch error N`、
`predicted present failed`、`disabled: …`。

### 2.6 验收标准 & 已知残余

**验收（final74 实测）**
- 稳态：渲染 30.0/s + 预测 30.0/s = **屏幕 60.0/s**（120 面板下 final75 目标 60+60=120）。
- `d(i,i+1)=9.85 < d(i,i+2)=14.02` → 预测帧确实夹在两真实帧之间（真插值）。
- 奇偶帧亮度一致（78.08 / 78.16）→ 无黑帧/半暗帧。
- 预测帧比真实帧软约 5~8%（kit 自身重采样），可接受。

**已知残余**
- 预测帧略软（kit 重采样损失）。
- 进场淡入时，kit 会把黑屏帧与场景帧混合（正确插值，但观感是几帧半暗）。
- **系统送显（BY_SYSTEM）在本机未跑通**：meta-data 齐、`IsActive=true`，dispatch 仍报 `1009500002`；
  第三方项目（VintagePomeloPro）在别的机型上跑通过，调试签名即可，**不是签名白名单问题**。
- 相机识别（§2.3.7）未做逐帧匹配，多相机场景仍有风险。

---

### 2.6.1 直接照抄：最小文件清单（OHOS 项目）

一个能把这套跑起来的最小集成（与上游已有 framegen.c 共存时按此命名）：

| 文件 | 作用 |
|---|---|
| `ohos_framegen.c/.h` | 全部超帧实现：结构体镜像、dlopen、配置/Activate/3 图、dispatch、预测帧送显、dump、降级（整文件 `#ifdef MHGU_OHOS`） |
| `device.c` | 挂点（全部 `#ifdef MHGU_OHOS`）：`backend_present` 后 `vk_framegen_record(vk_cmd(), b)`；`frame_end` submit 之后、`vkQueuePresentKHR` 之前 `vk_framegen_predicted_present()`；FIFO 强制 `vk_framegen_wants_fifo()`；`vk_window_fb(img)` 导出；`vk_framegen_probe()` |
| `fsr.c` | 相机/深度输入：`vk_fsr_framegen_depth()`（场景深度图）、`vk_fsr_framegen_camera()`（矩阵不转置、z 列重映射）、`frame_camera` 新鲜度 +16（仅 OHOS 宏内）；仅开超帧时的追踪初始化（`#ifdef MHGU_OHOS`） |
| `exec.c` | `FsrDraw` 的捕获条件加“开超帧”（`want_ga`）；`vk_fsr_draw` 调用条件同样加；`vk_present_persistent_set` / `vk_present_draw_set`（预测帧绘制用持久 descriptor，不能用每帧复位的池） |
| `camera_jitter.c/.h` | `camjit_init` 挂钩条件加开超帧；`camjit_capture_only()`（记录相机不抖动）；`camjit_seq()` |
| `vi.c` | pacing：开超帧时 `display = min(target, 120)`；`want = display/2` |
| `config.c/.h` | 独立开关字段（`ohos_framegen` / `upscale`）、ini 键与 env 覆盖 |
| `overlay.cpp` | 悬浮 FPS 用 `vk_framegen_shown()`（真实送显 + 预测送显） |
| `settings_panel.cpp` | 两个独立开关（超分/超帧）放同一页、汉化 |

**调度顺序（一帧内），照此顺序写就不会错**：

```
1. 渲染真实帧到颜色纹理（含 HUD），vk_ms_resolve 完成
2. vk_framegen_record(vk_cmd(), color_backend)   ← 深度 blit + barrier + HMS_FG_Dispatch_VK（录进主 cb）
3. 游戏/渲染器 submit 主 cb                     ← kit dispatch 随之完成
4. vk_framegen_predicted_present()               ← acquire 第二张 swapchain 图，用 kit 输出画进窗口，画 UI，submit，present
5. vkQueuePresentKHR(真实帧)                     ← 真实帧随后上屏
（节奏：pacing==1 时游戏渲染目标减半；无预测帧时不减半）
```

## 3. 超分（XEngine 空域超分）

- 文件：`runtime/nvn/vulkan/xeg_upscale.c/.h`，dlopen `libxengine.so`，
  `HMS_XEG_CreateSpatialUpscale / CmdRenderSpatialUpscale / DestroySpatialUpscale`。
- 接入点：**送显前最后一帧全屏图**（我们接在 `fsr.c hud_start()`：把 3D 场景图 H 超分进输出尺寸的替身 H'）。
- 路由（OHOS）：`[Upscaler] Method` 的 fsr3 / sgsr2 / fsr / 未设置**全部**走 XEG；`off` 显式关闭；
  PC/Android 编译成 stub，语义零变化。
- 附带收益：Maleoon 935 上 FSR3 创建上下文本来就失败（`ffx_vk.cpp:967 error 0x8000000d`），XEG 接管后不再出现。
- **必须关 jitter**：XEG 只有空间放大，不会像 FSR 那样补偿 jitter，画面会抖。
  我们用 `camjit_capture_only(true)`（只记录相机、不施加 jitter）——这样超帧仍然拿得到相机。
- 真机证据：`[xeg-sr] XEngine spatial upscale available`、`[xeg-ai] active 1564x880 -> 2346x1320 sharpness=0.80`。

## 4. VRS（XEngine 自适应着色率）

- 文件：`runtime/platform/ohos_xengine_vrs.c` + `device.c` + `exec.c`。
- 门控：GPU 支持 `attachmentFragmentShadingRate` 才开 `VK_KHR_fragment_shading_rate`（只开 attachment 特性，游戏管线零影响）。
- **四件套必须照官方 codelab**（我们最初按自己理解写错过）：
  1. rate image usage 要带 `VK_IMAGE_USAGE_FRAGMENT_SHADING_RATE_ATTACHMENT_BIT_KHR`；
  2. rate image 用 **LINEAR** tiling；
  3. `texel = adaptiveTileSize`（16），不是设备上报的最大 texel（Maleoon 上报 32×32）；
  4. 主 pass 声明 rate attachment 用 `VK_IMAGE_LAYOUT_FRAGMENT_SHADING_RATE_ATTACHMENT_OPTIMAL`，
     并做 `GENERAL ↔ FSR_ATTACHMENT` 两次屏障；设备开 `pipelineFragmentShadingRate`。
- rate image 由 pass begin 之前的 `HMS_XEG_CmdDispatchAdaptiveVRS` 填充。
- 真机证据：`[xeg-vrs] enabled: tile=16 sensitivity=0.50`、`rate attachment: texel 32x32 (min 8x8)`、
  `rate image 98x55 (texel 16x16) for pass 1564x880`。

## 5. 相关但独立的经验

- **DisplaySoloist / reportFrameRate**：启动器把 ini 的 FPS 夹到 120 再 `reportFrameRate`（240 会超 displaySync 范围，
  启动器 401）；超帧开启时 hint 保持显示率，引擎限帧写一半。
- **present 模式**：超帧双 present 必须 FIFO。
- **启动器**：不要自动 `beginPlay()`，恢复偏好后停在启动器；`MHGU_SAVE_DIR` 要提前设置。
- **降级原则**：任何一步失败都回落到「只显示真实帧」，绝不留下半建资源。
- **交付**：HAP 走 `scripts/sign-offline.sh`（离线三件套签名），不要用 HoKit/CDP/HapSigner。

---

## 6. 移植检查清单

- [ ] 头文件不在 sysroot → 按 API 参考镜像结构体（**`frameIdx` 是 `uint8_t`**）
- [ ] dlopen，不链接；缺库时静默关闭
- [ ] context 一次性配置后 Activate，**运行中不重配**（缓冲区变化整体重建）
- [ ] 颜色输入 = 送显纹理本身（不拷贝/不缩放）
- [ ] 深度与颜色同尺寸（不同就 blit NEAREST + 格式能力检查）
- [ ] 矩阵**原样拷贝**（行向量 guest → 列主序 kit）；depth-mode-0 重映射改 **z 列**
- [ ] CvvZ 固定 3；`SetDepthStencilYDirectionInverted(false)`
- [ ] 预测帧首次 `initialSync = UNDEFINED`；`COLLECTING` 不送显
- [ ] 预测帧**先**送显（submit 与 present 之间），几何与真实帧一致，两帧都画 UI
- [ ] present 模式 FIFO；渲染率 = 显示率/2；显示率上限跟随面板
- [ ] 每帧都 dispatch；连续 3 帧才送显（`clean_run`）
- [ ] 相机识别：确认「喂给 kit 的相机就是渲染这帧的相机」（多相机场景要逐帧匹配投影矩阵）
- [ ] BY_GAME 不留 `GraphicsAccelerateKit_FusionAware`
- [ ] FPS 读数 = 真实送显 + 预测送显（单一计数 `vk_framegen_shown()`）
- [ ] 同尺寸换颜色纹理只重绑 FG 颜色句柄、不重建 context（否则 3 帧历史清零 → predicted 0）
- [ ] 仅开超帧（不开超分）时相机/深度追踪也要初始化（`camjit_init`/`FsrDraw`/`vk_fsr_init` 条件加超帧开关）
- [ ] pacing 只在 `dispatch_ok` 时半速；与项目已有 `framegen.c` 共存时改名 `ohos_framegen.c/.h` + 独立 config 字段
- [ ] 超帧独立开关（设置面板 + ini，默认 Off），dispatch / 预测帧送显 / FIFO / 节奏统一由它门控（§2.4.1）
- [ ] 加三图 dump 开关 + 计数器日志（§2.5），出问题能立刻定位

## 7. 我们仓库里的代码索引

| 文件 | 作用 |
|---|---|
| `runtime/nvn/vulkan/ohos_framegen.c/.h` | OHOS GA 超帧全部实现（context/配置/三图/dispatch/预测帧送显/dump/降级），三个门控统一读 `g_config.ohos_framegen` |
| `runtime/nvn/vulkan/framegen.c/.h` | 上游通用帧生成（Light / FSR 3.1），本 PR 不动 |
| `runtime/config.h/.c`、`runtime/settings_panel.cpp` | 独立开关 `[Graphics] FrameGen` / `[Graphics] Upscale`，HMOS 页最上方两个中文开关 |
| `runtime/nvn/vulkan/fsr.c` | 导出 `vk_fsr_framegen_depth()` / `vk_fsr_framegen_camera()`（**矩阵在这里组装，坑在这**）；相机匹配 `camera_match()` |
| `runtime/hle/camera_jitter.c/.h` | 相机捕获（`CamRecord`）、jitter、capture-only |
| `runtime/nvn/vulkan/device.c` | `backend_present` / `frame_end`（预测帧送显挂点）、swapchain、present 模式 |
| `runtime/hle/vi.c` | 引擎限帧 + DisplaySoloist hint（节奏） |
| `runtime/overlay.cpp` | 悬浮 FPS 读数 |
| `runtime/nvn/vulkan/xeg_upscale.c/.h` | XEG 空域超分 |
| `runtime/platform/ohos_xengine_vrs.c` | 自适应 VRS |
| `docs/ohos-accel/framegen-official-audit.md` | 逐条对照官方的审计表（本轮改动依据） |
| `docs/ohos-accel/DELIVERY-REPORT.md` | 十四~十九节：超帧完整排障史 |

## 8. 参考资料与抓取方法

**华为文档站（可编程抓取，绕开 SPA）**
```
POST https://svc-drcn.developer.huawei.com/community/servlet/consumer/cn/documentPortal/getDocumentById
body: {"objectId":"<id>","language":"cn"}
```
常用 objectId：`_graphics_accelerate`、`frame-generation-base-8h`、`frame-generation-vk-8h`、
`fg-dispatch-description-vk`、`fg-image-info-vk`、`fg-image-sync-vk`、`fg-integration-info`、
`fg-context-description-vk`、`fg-resolution-info`、`fg-image-format-vk`、`fg-algorithm-mode-info`、
`fg-mat4x4`、`fg-dimension2-d`。目录树：`getCenterFullCatalogTree`（centerPrefix=`doccenter`）。

**官方 Sample**：`framegen-sample/`（`entry/src/main/cpp/Begin/hellovk.cpp`）——矩阵转换函数、
帧循环顺序、图像 usage/extent、深度 view aspect 的权威参照。

**第三方成功项目（证明调试签名也能跑通系统送显）**
- `yifengling0/VintagePomeloPro`（`feature/gamescope-framegen`）：真机 BY_SYSTEM 插帧 26→57 FPS；
  文档第 4 条「系统送显需要 FusionAware 元数据」、第 7 条「SetTargetFps 首次上架后才生效」。
- `MinamiJogen/HarmonyOS-GTA-V`：FusionAware meta-data 的构建脚本写法。

**官方 VRS codelab**：XEngineKit-Adaptive-VRS-Vulkan（rate image usage/tiling/texel/pass 布局四件套）。
