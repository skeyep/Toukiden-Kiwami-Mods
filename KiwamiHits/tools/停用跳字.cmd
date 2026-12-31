@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "ps=%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe"
if exist "%ProgramFiles%\PowerShell\7\pwsh.exe" set "ps=%ProgramFiles%\PowerShell\7\pwsh.exe"
set "quiet="
if /I "%~1"=="--quiet" set "quiet=-Unattended"
"%ps%" -NoLogo -NoProfile -File "%~dp0manage.ps1" Disable
set "result=%errorlevel%"
if not defined quiet pause
exit /b %result%
