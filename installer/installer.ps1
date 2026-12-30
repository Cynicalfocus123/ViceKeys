# ViceKeys installer: looks for GTA 6 emulators on this PC, then opens a window to install, update or remove ViceKeys. GPL-3.0.
# Without the window: -Action Install|Uninstall|BringBack -Mods <mods folder>
param([ValidateSet('', 'Install', 'Uninstall', 'BringBack', 'Scan')][string]$Action = '', [string]$Mods = '', [string[]]$Look, [switch]$KeepTrueKeys, [string]$Picture = '')
$ErrorActionPreference = 'Stop'
$Version = '0.4'
$Dll = Join-Path $PSScriptRoot 'ViceKeys.dll'; $Sums = Join-Path $PSScriptRoot 'SHA256SUMS.txt'
if (-not (Test-Path -LiteralPath $Dll)) { $Dll = Join-Path $PSScriptRoot '..\dist\ViceKeys.dll'; $Sums = Join-Path $PSScriptRoot '..\dist\SHA256SUMS.txt' }
$script:Games = New-Object System.Collections.ArrayList    # folders with the game's files

# ---- what is where ------------------------------------------------------------------------------------------------------
function Test-File([string]$Path) { $Path -and (Test-Path -LiteralPath $Path -PathType Leaf) }
function Test-Folder([string]$Path) { $Path -and (Test-Path -LiteralPath $Path -PathType Container) }
# truekeys by what is in the file: one of its copies has the name of one of the game's own files
function Test-TrueKeys([string]$Path) {
    if (-not (Test-File $Path) -or (Get-Item -LiteralPath $Path).Length -gt 12MB) { return $false }
    [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($Path)).Contains('truekeys_dll_main')
}
function New-Place([string]$Name, [string]$Folder) {
    $f = [IO.Path]::GetFullPath($Folder).TrimEnd('\')
    [pscustomobject]@{ Name = $Name; Mods = $f; Hook = (Test-File "$f\ViceHook.dll"); Mine = ((Test-File "$f\ViceKeys.dll") -or (Test-File "$f\ViceKeys.asi")) }
}
function Get-DarnerMods { if ($env:DARNER_HOME) { "$env:DARNER_HOME\mods" } else { "$env:LOCALAPPDATA\darner\mods" } }
function Select-Mods([string[]]$Folders) {   # the one that has ViceHook, else the first that exists, else the first
    foreach ($f in $Folders) { if (Test-File "$f\ViceHook.dll") { return $f } }
    foreach ($f in $Folders) { if (Test-Folder $f) { return $f } }
    $Folders[0]
}
function Get-LarpName([string]$Path) { if ($Path -match 'more-?better') { 'larp-more-better' } elseif ($Path -match 'nerr') { 'Nerr' } elseif ($Path -match 'larp-amd') { 'Larp-AMD' } else { 'larp' } }
function Get-NameOfFolder([string]$Folder) {
    if ($Folder -eq (Get-DarnerMods) -or (Test-File "$Folder\..\game-folder.txt")) { return 'Darner' }
    switch -Regex ($Folder) { 'vodka' { return 'VODKA' } 'revictory' { return 'ReVIctory' } 'victory' { return 'VIctory' } 'larp' { return Get-LarpName $Folder } 'kovak' { return 'Kovak' } 'minixs' { return 'MiniXS' } 'coroq' { return 'Coroq' } 'kelvaroq' { return 'Kelvaroq' } }
    'Other emulator'
}
function Get-PlaceOfProgram([string]$Exe) {
    $at = Split-Path $Exe -Parent; $l = $env:LOCALAPPDATA
    switch -Regex (Split-Path $Exe -Leaf) {
        '^darner\.exe$' { return New-Place 'Darner' (Get-DarnerMods) }
        '^larp(-znver5|-alderlake)?\.exe$' {
            $list = @(); if ((Split-Path $at -Leaf) -eq 'bin') { $list += (Join-Path (Split-Path $at -Parent) 'mods') }
            return New-Place (Get-LarpName $Exe) (Select-Mods ($list + "$at\mods" + "$l\larp\mods"))
        }
        '^vodka\.exe$' { return New-Place 'VODKA' (Select-Mods @("$at\mods", "$l\VODKA\mods")) }
        '^vodka-continued\.exe$' { return New-Place 'Vodka Continued' "$at\mods" }
        '^revictory\.exe$' { return New-Place 'ReVIctory' "$l\revictory\mods" }
        '^victory(-nvidia|-amd|-intel)?\.exe$' { $h = if ($env:VICTORY_HOME) { "$env:VICTORY_HOME\mods" } else { "$l\victory\mods" }; return New-Place 'VIctory' (Select-Mods @($h, "$at\mods")) }
    }
}
function Get-PlaceOfFolder([string]$Folder) {   # a folder the player picked: mods, the emulator's, or its bin
    if (-not (Test-Folder $Folder)) { return $null }
    if (Test-File "$Folder\ViceHook.dll") { return New-Place (Get-NameOfFolder $Folder) $Folder }
    foreach ($d in $Folder, "$Folder\bin", "$Folder\game") { if (Test-Folder $d) { foreach ($e in Get-ChildItem -LiteralPath $d -Filter *.exe -File) { $p = Get-PlaceOfProgram $e.FullName; if ($p) { return $p } } } }
    if (Test-Folder "$Folder\mods") { return New-Place (Get-NameOfFolder "$Folder\mods") "$Folder\mods" }
    if ((Split-Path $Folder -Leaf) -eq 'mods') { return New-Place (Get-NameOfFolder $Folder) $Folder }
}

# ---- looking through the PC ---------------------------------------------------------------------------------------------
function Find-Places {
    $found = [ordered]@{}; $script:Games.Clear()
    $add = { param($p) if ($p -and -not $found.Contains($p.Mods.ToLower())) { $found[$p.Mods.ToLower()] = $p; Write-Host ('  found {0}: {1}' -f $p.Name, $p.Mods) -ForegroundColor Green } }
    $l = $env:LOCALAPPDATA
    if (-not $Look) {
        if ((Test-Folder (Get-DarnerMods)) -or (Test-File "$l\darner\game-folder.txt")) { & $add (New-Place 'Darner' (Get-DarnerMods)) }
        foreach ($k in @('victory\mods', 'larp\mods', 'VODKA\mods', 'revictory\mods', 'larp-more-better\mods', 'CNF-Larp-Community\mods', 'CNF-Larp-AMD\mods', 'minixs\mods', 'AmericasLauncher\sources\vodka\target\release\mods')) { if (Test-Folder "$l\$k") { & $add (New-Place (Get-NameOfFolder "$l\$k") "$l\$k") } }
        foreach ($k in 'app.vglalala.vodka-rdna\mods', 'app.kovak\mods') { if (Test-Folder "$env:APPDATA\$k") { & $add (New-Place (Get-NameOfFolder "$env:APPDATA\$k") "$env:APPDATA\$k") } }
    }
    $skip = 'windows', '$recycle.bin', 'system volume information', 'node_modules', '.git', 'winsxs', 'programdata', 'recovery', 'perflogs', 'appdata', 'mods', 'truekeys-removed'
    $roots = if ($Look) { $Look } else { [IO.DriveInfo]::GetDrives() | Where-Object { $_.DriveType -eq 'Fixed' -and $_.IsReady } | ForEach-Object { $_.RootDirectory.FullName } }
    $wanted = '^(darner|larp|larp-znver5|larp-alderlake|vodka|vodka-continued|victory|victory-nvidia|victory-amd|victory-intel|revictory|game_scarlett_master)\.exe$'
    $clock = [Diagnostics.Stopwatch]::StartNew(); $limit = 60
    foreach ($r in $roots) {
        Write-Host "Looking through $r ..."
        $queue = New-Object 'System.Collections.Generic.Queue[object]'; $queue.Enqueue(@($r, 0))
        while ($queue.Count -and $clock.Elapsed.TotalSeconds -lt $limit) {
            $dir, $depth = $queue.Dequeue()
            try {
                foreach ($e in [IO.Directory]::EnumerateFiles($dir, '*.exe')) {
                    $n = [IO.Path]::GetFileName($e); if ($n -notmatch $wanted) { continue }
                    if ($n -eq 'game_scarlett_master.exe') { [void]$script:Games.Add($dir); Write-Host "  found the game: $dir" -ForegroundColor Green } else { & $add (Get-PlaceOfProgram $e) }
                }
                if ($depth -lt 5) { foreach ($d in [IO.Directory]::EnumerateDirectories($dir)) { if ($skip -notcontains [IO.Path]::GetFileName($d).ToLower() -and -not ([IO.File]::GetAttributes($d) -band [IO.FileAttributes]::ReparsePoint)) { $queue.Enqueue(@($d, ($depth + 1))) } } }
            } catch { }   # a folder that can't be read
        }
    }
    if ($clock.Elapsed.TotalSeconds -ge $limit) { Write-Host 'Stopped looking after a minute. "Browse" in the window adds a folder by hand.' }
    @($found.Values)
}

# ---- doing it -----------------------------------------------------------------------------------------------------------
function Assert-Closed {
    $p = Get-Process -Name darner, darner-native, larp, larp-znver5, larp-alderlake, vodka, vodka-continued, victory*, revictory, game_scarlett_master -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($p) { throw "Close the game first ($($p.Name) is running)." }
}
function Get-Kept([string]$Folder) { Join-Path (Split-Path $Folder -Parent) 'truekeys-removed' }
function Get-GameFolders([string]$Folder) {
    $l = @($script:Games); $line = Join-Path (Split-Path $Folder -Parent) 'game-folder.txt'
    if (Test-File $line) { $l += (Get-Content -LiteralPath $line | Where-Object { $_.Trim() } | Select-Object -First 1).Trim() }
    $l | Where-Object { Test-Folder $_ } | ForEach-Object { $_.TrimEnd('\') } | Sort-Object -Unique
}
function Find-TrueKeys([string]$Folder) {
    $o = @(Get-ChildItem -LiteralPath $Folder -File -ErrorAction SilentlyContinue | Where-Object { $_.Extension -in '.dll', '.asi' -and (Test-TrueKeys $_.FullName) } | ForEach-Object { $_.FullName })
    foreach ($f in @((Split-Path $Folder -Parent)) + @(Get-GameFolders $Folder)) { foreach ($n in 'truekeys.ini', 'input_icons_truekeys.gfx') { if (Test-File "$f\$n") { $o += "$f\$n" } } }
    foreach ($g in Get-GameFolders $Folder) { if ((Test-TrueKeys "$g\amd_fidelityfx_loader_xbox.dll") -and (Test-File "$g\amd_fidelityfx_loader_xbox_original.dll")) { $o += "$g\amd_fidelityfx_loader_xbox.dll" } }
    $o | Select-Object -Unique
}
function Remove-TrueKeys([string]$Folder) {   # nothing is deleted, it goes to a folder beside mods
    $all = @(Find-TrueKeys $Folder); if (-not $all) { return 0 }
    $keep = Get-Kept $Folder; $list = "$keep\list.txt"; New-Item -ItemType Directory -Path $keep -Force | Out-Null
    $n = @(Get-ChildItem -LiteralPath $keep -File | Where-Object { $_.Name -match '^\d+-' }).Count
    foreach ($p in $all) {
        while (Test-Path -LiteralPath ('{0}\{1:00}-{2}' -f $keep, $n, (Split-Path $p -Leaf))) { $n++ }
        $name = '{0:00}-{1}' -f $n, (Split-Path $p -Leaf); $n++
        Add-Content -LiteralPath $list -Value "$name|$p" -Encoding UTF8; Move-Item -LiteralPath $p -Destination "$keep\$name"
        if ((Split-Path $p -Leaf) -eq 'amd_fidelityfx_loader_xbox.dll') { Copy-Item -LiteralPath ($p -replace '\.dll$', '_original.dll') -Destination $p }   # the game's own file again
        Write-Host "  truekeys out: $p"
    }
    $all.Count
}
function Restore-TrueKeys([string]$Folder) {
    Assert-Closed; $keep = Get-Kept $Folder; $list = "$keep\list.txt"; if (-not (Test-File $list)) { throw 'There is no truekeys to put back.' }
    foreach ($line in Get-Content -LiteralPath $list -Encoding UTF8) { $name, $to = $line -split '\|', 2; if (Test-File "$keep\$name") { Move-Item -LiteralPath "$keep\$name" -Destination $to -Force; Write-Host "  truekeys back: $to" } }
    Remove-Item -LiteralPath $list; if (-not (Get-ChildItem -LiteralPath $keep)) { Remove-Item -LiteralPath $keep }
    'truekeys is back. Take ViceKeys out if you want to play with it: two key systems must not run at once.'
}
function Get-DarnerKeys([string]$Folder) { $g = Get-GameFolders $Folder | Where-Object { Test-File "$_\native\bindings.ini" } | Select-Object -First 1; if ($g) { "$g\native\bindings.ini" } }
function Install-ViceKeys($Place, [bool]$TakeOut) {
    Assert-Closed; $f = $Place.Mods
    if (-not (Test-File "$f\ViceHook.dll")) { throw "ViceHook.dll is not in $f. Install ViceHook for this emulator first, ViceKeys needs it." }
    $hash = (Get-FileHash -LiteralPath $Dll -Algorithm SHA256).Hash
    if (-not ((Get-Content -LiteralPath $Sums) -match "^$hash \*ViceKeys\.dll$")) { throw 'ViceKeys.dll does not match its checksum. Download the ZIP again.' }
    $out = 0; if ($TakeOut) { $out = Remove-TrueKeys $f }
    New-Item -ItemType Directory -Path "$f\ViceKeys" -Force | Out-Null
    $darner = $Place.Name -eq 'Darner'
    # Darner loads .dll files itself. In the others ViceHook loads the .asi files. Never both.
    $to = if ($darner) { 'ViceKeys.dll' } else { 'ViceKeys.asi' }; $other = if ($darner) { 'ViceKeys.asi' } else { 'ViceKeys.dll' }
    Copy-Item -LiteralPath $Dll -Destination "$f\$to" -Force; if (Test-File "$f\$other") { Remove-Item -LiteralPath "$f\$other" }
    if ($darner) {   # Darner's own keys do what ViceKeys can't yet. If they are all "none", an older key file is used
        $keys = Get-DarnerKeys $f; $backup = "$f\ViceKeys\darner-bindings-backup.ini"
        if ($keys -and -not (Test-File $backup)) {
            $old = Join-Path (Split-Path (Split-Path $keys -Parent) -Parent) 'bindings.ini'
            if ((Test-File $old) -and (Select-String -LiteralPath $keys -Pattern '^MoveUp\s*=\s*none' -Quiet) -and -not (Select-String -LiteralPath $old -Pattern '^MoveUp\s*=\s*none' -Quiet)) { Copy-Item -LiteralPath $keys -Destination $backup; Copy-Item -LiteralPath $old -Destination $keys -Force }
        }
    }
    $t = "ViceKeys is installed for $($Place.Name). Start the game as usual and press - (right of 0) to open it."
    if ($out) { $t += ' truekeys was taken out and kept in a backup.' }
    $t
}
function Uninstall-ViceKeys($Place) {
    Assert-Closed; $f = $Place.Mods; $n = 0
    foreach ($x in 'ViceKeys.dll', 'ViceKeys.asi') { if (Test-File "$f\$x") { Remove-Item -LiteralPath "$f\$x"; $n++ } }
    $backup = "$f\ViceKeys\darner-bindings-backup.ini"; $keys = Get-DarnerKeys $f; $menus = "$f\ViceKeys\darner-keys-before.ini"
    if ($keys) { if (Test-File $menus) { Move-Item -LiteralPath $menus -Destination $keys -Force }; if (Test-File $backup) { Move-Item -LiteralPath $backup -Destination $keys -Force } }
    if ($n) { "ViceKeys is out of $($Place.Name). Your key settings stay in the ViceKeys folder." } else { 'ViceKeys was not installed there.' }
}

if ($Action -and $Action -ne 'Scan') {
    try {
        $p = Get-PlaceOfFolder $Mods; if (-not $p) { throw "No mods folder found at $Mods" }
        switch ($Action) { 'Install' { Install-ViceKeys $p (-not $KeepTrueKeys) } 'Uninstall' { Uninstall-ViceKeys $p } 'BringBack' { Restore-TrueKeys $p.Mods } }
        exit 0
    } catch { Write-Host $_.Exception.Message -ForegroundColor Red; exit 1 }
}

Write-Host "ViceKeys $Version" -ForegroundColor Yellow
Write-Host 'Looking for GTA 6 emulators on this PC. This can take up to a minute.'
$places = @(Find-Places)
if ($Action -eq 'Scan') { $places | Format-Table -AutoSize | Out-String -Width 220; exit 0 }
Write-Host 'Opening the window ...'

# ---- the window ---------------------------------------------------------------------------------------------------------
Add-Type -AssemblyName PresentationFramework, PresentationCore, WindowsBase, System.Windows.Forms
[xml]$xaml = @'
<Window xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation" xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml" Title="ViceKeys" Width="860" Height="700" MinWidth="700" MinHeight="560"
        WindowStartupLocation="CenterScreen" Background="#15171A" Foreground="#F5F2EC" FontFamily="Segoe UI" FontSize="15">
  <Window.Resources>
    <Style TargetType="Button"><Setter Property="Foreground" Value="#F5F2EC"/><Setter Property="Background" Value="#2C3036"/><Setter Property="Padding" Value="20,10"/><Setter Property="Cursor" Value="Hand"/>
      <Setter Property="Template"><Setter.Value><ControlTemplate TargetType="Button">
        <Border x:Name="b" Background="{TemplateBinding Background}" BorderBrush="#3F454D" BorderThickness="1" CornerRadius="9" Padding="{TemplateBinding Padding}"><ContentPresenter HorizontalAlignment="Center" VerticalAlignment="Center"/></Border>
        <ControlTemplate.Triggers><Trigger Property="IsMouseOver" Value="True"><Setter TargetName="b" Property="BorderBrush" Value="#FFC45A"/></Trigger><Trigger Property="IsKeyboardFocused" Value="True"><Setter TargetName="b" Property="BorderBrush" Value="#4CCBB6"/></Trigger>
          <Trigger Property="IsEnabled" Value="False"><Setter TargetName="b" Property="Opacity" Value="0.4"/></Trigger></ControlTemplate.Triggers></ControlTemplate></Setter.Value></Setter></Style>
    <Style TargetType="ListBoxItem"><Setter Property="Template"><Setter.Value><ControlTemplate TargetType="ListBoxItem">
        <Border x:Name="b" Background="#1F2226" BorderBrush="#3F454D" BorderThickness="1.5" CornerRadius="10" Padding="16,11" Margin="0,0,0,8"><ContentPresenter/></Border>
        <ControlTemplate.Triggers><Trigger Property="IsMouseOver" Value="True"><Setter TargetName="b" Property="Background" Value="#272B30"/></Trigger><Trigger Property="IsSelected" Value="True"><Setter TargetName="b" Property="BorderBrush" Value="#FFC45A"/><Setter TargetName="b" Property="Background" Value="#2C3036"/></Trigger></ControlTemplate.Triggers>
      </ControlTemplate></Setter.Value></Setter></Style>
  </Window.Resources>
  <Grid Margin="30,22,30,22">
    <Grid.RowDefinitions><RowDefinition Height="Auto"/><RowDefinition Height="Auto"/><RowDefinition Height="*"/><RowDefinition Height="Auto"/><RowDefinition Height="Auto"/><RowDefinition Height="Auto"/></Grid.RowDefinitions>
    <StackPanel><TextBlock Text="ViceKeys" FontFamily="Bahnschrift" FontSize="34" FontWeight="Bold"/><TextBlock Text="Your keys for GTA 6. Pick your emulator, then install." Foreground="#B6BAC0" Margin="0,2,0,18"/></StackPanel>
    <DockPanel Grid.Row="1" Margin="0,0,0,10"><StackPanel DockPanel.Dock="Right" Orientation="Horizontal"><Button x:Name="Again" Content="Scan again" Padding="14,7" Margin="0,0,8,0"/><Button x:Name="Browse" Content="Browse..." Padding="14,7"/></StackPanel><TextBlock x:Name="Head" FontSize="18" FontWeight="SemiBold" VerticalAlignment="Center"/></DockPanel>
    <ListBox x:Name="List" Grid.Row="2" Background="Transparent" BorderThickness="0" HorizontalContentAlignment="Stretch" ScrollViewer.HorizontalScrollBarVisibility="Disabled">
      <ListBox.ItemTemplate><DataTemplate><DockPanel><TextBlock DockPanel.Dock="Right" Text="{Binding Status}" Foreground="{Binding Color}" VerticalAlignment="Center" Margin="16,0,0,0"/>
        <StackPanel><TextBlock Text="{Binding Name}" FontSize="17" FontWeight="SemiBold" Foreground="#F5F2EC"/><TextBlock Text="{Binding Mods}" FontSize="13" Foreground="#B6BAC0" TextTrimming="CharacterEllipsis" ToolTip="{Binding Mods}"/></StackPanel></DockPanel></DataTemplate></ListBox.ItemTemplate>
    </ListBox>
    <CheckBox x:Name="Take" Grid.Row="3" IsChecked="True" Foreground="#F5F2EC" Margin="2,10,0,14" VerticalContentAlignment="Center" Content="Take truekeys out if it is there (a backup is kept). Both at once don't work."/>
    <StackPanel Grid.Row="4" Orientation="Horizontal"><Button x:Name="Install" Content="Install" Background="#FF7F45" Foreground="#16130F" FontWeight="SemiBold" Padding="44,11" Margin="0,0,10,0" IsDefault="True"/><Button x:Name="Uninstall" Content="Uninstall" Margin="0,0,10,0"/><Button x:Name="Back" Content="Put truekeys back"/></StackPanel>
    <TextBlock x:Name="Say" Grid.Row="5" TextWrapping="Wrap" MinHeight="44" Margin="2,16,0,0" Foreground="#B6BAC0"/>
  </Grid>
</Window>
'@
$w = [Windows.Markup.XamlReader]::Load((New-Object System.Xml.XmlNodeReader $xaml))
$ui = @{}; foreach ($n in 'Again', 'Browse', 'Head', 'List', 'Take', 'Install', 'Uninstall', 'Back', 'Say') { $ui[$n] = $w.FindName($n) }
function Write-Say([string]$Text, [string]$Color = '#B6BAC0') { $ui.Say.Text = $Text; $ui.Say.Foreground = $Color }
function Update-Buttons {
    $p = $ui.List.SelectedItem; $ui.Install.IsEnabled = [bool]($p -and $p.Hook); $ui.Uninstall.IsEnabled = [bool]($p -and $p.Mine)
    $ui.Install.Content = if ($p -and $p.Mine) { 'Update' } else { 'Install' }
    $ui.Back.Visibility = if ($p -and (Test-File "$(Get-Kept $p.Mods)\list.txt")) { 'Visible' } else { 'Collapsed' }
}
function Show-Places([string]$Pick) {
    $script:places = @($script:places | ForEach-Object { New-Place $_.Name $_.Mods })
    $rows = @($script:places | ForEach-Object {
        $s, $c = if (-not $_.Hook) { 'ViceHook is missing', '#FFA08C' } elseif ($_.Mine) { 'Installed', '#4CCBB6' } elseif ($_.Name -eq 'Darner') { 'Ready', '#4CCBB6' } else { 'Ready, not tested yet', '#FFC45A' }
        $_ | Add-Member Status $s -PassThru | Add-Member Color $c -PassThru })
    $ui.List.ItemsSource = $rows
    $ui.Head.Text = if (-not $rows) { 'No emulator found' } elseif ($rows.Count -eq 1) { '1 emulator found' } else { "$($rows.Count) emulators found" }
    $i = $rows | Where-Object { $_.Mods -eq $Pick } | Select-Object -First 1; if (-not $i) { $i = $rows | Where-Object { $_.Hook } | Select-Object -First 1 }
    $ui.List.SelectedItem = $i; Update-Buttons
}
function Invoke-Step([scriptblock]$Do) {
    $p = $ui.List.SelectedItem; if (-not $p) { return }
    try { $t = & $Do $p; Show-Places $p.Mods; Write-Say ($t | Select-Object -Last 1) '#4CCBB6' } catch { Show-Places $p.Mods; Write-Say $_.Exception.Message '#FFA08C' }
}
$ui.List.Add_SelectionChanged({ Update-Buttons; $p = $ui.List.SelectedItem; if ($p -and -not $p.Hook) { Write-Say "ViceKeys needs ViceHook. Install it for $($p.Name) first: github.com/0x000NULL/vicehook. Then click Scan again." '#FFC45A' } else { Write-Say '' } })
$ui.Install.Add_Click({ Invoke-Step { param($p) Install-ViceKeys $p ([bool]$ui.Take.IsChecked) } })
$ui.Uninstall.Add_Click({ Invoke-Step { param($p) Uninstall-ViceKeys $p } })
$ui.Back.Add_Click({ Invoke-Step { param($p) Restore-TrueKeys $p.Mods } })
$ui.Again.Add_Click({ $w.Cursor = 'Wait'; Write-Say 'Looking through the PC ...'; $w.Dispatcher.Invoke([Action] { }, 'Render'); $script:places = @(Find-Places); $w.Cursor = $null; Show-Places ''; Write-Say '' })
$ui.Browse.Add_Click({
    $d = New-Object System.Windows.Forms.FolderBrowserDialog; $d.Description = "Pick your emulator's folder, or its mods folder"
    if ($d.ShowDialog() -ne 'OK') { return }
    $p = Get-PlaceOfFolder $d.SelectedPath
    if (-not $p) { Write-Say 'No emulator in that folder. Pick the folder with its .exe, or its mods folder.' '#FFA08C'; return }
    if (-not ($script:places | Where-Object { $_.Mods -eq $p.Mods })) { $script:places += $p }
    Show-Places $p.Mods
})
Show-Places ''
if (-not $places) { Write-Say "Click Browse and pick your emulator's folder." '#FFC45A' }
if ($Picture) {   # for the tests: a picture of the window
    $w.Add_ContentRendered({ $r = New-Object Windows.Media.Imaging.RenderTargetBitmap ([int]$w.ActualWidth), ([int]$w.ActualHeight), 96, 96, ([Windows.Media.PixelFormats]::Pbgra32); $r.Render($w)
        $e = New-Object Windows.Media.Imaging.PngBitmapEncoder; $e.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create($r)); $s = [IO.File]::Create($Picture); $e.Save($s); $s.Close(); $w.Close() })
}
[void]$w.ShowDialog()
