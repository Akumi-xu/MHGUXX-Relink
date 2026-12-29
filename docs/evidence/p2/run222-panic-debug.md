# 第一次 panic 排查（"panic occurred prior to initialization"，~0.74s）

## 已经发现的线索（来自 NullMoth 1401 自己的 bootfix 代码和他家 issue）
1. **VoodooPS2Controller 是已知笔记本 panic 元凶**：1401 的 `p1401/bootfix.py` 记录“已保存的两例笔记本 panic 都是
   VoodooPS2Controller 里的 page fault”，它的修复是 boot-arg **`ps2rst=0`**（跳过部分笔记本固件会出错的 PS/2 控制器复位）；
   如果加了还犯，就关掉 VoodooPS2，改用 USB 键鼠。我们当前 config **没有 `ps2rst=0`**，而且安装阶段根本不需要 PS/2 驱动。
2. **RestrictEvents / AMFIPass / AppleALC / USBToolBox 等可选 kext 也可能在早期 panic**；1401 的做法是：panic
   backtrace 里点到哪个可选 kext 就关哪个。安装器阶段不需要它们（只需要 Lilu + VirtualSMC 甚至更少），驱动装好后再由 1401 添加。
3. **内存属性表（MAT）**：1401 的 bootfix 指出，如果 OpenCore 日志里是 `MAT support is 0`（固件没有 memory attributes
   table），用现代组合（`RebuildAppleMemoryMap=true` + `SyncRuntimePermissions=true`）会早期 panic；应改成
   `RebuildAppleMemoryMap=false`、`EnableWriteUnprotector=true`、`SyncRuntimePermissions=false`。
4. **Above 4G Decoding / CSM / Secure Boot**：NullMoth 明确要求 Above 4G Decoding ON、CSM OFF。你的 RTX 2060 当前 PCI BAR
   全在 4G 以下（Linux 里 resource1 = 0xa0000000），看起来 Above 4G **可能没开**（或 BIOS 没这个选项/被隐藏）。
   如果 BIOS 里找不到 Above 4G Decoding，这是一个类似 nullmoth/1401#237（i7-9750H + RTX 2060 笔记本，同报
   `panic occurred prior to initialization`）的已知未解案例；先把能开的打开。
5. 还需要 **完整 panic backtrace 的最后 20–40 行**（或者照片）和 **OpenCore 日志**才能精确定位（`IOPCIConfigurator` →
   `npci=0x2000`；`AppleIntelCPUPowerManagement` → `AppleCpuPmCfgLock=true`；`VoodooPS2Controller` → `ps2rst=0`/关掉；
   可选 kext → 关掉）。

## 我准备好的三个 config（已用 ocvalidate 1.0.8 校验，0 问题）
- `config-debug1.plist`（**先试这个**）：只保留 Lilu + VirtualSMC；关掉 AMFIPass/RestrictEvents/AppleALC/VoodooPS2/USBToolBox/
  MCEReporter；boot-args 加 **`ps2rst=0`**；打开 `PanicNoKextDump=false`、`AppleDebug=true`、`ApplePanic=true`、
  `Target=65`（日志+panic 写到 ESP）；`AllowRelocationBlock=true`；其余不动。
- `config-debug2-nomat.plist`：在 debug1 基础上改用 MAT=0 的 Booter 组合（`EnableWriteUnprotector=true`、
  `RebuildAppleMemoryMap=false`、`SyncRuntimePermissions=false`、`FixupAppleEfiImages=false`）。
- `config-debug3-bare.plist`：最精简：**所有 kext 关、两个 ACPI SSDT 关** + MAT=0 组合 + `ps2rst=0`（若 debug1/2 还 panic，
  用它确认是不是 config/kext 之外的东西，例如 Needs BIOS/内存/CPU 问题）。
- 原 config 已备份在 `.work/OSX-KVM/hackintosh/efi-baremetal/EFI/OC/config-original.plist`，apply 脚本也会再备份 ESP 当前 config。

