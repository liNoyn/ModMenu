<p align="left">
  <a href="README.md">English</a> &nbsp;·&nbsp; <a href="README.zh-CN.md">简体中文</a>
</p>

# ModMenu for LeviLamina

**Version 0.2.0** · **Author: Noyn** · **Windows x64** · **Minecraft 1.26.60.05**

Minecraft Bedrock Edition（Windows GDK）向けのゲーム内MOD管理メニューです。[LeviLauncher](https://github.com/LiteLDev/LeviLauncher) / LeviLamina環境で、MODの一覧・情報・設定・更新をゲーム内から確認できます。

## 目次

1. [インストール](#インストール)
2. [機能](#機能)
3. [使い方](#使い方)
4. [MOD作者向け](#mod作者向け)
5. [ビルド](#ビルド)
6. [対応範囲・制限](#対応範囲制限)
7. [謝辞](#謝辞)
8. [ライセンス](#ライセンス)

## インストール

lipを使う場合:

```powershell
lip install github.com/liNoyn/ModMenu
```

手動の場合は、ゲームを終了し、[Releases](https://github.com/liNoyn/ModMenu/releases) のZIPに入っている `ModMenu` フォルダーを、対象バージョンの `mods/` に置きます。

- 対象は **Minecraft Bedrock 1.26.60.05 / Windows x64** です。
- PreLoaderのシンボル解決・フック機能が必要です。

旧BEModMenuから移行する場合は、ゲーム終了中に旧 `BEModMenu/config` を `ModMenu/config` へコピーし、旧フォルダーを `mods` の外へ移してください。

## 機能

**一覧と詳細**
- メイン画面・一時停止画面の **Mods** ボタンから開きます。`native` と `preload-native` のMODを表示します。
- 検索、並び替え（名前順・更新あり優先）、絞り込み（ライブラリ・無効・未ロード）。
- アイコン・作者・説明・リンク・ライセンス・ロード状態・前提MODの状態、Markdownで表示するREADME。
- 不足している情報は[LeviMCのMODカタログ](https://levimc.org/mods/)から補います。SVG・WebPの画像にも対応しています。

**操作**
- 有効・無効の切り替え（**ゲームの再起動後に反映**、再起動待ち一覧から取り消し可能）。
- JSON設定の編集。MOD側の `modmenu.json` があればセクション・スライダー・選択肢つきで表示し、なければ汎用エディターで開きます。
- MOD独自の設定画面（C API）や、MOD自前のメニュー（ホットキー）を設定ボタンから開けます。
- コマンドボタンでチャットコマンドを入力します。LeviLaminaに登録されたコマンドは自動で拾います。

**更新確認**
- LeviMC（lip）・GitHub Releases・CurseForge・JSONのURLから、個別・一括で確認します。自動ダウンロード・自動導入はしません。

**その他**
- 日本語 / English / 简体中文 の表示切り替え、テキスト欄でのIME入力。
- 上下キーで選択、**Enter** で設定、**Ctrl+F** で検索、**Esc** で戻る。

## 使い方

起動後、メイン画面または一時停止画面の **Mods** ボタンから開きます。通常の開閉キーはありません。

| 項目 | 場所 |
| --- | --- |
| メニューの設定 | 画面下の「メニュー設定」。保存先は `mods/ModMenu/config/menu.json` |
| ログ | `mods/ModMenu/logs/latest.log` |
| 取得したカタログ・画像 | `mods/ModMenu/cache/` |
| 編集したMOD設定のバックアップ | 元ファイルと同じ場所の `.bak` |

### 表示言語

「メニュー設定」→「言語」で **ゲームに合わせる / 日本語 / English / 简体中文** を切り替えます（`menu.json` の `language`: `auto` / `ja_JP` / `en_US` / `zh_CN`）。`auto` はゲームの言語選択に追従し、取得できるまではWindowsの表示言語を使います。未対応の言語はEnglishで表示します。MODの説明・READMEは翻訳しません。

### Modsボタンが追加されない場合

対応版以外のゲーム、変更されたメニュー定義、PreLoader機能の不足がある場合は、ボタンを追加しません。状況と理由は「メニュー設定」に表示します。

そのときだけ使える代替キーを **オフ / F6〜F10** から選べます（初期状態はオフ）。メニューに一度も入れない場合は、ゲーム終了中に `config/menu.json` へ `"fallbackKey": 120` を追加するとF9になります（`0` はオフ、`117`〜`121` がF6〜F10）。

## MOD作者向け

何もしなくても一覧には表示されます。表示や設定画面を整えたい場合は、`modmenu.json`、アダプター、C APIが使えます。キーはModMenuBEと同じなので、1つのファイルで両方のメニューに対応できます。

```json
{
  "description": { "ja_JP": "HUDを表示します。", "en_US": "Shows a HUD." },
  "update": { "lip": "github.com/example/ExampleMod" },
  "commands": ["example reload"],
  "config": { "files": [{ "path": "config/config.json", "listedOnly": false }] }
}
```

詳しくは **[MOD作者向けガイド](https://github.com/liNoyn/ModMenu/blob/main/docs/modding.ja.md)** を参照してください。

## ビルド

Visual Studio 2022 C++ Build Tools、Windows SDK、[xmake](https://xmake.io)（開発時は3.1.2）を用意し、ソースのルートで実行します。

```powershell
xmake f -a x64 -m release -p windows -y
xmake -y
xmake build ModelTests
.\build\windows\x64\release\ModelTests.exe
powershell -File tools/package.ps1 -SkipBuild
```

実行ファイル一式は `dist/ModMenu/`、配布ZIP・lip用ZIP・ソースZIP・SHA-256チェックサムは `artifacts/` に出力します。GitHub Actionsはpushごとにビルドとテストを行い、`v*` タグのpushでは [CHANGELOG.md](CHANGELOG.md) の内容でReleaseを公開します。

## 対応範囲・制限

- ボタンの追加は **実行ファイル1.26.60.5と確認済みのメニュー定義** に限定しています。
- 画面はDirectXオーバーレイです。通常プレイ中に代替キーで開いても、ゲーム自体は一時停止しません。
- 前提MODは名前と有効状態だけを確認し、バージョン制約は検証しません。
- 再起動待ち一覧は、このプロセスで行った操作だけを追跡します。外部で編集されたmanifestは上書きしません。
- コマンドボタンとMODのメニューキーは、メニューを閉じた後に実際のキー入力を送ります。コマンドボタンはチャットキーが初期設定（T）である前提です。
- LeviMC・GitHubなどへ接続して情報を取得します。
- すべてのMOD・リソースパック・マルチプレイ環境の組み合わせを検証したものではありません。

## 謝辞

- [Mod Menu](https://github.com/TerraformersMC/ModMenu)（TerraformersMC）— Java版のMOD一覧画面。この画面の雰囲気と使い勝手の手本にしています。
- [ModMenuBE](https://github.com/AFAlimru/ModMenuBE)（AFAlimru）— Bedrock向けの先行実装。機能の参考にし、`modmenu.json` の形式とC API v2の関数表を互換にしています。
- [LeviLamina](https://github.com/LiteLDev/LeviLamina)・[PreLoader](https://github.com/LiteLDev/PreLoader)・[LeviLauncher](https://github.com/LiteLDev/LeviLauncher)・[lip](https://github.com/LiteLDev/lip)（LiteLDev）— MODの読み込み・導入の基盤と、[LeviMC](https://levimc.org/mods/) のMODカタログ。LeviLaminaのアイコンもLiteLDevのものです。
- [Dear ImGui](https://github.com/ocornut/imgui)（Omar Cornut）、[MinHook](https://github.com/TsudaKageyu/minhook)（Tsuda Kageyu）、[JSON for Modern C++](https://github.com/nlohmann/json)（Niels Lohmann）— 画面描画・フック・JSON処理に使っているライブラリ。
- 情報を公開しているすべてのMOD作者の皆さん。

## ライセンス

ソースコードは[LGPL-3.0-only](LICENSE)（GPL-3.0の全文は[COPYING](COPYING)）、Copyright © 2026 Noyn。同梱ライブラリのライセンスは[THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt)にまとめています。同梱アイコンはLGPL-3.0ライセンスの対象外で、権利は権利者に帰属します。システムフォント・ゲームフォントや、外部から取得した他MODの画像・READMEは再配布しません。
