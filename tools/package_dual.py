"""Stage one desktop folder with the single MHGUXX-Relink entry and both runtimes.

usage: python tools/package_dual.py --mhgu <MHGUXX-Relink build dir> --mhxx <MHXXRecomp build dir>
                                     [--out <folder>] [--platform windows|linux]

The MHGU runtime stays at the folder root (mhguxx-relink(.exe) is the single entry). The MHXXRecomp runtime goes
under MHXX/ (MHXX Recomp.exe / mhgurecomp and mhgugame.dll / .so). MHXXRecomp's own launcher and texture extractor
are not included; the shared entry starts the MHXX game directly. User data (data/, mods/, saves, settings, logs,
caches) is never copied.
"""
from pathlib import Path
import argparse
import shutil
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import dist as mhgudist  # noqa: E402  (tools/dist.py)

DATA_NOTE_MHGU = ("Put your own dump of Monster Hunter Generations Ultimate 1.4.0 here: the exefs and romfs folders\n"
                  "(data/exefs/main, data/romfs/...).\n")
DATA_NOTE_MHXX = ("Put your own dump of Monster Hunter XX Nintendo Switch Ver. 1.5.1 here: the exefs and romfs folders\n"
                  "(data/exefs/main, data/romfs/...).\n")


def detect_platform(mhgu: Path) -> str:
    if (mhgu / "mhguxx-relink.exe").is_file():
        return "windows"
    if (mhgu / "mhguxx-relink").is_file():
        return "linux"
    sys.exit(f"cannot tell the platform: {mhgu} has neither mhguxx-relink.exe nor mhguxx-relink")


def mhxx_files(build: Path, platform: str):
    if platform == "windows":
        programs = ["MHXX Recomp.exe", "mhgugame.dll"]
        extra = sorted(n for n in build.iterdir()
                       if n.is_file() and n.name.lower().endswith(".dll") and n.name not in programs)
    else:
        programs = ["mhgurecomp", "mhgugame.so"]
        extra = []
    out = []
    for name in programs:
        path = build / name
        if not path.is_file():
            sys.exit(f"missing MHXX runtime: {path}")
        out.append((name, path, True))
    for path in extra:
        out.append((path.name, path, False))
    pipelines = build / "pipelines.list"
    if pipelines.is_file():
        out.append(("pipelines.list", pipelines, False))
    licenses = build / "licenses"
    if licenses.is_dir():
        for path in sorted(licenses.rglob("*")):
            if path.is_file():
                out.append(("licenses/" + path.relative_to(licenses).as_posix(), path, False))
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mhgu", type=Path, required=True)
    parser.add_argument("--mhxx", type=Path, required=True)
    parser.add_argument("--out", type=Path, default=ROOT / "dist/MHGUXX-Relink-Dual")
    parser.add_argument("--platform", choices=["windows", "linux"])
    args = parser.parse_args()
    mhgu = args.mhgu.resolve()
    mhxx = args.mhxx.resolve()
    platform = args.platform or detect_platform(mhgu)
    out = args.out.resolve()

    entries = mhgudist.files(str(mhgu), platform)
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    for rel, path, _ in entries:
        target = out / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(path, target)
    for rel, path, _ in mhxx_files(mhxx, platform):
        target = out / "MHXX" / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(path, target)
    for name in ("LICENSE", "THIRD_PARTY_NOTICES"):
        source = ROOT / name
        if source.is_file():
            shutil.copy2(source, out / name)
    for name in ("LICENSE", "THIRD_PARTY_NOTICES"):
        source = ROOT / "mhxx" / name
        if source.is_file():
            shutil.copy2(source, out / "MHXX" / name)
    for folder in ("data", "mods", "cheats", "bonus"):
        (out / folder).mkdir(exist_ok=True)
    (out / "data").mkdir(exist_ok=True)
    (out / "data/putexefsromfsfoldershere.txt").write_text(DATA_NOTE_MHGU, encoding="utf-8")
    (out / "MHXX/data").mkdir(parents=True, exist_ok=True)
    (out / "MHXX/data/putexefsromfsfoldershere.txt").write_text(DATA_NOTE_MHXX, encoding="utf-8")
    (out / "README.txt").write_text(
        "MHGUXX-Relink\n\n"
        "Run mhguxx-relink (mhguxx-relink.exe on Windows) and choose MHGU or MHXX.\n"
        "MHGU uses the files in this folder; MHXX uses the MHXX/ folder.\n"
        "Each game keeps its own game files, mods, saves and settings.\n"
        "Put your own game files in data/ (MHGU) and MHXX/data/ (MHXX).\n",
        encoding="utf-8")
    print(f"staged {out}")


if __name__ == "__main__":
    main()
