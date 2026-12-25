# 武器基础/等级数据表与自定义数值（M4-1）— 参考模组数据 + 本机实机验证

> **已归档（2026-12-25）**：内容已合并到 `docs/RUNTIME-MODS-API.md`；本文件仅作历史参考，不再维护。


参考：`super-wzk/mhgu-mods`（`plugins/mhgu-sdk-runtime/src/equipment/tables.rs`、`crates/mhgu-sdk/src/weapon/native.rs`、
`docs/design/weapon-equipment-ids.md`），以及 Akumi-xu / Wilds Gunlance 等外部模组源码。本文记录在本机真实游戏
（MHGU 1.4.0，真实 save 副本）实测确认的布局与 `content.weapon_stats` / `register_weapon{stats=...}` 实现。

## 表位置与索引

- 装备管理器 = `content.manager()`（GOT → manager；本机实机 `0x19ad2350`，主代码 `main+0x1856B18` 也指它）。
- 管理器 `+4*slot` 是表对象；表对象 `+100` = 行数，`+108` = 行数组指针（行前 8 字节有 header：stride、count）。
- 武器类按 **class**（记录 `+0x4d4`；0..14，跳过未使用的 class 5）取紧凑槽 `s = class > 4 ? class-1 : class`：
  - base 表槽 `20 + s`，level 表槽 `34 + s`，消息表槽 `48 + s`。
  - 猎人的 piece kind（`piece+4` 低 5 位）= class + 7；本机 Long Sword 为 class 7 / kind 14 → s=6 → 槽 26（base）与 40（level）。
- 本机实测：slot 26 表对象 `0x19add350`，count 127，rows `0x197bb3a8`；slot 40 表对象 `0x19916580`，
  count 876，rows `0x195f9098`，stride 20。
- **base 行** 40 字节；`entry = rows + id*40`（实测 `0x197bb3a8 + 0x67*40 = 0x197bc3c0` = `lookup(14,0x67)`）。
- **level 行**是对象（`+0` vtable，真实游戏 LS 为 `0x01939d54`），melee/GL/HH/IG/LS 行 20 字节，DB/SA/CB 24 B，
  Bow 36 B，Bowgun 104 B（见 mhgu-mods `tables.rs`）。

## base 行字段（LS class 7 / kind 14，entry 0x67 实测）

| 偏移 | 含义 | 0x67 值 |
|---|---|---|
| +0x00 | vtable | 0x01939a4c |
| +0x04 | 行号/id | 0x67 |
| +0x08 u16 | 模型 id（`weapon\w07\swo<id>\ken<id>`） | 171 |
| +0x0a u16 | `srqr_no` 音效/资源请求号 | 171 |
| +0x0c u8 | `snd_material` | 1 |
| +0x0d u8 | 最大等级索引（`+1` = 等级数） | 2（→ LV3） |
| +0x0e u8 | `max_lv_for_limit` | 1 |
| +0x0f u8 | 稀有度 | 9 |
| +0x10 u32 | 价格 | 58000 |
| +0x14 u8 | `price_change_lv` | 0 |
| +0x15 u8 | 属性类型 `element`（0=无；0x68..0x6b = 4/3/2/5） | 0 |
| +0x16 u8 | `color_index` | 0 |
| +0x17 u8 | 未由 mhgu-mods writer 覆盖（0xee，待确认） | 238 |
| +0x18 u16 | `sort_id` | 153 |
| +0x1a u8 | `named` | 0 |
| +0x1b u8 | `special_skill` | 0 |
| +0x1c..+0x20 | `derive_lv[5]` | 0 |
| +0x21..+0x25 | `derive_id[5]` | 0 |
| +0x26 u16 | **level 表起始行号**（0x30b=779） | 779 |
| +0x27 u8 | 0x03（未定；LS 的 0x67..0x6b 均为 3） | 3 |

`content.weapon_stats` 也按 class 兼容 ExtraByte（DB/GL/SA/IG/CB：element/color/sort 偏移后移）与 Bowgun（无 element，sort 在 +0x16）布局。

## level 行字段（melee 20B；实测行 779..781）

| 偏移 | 含义 | 0x67 lv1/2/3 | 0x68 lv1.. |
|---|---|---|---|
| +0x00 | vtable（**不可为 0**；否则 UI 调虚方法会崩） | 0x01939d54 | 0x01939d54 |
| +0x04 u32 | 行号 | 779/780/781 | 782.. |
| +0x08 u8 | `mNo` = base 行号（LS id） | 103 (0x67) | 104 (0x68) |
| +0x09 u8 | level（1-based） | 1/2/3 | 1..6 |
| +0x0a u8 | `kire_type` 斩味类型 | 133/134/135 | 146.. |
| +0x0b u8 | `kire_level` 斩味等级 | 10 | 4..12 |
| +0x0c i16 | **攻击力** | 310/320/330 | 160/180/240/... |
| +0x0e u8 | **防御力** | 60 | 0 |
| +0x0f i8 | **会心率** | 0 | 0 |
| +0x10 i16 | 属性值（原始值，如 31..36；元素类型在 base+0x15） | 0 | 31..36 |
| +0x12 u8 | **孔位数**（标准 melee；GL/HH 在 +0x13，DB/SA/CB 在 +0x14） | 3 | 1/1/2/2/2/2 |
| +0x13 u8 | 尾字节（0x19/0 等，保留/待定） | 0x19/0/0x19 | — |

