# Puts ViceKeys.dll into Darner's mods folder and takes truekeys out.
param([string]$Darner = "$env:LOCALAPPDATA\darner")
. (Join-Path $PSScriptRoot 'common.ps1')
$dll = Join-Path $PSScriptRoot '..\ViceKeys.dll'   # in the ZIP; in the source folder it is in dist
if (-not (Test-Path -LiteralPath $dll)) { $dll = Join-Path $PSScriptRoot '..\dist\ViceKeys.dll' }
 $old = Join-Path $game 'bindings.ini'; $mine = Join-Path $mods 'ViceKeys'
foreach ($f in $dll, (Join-Path $mods 'ViceHook.dll')) { if (-not (Test-Path -LiteralPath $f)) { Write-Host "Missing: $f"; exit 1 } }
$sums = Get-Content -LiteralPath (Join-Path (Split-Path $dll) 'SHA256SUMS.txt')
$hash = (Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash
if (-not ($sums -match "^$hash \*ViceKeys\.dll$")) { Write-Host 'ViceKeys.dll does not match its checksum. Download it again.'; exit 1 }
& (Join-Path $PSScriptRoot 'remove-truekeys.ps1') -Darner $Darner
New-Item -ItemType Directory -Path $mine -Force | Out-Null
# Until ViceKeys does every action, Darner's own keys do the rest. If they are all "none", the older key file is used.
$backup = Join-Path $mine 'darner-bindings-backup.ini'
if ((Test-Path -LiteralPath $keys) -and (Test-Path -LiteralPath $old) -and -not (Test-Path -LiteralPath $backup) -and
    (Select-String -LiteralPath $keys -Pattern '^MoveUp\s*=\s*none' -Quiet) -and -not (Select-String -LiteralPath $old -Pattern '^MoveUp\s*=\s*none' -Quiet)) {
    Copy-Item -LiteralPath $keys -Destination $backup; Copy-Item -LiteralPath $old -Destination $keys -Force
    Write-Host "Darner's own keys are filled in from $old"
}
Copy-Item -LiteralPath $dll -Destination (Join-Path $mods 'ViceKeys.dll') -Force
Write-Host 'ViceKeys is in. Start the game with Play.bat (scripts\play.ps1).'
