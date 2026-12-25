@echo off
rem bundle-kit.cmd - 打包 64 位补丁运行时 kit（转发到 bundle-release-kit.ps1）
setlocal
cd /d "%~dp0"
set "PS=powershell"
where pwsh >nul 2>&1 && set "PS=pwsh"
"%PS%" -NoProfile -ExecutionPolicy Bypass -File "%~dp0bundle-release-kit.ps1" %*
set "RC=%ERRORLEVEL%"
if not defined SP64_NO_PAUSE pause
exit /b %RC%
