# ViceKeys

ViceKeys is our keybind mod for GTA 6 on PC, played through the Darner launcher. It has two parts:

- **ViceKeys.dll** goes in Darner's `mods` folder. It has no window and draws nothing. It plays your keys in every game screen, using Darner's own per-run switch `DARNER_PC_CONTROLS=external`.
- **ViceKeys.exe** is a normal desktop editor. Double-click it to change `vicekeys.ini` in the charcoal/orange window, with an Actions/Keys switch, presets, import previews, mouse settings, multiple keys per action, undo/redo, search, import/export and safety checks.

ViceKeys does not edit `native\bindings.ini` or any other Darner-owned file. It only adds its own files to the mods folder. The DLL sets `DARNER_PC_CONTROLS=external` for the running process only.

## Install

1. Close the game.
2. Right-click `ViceKeys.zip`, choose **Extract All**, and open the extracted folder.
3. Double-click `Install.bat`. It finds `%LOCALAPPDATA%\darner\mods`, checks the SHA-256 checksums, copies `ViceKeys.dll` to the mods folder, copies the editor to `mods\ViceKeys\ViceKeys.exe`, and makes a **ViceKeys** desktop shortcut.
4. Start the game as usual. Use the desktop shortcut whenever you want to change keys.

If Darner is installed somewhere else, the installer asks for its mods folder. You need ViceHook 0.37.0 or newer in that folder.

`DARNER_PC_CONTROLS=external` tells Darner that another program owns keyboard and mouse input. This is the part the fake game cannot prove: **test that Darner actually releases keyboard and mouse control in the real game** and that its menus do not react twice.

## What the DLL does

- Plays the keyboard and mouse in the start menu, loading, world, pause, map and phone screens.
- Keeps working through script pauses and a 300 ms script freeze by polling keys and mouse input in the input hook.
- Handles mouse wheel and the hidden weapon-wheel mapping.
- Supplies mouse camera and aiming using `getMouseState`, with `mouse_camera`, `mouse_sensitivity`, `mouse_aim_sensitivity` and `invert_y` in `[options]` of `vicekeys.ini`.
- Reloads `vicekeys.ini` while the game is running, without a game restart.
- Polls mapping checks twice a second and checks immediately when the game starts or ends a mapping rebuild.
- Logs its own hook time, excluding the game's original input update but including `sourceLookupDispatch`. The test limit is 1 ms.

The DLL has no in-game window and no in-game key window. The editor is a separate `ViceKeys.exe`.

## The editor

Double-click **ViceKeys** on the desktop. The editor looks for Darner and `vicekeys.ini` by itself; if it cannot find them, it asks you to choose the folder.

- **Groups:** On foot, Aiming, Car, Motorbike, Bicycle, Boat, Plane, Helicopter, Menu, Map, Phone.
- **Actions / Keys switch:** **Actions** edits one action and its keys. **Keys** shows every action on one key.
- **Keys view:** pick a group, then click a key on the keyboard and mouse picture **or just press it**. The right panel lists every action on that key. Use **Add action**, **Move to another key**, **Unbind key** or **Reset to default**. Every action also has its own **Remove** button. A key can hold as many actions as you like.
- **Search:** type an action name or a key name.
- **Set a key:** select an action, click **Add key**, press a key or mouse button. Press **Esc** to cancel.
- **More than one key:** add as many keys to an action as you want.
- **Delete a key:** click the **×** on the key chip.
- **Undo / Redo:** toolbar buttons and `Ctrl+Z` / `Ctrl+Y`.
- **Reset:** reset one action in its panel, or **Reset all** in the toolbar.
- **Duplicate key warning:** if a key is already used in that group, **Keep both** is the main button. The other button reads **Remove from the other N actions** with the real count, and the dialog lists the first three actions followed by “and N more”. Removing takes the key off **all** of its other actions in that group.
- **Common actions first:** movement, sprint, jump, crouch, aim, shoot, reload, enter vehicle, weapon wheel, phone and map are listed first under **Common**. Everything else, including unnamed game actions, sits under **Advanced**.
- **Presets:** the **Presets** page lists your presets and marks the one in use as **IN USE** (or **MODIFIED** after you change its keys). Use **Use**, **Save current keys as preset**, **Rename**, **Delete**, **Import** and **Export**. Using a preset saves and backs up your current keys first. Undo also restores saved, renamed or deleted presets.
- **Import preview:** **Import** asks for a file, then shows its name, how many keys will change and any problems found. Choose **Use now**, **Save as preset** or **Cancel**. A file with problems cannot be used, and nothing changes until you choose **Use now** (which backs up your current keys first).
- **Mouse settings:** the **Mouse settings** page edits mouse sensitivity, aim sensitivity and **Invert Y**. The values are stored in `[options]` of `vicekeys.ini`, use the same Undo history as key changes, and are saved with **Save**.
- **Files:** **Save**, **Save as**, **Import** and **Export** for `.ini` files.
- **Unsaved changes:** closing with unsaved changes asks whether to save.

