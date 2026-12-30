# 特效接入约定

## 一帧调用

```c
#include "xjfx.h"
#include "xj_envelope.h"
#include <string.h>

int emit_example(const float view[16], const float projection[16],
                 XjVec foot, XjVec shoulder, XjVec neck, unsigned actor,
                 unsigned ms, unsigned phase_age, const XjSink *sink) {
    XjFrame f = xj_defaults();
    memcpy(f.view, view, sizeof f.view);
    memcpy(f.projection, projection, sizeof f.projection);
    XjCapsule limb = {shoulder, neck, 85};
    f.owner = actor;
    f.foot = foot;
    f.ms = ms;
    f.time = ms * .06f;
    f.body = &limb;
    f.body_count = 1;
    xj_envelope(&f, XJ_FLASH, phase_age, 0, 0);
    return xj_draw(&f, sink);
}
```

先从 xj_defaults 初始化，默认视口为 1280×720。矩阵按列存储，世界坐标以 GU 单位传入，Y 向上，相机朝局部负 Z，深度在 0 到 1。time 采用每秒 60 单位的模拟时间，ms 为毫秒。切场、换相机或变更关节顺序时递增 epoch。切换 owner 会清空历史。owner 为非零稳定实例号。每个模块使用一个活动目标，单线程调用，不可重入。输入指针只在本次调用内有效。

每帧调用一次，包括无光效时，以便积累残影历史。可直接传入 stage、charge、alpha、focus 和 flash_age，也可使用 xj_envelope 生成固定阶段内的亮度曲线。XJ_OFF 关闭身体光效。XJ_CHARGE 为蓄势，XJ_FLASH 为闪亮。动画的事件来源和起止帧由调用者提供。

## 身体与动作

- 每个 XjCapsule 含两个世界空间端点和一个半径。总数不超过 160。先在最多 64 段的中间取点，再给长段补充靠近两端的点，总数最多 80。端点相同时得到一个挂点。位置按相机重新投影，烟迹使用 16 帧环形历史。
- palette 依次为红、紫、橙和银白。density 控制烟焰与火星，opacity 控制透明度，aura_size 控制尺寸。范围见头文件。
- 屏幕上缺少可用身体挂点时，核心会尝试在猎人附近绘制。传入本地猎人的脚底坐标 foot。屏外目标、缺少关节和深度遮挡分别处理。深度遮挡本身不会触发转移。
- 残影由 echo_age 启动，负值关闭，0 至小于 31 播放。普通贴图路径可提供 20 个世界关节，索引 13 留空，2 为躯干，4 为头部，6 和 10 为肩部，16 和 19 为脚部。缺少整套关节时传 NULL。三种残影配色与身体配色独立。
- xj_draw 的返回值报告身体光效路径。XJ_BODY 代表怪物，XJ_HUNTER 代表深度猎人光，XJ_ARCS 代表光弧，XJ_NONE 可伴随残影绘制。XJ_INVALID 会清空历史。要手动清空可调用 xj_reset。

## Relink 0.2 深度接入

examples/relink/glavenus.c 使用 Relink 的 V2 观察回调确认物种和实例，在 GU 1.4.0 中按位置匹配身体根节点，读取当前 BDD 形状与关节矩阵。读取分块上限为 4096 字节。校验版本、表长、索引、半径与端点距离。若未获得有效形状则改用 V2 的 watch_joints。仅支持单只普通斩龙，近距离同场多只时的位置匹配不可靠。此示例不保留游戏资源。

增强模式沿用先觉核心、原版顶点着色器、烟雾图集和亮度曲线。采用专用的 vulkan/layer.c 和 veil.frag。原始 768×3840 图集分为两份 768×1920 的数据，上传时左右排列为 1536×1920。着色器转换采样坐标，保留原有像素和帧序。每帧可暂存最多 49152 个顶点。宿主的 HUD 回调提交图集标记，Vulkan 层在场景结束时记录深度快照与顶点更新，在该标记处绘制并恢复宿主绑定。增强模式只为怪物效果保留一层当前深度。

