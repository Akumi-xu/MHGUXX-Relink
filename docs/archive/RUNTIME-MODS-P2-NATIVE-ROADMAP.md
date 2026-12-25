# Runtime Mods 下一阶段（P2）：Native 内容/装备/风格引擎路线

> **已归档（2026-12-25）**：内容已合并到 `docs/RUNTIME-MODS-ROADMAP.md`；本文件仅作历史参考，不再维护。


> 2026-12-25 研究稿（由 P1 收尾后启动）。目的：明确 P2 做什么、怎么切入、与 super-wzk/mhgu-mods `92d9118`、
> CatGrowth、Voice Tools 的对应关系，以及首轮可落地切片。当前 P1 状态见 [`./RUNTIME-MODS-API.md`](../RUNTIME-MODS-API.md)
> 与 [`../RUNTIME-MODS-STATUS.md`](../RUNTIME-MODS-STATUS.md)。

## 1. P1 已到位的边界

- 已实现：声明式 `mhgu.weapon/style/setting/hud/audio` + `registry`/`finalize`；宿主内容 ID 占号（`rm.content_claim/alloc`）；
  武器名称/数值（含 kind7 多级）/已有模型/私有 64×64 TEX 图标/存档可获取（manifest+save 工具+读档）；原生 base 风格 0–5 应用/恢复、
  `on_frame/on_hit/on_equip/on_unequip`、commands、gauge；图标覆盖详情/大预览/右侧列表/队伍/通用 `0x76ea38` 列表行。
- 未覆盖/需 native：**完整自定义招式/狩技/风格列表/控制器/联机回放**；**商店/工房/强化/派生/装备箱 UI 行**与剩余图标行
  （`0x760c5c`/`0x0162E7DC` 类别图集之外）；**全局装备实例存储/交易/模型表**；**词条/道具/防具/护石/怪物/任务/地图**；
  `on_hit` 真实怪物结算实机；gauge overlay 截图；Prowler/猫等新玩法面。

## 2. 参考实现拆解（P2 要“学什么”）

| 来源 | 核心机制 | P2 对应 |
| --- | --- | --- |
| super-wzk/mhgu-mods `92d9118` | 全局 `EquipmentId` 256–65535 统一高编号原生武器与独立武器；参数化实例（弩配件/猎虫，V2/V3 存档）；`NWP1`/`ARM1`/`AML1`/`WPN9`/`EQM1`/`ITM1` 服务；`trade::register_shop/recipe/upgrade/derivation`；`StyleRegistryV4`（动作/运动/控制器/规则/联机回放）；HUD/特效/词条模板；`verify_*` 回放 | 全局装备/交易/风格注册表 + native ABI 服务；ID/实例/存档/联机规范直接对齐 |
| Rise-Style（Akumi-xu） | `style.c` + ARC/动作表 + 风格列表/狩技/手册/设置；NRO+ARC 打包 | 自定义风格必须同时有“动作/资源/菜单入口/卸载恢复”；作为 P2.3/P2.4 验收样例 |
| CatGrowth-RE148 | 单 C 文件 + `.inc`/静态表 + Python 离线夹具/压力测试；`zig cc`+`ld.lld` 手拼裸 Forge NRO；`-DCAT_HUD` 双变体；Prowler 玩法系统 | native 模块最小构建/可选 HUD 变体/离线测试方法；Prowler 属新玩法面（无许可，仅参考） |
| MHGU_Voice_Tools | 槽位表 + manifest + 构建前断言 + 确定性 zip + build_report；无游戏原始文件；换槽位校验 | 资源/音频包（`audio` kind 已声明）接构建工具/资源注册表；断言/报告/可复现构建规范 |
| Forge 生态（Eden/Anime Toon/PR #14） | Forge NRO/插件 API、scoped Forge companions、asset/heap views、面板焦点 | P2 可选提供 Forge companion/子进程式隔离或继续走原生 ABI；不破坏既有 Forge 共存 |

## 3. P2 目标与里程碑

### P2.1 全局装备/内容注册表 + 实例闭包（进行中）

