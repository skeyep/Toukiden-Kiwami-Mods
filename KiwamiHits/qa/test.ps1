param(
    [string]$Output="$PSScriptRoot\..\build",
    [switch]$SkipBuild,
    [string]$GameRoot,
    [string]$SwordRoot,
    [string]$Python,
    [string]$ChineseFont,
    [string]$DigitFont
)
$ErrorActionPreference = 'Stop'
$Output = [System.IO.Path]::GetFullPath($Output,(Get-Location).Path)
. "$PSScriptRoot\..\tools\msvc.ps1"
$pythonCommand='py'
$flags=@('-3.14','-B','-X','utf8')
if($Python){
    $pythonCommand=(Resolve-Path -LiteralPath $Python).ProviderPath
    $flags=@('-B','-X','utf8')
}
if($GameRoot){
    & $pythonCommand @flags "$srcRoot\names\generate_names.py" --game "$GameRoot"
    if ($LASTEXITCODE) {throw 'Name verification failed'}
}
& $pythonCommand @flags "$srcRoot\qa\check_captures.py" --samples
if($LASTEXITCODE){throw 'Sample regression failed'}
if($SwordRoot){
    $SwordRoot=(Resolve-Path -LiteralPath $SwordRoot).ProviderPath
    if(Test-Path -LiteralPath "$SwordRoot\combat\attacks.csv"){
        & $pythonCommand @flags "$srcRoot\qa\check_longsword.py" --sword "$SwordRoot"
        if($LASTEXITCODE){throw 'Motion labels or grip variants changed'}
    }
}
if (!$SkipBuild) {
    & "$srcRoot\build.ps1" -Output $Output -Python $Python -ChineseFont $ChineseFont -DigitFont $DigitFont
}
Push-Location -LiteralPath $Output
try {
    foreach($src in @('names\test_names.cpp','camera\test_projection.cpp','qa\test_main.cpp','qa\test_gpu.cpp')) {
        $name = [IO.Path]::GetFileNameWithoutExtension($src)
        & cl.exe @opts /WX "/I$Output" "$srcRoot\$src" "/Fe:$name.exe" d3d11.lib
        if ($LASTEXITCODE) {throw "Compile failure in $src"}
        & ".\$name.exe"
        if ($LASTEXITCODE) {throw "$name exit $LASTEXITCODE"}
    }
    if($SwordRoot){
        & cl.exe @opts /WX "$srcRoot\qa\test_sword_cache.cpp" /Fe:test_sword_cache.exe
        if($LASTEXITCODE){throw 'Compile motion lookup tests'}
        & '.\test_sword_cache.exe' "$SwordRoot\motion\cache"
        if($LASTEXITCODE){throw 'Native motion lookup regression'}
    }
} finally { Pop-Location }
