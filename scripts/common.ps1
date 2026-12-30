$ErrorActionPreference = 'Stop'
$mods = Join-Path $Darner 'mods'; $keep = Join-Path $Darner 'truekeys-removed'
$gameLine = Join-Path $Darner 'game-folder.txt'
if (-not (Test-Path -LiteralPath $gameLine)) { Write-Host "Darner is not set up here: $Darner"; exit 1 }
$game = (Get-Content -LiteralPath $gameLine | Where-Object { $_.Trim() } | Select-Object -First 1).Trim()
$keys = Join-Path $game 'native\bindings.ini'
if (Get-Process darner -ErrorAction SilentlyContinue) { Write-Host 'Close the game first, then run this again.'; exit 1 }
# truekeys by what is in the file: one of its copies has another DLL's name
function Test-TrueKeys([string]$Path) {
    if (-not (Test-Path -LiteralPath $Path) -or (Get-Item -LiteralPath $Path).Length -gt 12MB) { return $false }
    [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($Path)).Contains('truekeys_dll_main')
}