**已落地（2026-12-25）**：宿主 `RmClaim` 增加 JSON 元数据（`rm.content_meta(kind,id,json)` / `content_meta_get` / `content_list`），
`mhgu.weapon` 自动写 `weapon_piece` 描述（id/name/piece_id/kind/base_id/icon_slot/style/obtain_box/box_level）；跨模组可枚举/读取，
卸载自动释放（`test_mhgu_content_meta`，710 checks/574 leak）。下一步：装备实例/交易/UI 行。

**待做**：
- 宿主 native 注册表：`EquipmentId` 256–65535（类型+条目+等级+模型+图标+名称/说明+获取/配方），与现有 `RmClaim` 衔接；
  同名/跨类重号/越界/缺资源 fail-fast（同 super-wzk 校验）。
- **装备实例**：持有实例 ID、强化/等级、珠子、可选参数（如弩配件/猎虫）；至少内存模型 + 通过 `save_tx_*`/侧车持久化；
  支持“发放/装备/换装/存档读回”。
- **交易/获取 UI**：先做一个可落地切片：把注册表的 `obtain.box`/`obtain.shop`/`recipe` 接到真实装备箱/商店/工房行（native hook），
  含图标行覆盖（剩余 `0x76ea38` 外路径）、金额/素材/确认校验；以 save 副本实机验证（run108 已有 box 读档基础）。

### P2.1 全局装备/内容实例（已落地，2026-12-25）
- 宿主 `RmInstance` + Lua `rm.instance_create/get/list/update/delete` + `mhgu.give(weapon_id,{level,meta})`：实例引用已占号内容，
  自动递增 ID（shutdown 重置）、跨模组可读/枚举、update/delete 仅属主、卸载/回滚自动释放；`test_instance_registry`（ID 1/2、跨模组读、
  越权拒绝、释放/重启复用；710 checks/607 leak）。当前为运行时全局实例表（不写存档；存档获取仍走 `obtain.box`/save 工具）。

### P2.1 剩余图标行（公会卡已覆盖，2026-12-25）
- 公会卡：`QUICKHUNT=town` → X 村庄移动 → DOWN+LEFT+A+A 到 Bherna；`PLUS→RIGHT→DOWN×3→A→A` 打开公会卡，`R` 切 8 页。先用 run136 定位
  “名称自定义、图标原版 LS”；随后在 `content.lua` 增加 `rm.hook(0x7A41A0, AFTER)`（super-wzk `weapon/guild.rs` 0x5a41a0 + 基址）绑定
  `icon_sprite(view, *(text+0x16310cc), 1)` 私有 descriptor → **run139/140 公会卡第 2 页装备行显示 checker 自定义图标**；run141 复查
  装备详情/右侧列表无回归（`docs/evidence/p2/run140-*`、`run141-*`）。
- 仍待确认/可能需行级 hook：装备箱/商店/工房/强化派生/管理行等不走 `0x76ea38` 的独立绘制路径（未实测该界面集合）。

### P2.1 native 全局目录查询/写入（已落地）
- 独立导出 `rm_native_content_query_v1`（只读：`meta_get`/`meta_count`/`meta_at`，截断安全）+ `rm_native_content_claim_v1` /
  `rm_native_content_meta_set_v1`（写路径：显式/自动占号 + metadata，与 Lua 共用 RmClaim、卸载释放）；native fixture 验证显式 0x7f71、
  trait 自动分配、重复占号拒绝、metadata 更新/读回、卸载后 Lua 复用；导出守卫 **29 项**；710 checks/601 leak。

### P2.1 交易/获取目录（已落地元数据基础）
- `weapon.obtain` 全量结构校验（box/shop/forge/upgrade/derive + materials/price/rank/stock）并写入 `weapon_piece` meta 的 `"obtain"` 摘要；
  `mhgu.recipe` 支持 `target/item/price/materials/content_id` 并写 `recipe` meta；跨模组可 `content_list` 读取（`test_mhgu_trade_catalog`，
  710 checks/596 leak）。真实商店/工房/强化/派生行注入与购买/生产执行仍待 native 行 hook。

