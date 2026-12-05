# ModMenu

[日本語](README.ja-JP.md) · [English](README.en-US.md) · [简体中文](README.md)

Minecraft Bedrock Edition（Windows GDK）向けのMOD管理メニュー。[LeviLauncher](https://github.com/LiteLDev/LeviLauncher) / LeviLamina環境で、ゲーム内からMODの情報やJSON設定を確認できます。

**Version 0.2.0** · **Author: Noyn** · **Windows x64** · **Minecraft 1.26.60.05**


## プレビュー

日本語表示のMOD一覧です。ModMenuとLeviLaminaのみを表示し、`tests/Preview.cpp`で透過PNGとして描画しています。

![ModMenuのMOD一覧（日本語）](assets/previews/mod-menu-ja-JP.png)

## 機能

- メイン画面・一時停止画面の **Mods** ボタンから開くMOD一覧。`native` と `preload-native` の両方を表示します。
- 検索、名前順・更新あり優先の並び替え、ライブラリ・無効・未ロードの絞り込み、状態ラベル。
- アイコン、バージョン、作者、説明、リンク、ライセンス、ロード状態、フォルダー、README（見出し・リスト・表・コード・リンクをMarkdownとして表示）。
- MODの有効・無効を切り替え。`manifest.json` / `manifest.json.close` の名前を変更し、**ゲームの再起動後に反映**します。再起動待ち一覧から取り消せます。
- `modmenu.json` のセクション・表示名・スライダー・選択肢に沿ったJSON設定編集と、設定ファイルの汎用エディター。設定ボタン・Enter・ダブルクリックで開きます。
- MOD側はC APIで設定画面を登録することも、設定ボタンから自前のメニューを開かせる（ホットキーまたはAPIのコールバック）こともできます。
- コマンドボタンでチャットコマンドを入力。LeviLaminaに登録されたコマンドは自動で拾います。
- LeviMC（lip）・GitHub Releases・CurseForge・JSONのURLから、個別・一括で更新を確認。同じマイナー版の範囲に限定することもできます。自動ダウンロード・自動導入はしません。
- [LeviMCのMODカタログ](https://levimc.org/mods/)から、不足しているアイコン・説明・作者・ライセンス・リンク・READMEを補完。SVG・WebPの画像も表示でき、LeviLaminaは公式の葉のロゴを背景付きで表示します。
- テキスト欄で日本語などのIME入力に対応。フォントにない文字は表示時に追加します。
- 前提MODの未導入・無効状態を表示。`logs` フォルダーがあるMODは、詳細から開けます。
- 上下キーで選択、**Enter** で設定、**Ctrl+F** で検索、**Esc** で戻る。

通常の開閉キーはありません。Modsボタンの追加を確認できない場合だけ使える代替キーを用意しており、**初期状態はオフ**です。

## 表示言語

「メニュー設定」の「言語」から **ゲームに合わせる / 日本語 / English / 简体中文** を選べます。変更はその場で反映し、`config/menu.json` の `language` に `auto` / `ja_JP` / `en_US` / `zh_CN` として保存します。初期状態は `auto`。対応版ではゲームの言語選択を監視し、取得できるまではWindowsの表示言語を使用します。起動直後にゲーム言語を取得できない場合は、ゲーム設定で言語を選択し直すと追従します。未対応言語はEnglishで表示します。MOD作者が提供する説明・READMEは自動翻訳しません。

## 導入

lipの場合は `lip install github.com/liNoyn/ModMenu`。手動の場合は、ゲームを終了し、Release ZIPの `ModMenu` フォルダーを対象バージョンの `mods/` に置きます。

```text
<ゲームフォルダー>/mods/ModMenu/
├── ModMenu.dll
├── manifest.json
├── ModMenuApi.h
├── adapters/
│   └── LeviLamina.json
├── assets/
│   └── icon.png
└── THIRD_PARTY_NOTICES.txt
```

ModMenu自身のアイコンは`assets/icon.png`です。ソースに含まれており、他の人がビルドしても同じ画像を同梱します。

対象は **Minecraft Bedrock 1.26.60.05 / Windows x64** です。PreLoaderのシンボル解決・フック機能が必要です。起動後、メイン画面または一時停止画面のModsボタンから開いてください。

メニュー自身の設定は画面下の「メニュー設定」で変更できます。保存先は `mods/ModMenu/config/menu.json`、ログは `mods/ModMenu/logs/latest.log`。編集したMODの設定を保存すると、元ファイルの `.bak` を作成します。

旧BEModMenuから移行する場合は、ゲーム終了中に旧フォルダーをバックアップし、旧 `BEModMenu/config` を新しい `ModMenu/config` へコピーしてください。旧フォルダーは `mods` の外へ移し、旧版と新版を同時にロードしないようにします。

## 自分のMODをModMenuへ対応させる

以下はすべて任意です。何もしなくても一覧には表示され、不足する情報はLeviMCから補います。各フィールドは `manifest.json` の `modmenu` か、同じフォルダーの `modmenu.json` に書きます（ModMenuBEと同じキーなので、1つのファイルで両方に対応できます）。

| MOD側の用意 | 設定ボタンの動作 |
| --- | --- |
| C APIで登録した画面 | ModMenu内でその画面を開く |
| C APIの `setExternalScreen` | ModMenuを閉じて登録した関数を呼ぶ |
| `open.hotkey` | ModMenuを閉じてMODのメニューキーを押す |
| `config.files` | 指定したJSONファイルを編集 |
| なし | `config/` 配下と、MOD直下の `config.json` / `settings.json` を探索 |
| `"config": false` | 表示しない |

### 1. MOD情報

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
  "commands": ["example reload", { "command": "example info", "label": { "ja_JP": "情報を表示" } }]
}
```

| フィールド | 内容 |
| --- | --- |
| `displayName` / `description` | 表示名と説明。文字列または言語別オブジェクト（`ja_JP`・`en_US`・`zh_CN` など） |
| `icon` | MODフォルダー内の画像。未指定なら `icon.png`・`assets/icon.png`・`pack_icon.png`・`logo.png`、次にLeviMCのアイコン、最後に作者のGitHubアバター |
| `authors` / `contributors` / `license` / `links` | 作者・ライセンス・リンク（`source`・`issues`・`website`・`documentation` など） |
| `badges` | `library`（ライブラリ表示時のみ表示）、`deprecated`（非推奨）、`client` |
| `parent` | 親MODの下に表示 |
| `lip` | lip / LeviMC のID。カタログ情報と更新確認に使います |
| `update` | `false`（確認しない）、URL文字列、または `lip`・`github`（`owner/repo`）・`curseforge`（プロジェクトID）・`url` のいずれかを持つオブジェクト。`sameMinor: true` で同じ major.minor の版だけを対象にします |
| `open.hotkey` | MODのメニューキー。`"Alt+M"`・`"Ctrl+Shift+F5"`・`"MouseSide1"` などの文字列か、設定から読む `{ "file", "key", "default" }`。設定値が `null` なら未設定扱い |
| `commands` | チャットコマンドのボタン（先頭の `/` は不要）。チャット欄に入力して送信します。ワールド内で使えます |
| `config` | `false`、ファイルの配列、または `{ "files": [...] }`（下記） |

`update` がない場合はLeviMC、次に `links.source` のGitHub Releasesを確認します。URLは `{ "version": "1.2.0", "url": "https://..." }`（`versions` 配列も可）を返してください。CurseForgeには `config/menu.json` の `curseforgeApiKey` か環境変数 `CURSEFORGE_API_KEY` のAPIキーが必要です。

### 2. 設定ファイル

```json
{
  "config": {
    "files": [{
      "path": "config/options.json",
      "title": { "ja_JP": "オプション" },
      "hidden": ["version"],
      "listedOnly": false,
      "restartRequired": false,
      "sections": [{
        "title": { "ja_JP": "HUD", "en_US": "HUD" },
        "options": [
          { "key": "hud.enabled", "label": { "ja_JP": "HUDを表示", "en_US": "Show HUD" } },
          { "key": "hud.opacity", "label": "不透明度", "min": 0, "max": 100, "step": 5, "format": "%d%%" },
          { "key": "language", "choices": [{ "value": "ja_JP", "label": "日本語" }, { "value": "en_US", "label": "English" }] }
        ]
      }]
    }]
  }
}
```

- `path` はMODフォルダーからの相対パスで、外のファイルは編集できません。`key` は `hud.enabled` 形式かJSON Pointer（`/hud/enabled`）。
- セクションは記述順に表示します。記述していないキーは「その他」にまとめます（`listedOnly: true` なら出しません）。`hidden` のキーは常に非表示。
- 真偽値はオン/オフ、数値は `min` / `max` があればスライダー（`step`、printf形式の `format`）、文字列は入力欄、`choices` はクリックで切り替え（右クリックで戻る）。`readOnly: true` で編集不可。
- `restartRequired: false` なら保存後の再起動案内を出しません。保存前に `.bak` を作成します。

### 3. 他のMOD向けのアダプター

`mods/ModMenu/adapters/<manifestのname>.json`（上と同じキー）を読み込みます。MOD自身の `modmenu.json` があればそちらを優先します。LeviLaminaの `config/Config.json` 用のアダプターを同梱しています。

### 4. C API

コードで設定画面を作る場合は、実行時にModMenuを探します。リンクは不要で、ModMenuがなくてもMODは動きます。[`include/ModMenuApi.h`](include/ModMenuApi.h)（リリースZIPにも同梱）をコピーしてください。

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
    api->addCategory("ExampleMod", "general", "全般");
    api->addBool("ExampleMod", "enabled", "有効", NULL, getEnabled, setEnabled, NULL);
    api->setOnSave("ExampleMod", save, NULL);
    api->addCommand("ExampleMod", "example reload", "再読み込み", NULL);
}
```

`mod` にはmanifestの `name` を渡します。関数表はModMenuBEのAPI v2と同じ並びなので、モジュール名を変えるだけで両方に対応できます。コールバックはメニュー表示中に描画スレッドで呼ばれます。コールバックが例外を起こした場合はゲームを落とさず、その画面を止めます。`setMetadata` は上記のJSONキーを受け取り、`openMenu` / `closeMenu` / `isMenuOpen` でメニューを操作できます。

### 5. LeviMCへの掲載

ModMenuはlipやLeviLauncherと同じ [levimc.org/mods](https://levimc.org/mods/) を参照します。`lip.toml`（ロゴ・説明・README）を付けて掲載すれば、上記のファイルがなくても情報を表示できます。

## Modsボタンが追加されない場合

対応版以外、変更済みメニュー定義、必要なPreLoader機能がない場合は、ボタンの追加を見送ります。メニュー設定に追加状況と、判明した失敗理由を表示します。

代替キーはメニュー設定で **オフ / F6〜F10** から選べます。メニューへ一度も入れない場合は、ゲーム終了中に `config/menu.json` へ `"fallbackKey": 120` を追加するとF9を選択できます。既存項目を残し、有効なJSONとして保存してください。`0` はオフ、`117`〜`121` がF6〜F10です。

代替キーはメイン・一時停止のどちらかのボタンの追加を確認できない間だけ有効です。未対応ゲーム版でのゲーム内部連携まで保証するものではありません。

## ビルド

Visual Studio 2022 C++ Build Tools、Windows SDK、[xmake](https://xmake.io)を用意し、ソースのルートで実行します。開発時はxmake 3.1.2を使用しています。

```powershell
xmake f -a x64 -m release -p windows -y
xmake -y
```

出力は `dist/ModMenu/`。モデルテストと配布ZIP作成は次のとおりです。

```powershell
xmake build ModelTests
.\build\windows\x64\release\ModelTests.exe
powershell -File tools/package.ps1 -SkipBuild
```

`tools/package.py`（上のスクリプトから実行）が、配布ZIP・`lip.toml` 用の `mcmod` ZIP・ソースZIP・SHA-256チェックサムを `artifacts/` へ出力します。GitHub Actionsはpushごとにビルド・テスト・ZIP作成を行い、`v*` タグのpushでは `CHANGELOG.md` の内容でGitHub Releaseを公開します。

## 対応範囲・制限

- ゲーム内のボタン接続は **実行ファイル1.26.60.5と確認済みのメニュー定義** に限定しています。
- 画面はDirectXオーバーレイです。一時停止から開いた場合は背面の一時停止を維持します。通常プレイ中に代替キーで開く場合、ゲーム自体を一時停止する機能はありません。
- 前提MODは名前と有効状態を確認し、バージョン制約は検証しません。
- 再起動待ち一覧は、このプロセスから行った有効・無効操作を追跡します。manifestに外部編集がある場合は上書きして取り消しません。
- カタログ・画像・README取得ではLeviMCやGitHub等へ接続し、取得物を `cache/` へ保存します。
- コマンドボタンとMODのメニューキーは、メニューを閉じた後に実際のキー入力を送ります。コマンドボタンはチャットキーが初期設定（T）であることを前提にしています。
- コマンドはLeviLaminaのコマンド登録から検出します。それ以外の方法で登録されたコマンドは、MOD側が記述した場合だけ表示します。
- すべてのMOD・リソースパック・マルチプレイ環境の組み合わせを検証したものではありません。



## ライセンス

ソースコードは[MIT](LICENSE)、Copyright © 2026 Noyn。同梱ライブラリのライセンスは[THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt)にまとめています。同梱アイコンとプレビュー画像はソースコードのMITライセンスには含まれません。画像の権利はその権利者に帰属します。システムフォント・ゲームフォントや、外部から取得した他MODの画像・READMEは再配布しません。
