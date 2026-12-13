@echo off
rem build_sp64.cmd - one command for the 64-bit SP toolchain:
rem   1) the closed-library stubs (first run only; rebuilt from deps/ into BuildTemp\vp64build-rel)
rem   2) server.exe (64-bit host, x64 DLL in-process)
rem   3) the 32-bit proxy (CvGameCore_Expansion2.dll)
rem   4) shell_composite.dll
rem   5) the 64-bit game core (build_x64.cmd)
rem
rem Requires: VS2022 with MSVC and CMake/Ninja, Windows SDK 6.0A (mt.exe),
rem           LLVM clang-cl 19, Python 3.12, and the Steam game (DX11) for release/pack.
rem Everything it reads is in this checkout: sp64\, exe-tables\, deps\.
setlocal
cd /d "%~dp0"
chcp 65001 >nul 2>&1
set "PYTHONIOENCODING=utf-8"
set "REPO=%~dp0"
set "C5_EXE_TABLES=%REPO%exe-tables"
set "DEPS=%REPO%BuildTemp\vp64build-rel"
set "DEPS_TGZ=%REPO%deps\vp64build-rel.tar.gz"
rem 2026-12-04: proxy/server built from this repo's own source crashed while loading mods;
rem sp64/interfaces (headers only, .cpp implementations stripped) is used as the model source.
set "DLLSRC=%REPO%sp64\interfaces"
set "SRV=%REPO%BuildTemp\vp64server"
set "PRX=%REPO%BuildTemp\vp64proxy"
set "SHELL=%REPO%BuildTemp\vp64shell"
set "JOBS=%NUMBER_OF_PROCESSORS%"

rem ---- toolchain paths (change these two on a machine that differs) ----
rem ---- toolchain paths: SP64_LLVM_BIN / SP64_VS_CMAKE override; the two common folders are tried ----
if defined SP64_LLVM_BIN set "LLVM_BIN=%SP64_LLVM_BIN%"
if not defined LLVM_BIN for %%i in (clang-cl.exe) do set "LLVM_BIN=%%~dp$PATH:i"
if not defined LLVM_BIN (echo [build_sp64] FAILED: clang-cl.exe not found: set SP64_LLVM_BIN to the LLVM bin folder, or put it on PATH & goto :fail)
if exist "%LLVM_BIN%\clang-cl.exe" set "PATH=%LLVM_BIN%;%PATH%"
set "VS_CMAKE="
if defined SP64_VS_CMAKE set "VS_CMAKE=%SP64_VS_CMAKE%"
if not defined VS_CMAKE if exist "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" (
  set "VS_ROOT=C:\Program Files\Microsoft Visual Studio\2022\Community"
  set "VS_CMAKE=C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
)
if not defined VS_CMAKE if exist "C:\Program Files\Microsoft Visual Studio\2022\Professional\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" (
  set "VS_ROOT=C:\Program Files\Microsoft Visual Studio\2022\Professional"
  set "VS_CMAKE=C:\Program Files\Microsoft Visual Studio\2022\Professional\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
)
if not defined VS_CMAKE if exist "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" (
  set "VS_ROOT=C:\Program Files\Microsoft Visual Studio\2022\Enterprise"
  set "VS_CMAKE=C:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
)
if defined VS_CMAKE if exist "%VS_CMAKE%\cmake.exe" set "PATH=%VS_CMAKE%;%PATH%"
if defined LLVM_BIN if exist "%LLVM_BIN%\clang-cl.exe" set "SP64_LLVM_BIN=%LLVM_BIN%"
if defined LLVM_BIN if exist "%LLVM_BIN%\clang-cl.exe" set "VP_LLVM_BIN=%LLVM_BIN%"
if defined VS_ROOT if exist "%VS_ROOT%\VC\Auxiliary\Build\vcvars64.bat" set "SP64_VCVARS64=%VS_ROOT%\VC\Auxiliary\Build\vcvars64.bat"
if defined VS_ROOT set "SP64_VS_ROOT=%VS_ROOT%"

python --version >nul 2>&1
if errorlevel 1 goto :no_python
where tar >nul 2>&1
python -c "import sys; sys.exit(1 if any(ord(c) > 127 for c in sys.argv[1]) else 0)" "%REPO%" >nul 2>&1
if errorlevel 1 goto :non_ascii
if errorlevel 1 goto :no_tar
echo [build_sp64] LLVM: %LLVM_BIN%
for %%t in (clang-cl.exe lld-link.exe llvm-mt.exe llvm-lib.exe llvm-readobj.exe llvm-nm.exe) do if not exist "%LLVM_BIN%\%%t" echo [build_sp64] WARNING: %LLVM_BIN%\%%t is missing: install the full LLVM 19.1.7
echo [build_sp64] repo: %REPO%
echo [build_sp64] exe tables: %C5_EXE_TABLES%

if not exist "%C5_EXE_TABLES%\26577625\table.json" goto :no_tables
if exist "%DEPS%\stubs" goto :deps_ready
if exist "%DEPS_TGZ%" goto :untar_deps
if defined SP64_DEPS goto :use_env_deps
echo [build_sp64] deps missing: put vp64build-rel.tar.gz into deps\, or set SP64_DEPS to an unzipped vp64build-rel
goto :fail

:untar_deps
echo [build_sp64] deps: extracting %DEPS_TGZ% ...
if exist "%DEPS%" rmdir /s /q "%DEPS%"
if not exist "%REPO%BuildTemp" mkdir "%REPO%BuildTemp"
tar -xzf "%DEPS_TGZ%" -C "%REPO%BuildTemp"
if errorlevel 1 goto :fail
goto :deps_ready

