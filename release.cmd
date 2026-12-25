@echo off
rem release.cmd - 一键发布的命令行入口，转发到 release.ps1（参数原样透传）
rem   release.cmd            32+64 位都编，同步进 (1) CIV5MPDLL\DLL
rem   release.cmd -SkipX64   只编 32 位
rem   release.cmd -Pack      编完打包进 MODS
setlocal
cd /d "%~dp0"
set "PS=powershell"
where pwsh >nul 2>&1 && set "PS=pwsh"
"%PS%" -NoProfile -ExecutionPolicy Bypass -File "%~dp0release.ps1" %*
set "RC=%ERRORLEVEL%"
if not defined SP64_NO_PAUSE pause
exit /b %RC%
