@echo off
setlocal
set "APP=Ambar.exe"
set "LANG_FLAGS="
if /i "%2"=="en" (
  set "APP=Ambar-EN.exe"
  set "LANG_FLAGS=/DAMBAR_EN"
)
cd /d "%~dp0"
if not exist build mkdir build
if not defined VSCMD_VER (
  for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
)
if not defined VSCMD_VER call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
set "RFLAGS=--edition 2021 -C target-feature=+crt-static -C opt-level=3"
if /i not "%1"=="cpp" rustc src\world.rs %RFLAGS% --crate-type staticlib -C panic=abort -o build\world.lib || exit /b 1
if /i "%1"=="test" (
  rustc src\world.rs %RFLAGS% --test -o build\world_test.exe || exit /b 1
  build\world_test.exe || exit /b 1
)
rc /nologo /fo build\ambar.res src\ambar.rc || exit /b 1
cl /nologo %LANG_FLAGS% /std:c++20 /EHsc /utf-8 /permissive- /O2 /MT /W4 /wd4244 /wd4305 /wd4267 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /Fo:build\ /Fe:%APP% src\main.cpp build\ambar.res build\world.lib winmm.lib d3d11.lib d3dcompiler.lib dxgi.lib user32.lib gdi32.lib ole32.lib shell32.lib windowscodecs.lib advapi32.lib bcrypt.lib ntdll.lib userenv.lib ws2_32.lib synchronization.lib /link /SUBSYSTEM:WINDOWS /INCREMENTAL:NO || exit /b 1
echo Ready: %CD%\%APP%
