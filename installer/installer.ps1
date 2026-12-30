# ViceKeys installer: looks for GTA 6 launchers on this PC, then opens a window to install or remove ViceKeys.
# It never edits Darner's native\bindings.ini or any other launcher file. GPL-3.0.
param(
    [ValidateSet('', 'Install', 'Uninstall', 'Scan')][string]$Action = '',
    [string]$Mods = '',
    [string[]]$Look = @(),
    [string]$Desktop = '',
    [string]$Dll = '',
    [string]$Exe = '',
    [string]$Sums = '',
    [switch]$NoShortcut,
    [switch]$Json
)
$ErrorActionPreference = 'Stop'
$Version = '0.13'
$Here = $PSScriptRoot
if (-not $Dll) { $Dll = Join-Path $Here 'ViceKeys.dll' }
if (-not $Exe) { $Exe = Join-Path $Here '..\ViceKeys.exe'; if (-not (Test-Path -LiteralPath $Exe)) { $Exe = Join-Path $Here 'ViceKeys.exe' } }
if (-not $Sums) { $Sums = Join-Path $Here 'SHA256SUMS.txt' }
if (-not (Test-Path -LiteralPath $Dll) -and (Test-Path -LiteralPath (Join-Path $Here '..\dist\ViceKeys.dll'))) {
    $Dll = Join-Path $Here '..\dist\ViceKeys.dll'; $Exe = Join-Path $Here '..\dist\ViceKeys.exe'; $Sums = Join-Path $Here '..\dist\SHA256SUMS.txt'
}
$script:Games = New-Object System.Collections.ArrayList

