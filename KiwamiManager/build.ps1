param(
    [string]$Packages,
    [string]$OutputDir="$PSScriptRoot\dist",
    [switch]$BuildOnly
)
# PowerShell 7. Compile the native desktop UI and package only explicit release files.
$ErrorActionPreference='Stop'
$msbuild=Get-Command MSBuild.exe -ErrorAction SilentlyContinue
if($msbuild){$compiler=$msbuild.Source}
else{
    $vswhere=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
    $compiler=& $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find 'MSBuild\Current\Bin\MSBuild.exe' | Select-Object -First 1
}
if(!$compiler){throw 'MSBuild and .NET Framework 4.8 targeting pack required.'}
& $compiler "$PSScriptRoot\KiwamiManager.csproj" /t:Rebuild /p:Configuration=Release /m:1 /nologo /verbosity:minimal
if($LASTEXITCODE){throw 'KiwamiManager build failed.'}
$exe=Get-Item -LiteralPath "$PSScriptRoot\build\bin\KiwamiManager.exe"
if($BuildOnly){return}
$OutputDir=[IO.Path]::GetFullPath($OutputDir,(Get-Location).Path)
[void][IO.Directory]::CreateDirectory($OutputDir)
$version=$exe.VersionInfo.FileVersionRaw.ToString(3)
$members=[ordered]@{
    'KiwamiManager.exe'=$exe.FullName
    'README.txt'="$PSScriptRoot\README.txt"
    'licenses/MaShanZheng-OFL.txt'="$PSScriptRoot\fonts\OFL.txt"
}
function New-ManagerZip([string]$Suffix){
    $path=Join-Path $OutputDir "KiwamiManager-$version$Suffix.zip"
    if(Test-Path -LiteralPath $path){throw "Preserve previous release. Choose another -OutputDir. $path"}
    $tmp="$path.$([guid]::NewGuid().ToString('N')).tmp"
    try{
        $zip=[IO.Compression.ZipFile]::Open($tmp,[IO.Compression.ZipArchiveMode]::Create,[Text.Encoding]::UTF8)
        try{
            foreach($item in $members.GetEnumerator()){
                $compression=if($item.Key.EndsWith('.zip')){[IO.Compression.CompressionLevel]::NoCompression}else{[IO.Compression.CompressionLevel]::Optimal}
                [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip,$item.Value,"KiwamiManager/$($item.Key)",$compression)
            }
        }finally{$zip.Dispose()}
        $check=[IO.Compression.ZipFile]::OpenRead($tmp)
        try{
            if($check.Entries.Count -ne $members.Count){throw 'Package file count mismatch'}
            foreach($item in $members.GetEnumerator()){
                $stream=$check.GetEntry("KiwamiManager/$($item.Key)").Open()
                try{$sha=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($stream))}finally{$stream.Dispose()}
                if($sha -ne (Get-FileHash -LiteralPath $item.Value).Hash){throw "Mismatched $($item.Key)"}
            }
        }finally{$check.Dispose()}
        [IO.File]::Move($tmp,$path)
        "$([IO.Path]::GetFileName($path))  $((Get-FileHash -LiteralPath $path).Hash)"
    }finally{if(Test-Path -LiteralPath $tmp -PathType Leaf){Remove-Item -LiteralPath $tmp}}
}
New-ManagerZip ''
if($Packages) {
    $dir=(Resolve-Path -LiteralPath $Packages).ProviderPath
    [void][Reflection.Assembly]::Load([IO.File]::ReadAllBytes($exe.FullName))
    foreach($mod in [KiwamiManager.Modules]::All){
        if(!$mod.Digest -or $mod.Id -eq 'Kiwami60'){continue}
        $zip=Join-Path $dir $mod.Archive
        if((Get-FileHash -LiteralPath $zip).Hash -cne $mod.Digest){throw "Expected release package $($mod.Archive)"}
        $members.Add("packages/$($mod.Archive)",$zip)
    }
    New-ManagerZip '-Full'
}
