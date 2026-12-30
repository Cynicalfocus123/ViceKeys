# ViceKeys

Keyboard and mouse remapping for GTA 6 on PC, as a mod for the Darner launcher. Single player only.

**Status: first test.** There is no key window yet. This version answers one question: can a mod trigger a game action
(look behind, with Enter) without truekeys? The rest is built once that works in the game.

Made for Darner v2026.12.28.01 with ViceHook 0.37.0.

## Try the test

1. Close the game.
2. `powershell -ExecutionPolicy Bypass -File test\start-test.ps1`. It sets truekeys aside, puts the test in and starts the game.
3. On foot, hold Enter for about a second, a few times. A small box at the top left says what happened.
4. Close the game, then `powershell -ExecutionPolicy Bypass -File test\undo-test.ps1`. It puts everything back and shows the log.

The log is `%LOCALAPPDATA%\darner\mods\ViceKeys\look-behind-test.log`.

## Check your download

These are the SHA-256 checksums of the DLLs in `dist`, also in `dist/SHA256SUMS.txt`. Every build writes them anew.

<!-- sha256 -->
```
4f4d8503a30421266315b6af7e50888e8ec039f7cb5742c8eb71cc9fdef148a9 *ViceKeysTest.dll
```
<!-- /sha256 -->

In PowerShell, in the folder with the DLL: `(Get-FileHash ViceKeysTest.dll -Algorithm SHA256).Hash`. Capital and small letters don't matter. If the
rest differs, it isn't this file: don't use it.

## Where mods go

Darner reads `%LOCALAPPDATA%\darner\mods` only. It loads `.dll` files there itself and leaves `.asi` files to ViceHook.
The `plugins` folder is not read.

## Two key systems at once

F1 > Keyboard and mouse controls (`pc_controls` in `settings.ini`) has three choices. **Another program** turns off
Darner's TrueKeys and Darner's own controls. A separate `truekeys.dll` in `mods` still runs then, and has to be taken out.

## Build

`pip install ziglang`, then `./build.sh` (Git Bash). The result is `dist/ViceKeysTest.dll`, with new checksums.
`test/fake_vicehook.cpp` and `test/fake_game.cpp` try it on the desktop without the game.

## Tested

| | |
|---|---|
| On the desktop, with a stand-in for the game | way 1, way 2 when way 1 is ignored, finding truekeys under another file name |
| In the real game | nothing yet |

## License

GPL-3.0, see `LICENSE`. The way the second method finds and writes an action follows
[truekeys](https://github.com/FiveNine/truekeys) (GPL-3.0).
