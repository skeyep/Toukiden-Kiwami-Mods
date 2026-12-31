param(
    [Parameter(Mandatory)][ValidateSet('Enable','Disable','Check','Uninstall','Contents')][string]$Action,
    [switch]$Unattended
)
$ErrorActionPreference='Stop'
# The only whitelist of package files. Never treat paths read from a manifest as operations.
$files=@('启用跳字.cmd','README.md','bin\defaults.ini','bin\D3DCompiler_43.dll','bin\KiwamiHits.sha256',
    'licenses\NOTICES.txt','licenses\MinHook.txt','licenses\Montserrat-OFL.txt','licenses\SourceHanSerif-OFL.txt',
    'tools\检查跳字.cmd','tools\停用跳字.cmd','tools\彻底卸载跳字.cmd','tools\manage.ps1')
if($Action -eq 'Contents'){return $files}
$homeDir=[IO.Path]::GetFullPath((Split-Path -Parent $PSScriptRoot))
$game=Split-Path -Parent $homeDir
if((Split-Path -Leaf $homeDir) -ne 'KiwamiHits' -or
   [IO.Path]::GetFullPath($PSScriptRoot) -ne (Join-Path $homeDir 'tools')){
    throw '请保留游戏目录下的 KiwamiHits 文件夹结构。 Keep the KiwamiHits folder intact.'
}
$dll='D3DCompiler_43.dll'
$payload=Join-Path $homeDir "bin\$dll"
$dest=Join-Path $game $dll
$cfg=Join-Path $homeDir 'settings.ini'
$log=Join-Path $homeDir 'KiwamiHits.log'
$manifest=Join-Path $homeDir 'bin\files.sha256'
function Assert-PlainItem([string]$Path,[bool]$Directory=$false) {
    if(!(Test-Path -LiteralPath $Path)){return}
    $item=Get-Item -LiteralPath $Path -Force
    if($item.PSIsContainer -ne $Directory -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)){
        throw "为保护现有文件，已停止。 Unexpected folder or link at $Path"
    }
}
function Assert-NotRunning {
    foreach($p in Get-Process -Name 'ToukidenKiwami*','KiwamiHitsQA_*' -ErrorAction SilentlyContinue){
        if($p.Path -and [IO.Path]::GetDirectoryName([IO.Path]::GetFullPath($p.Path)) -eq $game){
            throw "Close the game first. 请先退出这份游戏和启动器。 $($p.Path)"
        }
    }
}
Assert-PlainItem $homeDir $true
foreach($subdir in 'bin','tools','licenses'){Assert-PlainItem (Join-Path $homeDir $subdir) $true}
if($Action -ne 'Check'){Assert-NotRunning}
foreach($file in $files){Assert-PlainItem (Join-Path $homeDir $file)}
foreach($item in $cfg,$log,$manifest){Assert-PlainItem $item}
$sha=(Get-Content -LiteralPath "$homeDir\bin\KiwamiHits.sha256" -Raw -Encoding ascii).Trim()
if($sha -notmatch '^[A-Fa-f0-9]{64}$'){throw 'Invalid KiwamiHits.sha256.'}
function Get-PayloadState([string]$Path) {
    if(!(Test-Path -LiteralPath $Path)){return 'Absent'}
    $item=Get-Item -LiteralPath $Path -Force
    if($item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
       $item.VersionInfo.InternalName -ne 'KiwamiHits' -or
       (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ne $sha){return 'Other'}
    return 'Ours'
}
$state=Get-PayloadState $dest
if($state -eq 'Other' -and ($Action -ne 'Uninstall' -or (Get-Item -LiteralPath $dest -Force).VersionInfo.InternalName -eq 'KiwamiHits')){
    throw "Conflict. 发现其他版本或同名文件，已保留原件。 Existing file left untouched. $dest"
}
function Get-KnownHashes {
    $table=@{}
    foreach($line in Get-Content -LiteralPath $manifest -Encoding utf8){
        if($line -notmatch '^([A-Fa-f0-9]{64})  (.+)$' -or $Matches[2] -notin $files -or $table.ContainsKey($Matches[2])){
            throw 'Invalid file list. 请重新解压安装包。'
        }
        $table[$Matches[2]]=$Matches[1]
    }
    if($table.Count -ne $files.Count -or $table["bin\$dll"] -ne $sha){throw 'Incomplete file list. 请重新解压安装包。'}
    return $table
}
function Remove-OurEntry {
    if((Get-PayloadState $dest) -ne 'Ours'){throw 'The installed file changed. 已停止移除。'}
    Remove-Item -LiteralPath $dest
    if(Test-Path -LiteralPath $dest){throw "Unable to remove $dest"}
}
if($Action -eq 'Uninstall'){
    if($state -ne 'Ours' -and !(Test-Path -LiteralPath $cfg) -and
        !(Get-ChildItem -LiteralPath $game -Filter 'ToukidenKiwami_??.exe' -File)){
        throw '未找到安装目标。 Run this from the installed game folder.'
    }
    $known=Get-KnownHashes
    $remove=@()
    $keep=@()
    foreach($name in $files){
        $path=Join-Path $homeDir $name
        if(!(Test-Path -LiteralPath $path)){continue}
        if((Get-FileHash -LiteralPath $path).Hash -eq $known[$name]){$remove+=$path}else{$keep+=$path}
    }
    if(Test-Path -LiteralPath $cfg){
        if(Select-String -LiteralPath $cfg -Pattern '^\s*\[Hits\]\s*$' -Quiet){$remove+=$cfg}else{$keep+=$cfg}
    }
    if(Test-Path -LiteralPath $log){
        if(!(Get-Item -LiteralPath $log).Length -or
           (Get-Content -LiteralPath $log -Encoding utf8 -TotalCount 1) -match '^\d+/\d+ (KiwamiHits |host code mismatch|hook (init|install) )'){
            $remove+=$log
        }else{$keep+=$log}
    }
    if(!$Unattended){
        Write-Host "将删除跳字插件及它的设置和日志。游戏键位、存档和其他模组保持不变。"
        Write-Host "Removes KiwamiHits, its own settings and log from $game"
        if((Read-Host '输入 Y 确认卸载 / Type Y to uninstall') -ne 'Y'){
            Write-Host '已取消。 Cancelled.'
            return
        }
    }
    Assert-NotRunning
    if($state -eq 'Ours'){Remove-OurEntry}
    if($state -eq 'Other'){Write-Warning "已保留其他插件。 Preserved $dest"}
    # No recursive removal. Recheck every member immediately before touching it.
    foreach($path in $remove){
        $relative=$path.Substring($homeDir.Length+1)
        Assert-PlainItem (Split-Path -Parent $path) $true
        Assert-PlainItem $path
        if($known.ContainsKey($relative) -and (Get-FileHash -LiteralPath $path).Hash -ne $known[$relative]){
            $keep+=$path
            continue
        }
        Remove-Item -LiteralPath $path -Force
    }
    Remove-Item -LiteralPath $manifest -Force
    foreach($dir in @("$homeDir\licenses","$homeDir\bin","$homeDir\tools",$homeDir)){
        if(!(Test-Path -LiteralPath $dir)){continue}
        Assert-PlainItem $dir $true
        if(!(Get-ChildItem -LiteralPath $dir -Force)){[IO.Directory]::Delete($dir,$false)}
    }
    if($keep){Write-Warning ('已保留改动的文件。 Modified files kept  '+($keep -join ', '))}
    if(Test-Path -LiteralPath $homeDir){
        Write-Warning "已保留用户添加或修改的文件。 Additional files preserved in $homeDir"
    }
    Write-Host '跳字已卸载。 KiwamiHits uninstalled.'
    return
}
if($Action -ne 'Disable'){
    if((Get-PayloadState $payload) -ne 'Ours'){throw '安装包校验失败。 Keep the original KiwamiHits\bin files together.'}
    $known=Get-KnownHashes
    foreach($name in $files){
        if((Get-FileHash -LiteralPath (Join-Path $homeDir $name)).Hash -ne $known[$name]){
            throw "安装文件与清单不一致。 Package file changed. $name"
        }
    }
    $hashes=@{
        'tw'='4D63F5B47D0E15A8DC182BCA186DF778CEE1AD4C3AD540B0A9EDC030B298F7B2'
        'en'='035A09F40AB7768C64E694AF2DC35AA94FD9A4B764E3C627235DC20B2BC9BB73'
        'ja'='82552C0A99AA1566CC82436154A4E8A948DBC34EF18E964C56A6065C2B183185'
    }
    $matchesBuild=@(foreach($lang in 'tw','en','ja'){
        $exe=Join-Path $game "ToukidenKiwami_$lang.exe"
        if((Test-Path -LiteralPath $exe -PathType Leaf) -and (Get-FileHash -LiteralPath $exe).Hash -eq $hashes[$lang]){$lang}
    })
    if(!$matchesBuild.Count){throw '请将 KiwamiHits 放到受支持的 Steam 游戏目录。 Unsupported game folder.'}
    Write-Host ("Supported game files  " + ($matchesBuild -join ', '))
    if(!(Test-Path -LiteralPath "$env:SystemRoot\System32\$dll" -PathType Leaf)){throw "Missing system $dll."}
}
if($Action -eq 'Enable'){
    Assert-NotRunning
    if(!(Test-Path -LiteralPath $cfg -PathType Leaf)){[IO.File]::Copy("$homeDir\bin\defaults.ini",$cfg,$false)}
    if($state -eq 'Absent'){
        # A completed file only enters an empty slot. Never overwrite a different provider.
        $pending=Join-Path $homeDir ('.install-'+[guid]::NewGuid().ToString('N')+'.tmp')
        try {
            [IO.File]::Copy($payload,$pending,$false)
            if((Get-FileHash -LiteralPath $pending).Hash -ne $sha){throw 'Copy verification failed.'}
            [IO.File]::Move($pending,$dest)
        } finally {
            if(Test-Path -LiteralPath $pending -PathType Leaf){Remove-Item -LiteralPath $pending}
        }
    }
}elseif($Action -eq 'Disable' -and $state -eq 'Ours'){Remove-OurEntry}
$final=Get-PayloadState $dest
if($final -eq 'Other' -or ($Action -eq 'Enable' -and $final -ne 'Ours') -or
   ($Action -eq 'Disable' -and $final -ne 'Absent')){throw 'The requested change could not be verified.'}
if($final -eq 'Ours'){
    Write-Host "跳字已安装。 KiwamiHits installed  $dest"
    Write-Host "SHA256  $sha"
    if(Test-Path -LiteralPath $cfg -PathType Leaf){
        $value=Get-Content -LiteralPath $cfg -Encoding utf8 |Where-Object {$_ -match '^\s*Enabled\s*='}
        Write-Host "$value"
        if($value -match '=\s*0\s*$'){Write-Warning '已隐藏。 Set Enabled=1 in settings.ini to display hits.'}
    }
}else{
    Write-Host '跳字已停用，设置已保留。 KiwamiHits disabled. Settings and other mods are preserved.'
}
