# 自分のMODをModMenuへ対応させる

<p align="left">
  <a href="modding.md">English</a>
</p>

以下はすべて任意です。何もしなくても一覧には表示され、不足する情報はLeviMCから補います。各フィールドは `manifest.json` の `modmenu` か、同じフォルダーの `modmenu.json` に書きます（ModMenuBEと同じキーなので、1つのファイルで両方に対応できます）。

| MOD側の用意 | 設定ボタンの動作 |
| --- | --- |
| C APIで登録した画面 | ModMenu内でその画面を開く |
| C APIの `setExternalScreen` | ModMenuを閉じて登録した関数を呼ぶ |
| `open.hotkey` | ModMenuを閉じてMODのメニューキーを押す |
| [LeviLamina C API](https://github.com/liNoyn/LeviLamina-C-API) で共有した設定（`addSetting`） | そこから作った画面を開く。MODのキーと重なりを示すタブも付く |
| `config.files` | 指定したJSONファイルを編集 |
| なし | `config/` 配下と、MOD直下の `config.json` / `settings.json` を探索 |
| `"config": false` | 表示しない |

## 1. MOD情報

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
| `commands` | チャットコマンドのボタン（先頭の `/` は不要）。チャット欄に入力して送信します。ワールド内で使えます。メニュー設定の「詳細にキーやコマンドも出す」がオンのときに表示 |
| `config` | `false`、ファイルの配列、または `{ "files": [...] }`（下記） |

`update` がない場合はLeviMC、次に `links.source` のGitHub Releasesを確認します。URLは `{ "version": "1.2.0", "url": "https://..." }`（`versions` 配列も可）を返してください。CurseForgeには `config/menu.json` の `curseforgeApiKey` か環境変数 `CURSEFORGE_API_KEY` のAPIキーが必要です。

## 2. 設定ファイル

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

## 3. 他のMOD向けのアダプター

`mods/ModMenu/adapters/<manifestのname>.json`（上と同じキー）を読み込みます。MOD自身の `modmenu.json` があればそちらを優先します。LeviLaminaの `config/Config.json` 用のアダプターを同梱しています。

## 4. C API

コードで設定画面を作る場合は、実行時にModMenuを探します。リンクは不要で、ModMenuがなくてもMODは動きます。[`include/ModMenuApi.h`](../include/ModMenuApi.h)（リリースZIPにも同梱）をコピーしてください。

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

## 5. LeviMCへの掲載

ModMenuはlipやLeviLauncherと同じ [levimc.org/mods](https://levimc.org/mods/) を参照します。`lip.toml`（ロゴ・説明・README）を付けて掲載すれば、上記のファイルがなくても情報を表示できます。
