# 模组武器真实 save 验证套件（项目方/外部）

本环境没有测试存档（`testsave` 不存在，标题界面 `local_player` 未加载），所以“读档→装备 Relink Blade→进任务”需要项目方用真实 save 跑一次。已提供自动夹具：

```sh
# 1) 备份你的存档目录（脚本不会写存档；但请先备份）
# 2) 运行（--save-dir 指向存档根目录，里面应有 save_0/system 等；不给则用默认存档位置）
scripts/validate_mod_weapon.sh --save-dir /path/to/save --seconds 40
```
脚本会：创建临时 `runtime_mods/`（`examples/mod-weapon` + `mod-weapon-verify` 探针）→ 以 `MHGU_RUNTIME_MODS_DIR` 启动游戏 → 探针每 60 帧记录 `local_player` / `lookup(7,0x7f01)`（指针与前几个 word）/ 用托管补丁把本地武器 piece id 改为 `0x7f01` → 截图 `01-boot.png`/`02-after.png`（`shots/` 复制到运行目录）→ 汇总日志。

退出码：
- `0`：探针看到本地猎人、`lookup(7,0x7f01)` 非 0、`equipped=true`；
- `3`：没有本地猎人（无 save/标题界面）——本环境当前结果（见日志 `local_player unavailable: local player not loaded`）；
- `1`：其它失败（看 `run dir` 里的 `log.txt`）。

## 本环境探测结果（2026-12-24，标题界面）
`manager=0x19ad2350` 可读，但 `mgr+0x1c/0x38/0x3c/0x50..0x84/0xf8/0x1d0/0x1d4` 全为 0，`lookup(7,1/2/3)` 均返回 0（`piece not found`）：装备各表在标题界面尚未初始化，**必须读档/进入游戏后才会填充**，因此真实 `lookup` 布局只能由项目方用 save 验证。探针现在会记录 `manager=... +0x1c=... +0x38=... +0x5c=... +0x60=... +0x1d4=...` 及非零表指针的 `[p]`、`[p+0x64]`，请连同 `lookup` words 一起回报。

## 请项目方确认/回报
1. `mod-weapon-verify: local_player ...`、`lookup(7,0x7f01)=0x... words=...`、`equipped=true` 是否出现；
2. 原生装备/道具界面：Relink Blade 是否以基础武器（Great Sword）名称/图标显示、还是空白/未知；装备后模型、攻击动作、伤害数值（`patch` 当前只证明 clone 数据可改，真实数值字段偏移未验证；若 `lookup` 返回的是对象槽指针而非对象本体，`patches` 的语义需按日志 words 调整——见 `docs/RUNTIME-MODS-PHASE4.md` 目标轮 9 记录）；
3. 进任务后动作/命中是否正常、存档里武器 id 是否保持 `0x7f01`（禁用 mod 后原版把未知武器当空/替换，请保留备份）；
4. 需要截图：F1 的 `mod-weapon` 面板、装备后道具栏/状态、进任务画面。

## 已知限制（未完成/未验证）
- **原生菜单名称/图标表补丁、独立模型/数值表**：未实现；当前 `mod-weapon` 用基础武器数据克隆 + 托管补丁 + 自定义 UI（面板/整页/图标）展示模组身份；原生 UI 可能仍显示基础武器名/图标。
- `lookup` 返回结构：从 `generated/main/main_019.c` 的 `f_33c208` 看，`kind=7` 分支返回 `[manager+0x38] + id*8`（槽数组指针，首 word 再指向对象）。`content.lua` / `content_c.h` 已支持 `layout="auto"/"direct"/"slot"`（auto 按首 word 指针探测；slot 模式克隆槽+对象、patch 对象、返回槽克隆）；Lua `content-slot-test` 与 native `native_weapon_mod` 双武器夹具已覆盖 direct/slot 两种布局；探针仍打印 `words`，若真实行为不符请回报以调整。
- 真实攻击/伤害数值字段偏移、模型/音频资源加载未做。


## P5 图标钩子验证（2026-12-24 追加）

`scripts/validate_mod_weapon.sh` 的 `mod-weapon-verify` 探针现在同时挂 `game.equip.icon_rect`（`0x760918`）AFTER 钩子：
- 当 `kind == 4`（武器类型图标）时记录 `icon_rect kind=<kind> value=<class> rect_bits=<x0>,<y0>,<x1>,<y1>`（IEEE 单精度位模式，如 `0x42600000`=56.0f）；
- 用于实机确认命名点触发与 class→rect 解析；要验证自定义 class 覆盖，可在探针里对 `value == 5` 用 `rm.guest_write_u32(p + n, bits)` 改 rect 后观察 UI（需真实 save/界面，外部验证）。
- 也实际测试 `game.equip.icon_set`（`0x76e6a8`）可用 `call_arg(call,0..4)` 观察 `(ui, slot, element, kind, [sp] value)`。
