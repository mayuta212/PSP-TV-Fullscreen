# Changelog

## v2.0.0

- Add experimental 09g native scaling and verify scaled 480i geometry after selection.
- Keep dedicated 03g/04g GE paths and add generic fallback and recovery.
- Provide optional rotating logs, disabled by default. See [release notes](RELEASE_v2.0.0.md).

## v2.0.0-rc1
Naming and documentation cleanup from EXP21_FIX12. No rendering changes.

## FIX2_HISTORY_JA

EXP21_FIX3 / GE復帰監視の実験版（ソースのみ）

GEの初期化・表示復帰を繰り返す外側の監視ループを追加。
安全な解放を確認するまでは新規初期化しない。未完了GEは保持する。
再試行間隔は250msから4秒まで。16 VCountの安定判定を再実施。
通常描画ループ、GEリスト生成、フィルター選択は変更していない。
04g Auto純正経路と03g起動直後のプリセット条件は従来どおり。
ログの失敗はGE経路の開始を妨げない。ログ容量上限は従来どおり。

ホストテスト: 243 PASS行、終了コード0。
初期割当失敗からの復帰と122秒以降の初回拡大を追加検証。
旧テストの単発初期化前提を変更。実機のGE動作は未検証。
PSPビルド: PSPSDKが環境に存在せず未実施。PRXは同梱しない。
PSPDEV/PSPSDK環境で sh build_psp.sh を実行すること。
既存READMEのFIX1由来の仕様説明より本ファイルを優先すること。


## FIX3_CHANGES_JA

EXP21 FIX3 / recovery experiment
- ready(): 2秒で打ち切り、所有権解放を経て外側の監視から再プローブ。古いTV基準を永久に待たない。
- drain_native(): 500msで監視へ戻る。未完了GEリストのメモリは保持する。
- external_wait(): 所有権不明の間は安全監視を継続。修復失敗後、新しい有効な提出と500msの間隔があれば再修復を許可。既存の安全条件は維持。
- worker(): VCountの飛びだけで安定サンプル数をリセットしない。観測された異なるVCountの16サンプルと既存の適格条件は必要。
- CLEANUP_WAIT: 解放待ちの状態を2秒間隔で記録。
- 正常ストリームの描画コードは変更なし。既存5/10/20秒のGE失敗バックオフは今回維持（短縮すると既存回復テストの期待と不一致）。
- Makefile: 最新PSPSDKのlibpspkernel.aを利用する構成に変更。ARK systemctrlライブラリは必要。
- CFG/PRX/ログ名はFIX3。ニアレストはCFG filter=2。
- ホスト試験通過。PSPクロスビルドと実機検証は未実施。安全な解放条件が永久に成立しない場合は復帰を保証しない。HOME連打の全組合せの証明ではない。


## FIX4_CHANGES_JA

EXP21 FIX4 / 04g GE format transition
- 04gのRGB565出力への形式遷移を、入力形式3だけでなく0〜3から許可する。
- 入力側のLCDC/DMA形式一致、出力側の形式1、所有権、アドレス、ストライド、画面形状、タイミングを検証する。
- 03gの従来条件、FIX3復帰機構、GE描画経路は変更しない。
- CFG初期値は今回の実機検証用にfilter=2。03gの新規対応は行わない。
- ホストテストに4形式の所有権判定と不正DMA/stride/timing拒否を追加。
- 実機未検証。PSPクロスコンパイラなしのためソース配布。


## FIX5_CHANGES_JA

FIX5: FIX4ベース。GE enqueue が負値を返した場合だけ既存の120ms保持経路に追加する。新規GEリストは未登録、次の新規フレームで再試行。保留中のGEジョブ、入力異常、VRAM変化は従来通り復元。GE_FAULT は累積の enqueue/pending/precondition/other 件数。既存のGE_FAILED、5秒以上のバックオフは維持。実機ログのlastStatus=1は保留を示すため、この修正だけでロゴ問題が解決するとは限らない。PSP実機未検証。


## FIX6_CHANGES_JA

FIX6: FIX5ベース。ネイティブ復帰待機を250/500/1000/2000msへ短縮。通常・高速復帰ともnative_errorsの変化で試験描画を破棄し、所有権取得時も確認。readyの安定カウンタとVCountを同時にリセット。正常描画経路、外部画面監視、reading、外側バックオフは変更なし。テスト97は待機回数の固定値を下限に変更、111は最終ログ文字列ではなくover_reuseを確認（ログ容量の影響を受けない）。実機未検証。


## FIX7_CHANGES_JA

FIX7 実験版（FIX6ベース）
GE残留時に最大120msの共通予算内で終了を監視し、遅延した結果を破棄して最新入力から再開。GE待機中の中断判定、入力監視の継続、表示所有権の異常時再取得、復帰中の表示確認期限を追加。
ゼロマーカー猶予条件の緩和は既存テスト69で回帰したため撤回。NULL要求、外部修復、表示先不明時の復元は従来通り。表示要求の完全な排他化は未実装。120msは厳密な実時間保証ではない。
ホストテスト両方PASS。105msの単発GE遅延から同一セッションで復帰する追加テストPASS。PSP実ビルド・実機未確認。


## FIX8_CHANGES_JA

FIX7をベースにした限定的な改善版。
・表示確定失敗時、要求先が完全に表示所有権を取得済みの場合のみ継続。
・復元要求直前に表示状態と入力情報を再確認。競合の完全排除ではない。
・検証済み外部表示復帰の一部で既存高速復帰経路を使用。3回の描画検証は維持。
・残留修復ログの安定確認回数を修正。
既存ホストテスト2系列は終了コード0。新規専用テスト、PSPビルド、実機試験は未実施。
ゼロマーカー緩和、一般的な所有権不一致の吸収、バックオフ早期解除、時間周回対策は保留。


## FIX9_CHANGES_JA

固定PRX/CFG名、Auto初期値、日英説明、診断名、GE経路ログ、menu_scanの04g限定判定を更新。
03gプリセット再試行、04g起動再試行、復帰競合対策は実機根拠不足のため変更しない。
既存ホストテスト214+32 PASS。PSPビルドと実機検証は未実施。


## FIX10_CHANGES_JA

FIX9から診断ログの有効化条件のみ変更。ゲーム中はlog=0が標準、log=1で従来のログを有効化。診断専用マーカーとVSH診断は維持。既存ログのパスは互換性のため維持。ホストテストは従来のログ有効ケースと無効ケースを確認。PSPビルド・実機未検証。


## FIX11_CHANGES_JA

未対応機種のAPI専用診断を追加。FW制限維持。マーカーがなければ終了。ms0/ef0対応。既存03g/04g映像処理変更なし。未対応機種の終了時は映像復元処理を呼ばない。Tachyon取得は既存API。Baryonは新規依存を避けるため未収集。ホストテスト4ケース追加。PSPビルド・実機未検証。


## FIX12_CHANGES_JA

FIX12: SystemCtrlのビルド依存のみ変更。従来のNIDを維持。映像・診断処理は変更なし。PSPビルド未確認。
