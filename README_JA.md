PSPTVFullscreen v2.0.0-rc1 Universal 検証版

[English](README.md) | [日本語](README_JA.md)


![PSP TV Fullscreen — OFF vs ON](PSP-TV-Fullscreen-Social-Preview-1280x640.jpg)

開発: mayuta212 / GE描画リスト: lain0neo の PSPTVFull03g を基に作成。

## 対応状況（RC1）

| 機種 | 全画面化 | API限定診断 |
|---|---|---|
| 01g PSP-1000 | TV出力なし | 実装済み・未検証 |
| 02g PSP-2000 | 未対応 | 実装済み・未検証 |
| 03g PSP-3000 | GE実験対応 | 対応機種用ログ |
| 04g PSP-3000 | 純正/GE・旧版実機確認済み | 対応機種用ログ |
| 05g PSP Go | 未対応 | 実装済み・未検証 |
| 07g PSP-3000 | 未対応 | 実装済み・未検証 |
| 09g PSP-3000 | 未対応 | 実装済み・未検証 |
| 11g PSP Street | TV出力なし | 実装済み・未検証 |

FW 6.60/6.61、互換CFWが必要。全画面化はGAMEのみ、VSHは診断のみ。
480i/480p、16:9/4:3を実装。03gの4:3は未検証の仮説です。
RC1自体の実機検証は未実施。未対応機種の診断は任意で有効化します。
01g/11gにはTV出力がないため、TV出力の検証対象外です。

PSP-3000 03g / 04g、FW 6.60 / 6.61、PSPゲーム用。
03gは実機未検証。04gのFIX8 GE復帰は実機確認済みですが、FIX9自体は未検証です。
旧版を無効化し、PRXとCFGを ms0:/SEPLUGINS/ に配置してください。
ARK PLUGINS.TXT:
game, ms0:/SEPLUGINS/PSPTVFullscreen.prx, on
XMBでTV出力を有効にしてからゲームを起動してください。
0 Auto（推奨）: 03g GEバイリニア / 04g 純正スケーラー
1 GE横シャープ: 高品質だが処理負荷が高い
2 GEニアレスト: 補間なし
3 GEバイリニア: 04gでは純正スケーラー（0）を推奨
設定変更後はゲームを再起動してください。CFGなし・不正値はAuto。
まず16:9、filter=0で480i/480p、左右の欠落、ロード、ムービー、HOME復帰を確認してください。
03gの4:3は実験的です。表示異常やフリーズ時は検証を中止してください。
GEログ: ms0:/PSPTVFullscreen_LOG/ 以下すべて。
04g Auto: ms0:/PSPTVFullscreen_LOG_native.csv
診断専用マーカー: ms0:/PSPTVFullscreen_TRACE_ONLY.txt（通常検証時は削除）。

## 診断ログ

ゲーム中の診断ログは標準で無効（log=0）。CFGでlog=1に変更してゲームを再起動すると上記ログを取得できます。診断専用マーカーと明示的なVSH診断モードは従来通りです。CFGなし・不正時はゲームログ無効。FIX10は実機未検証。

## 未対応機種の診断

未対応モデル（05g/09g等）の読み取り専用診断。FW 6.60/6.61のみ。
ストレージのルートに空の PSPTVFullscreen_DIAG.txt を作成し、PRXをゲームまたはVSHで有効化して再起動。PSP Goは ef0:/ も使用可能。両方にマーカーがあればms0を優先。
最大180秒、250ms間隔、最大720サンプル。PSPTVFullscreen_DIAG/ 内のセッションフォルダを報告してください。終了後はマーカーを削除してください。
未対応モデルの拡大機能は無効。MMIOアクセス、GEフック、EDRAM変更、映像設定変更なし。対応機種の診断方法は上記の通り。実機未検証。
