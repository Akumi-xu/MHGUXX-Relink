# Anime Toon 10.0.0-beta.2（外部原生渲染 Runtime Mod）兼容性审计

来源：`MHGUXX_Anime_Toon_v10.0.0-beta.2_Relink_Win64_source.zip`（sha256 `d82ae6f8…`，作者 BY_Daze／岛子乐，GPL-3.0；
README 记录已实测群版 `master-bda3906c`，对主线 `7718b155` 的 v17 做过结构偏移检查，其他 ABI 拒绝加载）。
它是 **Windows x64 原生 Runtime Mod**（`kind=native`），通过 Relink EXE 导出的 `hle_lookup_impl` / `hle_register` 接管
22 个 NVN HLE 路由（Bind/Set*、DrawArrays/DrawElements/BaseVertex、Viewport/RenderTargets、Texture/Program 构造等），
替换卡通着色器、描边/剪影/AO/法线/材质；不打包任何外观资源，外观由外部衣橱/资源包提供。**本仓库不打包/不内置它**
（与 Eden Browser 一样按外部 Runtime Mod 使用）。

## 当前宿主静态检查（提交 `3e5af8a` 前后，2026-12-24）

1. **Runtime Mods ABI**：当前 `runtime/mod_native.h` 为 **v17**，`sizeof(RmHostApi)=992`。Anime Toon 的 `bind_api()`
   只接受 `version==13 && size==944` 或 `version==17 && size==v13+6*sizeof(void*)==992`；当前宿主满足 v17：
   - 6 个新增指针位置与它的分段拷贝完全匹配：`hit_context`@168（在 `call_next`@176 前）、`shared_set`@568（`data_delete`@600 前）、
     `guest_call_fp`@904（`guest_scan`@912 前）——用 `gcc -I runtime` 编译偏移探针核对；
   - 其余 v13 字段（`call_next`、`data_write`、`data_delete`、`guest_exec`、`guest_scan` 等）在转换后偏移一致。
2. **EXE 导出**：Windows artifact（run `51581896790`，`mhguxx-relink.exe`）确认导出 `hle_lookup_impl`、`hle_register`
   （objdump -p）；`tools/check_host_symbols.py` 现把这两个加入 EXPORTS 守卫 → **23/23 符号 + 11/11 导出 OK**。
3. **GU 1.4.0 地址/字节**：`main_text=0x200000`；它检查 `main_text+0xB4570C`（绝对 0xD4570C = `f_d4570c`）的
   `E92D4FF0`/`E24DD024`（`push {r4-r11,lr}; sub sp,sp,#0x24`）——生成的 `f_d4570c` 序言一致；22 个 `nvn*` 路由名由
   `hle_lookup_impl` 可解析（宿主 `runtime/nvn/*` 均实现）。`main+0x2126AFC`/`0x2126998` 为 GU 1.4.0 全局（未在本机重跑游戏，
   按版本固定）。
4. **自动守卫**：`tests/test_native_abi.c` + `make test-native-abi`（已加入 `make ci`）用 `_Static_assert` 锁定
   `RM_NATIVE_API_VERSION==17`、`sizeof(RmHostApi)==992` 及 `hit_context/call_next/shared_set/data_delete/guest_call_fp/guest_scan`
   偏移；任何改动 v17 表布局的提交会在 CI 直接失败，避免外部原生模组（Anime Toon）被静默拒绝加载。
5. **与 M5-4 `rm.nvn_draw` 的共存**：Anime Toon 的路由把调用转给 `hle_lookup_impl` 拿到的原始 `nvnCommandBuffer*`；
   我们的 VB 影子/`rm_nvn_draw_note` 在原始 `cmdbuf.c` 路由里执行，它的 `BindVertexBuffer(s)` 转发也会更新影子；
   除非它用自绘 shader 跳过原始 draw 路由（那类 draw 不属于 M5 追踪范围），否则 `rm.nvn_draw/rm.nvn_draws` 不受影响。
   本轮 M5-4 只改了宿主内部 + Lua API，**没有改变 v17 表布局**。
5. **构建限制**：本机无 Zig 0.15.2（`build.py` 需要），也没有 Windows 游戏/DLL 运行环境；未编译、未实机跑该 DLL。
   作者 README 的 `Native x64 rendering ready: 22 NVN routes` 仍以作者 Windows 实测为准。

## 对 M4/M5 的参考价值

- 展示如何在**不改启动器**的情况下用 `hle_register` 替换 NVN 路由并转发原实现（`nvn.inc` 的 `NVN_LIST`/`invoke`/`temp` 反射），
  可作为后续 M5 自定义网格/自定义着色或 VB/IB 改写的原生路线参考。
- `silhouette.inc`/`materials.inc`/`normal_maps.inc` 展示材质/path 哈希、纹理解码、描边 pass；`sdk/observer.c` + `anime_toon_ext.h`
  提供扩展观察接口（`ATX_MATERIAL/DRAWS/FRAMES/STORAGE/SURFACE/OUTLINE`），可参考做“识别被绘制的模型/材质”的观察者。
- 相关 ABI 审计脚本/守卫：`tools/check_host_symbols.py`（新增 hle 导出）；本机偏移核验命令见下：
  `gcc -I runtime` 编译 `sizeof(RmHostApi)`/`offsetof(...)` 探针（结果 `size=992, call_next=176, hit_context=168, shared_set=568,
  data_delete=600, guest_call_fp=904, guest_scan=912`）。

## 2026-12-27 更新：正式 shader/render 接口（run190）

- 新增可选 native 导出 **`rm_native_render_v1`**：GLSL shader transform（改写宿主翻译的 VS/FS/CS GLSL 后编译）+ NVN route hook（按 `nvn*` 名称包装路由、提前注册、原实现转发、LIFO/自动恢复、`nvn_args`/`arg_*`/`ret_*` 参数助手）。
  这给 Anime Toon 这类渲染模组提供了**正式接口**，不再需要裸 `hle_lookup_impl`/`hle_register` + guest call-site 补丁；本机 run190 已验证 VS/FS 变换与 `nvnCommandBufferDrawElementsBaseVertex` wrapper 转发（50 万+次；详见 `docs/evidence/p2/run190-render-shader.txt`）。
- 边界：GLSL 变换须保持原 shader 绑定/attribute/varying 接口（不支持增删绑定）；仅 native；已编译 shader 不回改；Anime Toon 10.x 本身**未在本机编译/运行**，也未移植到新接口；其 22 路由/自绘 shader 方案与 `rm_native_render_v1` 的关系见 API M5-5 / ABI-POLICY。
