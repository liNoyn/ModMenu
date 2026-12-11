<p align="left">
  <a href="README.md">English</a> &nbsp;·&nbsp; <a href="README.ja.md">日本語</a>
</p>

# ModMenu for LeviLamina

**Version 0.2.0** · **Author: Noyn** · **Windows x64** · **Minecraft 1.26.60.05**

面向 **Minecraft 基岩版（Windows GDK）**的游戏内模组管理器，供 [LeviLauncher](https://github.com/LiteLDev/LeviLauncher) / LeviLamina 玩家使用。无需退出游戏即可浏览、配置模组并检查更新。

## 目录

1. [安装](#安装)
2. [功能](#功能)
3. [使用方法](#使用方法)
4. [面向模组作者](#面向模组作者)
5. [构建](#构建)
6. [限制](#限制)
7. [致谢](#致谢)
8. [许可证](#许可证)

## 安装

使用 lip：

```powershell
lip install github.com/liNoyn/ModMenu
```

手动安装：退出游戏，将[发布](https://github.com/liNoyn/ModMenu/releases) ZIP 中的 `ModMenu` 文件夹放入目标版本的 `mods/` 文件夹。

- 目标为 **Minecraft 基岩版 1.26.60.05 / Windows x64**。
- 需要 PreLoader 的符号解析与挂钩功能。

从 BEModMenu 迁移时，关闭游戏，将 `BEModMenu/config` 复制到 `ModMenu/config`，并将旧文件夹移出 `mods/`。

## 功能

**列表与详情**
- 从主菜单或暂停菜单的 **Mods** 打开。列出 `native` 与 `preload-native` 模组。
- 搜索、排序（按名称或更新优先）与筛选（库、已禁用、未加载）。
- 图标、作者、描述、链接、许可证、加载状态、依赖状态，以及由 Markdown 渲染的 README。
- 缺失的详情从 [LeviMC 模组目录](https://levimc.org/mods/)获取，包括 SVG 与 WebP 图片。

**操作**
- 启用或禁用模组（在**重启游戏后**生效；待生效的更改可以撤销）。
- 编辑 JSON 设置：模组附带 `modmenu.json` 时使用带分区、滑杆与选项的编辑器，否则使用通用编辑器。
- Config 按钮也可以打开模组自己的界面（C API）或其菜单（热键）。
- 命令按钮会输入模组的聊天命令。通过 LeviLamina 注册的命令会被自动找到。

**更新**
- 通过 LeviMC（lip）、GitHub Releases、CurseForge 或 JSON URL 检查更新，可逐个或一次全部检查。不会自动下载或安装任何内容。

**其他**
- 日本語 / English / 简体中文 界面，文本框支持 IME 输入。
- 上/下选择，**Enter** 打开设置，**Ctrl+F** 搜索，**Esc** 返回。

## 使用方法

从主菜单或暂停菜单打开 **Mods**。没有全局开关按键。

| 内容 | 位置 |
| --- | --- |
| 菜单设置 | 底部的 **Menu settings**；保存在 `mods/ModMenu/config/menu.json` |
| 日志 | `mods/ModMenu/logs/latest.log` |
| 下载的目录与图片 | `mods/ModMenu/cache/` |
| 编辑过的模组设置备份 | 原文件旁的 `.bak` |

### 显示语言

**Menu settings → Language** 在**跟随游戏 / 日本語 / English / 简体中文**之间切换（`menu.json` 中的 `language`：`auto`、`ja_JP`、`en_US`、`zh_CN`）。`auto` 跟随游戏的语言选择，在检测到之前使用 Windows 界面语言。不支持的语言回退为 English。模组描述与 README 不会被翻译。

### Mods 按钮不可用时

在不支持的游戏版本、被修改过的菜单定义或缺少 PreLoader 功能时，不会添加按钮。菜单设置中会显示状态与原因。

仅在这种情况下，可以将备用按键设为 **Off / F6–F10**（默认关闭）。如果完全无法打开菜单，关闭游戏并在 `config/menu.json` 中加入 `"fallbackKey": 120` 以使用 F9（`0` 为关闭，`117`–`121` 为 F6–F10）。

## 面向模组作者

所有模组无需任何操作即可被列出。要改善模组的外观或配置方式，可使用 `modmenu.json`、适配器或 C API。键名与 ModMenuBE 相同，因此一个文件可同时供两个菜单使用。

```json
{
  "description": { "en_US": "Shows a HUD.", "ja_JP": "HUDを表示します。" },
  "update": { "lip": "github.com/example/ExampleMod" },
  "commands": ["example reload"],
  "config": { "files": [{ "path": "config/config.json", "listedOnly": false }] }
}
```

每个字段的说明见 **[模组作者指南](https://github.com/liNoyn/ModMenu/blob/main/docs/modding.md)**。

## 构建

安装 Visual Studio 2022 C++ Build Tools、Windows SDK 与 [xmake](https://xmake.io)（开发时为 3.1.2），然后在源码根目录运行：

```powershell
xmake f -a x64 -m release -p windows -y
xmake -y
xmake build ModelTests
.\build\windows\x64\release\ModelTests.exe
powershell -File tools/package.ps1 -SkipBuild
```

运行时文件输出到 `dist/ModMenu/`；发布 ZIP、lip ZIP、源码 ZIP 与 SHA-256 校验和输出到 `artifacts/`。GitHub Actions 会构建并测试每次推送，`v*` 标签会使用 [CHANGELOG.md](CHANGELOG.md) 中的说明发布版本。

## 限制

- 按钮仅在可执行文件 **1.26.60.5** 且菜单定义已验证时添加。
- 界面是 DirectX 覆盖层。用备用按键在游戏过程中打开时不会暂停游戏。
- 依赖检查涵盖名称与启用状态，不涵盖版本约束。
- 待生效的更改仅跟踪当前会话中的操作。外部编辑过的 manifest 永远不会被覆盖。
- 命令按钮与模组菜单按键会在菜单关闭后发送真实的键盘输入。命令按钮假定聊天键为默认的 T。
- 信息从 LeviMC、GitHub 等站点下载。
- 并非模组、资源包、多人游戏与硬件的每种组合都经过测试。

## 致谢

- [Mod Menu](https://github.com/TerraformersMC/ModMenu) by TerraformersMC：本菜单外观与操作所参照的 Java 版模组列表。
- [ModMenuBE](https://github.com/AFAlimru/ModMenuBE) by AFAlimru：早先的基岩版模组菜单。其功能作为参考，`modmenu.json` 与 C API v2 表与之保持兼容。
- [LeviLamina](https://github.com/LiteLDev/LeviLamina)、[PreLoader](https://github.com/LiteLDev/PreLoader)、[LeviLauncher](https://github.com/LiteLDev/LeviLauncher) 与 [lip](https://github.com/LiteLDev/lip) by LiteLDev：加载与安装体系，以及 [LeviMC](https://levimc.org/mods/) 模组目录。LeviLamina 的图标归 LiteLDev 所有。
- [Dear ImGui](https://github.com/ocornut/imgui) by Omar Cornut、[MinHook](https://github.com/TsudaKageyu/minhook) by Tsuda Kageyu 与 [JSON for Modern C++](https://github.com/nlohmann/json) by Niels Lohmann：用于绘制、挂钩与 JSON 的库。
- 每一位发布自己作品的模组作者。

## 许可证

源码采用 [LGPL-3.0-only](LICENSE)（[COPYING](COPYING) 为其所包含的 GPL-3.0 文本），Copyright © 2026 Noyn。附带库的许可证文本见 [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt)。附带图标不受 LGPL-3.0 许可证覆盖，归其所有者所有。系统与游戏字体，以及运行时获取的第三方图片或 README，不会被再分发。
