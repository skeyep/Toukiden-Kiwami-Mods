param(
    [Parameter(Mandatory)][string]$GameRoot,
    [string]$WorkDir="$PSScriptRoot\build",
    [string]$FontDir="$env:WINDIR\Fonts",
    [string]$Python
)
# Build from the owner's local game. All generated files stay outside the game.
$ErrorActionPreference='Stop'
$game=(Resolve-Path -LiteralPath $GameRoot).ProviderPath.TrimEnd('\')
$work=[IO.Path]::GetFullPath($WorkDir,(Get-Location).Path).TrimEnd('\')
$fonts=(Resolve-Path -LiteralPath $FontDir).ProviderPath
if(!(Test-Path -LiteralPath "$fonts\ChillKai.ttf" -PathType Leaf)){throw 'Missing ChillKai.ttf. Set -FontDir.'}
if((Get-FileHash -LiteralPath "$game\ToukidenKiwami_tw.exe").Hash -ne '4D63F5B47D0E15A8DC182BCA186DF778CEE1AD4C3AD540B0A9EDC030B298F7B2'){throw 'Expected Steam Build 791838.'}
foreach($d in @($work,$PSScriptRoot)){
    if(($d+'\').StartsWith($game+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Use a build directory outside the game.'}
}
if(Test-Path -LiteralPath $work){
    if((Get-Item -LiteralPath $work -Force).LinkType -or (Get-ChildItem -LiteralPath $work -Force)){throw 'Choose an empty -WorkDir.'}
}
if(Test-Path -LiteralPath "$PSScriptRoot\dist\KiwamiZH-1.0.0-Steam-791838.zip"){throw 'Preserve the previous package before rebuilding.'}
$flags=@('-B','-X','utf8','-u')
if($Python){$Python=(Resolve-Path -LiteralPath $Python).ProviderPath}
else{$Python='py';$flags=@('-3.14')+$flags}
$prior=@($env:KZ_GAME,$env:KZ_TEMP,$env:KZ_FONTS)
try{
    $env:KZ_GAME=$game
    $env:KZ_TEMP=$work
    $env:KZ_FONTS=$fonts
    [void][IO.Directory]::CreateDirectory($work)
    foreach($phase in 'source','build_text','ui','names','lessons','delta','package'){
        Write-Host "[$phase]"
        $extra=@()
        if($phase -eq 'package'){$extra=@('release')}
        & $Python @flags "$PSScriptRoot\tools\$phase.py" @extra
        if($LASTEXITCODE){throw "Failed at $phase"}
    }
}finally{
    $env:KZ_GAME,$env:KZ_TEMP,$env:KZ_FONTS=$prior
}
