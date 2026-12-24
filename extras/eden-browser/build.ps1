param([string]$Relink = 'H:\RelinkBuild\build1029')
$ErrorActionPreference = 'Stop'
$env:Path = "C:\msys64\ucrt64\bin;$env:Path"
Push-Location $PSScriptRoot
try {
    clang -O2 -Wall -Wextra "-I$Relink/runtime" -c browser.c pages.c directory.c fetch.c
    if ($LASTEXITCODE -ne 0) { throw "C compilation failed" }
    clang++ -O2 -Wall -Wextra "-I$Relink/runtime" -shared -static -s bridge.cpp browser.o pages.o directory.o fetch.o -lwinhttp -o runtime_mods/eden-browser/eden-browser.dll
    if ($LASTEXITCODE -ne 0) { throw "DLL build failed" }
} finally {
    Pop-Location
}
