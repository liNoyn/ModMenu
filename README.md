<p align="left">
  <a href="README.ja.md">日本語</a> &nbsp;·&nbsp; <a href="README.zh-CN.md">简体中文</a>
</p>

# ModMenu for LeviLamina

**Version 0.2.0** · **Author: Noyn** · **Windows x64** · **Minecraft 1.26.60.05**

An in-game mod manager for **Minecraft Bedrock Edition (Windows GDK)**, for [LeviLauncher](https://github.com/LiteLDev/LeviLauncher) / LeviLamina players. Browse, configure and update-check your mods without leaving the game.

## Table of Contents

1. [Installation](#installation)
2. [Features](#features)
3. [Usage](#usage)
4. [For mod authors](#for-mod-authors)
5. [Building](#building)
6. [Limits](#limits)
7. [Acknowledgments](#acknowledgments)
8. [License](#license)

## Installation

With lip:

```powershell
lip install github.com/liNoyn/ModMenu
```

By hand: exit the game and place the `ModMenu` folder from the [release](https://github.com/liNoyn/ModMenu/releases) ZIP into the target version's `mods/` folder.

- Targets **Minecraft Bedrock 1.26.60.05 / Windows x64**.
- Requires PreLoader's symbol resolution and hooking.

To migrate from BEModMenu, close the game, copy `BEModMenu/config` to `ModMenu/config`, and move the old folder out of `mods/`.

## Features

**List and details**
- Opens from **Mods** on the main menu or pause menu. Lists `native` and `preload-native` mods.
- Search, sort (by name or updates first) and filter (libraries, disabled, unloaded).
- Icons, authors, descriptions, links, licenses, load state, dependency state, and READMEs rendered from Markdown.
- Missing details come from the [LeviMC mod catalogue](https://levimc.org/mods/), including SVG and WebP artwork.

**Actions**
- Enable or disable mods (applies **after restarting the game**; pending changes can be undone).
- Edit JSON settings: with sections, sliders and choices when the mod ships a `modmenu.json`, otherwise in the generic editor.
- The Config button can also open a mod's own screen (C API) or its own menu (hotkey).
- Command buttons type a mod's chat commands. Commands registered with LeviLamina are found automatically.

**Updates**
- Checks LeviMC (lip), GitHub Releases, CurseForge or a JSON URL, one mod at a time or all at once. Nothing is downloaded or installed automatically.

**Other**
- 日本語 / English / 简体中文 UI, IME input in text fields.
- Up/Down to select, **Enter** for settings, **Ctrl+F** to search, **Esc** to go back.

## Usage

Open **Mods** from the main menu or pause menu. There is no global toggle key.

| What | Where |
| --- | --- |
| Menu settings | **Menu settings** at the bottom; saved in `mods/ModMenu/config/menu.json` |
| Log | `mods/ModMenu/logs/latest.log` |
| Downloaded catalogue and images | `mods/ModMenu/cache/` |
| Backups of edited mod settings | `.bak` next to the original file |

### Display language

**Menu settings → Language** cycles **Follow game / 日本語 / English / 简体中文** (`language` in `menu.json`: `auto`, `ja_JP`, `en_US`, `zh_CN`). `auto` follows the game's language selection and uses the Windows UI language until one is seen. Unsupported languages fall back to English. Mod descriptions and READMEs are not translated.

### If Mods buttons are unavailable

Buttons are not added on unsupported game versions, modified menu definitions or missing PreLoader functions. Menu settings show the status and reason.

For that case only, a fallback key can be set to **Off / F6–F10** (off by default). If you cannot open the menu at all, close the game and add `"fallbackKey": 120` to `config/menu.json` for F9 (`0` is off, `117`–`121` are F6–F10).

## For mod authors

Every mod is listed without any work. To improve how yours looks or is configured, use `modmenu.json`, an adapter, or the C API. The keys are the same as ModMenuBE's, so one file serves both menus.

```json
{
  "description": { "en_US": "Shows a HUD.", "ja_JP": "HUDを表示します。" },
  "update": { "lip": "github.com/example/ExampleMod" },
  "commands": ["example reload"],
  "config": { "files": [{ "path": "config/config.json", "listedOnly": false }] }
}
```

See the **[mod author guide](https://github.com/liNoyn/ModMenu/blob/main/docs/modding.md)** for every field.

## Building

Install Visual Studio 2022 C++ Build Tools, a Windows SDK and [xmake](https://xmake.io) (3.1.2 during development), then run from the source root:

```powershell
xmake f -a x64 -m release -p windows -y
xmake -y
xmake build ModelTests
.\build\windows\x64\release\ModelTests.exe
powershell -File tools/package.ps1 -SkipBuild
```

Runtime files go to `dist/ModMenu/`; the release ZIP, the lip ZIP, a source ZIP and SHA-256 checksums go to `artifacts/`. GitHub Actions builds and tests every push, and a `v*` tag publishes a release with the notes from [CHANGELOG.md](CHANGELOG.md).

## Limits

- Buttons are added only on executable **1.26.60.5** with verified menu definitions.
- The UI is a DirectX overlay. Opening it during gameplay with the fallback key does not pause the game.
- Dependency checks cover names and enabled states, not version constraints.
- Pending changes track only actions taken in the current session. Externally edited manifests are never overwritten.
- Command buttons and mod menu keys send real keyboard input after the menu closes. Command buttons assume the default chat key (T).
- Information is downloaded from LeviMC, GitHub and similar sites.
- Not every combination of mods, resource packs, multiplayer and hardware has been tested.

## Acknowledgments

- [Mod Menu](https://github.com/TerraformersMC/ModMenu) by TerraformersMC: the Java Edition mod list whose look and feel this menu follows.
- [ModMenuBE](https://github.com/AFAlimru/ModMenuBE) by AFAlimru: the earlier Bedrock mod menu. Its features served as a reference, and `modmenu.json` and the C API v2 table are kept compatible with it.
- [LeviLamina](https://github.com/LiteLDev/LeviLamina), [PreLoader](https://github.com/LiteLDev/PreLoader), [LeviLauncher](https://github.com/LiteLDev/LeviLauncher) and [lip](https://github.com/LiteLDev/lip) by LiteLDev: the loading and installation stack, and the [LeviMC](https://levimc.org/mods/) mod catalogue. LeviLamina's icon is LiteLDev's.
- [Dear ImGui](https://github.com/ocornut/imgui) by Omar Cornut, [MinHook](https://github.com/TsudaKageyu/minhook) by Tsuda Kageyu and [JSON for Modern C++](https://github.com/nlohmann/json) by Niels Lohmann: the libraries used for drawing, hooking and JSON.
- Every mod author who publishes their work.

## License

Source code: [LGPL-3.0-only](LICENSE) ([COPYING](COPYING) holds the GPL-3.0 text it incorporates), Copyright © 2026 Noyn. Bundled library license texts are in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt). The bundled icon is not covered by the LGPL-3.0 license and belongs to its owner. System and game fonts, and third-party artwork or READMEs fetched at run time, are not redistributed.
