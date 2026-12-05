param([switch]$SkipBuild)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
Push-Location $projectRoot
try {
    if (-not $SkipBuild) {
        & xmake f -a x64 -m release -p windows -y
        if ($LASTEXITCODE -ne 0) { throw 'Configure failed' }
        & xmake -y
        if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
    }
    # Zipping is done in Python: Compress-Archive writes backslash paths.
    & python tools/package.py
    if ($LASTEXITCODE -ne 0) { throw 'Packaging failed' }
}
finally { Pop-Location }
