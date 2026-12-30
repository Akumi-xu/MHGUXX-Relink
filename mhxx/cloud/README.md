# MHXX cloud saves

The desktop cloud-save library and panel are ported from MHGUXX-Relink. The Rust crate keeps the same WebDAV client,
ZIP packing and C API, and adds the **MHXX Switch** save format (`MHXXS`: 4,726,188 bytes, the 3DS save with the
Switch's 36-byte header) alongside the existing MHGU Switch and 3DS MHXX support.

Build it with:

```bash
make cloud
# -> build/mhxx_cloud.dll (Windows) or build/libmhxx_cloud.so (Linux)
make test-cloud
```

Then open **F1 → App → Cloud saves** (PC). The panel can test the JianguoYun connection, list `/MH存档/MHXXS`,
upload the live `save_0/system` and download a selected archive. The cloud library is loaded at run time; if it is
missing the panel says to run `make cloud`.

The panel's labels are English. The cloud library's error messages are Chinese; the overlay merges a Chinese system
font when one is available (Windows: Microsoft YaHei/SimSun; Linux: Noto Sans CJK).
