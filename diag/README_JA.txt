FIX27 独立起動診断（検証版）

通常版の代わりに PSPTVFullscreenBoot.prx のみを有効化します。
通常版と同時に動かさないでください。拡大は一切行いません。
ビルド：親ディレクトリで sh build_boot.sh （PSP SDKが必要）。
まず両ドライブ直下の旧 FIX27_BOOT_MS/EF.txt を削除し、ゲームで起動。
10秒ほど待ってから終了し、以下のファイルを両ドライブから回収します。
  PSPTVFullscreen_FIX27_BOOT_MS.txt
  PSPTVFullscreen_FIX27_BOOT_EF.txt
MS/EFは論理パスを示し、CFWによって実際の保存先が同一の場合があります。
各試行の最初の成功したオープンで上書きするため、別の試行前にログを回収します。
GAME/PRXの配置パス、CFW、FW、機種、他のプラグインの状態も報告してください。

列（16進数、M/Eとstage以外）：
route stage session sequence tick a b c
ms_attempts ms_opened ms_open_rc ms_write_rc ms_close_rc
ef_attempts ef_opened ef_open_rc ef_write_rc ef_close_rc
a,b,c は段階ごとに値が異なります：
WORKER_ENTRY: 0,0,0 / APP: key config,0,0 / MODEL: model,0,0
FW: devkit,0,0 / HEARTBEAT・DONE: key config, model, devkit。
I/O結果は前回の記録試行の結果です。attempts=0なら未試行。
open_rc<0なら、その試行のwrite/closeは未実行です。
WORKER_ENTRYの記録は機種やFW判定前。独立版はMMIO、GE、LCDC、Display、
SystemControlまたはレジストリ操作を利用せず、画面に触れません。
記録が両方にない場合は、PRXの未ロード、スレッド未起動、早期停止、
ストレージアクセス不能などがあり得ます。起動失敗と断定できません。
システム呼び出し自体のハングはタイムアウトさせられません。
実PSP SDKでのビルドは成功。FIX27実機は未検証です。
