# ViceKeys

**ViceKeys is a keybind system for GTA 6 on PC, made for the latest Darner build (v2026.12.28.01). Other builds will be coming
soon.** It plays your keyboard and mouse, and shows every key in a window inside the game, where you can change it. Single player
only. It doesn't need truekeys.

**[Download ViceKeys.zip](https://github.com/Cynicalfocus123/ViceKeys/raw/main/dist/ViceKeys.zip)**

- Every state: on foot, aiming, no gun, weapon wheel, car, motorbike, bicycle, boat, helicopter, plane, passenger, menus, map
- Drag a key to move it, press a new key, set an action, delete, undo, and swap when a key is in use
- Search across every key and action, in every tab, also with a Thai keyboard
- Presets, backups, three color themes, and your own `.ini` files

## Install

You need ViceHook 0.37.0 or newer in your emulator's mods folder.

1. Close the game.
2. Download `ViceKeys.zip`, right-click it, choose **Extract All**, and open the new folder.
3. Double-click `Install.bat`. It looks for your emulators and opens a window. Pick yours and click **Install**.
4. Start the game the way you always do. Press **-** (right of 0) in the world to open the keys.

If you have truekeys, it is taken out and kept in a backup. **Put truekeys back** in the window returns it.

By hand: copy `ViceKeys.dll` to `%LOCALAPPDATA%\darner\mods`, next to `ViceHook.dll`. For the other emulators, put it next to their
`ViceHook.dll` as `ViceKeys.asi`. Darner doesn't read the `plugins` folder.

## Your own .ini file

**Import**, then **Export my keys to edit**, saves your keys in `Documents\ViceKeys`, with `Keys and actions.txt`, a list of every key and
action. Change the file, then **Import** it: your keys follow it right away, and lines with a mistake are shown. A few lines are enough:

```ini
[foot]
Y = JUMP
```

Everything ViceKeys keeps is in `mods\ViceKeys`: `vicekeys.ini`, `presets`, `backups` and `vicekeys.log`.

## Check your download

These are the SHA-256 checksums of the files in `dist`, also in `dist/SHA256SUMS.txt`. Every build writes them anew.

<!-- sha256 -->
```
fd2f9f02736921d17b80947264da0b5c1f697addc0bbc48d0881f3728fc8f7eb *ViceKeys.dll
dc1770a73666ca09aac6bbff56c765df77e625c12ef39b5483784fce431b59d8 *ViceKeys.zip
```
<!-- /sha256 -->

In PowerShell: `(Get-FileHash ViceKeys.zip).Hash`. Capital and small letters don't matter. If the rest differs, don't use the file.

## Not working yet

- The radio menu and radio station keys, and the trigger pressure meter
- Weapon slots 1 to 9 and the wheel are a first try. The weapon wheel (Tab) is the safe way
- In menus, the map, the phone and shops, the emulator's own keys play. In Darner they follow the Menus tab

## Tested

| Where | What |
|---|---|
| On the desktop | 1,226 checks: every key in English (US) and Thai, what each state sends, the window used with mouse and keyboard, own `.ini` files. The DLL in a stand-in for the game, and the installer on made-up folders |
| In the real game (Darner) | An early version loaded without truekeys and its window opened. Whether the game takes the actions is not tested yet |
| larp, VODKA and others | Not tested in the game |

## Build

`pip install ziglang`, then `./build.sh` (Git Bash). It makes `dist/ViceKeys.dll`, `dist/ViceKeys.zip` and their checksums.

## License

GPL-3.0, see `LICENSE`. The key layout format and editor, the action list, and the second way of sending an action come from
[truekeys](https://github.com/FiveNine/truekeys) (GPL-3.0). No truekeys file is needed.
