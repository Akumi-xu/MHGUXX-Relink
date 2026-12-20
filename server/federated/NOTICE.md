# License and attribution

The Go, Python and Rust federation implementations, their tests, examples and documentation in `server/federated/`
were written by MEKCCK / MHRelink and are distributed under the repository's Mulan Permissive Software License,
Version 2 ([`../../LICENSE`](../../LICENSE)), Copyright (c) 2026 MEKCCK.

They are based on the original hub server in [`../original/`](../original/), Copyright (c) 2026 Rokk, which was
published under the MIT License. That attribution, and the original MIT notice, are retained in
[`../../THIRD_PARTY_NOTICES`](../../THIRD_PARTY_NOTICES) (`MIT License`, reproduced there).

Third-party dependencies keep their own licenses: Go module dependencies (`go.mod` / `go.sum`), Python's
`cryptography` (`requirements.txt` / `pyproject.toml`), and the Rust crates (`Cargo.toml` / `Cargo.lock`).

## 中文说明

`server/federated/` 下的 Go、Python、Rust 三套联邦实现，连同测试、示例与文档，由 MEKCCK / MHRelink 编写，
按本仓库的木兰宽松许可证第 2 版（[`../../LICENSE`](../../LICENSE)）分发，版权归 MEKCCK 所有
（Copyright (c) 2026 MEKCCK）。

它们基于 [`../original/`](../original/) 的原版 Go hub 服务端（Copyright (c) 2026 Rokk，原以 MIT 许可证发布）。
该署名与原始 MIT 许可声明保留在 [`../../THIRD_PARTY_NOTICES`](../../THIRD_PARTY_NOTICES) 中（其中转载了
`MIT License`）。

第三方依赖各自保留其许可证：Go 模块依赖（`go.mod` / `go.sum`）、Python 的 `cryptography`
（`requirements.txt` / `pyproject.toml`）以及 Rust crates（`Cargo.toml` / `Cargo.lock`）。

## Acknowledgements / 致谢

The MHXX wire protocol used here (lobby protocol 2 with a 16-byte port id, link
protocol 0x5802, the old HUBS answer) was checked against
[SDK1175/MHXXRecomp](https://github.com/SDK1175/MHXXRecomp), an MIT-licensed
fork of MHGUXX-Relink; the MH Rise one (lobby protocol 1, link protocol 0x5201 /
0x5202, the old HUBS answer) against
[MHRelink/MHRise-Relink](https://github.com/MHRelink/MHRise-Relink) (GPL-3.0);
and the MH3U/MH4U one (link protocols 0x3401/0x3402 and 0x3501/0x3502 per region,
the old HUBS answer) against
[MHRelink/MH3G-Relink](https://github.com/MHRelink/MH3G-Relink) and
[MHRelink/MH4G-Relink](https://github.com/MHRelink/MH4G-Relink) (GPL-3.0).
No source code from these projects is included in this directory; the Go, Python
and Rust implementations here were written from the wire protocol. If any
runtime is merged later, its license notice must be kept with it.

这里用到的 MHXX 线协议（大厅协议 2、16 字节 port id、链接协议 0x5802、旧 HUBS 应答）是
对照 [SDK1175/MHXXRecomp](https://github.com/SDK1175/MHXXRecomp)（MHGUXX-Relink 的 MIT 分支）
核对的；MH Rise 的线协议（大厅协议 1、链接协议 0x5201 / 0x5202、旧 HUBS 应答）对照
[MHRelink/MHRise-Relink](https://github.com/MHRelink/MHRise-Relink)（GPL-3.0）核对；
MH3U / MH4U 的（按区域 0x3401/0x3402 与 0x3501/0x3502、旧 HUBS 应答）对照
[MHRelink/MH3G-Relink](https://github.com/MHRelink/MH3G-Relink) 与
[MHRelink/MH4G-Relink](https://github.com/MHRelink/MH4G-Relink)（GPL-3.0）核对。
本目录没有包含这些项目的源码，三套实现是照协议独立编写的；如果以后合并任一运行时，
必须保留其许可证声明。
