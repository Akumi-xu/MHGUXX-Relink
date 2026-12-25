# Runtime Mods 分层架构：底层 Hook 框架 vs MHGU 玩法框架

> 目标：把**与具体游戏无关的底层 Hook/宿主框架**和**MHGU 玩法框架**分开，依赖单向、各自演进；Host ABI 保持冻结稳定，玩法层可以快速迭代 P2/P3 内容，而不把 MHGU 地址/语义塞进宿主。
> 相关：[API 参考](RUNTIME-MODS-API.md) · [制作教程](RUNTIME-MODS-GUIDE.md) · [路线图](RUNTIME-MODS-ROADMAP.md) · [Native ABI 政策](RUNTIME-MODS-NATIVE-ABI-POLICY.md) · [状态](RUNTIME-MODS-STATUS.md)

## 1. 三层与依赖方向

```
Mods / 示例（Lua / WASM / native）
        │  只依赖下面两层公开接口
        ▼
L1  MHGU 玩法框架（mhgu.* / gameplay）
        │  只通过 rm.* 宿主 API 与 Host 独立导出调用宿主
        ▼
L0  底层 Hook / 宿主框架（rm.* / host）
```

- **依赖只能向下**：L0 不 include/调用 L1；L1 不直接碰 Vulkan/guest 内存/游戏地址以外的宿主内部；Mods 不绕过 L1 直接依赖 L0 内部实现（可用 L0 公开 API）。
- **L0 保持游戏无关**：不包含 MHGU 函数地址、武器/风格/任务语义；只提供通用机制（钩子/事件/补丁/客机访问/UI/ROMFS/存档/输入/网络/资源/场景提交等）。
- **L1 拥有 MHGU 语义**：MHGU 地址表、内容 ID/目录、武器/风格/狩技/获取/配方、命中结算语义、图标/模型/表、玩法 UI 数据。
- **版本独立**：L0 的 `RmHostApi` v17 冻结 + 独立导出只增不删；L1 的 `mhgu` 玩法框架按 P2/P3 迭代，不因玩法新增而改 v17 表。

## 2. 当前代码/文件归属（现状盘点）

| 层 | 归属 | 当前路径 | 说明 |
|---|---|---|---|
| L0 Host | 宿主 API/ABI | `runtime/mod_api.h`、`runtime/mod_native.h`（host 部分）、`runtime/mod_native_resources.h`、`runtime/mod_native_scoped.h`、`runtime/runtime_mod.h`、`runtime/runtime_mod_ui.h` | v17 表、独立导出（guest/UI/panel focus/Forge/scene/arena/query interface 等） |
| L0 Host | 加载器/清单/依赖/面板 | `runtime/runtime_mod.c`（loader/manifest/依赖/设置/面板/钩子/事件/补丁/guest/ROMFS/save/data/shared/input/net 等 host 部分）、`runtime/runtime_mod_lua.c`、`runtime/runtime_mod_wasm.c`、`runtime/runtime_mod_net.c`、`runtime/runtime_mod_ui.c` | 通用机制；**目前仍混有 MHGU 专属点/命中跟踪**（见 §3） |
| L0 Host | 工具/SDK | `sdk/runtime-mod/{mod_api.h,wasm/,rmod_check.py,rmod_list.py,rmod_pack.py,rmod_new.py,rmod_audit.py}`、`sdk/runtime-mod/lib/forge_snapshot.lua`（Forge 桥接） | 清单/依赖/打包/审核/宿主 ABI |
| L1 Gameplay | MHGU 玩法 Lua 库 | `sdk/runtime-mod/lib/{mhgu,content,registry,model}.lua`、`sdk/runtime-mod/lib/content_c.h` | 内容 ID/目录/实例、武器/风格/狩技/获取/配方、模型/图标/表；**mod 兼容路径保持不变** |
| L1 Gameplay | MHGU 专属宿主侧 | `runtime/runtime_mod.c` 中 `init_points` 的 MHGU 地址、`game.hit`/`game.hit.damage`/`game.hit.settle` 跟踪与 `hit_context`、`game.equip.icon_rect/icon_set`、`game.monster.*`/`reaction.rank`/`net.action`/`equip.lookup` 等；`runtime/mod_native_content.h`（内容/实例 native 导出） | **待 Phase 2 抽到 `runtime/runtime_mod_gameplay.c` / `mod_native_gameplay.h`** |
| L1 Gameplay | 玩法示例 | `sdk/runtime-mod/examples/{mod-weapon,regdemo,p2-panel,model-shift,hit-settle-log}` | 依赖 `mhgu` 玩法框架 |
| L2 Mods | 宿主层示例 | `sdk/runtime-mod/examples/{hello-f1,f1-page,ui-panel,ui-image,hud-panel,game-events,hit-logger,dep-lib,dep-user,native-hello,wasm-hello,wasm-rust}` | 只用 `rm.*`/宿主能力（`hit-logger` 用宿主 `game.hit` 点，点由 L1 注册） |

