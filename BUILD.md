# v2.0.0-rc1 | PSPTVFullscreen build instructions

Derived from mayuta212's EXP20 FIX2 live worker and the GE list based on
lain0neo's PSPTVFull03g. Registry path and imports reused from EXP08.
https://github.com/mayuta212/PSP-TV-Fullscreen/issues/1#issuecomment-7885361320
https://github.com/mayuta212/PSP-TV-Fullscreen/issues/1#issuecomment-7871426566

PSPDEV v20261203. Export PSPDEV and put its bin directory first in PATH.
Inside the PSPTVFullscreen source folder run sh native_tests/run_host_tests.sh, sh tests/run.sh and sh build_psp.sh. Device file is
PSPTVFullscreen.prx. See README_JA.md before testing. Host tests
simulate timing, display ownership, memory, register and SDK calls, exercise
the small texture transition in software and validate list commands. They
do not run a PSP, emulate real GE filtering, or measure end-to-end latency.


## Route selection

The GAME worker samples first and checks the trace marker and CFG before log writes.
04g Auto calls the synchronous native worker derived from EXP08 and returns.
The 480i preset must precede the game transition. A late 480i start is skipped.
Only the progressive native path may refresh the LCDC. GE is never a retry
after native selection. Options 1, 2 and 3 always request GE.

On 03g the early 720-wide setup uses preset 5 or 1. The game must then show
paired modes D1/6D1 or D2/2D2, 2160x480 timing units and 698x480 real fields at shift (219,0) for 16:9
with width 480 and stride 512. The 03g 4:3 branch expects
698x360 at (219,60), an unverified hypothesis. A mismatch is logged.
The initial window bit is captured and restored. An active opposite controller
blocks entry. A mismatch should be investigated using the trace before widening
the guard. 03g relies on firmware releasing foreign surfaces, without the 04g
address-specific recovery. No menu renderer is installed.

GE uses two RGB565 buffers at 0x04200000 and 0x042B4000 with pitch 768.
The sharp path uses 240 sprites, with no intermediate surface. compare.py
reads GE status snapshots. CFG uses Auto=0, Sharp=1, Nearest=2, Bilinear=3.
GE counters report the effective internal filter (0 bilinear, 1 sharp, 2 nearest).
The trace also logs the external CFG choice.

## Verification

The router tests stub native_run. The separate native harness exercises
the real native worker with simulated LCDC registers. Matrix cases use
synthetic controller data, including foreign DMA and returning game frames.
No hardware compatibility claims follow from these tests.

## FIX1 changes and scope

tests/exp08.h uses five pairs of pre-preset and matching gameplay samples
from the 03g runs on issue #1, comment 7896373147. The observed timings
passed early03 and eligible with simulated pending framebuffer, vblank and
inactive opposite controller. Each file captures only one matching source
before the old GE takeover, not a 16-vblank stability proof.
EXP08 tried to replace both display slots when HOME appeared. The unified
worker instead restores narrow geometry and waits for firmware handoff.
Foreign menu tests simulate raw format 1 and initially wide scanout.
Actual HOME return, hardware filtering and stability still require a PSP.

GE bilinear uses 17 columns and 3 bands with constant UVs on the outer
pixels to avoid sampling unused texels in the 512-square texture.
VTXOFF=0x180, 102 vertices end at 0x7E0, texture check begins at 0x800.
One draw per frame. Horizontal sharp retains 240 sprites and its prior
vertical UV convention. Nearest uses 15 strips with a 1/256 texel tie bias.
Width is 720 in all three modes. Pixel-center tests validate generated
coordinates in a software model. LINE_WEIGHTS.txt documents the separate
ideal two-pass comparison in tests/line_weight.py, not hardware results.

## FIX3 recovery experiment
See docs/history/FIX3_CHANGES_JA.txt. The FIX3 Makefile used the current PSPSDK kernel archive
and the installed ARK SystemCtrlForKernel archive. The previous firmware-specific
archives are no longer explicitly linked. Hardware import compatibility still
requires verification. The existing safe external ownership monitor is retained.

## FIX12 build dependencies
A configured PSPDEV/PSPSDK with kernel libraries and pspimport.s is required.
Run `make` or `sh build_psp.sh`. No ARK development headers or archive are
required; no SDK files need editing. Runtime still requires a compatible CFW.
SystemCtrlForKernel imports use attribute 0x00090000, FindFunction 0x159AF5CC
and PatchSyscall 0xF988C1DC (verified by a relocatable link against the previous
ARK archive). PSP linking and device operation remain to be tested.

日本語: PSPDEV/PSPSDKを設定して make または sh build_psp.sh を実行。
ARK開発用ヘッダー・ライブラリの追加やSDKの改変は不要となる設計。
実行時には互換CFWが必要。PSP向けビルドと実機動作は未確認。
