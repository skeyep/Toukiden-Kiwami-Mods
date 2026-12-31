param(
    [Parameter(Mandatory)][string]$Sandbox,
    [Parameter(Mandatory)][string]$GameRoot,
    [string]$BuildDir="$PSScriptRoot\..\build",
    [Parameter(Mandatory)][string]$Package
)
# Only test folders created by this call. No third-party command or installer is run.
$ErrorActionPreference='Stop'
$test=Join-Path ([IO.Path]::GetFullPath($Sandbox)) ('switch-'+[guid]::NewGuid().ToString('N'))
if(Test-Path -LiteralPath $test){throw 'Need a fresh workspace'}
[void][IO.Directory]::CreateDirectory($test)
$GameRoot=[IO.Path]::GetFullPath($GameRoot)
function Get-Inventory([string]$Root){
    $result=@{}
    foreach($item in Get-ChildItem -LiteralPath $Root -Force -Recurse){
        if($item.Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Unexpected fixture link'}
        $rel=[IO.Path]::GetRelativePath($Root,$item.FullName)
        $result[$rel]=if($item.PSIsContainer){'directory'}else{(Get-FileHash -LiteralPath $item.FullName).Hash}
    }
    return $result
}
function Assert-Identical([string]$Root,[hashtable]$Expected,[string]$Step){
    $result=Get-Inventory $Root
    if($result.Count -ne $Expected.Count){throw "Unexpected file count $Step. $($result.Keys)"}
    foreach($key in $Expected.Keys){if($Expected[$key] -ne $result[$key]){throw "Changed file $key after $Step"}}
}
function Copy-Probe([string]$Path,[string]$Rel){
    $dest=[IO.Path]::GetFullPath((Join-Path $lab $Rel))
    if(!$dest.StartsWith($lab+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Invalid destination'}
    [void][IO.Directory]::CreateDirectory((Split-Path -Parent $dest))
    [IO.File]::Copy($Path,$dest,$false)
}
function Remove-Probe([string]$Rel){
    $path=[IO.Path]::GetFullPath((Join-Path $lab $Rel))
    if(!$path.StartsWith($lab+'\',[StringComparison]::OrdinalIgnoreCase) -or
       !$lab.StartsWith($test+'\',[StringComparison]::OrdinalIgnoreCase) -or
       (Resolve-Path -LiteralPath $path).ProviderPath -ne $path -or (Get-Item -LiteralPath $path).LinkType){throw 'Bad fixture'}
    if(Test-Path -LiteralPath $path -PathType Container){[IO.Directory]::Delete($path,$false)}
    else{Remove-Item -LiteralPath $path}
}
function Invoke-Manager([string]$Command){
    & "$lab\KiwamiHits\tools\manage.ps1" $Command -Unattended 6>$null
}
function Initialize-Lab([string]$Name){
    $script:lab=Join-Path $test $Name
    $script:kit=Join-Path $lab 'KiwamiHits'
    $script:dll=Join-Path $lab 'D3DCompiler_43.dll'
    [void][IO.Directory]::CreateDirectory($lab)
    Copy-Probe "$GameRoot\ToukidenKiwami_tw.exe" 'ToukidenKiwami_tw.exe'
    # Synthetic stand-ins only. Never read actual saves or other projects.
    [IO.File]::WriteAllText("$lab\LINKDATA0.IDX","original index sentinel")
    foreach($locale in 'Savedata','Savedata_TW','Savedata_JP'){
        [void][IO.Directory]::CreateDirectory("$lab\profile\$locale")
        [IO.File]::WriteAllText("$lab\profile\$locale\DATASYS.BIN","profile sentinel $locale")
    }
    [IO.File]::WriteAllText("$lab\settings.ini","[Keyboard] custom mapping sentinel")
    [IO.File]::WriteAllText("$lab\controller.cfg","offline pad layout sentinel")
}
$fixtures=@{
    L=@{'dinput8.dll'='fixture loader';'KiwamiLS\settings.ini'='fixture preferences';'KiwamiLS\KiwamiLS.dll'='fixture plugin'}
    Z=@{'KiwamiZH\LINKDATA0.IDX'='fixture index 0';'KiwamiZH\LINKDATA3.IDX'='fixture index 3'}
}
$payload=(Get-FileHash -LiteralPath "$BuildDir\D3DCompiler_43.dll").Hash
foreach($order in 'HLZ','HZL','LHZ','LZH','ZHL','ZLH'){
    Initialize-Lab $order
    $original=Get-Inventory $lab
    $expected=$original.Clone()
    foreach($key in $order.ToCharArray()){
        $component=[string]$key
        if($component -eq 'H'){
            Expand-Archive -LiteralPath $Package -DestinationPath $lab
            Invoke-Manager Enable
            if((Get-FileHash -LiteralPath $dll).Hash -ne $payload){throw 'Install mismatch'}
            $expected['KiwamiHits']='directory'
            $expected['D3DCompiler_43.dll']=$payload
            $kh=Get-Inventory $kit
            foreach($rel in $kh.Keys){$expected['KiwamiHits\'+$rel]=$kh[$rel]}
        }else{
            foreach($pair in $fixtures[$component].GetEnumerator()){
                $inputFile=Join-Path $test ([guid]::NewGuid().ToString('N')+'.txt')
                [IO.File]::WriteAllText($inputFile,$pair.Value)
                Copy-Probe $inputFile $pair.Key
                $dir=Split-Path -Parent $pair.Key
                if($dir){$expected[$dir]='directory'}
                $expected[$pair.Key]=(Get-FileHash -LiteralPath $inputFile).Hash
            }
        }
        Assert-Identical $lab $expected "$order +$component"
    }
    Invoke-Manager Enable
    Invoke-Manager Check
    Invoke-Manager Disable
    Invoke-Manager Disable
    $expected.Remove('D3DCompiler_43.dll')
    Assert-Identical $lab $expected "$order off"
    Invoke-Manager Enable
    $expected['D3DCompiler_43.dll']=$payload
    Assert-Identical $lab $expected "$order on"
    foreach($key in $order.ToCharArray()){
        $component=[string]$key
        if($component -eq 'H'){
            Invoke-Manager Uninstall
            $expected.Remove('D3DCompiler_43.dll')
            $expected.Remove('KiwamiHits')
            foreach($rel in $kh.Keys){$expected.Remove('KiwamiHits\'+$rel)}
        }else{
            foreach($rel in $fixtures[$component].Keys){
                Remove-Probe $rel
                $expected.Remove($rel)
            }
            $dir=if($component -eq 'L'){'KiwamiLS'}else{'KiwamiZH'}
            Remove-Probe $dir
            $expected.Remove($dir)
        }
        Assert-Identical $lab $expected "$order -$component"
        if(Test-Path -LiteralPath $kit){Invoke-Manager Check}
    }
    Assert-Identical $lab $original "$order final"
    "Pass $order add/remove. Exact tree + SHA256 after every change, including H off/on."
}
'Order test H=packaged KiwamiHits, L=isolated sword fixture, Z=separate resource fixture. All six passed.'
'Unchanged keys, presets and three synthetic profiles. No other mod, installer or save is read.'

Initialize-Lab 'conflict'
[IO.File]::WriteAllText($dll,'Unrelated provider in this test.')
$foreign=Get-Inventory $lab
Expand-Archive -LiteralPath $Package -DestinationPath $lab
foreach($op in 'Enable','Disable','Check'){
    $blocked=$false
    try{Invoke-Manager $op}catch{if($_.Exception.Message -like 'Conflict.*'){$blocked=$true}else{throw}}
    if(!$blocked -or (Get-FileHash -LiteralPath $dll).Hash -ne $foreign['D3DCompiler_43.dll'] -or
       (Test-Path -LiteralPath "$kit\settings.ini")){throw "Conflict handling $op"}
}
Invoke-Manager Uninstall 3>$null
Assert-Identical $lab $foreign 'foreign unchanged on uninstall'
'Other DLL preserved through install refusal, check, disable and package removal.'
Initialize-Lab 'edits'
Expand-Archive -LiteralPath $Package -DestinationPath $lab
Invoke-Manager Enable
[IO.File]::WriteAllText("$kit\notes.txt","extra")
[IO.File]::AppendAllText("$kit\README.md","custom")
$before=Get-Inventory $lab
Invoke-Manager Uninstall 3>$null
@($before.Keys)|ForEach-Object {
    if(($_ -like 'KiwamiHits\*' -and $_ -notin 'KiwamiHits\notes.txt','KiwamiHits\README.md') -or $_ -eq 'D3DCompiler_43.dll'){$before.Remove($_)}
}
Assert-Identical $lab $before 'added and edited files'
'Additional files and edited README preserved.'
Initialize-Lab 'invalid'
Expand-Archive -LiteralPath $Package -DestinationPath $lab
Invoke-Manager Enable
[IO.File]::AppendAllText("$kit\bin\files.sha256",('0'*64)+'  ..\settings.ini')
$before=Get-Inventory $lab
$blocked=$false
try{Invoke-Manager Uninstall}catch{if($_.Exception.Message -like 'Invalid file list.*'){$blocked=$true}else{throw}}
if(!$blocked){throw 'Rejected file list expected'}
Assert-Identical $lab $before 'invalid package list'
'Invalid package list rejected before any change.'
