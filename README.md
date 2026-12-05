# ModMenu

[日本語](README.ja-JP.md) · [English](README.en-US.md) · [简体中文](README.md)

适用于 **Minecraft 基岩版 Windows GDK** 的游戏内模组管理菜单，供 [LeviLauncher](https://github.com/LiteLDev/LeviLauncher) / LeviLamina 玩家使用。

**版本 0.2.0** · **作者：Noyn** · **Windows x64** · **Minecraft 1.26.60.05**

## 预览

简体中文界面的模组列表，仅显示 ModMenu 和 LeviLamina。由 `tests/Preview.cpp` 绘制并导出透明 PNG。

![ModMenu 模组列表（简体中文）](assets/previews/mod-menu-zh-CN.png)

## 功能

- 从主菜单或暂停菜单的 **Mods** 按钮打开，列出 `mods/` 下的 `native` 和 `preload-native` 模组。
- 按名称、作者、标签搜索；可选搜索描述。支持名称排序、有更新的优先，以及库模组、已禁用和未加载模组筛选。
- 显示图标、版本、作者、描述、链接、许可证、加载状态、文件夹和 README（标题、列表、表格、代码和链接按 Markdown 显示）。
- 启用或禁用模组：在 `manifest.json` 和 `manifest.json.close` 之间重命名，**重启游戏后生效**。可在等待重启的更改列表中撤销。
- 按 `modmenu.json` 的分区、名称、滑块和候选值编辑 JSON 配置，也提供通用配置编辑器。点击设置按钮、Enter 或双击即可打开。
- 模组也可以通过 C API 注册设置界面，或让设置按钮打开模组自己的菜单（快捷键或 API 回调）。
- 命令按钮可代为输入聊天命令。在 LeviLamina 注册的命令会被自动识别。
- 单独或批量从 LeviMC（lip）、GitHub Releases、CurseForge 或 JSON 地址检查更新，可限定在同一次版本线内；不自动下载或安装。
- 从 [LeviMC 模组目录](https://levimc.org/mods/)补充缺失的图标、描述、作者、许可证、链接和 README。支持 SVG 和 WebP 图片，LeviLamina 显示带背景的官方叶子图标。
- 文本框支持中文、日文等输入法；字体中缺少的字符会在显示时补充。
- 显示前置模组缺失或已禁用的状态。存在 `logs` 文件夹时，可从详情打开。
- 上下方向键选择、**Enter** 打开设置、**Ctrl+F** 搜索、**Esc** 返回。

没有默认的全局开关快捷键。只有无法确认 Mods 按钮已添加时，才会启用可选备用按键，**默认关闭**。

## 界面语言

打开底部的 **菜单设置 → 语言**，循环选择：

- **跟随游戏**（默认）
- **日本語**
- **English**
- **简体中文**

切换后立即生效，并保存在 `mods/ModMenu/config/menu.json` 的 `language` 字段中，取值分别为 `auto`、`ja_JP`、`en_US`、`zh_CN`。

在支持的游戏版本中，自动模式会监听游戏的语言选择。尚未获取到游戏语言或相关功能不可用时，使用 Windows 显示语言；如果启动时未获取到游戏语言，可在游戏设置中重新选择语言以触发同步。不支持的语言回退到英语。配置项目的多语言标签优先使用当前界面语言。模组作者提供的描述及 README 不会自动翻译。

## 安装

使用 lip：`lip install github.com/liNoyn/ModMenu`。手动安装：关闭游戏，将发布 ZIP 内的 `ModMenu` 文件夹放入对应版本的 `mods/`：

```text
<游戏目录>/mods/ModMenu/
├── ModMenu.dll
├── manifest.json
├── ModMenuApi.h
├── adapters/
│   └── LeviLamina.json
├── assets/
│   └── icon.png
└── THIRD_PARTY_NOTICES.txt
```

ModMenu 自身的图标位于 `assets/icon.png`，已包含在源码中；其他用户自行构建时也会打包同一张图片。

目标版本为 **Minecraft 基岩版 1.26.60.05 / Windows x64**，需要 PreLoader 的符号解析和挂钩功能。启动后，从主菜单或暂停菜单的 Mods 按钮打开。

菜单设置保存在 `mods/ModMenu/config/menu.json`，日志位于 `mods/ModMenu/logs/latest.log`。保存其他模组的配置时，会先创建原文件的 `.bak` 备份。

从旧 BEModMenu 迁移时，请关闭游戏并备份旧目录，将旧 `BEModMenu/config` 复制到新 `ModMenu/config`，再将旧模组目录移出 `mods/`，避免同时加载两个版本。

## 让你的模组支持 ModMenu

以下内容均为可选：不做任何处理也会显示在列表中，缺少的信息由 LeviMC 补充。字段可写在 `manifest.json` 的 `modmenu` 中，或同目录的 `modmenu.json` 中（与 ModMenuBE 使用相同的键，一个文件可同时支持两者）。

| 模组提供的内容 | 设置按钮的行为 |
| --- | --- |
| 通过 C API 注册的界面 | 在 ModMenu 内打开该界面 |
| C API 的 `setExternalScreen` | 关闭 ModMenu 并调用注册的函数 |
| `open.hotkey` | 关闭 ModMenu 并按下模组菜单的按键 |
| `config.files` | 编辑指定的 JSON 文件 |
| 无 | 搜索 `config/` 下的 JSON，以及模组根目录的 `config.json` / `settings.json` |
| `"config": false` | 隐藏 |

| 字段 | 说明 |
| --- | --- |
| `displayName` / `description` | 显示名称和描述，可用字符串或语言对象（`zh_CN`、`en_US`、`ja_JP` 等） |
| `icon` | 模组目录内的图片。未指定时依次查找 `icon.png`、`assets/icon.png`、`pack_icon.png`、`logo.png`，然后是 LeviMC 图标和作者的 GitHub 头像 |
| `authors` / `contributors` / `license` / `links` | 作者、许可证和链接（`source`、`issues`、`website`、`documentation` 等） |
| `badges` | `library`（仅在显示库模组时出现）、`deprecated`（已弃用）、`client` |
| `parent` | 显示在父模组下方 |
| `lip` | lip / LeviMC 的 ID，用于目录信息和更新检查 |
| `update` | `false`（不检查）、URL 字符串，或包含 `lip`、`github`（`owner/repo`）、`curseforge`（项目 ID）、`url` 之一的对象；`sameMinor: true` 只考虑相同 major.minor 的版本 |
| `open.hotkey` | 模组菜单的按键：`"Alt+M"`、`"Ctrl+Shift+F5"`、`"MouseSide1"` 等字符串，或从配置读取的 `{ "file", "key", "default" }` |
| `commands` | 聊天命令按钮（不需要开头的 `/`），会输入到聊天栏并发送，在世界内可用 |
| `config.files` | 要编辑的 JSON 文件，支持 `title`、`sections`、`hidden`、`listedOnly`、`restartRequired`；选项支持 `label`、`description`、`min`、`max`、`step`、`format`、`choices`、`readOnly` |

未设置 `update` 时先检查 LeviMC，再检查 `links.source` 的 GitHub Releases。CurseForge 需要在 `config/menu.json` 的 `curseforgeApiKey` 或环境变量 `CURSEFORGE_API_KEY` 中提供 API 密钥。

ModMenu 还会读取 `mods/ModMenu/adapters/<manifest 的 name>.json` 作为其他模组的适配器（模组自己的 `modmenu.json` 优先），并随附 LeviLamina 的适配器。需要用代码构建界面时，可使用 [`include/ModMenuApi.h`](include/ModMenuApi.h) 中的 C API：通过 `GetModuleHandleW(L"ModMenu.dll")` 和 `GetProcAddress(..., "ModMenu_GetApi")` 在运行时获取，无需链接。函数表与 ModMenuBE 的 API v2 布局相同。

完整的示例见 [英文说明](README.en-US.md)。

## Mods 按钮不可用时

遇到不支持的游戏版本、修改过的菜单定义或缺少 PreLoader 功能时，会跳过按钮注入。菜单设置中会显示集成状态及已知原因。

可选备用按键为 **关 / F6～F10**。如果完全无法进入菜单，可在关闭游戏后，在 `config/menu.json` 中加入 `"fallbackKey": 120` 选择 F9。保留已有字段并确保 JSON 有效。`0` 代表关闭，`117`～`121` 对应 F6～F10。

备用按键仅在至少一个菜单按钮未确认添加时有效，不代表对其他游戏版本的内部集成提供保证。

## 构建

准备 Visual Studio 2022 C++ Build Tools、Windows SDK 和 [xmake](https://xmake.io)。开发环境使用 xmake 3.1.2。

```powershell
xmake f -a x64 -m release -p windows -y
xmake -y
xmake build ModelTests
.\build\windows\x64\release\ModelTests.exe
.\tools\package.ps1 -SkipBuild
```

运行文件输出到 `dist/ModMenu`。`tools/package.py` 会在 `artifacts/` 中生成发布 ZIP、供 `lip.toml` 使用的 `mcmod` ZIP、源代码 ZIP 和 SHA-256 校验值。推送 `v*` 标签时，GitHub Actions 会以 `CHANGELOG.md` 的内容发布 GitHub Release。

## 许可证

源代码采用 [MIT](LICENSE)，Copyright © 2026 Noyn。第三方库许可证原文汇总于 [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt)。随附的图标和预览图片不属于源代码 MIT 许可范围，其权利归原权利人所有。系统及游戏字体、缓存的其他模组图片和 README 不随本项目分发。
