# Xianjue FX · 怪物贴身特效

A C11 example for attaching procedural smoke, embers and light to moving body segments. It uses the existing native v17 scene API. The optional Windows Vulkan layer adds depth contours for a single Glavenus. The host controls timing and actions. No game assets are included.

## 快速体验

从仓库根目录运行。Windows x64 测试环境使用 Python 3.12、Zig 0.15.2 和 NumPy。只运行第一条命令可测试核心，无需 NumPy 或游戏。Zig 未加入 PATH 时可追加 `--zig <zig.exe 路径>`。

```powershell
python sdk/runtime-mod/examples/xianjue-fx/build.py
python -m pip install numpy
python sdk/runtime-mod/examples/xianjue-fx/build.py --sdk runtime
```

编译产物在此示例下的 `build/runtime_mods` 中。选择一个完整目录，复制到测试副本的 `runtime_mods` 下，保留文件夹名。退出后移除所选目录即可停用。

| 目录 | 画面 | 使用条件 |
| --- | --- | --- |
| xianjue-fx-demo | 模拟身体段摆动，轮换四种颜色 | 可先检查普通场景绘制 |
| xianjue-fx-glavenus | 斩龙身上的烟焰随姿态变化 | GU 1.4.0，单人单只普通斩龙，物种 80 |

斩龙示例按 1.7 秒循环蓄力、闪亮和消退，亮光与攻击时机无关。它通过 V2 观察回调保留原有动作，使用 GU 1.4.0 专用相机回调和只读身体数据。相近的多个实例可能匹配错误，同时注册该物种的其他 V2 模组也可能冲突。请在独立副本测试。

## 复用接口

- [C11 核心](include/xjfx.h) 和 [实现](src/xjfx.c) 接受当前身体段、相机和动画阶段，每个模块维护一套单目标历史。也能由调用者驱动猎人光弧与翻滚残影。
- [姿态适配](examples/relink/pose.h) 提供 xj_watch 和 xj_attach，分别复制 V2 观察挂点或按关节对构造身体段。
- [场景适配](examples/relink/scene.h) 将绘制结果交给宿主。普通路径使用场景深度测试，过大的批次会被丢弃。
- [接入说明](docs/integration.md) 包含调用示例、参数、失效条件和日志字段。

## 可选的深度描边

```powershell
python sdk/runtime-mod/examples/xianjue-fx/build.py --sdk runtime --shaderc "<libshaderc_shared.dll 路径>" --vulkan "<Vulkan-Headers/include 路径>"
```

使用与 Python 对应的 shaderc 动态库和带有 vulkan/vk_layer.h 的头文件，参考版本为 Vulkan-Headers 1.3.290。将新构建的斩龙目录放到测试副本，再把 build/XianjueFX.exe 放在 mhguxx-relink.exe 旁。用 XianjueFX.exe 启动，仅在子进程中请求 Vulkan 层。直接启动游戏可走普通路径。请勿全局注册图层。

该层依赖场景绘制顺序、纹理尺寸和单采样深度附件。先以 1280×720、MSAA 1×、FSR 关闭进行测试。只适配单设备、串行录制和固定分辨率，调整渲染分辨率后需重启。Relink 示例只对怪物启用深度描边。猎人残影由核心测试覆盖。联机、多怪和其他 GPU 未验证。

[木兰宽松许可证第 2 版](../../../../LICENSE) · [署名](NOTICE)