Your keys and settings live in `mods\ViceKeys\vicekeys.ini`. Backups are in `mods\ViceKeys\backups`.

## Real-game tests still needed

The fake-game tests prove the hook paths, file reload, screen states, mouse input and editor save path. They do not prove anything about the real Darner build. After installing, check these by hand:

1. **Darner switch:** Start the game with the mod installed. In the log (`mods\ViceKeys\vicekeys.log`) check for `DARNER_PC_CONTROLS=external` / `Darner isolation`. Confirm the start menu, loading, pause, map and phone accept only ViceKeys' keys, and that Darner's menu keys do not also react.
2. **Every screen:** Use the mouse wheel and navigation keys in the start menu, loading screen, pause menu, map and phone. Return to the start menu and repeat.
3. **World movement:** Hold W, A, S, D, Space and Enter on foot. Move, jump, look behind and release cleanly.
4. **Pause and freeze:** Hold a key, let the game pause or stutter, and confirm it does not stick. Use the pause menu to move, accept and go back.
5. **Alt+Tab:** Hold a key, Alt+Tab away, come back and release it. Confirm actions stop and restart cleanly.
6. **Mouse camera and aiming:** Move the mouse on foot, aim (right mouse), move the mouse while aiming, and test `invert_y = on` and a lower `mouse_sensitivity` in `vicekeys.ini`. Check the camera does not double-move because of Darner.
7. **Mouse wheel and weapon wheel:** Scroll in menus and the map, hold the weapon wheel key and scroll. Confirm the hidden wheel mapping keeps the wheel open and does not shoot.
8. **Mapping rebuild:** Drive, enter/leave vehicles, open the weapon wheel, and check `vicekeys.log` for immediate rebinding after a mapping rebuild.
9. **Live reload:** With the game running, use the editor to add a key, save, and confirm the new key works without restarting.
10. **Focus keys:** Hold F14 and F24 together and confirm focus mode works, then releases.
11. **Editor files and pages:** Save, Save as, Export and Import a real `.ini` copy. Try a deliberately bad file and confirm the preview shows its problems, Use now and Save as preset are disabled, nothing changes, and backups exist. Check the Keys picture (click and press), Presets (use, save, rename, delete, import, export), and Mouse settings, using Undo after each change.

If `DARNER_PC_CONTROLS=external` is not honoured by your Darner build, Darner's keys and ViceKeys' keys may both act. Send `vicekeys.log` from that run.

## Check your download

These are the SHA-256 checksums of the files in `dist`, also in `dist/SHA256SUMS.txt`. Every build writes them anew.

<!-- sha256 -->
```
01441fcbd50e15bb7720152e426ee35a596745638a175e0f4dcef4360160b1b0 *ViceKeys.dll
28ebcdac9bdf774733d683c930d3521678426df87f35881d5aad5f6ba6a788ab *ViceKeys.exe
883b994ca80ded15df71aa0cd58001b745fc52919e8fbdb790c82c7ccc54a517 *ViceKeys.zip
```
<!-- /sha256 -->

In PowerShell: `(Get-FileHash ViceKeys.zip).Hash`. Capital and small letters do not matter. If the checksums differ, do not use the file.

## Build

Requirements: Python 3, `pip install ziglang`, and a shell that can run `build.sh` (Git Bash on Windows). Then run:

```sh
./build.sh
```

It builds `dist/ViceKeys.dll`, `dist/ViceKeys.exe`, `dist/ViceKeys.zip`, and `dist/SHA256SUMS.txt`, and updates the checksum block above. Test programs are built and run with `test\run.ps1` in PowerShell.

## Tests

`test\run.ps1` builds and runs the editor tests and the fake-game tests as Darner. The fake game supplies ViceHook's input-update hook, the game's action rows, mouse state, state changes and mapping rebuilds. It does not prove the real Darner switch or the real game's action layout.

## License

GPL-3.0. See `LICENSE`. Attribution for the reference key-layout work is in `NOTICE.txt`.
