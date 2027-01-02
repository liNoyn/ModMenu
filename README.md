<p align="left">
  <a href="README.ja.md">日本語</a> &nbsp;·&nbsp; <a href="README.zh-CN.md">简体中文</a>
</p>

# ModMenu for LeviLamina

See the mods you have installed, change their settings and check for updates, without leaving Minecraft Bedrock. It looks and works like the [Mod Menu](https://github.com/TerraformersMC/ModMenu) of Java Edition.

**Version 0.3.1** · **Author: Noyn** · **Minecraft Bedrock 1.26.60.05 (Windows x64)** · **LeviLamina 26.60.x**

![The mod list](assets/previews/list.png)

## Install

With [lip](https://github.com/LiteLDev/lip):

```powershell
lip install github.com/liNoyn/ModMenu
```

By hand: close the game, download `ModMenu-0.3.1-windows-x64.zip` from [Releases](https://github.com/liNoyn/ModMenu/releases) and put the `ModMenu` folder into the `mods` folder of your game version.

To update, replace the files. Your settings are in `mods/ModMenu/config` and are not part of the ZIP.

## Use

Press **Mods** on the title screen or in the pause menu.

- **Find a mod**: search, sort, and filter the list. Mods without details of their own are filled in from the [LeviMC catalogue](https://levimc.org/mods/).
- **Change its settings**: the Config button opens the mod's own screen if it has one, or a screen made from its settings file.
- **Turn it on or off**: this takes effect the next time the game starts, and can be undone until then.
- **Check for updates**: from LeviMC, GitHub Releases, CurseForge or a URL. ModMenu tells you about a new version; it never downloads or installs one.

![Changing settings](assets/previews/settings.png)

| Key | |
| --- | --- |
| Up / Down | Select a mod |
| Enter | Open its settings |
| Ctrl+F | Search |
| Esc | Go back |

The menu is available in English, Japanese and Simplified Chinese, and follows the language of the game. **Menu settings** at the bottom has the language, and an option to also show the keys, commands and folder of each mod.

With the [LeviLamina C API](https://github.com/liNoyn/LeviLamina-C-API) installed, the settings and keys that mods share there appear in ModMenu too, and keys used by more than one mod are marked. The LeviLamina C API is optional.

## If there is no Mods button

ModMenu adds its buttons only to game versions it knows, so another version of Minecraft, or something else that changes the menus, can leave them out. **Menu settings** shows the reason.

To open the menu with a key instead, close the game and add `"fallbackKey": 120` to `mods/ModMenu/config/menu.json`. That is F9; `117` to `121` are F6 to F10, and `0` turns it off. The key only works while the buttons are missing.

The log is `mods/ModMenu/logs/latest.log`. Please attach it when you open an [issue](https://github.com/liNoyn/ModMenu/issues).

## Good to know

- The game does not pause when you open the menu with the key during play.
- Dependencies are checked by name and whether they are enabled, not by version.
- A copy ending in `.bak` is kept beside every settings file you change.
- Information and pictures of mods are downloaded from LeviMC, GitHub and similar sites, and kept in `mods/ModMenu/cache`.

## For mod authors

Your mod is listed without any work. A `modmenu.json` beside your manifest adds a description, links, and names for your settings:

```json
{
  "description": { "en_US": "Shows a HUD.", "ja_JP": "HUDを表示します。" },
  "update": { "lip": "github.com/example/ExampleMod" },
  "config": { "files": [{ "path": "config/config.json" }] }
}
```

There is also a C API for screens made in code. Both are compatible with ModMenuBE. See the **[guide for mod authors](docs/modding.md)**.

## Build

Needs the Visual Studio 2022 C++ Build Tools, a Windows SDK and [xmake](https://xmake.io) (developed with 3.1.2).

```powershell
xmake f -a x64 -m release -p windows -y
xmake -y
```

The mod is written to `dist/ModMenu`. `xmake build ModelTests` builds the tests, and `tools/package.ps1` makes the release files in `artifacts`. Changes are listed in [CHANGELOG.md](CHANGELOG.md).

## Credits

- [Mod Menu](https://github.com/TerraformersMC/ModMenu) by TerraformersMC: the look and feel this menu follows, and the icon.
- [ModMenuBE](https://github.com/AFAlimru/ModMenuBE) by AFAlimru: the earlier mod menu for Bedrock. Its features were a reference, and `modmenu.json` and the C API are kept compatible with it.
- [LeviLamina](https://github.com/LiteLDev/LeviLamina), [PreLoader](https://github.com/LiteLDev/PreLoader), [LeviLauncher](https://github.com/LiteLDev/LeviLauncher) and [lip](https://github.com/LiteLDev/lip) by LiteLDev: loading and installing mods, and the LeviMC catalogue. The LeviLamina icon is theirs.
- [Dear ImGui](https://github.com/ocornut/imgui) by Omar Cornut, [MinHook](https://github.com/TsudaKageyu/minhook) by Tsuda Kageyu, and [JSON for Modern C++](https://github.com/nlohmann/json) by Niels Lohmann.

## License

[LGPL-3.0-only](LICENSE), with the GPL-3.0 text it builds on in [COPYING](COPYING). Copyright © 2026 Noyn. Licenses of the bundled libraries and of the icon (MIT, © 2018-2020 Prospector) are in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt). The pictures on this page are not covered by the LGPL. The fonts of the game and of Windows are used where they are and not included.

This is an unofficial mod. It is not affiliated with TerraformersMC, Mojang or Microsoft.