## 操作步骤（需要 root；脚本会备份）
```bash
# 1) 应用 debug1（默认就是 debug1）
sudo bash /home/elite/Downloads/apply-oc-config.sh debug1
# 2) 重启，BIOS 里确认 Below 4G/Above 4G 设置（见下），F7 选 OpenCore → 选 macOS Base System
# 3) 如果又 panic：拍下整屏（尤其最后 20-40 行 backtrace）；关机重启回 Linux
# 4) 回 Linux 后收集日志（OpenCore 日志 + panic 文件在 ESP 上）：
sudo bash /home/elite/Downloads/collect-oc-logs.sh
```
- 如果 debug1 还 panic：先跑 `collect-oc-logs.sh` 把输出/日志目录发我；想再试一次就
  `sudo bash /home/elite/Downloads/apply-oc-config.sh debug2-nomat` 后再重启；
  仍 panic 再试 `debug3-bare`。
- 恢复原配置：`sudo bash /home/elite/Downloads/apply-oc-config.sh restore`。
- 回 Linux：开机 F7 → EndeavourOS（默认启动顺序没动）。

## 重启前请确认 BIOS（开机 F2）
- **Above 4G Decoding = Enabled**（若菜单里根本找不到，请告诉我；先找 Advanced / Chipset / PCI 子菜单）
- **CSM = Disabled**
- **Secure Boot = Disabled**
- VT-d 可保持 Off，或 On + 我们 config 的 `DisableIoMapper=true`
- 把 BIOS 里与 Above 4G / Resizable BAR / Re-Size BAR Support 相关的选项截图或告诉我菜单里有没有

---

## 12:30 更新：已收到 12:22 启动的日志

`collect-oc-logs.sh` 拿到的 `opencore-2026-12-29-042246.txt`（262144 B）实际只有 **Apple `boot.efi` 日志**（AAPL 行 7KB，其余为 0）：
- `MBA:NV` / `MBA:OUT` = `-v keepsyms=1 debug=0x100 ps2rst=0` → **debug1 已生效**；
- `EB.LD.LKC` 加载 `BootKernelExtensions.kc` 用了 9.3s，`CSR:IN/OUT 0x40`，`EB.LD.LKC|-? Ok(0)`；
- `EB.RH.LRH|P! Err(0xE)`（恢复镜像里没有 `usr/standalone/OS.dmg.root_hash`，常见）、`EB.BST.FBS|! Err(0xE)`；
- 最后 `10.053s EB|LOG:EXITBS:START` → **OpenCore/boot.efi 已成功把控制权交给内核**，之后内核在 ~0.74s panic。
- **没有 `panic-*.txt`**：`panic occurred prior to initialization` 发生在 XNU 的 panic/NVRAM 日志初始化之前，OpenCore 的 `ApplePanic`（下次启动时从 NVRAM `AAPL,PanicInfo*` 读）拿不到内容；所以**只能靠屏幕照片/backtrace + OpenCore 自己的日志**。
- 这次文件里没有 OpenCore 自己的 `OC:` 日志（只抓到 AppleDebug 的 AAPL 行）。下一版 config 已关 `AppleDebug`、并加 `Target=0x51`（文件 + UEFI 变量日志），正常应能拿到 `MAT support is 0`、kext 注入、ACPI/内存等 `OC:` 行。

### 下一步（按顺序）

1. 先确认/告诉我：**debug1 这次是不是还是同一个 panic？** 如果是，VoodooPS2/RestrictEvents/AMFIPass/AppleALC/USBToolBox 已排除。
2. 应用 **debug2b-nomat**（最小 kexts + MAT=0 的 Booter 组合 + 关 AppleDebug + Target=0x51 日志；仍 `ps2rst=0`）：
   ```bash
   sudo bash /home/elite/Downloads/apply-oc-config.sh debug2b-nomat
   ```
   重启 → F7 → OpenCore → macOS Base System。
   - **如果这次能进恢复界面**：说明是固件 MAT=0 的 Booter 组合问题；直接继续 `diskutil eraseVolume APFS "macOS" disk0s5` → `/Volumes/SHARED/run_offline.sh` 安装。
   - **如果还是 panic**：拍下整屏（`keepsyms=1` + `PanicNoKextDump=false`，这次应该会有 `Kernel Extensions in backtrace` / `Backtrace (CPU 0)` 等行），重启回 Linux，再跑：
     ```bash
     sudo bash /home/elite/Downloads/collect-oc-logs.sh
     ```
     （脚本现在会额外拷贝 `/sys/firmware/efi/efivars/4d1fda02-*` 的 UEFI 变量日志。）
