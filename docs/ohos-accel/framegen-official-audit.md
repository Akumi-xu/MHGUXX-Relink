# 超帧（内插模式 / 游戏送显）逐条对照官方文档的审计与方案

依据（2026-12-28 抓取，权威原文）：
- 华为开发者文档「超帧功能开发 > Vulkan 平台 > 内插模式」流程 + 示例代码（用户提供 MHTML，已转文本）
- API 参考 `frame_generation_base.h` / `frame_generation_vk.h` / `FG_*` 结构体页（developer.huawei.com
  harmonyos-references，经文档站 servlet `getDocumentById` 取回，objectId 见文末）
- 官方 Sample `framegen-sample/entry/src/main/cpp/Begin/hellovk.cpp`

## 一、官方契约（原文要点）

| 步骤 | 官方要求 |
|---|---|
| 1 | `HMS_FG_CreateContext_VK`：instance / physicalDevice / device / `framesInFlight`（[1,2]；上一帧送显的同时下一帧已在渲染 → 2）/ `fnVulkanLoaderFunction` 不为空 |
| 2 | `HMS_FG_SetAlgorithmMode_VK`（必选）：`FG_PREDICTION_MODE_INTERPOLATION` + `FG_ME_MODE_BASIC` |
| 3 | `HMS_FG_SetResolution_VK`（必选）：inputColor / inputDepthStencil / outputColor，示例三者都等于 swapchain extent（即真实帧缓冲区尺寸） |
| 4 | `HMS_FG_SetCvvZSemantic_VK`：示例固定 `FG_CVV_Z_SEMANTIC_ZERO_TO_ONE_FORWARD_Z`（=3） |
| 5 | `HMS_FG_SetImageFormat_VK`：颜色 / 深度模板 / 颜色，填真实格式 |
| 6 | `HMS_FG_SetDepthStencilYDirectionInverted_VK(ctx, false)` |
| 7 | `HMS_FG_SetIntegrationMode_VK`：`FG_PRESENT_BY_GAME`(=0)，三个 bool 全 false（内插模式才生效） |
| 8 | `HMS_FG_Activate_VK`（激活前必须已完成 2、3；**激活后不再改配置**） |
| 9 | `HMS_FG_CreateImage_VK` ×3：真实帧颜色、深度模板、预测帧（Activate 之后） |
| 10 | 每帧 `HMS_FG_Dispatch_VK`：`inputColorInfo` / `inputDepthStencilInfo` / `outputColorInfo` 三者同步状态都是 `{SHADER_READ, SHADER_READ_ONLY_OPTIMAL, FRAGMENT_SHADER}`；预测帧**首次**使用 initialSync 为 `{0, UNDEFINED, TOP_OF_PIPE}`；`viewProj`/`invViewProj` 为 4x4 **列主序**；`frameIdx` 为 `uint8_t` 且 < framesInFlight；返回 `FG_COLLECTING_PREVIOUS_FRAMES`（内插需 3 帧历史）时**没有预测帧** |
| 帧序 | 官方循环：**先送显预测帧，再送显真实帧**（预测帧在上一真帧与当前真帧之间） |
| UI | 官方在预测帧和真实帧上都绘制 UI |
| 结构体 | `FG_DispatchDescription_VK` 成员顺序：inputColorInfo, inputDepthStencilInfo, outputColorInfo, viewProj, invViewProj, vkCommandBuffer, frameIdx(uint8_t) |

## 二、我们代码与官方不一致之处（final68/69 实测代码）

| # | 官方 | 我们（final68/69） | 后果 |
|---|---|---|---|
| 1 | 颜色输入是真实帧颜色缓冲区本身 | 把真实帧（2346x1320）用 present 管线**拉伸**画进 2848x1320 的拷贝 cin2，且采样用的 `g_fgp.cin_view` **从未被赋值（VK_NULL_HANDLE）** | 送给 kit 的颜色是**未定义/全黑** → 预测帧黑帧、闪烁（这就是「超的是黑帧」的直接原因） |
| 2 | 颜色与深度同分辨率（示例都等于真实帧尺寸） | 颜色 2848x1320（还被横向拉伸 1.214 倍），深度直接给 1564x880 | 颜色/深度像素不对应，运动估计失效 |
| 3 | 三者分辨率 = 真实帧缓冲区尺寸 | 配置成 swapchain extent 2848x1320 | 与真实缓冲区不符，且引出 #1 的拉伸 |
| 4 | 激活前一次配置完，之后不改 | probe 阶段用占位尺寸建 context 并 Activate，首帧再 `Deactivate → SetResolution/SetImageFormat → Activate` | 违反「激活后不改配置」；且 probe 早于游戏 device 初始化 |
| 5 | CvvZ = ZERO_TO_ONE_FORWARD_Z(3) | probe 时读 `nvn_depth_mode()`（此时游戏还没设成 1）→ 传了 0（日志：`CvvZ semantic 0 (game depth mode 0)`，紧接着 `[nvn] depth mode 1`） | 告诉 kit 的裁剪空间约定是错的 → 深度重建错 |
| 6 | framesInFlight=2（边送显边渲染），frameIdx 轮换 | `framesInFlight=1`、`frameIdx=0` 常量 | 与渲染器实际并行度（device.c `FRAMES 3`，等 3 帧前的 timeline）不符 |
| 7 | `frameIdx` 是 `uint8_t` | 镜像成 `uint32_t` | 布局与官方头不一致（值 0/1 时侥幸等价） |
| 8 | 先送显预测帧，再送显真实帧 | 真帧先送显（游戏 present），随后 `vk_framegen_second_present()` 再送预测帧 | 显示顺序 N → N-0.5 → N+1…，时间倒流 → 抖动 |
| 9 | 预测帧首次 initialSync = UNDEFINED | 一直给 SHADER_READ_ONLY | 与官方首次用法不同 |
| 10 | 预测帧上也画 UI | 第二 present 只画预测图 | ImGui overlay 只有一半帧有 |

