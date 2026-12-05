# Changelog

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
