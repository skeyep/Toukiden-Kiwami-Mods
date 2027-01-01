[CmdletBinding()]
param(
    [ValidateSet('Install','Check','Disable','Enable','Uninstall','VerifyPackage')][string]$Action='Check',
    [string]$Game,
    [switch]$Interactive
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$source=[IO.Directory]::GetParent($PSScriptRoot).FullName
$own='KiwamiLS' # package identity
$version='0.9.7'
$title='太刀'
$requires='@LOCK_MANIFEST@'
$previousLock=@('211039A143F7666748E57CB85089662D677EB5092141ACFF8045D054905E6D17','F25FDB25FB0B5E98F4A026314271A2864F7B64DBC2FEAF55E67BCBAB2D17B70B','B779835522819DBAC763C28898C09CB48E1CCE19D4CA2BB4EEE6E3CE15E7ECEF')
$shortCacheSword=@('076BB784437A1DA09643585C54526CE196A29B018C232CF2D453D80F1CB0C775','9D409B2AB8EB0C340E20D743BDCA8941F991F8B924A78CB9FDB94FA39CA204C9')
$previousSword=$shortCacheSword+@('71B3DF7A6FE7D1675089F0BE8C53D53F0567CF082D5516F3AA016D2399861FF0')
$exe='ToukidenKiwami_tw.exe'
$exeHash='4d63f5b47d0e15a8dc182bca186df778cee1ad4c3ad540b0a9edc030b298f7b2'
$receipt='tools\installed.txt'
$catalog='tools\files.csv'
$log='session.log'
$main='KiwamiLS.dll'
$proxy='dinput8.dll'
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
function Read-KlsData([string]$Root,[bool]$Installed,[string]$Id) {
    Assert-KlsPlain $Root
    $file=Get-KlsChild $Root $catalog
    $digest=Get-KlsHash $file
    if(!$digest){throw "缺少安装清单 $file"}
    if($Installed) {
        $record=Get-KlsChild $Root $receipt
        if(![IO.File]::Exists($record)){throw "保留已有目录 $Root。没有本模组安装记录。"}
        if([IO.File]::ReadAllText($record).Trim() -ne ($Id+' '+$digest)){throw "安装记录与清单不匹配 $Root"}
    }
    $items=@{}
    $allowed=if($Id -eq 'KiwamiLock'){'^(bin\\dinput8\.dll|tools\\([^\\]+\.cmd|Manage\.ps1)|licenses\\[^\\]+\.txt|README\.md)$'}
        else{'^(bin\\(dinput8|KiwamiLS)\.dll|audio\\katana\.bin|guide\\(zh\\)?(pages\\1[5-9]\.bc3|local\\atlas\.rgba)|manual\\((basic|special)\.png|timing\.html)|motion\\cache\\(standard\\)?(inplace|tracks|facing)\\[0-9]+\.(g2a|bin)|tools\\([^\\]+\.cmd|Manage\.ps1)|licenses\\[^\\]+\.txt|settings\.ini|README\.md)$'}
    foreach($row in Import-Csv -LiteralPath $file -Encoding UTF8) {
        $path=[string]$row.Path
        if($items.ContainsKey($path) -or $row.SHA256 -notmatch '^[a-fA-F0-9]{64}$' -or $path -notmatch $allowed){throw "Invalid entry $path"}
        $null=Get-KlsChild $Root $path
        $items[$path]=$row.SHA256
    }
    $needed=@('tools\Manage.ps1')
    if($Id -eq 'KiwamiLock'){
        $needed+='bin\dinput8.dll'
        # A known 1.0.0 through 1.0.2 installation is eligible for the two-module
        # upgrade transaction. Reject it as a payload or as a 0.9.7 runtime.
        if($own -eq 'KiwamiLS' -and $digest -ne $requires -and
           !($Installed -and $Action -eq 'Install' -and $digest -in $previousLock)){throw '请选择配套的自由锁定 1.0.3。现有文件保持不变。'}
    }else{
        $needed+=@('bin\KiwamiLS.dll','settings.ini','motion\cache\inplace\200.g2a','motion\cache\standard\inplace\200.g2a')
        if(!$Installed -or !$items.ContainsKey('bin\dinput8.dll')){
            if($items.ContainsKey('bin\dinput8.dll')){throw '请使用带独立前置的太刀包。'}
            $needed+=@('manual\basic.png','manual\special.png','manual\timing.html')
            $last=if($Installed -and $digest -in $shortCacheSword){401}else{411}
            foreach($n in 394..$last){$needed+=@("motion\cache\inplace\$n.g2a","motion\cache\standard\inplace\$n.g2a")}
        }
    }
    foreach($key in $needed){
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
function Remove-KlsData([string]$Root,$Items,[bool]$SaveConfig,[string]$Id) {
    $prefix=Get-KlsChild $gameRoot $Id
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
            (Get-Content -LiteralPath $path -TotalCount 1) -notmatch '^\d+ t\d+ f\d+ (KiwamiLS|KiwamiLock) base='){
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
# Inspect only [Mod].Enabled. An explicitly disabled installation must not
# become active just because its old entry DLLs are still on disk.
function Get-KlsEnableData([string]$Root) {
    $ini=Get-KlsChild $Root 'settings.ini'
    if(![IO.File]::Exists($ini)){return}
    $raw=[IO.File]::ReadAllBytes($ini)
    # Use one byte per character for UTF-8 (including BOM) or ANSI. Only
    # the numeric flag is changed. Preserve comments, EOLs and all bindings.
    $code=[Text.Encoding]::GetEncoding(28591)
    if($raw.Length -ge 2 -and $raw[0] -eq 255 -and $raw[1] -eq 254){$code=[Text.Encoding]::Unicode}
    $data=$code.GetString($raw)
    $section=[regex]::Match($data,'(?im)^[ \t]*(?:\uFEFF|\u00EF\u00BB\u00BF)?\[Mod\][ \t]*(?:[;#][^\r\n]*)?\r?\n(?<body>[\s\S]*?)(?=^[ \t]*\[|\z)')
    if(!$section.Success){return}
    $body=$section.Groups['body']
    $flag=[regex]::Match($body.Value,'(?im)^[ \t]*Enabled[ \t]*=[ \t]*(?<off>0)(?=[ \t]*(?:[;#][^\r\n]*)?\r?$)')
    if(!$flag.Success){return}
    $offset=$body.Index+$flag.Groups['off'].Index
    return @{Ini=$ini;Hash=(Get-KlsHash $ini);Bytes=$code.GetBytes($data.Remove($offset,1).Insert($offset,'1'))}
}
function Get-KlsState([string]$Id){
    $dir=Get-KlsChild $gameRoot $Id
    $known=$null
    if(Test-Path -LiteralPath $dir){$known=Read-KlsData $dir $true $Id}
    $legacy=$Id -eq 'KiwamiLS' -and $known -and $known.ContainsKey('bin\dinput8.dll')
    $slots=if($legacy){@($main,$proxy)}elseif($Id -eq 'KiwamiLS'){$main}else{$proxy}
    $live=@()
    foreach($slot in $slots){
        $path=Get-KlsChild $gameRoot $slot
        if(!(Test-Path -LiteralPath $path)){continue}
        if(!$known -or (Get-KlsHash $path) -ne $known['bin\'+$slot]){
            if($Id -eq $own -and $Action -in 'Uninstall','Disable'){
                Write-Host "保留其他插件 $path"
                continue
            }
            throw "同名入口由其他文件占用，已保留 $path"
        }
        $live+=$slot
    }
    if($legacy -and $live.Count -eq 1 -and $Action -notin 'Uninstall','Disable'){
        throw '旧版太刀的两个入口不完整。请检查旧版安装，原件已保留。'
    }
    $flag=$null
    if($known -and $Id -eq 'KiwamiLS' -and $Action -in 'Install','Enable','Check'){$flag=Get-KlsEnableData $dir}
    return @{Id=$Id;Dir=$dir;Files=$known;Live=$live;Legacy=$legacy;On=($live.Count -gt 0);DisabledFlag=$flag}
}
function New-KlsPlan($State,[string]$Mode,[bool]$On,[string]$Payload){
    $id=$State.Id
    $plan=@{Id=$id;Old=$State;Dir=$State.Dir;Mode=$Mode;Payload=$Payload;On=$On;New=$State.Files;
            Stage=(Get-KlsChild $gameRoot "$id.stage-$token");Backup=(Get-KlsChild $gameRoot "$id.old-$token");
            Slot=$(if($id -eq 'KiwamiLS'){$main}else{$proxy});Moved=$false;Swapped=$false;Staged=$false}
    if((Test-Path -LiteralPath $plan.Stage) -or (Test-Path -LiteralPath $plan.Backup)){throw '暂存目录已存在。'}
    if($Mode -eq 'Install'){
        $plan.New=Read-KlsData $Payload $false $id
        Test-KlsFiles $Payload $plan.New $false
        if($State.Files){Test-KlsFiles $State.Dir $State.Files $true}
    }elseif($Mode -in 'Enable','Check'){
        Test-KlsFiles $State.Dir $State.Files $true
    }
    return $plan
}
function Initialize-KlsStage($Plan){
    if($Plan.Mode -ne 'Install'){return}
    $null=[IO.Directory]::CreateDirectory($Plan.Stage)
    $Plan.Staged=$true
    foreach($name in (@($Plan.New.Keys)+@($catalog))){
        $dest=Get-KlsChild $Plan.Stage $name
        $null=[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($dest))
        $from=Get-KlsChild $Plan.Payload $name
        if($Plan.Old.Files -and $name -eq 'settings.ini'){
            $oldSettings=Get-KlsChild $Plan.Dir $name
            if((Get-KlsHash $oldSettings) -ne $Plan.Old.Files[$name]){$from=$oldSettings}
        }
        [IO.File]::Copy($from,$dest,$false)
    }
    Test-KlsFiles $Plan.Stage $Plan.New $true
    $manifest=Get-KlsHash (Get-KlsChild $Plan.Stage $catalog)
    if($manifest -ne (Get-KlsHash (Get-KlsChild $Plan.Payload $catalog))){throw '安装清单在复制时发生变化。'}
    [IO.File]::WriteAllText((Get-KlsChild $Plan.Stage $receipt),($Plan.Id+' '+$manifest))
}
function Move-KlsDirectory([string]$From,[string]$To){
    # Retry only a sharing violation or transient access denial on the same pair
    # of transaction paths. An existing target is never removed or overwritten.
    foreach($path in $From,$To){
        if(([IO.Path]::GetDirectoryName($path) -ne $gameRoot) -or
           ([IO.Path]::GetFileName($path) -notmatch ('^Kiwami(LS|Lock)(\.(stage|old)-'+$token+')?$'))){
            throw "Invalid transaction path $path"
        }
    }
    $delays=@(55,120,260,560,1100,1800)
    for($i=0;;$i++){
        Assert-KlsPlain $From
        Assert-KlsPlain $To
        try{[IO.Directory]::Move($From,$To);return}
        catch{
            $cause=$_.Exception.GetBaseException()
            $code=$cause.HResult -band 65535
            if($code -notin 5,32,33 -or $i -ge $delays.Count -or ![IO.Directory]::Exists($From) -or
               [IO.Directory]::Exists($To) -or [IO.File]::Exists($To)){throw}
            Start-Sleep -Milliseconds $delays[$i]
        }
    }
}
function Set-KlsPlans($Plans){
    $saved=@{}
    $added=@{}
    $configStage=$null
    $ok=$false
    try{
        foreach($plan in $Plans){Initialize-KlsStage $plan}
        # Remove only the exact entries covered by the corresponding receipt.
        foreach($plan in $Plans){
            foreach($slot in $plan.Old.Live){
                $path=Get-KlsChild $gameRoot $slot
                $tmp=Get-KlsChild $gameRoot ("KiwamiLS.$token.$slot.tmp")
                if((Get-KlsHash $path) -ne $plan.Old.Files['bin\'+$slot]){throw "入口已变化 $slot"}
                [IO.File]::Move($path,$tmp)
                $saved[$slot]=$tmp
            }
        }
        foreach($plan in $Plans){
            if($plan.Mode -ne 'Install'){continue}
            if($plan.Old.Files){
                Move-KlsDirectory $plan.Dir $plan.Backup
                $plan.Moved=$true
            }
            Move-KlsDirectory $plan.Stage $plan.Dir
            $plan.Swapped=$true
        }
        foreach($plan in $Plans){
            if(!$plan.On){continue}
            $slot=$plan.Slot
            $dst=Get-KlsChild $gameRoot $slot
            [IO.File]::Copy((Get-KlsChild $plan.Dir ('bin\'+$slot)),$dst,$false)
            $added[$slot]=$plan.New['bin\'+$slot]
            if((Get-KlsHash $dst) -ne $added[$slot]){throw "入口复制失败 $slot"}
        }
        # The explicit Enable command is the only action that edits the flag.
        foreach($plan in $Plans){
            if($plan.Id -ne 'KiwamiLS' -or $plan.Mode -ne 'Enable'){continue}
            $update=$plan.Old.DisabledFlag
            if(!$update){continue}
            $next=Get-KlsChild $plan.Dir ("settings."+$token+".tmp")
            $out=[IO.File]::Open($next,'CreateNew','Write','None')
            $configStage=$next
            try{$out.Write($update.Bytes,0,$update.Bytes.Length)}finally{$out.Dispose()}
            if((Get-KlsHash $update.Ini) -ne $update.Hash){throw '太刀设置已变化，请重新检查。'}
            [IO.File]::Replace($next,$update.Ini,[NullString]::Value)
            $configStage=$null
        }
        $ok=$true
    }finally{
        if(!$ok){
            foreach($slot in $added.Keys){
                $dst=Get-KlsChild $gameRoot $slot
                if((Get-KlsHash $dst) -eq $added[$slot]){Remove-Item -LiteralPath $dst -Force}
            }
            foreach($plan in $Plans){
                if($plan.Swapped){Move-KlsDirectory $plan.Dir $plan.Stage}
                if($plan.Moved){Move-KlsDirectory $plan.Backup $plan.Dir}
            }
            foreach($slot in $saved.Keys){[IO.File]::Move($saved[$slot],(Get-KlsChild $gameRoot $slot))}
            foreach($plan in $Plans){
                if($plan.Staged -and [IO.Directory]::Exists($plan.Stage)){Remove-KlsData $plan.Stage $plan.New $false $plan.Id}
            }
            if($configStage){Remove-Item -LiteralPath $configStage -Force}
        }
    }
    foreach($slot in $saved.Keys){Remove-Item -LiteralPath $saved[$slot] -Force}
    foreach($plan in $Plans){
        if($plan.Moved){Remove-KlsData $plan.Backup $plan.Old.Files $false $plan.Id}
        if($plan.Mode -eq 'Uninstall'){Remove-KlsData $plan.Dir $plan.Old.Files $true $plan.Id}
    }
}
function Invoke-KlsChange {
    if($Action -eq 'VerifyPackage'){
        $payload=Read-KlsData $source $false $own
        Test-KlsFiles $source $payload $false
        if($own -eq 'KiwamiLS'){
            $requiredRoot=Get-KlsChild ([IO.Directory]::GetParent($source).FullName) 'requires\KiwamiLock\data'
            $dep=Read-KlsData $requiredRoot $false 'KiwamiLock'
            Test-KlsFiles $requiredRoot $dep $false
        }
        Write-Host "已验证 $title 安装包 $($payload.Count) 项"
        return
    }
    $gameRoot=Find-KlsGame
    Assert-KlsPlain $gameRoot
    $homeDir=Get-KlsChild $gameRoot $own
    if($gameRoot.Length -gt 172){throw '请使用更短的安装路径。'}
    if(![IO.File]::Exists([IO.Path]::Combine($gameRoot,$exe)) -and ![IO.File]::Exists([IO.Path]::Combine($homeDir,$receipt))){throw "找不到游戏 $gameRoot"}
    $activate=$Action -in 'Install','Enable'
    if($activate -and (Get-KlsHash (Get-KlsChild $gameRoot $exe)) -ne $exeHash){throw '仅支持 Steam 繁中程序 Build 791838。'}
    if($Action -ne 'Check'){
        foreach($proc in Get-Process -Name 'ToukidenKiwami_tw','ToukidenKiwami_ja','ToukidenKiwami_en','ToukidenKiwamiLauncher' -ErrorAction SilentlyContinue){
            if(!$proc.Path -or [IO.Path]::GetDirectoryName($proc.Path) -eq $gameRoot){throw '请先正常退出游戏和启动器。'}
        }
    }
    Write-Host "$title $version    $gameRoot"
    $token=[Guid]::NewGuid().ToString('N')
    $plans=@()
    if(!(Test-Path -LiteralPath $homeDir) -and $Action -notin 'Install','Enable'){
        Write-Host "$title 未安装"
        return
    }
    if($own -eq 'KiwamiLock'){
        if($Action -in 'Install','Enable','Disable','Uninstall'){
            $sword=Get-KlsChild $gameRoot 'KiwamiLS'
            $s=$null
            if(Test-Path -LiteralPath $sword){
                $s=Read-KlsData $sword $true 'KiwamiLS'
                if($Action -eq 'Install' -and (Get-KlsHash (Get-KlsChild $sword $catalog)) -in $previousSword){
                    throw '请直接从太刀 0.9.7 安装包升级。旧版太刀的检查程序只认原来的自由锁定。'
                }
                if($s.ContainsKey('bin\dinput8.dll')){throw '旧版太刀自带锁定入口。请先从 0.9.7 太刀包升级，或卸载旧版太刀。'}
            }
            if($Action -in 'Disable','Uninstall' -and (Test-Path -LiteralPath (Get-KlsChild $gameRoot $main))){
                throw '请先停用太刀，再停用或卸载自由锁定。'
            }
            $plugin=Get-KlsChild $gameRoot $main
            if($activate -and (Test-Path -LiteralPath $plugin) -and (!$s -or (Get-KlsHash $plugin) -ne $s['bin\'+$main])){
                throw '发现来源不明的 KiwamiLS.dll，已保留原件。'
            }
        }
    }
    $state=Get-KlsState $own
    if(!$state.Files -and $Action -ne 'Install'){throw "请先安装$title。"}
    if($state.Legacy -and $Action -ne 'Install'){throw '旧版太刀请使用其自带工具，或从完整的 0.9.7 太刀包升级。'}
    if($Action -eq 'Install'){
        if($source -eq $homeDir){throw '请使用解压后的独立安装包。'}
        if($state.Files -and (!$state.On -or $state.DisabledFlag)){$activate=$false}
    }
    # Only a sword installation or activation may request a dependency.
    # Never take down the camera when disabling or uninstalling the sword.
    if($own -eq 'KiwamiLS' -and ($Action -in 'Install','Enable' -or ($Action -eq 'Check' -and $state.On))){
        $camera='KiwamiLock'
        $folder=Get-KlsChild $gameRoot $camera
        if($state.Legacy){
            if(Test-Path -LiteralPath $folder){throw '旧版太刀和自由锁定目录同时存在，已保留两者。'}
            # The legacy plan owns the old dinput8 slot until both payloads
            # have been verified and the single transaction commits.
            $dep=@{Id=$camera;Dir=$folder;Files=$null;Live=@();Legacy=$false;On=$false}
        }else{$dep=Get-KlsState $camera}
        $replacing=$dep.Files -and $Action -eq 'Install' -and (Get-KlsHash (Get-KlsChild $dep.Dir $catalog)) -in $previousLock
        if(!$dep.Files -or $replacing){
            if($Action -ne 'Install'){throw '请先安装前置模组「自由锁定」1.0.3。'}
            $requiredRoot=Get-KlsChild ([IO.Directory]::GetParent($source).FullName) 'requires\KiwamiLock\data'
            $plans+=New-KlsPlan $dep 'Install' ($activate -or $dep.On) $requiredRoot
            if($replacing){Write-Host '将一并更新自由锁定至 1.0.3。'}
            else{Write-Host '将一并安装自由锁定 1.0.3。'}
        }else{
            Test-KlsFiles $dep.Dir $dep.Files $true
            if(!$dep.On -and $Action -eq 'Check'){throw '自由锁定已停用，请先启用。'}
            if(!$dep.On -and $activate){
                $plans+=New-KlsPlan $dep 'Enable' $true ''
                Write-Host '将同时启用自由锁定。'
            }
        }
    }
    if($Action -eq 'Check'){
        Test-KlsFiles $state.Dir $state.Files $true
        if(!$state.On){Write-Host "$title 已停用"}
        elseif($state.DisabledFlag){Write-Host '太刀已在设置中关闭。'}
        else{Write-Host "$title 已启用"}
        Write-Host "$($state.Files.Count) 项文件检查完成。"
        return
    }
    $plans+=New-KlsPlan $state $Action $activate $source
    Set-KlsPlans $plans
    if($Action -eq 'Uninstall'){Write-Host "$title 已卸载。"}
    elseif(!$activate){Write-Host "$title 已停用，保留设置。"}
    else{Write-Host "$title 已安装，入口已启用。"}
}
$result=0
try{Invoke-KlsChange}
catch{Write-Host $_.Exception.Message -ForegroundColor Red;$result=1}
if($Interactive -and ![Console]::IsInputRedirected){$null=Read-Host '回车退出 / Press Enter'}
exit $result
