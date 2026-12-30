# Starts the game once without any truekeys, with ViceKeysTest.dll in. undo-test.ps1 puts everything back.
param([string]$Darner = "$env:LOCALAPPDATA\darner", [switch]$NoLaunch)
$ErrorActionPreference = 'Stop'
$mods = Join-Path $Darner 'mods'; $keep = Join-Path $Darner 'ViceKeys-test-backup'
$dll = Join-Path $PSScriptRoot '..\dist\ViceKeysTest.dll'
$game = (Get-Content -LiteralPath (Join-Path $Darner 'game-folder.txt') | Where-Object { $_.Trim() } | Select-Object -First 1).Trim()
$exe = Join-Path $game 'darner.exe'; $keys = Join-Path $game 'native\bindings.ini'; $oldKeys = Join-Path $game 'bindings.ini'
if (Get-Process darner -ErrorAction SilentlyContinue) { Write-Host 'Close the game first, then run this again.'; exit 1 }
if (Test-Path -LiteralPath $keep) { Write-Host 'The test is already set up. Run undo-test.ps1 first.'; exit 1 }
foreach ($f in $dll, $exe, $keys, $oldKeys, (Join-Path $mods 'ViceHook.dll')) { if (-not (Test-Path -LiteralPath $f)) { Write-Host "Missing: $f"; exit 1 } }

New-Item -ItemType Directory -Path $keep | Out-Null
Copy-Item -LiteralPath $keys -Destination (Join-Path $keep 'bindings.ini')
$tk = Join-Path $mods 'truekeys.dll'
if (Test-Path -LiteralPath $tk) { Move-Item -LiteralPath $tk -Destination (Join-Path $keep 'truekeys.dll') }
Copy-Item -LiteralPath $oldKeys -Destination $keys -Force       # Darner's own keys, so you can walk (yours are all "none" there)
Copy-Item -LiteralPath $dll -Destination (Join-Path $mods 'ViceKeysTest.dll') -Force
Write-Host 'Ready: truekeys.dll is set aside, the test is in.'
if ($NoLaunch) { exit 0 }
$env:DARNER_PC_CONTROLS = 'darner'                              # for this start only: Darner's own controls, not its built-in TrueKeys
Start-Process -FilePath $exe -WorkingDirectory $game
Write-Host 'The game is starting. On foot, hold Enter for a second, a few times. Then close the game and run undo-test.ps1.'
