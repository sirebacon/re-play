# Installs RE-Play into Parasite Eve PC on Windows. The files it copies sit beside it.
#   install.ps1 [-Game <folder>] [-Discs <folder>] [-Yes]     (see install.sh, which does the same)
param([string]$Game, [string]$Discs, [switch]$Yes)
$ErrorActionPreference = 'Stop'

function Finish($code) {
    if (-not $Yes) { Write-Host ''; [void](Read-Host 'Press Enter to close') }
    exit $code
}
function Fail($why) { Write-Host ''; Write-Host "Not installed: $why" -ForegroundColor Yellow; Finish 1 }
function Ask-Folder($text) {
    Write-Host $text
    return "$(Read-Host '>')".Trim().Trim('"')
}
function Get-Folder($path) {        # the folder itself, or the one a dropped file is in
    if (Test-Path -LiteralPath $path -PathType Leaf) { $path = [IO.Path]::GetDirectoryName((Resolve-Path -LiteralPath $path).ProviderPath) }
    return (Resolve-Path -LiteralPath $path).ProviderPath
}
$exeName = 'parasite-eve-pc.exe'
$files = 're_play.dll', 'resident-evil.pemod'
$utf8 = New-Object Text.UTF8Encoding $false      # the game reads its files without a byte order mark

try {
    Write-Host 'RE-Play: Resident Evil 2 in Parasite Eve PC'
    Write-Host ''
    foreach ($f in $files) {
        if (-not (Test-Path -LiteralPath (Join-Path $PSScriptRoot $f))) { Fail "$f isn't beside this installer. Unpack the whole zip first." }
    }
    $version = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'VERSION')).TrimEnd([char[]]@(13, 10))
    if ($version -notmatch '\A[A-Za-z0-9._-]{1,62}\z') { Fail 'Invalid VERSION. Unpack the whole zip again.' }
    if (Get-Process -Name 'parasite-eve-pc' -ErrorAction SilentlyContinue) { Fail 'Parasite Eve is running. Close it and run this again.' }

    # ---- the game ----
    if (-not $Game) {
        foreach ($d in $PSScriptRoot, [IO.Path]::GetDirectoryName($PSScriptRoot)) {
            if (-not $Game -and $d -and (Test-Path -LiteralPath (Join-Path $d $exeName))) { $Game = $d }
        }
    }
    if (-not $Game -and -not $Yes) { $Game = Ask-Folder 'Drop the folder Parasite Eve PC is in here, then press Enter.' }
    if (-not $Game) { Fail 'no game folder was given.' }
    if (-not (Test-Path -LiteralPath $Game)) { Fail "there is no `"$Game`"." }
    $Game = Get-Folder $Game
    $exe = Join-Path $Game $exeName
    if (-not (Test-Path -LiteralPath $exe)) { Fail "Parasite Eve PC isn't in `"$Game`"." }
    # Its own name for the switch below: a game without it can't load RE-Play
    $text = [Text.Encoding]::GetEncoding(28591).GetString([IO.File]::ReadAllBytes($exe))
    if ($text.IndexOf('Allow native mods', [StringComparison]::Ordinal) -lt 0) {
        Fail "this version of Parasite Eve PC can't load RE-Play. It needs 0.18 or newer."
    }
    $text = $null

    # ---- its settings folder, found as the game finds it (docs/MODS.md in the game) ----
    $portable = Join-Path $Game 'userdata'
    if ($env:PE_CONFIG_HOME) { $data = $env:PE_CONFIG_HOME }
    elseif ((Test-Path -LiteralPath $portable -PathType Container) -or (Test-Path -LiteralPath (Join-Path $Game 'portable.txt'))) { $data = $portable }
    else { $data = Join-Path $env:APPDATA 'Parasite Eve' }
    $mods = Join-Path $data 'mods'
    [void][IO.Directory]::CreateDirectory($mods)
    [void][IO.Directory]::CreateDirectory((Join-Path $data 'import'))
    $installed = Join-Path $mods '.installed'
    [void][IO.Directory]::CreateDirectory($installed)
    $record = Join-Path $installed 'sirebacon__re-play.ver'
    foreach ($f in $files) {
        [IO.File]::Copy((Join-Path $PSScriptRoot $f), (Join-Path $mods "$f.new"), $true)
    }
    [IO.File]::WriteAllText("$record.new", "v$version`n", [Text.Encoding]::ASCII)
    [IO.File]::Delete($record)
    foreach ($f in $files) {
        $target = Join-Path $mods $f
        if ([IO.File]::Exists($target)) {
            # Windows PowerShell converts $null to an empty string for string parameters.
            [IO.File]::Replace("$target.new", $target, [System.Management.Automation.Language.NullString]::Value)
        } else { [IO.File]::Move("$target.new", $target) }
    }
    [IO.File]::Move("$record.new", $record)
    Write-Host "Installed in $mods"

    # ---- the game's switches ----
    $ini = Join-Path $data 'pe_mods.ini'
    $lines = @()
    if (Test-Path -LiteralPath $ini) { $lines = @([IO.File]::ReadAllLines($ini)) }
    $keys = 'Manage mods/All mods', 'mods.native'
    $off = @($keys | Where-Object { $lines -cnotcontains "$_=1" })
    $switches = $true
    if ($off.Count) {
        if (-not $Yes) {
            Write-Host ''
            Write-Host 'RE-Play is a native mod: a program that can do anything on your computer. The game loads'
            Write-Host 'native mods only if you allow them, and that allows every one in its mods folder.'
            $switches = "$(Read-Host 'Turn on "All mods" and "Allow native mods" now? [y/N]')" -match '^\s*y'
        }
        if ($switches) {
            foreach ($k in $off) { $lines = @($lines | Where-Object { -not $_.StartsWith("$k=", [StringComparison]::Ordinal) }) + "$k=1" }
            [IO.File]::WriteAllLines($ini, [string[]]$lines, $utf8)
        }
    }

    # ---- the disc ----
    if (-not $Discs -and -not $Yes) {
        Write-Host ''
        $Discs = Ask-Folder "Drop the folder with your Resident Evil 2 disc image here, then press Enter.`n(Or press Enter to choose it in the game later.)"
    }
    if ($Discs) {
        if (Test-Path -LiteralPath $Discs) {
            $Discs = Get-Folder $Discs
            $list = Join-Path $data 'import\folders.txt'
            $have = @()
            if (Test-Path -LiteralPath $list) { $have = @([IO.File]::ReadAllLines($list)) }
            if (@($have | ForEach-Object { $_.TrimEnd('\', '/') }) -notcontains $Discs.TrimEnd('\', '/')) {
                [IO.File]::WriteAllLines($list, [string[]]($have + $Discs), $utf8)
            }
            Write-Host "Added $Discs"
        } else {
            Write-Host "`"$Discs`" isn't a folder: choose it in the game instead."
            $Discs = ''
        }
    }

    Write-Host ''
    Write-Host 'Done. In the game:'
    $n = 1
    if (-not $switches) { Write-Host " $n. Press F1, open Manage mods, turn on All mods and Allow native mods, and restart."; $n++ }
    if ($Discs) { Write-Host " $n. Press F1, open Import, and wait for the scan to finish." }
    else { Write-Host " $n. Press F1, open Import, choose Add a folder, and wait for the scan to finish." }
    Write-Host " $($n + 1). Load a save or start a game, then F1 > Play imported games > Start."
} catch { Fail $_.Exception.Message }
Finish 0
