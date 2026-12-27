# 实机证据索引

| 目录/文件 | 对应功能 | 关键结论 |
| --- | --- | --- |
| `m4-3/custom-icon-checker-detail-run96.png` | M4-3 图标（详情弹窗） | `content.register_weapon{icon=...}` 后详情显示 checker 图标 + 图标测试大剑 LV3/777/+88/25%/2 孔 |
| `m4-3/custom-icon-detail-and-overview-run98.png` | M4-3 图标（详情+大预览/右侧列表） | 右侧装备详情列表第一行同样 checker |
| `m4-3/custom-icon-party-list-run90.png` | 队伍列表图标 | 绑定 `icon_set` atlas4 group6/part2 生效（run90 用户确认）；装备详情另由 `status_weapon_details` group17/2 控制 |
| `m4-3/fc4fb58-gs-to-class1-remap-no-visible-change.png` | 已排除路径 | 仅改 `f_c4fb58`/图集 rect 不改可见装备图标 |
| `m4-3/ls-visible-icon-baseline.png`、`gs-visible-icon-baseline.png` | 原生图标基线 | 可见图标随 class 变化（LS 粉太刀 ↔ GS 白大剑） |
| `registry/run99-style-readback.txt` | 原生风格字节 | `record+0x4d9` 0→3 写回读 3 |
| `registry/run105-regdemo-exact.png`、`run105-log.txt` | 注册层（精确 `examples/regdemo`） | 名称/数值/图标/风格 0→5→0/恢复；`gauge` 面板创建但 `shot` 不含 overlay |
| `registry/run106-claims-smoke.txt` | 宿主内容 ID 占号 | 加 `RmClaim` 后 regdemo 正常 finalize/equip/style/clone |
| `registry/run107-*`/`run108-*` | 存档获取闭环 | manifest → `save_custom_weapon.py --manifest` → 读档 `local piece id=0x7f31`（无运行时 equip）、风格 5、详情显示自定义图标/数值 |
| `p2/run115-hub-save-loaded.png` | 标题→角色选择→据点（无 quickhunt） | 存档副本进入 Soaratorium 据点，角色预览/场上为自定义太刀 `0x7f31`；为 P2 商店/工房/装备箱 UI 测试铺路 |
| `p2/run116-travel-menu.png`、`p2/run118-bherna-village.png` | 据点→村庄移动 | `QUICKHUNT=town` 停在据点；X 打开村庄移动菜单，DOWN+LEFT+A+A 到 Bherna（`[discord] town 1`）；为商店/工房/装备箱/公会卡 UI 测试铺路 |
| `p2/run122-ondamage-real.txt` | P2.2 真实怪物结算 | 任务 404 + `START_AREA=4` + `SUMMON=240 KEEPHP=1`：on_damage raw 11→5，怪物 HP 2204→2199；on_hit/on_settle 触发 |
| `p2/run130-onsettle-real.txt` | P2.2 on_settle HP 上下文 | 修正探针 `rm.hit_context(call)` 后：on_damage raw 6→3、on_settle hp_before=2204 hp_after=2201 loss=3、keephp HP 2201/2204 全对上（命中日志 pal hate 高/伤害小，攻击来源可能是随从/非玩家挥砍） |
| `p2/run137-hunter-hit-real.txt` | P2.2 猎人自身挥砍命中 | 探针改 guild（valor 拔刀是 Guard Point）：`[plcoll] hit` → on_damage 39→19 → `[dummy] hit: part 3, damage 19, kind 1` → on_settle（DUMMY 模式每击只扣 1 HP）；证明猎人挥砍与改伤链路 |
| `p2/run131-village-menu2.png`、`p2/run136-guild-card.png`、`run136-guild-card-crop.png` | 村庄菜单/公会卡图标（修复前） | Bherna 菜单页2 含 能力值/装备详情/公会卡片/动作/选项/结束游戏；公会卡第 2 页装备行显示自定义武器**名称**但图标仍是原版 LS 粉太刀 |
| `p2/run140-guild-card-custom-icon.png`、`run140-guild-card-custom-icon-crop.png`、`run141-equipment-detail-regression.png` | 公会卡图标修复/回归 | `content.lua` 0x7A41A0 AFTER hook 后公会卡装备行显示 checker 自定义图标；run141 装备详情/右侧列表仍正常（checker + 注册测试太刀/数值） |

