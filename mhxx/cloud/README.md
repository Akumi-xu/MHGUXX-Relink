# MHXX cloud saves

The desktop cloud-save library is ported from MHGUXX-Relink's `cloud/pc` crate. It keeps the same WebDAV client,
ZIP packing and C API, and adds the **MHXX Switch** save format (`MHXXS`: 4,726,188 bytes, the 3DS save with the
Switch's 36-byte header) alongside the existing MHGU Switch and 3DS MHXX support.

Build it with:

```bash
make cloud
# -> build/mhxx_cloud.dll (Windows) or build/libmhxx_cloud.so (Linux)
make test-cloud
```

The settings-panel UI and the integration into the F1 menu are the next step; the library already exposes
`cloud_list`, `cloud_test`, `cloud_upload`, `cloud_download` and `cloud_snapshot` with the folder `MHXXS`.
