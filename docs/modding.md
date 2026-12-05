# 让你的模组支持 ModMenu

[日本語](modding.ja-JP.md) · [English](modding.en-US.md) · [简体中文](modding.md)

以下内容均为可选：不做任何处理也会显示在列表中，缺少的信息由 LeviMC 补充。字段可写在 `manifest.json` 的 `modmenu` 中，或同目录的 `modmenu.json` 中（与 ModMenuBE 使用相同的键，一个文件可同时支持两者）。

| 模组提供的内容 | 设置按钮的行为 |
| --- | --- |
| 通过 C API 注册的界面 | 在 ModMenu 内打开该界面 |
| C API 的 `setExternalScreen` | 关闭 ModMenu 并调用注册的函数 |
| `open.hotkey` | 关闭 ModMenu 并按下模组菜单的按键 |
| `config.files` | 编辑指定的 JSON 文件 |
| 无 | 搜索 `config/` 下的 JSON，以及模组根目录的 `config.json` / `settings.json` |
| `"config": false` | 隐藏 |

## 1. 模组信息

```json
{
  "displayName": "Example Mod",
  "description": { "en_US": "Shows a HUD.", "zh_CN": "显示 HUD。" },
  "icon": "icon.png",
  "license": "MIT",
  "authors": ["ExampleAuthor"],
  "links": { "source": "https://github.com/example/ExampleMod", "issues": "https://github.com/example/ExampleMod/issues" },
  "badges": ["client"],
  "lip": "github.com/example/ExampleMod",
  "update": { "lip": "github.com/example/ExampleMod", "sameMinor": false },
  "open": { "hotkey": { "file": "config/config.json", "key": "menuKey", "default": "Alt+M" } },
  "commands": ["example reload", { "command": "example info", "label": { "zh_CN": "显示信息" } }]
}
```

| 字段 | 说明 |
| --- | --- |
| `displayName` / `description` | 显示名称和描述，可用字符串或语言对象（`zh_CN`、`en_US`、`ja_JP` 等） |
| `icon` | 模组目录内的图片。未指定时依次查找 `icon.png`、`assets/icon.png`、`pack_icon.png`、`logo.png`，然后是 LeviMC 图标和作者的 GitHub 头像 |
| `authors` / `contributors` / `license` / `links` | 作者、许可证和链接（`source`、`issues`、`website`、`documentation` 等） |
| `badges` | `library`（仅在显示库模组时出现）、`deprecated`（已弃用）、`client` |
| `parent` | 显示在父模组下方 |
| `lip` | lip / LeviMC 的 ID，用于目录信息和更新检查 |
| `update` | `false`（不检查）、URL 字符串，或包含 `lip`、`github`（`owner/repo`）、`curseforge`（项目 ID）、`url` 之一的对象；`sameMinor: true` 只考虑相同 major.minor 的版本 |
| `open.hotkey` | 模组菜单的按键：`"Alt+M"`、`"Ctrl+Shift+F5"`、`"MouseSide1"` 等字符串，或从配置读取的 `{ "file", "key", "default" }`。配置值为 `null` 时视为未设置 |
| `commands` | 聊天命令按钮（不需要开头的 `/`），会输入到聊天栏并发送，在世界内可用 |
| `config` | `false`、文件数组，或 `{ "files": [...] }`（见下文） |

未设置 `update` 时先检查 LeviMC，再检查 `links.source` 的 GitHub Releases。URL 来源需返回 `{ "version": "1.2.0", "url": "https://..." }`（也可包含 `versions` 数组）。CurseForge 需要在 `config/menu.json` 的 `curseforgeApiKey` 或环境变量 `CURSEFORGE_API_KEY` 中提供 API 密钥。

## 2. 配置文件

```json
{
  "config": {
    "files": [{
      "path": "config/options.json",
      "title": { "zh_CN": "选项" },
      "hidden": ["version"],
      "listedOnly": false,
      "restartRequired": false,
      "sections": [{
        "title": { "zh_CN": "HUD", "en_US": "HUD" },
        "options": [
          { "key": "hud.enabled", "label": { "zh_CN": "显示 HUD", "en_US": "Show HUD" } },
          { "key": "hud.opacity", "label": "不透明度", "min": 0, "max": 100, "step": 5, "format": "%d%%" },
          { "key": "language", "choices": [{ "value": "zh_CN", "label": "简体中文" }, { "value": "en_US", "label": "English" }] }
        ]
      }]
    }]
  }
}
```

- `path` 是相对于模组目录的路径，不能编辑目录之外的文件。`key` 可用 `hud.enabled` 形式或 JSON Pointer（`/hud/enabled`）。
- 分区按书写顺序显示。未列出的键归入“其他”（`listedOnly: true` 时不显示）；`hidden` 中的键始终隐藏。
- 布尔值显示开关；数值在设置 `min` / `max` 时显示滑块（支持 `step` 和 printf 风格的 `format`）；字符串显示输入框；`choices` 点击循环切换（右键返回）。`readOnly: true` 禁止修改。
- `restartRequired: false` 时保存后不显示重启提示。保存前会创建 `.bak` 备份。

## 3. 其他模组的适配器

ModMenu 会读取 `mods/ModMenu/adapters/<manifest 的 name>.json`（键与上文相同）。如果模组自带 `modmenu.json`，则以模组自己的为准。随附 LeviLamina `config/Config.json` 的适配器。

## 4. C API

用代码构建设置界面时，在运行时查找 ModMenu 即可，无需链接；没有安装 ModMenu 时模组照常运行。复制 [`include/ModMenuApi.h`](../include/ModMenuApi.h)（发布 ZIP 中也包含）：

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
    api->addCategory("ExampleMod", "general", "常规");
    api->addBool("ExampleMod", "enabled", "启用", NULL, getEnabled, setEnabled, NULL);
    api->setOnSave("ExampleMod", save, NULL);
    api->addCommand("ExampleMod", "example reload", "重新加载", NULL);
}
```

`mod` 填写 manifest 中的 `name`。函数表与 ModMenuBE 的 API v2 布局相同，只需更换模块名即可同时支持两者。回调在菜单打开期间于渲染线程调用；回调崩溃时不会让游戏崩溃，而是停止该界面。`setMetadata` 接受上文的 JSON 键，`openMenu` / `closeMenu` / `isMenuOpen` 用于控制菜单。

## 5. 在 LeviMC 上架

ModMenu 读取 lip 和 LeviLauncher 同样使用的 [levimc.org/mods](https://levimc.org/mods/)。附带 `lip.toml`（图标、描述、README）上架后，即使没有上述文件也能显示模组信息。
