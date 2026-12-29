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
