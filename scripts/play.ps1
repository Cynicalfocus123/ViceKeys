# Starts the game with Darner's own controls, so its built-in TrueKeys stays off for this start.
param([string]$Darner = "$env:LOCALAPPDATA\darner")
. (Join-Path $PSScriptRoot 'common.ps1')
$env:DARNER_PC_CONTROLS = 'darner'
Start-Process -FilePath (Join-Path $game 'darner.exe') -WorkingDirectory $game