> 说明：`game.hit` 等命名点是 L0 的通用“命名点”机制，但**地址与语义由 L1 提供**；Phase 2 后 L0 只保留 `rm_host_point_register()` 通用注册，L1 负责注册 MHGU 点。

## 3. 当前混合点（Phase 2 抽取清单）

1. **MHGU 命名点与地址**：`runtime/runtime_mod.c` 的 `init_points()` 表（`game.update/hit/monster.apply/monster.aggro/reaction.rank/net.action/equip.lookup` 及 `game.hit.damage/settle`、`game.equip.icon_rect/icon_set` 等）→ 移到 `runtime/runtime_mod_gameplay.c`，通过 `rm_host_point_register(name, off, addr, id)` 注册；L0 只保留通用点表/分发。
2. **P5 命中结算跟踪**：`hit_context`、`RmHitInfo`、`game.hit` 的 pending/attribution/HP 账本 → 与点一起移到 gameplay 模块；`rm.hit_context`/native `hit_context` 作为 v17 表槽保留，由 host 转发到 gameplay 实现（ABI 不变）。
3. **装备图标/模型钩子**：`game.equip.icon_rect/icon_set`、`game.equip.lookup` 的 MHGU 语义 → gameplay 模块；host 只保留通用 hook/事件分发。
4. **Native 头文件分层**：`runtime/mod_native.h` 中 `RmHitInfo`/内容/实例等玩法结构 → `runtime/mod_native_gameplay.h`（`mod_native.h` 为兼容 include）；`mod_native_resources.h`/`mod_native_scoped.h` 保持 host。
5. **SDK 目录**：`lib/` 的 mod 兼容路径不改；新增 `sdk/runtime-mod/examples/README.md` 标注示例层；后续可加 `sdk/runtime-mod/gameplay/` 作为玩法框架的独立发布单元（先保持 `lib/` 为规范路径，避免破坏现有 mod 的 `lib/*.lua` 复制方式）。
6. **文档**：当前 `RUNTIME-MODS-API.md` 是唯一 API 权威（含 L0+L1）；本文件只做分层/归属/迁移地图。若后续需要，可再拆为 `HOST-API` + `GAMEPLAY-API` 两册（需同步所有 README/链接，暂不做）。

## 4. 分层守卫（建议/已落地）

- 已落地：`make ci`（native-abi v17 守卫、docs-links、audio-pack、rmod_check、双后端 runtime-mod）、`make leak-runtime-mod`、`rmod_list.py --check`、`tools/check_host_symbols.py`（33 项导出）。
- Phase 2 落地后加：L0 源文件禁止出现 MHGU 地址/`game.*` 语义（CI grep/脚本）；L1 模块只通过公开 `rm.*`/host 导出访问宿主；native 头文件分层检查。
- 迁移期间保持：`rm.*` API/v17 表、`mod.ini`/依赖/清单、mod 路径与示例行为不变；每步跑 `make ci` + leak + 真实 save 副本回归。

## 5. 为什么这样分

- **稳定性**：Host ABI v17 冻结，外部 native mod（Hunter Wardrobe/Anime Toon/Better Camera 等）不被玩法迭代牵连；新能力走独立导出（PR #22/#23 已是范例）。
- **可维护性**：MHGU 地址/表/命中语义集中到 gameplay 层，换游戏/换版本时只替换 L1；L0 可复用到其他游戏（README 已有多游戏 port 方向）。
- **作者体验**：只写玩法的作者只学 `mhgu.*`；写底层工具/移植的作者只看 `rm.*`/ABI；依赖/清单/面板仍由 L0 统一提供。
- **测试**：L0 用无头 host 测试 + 真实游戏 smoke；L1 用内容/结算/表测试 + 实机证据；边界清晰后回归范围更小。
