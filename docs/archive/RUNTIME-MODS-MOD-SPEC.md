# MHGUXX-Relink 模组制作规范（Runtime Mods）

> **已归档（2026-12-25）**：内容已合并到 `docs/RUNTIME-MODS-API.md`；本文件仅作历史参考，不再维护。


面向 Runtime Mods（Lua / WASM / native）作者的统一规范；声明式注册见 [./RUNTIME-MODS-API.md](../RUNTIME-MODS-API.md)。
目标是让一个“自定义武器 + 风格”模组从几百行样板缩减为几十行声明，同时保证 ID、存档、资源、兼容和测试都可核对。

## 1. 目录与清单

```
<mod-id>/
  mod.ini                 # [mod] id, name, version, kind=lua|wasm|native, api=1, game=1.4.0, lua=main.lua
  main.lua                # 入口：声明注册项 → mhgu.finalize()
  lib/                    # 从 sdk/runtime-mod/lib/ 复制：content.lua, registry.lua, mhgu.lua（+ 需要的 model.lua）
  assets/                 # 自有 UI 贴图（PNG 等，rm.asset_read / rm.ui_texture）
  romfs/nativeNX/...      # romfs overlay：图标 TEX、模型/ARC 等（GUI/<namespace>/icon.tex）
```

- `mod.ini` 的 `id` 必须等于目录名，也是命名空间；`version` 用 semver；依赖写 `[dependencies]` / `[optional_dependencies]`。
- 不要内置/打包 Eden Browser、Anime Toon 等外部模组；需要时由作者单独安装（外部 Runtime Mod / Forge），宿主只保留兼容能力。
- 不修改真实存档；实机验证一律用副本（`.work/p5-real/save` 等）并设置 `MHGU_SAVE_DIR`。

## 2. 命名与 ID

| 项 | 规范 |
| --- | --- |
| 注册项 ID | `<mod-id>:<path>`，小写，`path` 仅 `[a-z0-9_./-]`，≤96 字节；发布后不改 |
| 自定义武器行 `data_id` | `0x100..0xffff`，≠ `base_id`；显式值经宿主 `content_claim("weapon_piece", id)` 全局占号；省略时 `content_alloc("weapon_piece", 0x7f00, 0x7fff)` 跨模组分配；卸载自动释放；`0..255` 为 GU 原生行 |
| 自定义风格 | 命名空间字符串；原生 `base` 仅 0–5（guild/striker/alchemy/aerial/adept/valor）；自定义风格数字 ID 10–65535 属 native 风格引擎 |
| 图标 | 64×64 GU TEX；`GUI\<namespace>\<name>`；放 `romfs/nativeNX/GUI/<namespace>/<name>.tex`；路径独立；`icon` 自动占 `icon_slot` 128–255（或显式 `icon_slot`），跨模组冲突/耗尽 fail-fast |
| 模型/ARC | 已有模型用 `model_id`（0–65535）；新模型/ARC 走 `romfs/nativeNX` overlay，命名带自己 namespace |
| 狩技/动作/怪物/任务/道具/装备实例等 | 保留给 native/Forge 注册表；Lua 层只声明元数据，不伪造已生效编号 |

## 3. 注册流程（作者视角）

1. 顶部加载：`local mhgu = assert(load(rm.asset_read('lib/mhgu.lua')))()`（内部加载 `content.lua`、`registry.lua`）。
2. **只声明**：`mhgu.style(...)`、`mhgu.weapon(...)`、`mhgu.setting(...)`、`mhgu.hud(...)`（可任意顺序；跨引用在 finalize 校验）。
3. `mhgu.finalize()`：一次性校验/分配/应用/装钩子/冻结；任何错误都会作为模组加载失败报出（见 §5）。
4. 之后才可 `mhgu.equip/unequip/equipped/get/entries`，或在 `game.update`/UI/命令回调中操作。
5. 卸载/换装：托管 patch 自动还原；`style` 原生字节在卸下/换武器/切记录时恢复；HUD/钩子随模组移除。

## 3.1 资源包/音频包（无运行时代码的 overlay）

- 语音/音频/贴图/模型 ARC 覆盖类模组通常**不需要 `mod.ini`/Lua**：把 `romfs/nativeNX/...` 放 `mods/<Name>/` 下即可（例如语音包
  `mods/<Name>/romfs/nativeNX/arc/player/com/f/vo/15.arc`）；与 Runtime Mods 代码模组分开管理，不往包里塞外部工具或游戏原始文件。
- 需要声明/校验槽位与目标时用 `mhgu.audio(id, def)`：`target_arc`、`mod_folder`、`slots`（`id/file/target/gain_factor/
  reverb_tail_ms`）、`preserve/preserve_patterns`、`audio_spec`；校验规则见 `docs/RUNTIME-MODS-API.md` §5.3.2。
