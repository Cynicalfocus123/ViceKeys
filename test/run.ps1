# Desktop tests for ViceKeys. Builds the test programs with ziglang, runs the engine/window tests, then runs
# ViceKeys.dll in the fake game as Darner with game-folder.txt and native\bindings.ini. The fake game supplies
# the input-update hook and clears action rows before ViceKeys writes. It never edits bindings.ini.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$out = Join-Path $PSScriptRoot ('artifacts\run-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Force -Path $out | Out-Null
$env:ZIG_GLOBAL_CACHE_DIR = Join-Path $root '.zig-global'
$env:ZIG_LOCAL_CACHE_DIR = Join-Path $root '.zig-cache'
New-Item -ItemType Directory -Force -Path $env:ZIG_GLOBAL_CACHE_DIR,$env:ZIG_LOCAL_CACHE_DIR | Out-Null
$script:passed = 0
function Build([string[]]$ZigArgs) { & python -m ziglang @ZigArgs; if ($LASTEXITCODE) { throw "zig build failed ($LASTEXITCODE)" } }
function Check([bool]$ok, [string]$message) { if (-not $ok) { throw $message } }
function Pass([string]$message) { $script:passed++; Write-Host "[PASS] $message" }

$dll = Join-Path $root 'dist\ViceKeys.dll'
if (-not (Test-Path -LiteralPath $dll)) { throw 'Build dist\ViceKeys.dll first.' }
$engine = @('c++','-target','x86_64-windows-gnu','-std=c++17','-O2','-DUNICODE','-Wall','-Wextra','-Wno-missing-field-initializers')
Build ($engine + @((Join-Path $root 'test\editor_tests.cpp'),(Join-Path $root 'src\editor.cpp'),(Join-Path $root 'src\core.cpp'),(Join-Path $root 'src\keys.cpp'),(Join-Path $root 'src\store.cpp'),'-o',(Join-Path $out 'editor_tests.exe'),'-luser32'))
Build ($engine + @((Join-Path $root 'test\fake_vicehook.cpp'),'-shared','-o',(Join-Path $out 'fake_vicehook.dll')))
Build ($engine + @((Join-Path $root 'test\fake_game.cpp'),'-o',(Join-Path $out 'fake_game.exe')))
Build ($engine + @((Join-Path $root 'test\dump_ini.cpp'),(Join-Path $root 'src\core.cpp'),(Join-Path $root 'src\keys.cpp'),(Join-Path $root 'src\store.cpp'),'-o',(Join-Path $out 'dump_ini.exe')))
Build ($engine + @((Join-Path $root 'src\app.cpp'),(Join-Path $root 'src\editor.cpp'),(Join-Path $root 'src\store.cpp'),(Join-Path $root 'src\core.cpp'),(Join-Path $root 'src\keys.cpp'),'-o',(Join-Path $out 'ViceKeys-console.exe'),'-Wl,--subsystem,console','-luser32','-lgdi32','-lcomdlg32','-lshell32','-lole32'))

Write-Host '--- Step 2: editor model and file checks ---'
& (Join-Path $out 'editor_tests.exe') (Join-Path $out 'editor-data') 2>&1 | ForEach-Object { Write-Host $_ }
if ($LASTEXITCODE) { throw "editor tests failed ($LASTEXITCODE)" }