3. 若 debug2b 还 panic，再试 **debug3b-bare**（全部 kext 关、两个 SSDT 关、MAT=0、同样日志）：
   ```bash
   sudo bash /home/elite/Downloads/apply-oc-config.sh debug3b-bare
   ```
   - 若 bare 也 panic：基本排除 config/kext/SSDT → 指向 **BIOS（Above 4G/内存布局）**、**恢复镜像/BaseSystem** 或 **CPU/固件**；请务必告诉我 BIOS 里 **Above 4G Decoding** 是否存在/是否开启（当前 Linux 看到 GPU BAR 全在 4G 以下：`b3000000/16M`、`a0000000/256M`、`b0000000/32M`，且 `resource1_resize` 支持到 64GB）。这与 nullmoth/1401#237（i7-9750H + RTX 2060 笔记本，完全同 panic，BIOS 无 Above 4G 选项，issue 仍 open）高度相似。
   - 若 bare 能进恢复界面：再逐项加回（先 ACPI SSDT，再 Lilu/VirtualSMC）找出原因。

恢复原 config：`sudo bash /home/elite/Downloads/apply-oc-config.sh restore`；回 Linux：开机 F7 → EndeavourOS。

---

## 12:40 更新：debug2b 越过早期 panic；新问题 = PM981a 的 IONVMeController assert

- 屏幕（verbose）现在跑过了 PCI 配置阶段，卡在 **`IONVMeController.cpp` line 5006 / 5935 `assert failed`** —— 说明 **debug2b 的 MAT=0 Booter 组合已经解决了 `panic occurred prior to initialization`**（早期栈/内存问题），现在进入真正的 NVMe 驱动阶段。
- 对象是 **Samsung PM981a**（`nvme0n1`，477G，Linux 系统盘）：PM981/PM981a 是 macOS 已知不兼容盘；`IONVMeFamily` 初始化时 assert。
- 安装目标在 **SATA SSD `sda`**（sda3 恢复/sda4 SHARED/sda5 macOS），**macOS 安装阶段不需要 NVMe**。
- 新日志 `opencore-2026-12-29-043125.txt` 仍是空的（262144 全 0；`AppleDebug=false` 后 OpenCore 自己也没写 `OC:` 行；UEFI 变量 `/sys/firmware/efi/efivars/4d1fda02-*` 也没有）；所以这次继续以屏幕信息为准。无 `panic-*.txt`（assert 发生在早期/系统尚未保存）。

### 已准备（都经 ocvalidate 1.0.8 0 错）

- `config-debug4-nvmefix.plist`（**先试**）：debug2b（MAT=0 + 最小 Lilu/VirtualSMC + ps2rst=0）基础上加 **NVMeFix.kext 1.1.3**（Acidanthera，已放入 `EFI/OC/Kexts/`，放在 VirtualSMC 之后）。NVMeFix README 明确写有 **“Workaround for timeout panics on certain controllers (VMware, Samsung PM981)”**，支持到 macOS 26；需要 Lilu（已有）。
- `config-debug4b-nvmefix-nvme32.plist`：debug4 + boot-arg **`nvme=32`**（IONVMeFamily 调试位：Ignore initialisation errors；不是 `nvme-fix=1`）。
- `config-debug5-block-nvme.plist`：不加载 NVMeFix，改用 **`Kernel > Block`**：`Identifier = com.apple.iokit.IONVMeFamily`、`Strategy = Exclude`（安装目标在 SATA，没有 NVMe 也能装）；Linux 不受影响。
- `apply-oc-config.sh` 现在会把 `NVMeFix.kext` 同步进 ESP 的 `EFI/OC/Kexts/`；`config-debug5` 里虽然也放 NVMeFix 文件但配置没启用，不影响。
- 关于 `nvme-fix=1`：**没有这个 boot-arg**（不要加）；NVMeFix 相关的只有 `-nvmefdbg` / `-nvmefoff` / `-nvmefaspm`；IONVMeFamily 自身调试位是 `nvme=<bitfield>`（1/2/4/8/16/32/128/512，32=忽略初始化错误）。
- 当前 config 里 **Kernel > Patch / Block 都是空的**（没有 NVMe 补丁；NVMeFix 是 kext + Lilu 插件，不需要额外 Kernel Patch）。

