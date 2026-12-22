"""Check the unified cloud-save naming contract and XTH/unprefixed compatibility without a device or network.

Every MHGUXX-Relink version uploads as Relink_<folder>_<time>.zip; the readers list every .zip in the shared cloud
folder, so XTH's OHOS_*/Android_*/PC_* archives and unprefixed legacy names stay visible and restorable.
"""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def check(ok, what):
    if not ok:
        sys.exit("cloud naming: " + what)


def main():
    # Android: one helper for the cloud upload name; the manual backup's local snapshot keeps its local name, but the
    # uploaded copy and the auto-save prompt use Relink_; local archive listing accepts any .zip name.
    names = read("android/java/io/github/morerokk/mhguxxrelink/CloudNames.java")
    check('PREFIX = "Relink"' in names and 'UPLOAD_PREFIX = PREFIX + "_"' in names, "Android CloudNames prefix")
    check("upload(String folder)" in names and "isArchive(String name)" in names, "Android CloudNames API")
    core = read("android/java/io/github/morerokk/mhguxxrelink/CloudCore.java")
    check('CloudNames.upload(folder)' in core and "CloudNames.upload(FOLDER_MHGU)" in core, "Android upload names")
    check('"Android_" +' not in core, "Android_ upload prefix must be gone")
    activity = read("android/java/io/github/morerokk/mhguxxrelink/CloudActivity.java")
    check('CloudNames.upload("MHGU")' in activity, "Android manual backup upload name")
    check("CloudNames.isArchive(f.getName())" in activity, "Android local archive listing")
    check('"Android_" +' not in activity, "Android_ upload prefix in CloudActivity")
    webdav = read("android/java/io/github/mhsave/WebDavClient.java")
    check('endsWith(".zip")' in webdav and "startsWith" not in webdav, "Android cloud list must accept every .zip")

    # OHOS: snapshotName is the only upload name used by the page and the save-complete prompt; the list accepts any
    # .zip name (no platform-prefix filter).
    ohos_archive = read("ohos/mhgu-hap/entry/src/main/ets/common/CloudArchive.ets")
    check("return 'Relink_' + CLOUD_FOLDER_MHGU + '_' + Date.now() + '.zip';" in ohos_archive, "OHOS snapshotName")
    check("'OHOS_' +" not in ohos_archive, "OHOS_ upload prefix must be gone")
    ohos_cloud = read("ohos/mhgu-hap/entry/src/main/ets/pages/Cloud.ets")
    ohos_index = read("ohos/mhgu-hap/entry/src/main/ets/pages/Index.ets")
    check("snapshotName()" in ohos_cloud and "snapshotName()" in ohos_index, "OHOS upload callers")
    check("endsWith('.zip')" in ohos_cloud and "startsWith" not in ohos_cloud, "OHOS list must accept every .zip")
    ohos_dav = read("ohos/mhgu-hap/entry/src/main/ets/common/WebDav.ets")
    check("startsWith" not in ohos_dav, "OHOS WebDAV list must not filter names by prefix")

    # Windows + Linux panel: uploads and local archives use Relink_MHGU_<stamp>.zip; the cloud crate lists all .zip
    # files. (Rust tests in dav.rs/xml.rs cover Relink_, OHOS_, Android_, PC_, MHGU_ and unprefixed names.)
    panel = read("runtime/cloud_panel.cpp")
    check('std::string title = "Relink_MHGU_"+tag+".zip";' in panel, "PC/Linux upload name")
    check('"Android_" +' not in panel and '"OHOS_" +' not in panel, "PC/Linux upload prefixes")
    rust = read("cloud/pc/src/dav.rs") + read("cloud/pc/src/xml.rs")
    for name in ["Relink_MHGU_", "OHOS_MHGU_", "Android_MHGU_", "PC_MHGU_", "MHGU_", "system.zip"]:
        check(name in rust, f"Rust naming coverage: {name}")
    check('eq_ignore_ascii_case(b".zip")' in rust, "PC list must filter to .zip only (case-insensitive)")
    guide = read("cloud/README.md")
    for text in ["Relink_<folder>_<timestamp>.zip", "OHOS_MHGU_", "Android_MHGU_", "PC_MHGU_", "无前缀", "libmhgu_cloud.so"]:
        check(text in guide, f"cloud/README.md must document: {text}")
    for path in ("README.md", "README.en.md"):
        readme = read(path)
        check("Linux" in readme and "libmhgu_cloud.so" in readme, f"{path}: Linux cloud support")
        check("Relink_" in readme and "OHOS_" in readme and "Android_" in readme and "PC_" in readme,
              f"{path}: unified Relink_ prefix and XTH compatibility")
    print("PASS: cloud naming (Relink_ unified uploads; XTH and unprefixed .zip names accepted everywhere)")


if __name__ == "__main__":
    main()