function New-DarnerCase([string]$name) {
    $case = Join-Path $out $name
    $mods = Join-Path $case 'mods'
    $game = Join-Path $case 'game'
    New-Item -ItemType Directory -Force -Path $mods,(Join-Path $game 'native') | Out-Null
    Copy-Item -LiteralPath (Join-Path $out 'fake_vicehook.dll') -Destination (Join-Path $mods 'ViceHook.dll') -Force
    Copy-Item -LiteralPath $dll -Destination (Join-Path $mods 'ViceKeys.dll') -Force
    Set-Content -LiteralPath (Join-Path $case 'game-folder.txt') -Value 'game' -Encoding Ascii
    $bindings = Join-Path $game 'native\bindings.ini'
    Set-Content -LiteralPath $bindings -Encoding Ascii -Value @('[controls]','MoveUp = W','Jump = Space','LookBehind = Enter','MenuAccept = Enter','MenuBack = Backspace')
    return [pscustomobject]@{ Case = $case; Mods = $mods; Bindings = $bindings; BindingsHash = (Get-FileHash -LiteralPath $bindings).Hash }
}
function Run-InCase($c, [switch]$Scenario, [switch]$Many, [switch]$BadBytes, [switch]$RedirectedCall, [int]$Wait = 10000) {
    $env:FAKE_SCENARIO = if ($Scenario) { '1' } else { $null }
    $env:FAKE_MANY = if ($Many) { '1' } else { $null }
    $env:FAKE_INPUT_BAD = if ($BadBytes) { '1' } else { $null }
    $env:FAKE_CALL_REDIRECTED = if ($RedirectedCall) { '1' } else { $null }
    $env:FAKE_WAIT = [string]$Wait
    Push-Location $c.Case
    try { $text = & (Join-Path $out 'fake_game.exe') 'mods\ViceHook.dll' 'mods\ViceKeys.dll' 2>&1 | Out-String } finally { Pop-Location }
    @('FAKE_SCENARIO','FAKE_MANY','FAKE_INPUT_BAD','FAKE_CALL_REDIRECTED','FAKE_CHANGE_COMMAND','FAKE_WAIT') | ForEach-Object { Remove-Item "Env:$_" -ErrorAction SilentlyContinue }
    $logPath = Join-Path $c.Mods 'ViceKeys\vicekeys.log'
    $log = if (Test-Path -LiteralPath $logPath) { Get-Content -LiteralPath $logPath -Raw } else { '' }
    Set-Content -LiteralPath (Join-Path $c.Case 'output.txt') -Value $text -Encoding UTF8
    Check ((Get-FileHash -LiteralPath $c.Bindings).Hash -eq $c.BindingsHash) 'native\bindings.ini was changed'
    $backups = @(Get-ChildItem -LiteralPath (Join-Path $c.Mods 'ViceKeys') -Filter 'darner-keys-*' -ErrorAction SilentlyContinue)
    Check ($backups.Count -eq 0) 'Darner key backup files were created'
    Check ($log -match 'DARNER_PC_CONTROLS=external') 'lookAround did not set DARNER_PC_CONTROLS=external'
    return [pscustomobject]@{ Text = $text; Log = $log }
}
function Run-Basic([string]$name, [switch]$BadBytes, [switch]$RedirectedCall) {
    $c = New-DarnerCase $name
    $r = Run-InCase $c -BadBytes:$BadBytes -RedirectedCall:$RedirectedCall -Wait 10000
    if ($BadBytes) {
        Check ($r.Log -match 'input-update function bytes differ') "${name}: bad bytes were not reported"
        Check ($r.Log -notmatch 'PROOF W' -and $r.Text -notmatch 'the game: MOVE_UD ON') "${name}: wrote actions although the bytes did not match"
        Pass "${name}: running as Darner; wrong hook bytes refused, no actions, bindings.ini untouched, DARNER_PC_CONTROLS=external"
    } else {
        Check ($r.Log -match 'input-update hook installed') "${name}: hook was not installed"
        Check ($r.Text -match 'the game: MOVE_UD ON' -and $r.Text -match 'the game: LOOK_BEHIND ON') "${name}: W or Enter did not reach the game"
        Check (([regex]::Matches($r.Text, 'the game: JUMP ON')).Count -eq 2) "${name}: JUMP should appear for Space and after remapping it to L"
        Check ($r.Log -match 'PROOF state=foot_armed key=W .*result=PASS' -and $r.Log -match 'PROOF state=foot_armed key=Enter .*result=PASS' -and $r.Log -match 'PROOF state=foot_armed key=Space .*result=PASS') "${name}: movement or camera proof is missing"
        if ($RedirectedCall) { Check ($r.Log -match '\(redirected; that is allowed\)') "${name}: redirected call was not logged" }
        $times = [regex]::Matches($r.Log, 'HOOK own time: longest ([0-9.]+) ms .* (PASS|FAIL)')
        Check ($times.Count -gt 0) "${name}: the hook timing was not logged"
        foreach ($t in $times) { Check ($t.Groups[2].Value -eq 'PASS' -and [double]$t.Groups[1].Value -lt 1.0) "${name}: hook own time reached $($t.Groups[1].Value) ms" }
        Pass "${name}: running as Darner; W and Space move, Enter looks behind, live L remap works, hook own time under 1 ms"
    }
}
Write-Host '--- Step 1: fake game as Darner ---'
Run-Basic 'hook-good'
Run-Basic 'hook-redirected-call' -RedirectedCall
Run-Basic 'hook-bad-bytes' -BadBytes