### 操作

```bash
# 先试 NVMeFix（最标准）
sudo bash /home/elite/Downloads/apply-oc-config.sh debug4-nvmefix
# 重启 F7 → OpenCore → macOS Base System
#  - 能进恢复界面：直接继续
#      diskutil eraseVolume APFS "macOS" disk0s5
#      /Volumes/SHARED/run_offline.sh
#  - 还是同一个 IONVMeController assert：重启回 Linux 后
#      sudo bash /home/elite/Downloads/apply-oc-config.sh debug4b-nvmefix-nvme32   # 再加 nvme=32
#    仍不行：
#      sudo bash /home/elite/Downloads/apply-oc-config.sh debug5-block-nvme       # 直接屏蔽 IONVMeFamily
```

回原 config：`apply-oc-config.sh restore`；回 Linux：开机 F7 → EndeavourOS。装好 macOS 后如果要用 PM981a，再试 NVMeFix（或保持 Block，仅 macOS 看不到 NVMe）。

---

## 12:41 修复 apply 脚本的 FAT32 所有权报错

`debug4-nvmefix` 已经切换了 config，但脚本里 `cp -a NVMeFix.kext` 对 FAT32 ESP 尝试保留属主/权限，报
`cp: 无法保留 ... 的所有权: 不允许的操作` 并因 `set -e` 提前退出（NVMeFix 文件可能已拷入、可能不完整）。
已修：备份/拷 kext 改用 `cp -f` / `cp -r`（不保留属主），并在最后 `ls` 校验 `NVMeFix.kext` 的 `NVMeFix` 与 `Info.plist`。
**请重新执行一次（幂等，会再备份当前 config）：**
```bash
sudo bash /home/elite/Downloads/apply-oc-config.sh debug4-nvmefix
```
看到 `kext: NVMeFix.kext -> /boot/efi/EFI/OC/Kexts/NVMeFix.kext` 和两行 `ls`（`NVMeFix` ~51KB、`Info.plist` ~1.6KB）后再重启。

---

## 12:53 更新：NVMeFix 已解决 NVMe panic；现在停在 `[IGPU1] setPowerState`

