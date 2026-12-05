# ModMenu

[日本語](README.ja-JP.md) · [English](README.en-US.md) · [简体中文](README.md)

An in-game mod manager for **Minecraft Bedrock Edition (Windows GDK)**, for [LeviLauncher](https://github.com/LiteLDev/LeviLauncher) / LeviLamina players.

**Version 0.2.0** · **Author: Noyn** · **Windows x64** · **Minecraft 1.26.60.05**

## Preview

The English mod list shows only ModMenu and LeviLamina, rendered by `tests/Preview.cpp` as a transparent PNG.

![ModMenu mod list (English)](assets/previews/mod-menu-en-US.png)

## Features

- Open the mod list using **Mods** on the main menu or pause menu. Lists both `native` and `preload-native` mods.
- Search names, authors, badges, and optionally descriptions. Sort by name or prioritize updates; filter libraries, disabled mods, and unloaded mods.
- View icons, versions, authors, descriptions, links, licenses, load state, folders, and README files rendered from Markdown (headings, lists, tables, code, links).
- Enable or disable mods by renaming `manifest.json` / `manifest.json.close`. Changes apply **after restarting the game** and can be reverted from the pending changes list.
- Edit JSON settings with sections, labels, sliders and choices from a `modmenu.json` descriptor, or with the generic editor. Open settings with the Config button, Enter, or a double-click.
- Mods can instead register their own settings screen through the C API, or point the Config button at their own menu (opened by its hotkey or by an API callback).
- Command buttons type a mod's chat commands for you. Commands that mods register with LeviLamina are picked up automatically.
- Check updates individually or for all mods from LeviMC (lip), GitHub Releases, CurseForge, or a JSON URL, optionally limited to the same minor version line. Updates are never downloaded or installed automatically.
- Fill missing icons, descriptions, authors, licenses, links and READMEs from the [LeviMC mod catalogue](https://levimc.org/mods/). SVG and WebP artwork is converted for display. LeviLamina shows its official leaf on an opaque background.
- Japanese, Chinese and other IME input works in text fields; glyphs missing from the font are added as they appear.
- Review missing or disabled dependencies. Open a mod's `logs` folder when one exists.
- Use Up/Down to select a mod, **Enter** for settings, **Ctrl+F** to search, and **Esc** to go back.

There is no default global toggle key. An optional fallback key is available only when at least one Mods button has not been confirmed as inserted; it is **off by default**.

## Installation

With lip: `lip install github.com/liNoyn/ModMenu`. By hand: exit the game and place the release ZIP's `ModMenu` directory inside the target version's `mods/` directory:

```text
<game directory>/mods/ModMenu/
├── ModMenu.dll
├── manifest.json
├── ModMenuApi.h
├── adapters/
│   └── LeviLamina.json
├── assets/
│   └── icon.png
└── THIRD_PARTY_NOTICES.txt
```

ModMenu's icon is stored at `assets/icon.png`. It is included in the source and bundled with every build, including builds made by other users.

This version targets **Minecraft Bedrock 1.26.60.05 / Windows x64** and requires PreLoader symbol resolution and hooking functions. Open Mods from the main or pause menu after launching.

Menu settings are stored in `mods/ModMenu/config/menu.json`; logs are written to `mods/ModMenu/logs/latest.log`. Saving another mod's configuration first creates a `.bak` backup.

To migrate from BEModMenu, close the game and back up the old directory. Copy `BEModMenu/config` to `ModMenu/config`, then move the old installation out of `mods/` to avoid loading both versions.

## Display language

Use **Menu settings → Language** to cycle between **Follow game / 日本語 / English / 简体中文**. Changes apply immediately and are saved as `language` in `config/menu.json`: `auto`, `ja_JP`, `en_US`, or `zh_CN`.

Auto observes the game's language selection on the supported build. Until a selection is observed, or if the observer is unavailable, it uses the Windows UI language. If the initial game language is not detected, reselect it in the game's language settings. Unsupported languages fall back to English. Mod descriptions and README files are not automatically translated.

## Supporting ModMenu in your mod

Everything below is optional: ModMenu lists every mod and fills gaps from LeviMC. The fields can go under `modmenu` in `manifest.json` or in a `modmenu.json` next to it (the same keys as ModMenuBE, so one file serves both menus).

| What the mod provides | Config button |
| --- | --- |
| A screen registered through the C API | Opens that screen inside ModMenu |
| `setExternalScreen` in the C API | Closes ModMenu and calls your function |
| `open.hotkey` | Closes ModMenu and presses your menu's key |
| `config.files` | Edits the listed JSON files |
| Nothing | Searches `config/` and root-level `config.json` / `settings.json` |
| `"config": false` | Hidden |

### 1. Mod information

```json
{
  "displayName": "Example Mod",
  "description": { "en_US": "Shows a HUD.", "ja_JP": "HUDを表示します。" },
  "icon": "icon.png",
  "license": "MIT",
  "authors": ["ExampleAuthor"],
  "links": { "source": "https://github.com/example/ExampleMod", "issues": "https://github.com/example/ExampleMod/issues" },
  "badges": ["client"],
  "lip": "github.com/example/ExampleMod",
  "update": { "lip": "github.com/example/ExampleMod", "sameMinor": false },
  "open": { "hotkey": { "file": "config/config.json", "key": "menuKey", "default": "Alt+M" } },
  "commands": ["example reload", { "command": "example info", "label": { "en_US": "Show info" } }]
}
```

| Field | Purpose |
| --- | --- |
| `displayName` / `description` | Shown name and description. Strings or language objects (`ja_JP`, `en_US`, `zh_CN`, ...) |
| `icon` | Image inside the mod folder. Without it: `icon.png`, `assets/icon.png`, `pack_icon.png`, `logo.png`, then the LeviMC icon, then the owner's GitHub avatar |
| `authors` / `contributors` / `license` / `links` | Details and links (`source`, `issues`, `website`, `documentation`, ...) |
| `badges` | `library` (hidden unless libraries are shown), `deprecated`, `client` |
| `parent` | Shows the mod under its parent |
| `lip` | The mod's lip / LeviMC id, used for catalogue data and updates |
| `update` | `false` (no checks), a URL string, or an object with one of `lip`, `github` (`owner/repo`), `curseforge` (project id), `url`; `sameMinor: true` only offers versions with the same major.minor |
| `open.hotkey` | Your menu's key: a string such as `"Alt+M"`, `"Ctrl+Shift+F5"`, `"MouseSide1"`, or `{ "file", "key", "default" }` to read the binding from your config. `null` there means unbound |
| `commands` | Chat command buttons (no leading slash). They are typed into the chat and sent; they work inside a world |
| `config` | `false`, an array of files, or `{ "files": [...] }` (see below) |

Without `update`, ModMenu checks LeviMC first and then GitHub Releases from `links.source`. A URL source returns `{ "version": "1.2.0", "url": "https://..." }`, optionally with a `versions` array. CurseForge needs an API key in `curseforgeApiKey` of `config/menu.json` or the `CURSEFORGE_API_KEY` environment variable.

### 2. Configuration files

```json
{
  "config": {
    "files": [{
      "path": "config/options.json",
      "title": { "en_US": "Options" },
      "hidden": ["version"],
      "listedOnly": false,
      "restartRequired": false,
      "sections": [{
        "title": { "en_US": "HUD", "ja_JP": "HUD" },
        "options": [
          { "key": "hud.enabled", "label": { "en_US": "Show HUD", "ja_JP": "HUDを表示" } },
          { "key": "hud.opacity", "label": "Opacity", "min": 0, "max": 100, "step": 5, "format": "%d%%" },
          { "key": "language", "choices": [{ "value": "ja_JP", "label": "日本語" }, { "value": "en_US", "label": "English" }] }
        ]
      }]
    }]
  }
}
```

- `path` is relative to the mod folder; files outside it are refused. `key` takes `hud.enabled` or a JSON Pointer `/hud/enabled`.
- Sections appear in order. Keys you did not list go under "Other" unless `listedOnly` is `true`; `hidden` keys are never shown.
- Booleans get an on/off button, numbers a slider when `min` / `max` are set (`step`, printf-style `format`), strings a text field, `choices` a cycling button (right-click goes back). `readOnly: true` locks a value.
- `restartRequired: false` drops the "restart the game" note after saving. A `.bak` copy is written before each save.

### 3. Adapters for mods you do not maintain

ModMenu reads `mods/ModMenu/adapters/<manifest name>.json` (same keys as above) before the mod's own `modmenu.json`, which takes precedence. ModMenu ships one for LeviLamina's `config/Config.json`.

### 4. C API

For screens built from code, a mod looks ModMenu up at run time; nothing is linked, and the mod still loads without ModMenu. Copy [`include/ModMenuApi.h`](include/ModMenuApi.h) (also in the release ZIP):

```c
#include "ModMenuApi.h"

static int  getEnabled(void* user)            { return settings.enabled; }
static void setEnabled(void* user, int value) { settings.enabled = value; }
static void save(void* user)                  { saveSettings(); }

void registerWithModMenu(void) {
    HMODULE menu = GetModuleHandleW(L"ModMenu.dll");
    ModMenu_GetApiFn getApi = menu ? (ModMenu_GetApiFn)GetProcAddress(menu, "ModMenu_GetApi") : NULL;
    ModMenuApi const* api = getApi ? getApi(2) : NULL;
    if (!api) return;
    api->beginScreen("ExampleMod", "Example Mod");
    api->addCategory("ExampleMod", "general", "General");
    api->addBool("ExampleMod", "enabled", "Enabled", NULL, getEnabled, setEnabled, NULL);
    api->setOnSave("ExampleMod", save, NULL);
    api->addCommand("ExampleMod", "example reload", "Reload", NULL);
}
```

`mod` is the `name` in your manifest. The table has the same layout as ModMenuBE's API v2, so the same code works with either menu by changing the module name. Callbacks run on the render thread while the menu is open; a callback that crashes turns that screen off instead of crashing the game. `setMetadata` takes the JSON keys above, `openMenu` / `closeMenu` / `isMenuOpen` control the menu.

### 5. Listing on LeviMC

ModMenu reads [levimc.org/mods](https://levimc.org/mods/), which lip and LeviLauncher also use. Publishing your mod there with a `lip.toml` (logo, description, README) is enough for ModMenu to show it, even without any of the files above.

## If Mods buttons are unavailable

Button insertion is skipped on unsupported game versions, modified menu definitions, or missing PreLoader functions. Menu settings show integration status and known failure reasons.

The fallback key cycles between **Off / F6–F10**. If you cannot enter the menu, close the game and add `"fallbackKey": 120` to `config/menu.json` to select F9. Preserve other fields and valid JSON. `0` disables the key; `117`–`121` select F6–F10.

The key is active only while at least one menu button is unconfirmed. It does not guarantee internal game integration on other versions.

## Building

Install Visual Studio 2022 C++ Build Tools, a Windows SDK, and [xmake](https://xmake.io). Development uses xmake 3.1.2. Run from the source root:

```powershell
xmake f -a x64 -m release -p windows -y
xmake -y
xmake build ModelTests
.\build\windows\x64\release\ModelTests.exe
powershell -File tools/package.ps1 -SkipBuild
```

Runtime files appear in `dist/ModMenu`. `tools/package.py` (run by the script above) writes the release ZIP, the flat `mcmod` ZIP used by `lip.toml`, a source ZIP and SHA-256 checksums to `artifacts/`. GitHub Actions builds, tests and packages every push; pushing a `v*` tag also publishes a GitHub release with notes from `CHANGELOG.md`.

## Limits

- Native button integration targets executable **1.26.60.5** and verified menu definitions only.
- The UI uses a DirectX overlay. Opening it from the pause menu preserves that pause; opening it during gameplay with a fallback key does not pause the game itself.
- Dependency checks verify names and enabled states, not version constraints.
- Pending changes track enable/disable actions made during the current process. Undo does not overwrite externally modified manifests.
- Catalogue, image, and README retrieval connects to LeviMC and GitHub and stores results in `cache/`.
- Command buttons and the open-menu key send real keyboard input after the menu closes. Command buttons assume the default chat key (T).
- Commands are detected from LeviLamina's command registry; commands registered another way only appear when the mod lists them.
- Not every combination of mods, resource packs, multiplayer, and hardware has been tested.

## License

Source code: [MIT](LICENSE), Copyright © 2026 Noyn. Bundled library license texts are included in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt). The bundled icon and preview images are excluded from the source-code license and retain their original rights. System/game fonts and cached third-party artwork or README files are not redistributed.
