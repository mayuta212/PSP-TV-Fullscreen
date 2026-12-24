PSPTVFullscreen v2.0.0-rc1 Universal test build

[English](README.md) | [日本語](README_JA.md)


![PSP TV Fullscreen — OFF vs ON](PSP-TV-Fullscreen-Social-Preview-1280x640.jpg)

By mayuta212. GE command list based on lain0neo's PSPTVFull03g.

## Compatibility (RC1)

| Model | Fullscreen | API-only diagnostics |
|---|---|---|
| 01g PSP-1000 | No TV output | Available, untested |
| 02g PSP-2000 | Not implemented | Available, untested |
| 03g PSP-3000 | Experimental GE | Supported-model trace |
| 04g PSP-3000 | Native/GE; earlier build tested | Supported-model trace |
| 05g PSP Go | Not implemented | Available, untested |
| 07g PSP-3000 | Not implemented | Available, untested |
| 09g PSP-3000 | Not implemented | Available, untested |
| 11g PSP Street | No TV output | Available, untested |

FW 6.60/6.61, compatible CFW required. GAME fullscreen only; VSH diagnostics only.
480i/480p and 16:9/4:3 implemented; 03g 4:3 remains an unverified hypothesis.
RC1 has not been tested on PSP hardware. Unknown-model diagnostics are opt-in;
01g/11g have no TV output, so TV-output tests are not applicable.


PSP-3000 03g and 04g, firmware 6.60/6.61, PSP games.
03g remains experimental. FIX8 GE recovery was tested on 04g;
FIX9 itself has not been tested on hardware.
Disable previous fullscreen plugins. Copy the PRX and CFG to ms0:/SEPLUGINS/.
ARK PLUGINS.TXT:
game, ms0:/SEPLUGINS/PSPTVFullscreen.prx, on
Enable TV output in XMB before starting the game.

0 Auto (recommended): 03g GE bilinear; 04g native hardware scaler.
1 GE horizontal sharp: high-quality scaling, higher processing load.
2 GE nearest neighbor: no smoothing.
3 Force GE bilinear: native hardware scaling (0) is recommended on 04g.
Restart the game after editing the CFG. Missing/invalid CFG selects Auto.

Start with 16:9 and filter=0. Test 480i/480p, left/right image edges,
loading screens, movies, HOME open/close and fullscreen restoration.
03g 4:3 is experimental. Stop if display corruption or freezing occurs.
Keep a way to disable the plugin with the PSP powered off.
Report model, firmware, game, output mode, aspect and filter.
GE logs: ms0:/PSPTVFullscreen_LOG/ (include all subfolders).
04g Auto: ms0:/PSPTVFullscreen_LOG_native.csv.
Optional read-only marker: ms0:/PSPTVFullscreen_TRACE_ONLY.txt.
Remove marker before normal testing.

## Diagnostic logging

Game diagnostic logging is disabled by default (log=0). Set log=1 in the CFG and restart to collect the files listed above. The read-only marker and explicit VSH diagnostic mode remain unchanged. Missing or invalid CFG disables game logging. FIX10 has not been tested on PSP hardware.

## Diagnostics for unsupported models

API-only diagnostics for unsupported models (e.g. 05g/09g), FW 6.60/6.61 only.
Create an empty PSPTVFullscreen_DIAG.txt at the root of ms0: or ef0: (PSP Go). Enable the PRX in GAME or VSH and restart. If both markers exist, ms0 takes priority.
Switch display modes during the next 180 seconds. Up to 720 samples at 250 ms intervals. Submit the session folder under PSPTVFullscreen_DIAG/. Remove the marker afterward.
No fullscreen changes, MMIO access, GE hooks or EDRAM resizing on unsupported models. Existing supported-model diagnostics are unchanged. Not tested on PSP hardware.
