# PSP TV Fullscreen

[English](README.md) | [日本語](README_JA.md)

![PSP TV Fullscreen — OFF vs ON](PSP-TV-Fullscreen-Social-Preview-1280x640.jpg)

**PSPのゲームをテレビの全画面で。**

PSPの外部映像出力に生じる大きな黒枠を取り除くCFW用プラグインです。

[ダウンロード](../../releases) | [不具合報告](../../issues)

## v2.0.0

まずは `filter=0`（自動）をお試しください。

## 導入

1. 以前の設定をバックアップし、旧版や他の画面拡大プラグインを無効にします。
   テスト用の EXP21_FIX11_TRACE_ONLY.txt と PSPTVFullscreen_LOCAL_REPLAY.txt がルートにあれば退避します。
2. PSPTVFullscreen.prx と PSPTVFullscreen.cfg をメモリースティックの SEPLUGINS にコピーします。
3. GAME のみ有効にします。ARK の登録例（同じ項目があれば置き換えてください）

   `game, ms0:/SEPLUGINS/PSPTVFullscreen.prx, on`

4. テレビに出力してゲームを起動します。設定変更後はゲームを再起動してください。

- `filter=0` — 自動。対応時は純正スケーラーを優先、それ以外はGEバイリニアを試行
- `filter=1` — GE 横シャープ。高品質ですが負荷が高めです
- `filter=2` — GE ニアレスト。補間なしで輪郭がくっきりします
- `filter=3` — GE バイリニア。純正スケーラー対応機でもGEを使用します

## 対応状況

- 03g・04gでは専用GE経路を利用できます。04gは自動を推奨します。
- 09gは自動を推奨します。前身のFIX27で480iの成功報告が2件ありました。
- 09gのfilter=3ではちらつきと拡大失敗の報告があります。480pは未確認です。
- 05gは未対応。その他の未検証機種での汎用GEは実験的です。
- 04gのGEでは、ゲーム本編が拡大できてもタイトル画面が原寸のままになる場合があります。
- ゲームや場面によって復帰に時間がかかることがあります。異常時は使用を中止してください。

## ログ

- `log=0` — 既定。診断ファイルを書き出しません。既存のファイルは残ります。
- `log=1` — 診断用。ゲーム終了後、次の起動前に ms0:/（代替 ef0:/）直下を確認します。

- `PSPTVFullscreen_v2.0.0_ram0.txt`
- `PSPTVFullscreen_v2.0.0_ram1.txt`

交互に上書きされます。生成された分だけを保存してください。短時間の起動では両方揃わない場合があります。
ログには機種やメモリアドレスが含まれます。共有前に内容をご確認ください。
機種・FW・出力・ケーブル・filter・実際の表示と復帰状況を添えてください。
https://github.com/mayuta212/PSP-TV-Fullscreen/issues

## Credits

謝辞　GEリストの基礎を提供した lain0neo、09gを調査した r57zone、
実機検証に協力した krtonio とテスターの皆さんに感謝します。

[Build](BUILD.md) · [Validation](VALIDATION.md) · [Release notes](RELEASE_v2.0.0.md)
