@echo off
cd /d "%~dp0..\.." || exit /b 1
setlocal EnableExtensions DisableDelayedExpansion
set "ps=%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe"
if exist "%ProgramFiles%\PowerShell\7\pwsh.exe" set "ps=%ProgramFiles%\PowerShell\7\pwsh.exe"
set "quiet="
if /I "%~1"=="--quiet" set "quiet=-Unattended"
set "manager=%~dp0manage.ps1"
rem End this batch first. Only the PowerShell manager owns the uninstall.
if defined quiet goto runQuiet
(goto) 2>nul & "%ps%" -NoLogo -NoProfile -File "%manager%" Uninstall & pause
:runQuiet
(goto) 2>nul & "%ps%" -NoLogo -NoProfile -File "%manager%" Uninstall -Unattended