# One complete scenario: every screen, a 300 ms freeze, pause controls, phone, Alt+Tab, F14+F24,
# mouse wheel, weapon wheel, hidden wheel mapping, a partial mapping rebuild and mouse camera.
$c = New-DarnerCase 'darner-scenario'
$r = Run-InCase $c -Scenario -Wait 9000
$o = $r.Text; $l = $r.Log
Check ($o -match 'CONTROL DARNER_PC_CONTROLS=external') 'scenario: DARNER_PC_CONTROLS was not external'
Check ($o -match 'STATE t=\d+ code=83 ' -and $o -match 'STATE t=\d+ code=80 ' -and $o -match 'STATE t=\d+ code=2 ' -and $o -match 'STATE t=\d+ code=0 ' -and $o -match 'STATE t=\d+ code=10 ' -and $o -match 'STATE t=\d+ code=8 ' -and $o -match 'STATE t=\d+ code=4 ') 'scenario: the startup/loading/world/pause/map/start state sequence was not seen'
Check ($o -match 'PUSH t=\d+ state=83 phone=0 code=38 down') 'scenario: mouse wheel did not work in the first start-menu state (83)'
Check ($o -match 'PUSH t=\d+ state=80 phone=0 code=38 down') 'scenario: mouse wheel did not work while loading (state 80)'
Check ($o -match 'PUSH t=\d+ state=2 phone=0 code=38 down') 'scenario: mouse wheel did not work while loading (state 2)'
$freezeStartMatch = [regex]::Match($o, 'SCRIPT t=25\d\d allowed=0'); $freezeEndMatch = [regex]::Match($o, 'SCRIPT t=28\d\d allowed=1')
Check ($freezeStartMatch.Success -and $freezeEndMatch.Success -and $freezeEndMatch.Index -gt $freezeStartMatch.Index) 'scenario: the 300 ms script freeze was not seen'
$freezeStart = $freezeStartMatch.Index; $freezeEnd = $freezeEndMatch.Index
$wheelInFreeze = [regex]::Match($o.Substring($freezeStart, $freezeEnd - $freezeStart), 'PUSH t=\d+ state=10 phone=0 code=38 down')
Check ($wheelInFreeze.Success) 'scenario: mouse wheel did not work during the 300 ms freeze in pause'
Check ($o -match 'PUSH t=\d+ state=10 phone=0 code=1 down' -and $o -match 'PUSH t=\d+ state=10 phone=0 code=127 down' -and $o -match 'PUSH t=\d+ state=10 phone=0 code=8 down') 'scenario: pause-menu accept/back/mouse navigation did not reach the game'
Check ($o -match 'PUSH t=\d+ state=8 phone=0 code=40 down') 'scenario: mouse wheel did not work in the map'
Check ($o -match 'PUSH t=\d+ state=0 phone=1 code=40 down') 'scenario: mouse wheel did not work on the phone screen'
Check ($o -match 'PUSH t=\d+ state=4 phone=0 code=38 down' -and $o -match 'SCRIPT t=64\d\d allowed=0') 'scenario: keys did not work after going back to the start menu'
Check ($o -match 'ACTION t=\d+ LOOK_LR ON' -and $o -match 'CAMERA t=\d+ LOOK_LR=(0\.[0-9]+)') 'scenario: mouse camera left/right did not move'
Check ($o -match 'CAMERA t=5[0-9]{3} LOOK_LR=0\.0000 LOOK_UD=-0\.[0-9]+') 'scenario: mouse camera up/down did not move downwards without invert'
Check ($o -match 'ACTION t=\d+ SPECIAL_ABILITY ON' -and $o -match 'ACTION t=\d+ SPECIAL_ABILITY off') 'scenario: F14+F24 did not activate and release focus'
Check ($o -match 'ACTION t=45\d\d MOVE_UD ON' -and $o -match 'FRONT t=\d+ inFront=0' -and $o -match 'ACTION t=\d+ MOVE_UD off') 'scenario: a held key did not release on Alt+Tab'
$frontOffMatch = [regex]::Match($o, 'FRONT t=\d+ inFront=0'); $frontOnMatch = [regex]::Match($o, 'FRONT t=\d+ inFront=1'); $moveOnAgain = [regex]::Match($o, 'ACTION t=49\d\d MOVE_UD ON')
Check ($frontOffMatch.Success -and $frontOnMatch.Success -and $frontOnMatch.Index -gt $frontOffMatch.Index -and $moveOnAgain.Index -gt $frontOnMatch.Index) 'scenario: a held key did not come back after Alt+Tab'
$moveOffEnd = [regex]::Match($o, 'ACTION t=52\d\d MOVE_UD off')
Check ($moveOffEnd.Success -and -not ($o.Substring($moveOffEnd.Index) -match 'MOVE_UD ON')) 'scenario: a key stuck after Alt+Tab release'
Check ($o -match 'ACTION t=\d+ OPEN_WHEEL_MENU ON' -and $o -match 'PUSH t=58\d\d state=0 phone=0 code=38 down' -and $o -match 'ACTION t=\d+ OPEN_WHEEL_MENU off') 'scenario: weapon wheel or its mouse wheel failed'
Check ($o -match 'REBUILD_START' -and $o -match 'REBUILT t=\d+ JUMP mapping' -and $o -match 'REBUILD_END' -and $o -match 'ACTION t=60\d\d JUMP ON') 'scenario: a partially rebuilt mapping did not bind immediately'
Check ($l -match 'hidden weapon-wheel mapping at game\+0x05091FF0') 'scenario: the hidden LB mapping was not rebound'
Check (([regex]::Matches($l, 'mapping rebuild ended: checking all native bindings now')).Count -ge 1) 'scenario: rebuild-end check was not triggered immediately'
Check (([regex]::Matches($l, 'native key bindings installed immediately')).Count -ge 2) 'scenario: native mappings were not re-installed after the partial rebuild'
$times = [regex]::Matches($l, 'HOOK own time: longest ([0-9.]+) ms .* (PASS|FAIL)')
Check ($times.Count -gt 0) 'scenario: hook own time was not logged'
foreach ($t in $times) { Check ($t.Groups[2].Value -eq 'PASS' -and [double]$t.Groups[1].Value -lt 1.0) "scenario: hook own time reached $($t.Groups[1].Value) ms" }
Pass 'darner-scenario: every screen, 300 ms freeze fallback, pause controls, phone, Alt+Tab, F14+F24, wheel, weapon wheel, hidden LB mapping, partial rebuild, mouse camera'
$mainMaxLr = 0.0
foreach ($t in [regex]::Matches($o, 'CAMERA t=\d+ LOOK_LR=([0-9.]+)')) { if ([double]$t.Groups[1].Value -gt $mainMaxLr) { $mainMaxLr = [double]$t.Groups[1].Value } }

