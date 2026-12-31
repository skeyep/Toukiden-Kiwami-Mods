[CmdletBinding()]
param([Parameter(Mandatory)][string]$Data,[string]$Destination,[switch]$Archive)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$project=[IO.Directory]::GetParent($PSScriptRoot).FullName
if(!$Destination){$Destination=Join-Path $project 'build\KiwamiLS-0.9.0'}
$dst=[IO.Path]::GetFullPath($Destination)
if((Test-Path -LiteralPath $dst) -or ($Archive -and (Test-Path -LiteralPath ($dst+'.zip')))){throw "Output exists: $dst"}
$payload=Join-Path $dst 'data'
# Local resource input from the unmodified private release. Never read the active game.
$Data=(Resolve-Path -LiteralPath $Data).ProviderPath.TrimEnd('\')
$RequiredDataCatalog='8F896716E4EC7AC69D8862B9326DBFDA8BDEF33AEB8189CDEF6D19AA46FFBC84'
$catalog=Join-Path $Data 'tools\files.csv'
if((Get-FileHash -LiteralPath $catalog).Hash -cne $RequiredDataCatalog){throw 'Use the original KiwamiLS 0.9.0 data directory.'}
$assets=@{}
foreach($part in Import-Csv -LiteralPath $catalog -Encoding utf8){
    $assets.Add($part.Path,$part.SHA256)
}
function Add-KlsResource([string]$Relative){
    if(!$assets.ContainsKey($Relative)){throw "Missing original resource $Relative"}
    Add-KlsPart (Join-Path $Data $Relative) $Relative
    if((Get-FileHash -LiteralPath (Join-Path $payload $Relative)).Hash -ne $assets[$Relative]){
        throw "Changed original resource $Relative"
    }
}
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
        $rows+=@('choice /c YN /n /m "Uninstall KiwamiLS? [Y/N] "','if errorlevel 2 exit /b 0','cd /d "%TEMP%"',
            '(goto) 2>nul & powershell.exe -NoLogo -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0Manage.ps1" -Action Uninstall -Game "%~1" -Interactive')
        [IO.File]::WriteAllLines($path,$rows,[Text.Encoding]::ASCII)
        return
    }
    $rows+=@('set "KLS_GAME=%~1"','cd /d "%TEMP%"','(',('  powershell.exe -NoLogo -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0'+$tool+'" -Action '+$Mode+' -Game "%KLS_GAME%"'),
        '  if errorlevel 1 (pause & exit /b 1)','  pause','  exit /b 0',')')
    [IO.File]::WriteAllLines($path,$rows,[Text.Encoding]::ASCII)
}
$null=[IO.Directory]::CreateDirectory($payload)
$doc=Join-Path $project 'README.md'
[IO.File]::Copy($doc,(Join-Path $dst 'README.md'),$false)
Add-KlsPart $doc 'README.md'
foreach($slot in 'KiwamiLS.dll','dinput8.dll'){Add-KlsPart "$project\build\$slot" "bin\$slot"}
Add-KlsPart "$PSScriptRoot\defaults.ini" 'settings.ini'
foreach($asset in 'audio\katana.bin','guide\local\atlas.rgba','guide\zh\local\atlas.rgba'){Add-KlsResource $asset}
foreach($page in 15..19){
    Add-KlsResource "guide\pages\$page.bc3"
    Add-KlsResource "guide\zh\pages\$page.bc3"
}
foreach($file in 'basic.png','special.png','timing.html'){
    $relative="manual\$file"
    $null=[IO.Directory]::CreateDirectory((Join-Path $dst 'manual'))
    [IO.File]::Copy((Join-Path $project $relative),(Join-Path $dst $relative),$false)
    Add-KlsPart "$project\$relative" $relative
}
foreach($variant in 'v19','v19std'){
    $base=if($variant -eq 'v19'){'motion\cache'}else{'motion\cache\standard'}
    $clips=Import-Csv -LiteralPath "$PSScriptRoot\catalog\$variant\streams.csv"
    if($clips.Count -ne 124){throw 'Expected 124 clips per set.'}
    foreach($clip in $clips){
        $id=$clip.clip
        foreach($x in 'inplace','tracks'){
            $ext=if($x -eq 'inplace'){'g2a'}else{'bin'}
            $hash=if($x -eq 'inplace'){$clip.g2a_sha256}else{$clip.tracks_sha256}
            $rel="$base\$x\$id.$ext"
            if($assets[$rel] -ne $hash){throw "Manifest is stale $rel"}
            Add-KlsResource $rel
        }
    }
    foreach($clip in Import-Csv -LiteralPath "$PSScriptRoot\catalog\$variant\facing.csv"){
        foreach($ext in 'bin','g2a'){
            $hash=if($ext -eq 'bin'){$clip.track_sha256}else{$clip.sha256}
            $rel="$base\facing\$($clip.clip).$ext"
            if($assets[$rel] -ne $hash){throw "Manifest is stale $rel"}
            Add-KlsResource $rel
        }
    }
}
Add-KlsPart "$PSScriptRoot\Manage.ps1" 'tools\Manage.ps1'
Add-KlsPart "$project\guide\zh\OFL.txt" 'licenses\MaShanZheng.txt'
Add-KlsPart "$project\vendor\minhook\LICENSE.txt" 'licenses\MinHook.txt'
Add-KlsPart "$project\vendor\minhook\AUTHORS.txt" 'licenses\MinHook-Authors.txt'
Add-KlsCommand '安装太刀.cmd' Install
Add-KlsCommand '检查太刀.cmd' Check
Add-KlsCommand '启用太刀.cmd' Enable
Add-KlsCommand '停用太刀.cmd' Disable
Add-KlsCommand '彻底卸载太刀.cmd' Uninstall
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
