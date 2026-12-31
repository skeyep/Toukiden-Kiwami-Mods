param([Parameter(Mandatory)][string]$WorkDir)
# Run only against the small, restored test copy. Never start Steam or the game.
$ErrorActionPreference='Stop'
$root=(Resolve-Path -LiteralPath $WorkDir).ProviderPath
$game=Join-Path $root 'quick\test-game'
if ((Test-Path -LiteralPath "$game\steam_api64.dll") -or
    [IO.File]::ReadAllText("$game\controller.ini") -cne 'fixture, preserve: mapping') {throw 'Use a QA fixture'}
$launcher=Join-Path $game 'ToukidenKiwamiLauncher.exe'
$dest=Join-Path $root '移动后的管理器 & Mods'
if(Test-Path -LiteralPath $dest){throw 'New test folder required'}
[void][IO.Directory]::CreateDirectory($dest)
$manager=Join-Path $dest 'KiwamiManager.exe'
[IO.File]::Copy("$root\KiwamiManager.exe",$manager,$false)
[IO.File]::WriteAllText("$dest\KiwamiManager.path","$root\stale game path")
function Test-SteamCheck([string]$Entry,[string]$AppId='363130',[switch]$Nested,[switch]$ExpectFailure) {
    $info=[Diagnostics.ProcessStartInfo]::new($manager)
    $info.UseShellExecute=$false
    $info.CreateNoWindow=$true
    $info.WorkingDirectory=$dest
    $info.RedirectStandardOutput=$true
    $info.RedirectStandardError=$true
    $info.StandardOutputEncoding=[Text.Encoding]::UTF8
    $info.StandardErrorEncoding=[Text.Encoding]::UTF8
    $info.Environment['SteamAppId']=$AppId
    if($Nested){$info.Environment['KIWAMI_MANAGER_STEAM_363130']='1'}
    $info.ArgumentList.Add('--steam-check')
    $info.ArgumentList.Add($Entry)
    $process=[Diagnostics.Process]::Start($info)
    try {
        if(!$process.WaitForExit(15000)){throw 'Steam check timeout'}
        $output=$process.StandardOutput.ReadToEnd().Trim()
        $errorText=$process.StandardError.ReadToEnd().Trim()
        if($ExpectFailure){
            if($process.ExitCode -ne 1 -or !$errorText -or $output){throw "Expected a safe refusal for $Entry"}
        }elseif($process.ExitCode -ne 0 -or $output -cne "EXE=$launcher`r`nCWD=$game" -or $errorText){
            throw "Unexpected Steam route $output $errorText"
        }
    } finally {$process.Dispose()}
}
Test-SteamCheck $launcher
Test-SteamCheck $launcher -Nested -ExpectFailure
Test-SteamCheck $launcher -AppId '999' -ExpectFailure
Test-SteamCheck "$dest\ToukidenKiwamiLauncher.exe" -ExpectFailure
Test-SteamCheck $manager -ExpectFailure
Test-SteamCheck $launcher
if([IO.File]::ReadAllText("$dest\KiwamiManager.path") -cne "$root\stale game path"){throw 'Changed preference'}
'Moved manager, stale path, recursive entry, wrong app, missing launcher and retry passed.'
