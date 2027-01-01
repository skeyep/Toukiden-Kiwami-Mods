[CmdletBinding()]
param([string]$Data,[string]$Destination,[switch]$Archive,[switch]$LockOnly,[string]$Dependency)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$project=[IO.Directory]::GetParent($PSScriptRoot).FullName
$prod=if($LockOnly){'KiwamiLock'}else{'KiwamiLS'}
$title=if($LockOnly){'自由锁定'}else{'太刀'}
$release=if($LockOnly){'1.0.3'}else{'0.9.7'}
if(!$Destination){$Destination=Join-Path $project "build\$prod-$release"}
$dst=[IO.Path]::GetFullPath($Destination)
if((Test-Path -LiteralPath $dst) -or ($Archive -and (Test-Path -LiteralPath ($dst+".zip")))){throw "Output exists: $dst"}
$payload=Join-Path $dst 'data'
function Add-KlsPart([string]$File,[string]$Relative){
    $result=Join-Path $payload $Relative
    $null=[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($result))
    [IO.File]::Copy($File,$result,$false)
}
function Add-KlsCommand([string]$Name,[string]$Mode){
    $path=if($Mode -eq 'Install'){Join-Path $dst $Name}else{Join-Path $payload ('tools\'+$Name)}
    $tool=if($Mode -eq 'Install'){'data\tools\Manage.ps1'}else{'Manage.ps1'}
    $rows=@('@echo off','setlocal EnableExtensions DisableDelayedExpansion')
    if($Mode -eq 'Uninstall'){
        $rows+=@(('choice /c YN /n /m "Uninstall '+$prod+'? [Y/N] "'),'if errorlevel 2 exit /b 0','cd /d "%TEMP%"',
            '(goto) 2>nul & powershell.exe -NoLogo -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0Manage.ps1" -Action Uninstall -Game "%~1" -Interactive')
        [IO.File]::WriteAllLines($path,$rows,[Text.Encoding]::ASCII)
        return
    }
    $rows+=@('set "KLS_GAME=%~1"','cd /d "%TEMP%"','(',('  powershell.exe -NoLogo -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0'+$tool+'" -Action '+$Mode+' -Game "%KLS_GAME%"'),
        '  if errorlevel 1 (pause & exit /b 1)','  pause','  exit /b 0',')')
    [IO.File]::WriteAllLines($path,$rows,[Text.Encoding]::ASCII)
}
$null=[IO.Directory]::CreateDirectory($payload)
$doc=if($LockOnly){"$project\lock\README.md"}else{"$project\README.md"}
[IO.File]::Copy($doc,(Join-Path $dst 'README.md'),$false)
Add-KlsPart $doc 'README.md'
$ps=[IO.File]::ReadAllText("$PSScriptRoot\Manage.ps1")
$null=[IO.Directory]::CreateDirectory("$payload\tools")
if($LockOnly){
    $ps=$ps.Replace("own='KiwamiLS' # package identity","own='KiwamiLock' # package identity").Replace("version='0.9.7'","version='1.0.3'").Replace("title='太刀'","title='自由锁定'").Replace('@LOCK_MANIFEST@','')
    Add-KlsPart "$project\build\dinput8.dll" "bin\dinput8.dll"
}else{
    if(!$Dependency){$Dependency=Join-Path ([IO.Directory]::GetParent($dst).FullName) 'KiwamiLock-1.0.3'}
    $dep=[IO.Path]::GetFullPath($Dependency)
    if(!(Test-Path -LiteralPath "$dep\data\tools\files.csv")){throw 'Build KiwamiLock-1.0.3 with -LockOnly first.'}
    if((Get-FileHash -LiteralPath "$dep\data\bin\dinput8.dll").Hash -ne (Get-FileHash -LiteralPath "$project\build\dinput8.dll").Hash){throw 'Rebuild KiwamiLock before packaging the sword.'}
    $ps=$ps.Replace('@LOCK_MANIFEST@',(Get-FileHash -LiteralPath "$dep\data\tools\files.csv").Hash)
    $null=[IO.Directory]::CreateDirectory("$dst\requires\KiwamiLock")
    Copy-Item -LiteralPath "$dep\data" -Destination "$dst\requires\KiwamiLock" -Recurse
    Add-KlsPart "$project\build\KiwamiLS.dll" 'bin\KiwamiLS.dll'
    if(!$Data){throw 'Pass -Data with the data directory of the original KiwamiLS 0.9.7 release.'}
    $Data=(Resolve-Path -LiteralPath $Data).ProviderPath
    $catalog=Join-Path $Data 'tools\files.csv'
    if((Get-FileHash -LiteralPath $catalog).Hash -ne '45DA98EB037DD79E1726FABDE32B5C4DE679E8706CE93981256E880431DCF3D7'){throw 'Original data catalog required.'}
    Add-KlsPart "$PSScriptRoot\defaults.ini" 'settings.ini'
    foreach($part in Import-Csv -LiteralPath $catalog -Encoding utf8){
        $rel=$part.Path
        if($rel -notmatch '^(?:audio|motion|guide)\\' -and $rel -ne 'licenses\MaShanZheng.txt'){continue}
        $file=Join-Path $Data $rel
        if((Get-FileHash -LiteralPath $file).Hash -ne $part.SHA256){throw "Resource mismatch $rel"}
        Add-KlsPart $file $rel
    }
    foreach($file in 'basic.png','special.png','timing.html'){
        $relative="manual\$file"
        $null=[IO.Directory]::CreateDirectory((Join-Path $dst 'manual'))
        [IO.File]::Copy((Join-Path $project $relative),(Join-Path $dst $relative),$false)
        Add-KlsPart "$project\$relative" $relative
    }
}
[IO.File]::WriteAllText("$payload\tools\Manage.ps1",$ps,[Text.UTF8Encoding]::new($true))
Add-KlsPart "$project\vendor\minhook\LICENSE.txt" 'licenses\MinHook.txt'
Add-KlsPart "$project\vendor\minhook\AUTHORS.txt" 'licenses\MinHook-Authors.txt'
Add-KlsCommand "安装$title.cmd" Install
Add-KlsCommand "检查$title.cmd" Check
Add-KlsCommand "启用$title.cmd" Enable
Add-KlsCommand "停用$title.cmd" Disable
Add-KlsCommand "彻底卸载$title.cmd" Uninstall
$index=Get-ChildItem -LiteralPath $payload -File -Recurse -Force|Sort-Object FullName|ForEach-Object{
    [PSCustomObject]@{Path=$_.FullName.Substring($payload.Length+1); SHA256=(Get-FileHash -LiteralPath $_.FullName).Hash}
}
$index|Export-Csv -LiteralPath "$payload\tools\files.csv" -NoTypeInformation -Encoding utf8BOM
& powershell.exe -NoLogo -NoProfile -NonInteractive -File "$payload\tools\Manage.ps1" -Action VerifyPackage
if($LASTEXITCODE){throw 'The installer rejected the payload. Check the file list and hashes.'}
if($Archive){
    $zip=$dst+'.zip'
    [IO.Compression.ZipFile]::CreateFromDirectory($dst,$zip,[IO.Compression.CompressionLevel]::Optimal,$false,[Text.Encoding]::UTF8)
    Get-FileHash -LiteralPath $zip|Format-List
}
Write-Host "$dst $($index.Count) files"