> 截图与日志来自本机真实游戏 + 存档副本（`.work/p5-real/`，`MHGU_SAVE_DIR` 指向副本）；证据副本在本目录，原始素材不随仓库发布。
> 早期 run34–run88 的路径/结论见 `docs/RUNTIME-MODS-STATUS.md`（当前）与 `docs/archive/RUNTIME-MODS-STATUS-HISTORY.md`（历史）、`docs/RUNTIME-MODS-ROADMAP.md`。
| `audio-pack-real15-report.txt` | P2.4 真实 15.arc 构建校验 + 完整 WAV→MCA→ARC | 本地 dump 15.arc（275,777 B/17 条目）：① 预编码 MCA 构建（17 条目/00→01/preserve/确定性）；② 真实 00/05rev 解码为 WAV → `--encode-wav` 内置 DSP ADPCM → 重建 ARC → 再解码 SNR 40.3/34.4 dB、17 条目/preserve/确定性；听感/游戏内播放未验证 |
| `p2/run148-command-padx-real.txt` | P2.2 style.commands 实机 | `examples/regdemo` + `QUICKHUNT=101`：两次控制文件 `X 6` 各触发一次 `regdemo: command Pad X fired`（脚本注入并入 RM input snapshot） |
| `p2/run151-voice-overlay-real.txt`、`run151-voice-overlay-real.png` | P2.4 overlay 冒烟 | 重建 15.arc（00←01 体）放入 `mods/voice15-check/romfs/`，ROMFS 管理器读取/校验（`1 archive(s) checked against the game's, 0 merged`）并正常运行；音频播放/听感未验证 |
| `p2/run152-voice15-romfsread-real.txt` | P2.4 重建 ARC overlay 读回 | `--encode-wav` 重建 15.arc（275,504 B，sha256 24faebf3…fbf）放入 overlay 后 `rm.romfs_read` 返回 len=275504 / head=4152430011001100 / hash4k=3417867375，与 Python 计算一致（原版 275,777 B）；游戏正常读档进任务；音频播放/听感未验证 |
| `p2/run153-hunter-hit-keepreal.txt` | P2.2 猎人自身挥砍真实 HP 账本 | `onhit-real`（guild）+ `SUMMON=240 KEEPHP=1 PLCOLL=1`（无 DUMMY）：`[plcoll] hit` → on_damage 95→47 → on_settle HP 2196→2149 loss=47、raw 72→36 → HP 2086→2050 loss=36，keephp HP 一致 |
| `p2/run159-p2-panel-initial.png`、`run159-p2-panel-guild.png`、`run159-p2-panel-give.png`、`run159-p2-panel-real.txt` | P2.1/P2.2 自定义风格列表/获取目录页面 | `examples/p2-panel`（`rm.ui_page`）：列出 style_id/weapon_piece/recipe/实例；run159 按钮点击实测：0x7f63 → 0x7f62（style 恢复）→ 0x7f63（style 激活）→ 实例 #3；F12 截图含 ImGui overlay（942×1014）；非原生游戏菜单 |
| `p2/run172-bgm-swap-audio.txt` | P2.4 BGM 覆盖播放验证 | `MHGU_AUDIO_WAV` 捕获 Bherna 混音；把游戏格式 `bgm_title.opus` 覆盖到 `sound/bgm/map/v0*/wav/*.opus` 后：基线两次 corr 0.999/0.969，替换后 0.986/0.677，low 0.235→0.379、high 0.172→0.091、RMS 0.0395→0.0290；游戏 `.opus` 为自定义容器（raw Ogg 不接受）；脚本 `scripts/real/audio_bgm_swap_check.py` |
| `p2/run173-runtime-mods-panel.png` + `.txt` | 统一 Runtime Mods 面板实机 | F1 → 模组 → 运行时模组：清单/元数据/依赖状态/加载顺序/按 mod 分组设置/冲突；面板由 `test_mod_panel` + `rmod_list.py` 无头测试覆盖 |
| `p2/run174-gu-levels-wine-*` | Windows 版 Wine + gu-levels 0.9.4 | Windows 0.25.0-preview zip 在 Wine 11.23 启动：WASM 加载 `1 loaded,0 failed`、Frontier registry 543/7513、GU skills ready、17 archives merged；标题/F1 运行时模组截图；仅标题/F1，未走工房/任务 |
| `p2/run175-gu-levels-dropin-linux-*` | 全平台 drop-in + 残留 enabled.txt | gu-levels 不在 enabled.txt、enabled.txt 仅含已删除模组残留行：残留行被忽略不报错，gu-levels 自动加载并初始化成功；截图+日志 |
| `p2/run176-forge-button-*` + `.txt` | F1 Forge 按钮修复 | `mods.forge` 不再依赖已启动 Forge 插件；无插件干净安装下按钮亮起可点，点击打开内置 Forge 窗口（About Forge/Loaded Plugins/Plugin UI）；截图+日志 |
| `p2/run177-pr23-scene-fx-linux.png` + `.txt` | PR #23 场景特效接口实机 | Linux 1280x720 1x：native fixture 提交 3 顶点 additive batch；`Runtime Mod scene: 3 vertices in 1 batches`；画面出现白色三角+`scene accepted`；无崩溃/错误 |
| `p2/run178-l1-gameplay-hit-regress.txt` | 分层 Phase 2 实机回归 | L1 抽出 `runtime_mod_gameplay.c` 后真实游戏 P5 命中：on_damage 11→5 → hp 2204→2199 loss=5；plcoll hit 59→29 → 2199→2170 loss=29；13→6 → 2170→2164；hit_context 与 on_settle 一致；983 checks/903 leak |
| `p2/run179-pr24-scene-atlas-linux.png` + `.txt` | PR #24 场景图集实机 | Linux 1280x720 1x：atlas 1x1 上传 + 6 顶点/2 批次（无贴图+贴图）；`Runtime Mod scene atlas: 1x1` / `Runtime Mod scene: 6 vertices in 2 batches`；`scene accepted`，无崩溃；1017 checks/937 leak |
| `p2/run180-bherna-smithy-itembox-tour*.png` + `.txt` | P2.1 实机 UI 入口验证（用户操控） | Bherna 村口→工坊（着火帐篷，NPC“贝鲁纳村加工商”，加工店：生产武器/防具/装备强化/装饰品）→猎人的房子（道具箱在室内，A 打开 9 项菜单：收纳/取出/个人组合/调和·出售/更改造型/更改·出售装备/装备的个人组合/更改风格·狩技/道具补给队）→收纳道具“道具袋 1/4”列表；`[prompts] context: town/menus` 与 `MHGU_LOG_MOVES=1` 日志；真实存档只读副本、空模组；证据图 8 张+路线联系表 |
| `p2/run181-ui-hook-map.txt`、`run181-bherna-worldmap.png`、`run181-worldmap-dest-home.png`、`run181-home-bherna-room.png`、`run181-home-soaratorium-room.png` | P2.1 确定性入口 + UI hook 参考对照/探针 | 世界地图 X → 目的地 → `移动至自己家` 直接传送进猎人的房子/据点房间（道具箱在身侧，无需村庄走位）；新增只读探针 `scripts/real/mods/ui-hook-probe`（20 个 super-wzk 参考地址，加载实测抓到真实 `icon_set` 调用）；对照 `content.lua` 现有覆盖与 0x82a408 技能对比/0x8e9388 open_sale/工坊/管理/名称行缺口 |
| `p2/run182-ui-icon-detail-replace-fix.txt`、`run182-bug-*.png` | 装备详情/替换弹窗图标修复（用户实测） | 防具详情不再被自定义图标覆盖（按 record id 绑定）；替换弹窗候选栈上记录 0xefffxxxx 正确识别（原版候选 id=0x6f 不绑、自定义 0x7f31 绑、防具 0x42a 不绑）；0x76ea38 装备箱行图标命中 custom；新增无头 `test_content_icon_record`；**1021 checks / leak 941/0**；用户确认修好 |
| `p2/run183-weapon-type-registration.txt`、`run183-weapon-type-test.png` | 武器类型层注册 + 测试/测试/测试 | `mhgu.weapon_type`（type_id 16..65535 全局占号、载体 kind/base/共享 icon/默认 style/stats）、`weapon{type=...}` 继承、多武器共享 icon descriptor、风格按类型 ID 绑定；WASM `content_c.h` 对等类型 API；`register-test` 注册风格/类型/武器全叫“测试”并实机加载（type_id=16、0x7f71 克隆、style 0→5）；无头 1025/945；**原生菜单未注入**（生产武器 14 类/更改风格 6 风格）边界与下一步见文件 |
| `p2/run184-0.27-preview-smoke.png` + `.txt` | 0.27.0-preview Linux 构建实机冒烟 | `make -j8 VERSION=0.27.0-preview`（含 `runtime/gu` ARM32 Rust 镜像）启动；quest 404 出发到 area 4（departing）、60fps、无错误；`Runtime Mods 0 loaded/0 failed`；仅启动/城镇→任务出发冒烟，未做完整任务/内置注册内容实机 |
| 发布记录 | 0.27.0-preview 第三版发布（2026-12-27） | Linux `55,497,825` B / Windows `56,360,314` B / Android `158,431,873` B + `SHA256SUMS-0.27.0-preview.txt`；Windows CI run 52062340925 success；Linux 冒烟 run184；`make ci` 1291 双后端 + audio 57 + docs 89/0 + hit-settle-csv 7；leak 1136/0；`test-gu-content`/`test-settings-panel` 通过 |
| `p2/run185-forge-narrow-bridge.txt`、`run185-forge-companion.log.txt` / `-global-companion.log.txt` / `-safe-mode.log.txt`、`run185-forge-companion.png` | Forge 窄桥实机验证（scoped companions + 安全模式） | Linux 真实游戏（本地 ForgeBench/hookbench 夹具 + 本地 native companion 测试模组，均不提交）：`stage`/`DT_INIT init()`/`onLoad/onInit/onUpdate`/`forge_hook_create`（main+0x67254）/`stop` 全链路成功；发现并修复标准 Forge 预设 `DT_INIT` 被 `scoped_symbols` 误拒（原 `-4`）→ 现允许对齐 text 内 DT_INIT 并首次 tick 先调用；全局同名冲突 `-2` 不覆盖；`MHGU_DISABLE_FORGE=1` 安全启动不加载 Forge 插件、companion stage `-4`、游戏正常到城镇；文档 `docs/FORGE-COEXISTENCE.md` |
| `p2/run186-pr41-smoke.txt`、`run186-pr41-smoke.log.txt`、`run186-pr41-smoke.png` | PR #40/#41 合并验证（run186） | PR #41 审查/合并（无二进制/游戏数据；可选 GU ports + 离线转换器）；`make -j8`、`make ci` 1340 双后端 + audio 57 + docs 90/0 + test_mhgu_ports 18 + rmod_check 22、leak 1166/0、`test-gu-content`/settings 测试全绿；真实游戏无 mod 城镇冒烟 60fps 无 error；可选 ports/转换产物实机逐项未验证 |
