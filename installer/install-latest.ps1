# One-line installer/updater for RE-Play on Windows (PowerShell 5.1+ / 7+).
# Usage:
#   irm https://raw.githubusercontent.com/sirebacon/re-play/main/installer/install-latest.ps1 | iex
# Optional env vars:
#   $env:RE_PLAY_REPO    GitHub owner/repo (default: sirebacon/re-play)
#   $env:RE_PLAY_VERSION Specific tag such as v0.6.4 (default: latest release)
$ErrorActionPreference = "Stop"

$repo = if ($env:RE_PLAY_REPO) { $env:RE_PLAY_REPO } else { "sirebacon/re-play" }
$headers = @{ "User-Agent" = "re-play-installer" }

if ($env:RE_PLAY_VERSION) {
    $tag = $env:RE_PLAY_VERSION
} else {
    Write-Host "Checking latest RE-Play release ($repo)..."
    $release = Invoke-RestMethod -Uri "https://api.github.com/repos/$repo/releases/latest" -Headers $headers
    $tag = $release.tag_name
    if (-not $tag) { throw "Could not determine latest release tag from GitHub." }
}

$ver = $tag.TrimStart("v")
$zipName = "RE-Play-$ver-windows.zip"
$baseUrl = "https://github.com/$repo/releases/download/$tag"

$tmp = Join-Path ([System.IO.Path]::GetTempPath()) ("re-play-install-" + [System.Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $tmp | Out-Null

try {
    $zipPath = Join-Path $tmp $zipName
    $sumsPath = Join-Path $tmp "SHA256SUMS"

    Write-Host "Downloading $zipName ($tag)..."
    Invoke-WebRequest -Uri "$baseUrl/$zipName" -OutFile $zipPath -Headers $headers -UseBasicParsing
    Invoke-WebRequest -Uri "$baseUrl/SHA256SUMS" -OutFile $sumsPath -Headers $headers -UseBasicParsing

    Write-Host "Verifying SHA-256 checksum..."
    $expected = $null
    foreach ($line in Get-Content $sumsPath) {
        if ($line -match '^\s*([0-9a-fA-F]{64})\s+\*?(.+?)\s*$') {
            if ($Matches[2] -eq $zipName) { $expected = $Matches[1].ToLowerInvariant(); break }
        }
    }
    if (-not $expected) { throw "Checksum for $zipName not found in SHA256SUMS." }
    $actual = (Get-FileHash -Path $zipPath -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actual -ne $expected) { throw "SHA-256 mismatch for $zipName (expected $expected, got $actual)." }

    $outDir = Join-Path $tmp "out"
    Expand-Archive -Path $zipPath -DestinationPath $outDir -Force

    $script = Join-Path $outDir "RE-Play-$ver-windows\install.ps1"
    if (-not (Test-Path $script)) { throw "install.ps1 not found inside $zipName." }

    & $script
} finally {
    Remove-Item -Path $tmp -Recurse -Force -ErrorAction SilentlyContinue
}