# Mouse camera options: invert Y and a lower sensitivity, using the default file with two options changed.
$c = New-DarnerCase 'camera-options'
$ini = Join-Path $c.Mods 'ViceKeys\vicekeys.ini'; New-Item -ItemType Directory -Force -Path (Split-Path -Parent $ini) | Out-Null
& (Join-Path $out 'dump_ini.exe') $ini
Check ($LASTEXITCODE -eq 0) 'camera-options: default ini was not written'
$text = [IO.File]::ReadAllText($ini).Replace('invert_y = off','invert_y = on').Replace('mouse_sensitivity = 8.0','mouse_sensitivity = 4.0')
[IO.File]::WriteAllText($ini, $text, (New-Object Text.UTF8Encoding($false)))
$r = Run-InCase $c -Scenario -Wait 5700
Check ($r.Text -match 'CAMERA t=\d+ LOOK_LR=[0-9.]+ LOOK_UD=0\.[0-9]+') 'camera-options: invert_y did not invert mouse look up/down'
$maxLr = 0.0
foreach ($t in [regex]::Matches($r.Text, 'CAMERA t=\d+ LOOK_LR=([0-9.]+)')) { if ([double]$t.Groups[1].Value -gt $maxLr) { $maxLr = [double]$t.Groups[1].Value } }
Check ($maxLr -gt 0.02 -and $maxLr -lt ($mainMaxLr * 0.75)) "camera-options: sensitivity 4.0 was not slower than 8.0 (4.0 max $maxLr, 8.0 max $mainMaxLr)"
Pass "camera-options: invert_y=on flips vertical mouse look; sensitivity 4.0 lowers the response (max $maxLr vs $mainMaxLr)"

