<p align="left">
  <a href="README.md">English</a> &nbsp;·&nbsp; <a href="README.ja.md">日本語</a>
</p>

# ModMenu for LeviLamina

无需离开 Minecraft 基岩版，即可查看已安装的模组、更改设置并检查更新。外观和操作参照 Java 版的 [Mod Menu](https://github.com/TerraformersMC/ModMenu)。

**版本 0.3.1** · **作者：Noyn** · **Minecraft 基岩版 1.26.60.05（Windows x64）** · **LeviLamina 26.60.x**

![模组列表](assets/previews/list.png)

## 安装

使用 [lip](https://github.com/LiteLDev/lip)：

```powershell
lip install github.com/liNoyn/ModMenu
```

手动安装：关闭游戏，从 [Releases](https://github.com/liNoyn/ModMenu/releases) 下载 `ModMenu-0.3.1-windows-x64.zip`，将其中的 `ModMenu` 文件夹放入所用游戏版本的 `mods` 文件夹。

更新时替换文件即可。设置保存在 `mods/ModMenu/config` 中，不包含在 ZIP 内。

## 使用

在标题画面或暂停菜单中点击 **Mods**。

- **查找模组**：可以搜索、排序和筛选。缺少信息的模组会从 [LeviMC 目录](https://levimc.org/mods/)补充。
- **更改设置**：如果模组有自己的设置界面，设置按钮会打开它；否则打开由设置文件生成的界面。
- **启用或禁用**：下次启动游戏时生效，在此之前可以撤销。
- **检查更新**：来源包括 LeviMC、GitHub Releases、CurseForge 和 URL。只会提示有新版本，不会下载或安装。

![更改设置](assets/previews/settings.png)

| 按键 | |
| --- | --- |
| ↑ / ↓ | 选择模组 |
| Enter | 打开设置 |
| Ctrl+F | 搜索 |
| Esc | 返回 |

界面支持简体中文、英语和日语，并跟随游戏的语言。在底部的**菜单设置**中可以更改语言，也可以选择是否显示各模组的按键、命令和文件夹。

安装 [LeviLamina C API](https://github.com/liNoyn/LeviLamina-C-API) 后，模组在其中共享的设置和按键也会显示在 ModMenu 中，多个模组共用的按键会有标记。LeviLamina C API 不是必需的。

## 没有 Mods 按钮时

ModMenu 只在已确认的游戏版本中添加按钮。其他版本的 Minecraft，或其他修改菜单的内容，可能导致按钮不出现。原因会显示在**菜单设置**中。

如需改用按键打开，请关闭游戏，并在 `mods/ModMenu/config/menu.json` 中加入 `"fallbackKey": 120`。这是 F9；`117` 到 `121` 对应 F6 到 F10，`0` 为关闭。该按键只在按钮缺失时有效。

日志位于 `mods/ModMenu/logs/latest.log`。提交 [Issue](https://github.com/liNoyn/ModMenu/issues) 时请附上。

## 须知

- 在游戏过程中用按键打开菜单时，游戏不会暂停。
- 前置模组只检查名称和是否启用，不检查版本。
- 更改设置文件时，会在同一位置保留一份 `.bak` 备份。
- 模组的信息和图片从 LeviMC、GitHub 等网站下载，保存在 `mods/ModMenu/cache` 中。

## 面向模组作者

无需任何操作，模组就会出现在列表中。在 manifest 旁放置 `modmenu.json`，可以添加描述、链接和设置项的名称：

```json
{
  "description": { "en_US": "Shows a HUD.", "zh_CN": "显示 HUD。" },
  "update": { "lip": "github.com/example/ExampleMod" },
  "config": { "files": [{ "path": "config/config.json" }] }
}
```

另有用于以代码创建界面的 C API。两者都与 ModMenuBE 兼容。详见**[模组作者指南（英语）](docs/modding.md)**。

## 构建

需要 Visual Studio 2022 C++ Build Tools、Windows SDK 和 [xmake](https://xmake.io)（开发时使用 3.1.2）。

```powershell
xmake f -a x64 -m release -p windows -y
xmake -y
```

模组输出到 `dist/ModMenu`。`xmake build ModelTests` 构建测试，`tools/package.ps1` 在 `artifacts` 中生成发布文件。更改内容见 [CHANGELOG.md](CHANGELOG.md)。

## 致谢

- [Mod Menu](https://github.com/TerraformersMC/ModMenu)（TerraformersMC）：外观和操作的参照，图标也来自该模组。
- [ModMenuBE](https://github.com/AFAlimru/ModMenuBE)（AFAlimru）：更早的基岩版模组菜单。参考了其功能，`modmenu.json` 和 C API 与之保持兼容。
- [LeviLamina](https://github.com/LiteLDev/LeviLamina)、[PreLoader](https://github.com/LiteLDev/PreLoader)、[LeviLauncher](https://github.com/LiteLDev/LeviLauncher) 和 [lip](https://github.com/LiteLDev/lip)（LiteLDev）：模组的加载与安装，以及 LeviMC 目录。LeviLamina 的图标也归其所有。
- [Dear ImGui](https://github.com/ocornut/imgui)（Omar Cornut）、[MinHook](https://github.com/TsudaKageyu/minhook)（Tsuda Kageyu）、[JSON for Modern C++](https://github.com/nlohmann/json)（Niels Lohmann）。

## 许可证

[LGPL-3.0-only](LICENSE)，其所基于的 GPL-3.0 全文见 [COPYING](COPYING)。Copyright © 2026 Noyn。附带库和图标（MIT，© 2018-2020 Prospector）的许可证见 [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt)。本页图片不受 LGPL 覆盖。游戏和 Windows 的字体仅在本机读取，不包含在内。

这是非官方模组，与 TerraformersMC、Mojang、Microsoft 无关。
