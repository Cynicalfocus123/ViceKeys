# ViceKeys

ViceKeys is our keybind mod for GTA 6 on PC, played through the Darner launcher. It has two parts:

- **ViceKeys.dll** goes in Darner's `mods` folder and plays your keys and mouse in the game.
- **ViceKeys.exe** is a normal desktop window to change your keys, presets and mouse settings.

ViceKeys does not edit `native\bindings.ini` or any other Darner-owned file. It only adds its own files to the mods folder. The DLL sets `DARNER_PC_CONTROLS=external` for the running process only.

> **You need your own legal copy of GTA 6.** ViceKeys does not contain any game files from Rockstar Games' GTA 6. It is a fan-made mod and is not made, approved or supported by Rockstar Games or Take-Two Interactive.

## Install

1. Close the game.
2. Right-click `ViceKeys.zip`, choose **Extract All**, and open the extracted folder.
3. Double-click `Install.bat`. The window looks for launchers and lists each one it finds. Darner is marked **Ready**; other launchers are marked **Not tested yet**. Use **Scan again** or **Browse...** if needed, pick your launcher, and click **Install**. If ViceHook is missing, the window says so and shows `github.com/0x000NULL/vicehook`.
4. Install checks the SHA-256 checksums, copies the DLL to the launcher's mods folder, copies the editor to `mods\ViceKeys\ViceKeys.exe`, and makes a **ViceKeys** desktop shortcut.
5. Start the game as usual. To change keys, click `ViceKeys.exe` in the extracted folder or the **ViceKeys** desktop shortcut. To remove ViceKeys, open the installer again, pick the launcher and click **Uninstall**. Your saved keys stay in `mods\ViceKeys`.

If Darner is installed somewhere else, the installer asks for its mods folder. You need ViceHook 0.37.0 or newer in that folder.

## Do I have to restart the game?

| What you do | Restart? |
|---|---|
| Change a key and click **Save** | **No**, it works right away |
| Use a preset, import keys or change mouse settings | **No**, it works right away |
| Install, update or uninstall ViceKeys | **Yes**, close the game first |

## What it does in the game

- Each key plays the game's own action for where you are: on foot, in each kind of vehicle, in menus.
- The mouse moves the camera directly, and works in menus, the map, the phone, the weapon wheel and the lock minigames.
- Prompts show your keys instead of controller buttons.
- Tap **Left Alt** to set the trigger pressure (gym, safe drill, revving).
- A controller works too: press a button on it, and any key brings the keyboard back.
- Saved key changes work right away.
- If the game is not the supported build, ViceKeys stays off and Darner's own keys play.

## The editor

Double-click **ViceKeys** on the desktop. The editor finds the launcher it was installed in and its `vicekeys.ini` by itself; if it cannot, it asks you to choose the folder.

- **Groups:** On foot, Aiming, No gun in hand, Weapon wheel, Parachute, Car, Motorbike, Bicycle, Boat, Plane, Helicopter, Menu, Map, Phone, Minigames, More actions. Every button of the game is in one of them.
- **Actions / Keyboard layout switch:** **Actions** edits one action and its keys. **Keyboard layout** shows every action on one key.
- **Keyboard layout:** pick a group, then click a key on the keyboard and mouse picture **or just press it**. The right panel lists every action on that key. Use **Add action**, **Move to another key**, **Unbind key** or **Reset to default**. Every action also has its own **Remove** button. A key can hold as many actions as you like.
- **Any action in any group:** every group with keys of its own also offers the game's other buttons, for example Look behind in a car. They stand last, under **From other groups**, with the name of the group they come from. Phone and More actions have no keys of their own: what you set there counts everywhere.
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
- **Key pictures in the game:** prompts show the key or mouse button you have set. `key_pictures = off` in `mods/ViceKeys/settings.ini` leaves the prompts as the game has them.
- **Mouse settings:** the **Mouse settings** page edits mouse sensitivity, aim sensitivity, up / down speed and **Invert mouse up / down**. The values are stored in `[options]` of `vicekeys.ini`, use the same Undo history as key changes, and are saved with **Save**.
- **Files:** **Save**, **Save as**, **Import** and **Export** for `.ini` files.
- **Scrolling:** every list has its own scroll bar. Drag the bar, click above or below it to jump a page, or use the mouse wheel over the list. Up, Down, Page Up, Page Down, Home and End also scroll the list. Row heights and text scale with Windows DPI.
- **Window:** opens at about 80% of the screen using Windows scaling, is resizable and can be maximized. Size and position are remembered. The keyboard picture and action lists grow with the window; small windows scroll.
- **Unsaved changes:** closing with unsaved changes asks whether to save.

Your keys and settings live in `mods\ViceKeys\vicekeys.ini`. Backups are in `mods\ViceKeys\backups`.

## If something doesn't work

Send these two files from `mods\ViceKeys`: `vicekeys.log` and the newest `vicekeys-run<number>.log`. They say what each key did in the game. Keys you press while the game is in front are in them.

## Check your download

These are the SHA-256 checksums of the files in `dist`, also in `dist/SHA256SUMS.txt`. Every build writes them anew.

<!-- sha256 -->
```
72e3916322520ae41e1aabce5670332c3c4b3a017e2256a36fb8a24745b7cb03 *ViceKeys.dll
1ca369a47782e03a2429abcbfe002a42cebdb4c9f9939fde1aae87bd752c3b97 *ViceKeys.exe
0edbfbb30de70d2c5d7856dfae023aa388634c73ac49c62b71104ad6381b054e *ViceKeys.zip
```
<!-- /sha256 -->

In PowerShell: `(Get-FileHash ViceKeys.zip).Hash`. Capital and small letters do not matter. If the checksums differ, do not use the file.

## Build

You need Python 3 with `pip install ziglang`, Rust 1.98.1 (`x86_64-pc-windows-msvc`, its folder in `RUST`) and a shell for `build.sh` (Git Bash on Windows):

```sh
./build.sh
```

`dll/` is the game part (Rust), `src/` the window (C++), `icons/` the key pictures, `installer/` and `package/` the ZIP. Everything lands in `dist/`. A pushed version tag makes the release page.

## License

GPL-3.0. See `LICENSE`, credits are at its end.