# Several hundred mappings: the hook checks twice a second and starts an immediate check on rebind edges.
$c = New-DarnerCase 'many-mappings'
$r = Run-InCase $c -Scenario -Many -Wait 7000
Check ($r.Log -match 'native key bindings installed immediately[^\r\n]*5 actions, 300 mappings') 'many-mappings: 300 mappings were not installed'
$times = [regex]::Matches($r.Log, 'HOOK own time: longest ([0-9.]+) ms .* (PASS|FAIL)')
Check ($times.Count -ge 2) 'many-mappings: repeated timing reports were not logged'
foreach ($t in $times) { Check ($t.Groups[2].Value -eq 'PASS' -and [double]$t.Groups[1].Value -lt 1.0) "many-mappings: hook own time reached $($t.Groups[1].Value) ms with 300 mappings" }
Pass 'many-mappings: 300 mappings, immediate binding, repeated checks, and hook own time (including sourceLookupDispatch) stays under 1 ms'

Write-Host '--- Step 2: a change made by the editor reaches the running fake game ---'
$c = New-DarnerCase 'live-editor-change'
$changeExe = Join-Path $out 'ViceKeys-console.exe'
$target = Join-Path $c.Mods 'ViceKeys'
$env:FAKE_CHANGE_COMMAND = '"{0}" --folder="{1}" --change="foot/JUMP/L"' -f $changeExe, $target
$r = Run-InCase $c -Wait 10000
Check ($r.Log -match 'the keys changed') 'live-editor-change: the DLL did not notice the editor save'
Check ($r.Text -match 'the game: JUMP ON') 'live-editor-change: the new L key did not reach the game'
Check (([regex]::Matches($r.Text, 'the game: JUMP ON')).Count -eq 2) 'live-editor-change: JUMP should fire on Space and on the newly saved L'
Check ((Get-Content -LiteralPath (Join-Path $target 'vicekeys.ini') -Raw) -match 'L = JUMP') 'live-editor-change: L = JUMP was not saved by the editor'
Pass 'live-editor-change: ViceKeys.exe changed a key and saved it while the fake game was running; the DLL reloaded it without a restart'

Write-Host "All desktop tests passed ($($script:passed) test groups). Artifacts: $out"
