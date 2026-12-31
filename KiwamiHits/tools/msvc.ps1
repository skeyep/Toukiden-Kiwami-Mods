$ErrorActionPreference = 'Stop'
if (-not $env:VCToolsInstallDir) {
    $installer = [Environment]::GetFolderPath('ProgramFilesX86')
    $vs = (& "$installer\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath)
    if (-not $vs) {throw 'Visual Studio C++ x64 is required'}
    & "$vs\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null
}
$srcRoot = Split-Path -Parent $PSScriptRoot
$mt = "$srcRoot\vendor\minhook"
$opts = @('/nologo','/utf-8','/std:c++17','/W4','/O2','/MT','/EHsc','/Zc:__cplusplus','/permissive-','/DNOMINMAX','/DUNICODE','/D_UNICODE','/DWIN32_LEAN_AND_MEAN',"/I$srcRoot","/I$mt\include")
function Build-MinHookLibrary {
    $m = "$mt\src"
    & cl.exe /nologo /O2 /W3 /MT /c "$m\buffer.c" "$m\hook.c" "$m\trampoline.c" "$m\hde\hde64.c"
    if ($LASTEXITCODE) {throw 'Cannot compile MinHook'}
    & lib.exe /nologo /out:minhook.lib buffer.obj hook.obj trampoline.obj hde64.obj
    if ($LASTEXITCODE) {throw 'Cannot link MinHook'}
}