- 离线工具：`mhgu.audio` 已写 `data/audio.json`；`python3 tools/audio_pack.py --manifest <data/audio.json> [--wav-dir wav/]
  (--arc 15.arc | --source-arc src15.arc --mca-dir mca/) [--out-dir out/]` 校验槽位 WAV（48k/mono/16-bit/峰值≤-1 dBFS）、校验/构建
  overlay ARC（`--source-arc` 用外部编码器预编码的 `<slot>.mca` 替换目标条目、preserve 不变），打成确定性 `<mod_folder>-AudioPack.zip` +
  `_build_info/build_report.json`（不编码 MCA/ADPCM；`make test-audio-pack` 38 checks）。
- 构建参考 `MHGU_Voice_Tools`：槽位表 → manifest（源 ARC SHA256/audio_spec/峰值上限/gain_factor/soft_tanh/混响尾）→ 构建前断言
  （preserve 非空且与 slots 互斥、target 唯一且存在、条目数一致、WAV 格式/峰值/时长）→ 编码/回包 → 回解校验 → 确定性 zip +
  `build_report`。换槽位同步槽位声明/preserve/entry_count，并先 `--validate-only`。
- 合规：不携带游戏原始 ARC/作者录音；第三方工具/编码器保留许可与 `SOURCES_AND_LICENSES`；工具链只作参考，不打包进启动器/发行包。

## 4. 常用注册项清单（“直接封装好”）

- **风格 `style`**：`name/description/manual`、`base` 原生基础风格、`apply`、`kinds/weapons`、`art_slots/arts`、`gauge`（HUD 分段条）、
  `commands`（按键组合→回调）、`on_frame/on_hit/on_equip/on_unequip`、`rules/notes`。
- **武器 `weapon`**：`name/description/locale`、`kind/class`、`base_id`、`data_id`、`stats/levels`、`icon`、`model_id/patches`、
  `style`、`obtain`（box/shop/forge/upgrade/derive 元数据）、`hooks`、`rarity/price/sort_id/element/...`。
- **设置 `setting`**：`bool/int/float/text/choice/action`，自动注册 F1 行并持久化到 `runtime_mods/<id>/config.ini`。
- **HUD `hud`**：`draw(ctx)` + `x,y,w,h`；与 `style.gauge` 二选一或并存。
- **交易/获取目录**：`weapon.obtain={box,shop={price,rank,stock},forge={materials,price},upgrade,derive}` 与 `mhgu.recipe{kind,target,item,price,materials,content_id}` 均已结构校验并写入 `weapon_piece`/`recipe` 元数据（见 REGISTRY §5.3.5）；真实 UI 注入待 native 行 hook。
- **装备/内容实例**：`mhgu.give(weapon_id,{level,meta})` / `rm.instance_*` 创建/查询/更新/删除全局实例（属主校验、跨模组可读、卸载释放；实例不直接写存档）。
- **内容目录 ID**：`item/equipment/effect/trait/monster/quest/map/recipe` 可显式 `content_id=0x100..0xffff` 或自动分配（0x7000 起，按 kind），并写 `content_meta`（见 REGISTRY §5.3.4）。
- **跨模组内容元数据**：`rm.content_meta(kind,id,json)`/`rm.content_meta_get`/`rm.content_list`；`mhgu` 自动为武器写 `weapon_piece`
  元数据，供其他模组/原生/交易 UI 解析（见 REGISTRY §5.3.3）。
- **元数据保留项**：`recipe/item/equipment/effect/trait/monster/quest/map/locale/asset/command`；当前 `mhgu.get/entries`
  可查、可校验引用，待 native 注册表/宿主菜单注入后由同一份声明迁移（不改变作者 ID）。
- **低层 API**：`content.register_weapon`、`model.lua`、`rm.hook`、`rm.patch_add`、`rm.ui_*`、`rm.setting_*`、`rm.guest_*` 仍可用；
  需要超出注册层的能力时可混用，但请保持托管 patch/钩子与清理。

## 5. 错误处理与校验

- 声明期（`define`）：非法命名空间、重复 ID、缺必填字段、未知字段 → 立即抛错并指出 ID/字段。
- `finalize`：聚合所有错误（如多个非法 stats/未知风格引用），一次性报告；不会应用一半再继续。
- 运行时回调（`on_frame/on_hit/commands/gauge.get`）用 `pcall` 隔离并 `rm.log("error", "mhgu: ...")`；不因单个回调错误杀进程。
- 模组加载失败：宿主回滚该模组的钩子/面板/patch；日志/管理页显示最近错误。
- 不要用 `error()` 做正常分支；不要吞掉异常；不要依赖未声明的全局变量（LuaJIT/Lua54 双后端）。