## 三、方案（final70，已实现）

1. **颜色输入直接给真实帧颜色缓冲区**（`backend_present` 将要送显的那张纹理，含 HUD），不再拷贝、不再拉伸；按 `FG_ImageSync_VK` 声明在 dispatch 前后做 `GENERAL ↔ SHADER_READ_ONLY_OPTIMAL` 转换（渲染器全局 GENERAL 不变式）。
2. **深度重采样到颜色缓冲区的尺寸**：自建 depth 图像（真实深度格式，`DEPTH_STENCIL_ATTACHMENT | SAMPLED | TRANSFER_DST`，view 用 `DEPTH|STENCIL`，与官方示例一致），每帧 `vkCmdBlitImage`（DEPTH aspect、NEAREST）把 1564x880 场景深度写进去；启动时用 `vkGetPhysicalDeviceFormatProperties` 检查 `BLIT_SRC/BLIT_DST` 并打印，不支持就明确关闭。
3. **分辨率三者统一 = 真实帧颜色缓冲区尺寸**（2346x1320），`SetResolution` 一次填完。
4. **一次性配置 + Activate**：context 改为**首帧（颜色+深度+相机齐备时）**创建，2~7 步一次配完再 Activate，之后不再改配置；真实帧缓冲区变化时整体重建 context。
5. **CvvZ 固定 ZERO_TO_ONE_FORWARD_Z**，并把 NVN depth-mode-0 的 `z=(z+w)*0.5` 重映射折进 `viewProj`（fsr.c `vk_fsr_framegen_camera` 的 z 行 = 0.5*z 行 + 0.5*w 行）后再求逆——矩阵描述的就是深度缓冲区实际存的裁剪空间。
6. **framesInFlight=2，frameIdx 0/1 轮换**；镜像里 `frameIdx` 改成 `uint8_t`。
7. **帧序改成官方顺序**：device.c `frame_end` 在「游戏 submit」与「游戏 present」之间调用 `vk_framegen_predicted_present()`（预测帧先上屏，真帧后上屏）；删除原来的 `vk_framegen_second_present()` 调用点。
8. **预测帧首次 initialSync = `{0, UNDEFINED, TOP_OF_PIPE}`**，之后才是 SHADER_READ_ONLY；dispatch 返回 `FG_COLLECTING_PREVIOUS_FRAMES` 时**不送显**任何预测帧（官方：此时没有预测帧）。
9. **预测帧上也画 UI**（`overlay_draw`），与官方「两帧都画 UI」一致。
10. 去掉 BY_GAME 下无效的 `SetTargetFps` / `SetUiPredictionEnabled`（参考文档明确：仅系统送显模式生效）。

## 四、参考文档 objectId（可复现）

`getDocumentById`（POST `https://svc-drcn.developer.huawei.com/community/servlet/consumer/cn/documentPortal/getDocumentById`，
body `{"objectId":"<id>","language":"cn"}`）：
`_graphics_accelerate`、`frame-generation-base-8h`、`frame-generation-vk-8h`、`fg-dispatch-description-vk`、
`fg-image-info-vk`、`fg-image-sync-vk`、`fg-integration-info`、`fg-context-description-vk`、`fg-resolution-info`、
`fg-image-format-vk`、`fg-algorithm-mode-info`、`fg-mat4x4`、`fg-dimension2-d`。
目录树：`getCenterFullCatalogTree`（centerPrefix=`doccenter`）。

## 五、状态

- 代码已实现并编译通过（OHOS arm64 + linux null），包：`hap-build/mhguxx-relink-ohos-final70.hap`
  md5 `94290ede187f2852dc86530c55ec7fe7`。
- **未装机验证**：2026-12-28 08:2x 起设备 192.168.2.247 不在网络（ping 100% 丢包、hdc 连不上）。
  装机后进村庄看日志关键字：`[framegen] configure: colour ... depth ... resampled to ...`、
  `[framegen] context created and activated (IsActive true)`、`[framegen] first predicted frame: 2346x1320`。