:use_env_deps
set "DEPS=%SP64_DEPS%"
:deps_ready

:deps_ready
rem A CMake cache from an earlier configure keeps the old CMAKE_MT/CMAKE_* values (a partial LLVM): start fresh.
if exist "%SRV%\render\CMakeCache.txt" rmdir /s /q "%SRV%\render" >nul 2>&1
if exist "%SHELL%\render\CMakeCache.txt" rmdir /s /q "%SHELL%\render" >nul 2>&1
echo [build_sp64] server.exe...
python sp64\server\build_server.py --src "%DLLSRC%" --out "%SRV%" --config release --offline --unlocked --deps "%DEPS%" --no-proxy --zlib-tarball "%REPO%deps\zlib-1.2.3.tar.gz"
if errorlevel 1 goto :fail

rem The 32-bit proxy uses the vendored VC9/SDK 6.0A headers under third_party\vc9-runtime (no VS2008 install).
echo [build_sp64] 32-bit proxy...
python sp64\proxy\build_proxy.py --src "%DLLSRC%" --gen "%SRV%\gen" --out "%PRX%" --config release --unlocked --jobs %JOBS% --no-purity-test
if errorlevel 1 goto :fail

echo [build_sp64] shell_composite...
set "C5_SHELL_BUILD=%SHELL%"
pushd sp64\shell
call build.cmd
if errorlevel 1 goto :fail_shell
popd

echo [build_sp64] 64-bit game core...
set "SP64_TOOLCHAIN=%REPO%sp64"
set "SP64_STUBS=%DEPS%\stubs"
call build_x64.cmd release
if errorlevel 1 goto :fail

echo.
echo [build_sp64] plugin kit...
set "KIT=%REPO%BuildTemp\vp64-kit"
if exist "%KIT%" rmdir /s /q "%KIT%"
mkdir "%KIT%\SP64"
copy /y "%PRX%\bin\CvGameCore_Expansion2.dll" "%KIT%\" >nul
copy /y "%PRX%\bin\sp64helper.exe" "%KIT%\" >nul
copy /y "%PRX%\bin\CvGameCore_Expansion2.pdb" "%KIT%\" >nul
copy /y "%SHELL%\bin\shell_composite.dll" "%KIT%\" >nul
copy /y "%SHELL%\bin\shell_composite.ini" "%KIT%\" >nul
copy /y "%REPO%sp64\sp64proxy.ini" "%KIT%\" >nul
if exist "%REPO%(1) CIV5MPDLL\DLL\sp64proxy.ini" copy /y "%REPO%(1) CIV5MPDLL\DLL\sp64proxy.ini" "%KIT%\" >nul
copy /y "%SRV%\bin\server.exe" "%KIT%\SP64\" >nul
copy /y "%SRV%\bin\CvGameDatabase_x64.dll" "%KIT%\SP64\" >nul
copy /y "%SRV%\bin\CvLocalization_x64.dll" "%KIT%\SP64\" >nul
copy /y "%SRV%\bin\lua51_x64.dll" "%KIT%\SP64\" >nul
copy /y "%REPO%BuildOutput\VS2022_Releasex64\CvGameCore_Expansion2.dll" "%KIT%\SP64\CvGameCore_Expansion2_x64.dll" >nul
python sp64\proxy\tools\derive_purity.py --src "%REPO:~0,-1%" --dll "%KIT%\SP64\CvGameCore_Expansion2_x64.dll" --out "%KIT%\SP64"
if errorlevel 1 goto :fail
if exist "%KIT%\SP64\report.tsv" del "%KIT%\SP64\report.tsv"
python sp64\proxy\tools\shell_manifest.py write --proxy "%KIT%\CvGameCore_Expansion2.dll" --composite "%KIT%\shell_composite.dll" --out "%KIT%\shell_composite.sha256"
if errorlevel 1 goto :fail

echo [build_sp64] done. Artifacts:
echo   x64 game core : BuildOutput\VS2022_Releasex64\CvGameCore_Expansion2.dll
echo   server        : %SRV%\bin
echo   proxy         : %PRX%\bin
echo   shell         : %SHELL%\bin
echo   plugin kit    : %KIT%
if not defined SP64_NO_PAUSE pause
exit /b 0

:fail_shell
popd
goto :fail

:no_tables
echo [build_sp64] FAILED: exe-tables\26577625\table.json is missing; this clone predates the vendored tables or is incomplete (run: git pull)
exit /b 1

:non_ascii
echo [build_sp64] FAILED: the checkout path contains non-ASCII characters:
echo   %REPO%
echo   CMake crashes with a non-ASCII working folder. Move this clone to an ASCII path
echo   (for example D:\Git\CIV5\CIV5MPDLL) and run build_sp64.cmd again.
if not defined SP64_NO_PAUSE pause
exit /b 1

:no_python
echo [build_sp64] FAILED: python is not on PATH (install Python 3.11+ and tick "Add to PATH")
if not defined SP64_NO_PAUSE pause
exit /b 1

:no_tar
echo [build_sp64] FAILED: tar is not on PATH (Windows 10/11 ships it in System32)
if not defined SP64_NO_PAUSE pause
exit /b 1

:fail
echo [build_sp64] FAILED
if not defined SP64_NO_PAUSE pause
exit /b 1
