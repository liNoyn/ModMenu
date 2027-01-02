# Changelog

## 0.3.1

- Settings and keys that mods share are read from the [LeviLamina C API](https://github.com/liNoyn/LeviLamina-C-API) 0.2.0.

## 0.3.0

- Mods that share settings through the [LeviLamina C API](https://github.com/liNoyn/LeviLamina-C-API) get a settings screen in ModMenu without any extra work, with a tab for their keys. Other mods can open ModMenu through the key action `modmenu:open`. A screen or hotkey made for ModMenu is still preferred; the Config button opens the mod's own screen first, as in the Java Mod Menu. ModMenu does not need the LeviLamina C API.
- The menu looks like Java Edition: the smooth letters of Bedrock's own menus (read from the installation, not shipped), sizes in whole GUI pixels, and buttons, sliders, tabs, badges and lists drawn after Java's and those of the Java Mod Menu.
- The details page follows the Java Mod Menu: description, links, license, authors. Keys (with clashes), commands, "Edit in ModMenu", type, group, folder and logs appear with the new option "Keys and commands in details", which is off at first.
- The rows of the mod list are a step smaller than the rest of the menu, so that more mods fit.
- New settings screen for mods (ModMenuApi and LeviLamina C API): laid out as the options screens of Java Edition, with "Name: value" buttons in two columns, descriptions as tooltips, tabs in the middle, a search over all tabs (Ctrl+F, always shown for more than 40 settings), headings for options named "Group: option", a color picker for `#AARRGGBB` values, and whole numbers with a very wide range are typed instead of dragged.
- Keys shared through the LeviLamina C API are assigned by pressing them, and removed with the button next to them.
- Whole-number sliders in the settings editor look like the other sliders, and READMEs no longer show `&nbsp;` and similar codes.
- ModMenu describes itself in English, Japanese and Simplified Chinese in the mod list.
- New icon: the one of Mod Menu for Java Edition (MIT).
- The license is now LGPL-3.0-only. Releases up to 0.2.0 were MIT.

## 0.2.0

### Mod authors
- `modmenu.json` now covers the same fields as ModMenuBE: localized `displayName` / `description`, `contributors`, `deprecated` badge, `lip`, `update`, `open`, `commands`, and config `title`, `sections` (shown in order), `hidden`, `listedOnly`, `restartRequired`, `step` and `format`.
- C API (`ModMenuApi.h`, exported as `ModMenu_GetApi`): settings screens with tabs, headers, toggles, sliders, text, choices and buttons; external screens; run-time metadata; command buttons; open/close the menu. The table layout matches ModMenuBE's API v2. A faulting callback turns its screen off instead of crashing the game.
- Adapters: `mods/ModMenu/adapters/<name>.json` describes mods that ship no metadata. One for LeviLamina's `config/Config.json` is included.

### Players
- Update checks from LeviMC (lip), GitHub Releases, CurseForge and JSON URLs, optionally limited to the same minor version line. The result shows the published version even when you are up to date.
- Command buttons type a mod's chat commands. Commands that mods register with LeviLamina are found automatically.
- The Config button can open a mod's own menu through its hotkey.
- READMEs are rendered from Markdown: headings, lists, tables, code blocks, quotes and links. Badge images are left out.
- IME input (Japanese, Chinese, Korean, ...) in text fields, and characters missing from the font are added when they appear.
- LeviLamina shows its official leaf on an opaque background (the LiteLDev avatar, as ModMenuBE does) instead of the transparent icon. SVG and WebP icons from the catalogue are converted for display; the owner's GitHub avatar is the last fallback. Authors are filled in from LeviMC too.
- Settings files saved with a byte order mark (Notepad, PowerShell) are read correctly.

### Distribution
- `lip.toml`: `lip install github.com/liNoyn/ModMenu`.
- Release ZIPs are built with forward-slash paths; a flat `mcmod` ZIP is added for lip. Tagged builds publish the GitHub release automatically.

## 0.1.0

- First release.
