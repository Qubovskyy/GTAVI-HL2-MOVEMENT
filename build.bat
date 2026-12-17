@echo off
rem Builds build\hl2_movement.dll (a VILoader mod) and runs the movement test.
rem Run from a "x64 Native Tools Command Prompt for VS" (or after vcvars64.bat).
setlocal
cd /d "%~dp0"
if not exist build mkdir build
cl /nologo /std:c++17 /O2 /W4 /EHsc /Isrc /Fobuild\ /Fe:build\source_movement_test.exe tests\source_movement_test.cpp || exit /b 1
build\source_movement_test.exe || exit /b 1
cl /nologo /std:c++17 /O2 /W4 /LD /EHsc /Iinclude /Isrc /Fobuild\ /Fe:build\hl2_movement.dll src\hl2_movement.cpp || exit /b 1
copy /y hl2_movement.ini build\ >nul
rem The loader-free DLL (VILoader and gta6 built in), when VILoader's source is beside this folder.
if exist ..\VILoader\viloader (
  pushd standalone && cargo build --release || exit /b 1
  popd
  if not exist build\standalone mkdir build\standalone
  copy /y standalone\target\release\hl2_movement_standalone.dll build\standalone\GTAVI-HL2-MOVEMENT.dll >nul
  copy /y hl2_movement.ini build\standalone\ >nul
)
