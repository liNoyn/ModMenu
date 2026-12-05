# ModMenu

[日本語](README.ja-JP.md) · [English](README.en-US.md) · [简体中文](README.md)

适用于 **Minecraft 基岩版（Windows GDK）** 的游戏内模组管理菜单，供 [LeviLauncher](https://github.com/LiteLDev/LeviLauncher) / LeviLamina 玩家使用。无需离开游戏即可浏览、设置模组并检查更新。

**版本 0.2.0** · **作者：Noyn** · **Windows x64** · **Minecraft 1.26.60.05**

![ModMenu 模组列表（简体中文）](assets/previews/mod-menu-zh-CN.png)

## 功能

**列表与详情**
- 从主菜单或暂停菜单的 **Mods** 按钮打开，列出 `native` 和 `preload-native` 模组。
- 搜索、排序（按名称或有更新的优先）和筛选（库模组、已禁用、未加载）。
- 显示图标、作者、描述、链接、许可证、加载状态、前置模组状态，以及按 Markdown 显示的 README。
- 缺少的信息从 [LeviMC 模组目录](https://levimc.org/mods/)补充，支持 SVG 和 WebP 图片。

**操作**
- 启用或禁用模组（**重启游戏后生效**，可在等待重启列表中撤销）。
- 编辑 JSON 配置：模组提供 `modmenu.json` 时按分区、滑块和候选值显示，否则使用通用编辑器。
- 设置按钮也可以打开模组的自定义界面（C API）或模组自己的菜单（快捷键）。
- 命令按钮可代为输入聊天命令。在 LeviLamina 注册的命令会被自动识别。

**更新检查**
- 从 LeviMC（lip）、GitHub Releases、CurseForge 或 JSON 地址单独或批量检查。不自动下载或安装。

**其他**
- 日本語 / English / 简体中文 界面，文本框支持输入法。
- 上下方向键选择、**Enter** 打开设置、**Ctrl+F** 搜索、**Esc** 返回。

## 安装

使用 lip：

```powershell
lip install github.com/liNoyn/ModMenu
```

手动安装：关闭游戏，将 [Releases](https://github.com/liNoyn/ModMenu/releases) 中 ZIP 内的 `ModMenu` 文件夹放入对应版本的 `mods/`。

- 目标版本为 **Minecraft 基岩版 1.26.60.05 / Windows x64**。
- 需要 PreLoader 的符号解析和挂钩功能。

从旧 BEModMenu 迁移时，请关闭游戏，将 `BEModMenu/config` 复制到 `ModMenu/config`，再将旧文件夹移出 `mods/`。

## 使用

从主菜单或暂停菜单的 **Mods** 按钮打开。没有全局开关快捷键。

| 项目 | 位置 |
| --- | --- |
| 菜单设置 | 底部的“菜单设置”，保存在 `mods/ModMenu/config/menu.json` |
| 日志 | `mods/ModMenu/logs/latest.log` |
| 下载的目录和图片 | `mods/ModMenu/cache/` |
| 已编辑配置的备份 | 原文件旁的 `.bak` |

### 界面语言

“菜单设置” → “语言”可在 **跟随游戏 / 日本語 / English / 简体中文** 之间切换（`menu.json` 的 `language`：`auto`、`ja_JP`、`en_US`、`zh_CN`）。`auto` 跟随游戏的语言选择，在获取到之前使用 Windows 显示语言。不支持的语言显示为英语。模组描述和 README 不会翻译。

### Mods 按钮不可用时

遇到不支持的游戏版本、修改过的菜单定义或缺少 PreLoader 功能时，不会添加按钮。状态和原因显示在菜单设置中。

仅在这种情况下，可以将备用按键设为 **关 / F6～F10**（默认关闭）。如果完全无法打开菜单，请关闭游戏，在 `config/menu.json` 中加入 `"fallbackKey": 120` 选择 F9（`0` 为关闭，`117`～`121` 对应 F6～F10）。

## 模组作者

无需任何处理，所有模组都会显示在列表中。如需改善显示或设置界面，可使用 `modmenu.json`、适配器或 C API。键与 ModMenuBE 相同，一个文件可同时支持两者。

```json
{
  "description": { "zh_CN": "显示 HUD。", "en_US": "Shows a HUD." },
  "update": { "lip": "github.com/example/ExampleMod" },
  "commands": ["example reload"],
  "config": { "files": [{ "path": "config/config.json", "listedOnly": false }] }
}
```

全部字段请参阅 **[模组作者指南](https://github.com/liNoyn/ModMenu/blob/main/docs/modding.md)**。

## 构建

准备 Visual Studio 2022 C++ Build Tools、Windows SDK 和 [xmake](https://xmake.io)（开发时使用 3.1.2），在源码根目录运行：

```powershell
xmake f -a x64 -m release -p windows -y
xmake -y
xmake build ModelTests
.\build\windows\x64\release\ModelTests.exe
powershell -File tools/package.ps1 -SkipBuild
```

运行文件输出到 `dist/ModMenu/`；发布 ZIP、lip 用 ZIP、源代码 ZIP 和 SHA-256 校验值输出到 `artifacts/`。GitHub Actions 会在每次推送时构建和测试，推送 `v*` 标签时以 [CHANGELOG.md](CHANGELOG.md) 的内容发布 Release。

## 限制

- 按钮仅在可执行文件 **1.26.60.5** 和已验证的菜单定义上添加。
- 界面是 DirectX 叠加层。游戏中用备用按键打开时，游戏本身不会暂停。
- 前置模组只检查名称和启用状态，不验证版本约束。
- 等待重启列表只跟踪本次运行中的操作，不会覆盖被外部修改的 manifest。
- 命令按钮和模组菜单按键会在菜单关闭后发送真实的键盘输入。命令按钮假定聊天键为默认的 T。
- 会连接 LeviMC、GitHub 等网站获取信息。
- 未测试所有模组、资源包、多人游戏和硬件的组合。

## 致谢

- [Mod Menu](https://github.com/TerraformersMC/ModMenu)（TerraformersMC）：Java 版的模组列表，本菜单的外观和使用方式以其为范本。
- [ModMenuBE](https://github.com/AFAlimru/ModMenuBE)（AFAlimru）：更早的基岩版模组菜单。参考了其功能，并与其 `modmenu.json` 格式和 C API v2 函数表保持兼容。
- [LeviLamina](https://github.com/LiteLDev/LeviLamina)、[PreLoader](https://github.com/LiteLDev/PreLoader)、[LeviLauncher](https://github.com/LiteLDev/LeviLauncher)、[lip](https://github.com/LiteLDev/lip)（LiteLDev）：模组加载与安装的基础，以及 [LeviMC](https://levimc.org/mods/) 模组目录。LeviLamina 的图标归 LiteLDev 所有。
- [Dear ImGui](https://github.com/ocornut/imgui)（Omar Cornut）、[MinHook](https://github.com/TsudaKageyu/minhook)（Tsuda Kageyu）、[JSON for Modern C++](https://github.com/nlohmann/json)（Niels Lohmann）：用于绘制、挂钩和 JSON 处理的库。
- 所有公开作品的模组作者。

## 许可证

源代码采用 [MIT](LICENSE)，Copyright © 2026 Noyn。第三方库许可证原文汇总于 [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt)。随附的图标和预览图片不属于 MIT 许可范围，权利归各自的权利人所有。系统及游戏字体、运行时获取的其他模组图片和 README 不随本项目分发。