XianjueFX.exe 从同目录查找 mhguxx-relink.exe，为本次启动指定 VK_LAYER_PATH 和 VK_INSTANCE_LAYERS。它依赖标准目录 runtime_mods/xianjue-fx-glavenus/depth，不覆盖注册表和游戏配置。仅在 XJFX_DIAGNOSTICS 存在时，适配层才会覆盖进程工作目录里的 xj_depth.log。深度模式日志里 depth=1 表示特效走专用着色器，segments 表示提交给特效库的身体段数，route=8 是怪物路径，queued=1 表示成功交给渲染端。需同时检查图层日志和实机画面。

设备、图集、管线或深度快照尚未就绪时使用普通模式，最多取 16 个身体段中心以适应顶点预算。若驱动无法创建游戏设备，则应直接运行游戏原来的可执行文件。当前实现只适配单设备和串行录制。不能把不同模组的同尺寸纹理或多个 Vulkan 特效层混合使用。

## Relink 普通场景接口

[原生场景接口](https://github.com/MHRelink/MHGUXX-Relink/blob/master/docs/RUNTIME-MODS-API.md#rm_native_scene_submit_v1-pr-23-optional-depth-tested-scene-geometry) 使用齐次裁剪坐标和 0xRRGGBBAA。适配器在活动帧注册一张 768×708 的 RGBA8 图集，由 native655.bin 和程序生成的柔光组成。每帧提交一批，超出 6144 顶点时丢弃整批并返回 -2，不截断三角形。建议先减少身体段与密度。宿主确认排队后仍可能跳过不匹配的场景。普通三角形路径使用近似深度，光弧和残影按前景绘制，不具备原版着色器的轮廓采样。

[怪物接口](https://github.com/MHRelink/MHGUXX-Relink/blob/master/docs/RUNTIME-MODS-MONSTERS.md) 有两种接法。

1. 对于已有物种，见 glavenus.c。空动作槽和默认回复保留游戏行为。当身体数据不可用时，xj_watch 按 watch_joints 的掩码复制最多 16 个有效挂点，使用 GU 1.4.0 的视口回调读相机。该接口依赖具体游戏版本，其他版本须先适配。连续缺帧时停止绘制。示例按 60 个模拟单位每秒，循环 69 个单位蓄力、24 个单位爆发和消退、9 个单位间歇。在看不到斩龙时丢弃猎人光弧，避免把怪物当前目标当作本地猎人。
2. 在已有自定义 V2 控制器里声明 callback、actions 和 pose_joints，动态解析 rm_native_monster_pose_v1。回调内取得含相机的 RmMonsterPoseV1 后，使用 xj_attach 将关节槽位对和半径转为独立的 XjAttachment。槽位按声明顺序编号。缺失任何一个指定关节时放弃该次更新。保持输出结构地址不变，设置 dst.f 的动画时钟和阶段，再在 host.frame 中调用 xj_scene_draw 和 xj_submit。此路径在模拟数据上验证过。

## 在其他 MOD 中复用

单目标控制器可在 V2 回调内调用 `xj_watch(&attachment, view, radius, foot)`。传入非零实例号、有效半径和本地猎人的位置。只使用回调内可读的数据。返回 0 时跳过本次绘制，返回 1 时将当前相机矩阵、动画时钟、epoch 和阶段写入 `attachment.f`。若只需要怪物效果，仅在返回 XJ_BODY 时提交。

在 host.frame 中先用 xj_atlas 注册图集，再调用 xj_scene_draw。xj_submit 每次消耗当前批次，失败后需重新绘制。请勿用同一个批次多次提交。深度示例把 UV 用作着色器参数，只能交给配套的 Vulkan 层。默认场景接口会拒绝这样的顶点。
