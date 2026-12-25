# P2 预览版待补全的困境 / Help wanted（欢迎 PR）

> 对应预览版：`0.26.0-preview`（2026-12-25，第二版；上一版 0.25.0-preview）。这里如实列出 **还没做完 / 卡住 / 缺实机验证** 的部分，以及有意者可以怎样通过 PR 帮忙。
> 当前 master 基线（0.26.0-preview）：`make ci` **1025 checks** 双后端 + audio-pack 57 + docs-links **81/0** + rmod_check 0/0 + test-layering；`make leak-runtime-mod` **945/0**（0.25.0-preview 时为 749/669；0.26 新增统一面板/依赖/清单、全平台 drop-in、Forge 按钮、PR #22–#24、分层 Phase 2）。
> 权威 API/规范：[RUNTIME-MODS-API.md](RUNTIME-MODS-API.md)；教程：[RUNTIME-MODS-GUIDE.md](RUNTIME-MODS-GUIDE.md)；路线图：[RUNTIME-MODS-ROADMAP.md](RUNTIME-MODS-ROADMAP.md)。

## 0. 怎么帮忙（PR 约定）

- 从 `master` 开分支，**一个小 PR 解决一件事**；标题/描述写清“改了什么、为什么、证据是什么”（不要像 PR #17/#19 那样标题/描述与 diff 不符——已被关闭/合并处理）。
- 必跑：`make ci`（LuaJIT + Lua54 + audio-pack + docs-links + rmod_check）、`make leak-runtime-mod`、`make -j8`；改 native 导出/ABI 时加跑 Windows CI / `tools/check_host_symbols.py`。
- 文档跟着改：API/规范 → `RUNTIME-MODS-API.md`，教程 → `RUNTIME-MODS-GUIDE.md`，状态/证据 → `RUNTIME-MODS-STATUS.md` + `docs/evidence/`；不要再新增平行的 RM API 文档。
- 实机证据放 `docs/evidence/p2/`（截图/日志/命令/存档副本 SHA 或生成方式）；**不要提交游戏文件、真实存档、外部模组二进制**（Eden Browser/Anime Toon 等不打包/不内置）。
- 实机测试只用**存档副本**（如 `scripts/real/save_custom_weapon.py --manifest` 生成），绝不改真实存档。
- 涉及危险/未知 native 地址：先只读/安全失败，保留原版 fallback；注明 hook 地址来源（super-wzk 偏移 + 基址 0x200000 等）与失败行为。

## 1. 原生 UI 行注入：道具箱 / 商店 / 工房 / 强化 / 派生（最大卡点）

