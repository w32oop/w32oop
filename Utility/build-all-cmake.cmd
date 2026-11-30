@start cmd.exe /D /S /C "cd build\vs2026-x64 && devenv /build Release w32oop.slnx & timeout 3"
@start cmd.exe /D /S /C "cd build\vs2026-x86 && devenv /build Release w32oop.slnx & timeout 3"
