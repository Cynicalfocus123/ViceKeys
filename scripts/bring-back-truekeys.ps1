# Puts back what remove-truekeys.ps1 took out.
param([string]$Darner = "$env:LOCALAPPDATA\darner")
. (Join-Path $PSScriptRoot 'common.ps1')
$list = Join-Path $keep 'list.txt'
if (-not (Test-Path -LiteralPath $list)) { Write-Host 'Nothing to bring back.'; exit 0 }
foreach ($line in Get-Content -LiteralPath $list -Encoding UTF8) {
    $name, $to = $line -split '\|', 2; $from = Join-Path $keep $name
    if (Test-Path -LiteralPath $from) { Move-Item -LiteralPath $from -Destination $to -Force; Write-Host "back: $to" }
}
Remove-Item -LiteralPath $list; if (-not (Get-ChildItem -LiteralPath $keep)) { Remove-Item -LiteralPath $keep }
