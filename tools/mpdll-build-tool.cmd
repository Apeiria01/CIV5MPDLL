@echo off
rem MPDLL build/release GUI tool launcher (ASCII only).
rem Starts the WinForms tool in Windows PowerShell 5.1 (WinForms is always available there).
setlocal
set "SCRIPT=%~dp0mpdll-build-tool.ps1"
if not exist "%SCRIPT%" (
  echo [error] missing "%SCRIPT%"
  pause
  exit /b 1
)
start "MPDLL Build Tool" powershell -NoProfile -ExecutionPolicy Bypass -STA -File "%SCRIPT%"
