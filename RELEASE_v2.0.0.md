## PSP TV Fullscreen v2.0.0

Start with **Auto** (`filter=0`). The plugin prefers the PSP's native scaler when supported and can use the Graphics Engine (GE) for other configurations.

### Changes since rc1

- Added experimental native scaling for PSP-3000 09g. Two testers reported fullscreen output with Auto at 480i on FIX27.
- Improved detection of successful 480i scaling after preset selection.
- Retained dedicated 03g and 04g GE paths and added a generic GE fallback that uses the current display signal.
- Improved recovery after display changes and HOME menu transitions.
- Made diagnostic logs optional in the bundled English/Japanese configuration.

### Installation

1. Download **PSPTVFullscreen_v2.0.0.zip**. Back up your settings and disable older copies and other scaling plugins.
2. Copy the PRX and CFG to `ms0:/SEPLUGINS/`. Enable the plugin for **GAME only**. ARK example:

   ```text
   game, ms0:/SEPLUGINS/PSPTVFullscreen.prx, on
   ```

3. Enable TV output and start a game. Restart the game after each CFG change.

| filter | Scaling |
| --- | --- |
| 0 | Auto (recommended) |
| 1 | GE Horizontal Sharp — high quality, higher load |
| 2 | GE Nearest — no smoothing |
| 3 | GE Bilinear — forces GE |

### Known limitations

- **04g** — Some title screens may remain unscaled in GE mode even when gameplay scales correctly.
- **09g** — Use Auto. GE Bilinear may flicker and fail to scale. 480p remains unverified.
- **05g (PSP go)** — Not supported yet. Generic GE on other unverified models is experimental.
- Recovery time varies by game and scene. Hardware reports refer to earlier test builds. This release was built and tested on the host.

### Reporting issues

Set `log=1` (default `0`), restart the game, reproduce the problem and quit. Before launching again, collect available `PSPTVFullscreen_v2.0.0_ram0.txt` and `PSPTVFullscreen_v2.0.0_ram1.txt` from the root of `ms0:/` or `ef0:/`. Review before sharing. Include your PSP model, firmware, cable, output mode, filter and what you saw in [Issue #1](https://github.com/mayuta212/PSP-TV-Fullscreen/issues/1).

Thanks to @lain0neo for the PSPTVFull03g GE list, @r57zone for the [09g findings](https://github.com/mayuta212/PSP-TV-Fullscreen/issues/2), and @krtonio and everyone who tested on real hardware.
