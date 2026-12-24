# PSP TV Fullscreen

[English](README.md) | [日本語](README_JA.md)

![PSP TV Fullscreen — OFF vs ON](PSP-TV-Fullscreen-Social-Preview-1280x640.jpg)

**PSPのゲームをテレビの全画面で。**

PSPの外部映像出力に生じる大きな黒枠を取り除くCFW用プラグインです。

[ダウンロード](../../releases) | [不具合報告](../../issues)

## 主な特徴

- テレビ出力の全画面化
- 04gの純正ハードウェアスケーラーに対応
- 4種類の映像フィルター
- 480i / 480p対応
- 任意で有効化できる診断ログ

## 対応機種

**v2.0.0-rc1 — 実験的リリース**

| 機種 | 全画面化 |
|---|---|
| PSP-1000 (01g) | TV出力なし |
| PSP-2000 (02g) | 未対応 |
| PSP-3000 (03g) | 実験対応 |
| PSP-3000 (04g) | 旧版で実機確認済み |
| PSP Go (05g) | 診断のみ |
| PSP-3000 (07g) | 診断のみ |
| PSP-3000 (09g) | 診断のみ |
| PSP Street (11g) | TV出力なし |

動作環境：**FW 6.60 / 6.61 + 互換CFW**

RC1はホストテストとPSP向けビルドに成功しています。
RC1自体の実機検証は未完了です。
03gの4:3出力は実験的な対応です。

## インストール

1. 旧版の全画面化プラグインを無効化。
2. PRXとCFGを `ms0:/SEPLUGINS/` にコピー。
3. GAME用プラグインとして有効化。

### ARK PLUGINS.TXT

    game, ms0:/SEPLUGINS/PSPTVFullscreen.prx, on

XMBでテレビ出力を有効にしてからゲームを起動してください。

## 映像フィルター

`PSPTVFullscreen.cfg` で変更できます。

| 値 | フィルター | 特徴 |
|---|---|---|
| 0 | Auto | 自動選択・推奨 |
| 1 | Horizontal Sharp | 横方向を鮮明に |
| 2 | Nearest Neighbor | 補間なし |
| 3 | GE Bilinear | 滑らかな拡大 |

Autoは04gで純正スケーラー、03gでGEバイリニアを使用します。

Horizontal Sharpは処理負荷が高くなります。
設定変更後はゲームを再起動してください。
CFGがない場合や設定が不正な場合はAutoになります。

## 診断・不具合報告

<details>
<summary>03g / 04gの診断方法</summary>

CFGで `log=1` に変更し、ゲームを再起動してください。

- GE：`ms0:/PSPTVFullscreen_LOG/`
- 純正：`ms0:/PSPTVFullscreen_LOG_native.csv`
- 読み取り専用診断マーカー：`ms0:/PSPTVFullscreen_TRACE_ONLY.txt`

通常時のログ出力は無効です。

まず16:9、filter=0で検証してください。
画面端の欠落、ロード、ムービー、HOMEからの復帰を確認してください。

表示異常やフリーズが発生した場合は検証を中止してください。
通常使用時は診断マーカーを削除してください。

</details>

<details>
<summary>未対応機種の診断方法</summary>

FW 6.60/6.61でAPI限定の診断機能を利用できます。

1. `ms0:/` または `ef0:/` に空の `PSPTVFullscreen_DIAG.txt` を作成。
2. GAMEまたはVSHでプラグインを有効化して再起動。
3. 180秒以内に映像出力モードを切り替える。
4. `PSPTVFullscreen_DIAG/` 内のセッションフォルダを報告。

終了後はマーカーを削除してください。
両方にマーカーがある場合はms0を優先します。

未対応機種では全画面化、MMIOアクセス、GEフック、EDRAM変更を行いません。

診断機能自体の実機検証は未完了です。

</details>

## 開発情報

- [ビルド方法](BUILD.md)
- [変更履歴](CHANGELOG.md)
- [開発・検証履歴](docs/history/)
- [ホストテスト結果](HOST_TEST_RESULTS.txt)

## Credits

開発：**mayuta212**

GE描画リストは **lain0neo氏のPSPTVFull03g** を基に作成しています。

実機検証・診断ログの提供に協力してくださった皆様に感謝します。
