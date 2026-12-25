@echo off
rem build.cmd - build effect_preview.exe (the effect spec previewer) with clang-cl inside the VS2022 vcvars64
rem environment. Reads only 64bit\server\src\extras\srv_effect_json.cpp / srv_effect_registry.cpp, so it builds
rem without the game, the server or the proxy.
setlocal
cd /d "%~dp0"

set "LLVM_BIN=D:\Tools\LLVM\bin"
if not exist "%LLVM_BIN%\clang-cl.exe" set "LLVM_BIN=C:\Program Files\LLVM\bin"
if not exist "%LLVM_BIN%\clang-cl.exe" for %%i in (clang-cl.exe) do set "LLVM_BIN=%%~dp$PATH:i"
if not exist "%LLVM_BIN%\clang-cl.exe" (
    echo [effect-preview] clang-cl.exe not found: install LLVM 19.1.7 or set VP64_LLVM_BIN
    if not defined VP64_NO_PAUSE pause
    exit /b 1
)
if defined VP64_LLVM_BIN set "LLVM_BIN=%VP64_LLVM_BIN%"

set "VCVARS="
if defined VP64_VCVARS64 set "VCVARS=%VP64_VCVARS64%"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS (
    echo [effect-preview] vcvars64.bat not found: install VS2022 with the C++ workload or set VP64_VCVARS64
    if not defined VP64_NO_PAUSE pause
    exit /b 1
)

call "%VCVARS%" >nul
if errorlevel 1 (
    echo [effect-preview] vcvars64.bat failed
    if not defined VP64_NO_PAUSE pause
    exit /b 1
)

set "EXTRAS=%~dp0..\..\64bit\server\src\extras"
"%LLVM_BIN%\clang-cl.exe" /nologo /O2 /std:c++14 /MD /W3 /WX- /D_CRT_SECURE_NO_WARNINGS ^
    "%~dp0effect_preview.cpp" "%EXTRAS%\srv_effect_json.cpp" "%EXTRAS%\srv_effect_registry.cpp" ^
    /I"%EXTRAS%" /Fe:"%~dp0effect_preview.exe" ^
    d3d11.lib dxgi.lib d3dcompiler.lib user32.lib gdi32.lib
if errorlevel 1 (
    echo [effect-preview] build FAILED
    if not defined VP64_NO_PAUSE pause
    exit /b 1
)
echo [effect-preview] OK: %~dp0effect_preview.exe
if not defined VP64_NO_PAUSE pause
exit /b 0
