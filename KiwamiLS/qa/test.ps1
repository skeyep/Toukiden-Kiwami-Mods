#requires -Version 7.0
[CmdletBinding()]
param([string]$Data)
$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$out=Join-Path $project 'build\test'
[void][IO.Directory]::CreateDirectory($out)
if($Data){
    $Data=(Resolve-Path -LiteralPath $Data).ProviderPath
    if(!(Test-Path -LiteralPath "$Data\motion\cache\tracks\200.bin")){throw 'Use the data folder of the original release ZIP.'}
}
if(!$env:VCToolsInstallDir -or $env:VSCMD_ARG_TGT_ARCH -ne 'x64'){
    $vswhere=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
    $vsroot=& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if(!$vsroot){throw 'Visual Studio x64 toolchain required.'}
    & "$vsroot\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null
}
function Build-LsTest([string]$Unit,[switch]$WithCombat){
    $name=Split-Path -LeafBase $Unit
    $pieces=@((Join-Path $project $Unit))
    if($WithCombat){$pieces+=Join-Path $project 'combat\combat.cpp'}
    & cl.exe /nologo /std:c++17 /W4 /O2 /utf-8 /MT /EHsc /DNOMINMAX /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN "/I$project" "/I$project\runtime" @pieces "/Fe:$name.exe" /link user32.lib advapi32.lib shell32.lib ole32.lib dxguid.lib gdi32.lib
    if($LASTEXITCODE){throw "Failed to build $Unit"}
}
function Invoke-LsTest([string]$Name,[string[]]$Arguments=@()){
    & "$out\$Name.exe" @Arguments
    if($LASTEXITCODE){throw "Failed $Name"}
}
Push-Location -LiteralPath $out
try {
    foreach($unit in @('qa\input_test','qa\lock_test','qa\lock_test','combat\test_release','hostcombat\test_types','hostcombat\test_battle',
        'guide\test_lesson','motion\test_facing','motion\test_weapon','motion\test_handoff','combat\test_combat')){
        Build-LsTest "$unit.cpp" -WithCombat:($unit -eq 'combat\test_combat')
        Invoke-LsTest (Split-Path -Leaf $unit)
    }
    Build-LsTest 'qa\stock_meter.cpp' -WithCombat
    Invoke-LsTest 'stock_meter'
    Build-LsTest 'combat\test_hints.cpp' -WithCombat
    Invoke-LsTest 'test_hints' @('hints.csv','panel.trace')
    & py -3.14 -B -X utf8 "$project\combat\compare_guide.py" 'hints.csv' 'guide-vs-input.csv' --check
    if($LASTEXITCODE){throw 'Unexpected controller hints'}
    & py -3.14 -B -X utf8 "$project\manual\make_windows.py" --trace "$out\panel.trace" --check
    if($LASTEXITCODE){throw 'Timing chart differs from combat output'}
    & py -3.14 -B -X utf8 "$project\manual\check_windows.py"
    if($LASTEXITCODE){throw 'Timing chart scenario regression'}
    if($Data){
        Build-LsTest 'motion\test_turn.cpp'
        Build-LsTest 'motion\test_stride.cpp'
        Build-LsTest 'motion\test_roll096.cpp' -WithCombat
        Build-LsTest 'qa\play091.cpp' -WithCombat
        Build-LsTest 'motion\test_playback.cpp' -WithCombat
        Build-LsTest 'guide\test_atlas.cpp'
        Build-LsTest 'combat\test_vault.cpp' -WithCombat
        Push-Location -LiteralPath "$Data\motion"
        try {
            Invoke-LsTest 'test_turn'
            Invoke-LsTest 'test_stride'
            Invoke-LsTest 'test_roll096'
            Invoke-LsTest 'play091' @($Data,"$out\playback.csv")
            Invoke-LsTest 'test_playback'
            Invoke-LsTest 'test_atlas' @("$out\atlas-check.rgba")
            Invoke-LsTest 'test_vault' @("$Data\motion\cache\tracks",'--compare') > "$out\vault.csv"
        }finally{Pop-Location}
    }
    Write-Host 'Input, combat, motion, guide, timing and host tests passed.'
} finally { Pop-Location }
