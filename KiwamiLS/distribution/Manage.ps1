[CmdletBinding()]
param(
    [ValidateSet('Install','Check','Disable','Enable','Uninstall','VerifyPackage')][string]$Action='Check',
    [string]$Game,
    [switch]$Interactive
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$source=[IO.Directory]::GetParent($PSScriptRoot).FullName
$own='KiwamiLS'
$version='0.9.0'
$exe='ToukidenKiwami_tw.exe'
$exeHash='4d63f5b47d0e15a8dc182bca186df778cee1ad4c3ad540b0a9edc030b298f7b2'
$slots=@('KiwamiLS.dll','dinput8.dll')
$receipt='tools\installed.txt'
$catalog='tools\files.csv'
$log='session.log'
function Get-KlsHash([string]$File) {
    if(![IO.File]::Exists($File)){return ''}
    $fileStream=[IO.File]::OpenRead($File)
    $sha=[Security.Cryptography.SHA256]::Create()
    try{return [BitConverter]::ToString($sha.ComputeHash($fileStream)).Replace('-','').ToLowerInvariant()}
    finally{$fileStream.Dispose();$sha.Dispose()}
}
function Assert-KlsPlain([string]$Item) {
    if([IO.File]::Exists($Item) -or [IO.Directory]::Exists($Item)){
        if(([IO.File]::GetAttributes($Item) -band [IO.FileAttributes]::ReparsePoint) -ne 0){throw "保留链接，停止更改 / Linked path: $Item"}
    }
}
function Get-KlsChild([string]$Root,[string]$Name) {
    if($Name -notmatch '^[^\\/:\x00-\x1F]+(\\[^\\/:\x00-\x1F]+)*$'){throw "Invalid path $Name"}
    $full=$Root
    foreach($part in $Name.Split('\')){
        if($part.TrimEnd(' ','.') -ne $part -or $part -in '.','..'){throw "Invalid component $part"}
        $full=[IO.Path]::Combine($full,$part)
        Assert-KlsPlain $full
    }
    if(![IO.Path]::GetFullPath($full).StartsWith($Root+'\',[StringComparison]::OrdinalIgnoreCase)){throw "Invalid location $Name"}
    return $full
}
function Read-KlsData([string]$Root,[bool]$Installed) {
    $file=Get-KlsChild $Root $catalog
    if($Installed) {
        $record=Get-KlsChild $Root $receipt
        if(![IO.File]::Exists($record)){throw "保留已有目录 / Unmanaged directory: $Root"}
        if([IO.File]::ReadAllText($record).Trim() -ne ('KiwamiLS '+(Get-KlsHash $file))){throw "安装清单不匹配 / Unknown manifest: $Root"}
    }
    $items=@{}
    foreach($row in Import-Csv -LiteralPath $file -Encoding UTF8) {
        $path=[string]$row.Path
        if($items.ContainsKey($path) -or $row.SHA256 -notmatch '^[a-fA-F0-9]{64}$' -or
           $path -notmatch '^(bin\\(dinput8|KiwamiLS)\.dll|audio\\katana\.bin|guide\\(zh\\)?(pages\\1[5-9]\.bc3|local\\atlas\.rgba)|manual\\((basic|special)\.png|timing\.html)|motion\\cache\\(standard\\)?(inplace|tracks|facing)\\[0-9]+\.(g2a|bin)|tools\\([^\\]+\.cmd|Manage\.ps1)|licenses\\[^\\]+\.txt|settings\.ini|README\.md)$') {
            throw "Invalid entry $path"
        }
        $null=Get-KlsChild $Root $path
        $items[$path]=$row.SHA256
    }
    foreach($key in 'bin\dinput8.dll','bin\KiwamiLS.dll','settings.ini','motion\cache\inplace\200.g2a','motion\cache\standard\inplace\200.g2a','tools\Manage.ps1'){
        if(!$items.ContainsKey($key)){throw "Missing entry $key"}
    }
    return $items
}
function Test-KlsFiles([string]$Root,$Items,[bool]$Custom) {
    foreach($key in $Items.Keys){
        $file=Get-KlsChild $Root $key
        if($Custom -and $key -eq 'settings.ini' -and [IO.File]::Exists($file)){continue}
        if((Get-KlsHash $file) -ne $Items[$key]){throw "文件缺失或被修改 / Missing or modified: $file"}
    }
}
function Find-KlsGame {
    if($Game){
        $root=$Game.Trim('"')
        if([IO.File]::Exists($root) -and [IO.Path]::GetFileName($root) -eq $exe){$root=[IO.Path]::GetDirectoryName($root)}
        return (Get-Item -LiteralPath $root -Force).FullName.TrimEnd('\')
    }
    $parent=[IO.Directory]::GetParent($source).FullName
    if([IO.Path]::GetFileName($source) -eq $own){return $parent}
    $candidates=@($parent,[IO.Directory]::GetParent($parent).FullName,'D:\SteamLibrary\steamapps\common\TOUKIDEN Kiwami')
    $steam=Get-ItemPropertyValue -LiteralPath 'HKCU:\Software\Valve\Steam' -Name SteamPath -ErrorAction SilentlyContinue
    if($steam){
        $candidates+=Join-Path $steam 'steamapps\common\TOUKIDEN Kiwami'
        $libs=Join-Path $steam 'steamapps\libraryfolders.vdf'
        if(Test-Path -LiteralPath $libs){
            foreach($line in Get-Content -LiteralPath $libs -Encoding UTF8){
                if($line -match '"path"\s+"([^"]+)"'){$candidates+=Join-Path ($Matches[1].Replace('\\','\')) 'steamapps\common\TOUKIDEN Kiwami'}
            }
        }
    }
    $found=@($candidates|Where-Object {$_ -and [IO.File]::Exists([IO.Path]::Combine($_,$exe))}|ForEach-Object {[IO.Path]::GetFullPath($_)}|Sort-Object -Unique)
    if($found.Count -eq 1){return $found[0]}
    $choice=Read-Host '请输入游戏目录 / Enter the game folder'
    if(!$choice){throw '未指定目录 / No folder selected'}
    return (Get-Item -LiteralPath ($choice.Trim('"'))).FullName.TrimEnd('\')
}
function Remove-KlsData([string]$Root,$Items,[bool]$SaveConfig) {
    $prefix=$gameRoot+'\KiwamiLS'
    if(!($Root -eq $prefix -or ($Root.StartsWith($prefix+'.',[StringComparison]::OrdinalIgnoreCase) -and
       $Root.Substring($prefix.Length) -match '^\.(old|stage)-[a-f0-9]{32}$'))){throw "Unexpected directory $Root"}
    $dirs=@{}
    foreach($name in (@($Items.Keys)+@($log,$catalog,$receipt))){
        $path=Get-KlsChild $Root $name
        $sub=[IO.Directory]::GetParent($path).FullName
        while($sub.StartsWith($Root+'\',[StringComparison]::OrdinalIgnoreCase)){
            $dirs[$sub]=1
            $sub=[IO.Directory]::GetParent($sub).FullName
        }
        if(![IO.File]::Exists($path)){continue}
        if($Items.ContainsKey($name) -and (Get-KlsHash $path) -ne $Items[$name]){
            if($name -ne 'settings.ini'){Write-Host "保留已改文件 / Kept edits: $path";continue}
            if($SaveConfig){
                $copy=Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) ('KiwamiLS-backups\settings-'+[Guid]::NewGuid().ToString('N')+'.ini')
                $null=[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($copy))
                [IO.File]::Copy($path,$copy,$false)
                if((Get-KlsHash $path) -ne (Get-KlsHash $copy)){throw "Backup failed: $path"}
                Write-Host "另存自定义设置 / Custom settings saved: $copy"
            }
        }
        if($name -eq $log -and [IO.FileInfo]::new($path).Length -gt 0 -and
            (Get-Content -LiteralPath $path -TotalCount 1) -notmatch '^\d+ t\d+ f\d+ KiwamiLS base='){
            Write-Host "保留未知日志 / Kept unrecognized log: $path";continue
        }
        Remove-Item -LiteralPath $path -Force
    }
    foreach($dir in (@($dirs.Keys|Sort-Object -Property Length -Descending)+@($Root))){
        if([IO.Directory]::Exists($dir) -and ![IO.Directory]::GetFileSystemEntries($dir).Length){
            [IO.Directory]::Delete($dir,$false)
        }
    }
    if([IO.Directory]::Exists($Root)){Write-Host "保留额外文件 / Other files remain: $Root"}
}
function Invoke-KlsChange {
    if($Action -eq 'VerifyPackage'){
        $payload=Read-KlsData $source $false
        Test-KlsFiles $source $payload $false
        foreach($page in 'manual\basic.png','manual\special.png','manual\timing.html'){
            if(!$payload.ContainsKey($page)){throw "Missing manual entry: $page"}
        }
        Write-Host "已验证安装包 $($payload.Count) 项 / Package verified"
        return
    }
    $gameRoot=Find-KlsGame
    Assert-KlsPlain $gameRoot
    $homeDir=Get-KlsChild $gameRoot $own
    if($gameRoot.Length -gt 172){throw '请使用更短的安装路径 / Path too long.'}
    if(![IO.File]::Exists([IO.Path]::Combine($gameRoot,$exe)) -and ![IO.File]::Exists([IO.Path]::Combine($homeDir,$receipt))){throw "找不到游戏 / Game not found: $gameRoot"}
    $canActivate=$Action -in 'Install','Enable'
    if($canActivate -and (Get-KlsHash (Get-KlsChild $gameRoot $exe)) -ne $exeHash){throw '仅支持 Steam 繁中程序 Build 791838 / Unsupported game build.'}
    if($Action -ne 'Check'){
        foreach($proc in Get-Process -Name 'ToukidenKiwami_tw','ToukidenKiwami_ja','ToukidenKiwami_en','ToukidenKiwamiLauncher' -ErrorAction SilentlyContinue){
            if(!$proc.Path -or [IO.Path]::GetDirectoryName($proc.Path) -eq $gameRoot){throw '请先正常退出游戏和启动器 / Close the game and launcher first.'}
        }
    }
    Write-Host "KiwamiLS $version    $gameRoot"
    $old=$null
    if(Test-Path -LiteralPath $homeDir){$old=Read-KlsData $homeDir $true}
    if(!$old -and $Action -ne 'Install'){
        if($Action -in 'Check','Uninstall','Disable'){Write-Host '未安装 / Not installed';return}
        throw '请先安装太刀 / Install first.'
    }
    $present=@()
    foreach($slot in $slots){
        $path=Get-KlsChild $gameRoot $slot
        if(!(Test-Path -LiteralPath $path)){continue}
        if(!$old -or (Get-KlsHash $path) -ne $old['bin\'+$slot]){
            if($Action -in 'Uninstall','Disable'){Write-Host "保留其他插件 / Kept another plugin: $path";continue}
            throw "同名文件已被占用，保留原件 / Reserved by another plugin: $path"
        }
        $present+=$slot
    }
    if($Action -eq 'Check'){
        Test-KlsFiles $homeDir $old $true
        if($present.Count -eq 1){throw '插件入口不完整 / Incomplete plugin pair.'}
        if(!$present.Count){Write-Host '太刀已停用 / Disabled'}
        elseif(Select-String -LiteralPath (Get-KlsChild $homeDir 'settings.ini') -Pattern '^\s*Enabled\s*=\s*0\s*$' -Quiet){Write-Host '设置文件中已关闭 / Disabled in settings.ini'}
        else{Write-Host '太刀已启用 / Enabled'}
        Write-Host "$($old.Count) 项文件检查完成 / Package check passed."
        return
    }
    $new=$old
    if($Action -eq 'Install'){
        if($source -eq $homeDir){throw '请从游戏目录外的完整包安装 / Run the separate installer.'}
        $new=Read-KlsData $source $false
        Test-KlsFiles $source $new $false
    }elseif($Action -eq 'Enable'){
        Test-KlsFiles $homeDir $old $true
    }
    $id=[Guid]::NewGuid().ToString('N')
    $stage=Get-KlsChild $gameRoot ("KiwamiLS.stage-"+$id)
    $previous=Get-KlsChild $gameRoot ("KiwamiLS.old-"+$id)
    if((Test-Path -LiteralPath $stage) -or (Test-Path -LiteralPath $previous)){throw 'Staging collision.'}
    $saved=@{}
    $added=@()
    $moved=$false
    $swapped=$false
    $ok=$false
    try{
        if($Action -eq 'Install'){
            $null=[IO.Directory]::CreateDirectory($stage)
            foreach($name in (@($new.Keys)+@($catalog))){
                $dest=Get-KlsChild $stage $name
                $null=[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($dest))
                $from=Get-KlsChild $source $name
                if($old -and $name -eq 'settings.ini'){
                    $settings=Get-KlsChild $homeDir $name
                    if([IO.File]::Exists($settings) -and (Get-KlsHash $settings) -ne $old[$name]){$from=$settings}
                }
                [IO.File]::Copy($from,$dest,$false)
            }
            Test-KlsFiles $stage $new $true
            [IO.File]::WriteAllText((Get-KlsChild $stage $receipt),('KiwamiLS '+(Get-KlsHash (Get-KlsChild $stage $catalog))))
        }
        foreach($slot in $present){
            $path=Get-KlsChild $gameRoot $slot
            $tmp=Get-KlsChild $gameRoot ("KiwamiLS.$id.$slot.tmp")
            if((Get-KlsHash $path) -ne $old['bin\'+$slot]){throw "Plugin changed: $slot"}
            [IO.File]::Move($path,$tmp)
            $saved[$slot]=$tmp
        }
        if($Action -eq 'Install'){
            if($old){[IO.Directory]::Move($homeDir,$previous);$moved=$true}
            [IO.Directory]::Move($stage,$homeDir);$swapped=$true
        }
        if($canActivate){
            foreach($slot in $slots){
                $dst=Get-KlsChild $gameRoot $slot
                $inputFile=Get-KlsChild $homeDir ('bin\'+$slot)
                [IO.File]::Copy($inputFile,$dst,$false)
                $added+=$slot
                if((Get-KlsHash $dst) -ne $new['bin\'+$slot]){throw "Write failed: $slot"}
            }
        }
        $ok=$true
    }finally{
        if(!$ok){
            foreach($slot in $added){
                $dst=Get-KlsChild $gameRoot $slot
                if((Get-KlsHash $dst) -eq $new['bin\'+$slot]){Remove-Item -LiteralPath $dst -Force}
            }
            if($swapped){[IO.Directory]::Move($homeDir,$stage)}
            if($moved){[IO.Directory]::Move($previous,$homeDir)}
            foreach($slot in $saved.Keys){[IO.File]::Move($saved[$slot],(Get-KlsChild $gameRoot $slot))}
            if([IO.Directory]::Exists($stage)){Remove-KlsData $stage $new $false}
        }
    }
    foreach($slot in $saved.Keys){Remove-Item -LiteralPath $saved[$slot] -Force}
    if($moved){Remove-KlsData $previous $old $false}
    if($Action -eq 'Uninstall'){
        Remove-KlsData $homeDir $old $true
        Write-Host '太刀已卸载 / Uninstalled'
    }elseif($Action -eq 'Disable'){Write-Host '太刀已停用，保留设置 / Disabled, settings retained'}
    else{Write-Host '太刀插件已安装并连接 / Installed and linked'}
}
$result=0
try{Invoke-KlsChange}
catch{Write-Host $_.Exception.Message -ForegroundColor Red;$result=1}
if($Interactive -and ![Console]::IsInputRedirected){$null=Read-Host '回车退出 / Press Enter'}
exit $result