# ---- what is where ------------------------------------------------------------------------------------------------------
function Test-File([string]$Path) { $Path -and (Test-Path -LiteralPath $Path -PathType Leaf) }
function Test-Folder([string]$Path) { $Path -and (Test-Path -LiteralPath $Path -PathType Container) }
function New-Place([string]$Name, [string]$Folder) {
    $f = [IO.Path]::GetFullPath($Folder).TrimEnd('\')
    [pscustomobject]@{
        Name = $Name
        Mods = $f
        Hook = (Test-File "$f\ViceHook.dll")
        Mine = ((Test-File "$f\ViceKeys.dll") -or (Test-File "$f\ViceKeys.asi") -or (Test-File "$f\ViceKeys\ViceKeys.exe"))
    }
}
function Get-DarnerMods { if ($env:DARNER_HOME) { "$env:DARNER_HOME\mods" } else { "$env:LOCALAPPDATA\darner\mods" } }
function Select-Mods([string[]]$Folders) {
    foreach ($f in $Folders) { if (Test-File "$f\ViceHook.dll") { return $f } }
    foreach ($f in $Folders) { if (Test-Folder $f) { return $f } }
    $Folders[0]
}
function Get-LarpName([string]$Path) {
    if ($Path -match 'more-?better') { 'larp-more-better' } elseif ($Path -match 'nerr') { 'Nerr' } elseif ($Path -match 'larp-amd') { 'Larp-AMD' } else { 'larp' }
}
function Get-NameOfFolder([string]$Folder) {
    if ($Folder -eq (Get-DarnerMods) -or (Test-File "$Folder\..\game-folder.txt")) { return 'Darner' }
    switch -Regex ($Folder) {
        'vodka' { return 'VODKA' } 'revictory' { return 'ReVIctory' } 'victory' { return 'VIctory' }
        'larp' { return Get-LarpName $Folder } 'kovak' { return 'Kovak' } 'minixs' { return 'MiniXS' }
        'coroq' { return 'Coroq' } 'kelvaroq' { return 'Kelvaroq' }
    }
    'Other launcher'
}
function Get-PlaceOfProgram([string]$ExePath) {
    $at = Split-Path $ExePath -Parent; $l = $env:LOCALAPPDATA
    switch -Regex (Split-Path $ExePath -Leaf) {
        '^darner\.exe$' { return New-Place 'Darner' (Get-DarnerMods) }
        '^larp(-znver5|-alderlake)?\.exe$' {
            $list = @(); if ((Split-Path $at -Leaf) -eq 'bin') { $list += (Join-Path (Split-Path $at -Parent) 'mods') }
            return New-Place (Get-LarpName $ExePath) (Select-Mods ($list + "$at\mods" + "$l\larp\mods"))
        }
        '^vodka\.exe$' { return New-Place 'VODKA' (Select-Mods @("$at\mods", "$l\VODKA\mods")) }
        '^vodka-continued\.exe$' { return New-Place 'Vodka Continued' "$at\mods" }
        '^revictory\.exe$' { return New-Place 'ReVIctory' "$l\revictory\mods" }
        '^victory(-nvidia|-amd|-intel)?\.exe$' {
            $h = if ($env:VICTORY_HOME) { "$env:VICTORY_HOME\mods" } else { "$l\victory\mods" }
            return New-Place 'VIctory' (Select-Mods @($h, "$at\mods"))
        }
    }
}
function Get-PlaceOfFolder([string]$Folder) {
    if (-not (Test-Folder $Folder)) { return $null }
    if (Test-File "$Folder\ViceHook.dll") { return New-Place (Get-NameOfFolder $Folder) $Folder }
    foreach ($d in $Folder, "$Folder\bin", "$Folder\game") {
        if (Test-Folder $d) { foreach ($e in Get-ChildItem -LiteralPath $d -Filter *.exe -File) { $p = Get-PlaceOfProgram $e.FullName; if ($p) { return $p } } }
    }
    if (Test-Folder "$Folder\mods") { return New-Place (Get-NameOfFolder "$Folder\mods") "$Folder\mods" }
    if ((Split-Path $Folder -Leaf) -eq 'mods') { return New-Place (Get-NameOfFolder $Folder) $Folder }
}
function Get-StatusOf($Place) {
    if (-not $Place.Hook) { return 'ViceHook is missing' }
    if ($Place.Name -eq 'Darner') { return 'Ready' }
    'Not tested yet'
}
function Get-StatusColor([string]$Status) {
    if ($Status -eq 'ViceHook is missing') { '#FFA08C' }
    elseif ($Status -eq 'Ready') { '#4CCBB6' }
    else { '#FFC45A' }
}

# ---- looking through the PC ---------------------------------------------------------------------------------------------
function Find-Places {
    $found = [ordered]@{}; $script:Games.Clear()
    $add = {
        param($p)
        if ($p -and -not $found.Contains($p.Mods.ToLower())) {
            $found[$p.Mods.ToLower()] = $p
            if ($script:OnFound) { [void](& $script:OnFound $p) }
        }
    }
    $l = $env:LOCALAPPDATA
    if (-not $Look -or $Look.Count -eq 0) {
        if ((Test-Folder (Get-DarnerMods)) -or (Test-File "$l\darner\game-folder.txt")) { & $add (New-Place 'Darner' (Get-DarnerMods)) }
        foreach ($k in @('victory\mods', 'larp\mods', 'VODKA\mods', 'revictory\mods', 'larp-more-better\mods', 'CNF-Larp-Community\mods', 'CNF-Larp-AMD\mods', 'minixs\mods', 'AmericasLauncher\sources\vodka\target\release\mods')) {
            if (Test-Folder "$l\$k") { & $add (New-Place (Get-NameOfFolder "$l\$k") "$l\$k") }
        }
        foreach ($k in 'app.vglalala.vodka-rdna\mods', 'app.kovak\mods') {
            if (Test-Folder "$env:APPDATA\$k") { & $add (New-Place (Get-NameOfFolder "$env:APPDATA\$k") "$env:APPDATA\$k") }
        }
    }
    $skip = 'windows', '$recycle.bin', 'system volume information', 'node_modules', '.git', 'winsxs', 'programdata', 'recovery', 'perflogs', 'appdata', 'mods', 'vicekeys'
    $roots = if ($Look -and $Look.Count -gt 0) { $Look } else { [IO.DriveInfo]::GetDrives() | Where-Object { $_.DriveType -eq 'Fixed' -and $_.IsReady } | ForEach-Object { $_.RootDirectory.FullName } }
    $wanted = '^(darner|larp|larp-znver5|larp-alderlake|vodka|vodka-continued|victory|victory-nvidia|victory-amd|victory-intel|revictory|game_scarlett_master)\.exe$'
    $clock = [Diagnostics.Stopwatch]::StartNew(); $limit = 60
    foreach ($r in $roots) {
        if (-not (Test-Folder $r)) { continue }
        $queue = New-Object 'System.Collections.Generic.Queue[object]'; $queue.Enqueue(@($r, 0))
        while ($queue.Count -and $clock.Elapsed.TotalSeconds -lt $limit) {
            if ($script:StopLooking) { return }
            $dir, $depth = $queue.Dequeue()
            if ($script:OnFolder) { [void](& $script:OnFolder $dir) }
            try {
                foreach ($e in [IO.Directory]::EnumerateFiles($dir, '*.exe')) {
                    $n = [IO.Path]::GetFileName($e); if ($n -notmatch $wanted) { continue }
                    if ($n -eq 'game_scarlett_master.exe') { [void]$script:Games.Add($dir) } else { & $add (Get-PlaceOfProgram $e) }
                }
                if ($depth -lt 5) {
                    foreach ($d in [IO.Directory]::EnumerateDirectories($dir)) {
                        $leaf = [IO.Path]::GetFileName($d).ToLower()
                        if ($skip -notcontains $leaf -and -not ([IO.File]::GetAttributes($d) -band [IO.FileAttributes]::ReparsePoint)) { $queue.Enqueue(@($d, ($depth + 1))) }
                    }
                }
            } catch { }
        }
    }
    @($found.Values)
}

# ---- doing it -----------------------------------------------------------------------------------------------------------
function Assert-Closed {
    $p = Get-Process -Name darner, darner-native, larp, larp-znver5, larp-alderlake, vodka, vodka-continued, victory*, revictory, game_scarlett_master -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($p) { throw "Close the game first ($($p.Name) is running)." }
}
function Assert-Checksums {
    foreach ($pair in @(@($Dll, 'ViceKeys.dll'), @($Exe, 'ViceKeys.exe'))) {
        $file, $name = $pair
        if (-not (Test-File $file)) { throw "$name is missing. Extract the whole ZIP again." }
        if (-not (Test-File $Sums)) { throw 'SHA256SUMS.txt is missing. Extract the whole ZIP again.' }
        $hash = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash
        $ok = Get-Content -LiteralPath $Sums | Where-Object { $_ -match ('^' + $hash + ' \*' + [regex]::Escape($name) + '$') }
        if (-not $ok) { throw "$name does not match its SHA-256 checksum. Download the ZIP again." }
    }
}
function Install-ViceKeys($Place) {
    Assert-Closed; $f = $Place.Mods
    if (-not (Test-File "$f\ViceHook.dll")) { throw "ViceHook.dll is not in $f. Install ViceHook first: github.com/0x000NULL/vicehook" }
    Assert-Checksums
    New-Item -ItemType Directory -Path "$f\ViceKeys" -Force | Out-Null
    $darner = $Place.Name -eq 'Darner'
    $to = if ($darner) { 'ViceKeys.dll' } else { 'ViceKeys.asi' }
    $other = if ($darner) { 'ViceKeys.asi' } else { 'ViceKeys.dll' }
    Copy-Item -LiteralPath $Dll -Destination "$f\$to" -Force
    if (Test-File "$f\$other") { Remove-Item -LiteralPath "$f\$other" -Force }
    Copy-Item -LiteralPath $Exe -Destination "$f\ViceKeys\ViceKeys.exe" -Force
    foreach ($extra in @('LICENSE.txt')) {
        $from = Join-Path $Here $extra
        if (Test-File $from) { Copy-Item -LiteralPath $from -Destination "$f\ViceKeys\$extra" -Force }
    }
    if (-not $NoShortcut) {
        $desk = if ($Desktop) { $Desktop } else { [Environment]::GetFolderPath('Desktop') }
        New-Item -ItemType Directory -Path $desk -Force | Out-Null
        $shell = New-Object -ComObject WScript.Shell
        $link = $shell.CreateShortcut((Join-Path $desk 'ViceKeys.lnk'))
        $link.TargetPath = "$f\ViceKeys\ViceKeys.exe"; $link.WorkingDirectory = "$f\ViceKeys"; $link.Description = 'ViceKeys keybind editor'
        $link.IconLocation = "$f\ViceKeys\ViceKeys.exe,0"; $link.Save()
    }
    "ViceKeys is installed for $($Place.Name).`nNow go back to the folder and click ViceKeys.exe to set your keys. You can also use the ViceKeys shortcut on your desktop.`nThen start the game through $($Place.Name), the way you always do.`nYou can change keys while the game runs: click Save, no restart needed."
}
function Uninstall-ViceKeys($Place) {
    Assert-Closed; $f = $Place.Mods; $n = 0
    foreach ($x in @("$f\ViceKeys.dll", "$f\ViceKeys.asi", "$f\ViceKeys\ViceKeys.exe", "$f\ViceKeys\LICENSE.txt", "$f\ViceKeys\NOTICE.txt")) {
        if (Test-File $x) { Remove-Item -LiteralPath $x -Force; $n++ }
    }
    $desks = @(if ($Desktop) { $Desktop } else { [Environment]::GetFolderPath('Desktop') })
    foreach ($desk in ($desks | Select-Object -Unique)) {
        $lnk = Join-Path $desk 'ViceKeys.lnk'; if (Test-File $lnk) { Remove-Item -LiteralPath $lnk -Force; $n++ }
    }
    if ($n) { "ViceKeys is uninstalled from $($Place.Name). Your saved keys in $f\ViceKeys were kept." }
    else { 'ViceKeys was not installed there.' }
}

if ($Action -and $Action -ne 'Scan') {
    try {
        $p = Get-PlaceOfFolder $Mods; if (-not $p) { throw "No mods folder found at $Mods" }
        switch ($Action) { 'Install' { Install-ViceKeys $p } 'Uninstall' { Uninstall-ViceKeys $p } }
        exit 0
    } catch { Write-Host $_.Exception.Message -ForegroundColor Red; exit 1 }
}

# The window opens at once and looks for launchers while it is open; only -Action Scan looks first.
$places = @(if ($Action -eq 'Scan') { Find-Places })
$rows = @($places | ForEach-Object { $status = Get-StatusOf $_; $_ | Add-Member Status $status -PassThru | Add-Member Color (Get-StatusColor $status) -PassThru })
if ($Action -eq 'Scan') {
    if ($Json) { ConvertTo-Json -InputObject @($rows) -Depth 4 }
    else { $rows | Select-Object Name, Mods, Hook, Mine, Status | Format-Table -AutoSize | Out-String -Width 220 }
    exit 0
}

# ---- the window ---------------------------------------------------------------------------------------------------------
Add-Type -AssemblyName PresentationFramework, PresentationCore, WindowsBase, System.Windows.Forms
[xml]$xaml = @'
<Window xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation" xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml" Title="ViceKeys" Width="880" Height="650" MinWidth="720" MinHeight="540"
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
    <StackPanel><TextBlock Text="ViceKeys" FontFamily="Bahnschrift" FontSize="34" FontWeight="Bold"/><TextBlock Text="Your keys for GTA 6. Pick your launcher, then install." Foreground="#B6BAC0" Margin="0,2,0,18"/></StackPanel>
    <DockPanel Grid.Row="1" Margin="0,0,0,10"><StackPanel DockPanel.Dock="Right" Orientation="Horizontal"><Button x:Name="Again" Content="Scan again" Padding="14,7" Margin="0,0,8,0"/><Button x:Name="Browse" Content="Browse..." Padding="14,7"/></StackPanel><TextBlock x:Name="Head" FontSize="18" FontWeight="SemiBold" VerticalAlignment="Center"/></DockPanel>
    <ListBox x:Name="List" Grid.Row="2" Background="Transparent" BorderThickness="0" HorizontalContentAlignment="Stretch" ScrollViewer.HorizontalScrollBarVisibility="Disabled">
      <ListBox.ItemTemplate><DataTemplate><DockPanel><TextBlock DockPanel.Dock="Right" Text="{Binding Status}" Foreground="{Binding Color}" VerticalAlignment="Center" Margin="16,0,0,0"/>
        <StackPanel><TextBlock Text="{Binding Name}" FontSize="17" FontWeight="SemiBold" Foreground="#F5F2EC"/><TextBlock Text="{Binding Mods}" FontSize="13" Foreground="#B6BAC0" TextTrimming="CharacterEllipsis" ToolTip="{Binding Mods}"/></StackPanel></DockPanel></DataTemplate></ListBox.ItemTemplate>
    </ListBox>
    <StackPanel Grid.Row="3" Orientation="Horizontal" Margin="0,12,0,12"><Button x:Name="Install" Content="Install" Background="#FF7F45" Foreground="#16130F" FontWeight="SemiBold" Padding="44,11" Margin="0,0,10,0" IsDefault="True"/><Button x:Name="Uninstall" Content="Uninstall" Margin="0,0,10,0"/><Button x:Name="Close" Content="Close" Margin="0,0,10,0"/></StackPanel>
    <TextBlock x:Name="Work" Grid.Row="5" FontSize="13" TextTrimming="CharacterEllipsis" Margin="2,4,0,0" Foreground="#8A9099"/>
    <TextBlock x:Name="Say" Grid.Row="4" TextWrapping="Wrap" MinHeight="100" Margin="2,4,0,0" Foreground="#B6BAC0"/>
  </Grid>
</Window>
'@
$w = [Windows.Markup.XamlReader]::Load((New-Object System.Xml.XmlNodeReader $xaml))
$ui = @{}; foreach ($n in 'Again', 'Browse', 'Work', 'Head', 'List', 'Install', 'Uninstall', 'Close', 'Say') { $ui[$n] = $w.FindName($n) }
function Write-Say([string]$Text, [string]$Color = '#B6BAC0') { $ui.Say.Text = $Text; $ui.Say.Foreground = $Color }
function Update-Buttons {
    $p = $ui.List.SelectedItem
    $ui.Install.IsEnabled = [bool]($p -and $p.Hook)
    $ui.Uninstall.IsEnabled = [bool]($p -and $p.Mine)
}
function Show-Places([string]$Pick) {
    $script:places = @($script:places | ForEach-Object { New-Place $_.Name $_.Mods })
    $script:rows = @($script:places | ForEach-Object { $status = Get-StatusOf $_; $_ | Add-Member Status $status -PassThru | Add-Member Color (Get-StatusColor $status) -PassThru })
    $ui.List.ItemsSource = $script:rows
    if (-not $script:Looking) { $ui.Head.Text = if (-not $script:rows) { 'No launcher found' } elseif ($script:rows.Count -eq 1) { '1 launcher found' } else { "$($script:rows.Count) launchers found" } }
    $i = $script:rows | Where-Object { $_.Mods -eq $Pick } | Select-Object -First 1
    if (-not $i) { $i = $script:rows | Where-Object { $_.Hook } | Select-Object -First 1 }
    if (-not $i -and $script:rows.Count) { $i = $script:rows[0] }
    $ui.List.SelectedItem = $i; Update-Buttons
}
function Invoke-Step([scriptblock]$Do) {
    $p = $ui.List.SelectedItem; if (-not $p) { return }
    try { $t = & $Do $p; Show-Places $p.Mods; Write-Say ($t | Select-Object -Last 1) '#4CCBB6' }
    catch { Show-Places $p.Mods; Write-Say $_.Exception.Message '#FFA08C' }
}
$ui.List.Add_SelectionChanged({
    Update-Buttons; if ($script:KeepSay) { return }; $p = $ui.List.SelectedItem
    if ($p -and -not $p.Hook) { Write-Say "ViceKeys needs ViceHook. Install it for $($p.Name) first: github.com/0x000NULL/vicehook. Then click Scan again." '#FFC45A' }
    elseif ($p) { Write-Say $(if ($script:Looking) { $LookHint } else { '' }) }
})
$ui.Install.Add_Click({ Invoke-Step { param($p) Install-ViceKeys $p } })
$ui.Uninstall.Add_Click({ Invoke-Step { param($p) Uninstall-ViceKeys $p } })
$ui.Close.Add_Click({ $w.Close() })
$script:Looking = $false; $script:StopLooking = $false; $script:KeepSay = $false
$LookHint = 'Close the game first. Then pick a launcher and click Install, you do not have to wait. Looking takes at most one minute.'
function Start-Looking {
    if ($script:Looking) { return }
    $script:Looking = $true; $script:places = @(); Show-Places ''; $ui.Again.IsEnabled = $false; $ui.Browse.IsEnabled = $false
    $ui.Head.Text = 'Looking for launchers ...'; Write-Say $LookHint; $script:LookTime = [Diagnostics.Stopwatch]::StartNew(); $script:LastShown = -1000
    $script:OnFound = {
        param($p)
        $pick = if ($ui.List.SelectedItem) { $ui.List.SelectedItem.Mods } else { '' }
        if (-not ($script:places | Where-Object { $_.Mods -eq $p.Mods })) { $script:places += $p }
        $script:KeepSay = [bool]$pick; Show-Places $pick; $script:KeepSay = $false   # a message about an install stays
    }
    $script:OnFolder = {   # keep the window alive and say what is going on
        param($dir)
        $ms = $script:LookTime.ElapsedMilliseconds; if ($ms - $script:LastShown -lt 100) { return }
        $script:LastShown = $ms; $n = @($script:places).Count
        $ui.Head.Text = "Looking for launchers ... $n found"
        $ui.Work.Text = "Looking in $dir"
        $w.Dispatcher.Invoke([Action] { }, 'Background')
    }
    try { [void](Find-Places) } finally { $script:OnFound = $null; $script:OnFolder = $null; $script:Looking = $false }
    if ($script:StopLooking) { return }
    if ($ui.Say.Text -eq $LookHint) { Write-Say '' }
    $ui.Work.Text = ''; $ui.Again.IsEnabled = $true; $ui.Browse.IsEnabled = $true
    $script:KeepSay = $true; Show-Places $(if ($ui.List.SelectedItem) { $ui.List.SelectedItem.Mods } else { '' }); $script:KeepSay = $false
    if (-not $script:places) { Write-Say "No launcher found. Click Browse and pick your launcher's folder." '#FFC45A' }
}
$ui.Again.Add_Click({ Start-Looking })
$ui.Browse.Add_Click({
    $d = New-Object System.Windows.Forms.FolderBrowserDialog; $d.Description = "Pick your launcher's folder, or its mods folder"
    if ($d.ShowDialog() -ne 'OK') { return }
    $p = Get-PlaceOfFolder $d.SelectedPath
    if (-not $p) { Write-Say 'No launcher in that folder. Pick the folder with its .exe, or its mods folder.' '#FFA08C'; return }
    if (-not ($script:places | Where-Object { $_.Mods -eq $p.Mods })) { $script:places += $p }
    Show-Places $p.Mods
})
$w.Add_ContentRendered({ Start-Looking })
$w.Add_Closed({ $script:StopLooking = $true })
[void]$w.ShowDialog()
