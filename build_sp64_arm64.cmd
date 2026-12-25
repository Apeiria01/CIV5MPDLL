@echo off
rem build_sp64_arm64.cmd - the 64-bit side of SP64 as native ARM64 (Windows on ARM): server.exe, the game core
rem (CvGameCore_Expansion2_x64.dll) and its CvGameDatabase/CvLocalization/lua51 DLLs. The x86 game runs emulated
rem either way; with this kit the server and the game core no longer do. The 32-bit proxy and shell_composite are the
rem x86 ones of build_sp64.cmd (unchanged). The file names keep "_x64": the proxy loads them by those names.
rem
rem   build_sp64_arm64.cmd      -> BuildTemp\a64\kit\SP64\  (drop-in for the MODS DLL\SP64 folder)
rem
rem Needs, beyond build_sp64.cmd's toolchain: the VS 2022 ARM64 build tools (MSVC Hostarm64\arm64, vcvarsarm64.bat) and
rem the protobuf 2.5.0 release tarball (no ARM64 libprotobuf-lite exists prebuilt): SP64_PROTOBUF_TARBALL, else
rem deps\protobuf-2.5.0.tar.gz, from
rem https://github.com/protocolbuffers/protobuf/releases/download/v2.5.0/protobuf-2.5.0.tar.gz (SHA-256 checked).
rem Every step's output stays under BuildTemp\a64 and %TEMP%\mpdll-arm64-release: the x64 build is not touched.
setlocal
cd /d "%~dp0"
chcp 65001 >nul 2>&1
set "PYTHONIOENCODING=utf-8"
set "SP64_ARCH=arm64"
set "REPO=%~dp0"
set "C5_EXE_TABLES=%REPO%exe-tables"
set "DLLSRC=%REPO%sp64\interfaces"
set "A64=%REPO%BuildTemp\a64"
set "DEPS=%A64%\deps"
set "STUBS=%DEPS%\stubs"
set "SRV=%A64%\server"
set "CORE_TMP=%TEMP%\mpdll-arm64-release"
set "KIT=%A64%\kit"
set "TDIR=%REPO%sp64\tools\x64-dll"
if not defined SP64_PROTOBUF_TARBALL set "SP64_PROTOBUF_TARBALL=%REPO%deps\protobuf-2.5.0.tar.gz"
if defined SP64_LLVM_BIN (set "LLVM_BIN=%SP64_LLVM_BIN%") else set "LLVM_BIN=C:\Program Files\LLVM\bin"
if not exist "%LLVM_BIN%\clang-cl.exe" (echo [arm64] FAILED: no clang-cl.exe in %LLVM_BIN% & goto :fail)
set "PATH=%LLVM_BIN%;%PATH%"
set "SP64_LLVM_BIN=%LLVM_BIN%"
set "VP_LLVM_BIN=%LLVM_BIN%"
set "VS_ROOT=C:\Program Files\Microsoft Visual Studio\2022\Community"
set "PATH=%VS_ROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%PATH%"
if not exist "%VS_ROOT%\VC\Auxiliary\Build\vcvarsarm64.bat" (echo [arm64] FAILED: no vcvarsarm64.bat: install the VS 2022 ARM64 build tools & goto :fail)
if not exist "%SP64_PROTOBUF_TARBALL%" (echo [arm64] FAILED: no protobuf tarball at %SP64_PROTOBUF_TARBALL% & goto :fail)
if not exist "%DEPS%" mkdir "%DEPS%"
if not exist "%STUBS%" mkdir "%STUBS%"

echo [arm64] 1/6 libprotobuf-lite...
python "%TDIR%\protobuf\build_pb_lite.py" --tarball "%SP64_PROTOBUF_TARBALL%" --out "%STUBS%" --work "%A64%\pb"
if errorlevel 1 goto :fail
echo [arm64] 2/6 closed-library stubs and lua51_x64.dll...
python "%TDIR%\closedlib-stubs\build_stubs.py" --out "%STUBS%" --config release --src "%REPO:~0,-1%" --unlocked --exclude-groups CvGameDatabase,CvLocalization --offline --lua-tarball "%REPO%deps\lua-5.1.4.tar.gz"
if errorlevel 1 goto :fail
echo [arm64] 3/6 CvGameDatabase_x64.dll...
python "%TDIR%\cvgamedatabase\build_db.py" --out "%STUBS%" --arch x64 --config release --src "%REPO:~0,-1%" --unlocked --sqlite-zip "%REPO%deps\sqlite-amalgamation-3071700.zip"
if errorlevel 1 goto :fail
echo [arm64] 4/6 CvLocalization_x64.dll...
python "%TDIR%\cvlocalization\build_loc.py" --out "%STUBS%" --arch x64 --config release --src "%REPO:~0,-1%" --unlocked --db-dir "%STUBS%"
if errorlevel 1 goto :fail
echo [arm64] 5/6 the game core...
python "%TDIR%\build.py" --config release --out "%CORE_TMP%" --stubs "%STUBS%" --src "%REPO:~0,-1%" --unlocked
if errorlevel 1 goto :fail
if not exist "%DEPS%\dll" mkdir "%DEPS%\dll"
copy /y "%CORE_TMP%\CvGameCore_Expansion2.dll" "%DEPS%\dll\" >nul
copy /y "%CORE_TMP%\CvGameCore_Expansion2.pdb" "%DEPS%\dll\" >nul
rem build_server.py --deps reads a build_all.py summary: this one names the steps above, all passed
python -c "import json,sys; d=sys.argv[1]; json.dump({'config':'release','arch':'arm64','render_events':'absent','steps':[{'step':s,'rc':0} for s in ('protobuf-lite','stubs','cvgamedatabase','cvlocalization','dll')],'note':'written by build_sp64_arm64.cmd'}, open(d+'/build_all.json','w'), indent=1)" "%DEPS%"
echo [arm64] 6/6 server.exe...
if exist "%SRV%\render\CMakeCache.txt" rmdir /s /q "%SRV%\render" >nul 2>&1
python sp64\server\build_server.py --src "%DLLSRC%" --out "%SRV%" --config release --offline --unlocked --deps "%DEPS%" --no-proxy --zlib-tarball "%REPO%deps\zlib-1.2.3.tar.gz"
if errorlevel 1 goto :fail

echo [arm64] kit...
if exist "%KIT%" rmdir /s /q "%KIT%"
mkdir "%KIT%\SP64"
for %%f in (server.exe server.pdb CvGameDatabase_x64.dll CvLocalization_x64.dll lua51_x64.dll) do if exist "%SRV%\bin\%%f" copy /y "%SRV%\bin\%%f" "%KIT%\SP64\" >nul
copy /y "%CORE_TMP%\CvGameCore_Expansion2.dll" "%KIT%\SP64\CvGameCore_Expansion2_x64.dll" >nul
copy /y "%CORE_TMP%\CvGameCore_Expansion2.pdb" "%KIT%\SP64\CvGameCore_Expansion2_x64.pdb" >nul
python sp64\proxy\tools\derive_purity.py --src "%REPO:~0,-1%" --dll "%KIT%\SP64\CvGameCore_Expansion2_x64.dll" --out "%KIT%\SP64"
if errorlevel 1 goto :fail
if exist "%KIT%\SP64\report.tsv" del "%KIT%\SP64\report.tsv"
echo [arm64] done: %KIT%\SP64 (server.exe, CvGameCore_Expansion2_x64.dll, purity.tsv, db/loc/lua DLLs), all ARM64
exit /b 0

:fail
echo [arm64] FAILED
exit /b 1
