<p align="left">
  <a href="README.md">English</a> &nbsp;·&nbsp; <a href="README.zh-CN.md">简体中文</a>
</p>

# ModMenu for LeviLamina

入れているMODの一覧を見て、設定を変えて、更新を確認する。それをMinecraft統合版のゲームの中でできるMODです。見た目と使い方は、Java版の [Mod Menu](https://github.com/TerraformersMC/ModMenu) に合わせています。

**Version 0.3.1** · **作者: Noyn** · **Minecraft 統合版 1.26.60.05 (Windows x64)** · **LeviLamina 26.60.x**

![MODの一覧](assets/previews/list.png)

## 入れ方

[lip](https://github.com/LiteLDev/lip) を使う場合:

```powershell
lip install github.com/liNoyn/ModMenu
```

手で入れる場合は、ゲームを終了してから、[Releases](https://github.com/liNoyn/ModMenu/releases) の `ModMenu-0.3.1-windows-x64.zip` に入っている `ModMenu` フォルダーを、使っているバージョンの `mods` フォルダーに置きます。

更新するときはファイルを置き換えてください。設定は `mods/ModMenu/config` にあり、ZIPには入っていません。

## 使い方

タイトル画面か一時停止画面の **Mods** を押します。

- **MODを探す**: 検索、並べ替え、絞り込みができます。情報の足りないMODは [LeviMCのカタログ](https://levimc.org/mods/) から補います。
- **設定を変える**: 設定ボタンを押すと、MOD専用の画面があればそれが開きます。なければ、設定ファイルから作った画面が開きます。
- **有効・無効を切り替える**: 次にゲームを起動したときに反映されます。それまでは取り消せます。
- **更新を確認する**: LeviMC、GitHub Releases、CurseForge、URLから調べます。新しい版があることを知らせるだけで、ダウンロードや導入はしません。

![設定の変更](assets/previews/settings.png)

| キー | |
| --- | --- |
| ↑ / ↓ | MODを選ぶ |
| Enter | 設定を開く |
| Ctrl+F | 検索 |
| Esc | 戻る |

表示は日本語、英語、簡体字中国語で、ゲームの言語に合わせて変わります。画面下の **メニュー設定** では、言語のほか、MODのキー、コマンド、フォルダーも表示するかどうかを選べます。

[LeviLamina C API](https://github.com/liNoyn/LeviLamina-C-API) を入れると、MODがそこで共有した設定とキーもModMenuに出ます。複数のMODで重なっているキーには印が付きます。LeviLamina C APIはなくてもかまいません。

## Modsボタンが出ないとき

ボタンは、確認済みのゲームのバージョンにだけ追加します。違うバージョンのMinecraftや、メニューを変えるほかのMODなどがあると、出ないことがあります。理由は **メニュー設定** に表示されます。

代わりにキーで開くには、ゲームを終了して `mods/ModMenu/config/menu.json` に `"fallbackKey": 120` を書き足します。これはF9です。`117`〜`121` がF6〜F10、`0` がオフです。このキーは、ボタンが出ないときだけ使えます。

ログは `mods/ModMenu/logs/latest.log` です。[Issue](https://github.com/liNoyn/ModMenu/issues) を書くときに添えてください。

## 知っておいてほしいこと

- 遊んでいる最中にキーで開いても、ゲームは一時停止しません。
- 前提MODは、名前と、有効かどうかだけを調べます。バージョンは調べません。
- 設定ファイルを変えると、元の内容が同じ場所に `.bak` として残ります。
- MODの情報と画像はLeviMCやGitHubなどから取得し、`mods/ModMenu/cache` に保存します。

## MODを作る人へ

何もしなくても一覧に出ます。manifestと同じ場所に `modmenu.json` を置くと、説明、リンク、設定の名前を付けられます。

```json
{
  "description": { "en_US": "Shows a HUD.", "ja_JP": "HUDを表示します。" },
  "update": { "lip": "github.com/example/ExampleMod" },
  "config": { "files": [{ "path": "config/config.json" }] }
}
```

画面をコードで作るためのC APIもあります。どちらもModMenuBEと互換です。詳しくは **[MOD作者向けガイド](docs/modding.ja.md)** を見てください。

## ビルド

Visual Studio 2022 C++ Build Tools、Windows SDK、[xmake](https://xmake.io)（開発は3.1.2）が必要です。

```powershell
xmake f -a x64 -m release -p windows -y
xmake -y
```

MODは `dist/ModMenu` にできます。`xmake build ModelTests` でテストをビルドし、`tools/package.ps1` で配布用のファイルを `artifacts` に作ります。変更点は [CHANGELOG.md](CHANGELOG.md) にあります。

## クレジット

- [Mod Menu](https://github.com/TerraformersMC/ModMenu)（TerraformersMC）: 見た目と使い方の手本。アイコンも同じものです。
- [ModMenuBE](https://github.com/AFAlimru/ModMenuBE)（AFAlimru）: 先に作られた統合版向けのMODメニュー。機能を参考にし、`modmenu.json` とC APIを互換にしています。
- [LeviLamina](https://github.com/LiteLDev/LeviLamina)、[PreLoader](https://github.com/LiteLDev/PreLoader)、[LeviLauncher](https://github.com/LiteLDev/LeviLauncher)、[lip](https://github.com/LiteLDev/lip)（LiteLDev）: MODの読み込みと導入、LeviMCのカタログ。LeviLaminaのアイコンもLiteLDevのものです。
- [Dear ImGui](https://github.com/ocornut/imgui)（Omar Cornut）、[MinHook](https://github.com/TsudaKageyu/minhook)（Tsuda Kageyu）、[JSON for Modern C++](https://github.com/nlohmann/json)（Niels Lohmann）。

## ライセンス

[LGPL-3.0-only](LICENSE) です。もとになるGPL-3.0の全文は [COPYING](COPYING) にあります。Copyright © 2026 Noyn。同梱ライブラリとアイコン（MIT、© 2018-2020 Prospector）のライセンスは [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt) にあります。このページの画像はLGPLの対象外です。ゲームとWindowsのフォントは、パソコンにあるものを読むだけで、同梱していません。

非公式のMODです。TerraformersMC、Mojang、Microsoftとは関係ありません。