**现状**：`mhgu` 已有 `obtain`（box/shop/forge/upgrade/derive）与 `recipe` 元数据、全局实例与 `obtain.json`、自定义 `p2-panel` 覆盖层页面；图标已覆盖详情/大预览/右侧列表/队伍/通用 `0x76ea38` 行/**公会卡 `0x7A41A0`（run139/140）**。
**实机入口已核验（run180，2026-12-25；用户在真实 Bherna 操控）**：
- **工坊 = 村口左前方着火的石棚帐篷**，NPC 互动名 **“贝鲁纳村加工商”**；走到 NPC 前按 **A** 打开 **“加工店”** 菜单：**生产武器 / 生产防具 / 装备强化 / 装饰品**（B 关闭 → NPC 告别对话“下次再来啊”→ A 关闭回村）。证据：`evidence/p2/run180-bherna-tour-07-smithy-menu.png`、`run180-bherna-tour-08-smithy-npc-dialog.png`。
- **道具箱在猎人的房子室内**（有床/装备架/随从猫）：从村口靠近工坊/推车摊位的门进入房子；走到木箱旁出现 **“道具箱”** 提示按 **A**，打开 9 项菜单：**收纳道具 / 取出道具 / 道具的个人组合 / 调和·出售道具 / 更改造型 / 更改·出售装备 / 装备的个人组合 / 更改风格·狩技 / 道具补给队**；选“收纳道具”显示“道具袋 1/4”物品列表。证据：`run180-bherna-tour-02/03/04`、`run180-bherna-tour-05/06`（房子门口/门外工坊+推车摊位）、`run180-bherna-tour-route-sheet.png`。
- 交互期间 `[prompts] context` 在 `town ↔ menus` 切换；`MHGU_LOG_MOVES=1` 可记录菜单期间 `0002:10xx` 动作。日志/命令/只读存档副本说明见 `evidence/p2/run180-bherna-smithy-itembox-tour.txt`。
- `MHGU_QUICKHUNT=town` 在当前 master 会自动走到 Bherna（`[quickhunt] pressing A to the town` → `in town`），无需手动 X/DOWN/LEFT/A/A；手动按键仍可。

**确定性入口（run181，减少走位/实时识别）**：世界地图 **X** →（据点：DOWN+LEFT 选 Bherna；或已在 Bherna）→ **A** → 目的地子菜单选 **“移动至自己家”** → **A**：直接传送进当前村庄的猎人的房子（或据点自己的房间），**道具箱就在身侧**；不再需要从村口长距离找门。证据/日志/对照：`evidence/p2/run181-ui-hook-map.txt` 与 `run181-bherna-worldmap.png` / `run181-worldmap-dest-home.png` / `run181-home-*.png`。
**UI 行/图标探针（run181 已提交）**：`scripts/real/mods/ui-hook-probe`（只读日志、`rmod_check` 0/0、真实游戏加载成功并抓到启动阶段 `icon_set` 调用）按 super-wzk 参考 hook 了 `icon_elem 0x76ea38`、`icon_set`、`grid_name 0x7b973c`、`equip_name 0x76e810`、`open_sale 0x8e9388`、`open_smith 0x8f2b30`、`open_decor 0x8f2fd8`、`shop/smith`、`smith_*/shop_*`、`skill_cmp 0x82a408`、`mgmt_* 0x92c7e0/0x92cec4`；对 super-wzk 参考 ↔ `content.lua` 现有覆盖 ↔ 缺口的对照表见 `evidence/p2/run181-ui-hook-map.txt`（现有覆盖：行图标 `0x76ea38`、详情/概览/列表/公会卡/队伍；候选未覆盖：技能对比 `0x82a408`（icon group 21 part 3/4）、`open_sale`/工坊/管理/名称行）。

**run182 图标修复（2026-12-26，用户实测）**：装备详情 `0x77f468` 改为按**面板记录 id** 绑定（防具 0x42a/原版候选 0x6f 不再被覆盖）；支持“选择想要更改的装备”候选的**栈上临时记录**（0xefffxxxx；修正 `icon_record_id` 地址范围；不是“注册为太刀”导致）；自定义候选 0x7f31 与装备箱行 `icon_elem` 均命中自定义图标，用户确认修好；无头回归 `test_content_icon_record`（1021/941）。
**武器类型注册层（run183 已实现）**：`mhgu.weapon_type` / WASM `rm_content_register_weapon_type` + `rm_content_register_weapon_under_type` 支持注册类型（`type_id` 16..65535 全局占号；载体 kind 7..21、base_id、icon/icon_slot、默认 style/stats；`mhgu.weapon{type=...}` 继承）与按类型 ID 绑定风格（`style.kinds={"<type id>"}`）；测试示例 `scripts/real/mods/register-test`（风格/类型/武器全叫 **测试**）已实机加载（type_id=16、0x7f71 克隆、style 0→5）。
**仍缺（用户实机反馈）**：注册层不会自动出现在 GU 原生菜单——`加工店→生产武器` 仍只有原版 14 类、`道具箱→更改风格·狩技` 仍只有原版 6 风格。需后续原生菜单注入：
- 风格列表：按 super-wzk `weapon/style/menu.rs`（0x548b7c open、0x5490fc update、光标/列表控件 0x557d78/0x54edec/0x54ee34/0x557d90/0x5c5500/0x5c55b0/0x637958/0x561270）把自定义风格行加入 6 原生行后、处理选择/应用/保存 style_id/狩技页；
- 工坊：按 `weapon/trade/menu.rs`+`native.rs` 注入自定义类型类别行（0x592fe0/0x593514）、生产目录/行/详情（0x6f2b30/0x6f9438/0x6f53e4/0x6f8648/0x6f9b18）与素材/金额/提交；至少先做只读展示再接生产写入；
- 自定义类型/风格 ID 的存档/联机同步（super-wzk `profile`/`multiplayer`）。

**剩余卡点**：
- 道具箱 **“取出道具” → 10x10 储物格**（`GAME-ACTIONS.md` 记录 item box grid `0x9169dc`、翻页 `0x85f8c4`/`0x85f914`）尚未进入/截图；“更改·出售装备”装备箱界面也未打开；
- 带 `ui-hook-probe` 的一次短实机（进自己家→道具箱“更改·出售装备”/“取出道具”/“更改风格·狩技”与工坊二级菜单）尚未跑；跑完看 `icon_elem` custom 行/`open_sale`/`skill_cmp`/`mgmt_*` 日志后，再决定补 `0x82a408`、`0x7b973c`/`0x76e810` 或菜单 hook（不盲加未验证 hook）；
- 工坊 **生产武器/防具、装备强化、装饰品** 的二级列表与素材/金额/确认流程尚未进入/截图；
- 仓库仍没有「装备箱/商店/工房/强化/派生/管理行」的行渲染 hook 与截图；剩余图标行（不走 `0x76ea38`/`0x7A41A0` 的独立绘制路径）未覆盖，`0x760c5c`/`0x0162E7DC` 类别图集线索尚未接完；
- 原生交易/购买/生产/强化/派生执行（金额/素材/确认/fallback）未实现；`p2-panel` 只是自定义覆盖层。

**需要帮忙**：
1. 从 `run180` 已核验的入口继续：道具箱“取出道具”→10x10 储物格、道具箱“更改·出售装备”→装备箱/出售列表、工坊“生产武器/防具/装备强化/装饰品”→二级列表，截图 + 日志，定位行绘制/图标/购买/生产函数；
2. 对照 super-wzk `weapon/trade/menu.rs` / `native.rs` / `equipment/grid/management.rs` / `weapon/guild.rs` 的 hook 地址，补 Lua 行级 hook + 测试夹具 + 实机证据；
3. 先做「只读展示 + 图标/名称正确」，再做「购买/生产/强化/派生」写入与失败回退。

## 2. 完整风格 / 狩技 / 动作引擎

**现状**：`style_id`、`base` 0–5 字节应用/恢复、`commands`（run148 实机）、`art_slots`/`arts` 的 GU hook（`art_capacity` 0x4778AC、`art_ready` 0x4A26C8、`art_compatible` 0x477848，无头验证）、`on_damage`/`on_hit`/`on_settle` 真实结算（run122/130/137/153）、自定义风格列表页面 `p2-panel`。
**卡点**：
- `art_*` 三个 hook 的真实狩技/装备菜单表现尚未实机确认（run180 已确认入口：**道具箱菜单 →“更改风格·狩技”** 可进入风格/狩技相关界面，尚未实际打开；暂停菜单无入口）；
- 狩技表写入、换装风格列表、`custom=true` 完整动作/运动/输入派生/控制器/联机回放未实现（`custom=true` 目前 fail-fast 拒绝）；需要 native/Forge 风格引擎（参考 super-wzk `StyleRegistryV4`/`tarnished`、Rise-Style）。

**需要帮忙**：
1. 实机打开狩技/装备菜单，记录 `0x4778AC`/`0x477848`/`0x4A26C8` 调用与结果（可参考 `art-probe` 日志方式），确认 override 生效；
2. 设计/实现最小「风格列表 + 狩技表」写入（先只读/安全切换），补无头 + 实机证据；
3. 评估 `custom=true` 动作接管（可先做单武器/单招式的 native 插件样例，保留原版 fallback）。

## 3. 真实内容表注入：道具/防具/护石/词条/怪物/任务/地图

**现状**：`item/equipment/effect/trait/monster/quest/map/recipe` 有全局内容 ID、跨模组 `content_meta`、字段校验/导出、recipe 交叉引用校验；但游戏真实表尚未注入。
**卡点**：需要逆向并安全 hook 各表（道具/防具/护石/技能/怪物/任务/地图）的加载/查询/生命周期；目前只有目录层，UI/掉落/任务不会消费。
**需要帮忙**：选一个最小种类（例如 **道具** 或 **护石/装备效果**）做端到端样例：真实表条目注入 + 查询可见 + 卸载恢复 + 存档副本验证；先做静态校验与数据表，再逐项接 native 表。

## 4. 音频：BGM 已验证；MCA/DSP 语音与自定义 Opus 编码仍缺

**现状**：
- `tools/audio_pack.py` + 内置 DSP ADPCM（`tools/mhgu_adpcm.py`）完整 WAV→MCA→ARC；真实 15.arc SNR 40.3/34.4 dB；run151/152 overlay 读回；
- **BGM 覆盖播放已验证（run171/172）**：`MHGU_AUDIO_WAV` 捕获 Bherna 混音，用游戏格式 `bgm_title.opus` 覆盖 `sound/bgm/map/v0*/wav/*.opus` 后频谱/包络显著变化（基线 corr 0.999/0.969 → 0.986/0.677）→ 游戏音频确实播放 mod romfs 的 BGM。
**卡点**：
- rebuilt 15.arc 里的 MCA/DSP **语音/音效**在游戏内直接播放未隔离验证：我们试过 f/vo tone（run162/163/164）、otomo jump（run165）、armor 10/25（run166），目标音效/语音在测试场景中未触发，捕获不到 tone；需要找到必定触发的语音/音效（或 hook 音库/资源加载）并捕获 `MHGU_AUDIO_WAV`；
- 游戏 `.opus` 是**自定义容器**（头 `2c 4c 0d 00…`，无 `OggS/OpusHead`），raw ffmpeg Ogg Opus 不被接受（run170 tone 失败）；当前只能“用游戏格式文件替换”，不能自定义编码 BGM；
- 人耳听感/完整战斗语音未验证。
**需要帮忙**：
1. 找到必定播放的 voice/SE（如特定动作/受击语音/任务开始语音），或用 `MHGU_AUDIO_TRACE`/资源加载日志定位，然后做 tone overlay + `MHGU_AUDIO_WAV` 分析（可复用 `scripts/real/audio_bgm_swap_check.py` 思路）；
2. 逆向 `.opus` 自定义容器（或找到可生成该格式的编码器/工具），补 `audio_pack` 的 BGM/Opus 构建路径并实机验证；
3. 用 `scripts/real/save_custom_weapon.py` 等存档副本做端到端语音/音效替换听感测试。

## 5. 平台验证与打包（Windows / Android / OHOS）

**现状**：Linux 本地构建/真实游戏运行/无头测试通过；Windows `windows-runtime` CI 通过（不含游戏 DLL，因为没有玩家游戏文件）；Android native 加载由 PR #16 贡献者真机验证；运行时模组自动加载已推广到**所有平台**（2026-12-25 起全平台 drop-in；无头 `test_drop_in_and_stale`/`test_android_drop_in` 覆盖，Windows/Wine 实机验证 `gu-levels`；Android 真机行为仍为外部验证）；OHOS 有构建/真机记录但本轮未复测。
**卡点**：
- 本预览版已附 **Linux 归档、Windows 包、Android arm64 APK**（见 release 资产），但：
  - Windows 包：runtime 来自 GitHub 工作流 `windows-runtime-no-gamedll`，`mhgugame.dll` 由本地交叉编译并链接同一 `gamelib.id`；**未在 Windows/Wine 上启动实测**；
  - Android APK：arm64-v8a、package `io.github.morerokk.mhguxxrelink.preview`（可与正式包并存）、**debug 签名**（非官方 release 签名，不能覆盖正式版）；**未在 Android 真机安装/实测**（自动加载、native、P2 API、音频、存档/游戏目录选择）；
  - OHOS 仍未附 HAP（需 OHOS 工具链/签名 + 真机验证）。
- 预览版通过 GitHub pre-release 发布，正式版自动更新器只跟随正式 latest；预览包（尤其 Android debug 包/Windows 包）的升级/覆盖安装流程需要真机验证。
**需要帮忙**：在对应平台真机验证 Windows/Android 预览包并记录到 `docs/PORT-OHOS-MIGRATION.md`、`docs/evidence/`；补 OHOS HAP 构建/签名；若正式 Android 包需要同一签名升级，请用维护者的 release keystore 重新签名。

## 6. 重新生成 `generated/` 并全量回归（发布质量项）

**现状**：`tools/neon.py` 在 `generated/`（2026-12-20 生成）之后有 NEON 修正（`ff9c689`、`2668dbe` 等），因此 `make dist` 的 `GEN_ID` 守卫生效（当前 `generated/gen.id=db4b154441ed87b3`，当前工具期望 `6eff9791d1cb95fd`）。本次 `0.26.0-preview`（以及 0.25.0-preview）的 **Linux 归档沿用现有 `generated/` 构建**（运行时/测试/实机均基于它通过）；为快速发预览未在发布前跑完整 `make gen`。
**需要帮忙 / 正式版前必做**：
1. 在持有游戏文件的机器上 `make gen GAME=<含 exefs/romfs 的目录>` 重新生成 `generated/`（会更新 `generated/gen.id`）；
2. `make -j8`、`make ci`、`make leak-runtime-mod`，并重跑真实 save 副本任务（run105/107/108/137/148/153 等）确认 NEON 修正无回归；
3. 用新 `generated/` 重新打包并更新证据/校验和；在正式版之前完成，预览版用户请知悉此限制。

## 7. 其它待验证/小项

- 切回原版武器后的全部列表图标恢复回归；`f_746f84` 恢复路径完整截图。
- gauge overlay 截图（游戏 `shot` 不含 overlay；可用 F12 捕获 overlay，如 run159）。
- 更多 `mhgu.equip` 组合（同模组切换已修 run159；跨模组冲突/回滚/存档读回）；实例表跨重启持久化（当前运行时表不写存档）。
- Windows/Android/OHOS 的输入/音频/触控与 P2 API 真机回归。
- PR #17/#19/#20（Android 自动加载）已合并；欢迎继续反馈 Android 真机行为、旧版迁移/停用状态问题。

## 8. 如何提交成果

- PR 标题建议：`feat(p2.1): ...` / `fix(p2.2): ...`；正文写清验证命令与结果、证据文件路径、已知边界。
- 不确定/半成品也可以先开 Draft PR 或在描述里写“当前卡在哪、需要什么帮助”，我们一起把最小切片做出来。
- 需要游戏内坐标/任务/存档夹具？现有 `scripts/real/`（`save_custom_weapon.py`、`audio_pack_real15_check.py`、`audio_bgm_swap_check.py`）与 `docs/evidence/` 可参考；不要触碰真实存档或提交游戏数据。
