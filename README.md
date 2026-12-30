# PSP TV Fullscreen

[English](README.md) | [日本語](README_JA.md)

![PSP TV Fullscreen — OFF vs ON](PSP-TV-Fullscreen-Social-Preview-1280x640.jpg)

**Play PSP games in fullscreen on your TV.**

A CFW plugin that removes the large black borders around PSP game video output.

[Download](../../releases) | [Report an issue](../../issues)

## v2.0.0

Start with `filter=0` (Auto).

## Installation

1. Back up your settings. Disable older copies and other scaling plugins.
   Move any EXP21_FIX11_TRACE_ONLY.txt and PSPTVFullscreen_LOCAL_REPLAY.txt test markers out of the storage root.
2. Copy PSPTVFullscreen.prx and PSPTVFullscreen.cfg to SEPLUGINS on the Memory Stick.
3. Enable the plugin for GAME only. Example for ARK (replace any duplicate entry)

   `game, ms0:/SEPLUGINS/PSPTVFullscreen.prx, on`

4. Switch to TV output and launch a game. Restart the game after changing settings.

- `filter=0` — Auto. Prefers native scaling where supported, otherwise tries GE bilinear.
- `filter=1` — GE Horizontal Sharp. High quality, higher load.
- `filter=2` — GE Nearest. Crisp pixels without smoothing.
- `filter=3` — GE Bilinear. Uses GE even when native scaling is available.

## Compatibility

- 03g and 04g have dedicated GE paths. Auto is recommended on 04g and 09g.
Two testers reported successful 09g Auto scaling at 480i on the preceding FIX27 build.
- On 09g, filter=3 may flicker and fail to scale. 09g 480p remains unverified.
- 05g is unsupported. Generic GE on unverified models is experimental.
- On 04g, some title screens may remain unscaled in GE mode even when gameplay scales correctly.
- Recovery after scene changes may take time. Stop using the plugin if it behaves abnormally.

## Logging

- `log=0` — Default. No diagnostic files are written. Existing logs are retained.
- `log=1` — Diagnostics. After quitting, before relaunching, check the root of ms0:/ or fallback ef0:/ for

- `PSPTVFullscreen_v2.0.0_ram0.txt`
- `PSPTVFullscreen_v2.0.0_ram1.txt`

These snapshots alternate. Collect whichever files were written. Short runs may produce fewer files.
Review logs before sharing as they contain model information and memory addresses.
Please include model, firmware, output mode, cable, filter, visible results and recovery behavior.
https://github.com/mayuta212/PSP-TV-Fullscreen/issues

## Credits

Thanks to lain0neo for the original PSPTVFull03g GE list, r57zone for the 09g investigation,
and krtonio and all other testers for hardware reports.

[Build](BUILD.md) · [Validation](VALIDATION.md) · [Release notes](RELEASE_v2.0.0.md)
