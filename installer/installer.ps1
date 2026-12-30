# ViceKeys installer: copies our DLL and editor, then makes a desktop shortcut. It never edits Darner's files
# other than adding ViceKeys.dll to its mods folder. GPL-3.0.
param([string]$Mods = '', [string]$Desktop = '', [switch]$Uninstall, [switch]$NoShortcut = $false)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
function Find-Mods {
    if ($env:DARNER_MODS) { return $env:DARNER_MODS }
    return (Join-Path $env:LOCALAPPDATA 'darner\mods')
}
if (-not $Mods) { $Mods = Find-Mods }
if (-not (Test-Path -LiteralPath $Mods -PathType Container)) {
    Add-Type -AssemblyName System.Windows.Forms
    $dlg = New-Object System.Windows.Forms.FolderBrowserDialog
    $dlg.Description = 'Choose the Darner mods folder (the one with ViceHook.dll)'
    if ($dlg.ShowDialog() -ne [System.Windows.Forms.DialogResult]::OK) { exit 1 }
    $Mods = $dlg.SelectedPath
}
$target = Join-Path $Mods 'ViceKeys'
$dllTarget = Join-Path $Mods 'ViceKeys.dll'
$exeTarget = Join-Path $target 'ViceKeys.exe'
$desk = if ($Desktop) { $Desktop } else { [Environment]::GetFolderPath('Desktop') }
if ($Uninstall) {
    foreach ($f in @($dllTarget, $exeTarget)) { if (Test-Path -LiteralPath $f) { Remove-Item -LiteralPath $f -Force } }
    $lnk = Join-Path $desk 'ViceKeys.lnk'
    if (Test-Path -LiteralPath $lnk) { Remove-Item -LiteralPath $lnk -Force }
    Write-Host 'ViceKeys is uninstalled. Your key settings were kept in the ViceKeys folder.'
    exit 0
}
$sums = Join-Path $here 'SHA256SUMS.txt'
if (-not (Test-Path -LiteralPath $sums)) { throw 'SHA256SUMS.txt is missing. Extract the whole ZIP again.' }
foreach ($name in @('ViceKeys.dll','ViceKeys.exe')) {
    $file = Join-Path $here $name
    if (-not (Test-Path -LiteralPath $file)) { throw "$name is missing. Extract the whole ZIP again." }
    $hash = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash
    $ok = Get-Content -LiteralPath $sums | Where-Object { $_ -match ('^' + $hash + ' \*' + [regex]::Escape($name) + '$') }
    if (-not $ok) { throw "$name does not match its SHA-256 checksum. Download the ZIP again." }
}
New-Item -ItemType Directory -Force -Path $target | Out-Null
Copy-Item -LiteralPath (Join-Path $here 'ViceKeys.dll') -Destination $dllTarget -Force
Copy-Item -LiteralPath (Join-Path $here 'ViceKeys.exe') -Destination $exeTarget -Force
foreach ($extra in @('LICENSE.txt','NOTICE.txt')) { if (Test-Path -LiteralPath (Join-Path $here $extra)) { Copy-Item -LiteralPath (Join-Path $here $extra) -Destination (Join-Path $target $extra) -Force } }
if (-not $NoShortcut) {
    $shell = New-Object -ComObject WScript.Shell
    $link = $shell.CreateShortcut((Join-Path $desk 'ViceKeys.lnk'))
    $link.TargetPath = $exeTarget
    $link.WorkingDirectory = $target
    $link.Description = 'ViceKeys keybind editor'
    $link.IconLocation = "$exeTarget,0"
    $link.Save()
}
Write-Host "ViceKeys is installed in $target."
Write-Host "The game loads $dllTarget. Start it normally, then use the desktop shortcut to edit your keys."
Write-Host 'ViceKeys uses DARNER_PC_CONTROLS=external for this run and does not modify native\bindings.ini.'
