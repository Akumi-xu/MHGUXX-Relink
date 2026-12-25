# register-test（run183：测试风格 / 测试武器类型 / 测试武器）

开发用示例模组：演示 `mhgu.weapon_type` 新武器类型层 + `mhgu.weapon{type=...}` 继承 + 风格按类型 ID 绑定。

- 风格 **测试**：`base="valor"`（5）、`kinds={"registertest:type"}`、`art_slots=2`、`on_equip` 日志。
- 武器类型 **测试**：载体 `class="ls"`（kind 14）、`base_id=0x67`、`icon="icon"`（`GUI\registertest\icon`）、`icon_slot=220`、默认风格 测试、默认 stats。
- 武器 **测试**：`type="registertest:type"`、`data_id=0x7f71`，继承类型的 kind/base_id/icon/icon_slot/style/stats。

用法（存档副本）：`save_custom_weapon.py <src> <dst> --manifest data/obtain.json --index 0` 把当前武器/箱内条目改为 0x7f71；
`MHGU_SAVE_DIR=<dst> MHGU_RUNTIME_MODS_DIR=<含本模组的目录> MHGU_QUICKHUNT=town ./mhguxx-relink`；日志应出现
`weapon_type registertest:type (type_id=16 ...)`、`cloned base weapon kind=14 -> mod id 0x7f71`、`style 测试 activated ... base style 0 -> 5`。

**边界**：注册层不注入 GU 原生菜单；`加工店→生产武器`（14 原生类）与 `道具箱→更改风格·狩技`（6 原生风格）尚未显示“测试”，
详见 `docs/P2-HELP-WANTED.md` §1/§2 与 `docs/evidence/p2/run183-weapon-type-registration.txt`。
