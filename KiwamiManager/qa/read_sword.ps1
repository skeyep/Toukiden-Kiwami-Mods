param(
    [Parameter(Mandatory)][string]$Archive,
    [switch]$Verify
)
# Read the original release ZIP without installing or executing any of its contents.
# The expected archive hash itself comes from the author's release record.
$ErrorActionPreference='Stop'
$source=Get-Item -LiteralPath $Archive
$inputStream=[IO.File]::OpenRead($source.FullName)
try{
    $package=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($inputStream))
    $inputStream.Position=0
    $zip=[IO.Compression.ZipArchive]::new($inputStream,[IO.Compression.ZipArchiveMode]::Read,$true,[Text.Encoding]::UTF8)
    try {
        $entries=@{}
        $payload=@{}
        foreach($entry in $zip.Entries){
            $name=$entry.FullName.Replace('/','\')
            if($name.EndsWith('\')){continue}
            if($name -match '(^\\|:|\\{2}|(^|\\)\.{1,2}(\\|$)|[. ](\\|$))' -or $entries.ContainsKey($name)){throw "Invalid ZIP name $name"}
            $stream=$entry.Open()
            try{$hash=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($stream))}finally{$stream.Dispose()}
            $entries[$name]=$hash
            if($name.StartsWith('data\',[StringComparison]::OrdinalIgnoreCase)){
                $payload[$name.Substring(5)]=$hash
            }
        }
        $catalog=$zip.GetEntry('data/tools/files.csv')
        if(!$catalog -or $catalog.Length -gt 2MB){throw 'Missing or invalid KiwamiLS catalog'}
        $reader=[IO.StreamReader]::new($catalog.Open(),[Text.Encoding]::UTF8,$true)
        try{$rows=$reader.ReadToEnd()|ConvertFrom-Csv}finally{$reader.Dispose()}
        $seen=@{}
        foreach($row in $rows){
            if($seen.ContainsKey($row.Path) -or !$payload.ContainsKey($row.Path) -or $payload[$row.Path] -ne $row.SHA256){
                throw "Repeated or mismatched entry $($row.Path)"
            }
            $seen.Add($row.Path,$true)
        }
        if($seen.ContainsKey('tools\files.csv') -or $seen.Count+1 -ne $payload.Count){throw 'Unlisted file inside data/'}
        foreach($name in 'tools\Manage.ps1','bin\KiwamiLS.dll','settings.ini'){
            if(!$seen.ContainsKey($name)){throw "Required file missing $name"}
        }
        if($seen.ContainsKey('bin\dinput8.dll')){throw 'dinput8.dll must belong to KiwamiLock only'}
        $prefix='requires\KiwamiLock\data\'
        $lockCatalog=$zip.GetEntry('requires/KiwamiLock/data/tools/files.csv')
        if(!$lockCatalog -or $lockCatalog.Length -gt 2MB){throw 'Missing or invalid KiwamiLock catalog'}
        $reader=[IO.StreamReader]::new($lockCatalog.Open(),[Text.Encoding]::UTF8,$true)
        try{$lockRows=$reader.ReadToEnd()|ConvertFrom-Csv}finally{$reader.Dispose()}
        $lockFiles=@{}
        foreach($row in $lockRows){
            $filename=$prefix+$row.Path
            if($lockFiles.ContainsKey($row.Path) -or !$entries.ContainsKey($filename) -or $entries[$filename] -ne $row.SHA256){
                throw "Repeated or mismatched lock entry $($row.Path)"
            }
            $lockFiles.Add($row.Path,$true)
        }
        $lockCount=@($entries.Keys|Where-Object {$_.StartsWith($prefix,[StringComparison]::OrdinalIgnoreCase)}).Count
        if(!$lockFiles.ContainsKey('bin\dinput8.dll') -or $lockFiles.ContainsKey('bin\KiwamiLS.dll') -or
           $lockFiles.ContainsKey('tools\files.csv') -or $lockFiles.Count+1 -ne $lockCount){throw 'Incorrect KiwamiLock payload'}
        $constants=[ordered]@{
            ReleaseFile=$source.Name
            PackageHash=$package
            ManagerHash=$payload['tools\Manage.ps1']
            ListHash=$payload['tools\files.csv']
            CoreHash=$payload['bin\KiwamiLS.dll']
            ProxyHash=$entries[$prefix+'bin\dinput8.dll']
        }
        $code=Get-Content -LiteralPath (Join-Path $PSScriptRoot '..\Longsword.cs') -Raw
        foreach($pin in $constants.GetEnumerator()){
            $line='const string '+$pin.Key+'="'+$pin.Value+'";'
            if($Verify -and !$code.Contains($line)){throw "Update Longsword.cs $($pin.Key)"}
        }
        [pscustomobject]$constants
    } finally {$zip.Dispose()}
}finally{$inputStream.Dispose()}
