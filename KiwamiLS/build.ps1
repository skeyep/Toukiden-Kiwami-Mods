param([switch]$Plugin)
$ErrorActionPreference='Stop'
$vsroot=(& "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath)
if (-not $vsroot){throw "MSVC x64 required"}
if(-not $env:VCToolsInstallDir){& "$vsroot\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null}
$dir="$PSScriptRoot\build"
[void][IO.Directory]::CreateDirectory($dir)
$opts=@('/nologo','/std:c++17','/W3','/O2','/Zi','/utf-8','/MT','/EHsc','/DUNICODE','/D_UNICODE','/DNOMINMAX','/DWIN32_LEAN_AND_MEAN','/LD',"/I$PSScriptRoot")
$src=@("$PSScriptRoot\runtime\entry.cpp","$PSScriptRoot\lock\lock.cpp")
$name='dinput8'
if($Plugin){
  $src=@("$PSScriptRoot\runtime\plugin.cpp","$PSScriptRoot\combat\combat.cpp");$name='KiwamiLS'
}
  $m="$PSScriptRoot\vendor\minhook\src"
  if(!(Test-Path -LiteralPath "$dir\minhook.lib") -or (Get-ChildItem -LiteralPath $m -Recurse -File | Where-Object LastWriteTime -gt (Get-Item -LiteralPath "$dir\minhook.lib").LastWriteTime)){
    Push-Location $dir
    try{
      & cl /nologo /O2 /W3 /MT /c "$m\buffer.c" "$m\hook.c" "$m\trampoline.c" "$m\hde\hde64.c"
      if($LASTEXITCODE){throw "MinHook compile failed"}
      & lib /nologo /out:minhook.lib buffer.obj hook.obj trampoline.obj hde64.obj
      if($LASTEXITCODE){throw "MinHook library failed"}
    }finally{Pop-Location}
  }
  $src+="$dir\minhook.lib"
Push-Location $dir
try{
  & cl @opts @src "/Fe:$name.dll" "/Fd:$name-obj.pdb" /link /debug /PDBALTPATH:%_PDB% /incremental:no user32.lib advapi32.lib shell32.lib ole32.lib dxguid.lib gdi32.lib
  if($LASTEXITCODE){throw "Building $name failed"}
}finally{Pop-Location}