- 12:45 重新应用 `debug4-nvmefix`（NVMeFix 1.1.3 已进 ESP），12:46 启动：**NVMe/IONVMeController panic 已解决**（说明 NVMeFix 的 PM981 workaround 生效）。
- 现在 verbose 最后停在：`[IGPU1] setPowerState::2937: inNewPowerState: 2`（用户/helper 描述为 PCIe 电源状态切换阶段卡死）。
- 12:46 的 `opencore-2026-12-29-044638.txt` 仍是 262144 全 0（无 OC 日志）；无 panic 文件；无新照片。**需要整屏最后 30–60 行照片**才能判断是不是真卡在这里、以及后面有没有别的行。
- **硬件事实（重要）**：本机 `lspci` 只有 `01:00.0 NVIDIA TU106M RTX 2060 Mobile`（+音频/USB/UCSI），**根本没有 Intel 核显 PCI 设备（00:02.0 不存在）**；DSDT 里的 `GFX0@00:02.0` 只是 BIOS 留下的空 ACPI 节点，没有对应 PCI function。**不要**按 helps 的建议去“屏蔽 RTX 2060 并给 i7-10750H 核显注入 ig-platform-id / 加 SSDT-PNLF”：
  - **屏蔽 RTX 2060 = 把唯一显卡藏掉**，NullMoth 驱动就永远起不来；NullMoth README 明确禁止 `nv_disable=1`/`-wegnoegpu`，并写明 “No DeviceProperties are needed for the NVIDIA card”。
  - 1401 的 `hardware_customizer.py` 只在 **多块 GPU** 时才关 GPU；单 NVIDIA 的机器不会加 `disable-gpu`。`acpi_guru.py` 只在“笔记本 + 最后一块 GPU 是 Integrated 核显”时才加 ALS/PNLF；本机最后一块 GPU 是 Discrete NVIDIA → **不需要 SSDT-PNLF/ALS**。
  - `[IGPU1]` 不一定是 Intel 核显：`setPowerState::2937:inNewPowerState: 2` 在别的日志里也出现在 `[AHCI][PRT]` 设备上（这是 PCI/AGDC 电源切换的通用日志）；需要照片确认它是不是真正卡住点。
- 建议先做：
  1. **BIOS**：Above 4G Decoding = Enabled、CSM = Disabled、Secure Boot = Disabled（仍没确认！NullMoth 明确要求 Above 4G ON；请告诉我 BIOS 里是否**存在**这个选项）。
  2. 拍下整屏 verbose 最后 30–60 行；等 2–3 分钟看是否只是慢（有些机器 PCI/GPU 上电会停 ~1 分钟）；Caps Lock/键盘是否还有反应。
  3. 若 Above 4G 已开、且照片确认就停在 IGPU1：再考虑 PCI 相关 boot-arg（如 `npci=0x2000`/`0x3000` 小步测试），以及确认是否用 debug5 的 Block NVMe 也相同；**不会**做屏蔽 RTX 2060 的 DeviceProperties。

### 补充：安全的小步测试变体（只改 PCI 相关 boot-arg，不屏蔽 RTX 2060）

已生成并 ocvalidate 校验：
- `config-debug6-npci2000.plist`：debug4-nvmefix + `npci=0x2000`
- `config-debug6b-npci3000.plist`：debug4-nvmefix + `npci=0x3000`

仅在以下情况再试（先给整屏照片/确认 BIOS Above 4G 状态）：
```bash
sudo bash /home/elite/Downloads/apply-oc-config.sh debug6-npci2000     # 无效再 debug6b-npci3000
```
另外若怀疑 NVMeFix 本身参与，可试 `debug5-block-nvme`（不加载 NVMeFix，直接 Block IONVMeFamily；NVMe 被忽略，安装目标在 SATA）。
**不要加**：`-wegnoegpu`、`nv_disable=1`、给 RTX 2060 的 `disable-gpu`、给不存在的 Intel 核显的 `AAPL,ig-platform-id`、SSDT-PNLF/ALS。

---

## 13:00 更新：BIOS 没有 Above 4G Decoding 选项

已确认：BIOS S07 1.0 菜单里**没有 Above 4G Decoding**（也没有 Re-Size BAR 的 BIOS 开关；Linux 下 RTX 2060 的 `resource1_resize` 支持到 64GB，但当前 BAR1=256M、根端口 00:01.0 只有 32-bit 窗口 `a0000000-b20fffff`，说明固件当前没给 Above 4G/64-bit 窗口）。

### 这对安装和驱动分别意味着什么（1401/NullMoth 文档原话）

