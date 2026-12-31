"""build.py — Build CustomGatheringHub DLL, static library, tests, and example."""
import pathlib
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent
BUILD = ROOT / "build"
INC = ROOT / "include"
RELINK_RT = ROOT.parent.parent / "runtime"
LLVM_BIN = ROOT.parent.parent.parent.parent / "tools" / "llvm-mingw-20261202-ucrt-x86_64" / "bin"


def find_tool(name: str, exe: str) -> pathlib.Path:
    found = shutil.which(name)
    if found:
        return pathlib.Path(found)
    candidate = LLVM_BIN / exe
    if candidate.exists():
        return candidate
    return pathlib.Path(name)


CLANGXX = find_tool("clang++", "clang++.exe")
AR = find_tool("llvm-ar", "llvm-ar.exe")
OBJDUMP = find_tool("llvm-objdump", "llvm-objdump.exe")

CORE_SOURCES = [
    ROOT / "src" / "Core" / "Types.cpp",
    ROOT / "src" / "Core" / "ConfigLoader.cpp",
    ROOT / "src" / "Core" / "RelinkIntegration.cpp",
    ROOT / "src" / "Core" / "CApi.cpp",
    ROOT / "src" / "Events" / "EventSystem.cpp",
    ROOT / "src" / "Hub" / "Hub.cpp",
    ROOT / "src" / "Hub" / "HubRegistry.cpp",
    ROOT / "src" / "Hub" / "HubManager.cpp",
    ROOT / "src" / "Scene" / "SceneManager.cpp",
    ROOT / "src" / "Object" / "ObjectManager.cpp",
]


def run(cmd):
    print("+", " ".join(str(x) for x in cmd), flush=True)
    p = subprocess.run([str(x) for x in cmd], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    out = p.stdout.decode("utf-8", errors="replace")
    if out.strip():
        print(out.strip())
    if p.returncode != 0:
        raise SystemExit(p.returncode)
    return out


def main():
    BUILD.mkdir(parents=True, exist_ok=True)
    common = ["-std=c++17", "-O2", "-Wall", "-Wextra", f"-I{INC}", f"-I{RELINK_RT}"]

    # 1. Build Runtime Mod DLL
    dll = BUILD / "custom_gathering_hub.dll"
    run([CLANGXX, "-shared", "-DCGH_BUILD_DLL", *common, "-o", dll, *CORE_SOURCES, "-static-libgcc", "-static-libstdc++"])

    # 2. Build static library for direct C++ linking
    obj_dir = BUILD / "obj"
    obj_dir.mkdir(parents=True, exist_ok=True)
    objs = []
    for src in CORE_SOURCES:
        obj = obj_dir / (src.stem + ".o")
        run([CLANGXX, "-c", "-DCGH_STATIC", *common, "-o", obj, src])
        objs.append(obj)
    lib = BUILD / "libcustom_gathering_hub.a"
    run([AR, "rcs", lib, *objs])

    # 3. Verify required DLL exports
    exports_out = run([OBJDUMP, "-p", dll])
    required = ["rmod_init", "rmod_shutdown", "rmod_last_error", "rmod_abi_min", "rmod_abi_max", "cgh_get_api_v1"]
    missing = [sym for sym in required if sym not in exports_out]
    if missing:
        print("ERROR: Missing required DLL exports:", missing)
        raise SystemExit(1)
    print("Verified DLL exports:", ", ".join(required))

    # 4. Build & run unit/integration/DLL compatibility tests
    test_exe = BUILD / "test_custom_gathering_hub.exe"
    run([CLANGXX, "-DCGH_STATIC", *common,
         "-o", test_exe, ROOT / "tests" / "test_main.cpp", lib, "-static-libgcc", "-static-libstdc++"])
    run([test_exe, str(dll)])

    # 5. Build & run example mod
    ex_exe = BUILD / "example_basic_hub_mod.exe"
    run([CLANGXX, "-DCGH_STATIC", *common,
         "-o", ex_exe, ROOT / "examples" / "basic_hub_mod" / "main.cpp", lib, "-static-libgcc", "-static-libstdc++"])
    run([ex_exe, str(ROOT / "examples" / "basic_hub_mod" / "hub_config.json")])

    print("\nALL BUILD & TEST STEPS PASSED.")


if __name__ == "__main__":
    main()
