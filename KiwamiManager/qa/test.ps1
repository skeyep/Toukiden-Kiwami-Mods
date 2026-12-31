param(
    [string]$Packages,
    [string]$GameRoot,
    [string]$WorkDir
)
# With no parameters, build the app and test settings parsing. Integration tests are opt-in
# and work only in a new test-game subdirectory, with no Steam DLL or actual player profile.
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$ms=Get-Command MSBuild.exe -ErrorAction SilentlyContinue
if($ms){$bin=Split-Path -Parent $ms.Source}
else{
    $vswhere=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
    $bin=Split-Path -Parent (& $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find 'MSBuild\Current\Bin\MSBuild.exe' | Select-Object -First 1)
}
if((Split-Path -Leaf $bin) -eq 'amd64'){$bin=Split-Path -Parent $bin}
$compiler=Join-Path $bin 'Roslyn\csc.exe'
$wpf="$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\WPF"
$refs=@('PresentationCore','PresentationFramework','WindowsBase','UIAutomationProvider','UIAutomationTypes') | ForEach-Object {"/r:$wpf\$_.dll"}
$isolated=$Packages -or $GameRoot -or $WorkDir
if($isolated){
    if(!$GameRoot -or !$Packages -or !$WorkDir){throw 'Integration requires -GameRoot, -Packages and a new -WorkDir.'}
    $game=(Resolve-Path -LiteralPath $GameRoot).ProviderPath.TrimEnd('\')
    $pkgs=(Resolve-Path -LiteralPath $Packages).ProviderPath
    $out=[IO.Path]::GetFullPath($WorkDir,(Get-Location).Path)
    if((Test-Path -LiteralPath $out) -or ($out+'\').StartsWith($game+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'New workspace outside the game required.'}
    if((Get-FileHash -LiteralPath "$game\ToukidenKiwami_tw.exe").Hash -ne '4D63F5B47D0E15A8DC182BCA186DF778CEE1AD4C3AD540B0A9EDC030B298F7B2'){throw 'Wrong Steam build'}
    if([IO.DriveInfo]::new([IO.Path]::GetPathRoot($out)).AvailableFreeSpace -lt 26GB){throw '26 GiB of free space required.'}
}else{$out="$root\build\test"}
[void][IO.Directory]::CreateDirectory($out)
& "$root\build.ps1" -BuildOnly
$flags=@('/nologo','/utf8output','/codepage:65001','/platform:x64','/langversion:7.3','/optimize+','/warnaserror+')
& $compiler @flags /r:System.IO.Compression.dll "/out:$out\Lifecycle.exe" "$root\Game.cs" "$root\Launch.cs" "$root\Modules.cs" "$root\Longsword.cs" "$root\Packages.cs" "$root\HitSettings.cs" "$root\qa\Lifecycle.cs"
if($LASTEXITCODE){throw 'Lifecycle test build failed'}
& "$out\Lifecycle.exe" settings
if($LASTEXITCODE){throw 'Settings check failed'}
if(!$isolated){return}
$sword=(& "$PSScriptRoot\read_sword.ps1" -Archive "$pkgs\KiwamiLS-0.9.0.zip" -Verify).ReleaseFile
[IO.File]::Copy("$root\build\bin\KiwamiManager.exe","$out\KiwamiManager.exe",$false)
& $compiler @flags /r:System.Xaml.dll @refs "/r:$out\KiwamiManager.exe" "/out:$out\WindowChecks.exe" "$root\qa\WindowChecks.cs"
if($LASTEXITCODE){throw 'Window check build failed'}
$small=Join-Path $out 'quick\test-game'
[void][IO.Directory]::CreateDirectory($small)
[IO.File]::Copy("$game\ToukidenKiwami_tw.exe","$small\ToukidenKiwami_tw.exe",$false)
[IO.File]::Copy("$game\ToukidenKiwamiLauncher.exe","$small\ToukidenKiwamiLauncher.exe",$false)
[IO.File]::WriteAllText("$small\controller.ini","fixture, preserve: mapping")
[IO.File]::WriteAllText("$small\unrelated.txt","fixture, preserve: extra user content")
& "$out\Lifecycle.exe" $small sword "$pkgs\$sword"
if($LASTEXITCODE){throw 'Independent sword operation failed'}
& "$PSScriptRoot\steam.ps1" -WorkDir $out
foreach($v in '1.0.2','1.0.3'){
    $old="$pkgs\KiwamiHits-$v.zip"
    if(!(Test-Path -LiteralPath $old)){continue}
    & "$out\Lifecycle.exe" $small updates $old "$pkgs\KiwamiHits-1.0.4.zip"
    if($LASTEXITCODE){throw 'Update test failed'}
    & "$out\Lifecycle.exe" $small previous $old
    if($LASTEXITCODE){throw 'Previous version setup failed'}
    & "$out\WindowChecks.exe" $small "$out\ui-update-$v" update $pkgs
    if($LASTEXITCODE){throw 'Update window test failed'}
}
$fixture=Join-Path $out 'test-game'
$files=@('ToukidenKiwami_tw.exe','ToukidenKiwamiLauncher.exe','data\dx11\sound\BGM.g1l')
foreach($n in 0..3){$files+=@("LINKDATA$n.BIN","LINKDATA$n.IDX")}
foreach($n in 0..70){$files+=('movie\movie{0:000}.wmv' -f $n)}
foreach($n in 0,2,40,52,69,70){$files+=('movie_TW\movie{0:000}.wmv' -f $n)}
foreach($rel in $files){
    $dest=Join-Path $fixture $rel
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($dest))
    [IO.File]::Copy((Join-Path $game $rel),$dest,$false)
}
[IO.File]::WriteAllText("$fixture\controller.ini","fixture, preserve: mapping")
[IO.File]::WriteAllText("$fixture\unrelated.txt","fixture, preserve: extra user content")
& "$out\Lifecycle.exe" $fixture install "$pkgs\KiwamiHits-1.0.4.zip" "$pkgs\KiwamiZH-1.0.0-Steam-791838.zip" "$pkgs\$sword"
if($LASTEXITCODE){throw 'Installation check failed'}
& "$out\WindowChecks.exe" $fixture "$out\ui" active
if($LASTEXITCODE){throw 'Window test failed'}
& "$out\WindowChecks.exe" $fixture "$out\ui" imports $pkgs
if($LASTEXITCODE){throw 'ZIP import failed'}
& "$out\Lifecycle.exe" $fixture restore
if($LASTEXITCODE){throw 'Fixture restore failed'}
"Verified. Test copy and evidence: $out"
