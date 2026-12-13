@echo off
rem build_x64.cmd - build the x64 game core (CvGameCore_Expansion2.dll) of this repository.
rem
rem   build_x64.cmd            release (default)
rem   build_x64.cmd release
rem   build_x64.cmd debug
rem   build_x64.cmd deps-debug create %SP64_DEPS_DBG% (the debug stubs, CvGameDatabase/CvLocalization and the
rem                            protobuf library) that Debug|x64 links; run it once per machine (dependencies live
rem                            in %TEMP% and are not part of the repository)
rem   build_x64.cmd clean      delete the build output folders (the repository's and the scratch ones)
rem
rem The compile itself is tools\x64-dll\build.py from the VP64 toolchain: clang-cl 19 + lld-link, the closed
rem libraries' stubs, MSVC /O2 for CvGame.cpp (the clang-cl -O2 int3) and the SP64 version resource. This script
rem names the paths the toolchain and the machine need, forwards the build's exit code and copies the artifacts
rem into BuildOutput\VS2022_<Configuration>x64 for the solution (build.py refuses a --out inside --src, so the build
rem itself runs in %TEMP% and only its outputs are copied here; BuildOutput/ is in .gitignore).
rem
rem Overrides (environment):
rem   SP64_TOOLCHAIN     the toolchain root that holds 64bit\tools\x64-dll\build.py  (default %TEMP%\vp64src1)
rem   SP64_STUBS         the stubs folder for the configuration                     (default %TEMP%\vp64build-rel|dbg\stubs)
rem   SP64_X64_TMP       the scratch build folder        (default %TEMP%\mpdll-x64-<configuration>-vs)
rem   SP64_DEPS_DBG      the debug dependency folder     (default %TEMP%\vp64build-dbg)
rem   SP64_PROTOBUF_LIB  libprotobuf-lite-x64.lib (x64, /MD)  (default %TEMP%\protobuf-obj\..., else the release stubs')
setlocal
cd /d "%~dp0"
set "REPO=%~dp0"
set "REPO=%REPO:~0,-1%"
set "CFG=%~1"
if /i "%CFG%"=="" set "CFG=release"
if /i "%CFG%"=="clean" goto :clean
if /i "%CFG%"=="deps-debug" goto :depsdebug
if /i "%CFG%"=="release" goto :paths
if /i "%CFG%"=="debug" goto :paths
echo build_x64.cmd: unknown configuration "%CFG%" ^(release, debug, deps-debug or clean^)
if not defined SP64_NO_PAUSE pause
exit /b 2

:paths
if "%SP64_TOOLCHAIN%"=="" if exist "%REPO%\sp64\tools\x64-dll\build.py" set "SP64_TOOLCHAIN=%REPO%\sp64"
if "%SP64_TOOLCHAIN%"=="" set "SP64_TOOLCHAIN=%TEMP%\vp64src1"
if /i "%CFG%"=="release" (
  if not defined SP64_STUBS if exist "%REPO%\BuildTemp\vp64build-rel\stubs" set "SP64_STUBS=%REPO%\BuildTemp\vp64build-rel\stubs"
  if not defined SP64_STUBS set "SP64_STUBS=%TEMP%\vp64build-rel\stubs"
  set "OUTDIR=%REPO%\BuildOutput\VS2022_Releasex64"
) else (
  if not defined SP64_STUBS set "SP64_STUBS=%TEMP%\vp64build-dbg\stubs"
  set "OUTDIR=%REPO%\BuildOutput\VS2022_Debugx64"
)
if "%SP64_X64_TMP%"=="" set "SP64_X64_TMP=%TEMP%\mpdll-x64-%CFG%-vs"
set "BUILD_PY=%SP64_TOOLCHAIN%\tools\x64-dll\build.py"
if not exist "%BUILD_PY%" (
  echo build_x64.cmd: no build.py at "%BUILD_PY%": set SP64_TOOLCHAIN to the sp64 toolchain root
  if not defined SP64_NO_PAUSE pause
  exit /b 2
)
if not exist "%SP64_STUBS%" (
  echo build_x64.cmd: no stubs at "%SP64_STUBS%": run build_sp64.cmd first to extract the deps, or set SP64_STUBS
  if not defined SP64_NO_PAUSE pause
  exit /b 2
)
set "PYTHONIOENCODING=utf-8"
echo build_x64: %CFG% -- scratch %SP64_X64_TMP% -- artifacts %OUTDIR%
python "%BUILD_PY%" --config %CFG% --out "%SP64_X64_TMP%" --stubs "%SP64_STUBS%" --src "%REPO%" --unlocked
if errorlevel 1 (
  echo build_x64: FAILED
  if not defined SP64_NO_PAUSE pause
  exit /b 1
)
if not exist "%SP64_X64_TMP%\CvGameCore_Expansion2.dll" (
  echo build_x64: FAILED: the build reported OK but wrote no CvGameCore_Expansion2.dll in "%SP64_X64_TMP%"
  if not defined SP64_NO_PAUSE pause
  exit /b 1
)
if not exist "%OUTDIR%" mkdir "%OUTDIR%"
copy /y "%SP64_X64_TMP%\CvGameCore_Expansion2.dll" "%OUTDIR%\" >nul
if exist "%SP64_X64_TMP%\CvGameCore_Expansion2.pdb" copy /y "%SP64_X64_TMP%\CvGameCore_Expansion2.pdb" "%OUTDIR%\" >nul
if exist "%SP64_X64_TMP%\build-summary.json" copy /y "%SP64_X64_TMP%\build-summary.json" "%OUTDIR%\" >nul
if exist "%SP64_X64_TMP%\link.log" copy /y "%SP64_X64_TMP%\link.log" "%OUTDIR%\" >nul
echo build_x64: OK: %OUTDIR%\CvGameCore_Expansion2.dll
if not defined SP64_NO_PAUSE pause
exit /b 0

:depsdebug
rem The debug DLL is compiled without VPDEBUG in its own sources, but the stubs are: FAutoVariableBase grows
rem members under VPDEBUG, so a debug DLL must link debug stubs (a mismatch is a silent layout difference).
if "%SP64_TOOLCHAIN%"=="" if exist "%REPO%\sp64\tools\x64-dll\build_stubs.py" set "SP64_TOOLCHAIN=%REPO%\sp64"
if "%SP64_TOOLCHAIN%"=="" set "SP64_TOOLCHAIN=%TEMP%\vp64src1"
if "%SP64_DEPS_DBG%"=="" set "SP64_DEPS_DBG=%TEMP%\vp64build-dbg"
set "STUBS=%SP64_DEPS_DBG%\stubs"
set "TDIR=%SP64_TOOLCHAIN%\tools\x64-dll"
if not exist "%TDIR%\closedlib-stubs\build_stubs.py" (
  echo build_x64.cmd: no toolchain at "%SP64_TOOLCHAIN%": set SP64_TOOLCHAIN
  if not defined SP64_NO_PAUSE pause
  exit /b 2
)
if not exist "%STUBS%" mkdir "%STUBS%"
set "PYTHONIOENCODING=utf-8"
echo build_x64: debug dependencies -^> %STUBS%
python "%TDIR%\closedlib-stubs\build_stubs.py" --out "%STUBS%" --config debug --src "%REPO%" --unlocked --exclude-groups CvGameDatabase,CvLocalization --offline
if errorlevel 1 (echo build_x64: FAILED: the debug stubs & goto :fail)
python "%TDIR%\cvgamedatabase\build_db.py" --out "%STUBS%" --arch x64 --config debug --src "%REPO%" --unlocked
if errorlevel 1 (echo build_x64: FAILED: the debug CvGameDatabase & goto :fail)
python "%TDIR%\cvlocalization\build_loc.py" --out "%STUBS%" --arch x64 --config debug --src "%REPO%" --unlocked --db-dir "%STUBS%"
if errorlevel 1 (echo build_x64: FAILED: the debug CvLocalization & goto :fail)
if "%SP64_PROTOBUF_LIB%"=="" set "SP64_PROTOBUF_LIB=%TEMP%\protobuf-obj\libprotobuf-lite-x64.lib"
if not exist "%SP64_PROTOBUF_LIB%" if exist "%TEMP%\vp64build-rel\stubs\libprotobuf-lite-x64.lib" set "SP64_PROTOBUF_LIB=%TEMP%\vp64build-rel\stubs\libprotobuf-lite-x64.lib"
if not exist "%SP64_PROTOBUF_LIB%" (
  echo build_x64.cmd: no libprotobuf-lite-x64.lib at "%SP64_PROTOBUF_LIB%": set SP64_PROTOBUF_LIB
  goto :fail
)
copy /y "%SP64_PROTOBUF_LIB%" "%STUBS%\libprotobuf-lite-x64.lib" >nul
echo build_x64: OK: debug dependencies in %STUBS%
if not defined SP64_NO_PAUSE pause
exit /b 0

:fail
echo build_x64: FAILED
if not defined SP64_NO_PAUSE pause
exit /b 1

:clean
if exist "%REPO%\BuildOutput\VS2022_Releasex64" rd /s /q "%REPO%\BuildOutput\VS2022_Releasex64"
if exist "%REPO%\BuildOutput\VS2022_Debugx64" rd /s /q "%REPO%\BuildOutput\VS2022_Debugx64"
if exist "%TEMP%\mpdll-x64-release-vs" rd /s /q "%TEMP%\mpdll-x64-release-vs"
if exist "%TEMP%\mpdll-x64-debug-vs" rd /s /q "%TEMP%\mpdll-x64-debug-vs"
echo build_x64: cleaned the build output folders
if not defined SP64_NO_PAUSE pause
exit /b 0
