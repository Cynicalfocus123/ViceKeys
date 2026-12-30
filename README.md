# ViceKeys

Keyboard and mouse remapping for GTA 6 on PC, as a mod for the Darner launcher. Single player only. It does not use truekeys.

**Status: early.** The key window works with one action so far: look behind, on foot. It isn't tested in the real game yet.
The other actions come once that works there.

Made for Darner v2026.12.28.01 with ViceHook 0.37.0.

## Install

1. Close the game.
2. `powershell -ExecutionPolicy Bypass -File scripts\install.ps1`. It checks the DLL, takes truekeys out and puts ViceKeys in.
   Nothing is deleted: truekeys goes to `%LOCALAPPDATA%\darner\truekeys-removed`.
3. Start the game with `powershell -ExecutionPolicy Bypass -File scripts\play.ps1`. That keeps Darner's built-in TrueKeys off.
   Darner's own controls do everything ViceKeys doesn't do yet.

## Use

Press **-** in the game to open the window. The game gets no keys or clicks while it is open.

| | |
|---|---|
| Move | drag a colored key onto another key |
| Push | click the key, **Press new key**, then press any key, mouse button or turn the wheel |
| Set | click an empty key and pick the action, or drag the action from "Without a key" |
| Delete | **Delete**, the Delete key, or drag the key to "Drop here to delete" |
| Undo | takes back each change since the last start |

A change is saved at once and works right away. If the new key is in use, ViceKeys offers to swap the two. An action you delete
stays listed under "Without a key". Esc can't be used, and neither can the key that opens the window.

Settings are in `mods\ViceKeys\vicekeys.ini`, with a copy from before each change in `backups` (the newest 60).
`open_key` there changes the key for the window. It can't be J, Esc or a mouse button.
The log is `mods\ViceKeys\vicekeys.log`.

The Fn key can't be used: laptops don't tell Windows about it. Keys that other programs use are shown dimmed.

## Uninstall

Close the game, then `powershell -ExecutionPolicy Bypass -File scripts\uninstall.ps1`.
To have truekeys again: `powershell -ExecutionPolicy Bypass -File scripts\bring-back-truekeys.ps1`.

## Check your download

These are the SHA-256 checksums of the DLLs in `dist`, also in `dist/SHA256SUMS.txt`. Every build writes them anew.

<!-- sha256 -->
```
48faf6bf60f3c3ae46742ddb7d9915613f826ebee0d514d9f5d2c5089672bc4b *ViceKeys.dll
```
<!-- /sha256 -->

In PowerShell, in the folder with the DLL: `(Get-FileHash ViceKeys.dll -Algorithm SHA256).Hash`. Capital and small letters don't
matter. If the rest differs, it isn't this file: don't use it.

## Build

`pip install ziglang`, then `./build.sh` (Git Bash). The result is `dist/ViceKeys.dll`, with new checksums.
`test/tests.cpp` tries every key and the window, `test/fake_vicehook.cpp` and `test/fake_game.cpp` run the DLL without the game.

## Tested

| Where | What |
|---|---|
| On the desktop | every key place in English (US) and Thai, 140 keys and buttons bound by pressing them, move, swap, set, delete, undo, the settings file, and the DLL in a stand-in for the game |
| In the real game | nothing yet |

## License

GPL-3.0, see `LICENSE`. The key names, and the way the second method finds and writes an action, follow
[truekeys](https://github.com/FiveNine/truekeys) (GPL-3.0). No truekeys file is needed or used.
