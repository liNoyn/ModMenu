# Supporting ModMenu in your mod

<p align="left">
  <a href="modding.ja.md">日本語</a>
</p>

Everything below is optional: ModMenu lists every mod and fills gaps from LeviMC. The fields can go under `modmenu` in `manifest.json` or in a `modmenu.json` next to it (the same keys as ModMenuBE, so one file serves both menus).

| What the mod provides | Config button |
| --- | --- |
| A screen registered through the C API | Opens that screen inside ModMenu |
| `setExternalScreen` in the C API | Closes ModMenu and calls your function |
| `open.hotkey` | Closes ModMenu and presses your menu's key |
| Settings shared through the [LeviLamina C API](https://github.com/liNoyn/LeviLamina-C-API) (`addSetting`) | Opens a screen made from them, with a tab for the mod's keys and their clashes |
| `config.files` | Edits the listed JSON files |
| Nothing | Searches `config/` and root-level `config.json` / `settings.json` |
| `"config": false` | Hidden |

## 1. Mod information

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
| `commands` | Chat command buttons (no leading slash). They are typed into the chat and sent; they work inside a world. Shown when "Keys and commands in details" is on in the menu settings |
| `config` | `false`, an array of files, or `{ "files": [...] }` (see below) |

Without `update`, ModMenu checks LeviMC first and then GitHub Releases from `links.source`. A URL source returns `{ "version": "1.2.0", "url": "https://..." }`, optionally with a `versions` array. CurseForge needs an API key in `curseforgeApiKey` of `config/menu.json` or the `CURSEFORGE_API_KEY` environment variable.

## 2. Configuration files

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

## 3. Adapters for mods you do not maintain

ModMenu reads `mods/ModMenu/adapters/<manifest name>.json` (same keys as above) before the mod's own `modmenu.json`, which takes precedence. ModMenu ships one for LeviLamina's `config/Config.json`.

## 4. C API

For screens built from code, a mod looks ModMenu up at run time; nothing is linked, and the mod still loads without ModMenu. Copy [`include/ModMenuApi.h`](../include/ModMenuApi.h) (also in the release ZIP):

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

## 5. Listing on LeviMC

ModMenu reads [levimc.org/mods](https://levimc.org/mods/), which lip and LeviLauncher also use. Publishing your mod there with a `lip.toml` (logo, description, README) is enough for ModMenu to show it, even without any of the files above.
