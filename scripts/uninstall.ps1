# Takes ViceKeys out. Your ViceKeys settings stay in mods\ViceKeys. truekeys stays out: bring-back-truekeys.ps1 is for that.
param([string]$Darner = "$env:LOCALAPPDATA\darner")
. (Join-Path $PSScriptRoot 'common.ps1')
$t = Join-Path $mods 'ViceKeys.dll'; if (Test-Path -LiteralPath $t) { Remove-Item -LiteralPath $t }
$backup = Join-Path $mods 'ViceKeys\darner-bindings-backup.ini'
if (Test-Path -LiteralPath $backup) { Move-Item -LiteralPath $backup -Destination $keys -Force }
Write-Host 'ViceKeys is out.'
