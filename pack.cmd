@echo off
rem pack.cmd - pack the 64-bit artifacts that build_sp64.cmd already produced into the game MODS.
rem No DLL is rebuilt (release.cmd -SkipX64 -Pack); extra arguments are forwarded to release.ps1.
setlocal
cd /d "%~dp0"

if not exist "BuildTemp\vp64-kit\SP64\CvGameCore_Expansion2_x64.dll" (
    echo [pack] BuildTemp\vp64-kit is missing: run build_sp64.cmd first
    if not defined SP64_NO_PAUSE pause
    exit /b 1
)
if not exist "tools\civ5-mod-builder.exe" (
    echo [pack] tools\civ5-mod-builder.exe is missing: "git pull" this branch first
    if not defined SP64_NO_PAUSE pause
    exit /b 1
)

set "NO_PAUSE=%SP64_NO_PAUSE%"
set "SP64_NO_PAUSE=1"
call "%~dp0release.cmd" -SkipX64 -Pack %*
set "RC=%ERRORLEVEL%"
set "SP64_NO_PAUSE=%NO_PAUSE%"
if not defined SP64_NO_PAUSE pause
exit /b %RC%
