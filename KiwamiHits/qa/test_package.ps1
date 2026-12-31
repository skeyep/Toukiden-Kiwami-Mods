param(
    [Parameter(Mandatory)][string]$Sandbox,
    [Parameter(Mandatory)][string]$GameRoot,
    [string]$Package="$PSScriptRoot\..\dist\KiwamiHits-1.0.4.zip",
    [string]$BuildDir="$PSScriptRoot\..\build"
)
$ErrorActionPreference='Stop'
$src=Split-Path -Parent $PSScriptRoot
$test=Join-Path $Sandbox ('package-'+[guid]::NewGuid().ToString('N'))
$game="$test\测试 游戏 & DLC"
if(Test-Path -LiteralPath $test){throw 'Need a fresh workspace'}
[void][IO.Directory]::CreateDirectory($game)
Copy-Item -LiteralPath "$GameRoot\ToukidenKiwami_en.exe" -Destination $game
$original=(Get-FileHash -LiteralPath "$game\ToukidenKiwami_en.exe").Hash
Expand-Archive -LiteralPath $Package -DestinationPath $game
$kit="$game\KiwamiHits"
$cfg="$kit\settings.ini"
$entry="$game\D3DCompiler_43.dll"
$files=@(Get-ChildItem -LiteralPath $kit -Recurse -File)
if($files.Count -ne 14 -or (@(Get-ChildItem -LiteralPath $kit -File)).Count -ne 2 -or (Test-Path -LiteralPath $cfg)){throw 'Unexpected package layout'}
foreach($file in $files){
    $name=[IO.Path]::GetRelativePath($kit,$file.FullName)
    if($name -in 'bin\files.sha256','bin\KiwamiHits.sha256'){continue}
    $expected=if($name -eq 'bin\D3DCompiler_43.dll'){"$BuildDir\D3DCompiler_43.dll"}else{"$src\$name"}
    if((Get-FileHash -LiteralPath $file.FullName).Hash -ne (Get-FileHash -LiteralPath $expected).Hash){throw "Mismatched file $name"}
}
$hash=(Get-FileHash -LiteralPath "$kit\bin\D3DCompiler_43.dll").Hash
function Assert-Entry([bool]$Present){
    if((Test-Path -LiteralPath $entry) -ne $Present){throw 'Entry state mismatch'}
    if($Present -and (Get-FileHash -LiteralPath $entry).Hash -ne $hash){throw 'Entry bytes differ'}
}
function Assert-Restored {
    $left=@(Get-ChildItem -LiteralPath $game -Recurse -Force)
    if($left.Count -ne 1 -or $left[0].Name -ne 'ToukidenKiwami_en.exe' -or
       (Get-FileHash -LiteralPath $left[0].FullName).Hash -ne $original){throw "Did not restore game. $($left.FullName)"}
}
function Invoke-Switch([string]$Name){
    & "$kit\$Name.cmd" --quiet
    if($LASTEXITCODE){throw "$Name failed"}
}
function Invoke-FromTools([string]$Answer){
    $stdin="$test\response.txt"
    [IO.File]::WriteAllLines($stdin,[string[]]@($Answer,'X'),[Text.Encoding]::ASCII)
    $job=Start-Process -FilePath "$kit\tools\彻底卸载跳字.cmd" -WorkingDirectory "$kit\tools" -WindowStyle Hidden -Wait -PassThru -RedirectStandardInput $stdin -RedirectStandardOutput "$test\last.out" -RedirectStandardError "$test\last.err"
    if($job.ExitCode -or (Get-Item -LiteralPath "$test\last.err").Length){throw "Exit $($job.ExitCode) in interactive uninstall"}
    "Launched from tools, response $Answer, exit $($job.ExitCode)."
}
Invoke-Switch '启用跳字'
Assert-Entry $true
if(!(Test-Path -LiteralPath $cfg) -or (Get-FileHash -LiteralPath $cfg).Hash -ne (Get-FileHash -LiteralPath "$kit\bin\defaults.ini").Hash){throw 'Defaults failed'}
$edited=(Get-Content -LiteralPath $cfg -Raw).Replace('Scale=100','Scale=119')
[IO.File]::WriteAllText($cfg,$edited,[Text.Encoding]::ASCII)
Invoke-Switch 'tools\检查跳字'
Invoke-Switch 'tools\停用跳字'
Assert-Entry $false
Invoke-Switch '启用跳字'
Assert-Entry $true
if((Get-Content -LiteralPath $cfg -Raw) -ne $edited){throw 'Existing settings changed'}
[IO.File]::WriteAllText("$kit\KiwamiHits.log",'1234/567 KiwamiHits 1.0.4 build=560897f6 motionRefs=0 enabled=1')
Invoke-FromTools 'N'
Assert-Entry $true
if(!(Test-Path -LiteralPath "$kit\KiwamiHits.log") -or (Get-Content -LiteralPath $cfg -Raw) -ne $edited){throw 'Cancel side effect'}
Invoke-FromTools 'Y'
Assert-Restored
'Packaged files, fresh install, custom settings, cancel, complete uninstall while enabled and no remnants verified.'
# Check the OS-provided PowerShell as well, on a second install, uninstall while disabled.
Expand-Archive -LiteralPath $Package -DestinationPath $game
foreach($op in 'Enable','Check','Disable','Uninstall'){
    & "$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -File "$kit\tools\manage.ps1" $op -Unattended
    if($LASTEXITCODE){throw "Windows PowerShell $op failed"}
    Assert-Entry ($op -in 'Enable','Check')
}
Assert-Restored
'Windows PowerShell 5.1 full cycle, reinstall, complete uninstall while disabled and original executable verified.'