## 6. 资源、图标与模型

- 图标：64×64 TEX（BC1 可用；`NullWhite` 模板/自生成）；`icon = "icon"` 自动映射 `GUI\<namespace>\icon` 并安装详情弹窗/大预览/
  右侧列表/队伍/通用列表图标钩子（`content.lua` 的 `icon_install`）。不占用 128–255 私有槽数字。
- 模型：已有模型用 `model_id`；新 ARC/模型用 overlay，至少核对 `swo<id>/ken<id>/saya<id>` 命名与 `model` 字段（M4 记录）。
- 自定义 UI 贴图：`assets/*.png` 用 `rm.ui_texture`；不放到 `romfs/nativeNX`（避免与游戏资源混淆）。
- 资源缺失/非法：声明期检查字段/形状；实际 TEX/归档加载失败在运行时记录错误并保持原版图标/模型（不崩溃）。

## 7. 兼容、安全与边界

- 不修改 `RmHostApi` v17 / `RmHookFn` / `RmUiOps`；新能力走独立导出或 Lua 内部（见 native ABI 政策）。
- 不覆盖原生受保护表/行；不全局替换共享结算函数；使用托管钩子/补丁并尊重冲突诊断（`record_conflict`）。
- 联机：当前 Lua 注册层只保证本地资料/数值/图标；自定义动作/风格列表/高级装备实例的联机同步属 native（super-wzk `92d9118` 有完整方案）。
- 外部模组不打包；原版行为在无注册/无匹配时必须保持（含空清单、缺模组、卸载后回退）。
- 存档安全：优先运行时 overlay/托管 patch；需要写存档时只用副本、先备份、验证读档与重启。

## 8. 测试与证据

- 静态：`python3 sdk/runtime-mod/rmod_check.py <mod-dir>`（清单/字段/资产/入口；`make test-rmod-sdk` 覆盖 examples）。
- 无头：`tests/test_runtime_mod.c` 的 `registry-test`（合法注册/自动 ID/风格解析/setting/非法 ID）与 `registry-bad`（未知风格引用
  必须失败）；`make ci` 双后端（当前 710 checks）。
- 实机：`MHGU_SAVE_DIR=<副本> MHGU_RUNTIME_MODS_DIR=<mods> MHGU_CONTROL=<ctl> MHGU_WINDOW=1280x720 MHGU_QUICKHUNT=101
  MHGU_FPS=1 MHGU_NO_PREWARM=1 ./mhguxx-relink`；装备详情菜单 `PLUS 6 → RIGHT 6 → DOWN 6 → A 6`；`shot <name>` 保存在 `build/shots/`。
  验证点：日志 `mhgu: finalized...`、`style ... activated/deactivated`、`cloned base weapon`、`custom stats level rows`、读回 `style=5/0`、
  截图自定义图标/名称/数值/列表；`docs/evidence/registry/` 有 run99/105 证据。
- 提交前：`make ci`（LuaJIT + Lua54）、`make leak-runtime-mod`、`rmod_check`、`server go test ./...`（如改服务端）；更新文档与状态。

## 9. 风格/武器注册的当前边界（务必如实）

- **已实现并实机**：武器名称/数值（含 kind7 多级）/已有模型/存档可获取/图标（详情+大预览+右侧列表+队伍+通用列表行）；
  风格原生基础字节应用/恢复、帧/命中/装备回调、命令匹配、gauge HUD 面板创建、设置自动注册、命名空间/ID/校验/回滚。
- **未实现（native/Forge 路线）**：完整自定义动作/运动/输入派生/控制器/联机回放/风格列表/狩技表（Rise-Style、super-wzk
  `StyleRegistryV4`/`tarnished`）；商店/工房/强化/派生/装备箱 UI 注入（`obtain`/`recipe` 元数据仅声明）；道具/防具/护石/词条生命周期；
  怪物/任务/地图；游戏语言表；装备实例全局管理器（`EquipmentId` 256–65535）。
- **未逐项验证**：原生 `base` 风格的具体招式行为（只验证字节读回/恢复与 UI 无崩溃）；`on_hit` 修改结算目前为无头
  `game.hit` 用例（`test_mhgu_on_hit`：装备同步激活、AFTER 覆写结果 777、卸载恢复；实机营地无怪物命中，未做真实怪物结算截图）；
  gauge overlay 截图（游戏 `shot` 不含 overlay）；切回原版后的全部列表图标恢复。`mhgu.equip/unequip` 现在同步调用 `tick_style`。
