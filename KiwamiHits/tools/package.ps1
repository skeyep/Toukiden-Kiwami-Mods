param(
    [string]$OutFile,
    [string]$BuildDir="$PSScriptRoot\..\build"
)
# Build the player ZIP from the tested DLL and the installer's allowlist only.
# Never write to the source tree's bin directory or the game.
$ErrorActionPreference='Stop'
$base=Split-Path -Parent $PSScriptRoot
$BuildDir=[IO.Path]::GetFullPath($BuildDir,(Get-Location).Path)
$files=@(& "$base\tools\manage.ps1" Contents)
$dll='bin\D3DCompiler_43.dll'
$hashFile='bin\KiwamiHits.sha256'
$payload=Get-Item -LiteralPath (Join-Path $BuildDir 'D3DCompiler_43.dll')
$version=$payload.VersionInfo.ProductVersion
if($payload.VersionInfo.InternalName -cne 'KiwamiHits' -or $version -notmatch '^\d+\.\d+\.\d+$'){
    throw 'Expected a KiwamiHits build. Check -BuildDir.'
}
if($BuildDir -eq [IO.Path]::GetFullPath("$base\bin")){
    $expected=(Get-Content -LiteralPath "$base\bin\KiwamiHits.sha256" -Raw -Encoding ascii).Trim()
    if((Get-FileHash -LiteralPath $payload.FullName).Hash -ne $expected){throw 'Unverified archived DLL'}
}
if(!$OutFile){$OutFile="$base\dist\KiwamiHits-$version.zip"}
$OutFile=[IO.Path]::GetFullPath($OutFile,(Get-Location).Path)
if(Test-Path -LiteralPath $OutFile){throw 'Choose a new filename to preserve the previous package.'}
[void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($OutFile))
$utf8=[Text.UTF8Encoding]::new($false)
$items=[ordered]@{}
function Get-ByteHash([byte[]]$Bytes){
    [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($Bytes))
}
$binary=[IO.File]::ReadAllBytes($payload.FullName)
$newline=[Environment]::NewLine
foreach($name in $files){
    if($name -eq $dll){$items[$name]=$binary}
    elseif($name -eq $hashFile){$items[$name]=$utf8.GetBytes((Get-ByteHash $binary)+$newline)}
    else{$items[$name]=[IO.File]::ReadAllBytes((Join-Path $base $name))}
}
$rows=foreach($name in $files){"$(Get-ByteHash $items[$name])  $name"}
$items['bin\files.sha256']=$utf8.GetBytes(($rows -join $newline)+$newline)
$pending=$OutFile+'.'+[guid]::NewGuid().ToString('N')+'.tmp'
try {
    $zip=[IO.Compression.ZipFile]::Open($pending,[IO.Compression.ZipArchiveMode]::Create,[Text.Encoding]::UTF8)
    try {
        foreach($name in $items.Keys){
            $entry=$zip.CreateEntry(('KiwamiHits/'+$name.Replace('\','/')),[IO.Compression.CompressionLevel]::Optimal)
            $stream=$entry.Open()
            try {$stream.Write($items[$name],0,$items[$name].Length)} finally {$stream.Dispose()}
        }
    } finally {$zip.Dispose()}
    [IO.File]::Move($pending,$OutFile)
} finally {
    if(Test-Path -LiteralPath $pending -PathType Leaf){Remove-Item -LiteralPath $pending}
}
$info=Get-Item -LiteralPath $OutFile
"Packaged $($items.Count) files, version $version, $($info.Length) bytes"
Get-FileHash -LiteralPath $OutFile | Format-List Path,Hash