### P2.2 风格/狩技/动作最小引擎（基建进行中）

**已落地（2026-12-25）**：风格全局数字 ID（`style_id` 10–65535 占号/自动分配）+ `style_id` 元数据（id/name/base/art_slots/arts/kinds/custom）；
与 P2.1 的 `content_meta` 共用跨模组查询通道；**结算回调 `on_damage`（`game.hit.damage` BEFORE 改伤害 arg2）与 `on_settle`
（`game.hit.settle` AFTER 读 `rm.hit_context()`）** 已实现并无头验证（100→50 改伤、HP 100→50）；**`art_slots` 已实际应用**：
激活风格时经 `rm.hook(0x4778AC, AFTER)` 覆写 GU `art_capacity`，无头验证未激活原值/激活=2/卸载不覆写（`test_mhgu_art_capacity`）；
710 checks/601 leak。**真实怪物实机**：run122 `on_damage` 11→5、HP 2204→2199、`on_hit`/`on_settle` 触发；run130（探针修正
`rm.hit_context(call)`）`on_damage raw=6→3`、`on_settle hp_before=2204 hp_after=2201 loss=3`、`keephp HP 2201/2204` 全对上
（`docs/evidence/p2/run122-ondamage-real.txt`、`run130-onsettle-real.txt`；run122/130 命中来自随从/非玩家挥砍）。**猎人自身挥砍实机
（run137）**：探针改 `base="guild", apply=false` 后 `[plcoll] hit` → `on_damage raw=39→19` → `[dummy] hit: damage 19, kind 1`；
`docs/evidence/p2/run137-hunter-hit-real.txt`（DUMMY 模式固定每击扣 1 HP，真实 HP 账本见 run130）。
**arts 列表应用（2026-12-25）**：`style.arts` 为数字狩技 ID 数组，非空时经 `art_compatible` hook（0x477848）仅允许列表内 ID；
`art_slots=0` 时 `art_ready` hook（0x4A26C8）返回 0；无头 `test_mhgu_arts_list`（710 checks/628 leak）。**commands 实机（run148）**：
`MHGU_CONTROL`/`MHGU_INPUT` 注入的 Pad 按键并入 RM input snapshot 后，`examples/regdemo` 的 `Pad X` command 两次按压各触发一次
（`docs/evidence/p2/run148-command-padx-real.txt`）；无头 `test_mhgu_commands` 覆盖物理/脚本两条边沿路径。**待做**：狩技表/风格列表/
换装菜单写入（native 风格引擎）、`art_capacity`/`art_compatible`/`art_ready` 菜单实机验证。
- `StyleRegistry` 版 ABI：风格 ID（10–65535）、武器类型绑定、`art_slots`/狩技表、基础动作/命令映射、`on_*`/规则/相机/物理倍率回调；
- 先实现 **原生 base 风格 + 狩技槽/狩技编辑 + 动作/命令覆写（既有 GU 动作/输入钩子）** 的最小闭环，再扩展自定义动作/运动/控制器/联机回放；
- `custom=true` 不再直接拒绝：由 native 风格模块接管（Lua 层保留声明，native 模块实现动作）。
- 验收：真实游戏训练场/任务逐招 + 风格列表/手册/卸下恢复；参考 Rise-Style 与 super-wzk 武器插件。

### P2.3 词条/装备效果 + 其他内容注册（目录 ID 基建进行中）

**已落地（2026-12-25）**：`item/equipment/effect/trait/monster/quest/map/recipe` 全局 `content_id` 占号/自动分配（0x7000 起，
每 kind 独立命名空间）+ `content_meta`（id/name/kind/content_id + recipe_kind/item/target/materials + 目录字段），跨模组可枚举；冲突/释放
由宿主 `RmClaim` 处理；目录字段校验/导出（item category/price/stack、equipment slot/defense/rarity/slots、trait kind/level/duration 等，
非法值 fail-fast）；`test_mhgu_metadata_content_ids`（710 checks/630 leak）。

