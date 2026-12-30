# ViceKeys

**ViceKeys is a keybind system for GTA 6 on PC, made for the latest Darner build (v2026.12.28.01). Other builds will be coming
soon.** Move, set and delete keys in a window inside the game, on any keyboard key or mouse button. Single player only. It doesn't
need truekeys.

**[Download ViceKeys.zip](https://github.com/Cynicalfocus123/ViceKeys/raw/main/dist/ViceKeys.zip)**

**Status: early.** The key window works with one action so far: look behind, on foot. It isn't tested in the real game yet.
The other actions come once that works there.

## Install

You need Darner v2026.12.28.01 and ViceHook 0.37.0.

1. Close the game.
2. Download `ViceKeys.zip`, right-click it, choose **Extract All**, and open the new folder.
3. Double-click `Install.bat`. It puts `ViceKeys.dll` in the right folder and takes truekeys out if you have it. Nothing is deleted:
   truekeys is kept in `%LOCALAPPDATA%\darner\truekeys-removed`.
4. Double-click `Play.bat` to start the game. It keeps Darner's built-in TrueKeys off for that start. Darner's own controls do
   everything ViceKeys doesn't do yet.

### By hand

Darner loads mods from its own mods folder, not from the folder with the game's files:

```
%LOCALAPPDATA%\darner\mods
```

1. Close the game. Paste that line into the address bar of File Explorer and press Enter. `ViceHook.dll` should be there.
2. Copy `ViceKeys.dll` from the ZIP into that folder, next to `ViceHook.dll`. Keep the name.
3. If `truekeys.dll` is there, move it somewhere else. Two key systems must not run at once.
4. Start the game, press F1, set **Keyboard and mouse controls** to **Darner**, and restart the game.

The `plugins` folder is not read by Darner.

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

Close the game and double-click `Uninstall.bat`, or delete `ViceKeys.dll` from the mods folder.
To have truekeys again, double-click `Bring-back-truekeys.bat`.

## Check your download

These are the SHA-256 checksums of the files in `dist`, also in `dist/SHA256SUMS.txt`. Every build writes them anew.

<!-- sha256 -->
```
48faf6bf60f3c3ae46742ddb7d9915613f826ebee0d514d9f5d2c5089672bc4b *ViceKeys.dll
00a5e7229cc2a7eedc45e846c83660e76da2f8b06ebcb84820aa69a77b63a91e *ViceKeys.zip
```
<!-- /sha256 -->

In PowerShell, in the folder with the DLL: `(Get-FileHash ViceKeys.dll -Algorithm SHA256).Hash`. Capital and small letters don't
matter. If the rest differs, it isn't this file: don't use it.

## Build

`pip install ziglang`, then `./build.sh` (Git Bash). The results are `dist/ViceKeys.dll` and `dist/ViceKeys.zip`, with new checksums.
`test/tests.cpp` tries every key and the window, `test/fake_vicehook.cpp` and `test/fake_game.cpp` run the DLL without the game.

## Tested

| Where | What |
|---|---|
| On the desktop | every key place in English (US) and Thai, 140 keys and buttons bound by pressing them, move, swap, set, delete, undo, the settings file, and the DLL in a stand-in for the game |
| In the real game | nothing yet |

## License

GPL-3.0, see `LICENSE`. The key names, and the way the second method finds and writes an action, follow
[truekeys](https://github.com/FiveNine/truekeys) (GPL-3.0). No truekeys file is needed or used.