- **安装 macOS 阶段**：1401 `guide.py` 明确说 “Most laptops don't show this setting. If yours doesn't, skip it.”；`diagnose.py` 也只在 PCI configuration 卡住时建议开；**没有 Above 4G 通常仍能完成安装**（我们已走到安装器/早期启动）。安装阶段保持 `ResizeAppleGpuBars=0`（小 BAR）即可，**不要**去开 ReBAR（诊断建议安装时 ReBAR Off）。
- **装好后的 NullMoth 驱动**：`guide.py` 对 NVIDIA 构建说 Above 4G/ReBAR 是 “Required by the NVIDIA driver: it maps the card's full memory above 4 GB”，并警告“With Above 4G or Resizable BAR off, macOS installs fine but, once the driver is in, the screen stays on the startup text”；`bootfix.py` 的现场统计又说 256MB 小窗口 + 无 ReBAR 时首次驱动启动可能慢（最多 ~2 分钟）然后能工作。RTX 2060 Mobile 6GB + 256MB BAR 属于后者可能性，需要实际装完试。
- 结论：**先想办法把系统装进 sda5，再面对驱动阶段**；如果装完后驱动不亮/卡 startup text，再考虑：
  1. BIOS 隐藏选项（本机有 `SaSetup`/`Setup` 等 AMI UEFI 变量，理论上可用 `setup_var`/改 Setup 变量打开隐藏的 Above 4G/Above 4GB MMIO，但需要先从固件 IFR 找到偏移，**风险高**，暂不碰）；
  2. 厂商更新 BIOS（S07 1.0 是 2020 年的；若有新版可能加 ReBAR/Above4G）；
  3. 接受小 BAR 慢启动（若实测可用）；
  4. 换机/换方案。

### 当前 `[IGPU1] setPowerState::2937: inNewPowerState: 2` 卡点（仍缺照片）

- 先按顺序试（都**不屏蔽 RTX 2060**、不加 PNLF/DeviceProperties）：
```bash
sudo bash /home/elite/Downloads/apply-oc-config.sh debug6-npci2000     # PCI 相关 boot-arg
# 不行：
sudo bash /home/elite/Downloads/apply-oc-config.sh debug6b-npci3000
# 再不行（排除 NVMeFix/IONVMeFamily 参与）：
sudo bash /home/elite/Downloads/apply-oc-config.sh debug5-block-nvme
```
- 每次重启后：等 **2–3 分钟**（上电/PCI 可能慢），看 Caps Lock 是否响应；**拍整屏最后 30–60 行**；回 Linux 后 `collect-oc-logs.sh`。
- 需要的补充信息：BIOS 里 **CSM / Secure Boot / Resizable BAR** 各是什么状态/有没有；以及最关键的**整屏 verbose 照片**（确认是否真停在 IGPU1，是否后面还有别的行）。

---

## 13:08：减少重启——只做一次“最可能”的尝试，或先停

用户反馈不想反复重启测试。调整方案：

- **1401 `guide.py` 明确写：没有 Above 4G 的板子，EFI 应带 `npci=` 作为 workaround**（“Lets the GPU map its full memory. Your EFI already carries the workaround if it's missing.”）；`diagnose.py` 对 PCI 卡住也建议 `npci=0x3000`。当前 config **没有 `npci=`**，这可能正是缺 Above 4G 的 workaround 缺失。
- 所以**只做一次尝试**就用 **`debug6b-npci3000`**（= MAT=0 + Lilu/VirtualSMC/NVMeFix + ps2rst=0 + **npci=0x3000**；其余不变、不屏蔽 RTX 2060/不加 PNLF/DeviceProperties）：
  ```bash
  sudo bash /home/elite/Downloads/apply-oc-config.sh debug6b-npci3000
  ```
  重启 → F7 → OpenCore → macOS Base System。
  - 能进恢复界面：直接 `diskutil eraseVolume APFS "macOS" disk0s5` → `/Volumes/SHARED/run_offline.sh`。
  - 仍卡住：**就停在这里**，不再反复重启；拍一张整屏照片留作以后分析（可选）。
- 不想再试也完全合理：Linux 正常、项目数据在 nvme；现有 macOS 14.8.10 VM（CLT/SSH 可用）可继续用于编译；OpenCore/分区保留不影响默认启动 Linux（开机 F7 才进 OpenCore）。需要回滚 OpenCore/默认项或清掉 macOS 分区时再说。