- 装备 effect/trait 模板（命中/受击/斩味/会心/艺术槽/状态），生命周期与装备实例绑定；道具/防具/护石/任务/地图/怪物
  （先做数据表与静态校验，再逐项接 native 表）；Prowler/猫玩法另评估（参考 CatGrowth）。
- 网络/联机：装备身份/风格/实例资料同步（参考 super-wzk `WID2`/位置包/回放）；至少单人/本地验证后再做联机。

### P2.4 资源/音频/构建工具链（进行中）

**已落地（2026-12-25）**：`mhgu.audio` 写 `data/audio.json`；`tools/audio_pack.py` 校验 manifest/槽位 WAV（48k/mono/16-bit/峰值
≤-1.0 dBFS）、校验预构建 ARC（`--arc`）或从源 ARC + 预编码 `<slot>.mca` 构建 overlay ARC（`--source-arc --mca-dir`；替换目标条目、
preserve 不变、条目数/替换结果校验、不原地改源 ARC），做确定性 overlay zip + `build_report`（`tests/test_audio_pack.py` **38 checks**，
接入 `make ci`；ARC parse/build 在 `tools/arc_archive.py`）。**真实 ARC 校验（2026-12-25）**：对本地 `15.arc`（275,777 B / 17 条目）用真实 MCA 体做 source-ARC+MCA 构建：
输出 17 条目、00 替换为 01 体、f15_12/13 与两个同名 `snd_pl_vo_f15` 条目 preserve 不变、zip 确定性；`scripts/real/audio_pack_real15_check.py`
+ `docs/evidence/p2/audio-pack-real15-report.txt`。**overlay 冒烟（run151）**：把重建 ARC 放入 `mods/voice15-check/romfs/`，游戏 ROMFS
管理器读取/校验该 archive（`1 archive(s) checked against the game's`）并正常运行（读档/进任务无报错），证据 `run151-voice-overlay-real.*`；
音频播放/听感与 "0 merged" 语义未验证。边界：不编码 MCA/ADPCM、未做 WAV→MCA/听感验证（外部 Voice Tools/编码器完成）。

- `audio` kind → 构建工具（Voice Tools/ArcTool 接口）+ 断言/报告/确定性产物；资源包 overlay 校验与冲突；
- native NRO/裸 C 构建模板（CatGrowth 模式）与可选 HUD 变体；发布包/许可/源文件边界。

## 4. 首轮可执行切片（建议下一目标从这开始）
1. **图标剩余行 + `0x760c5c` 调查**：用真实 save（含自定义武器在箱/商店/工房）定位装备箱/商店/工房/公会卡的行渲染函数，
   实现记录→自定义图标/私有 descriptor 行级绑定并截图；补齐 P1 残留。
2. **交易行原型**：选商店/工房列表函数，用注册表 `obtain.shop/forge` 注入一行自定义武器（先只读展示+图标，再加购买/生产），
   save 副本实机验证；fallback 原版。
3. **风格/狩技实验**：在 Lua `style.arts` 基础上，找一个 GU 狩猎技槽/风格表入口（超级模组有地址线索），先实现只读/切换实验，
   安全失败回退；`on_hit` 真实怪物结算用例（训练场/任务）补实机。
4. **全局 EquipmentId/实例内存模型**：在宿主新增 native/Lua 注册表 + 实例表，与 `content_alloc`/`obtain.json` 对接；加迁移/冲突夹具。

## 5. 风险与验证原则
- 逆向风险：动作/菜单/存档/联机函数需真实游戏日志+save 副本；每步先只读/安全失败；保留原版 fallback；不碰真实存档。
- ABI：继续遵守 `RUNTIME-MODS-NATIVE-ABI-POLICY.md`（v17 冻结、独立导出/版本化结构）；新 native 接口走独立导出并更新导出守卫。
- 测试：无头夹具 + `make ci`/leak/`rmod_check`；实机证据入库 `docs/evidence/`；外部 Windows/Android/联机标注验证边界。
- 合规：不打包外部模组（Eden/Anime Toon）；参考源码（CatGrowth 无许可、Voice Tools 第三方工具、super-wzk 许可）只用思路/规范，
  需复用代码/素材时先确认许可。