- 其它 class 的 level 布局（mhgu-mods `write_weapon_level`）：Bow：attack+0xa、def+0xc、aff+0xd、element+0xe、slots+0x10、
  arc+0x11、charge_levels+0x12、charge_shots+0x13..16、coatings+0x17..22；Bowgun：attack+0xa、def+0xc、aff+0xd、
  slots+0xe、deviation+0xf、reload+0x10、recoil+0x11、special_shots+0x12..16、unique_shell+0x17..1b、…、load_enable+0x47..67。
- 本机 UI 验证：装备详情显示 **真名·麦里特塞盖尔 / LV3 / 攻击力 330 / 会心 0% / 3 孔 / 防御 +60**；与 row781 完全一致。
  poke `piece+4` 高 bits 到 0/1/2/3 → UI LV1/2/3/4、攻击 310/320/330/310；等级超出该武器行范围时 UI 回落到首行/旧缓存值。

## vtable 尾部（实测，entry 0x67；`vt` = entry+0x00 指向 0x01939a4c）

- `+0xd4 = 0x3112e4` → 返回 `this+4`（id）。
- `+0xd8 = 0x327070` → **按 (this, r1=level 索引) 返回 level 行对象**；UI 随后调用该行对象 vtable 的方法
  （这也是为什么自定义 level 行 +0 必须保留真实 vtable）。
- `+0xe0 = 0x3112ec` → setter `this+0x26` u16；`+0xe4 = 0x3112f4` → getter `this+0x26`（level 起始行号）。
- `+0xdc = 0x2da3b8` 默认返回 0；`+0xe8..` 为 0x2da3cc.. 默认方法。

## 已实现 API（content.lua）

- `content.weapon_stats(kind, id, level)`：kind = piece kind（7..21）；level = 0-based（UI=level+1，超界 clamp 到该武器等级数）；
  返回 `attack/defense/affinity/slots/kire_type/kire_level/element_value/...` + base 字段（model_id/srqr_no/snd_material/rarity/
  price/sort_id/named/special_skill/derive_*/level_start/max_level/...）。实机 run44：`kind=14,id=0x67,level=2` →
  `attack=330 defense=60 affinity=0 slots=3 kire=135/10 model=171 srqr=171 rarity=9 price=58000 sort=153 maxLevel=3 start=779`；
  `level=0/1` → 310/320。无头 `content-stats-test`（fake 表，545 checks）。
- `content.local_weapon_stats()`：直接用本地猎人 `kind/id/level` 调上函数。
- `content.register_weapon{ ..., stats={attack=777, defense=88, affinity=25, slots=2, kire_type=135, kire_level=10},
  levels={{...}, ...} }`：
  - 克隆 base 行后，把该类 level 表扩展：复制原 rows 到 guest 新缓冲区（保留原缓冲区不释放），追加自定义 level 行
    （`+0` vtable 复制自 base level 行、+4 行号、+8 mNo=base_id、+9 level、各 stats 字段），更新表对象 `+100/+108`；
    克隆 base 行 `+0x26 = 新起始行号`、`+0x0d = 等级数-1`；
  - 只支持已经由 `class` 判定的原生武器类（melee/bow/bowgun 布局）；`unregister()` 恢复表对象 rows/count 并释放扩展缓冲区。
  - **实机 run47**（`scripts/real/mods/stats-test`，`id=0x7f01, base_id=0x67, name='Relink Stats 测试',
    stats={attack=777,defense=88,affinity=25,slots=2,kire_type=135,kire_level=10}`）：
    装备详情显示 **Relink Stats 测试 / 攻击力 777 / 会心 25% / 防御 +88 / 2 孔**（`.work/p5-real/run47/stats.png`）；
    walk 武器模型仍是 `swo171`；首次尝试因自定义 level 行 `+0` 写 0 导致 UI 调虚方法崩溃，复制真实 vtable 后通过。
  - 注意：UI 的 LV 标签来自记录 `piece+4` 高 bits，与 level 行序号独立；想让 LV 与自定义等级一致可用
    `content.weapon_equip(reg,{level=...})`。base 的价格/稀有度等仍可用 `patches` 覆盖。
- 参考：`sdk/runtime-mod/lib/content.lua`、`tests/test_runtime_mod.c`（`test_content_weapon_stats`/`content-stats-test`）、
  探针 `scripts/real/mods/weapon-tables`、`stats-test`；日志 `.work/p5-real/run43/44/46/47`。

## 多等级职业的单行 `stats` 扩展（2026-12-24 修复，run82/87/88）

- 现象：`register_weapon{id=0x7f01, base_id=1, kind=7, stats={...}}` 在 GS（kind7）装备详情显示自定义名但数值
  **攻击 0 / 防御空**；LS（kind14）单行 stats 正常。
- 根因：UI 通过 `entry vtable+0xd8` 按 `piece` 当前 level 索引 level 行（`start + level`），**不会按自定义行数夹取**；
  单行 stats 只追加 1 行，piece level>0（本机 level=2）时读到 `start+2` 的越界/清零行 → 全 0。LS 当时的测试恰好 level 行
  读取在有效范围（或等级 0），未暴露。
- 修复（`content.lua`）：`stats=`（单表）按 base 行的等级数 `base_max_index+1`（`r8(obj+0x0d)+1`，GS id1 为 9、LS 0x67 为 3）
  重复生成同样行；显式 `levels={...}` 保持给定行数（需自行保证 ≥ piece level+1，或 `weapon_equip{level=0}`）。
- 实机 run88：GS 自定义（kind7, base 1, id 0x7f01, name 图标测试大剑, stats 777/88/25/2）在 piece level=2 显示
  **LV3 / 攻击 777 / 会心 25% / 防御 +88 / 2 孔**；日志 `custom stats level rows at 959 count 9 for kind 7`。
  run87 同样 3 行 level0 也显示 777。LS 仍为 3 行（310/320/330 系列逻辑不变）。
