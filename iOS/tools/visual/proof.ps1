$ErrorActionPreference = "Stop"
Push-Location -LiteralPath (Join-Path $PSScriptRoot "../..")
try {
    $views = @('dorm3','far','ridge','skyline','hall','woods','green','grass','chair','school','suite','bed','reading','food','swim','east2')
    foreach($mode in @("day","night")){
        $out = if ($mode -eq "day") {"proof"} else {"proof/night"}
        $light = if ($mode -eq "day") {1} else {0}
        foreach ($version in @("original","normal","smooth")) {
            $flags = @()
            if ($version -eq "original") {$flags += "--baseline"}
            if ($version -eq "smooth") {$flags += "--smooth"}
            python tools/visual/preview.py --ipa --width 1600 --light $light --out $out @flags --view $views
            if ($LASTEXITCODE -ne 0) {throw 'Preview failed'}
        }
    }
} finally {
    Pop-Location
}
