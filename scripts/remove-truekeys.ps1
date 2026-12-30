# Takes truekeys out of Darner and the game folder. Nothing is deleted: it all goes to darner\truekeys-removed.
# bring-back-truekeys.ps1 undoes it.
param([string]$Darner = "$env:LOCALAPPDATA\darner")
. (Join-Path $PSScriptRoot 'common.ps1')
if (Test-Path -LiteralPath $keep) { Write-Host "truekeys was taken out before, it is in $keep"; exit 0 }
New-Item -ItemType Directory -Path $keep | Out-Null
$list = @()
function Move-Away([string]$Path) {
    if (-not (Test-Path -LiteralPath $Path)) { return }
    $name = '{0:00}-{1}' -f $script:list.Count, (Split-Path $Path -Leaf)
    $script:list += "$name|$Path"; Set-Content -LiteralPath (Join-Path $keep 'list.txt') -Value $script:list -Encoding UTF8
    Move-Item -LiteralPath $Path -Destination (Join-Path $keep $name); Write-Host "out: $Path"
}
Get-ChildItem -LiteralPath $mods -File | Where-Object { $_.Extension -in '.dll', '.asi' -and (Test-TrueKeys $_.FullName) } | ForEach-Object { Move-Away $_.FullName }
Move-Away (Join-Path $Darner 'truekeys.ini')
Move-Away (Join-Path $game 'truekeys.ini')
Move-Away (Join-Path $game 'input_icons_truekeys.gfx')
# its copy under the name of one of the game's own files; the game's own one lies beside it
$proxy = Join-Path $game 'amd_fidelityfx_loader_xbox.dll'; $own = Join-Path $game 'amd_fidelityfx_loader_xbox_original.dll'
if (Test-TrueKeys $proxy) {
    if (Test-Path -LiteralPath $own) { Move-Away $proxy; Copy-Item -LiteralPath $own -Destination $proxy; Write-Host "the game's own file is back: $proxy" }
    else { Write-Host "left in, the game's own file is missing: $proxy" }
}
if (-not $list) { Remove-Item -LiteralPath $keep; Write-Host 'No truekeys found.' }
