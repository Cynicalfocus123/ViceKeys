# Puts back what start-test.ps1 changed and shows what the test found.
param([string]$Darner = "$env:LOCALAPPDATA\darner")
$ErrorActionPreference = 'Stop'
$mods = Join-Path $Darner 'mods'; $keep = Join-Path $Darner 'ViceKeys-test-backup'
if (Get-Process darner -ErrorAction SilentlyContinue) { Write-Host 'Close the game first, then run this again.'; exit 1 }
if (-not (Test-Path -LiteralPath $keep)) { Write-Host 'Nothing to undo.'; exit 0 }
$game = (Get-Content -LiteralPath (Join-Path $Darner 'game-folder.txt') | Where-Object { $_.Trim() } | Select-Object -First 1).Trim()
Copy-Item -LiteralPath (Join-Path $keep 'bindings.ini') -Destination (Join-Path $game 'native\bindings.ini') -Force
$tk = Join-Path $keep 'truekeys.dll'
if (Test-Path -LiteralPath $tk) { Move-Item -LiteralPath $tk -Destination (Join-Path $mods 'truekeys.dll') -Force }
$t = Join-Path $mods 'ViceKeysTest.dll'; if (Test-Path -LiteralPath $t) { Remove-Item -LiteralPath $t }
Remove-Item -LiteralPath (Join-Path $keep 'bindings.ini'); Remove-Item -LiteralPath $keep
Write-Host 'Everything is back as it was.'
$log = Join-Path $mods 'ViceKeys\look-behind-test.log'
if (Test-Path -LiteralPath $log) { Write-Host "`n$log`n"; Get-Content -LiteralPath $log -Encoding UTF8 } else { Write-Host 'The test wrote no log.' }
