param(
    [switch]$SkipAtlas,
    [string]$Output="$PSScriptRoot\build",
    [string]$Python,
    [string]$ChineseFont,
    [string]$DigitFont
)
$ErrorActionPreference='Stop'
. "$PSScriptRoot\tools\msvc.ps1"
$Output=[System.IO.Path]::GetFullPath($Output,(Get-Location).Path)
[void][IO.Directory]::CreateDirectory($Output)
# Resolve optional paths from the caller's directory before entering the build tree.
$pythonArgs=@('-B','-X','utf8',"$srcRoot\tools\glyphs.py",'--output',$Output)
if($ChineseFont){$pythonArgs+=@('--cn',(Resolve-Path -LiteralPath $ChineseFont).ProviderPath)}
if($DigitFont){$pythonArgs+=@('--digits',(Resolve-Path -LiteralPath $DigitFont).ProviderPath)}
if($Python){$Python=(Resolve-Path -LiteralPath $Python).ProviderPath}
else{$Python='py'; $pythonArgs=@('-3.14')+$pythonArgs}
Push-Location -LiteralPath $Output
try{
    if(!$SkipAtlas -or !(Test-Path -LiteralPath '.\glyphs.bin') -or !(Test-Path -LiteralPath '.\glyphs.inc')){
        & $Python @pythonArgs
        if($LASTEXITCODE){throw 'Cannot create glyph atlas'}
    }
    $inc=Get-Content -LiteralPath '.\glyphs.inc' -Raw -Encoding ascii
    if($inc -notmatch 'sheetWidth=(\d+),sheetHeight=(\d+), cellSize=(\d+)'){throw 'Bad glyph dimensions'}
    $defs=@('/D',"SHEETW=$($Matches[1]).0",'/D',"SHEETH=$($Matches[2]).0",'/D',"ROWS=$([int]$Matches[2]/[int]$Matches[3]).0")
    & fxc.exe /nologo /O3 /T vs_4_0 /E vs @defs /Fh kh_vs.h /Vn KHVertex "$srcRoot\src\hits.hlsl"
    if($LASTEXITCODE){throw 'VS compilation failed'}
    & fxc.exe /nologo /O3 /T ps_4_0 /E ps @defs /Fh kh_ps.h /Vn KHPixel "$srcRoot\src\hits.hlsl"
    if($LASTEXITCODE){throw 'PS compilation failed'}
    & rc.exe /nologo /I "$Output" /fo metadata.res "$srcRoot\src\metadata.rc"
    if($LASTEXITCODE){throw 'Resource compile failed'}
    Build-MinHookLibrary
    $extra=@()
    $linkFlags=@()
    $name='D3DCompiler_43'
    & ml64.exe /nologo /c /Fo"forward.obj" "$srcRoot\src\bootstrap.asm"
    if($LASTEXITCODE){throw 'Export compilation failed'}
    $extra+=@("$srcRoot\src\bootstrap.cpp",'forward.obj')
    $linkFlags+="/def:$srcRoot\src\bootstrap.def"
    & cl.exe @opts /LD "/I$Output" "$srcRoot\src\plugin.cpp" @extra metadata.res minhook.lib "/Fe:$name.dll" /link /incremental:no /opt:ref /opt:icf /dynamicbase /nxcompat @linkFlags
    if($LASTEXITCODE){throw 'Plugin build failed'}
    Get-Item -LiteralPath ".\$name.dll" | Select-Object FullName,Length
}finally{ Pop-Location }
