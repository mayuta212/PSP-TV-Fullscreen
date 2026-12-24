# PSP TV Fullscreen

[English](README.md) | [日本語](README_JA.md)

![PSP TV Fullscreen — OFF vs ON](PSP-TV-Fullscreen-Social-Preview-1280x640.jpg)

**Play PSP games in fullscreen on your TV.**

A CFW plugin that removes the large black borders around PSP game video output.

[Download](../../releases) | [Report an issue](../../issues)

## Features

- Fullscreen TV output
- Native hardware scaling on 04g
- Four selectable scaling modes
- 480i / 480p support
- Optional diagnostic logging

## Compatibility

**v2.0.0-rc1 — Experimental release**

| PSP model | Fullscreen |
|---|---|
| PSP-1000 (01g) | No TV output |
| PSP-2000 (02g) | Not supported |
| PSP-3000 (03g) | Experimental |
| PSP-3000 (04g) | Supported in earlier builds |
| PSP Go (05g) | Diagnostics only |
| PSP-3000 (07g) | Diagnostics only |
| PSP-3000 (09g) | Diagnostics only |
| PSP Street (11g) | No TV output |

Firmware: **6.60 / 6.61 + compatible CFW**

RC1 has passed host tests and a PSP build.
Hardware verification of RC1 is still pending.
03g 4:3 support remains experimental.

## Installation

1. Disable any previous fullscreen plugins.
2. Copy `PSPTVFullscreen.prx` and `PSPTVFullscreen.cfg` to `ms0:/SEPLUGINS/`.
3. Enable the plugin for GAME.

### ARK PLUGINS.TXT

    game, ms0:/SEPLUGINS/PSPTVFullscreen.prx, on

Enable TV output in the XMB before launching a game.

## Scaling modes

Edit `PSPTVFullscreen.cfg` to change the filter.

| Value | Mode |
|---|---|
| 0 | Auto (recommended) |
| 1 | Horizontal Sharp |
| 2 | Nearest Neighbor |
| 3 | GE Bilinear |

Auto uses native hardware scaling on 04g and GE bilinear on 03g.

Horizontal Sharp requires more processing.
Restart the game after changing settings.
Missing or invalid configuration defaults to Auto.

## Diagnostics

<details>
<summary>03g / 04g diagnostic instructions</summary>

Set `log=1` in the CFG and restart the game.

- GE: `ms0:/PSPTVFullscreen_LOG/`
- Native: `ms0:/PSPTVFullscreen_LOG_native.csv`
- Read-only trace marker: `ms0:/PSPTVFullscreen_TRACE_ONLY.txt`

Logging is disabled by default.

Start with 16:9 and filter=0.
Check image edges, loading screens, movies and HOME transitions.
Stop testing if corruption or freezing occurs.

Remove the trace marker before normal use.

</details>

<details>
<summary>Diagnostics for unsupported models</summary>

API-only diagnostics are available on firmware 6.60/6.61.

1. Create an empty `PSPTVFullscreen_DIAG.txt` at the root of `ms0:/` or `ef0:/`.
2. Enable the plugin in GAME or VSH and restart.
3. Switch display modes during the next 180 seconds.
4. Submit the session folder under `PSPTVFullscreen_DIAG/`.

Remove the marker afterward.
If both markers exist, ms0 takes priority.

No fullscreen changes, MMIO access, GE hooks or EDRAM resizing are performed on unsupported models.

These diagnostics have not yet been verified on hardware.

</details>

## Development

- [Build instructions](BUILD.md)
- [Changelog](CHANGELOG.md)
- [Development history](docs/history/)
- [Host test results](HOST_TEST_RESULTS.txt)

## Credits

Developed by **mayuta212**.

GE command list based on **lain0neo's PSPTVFull03g**.

Thanks to everyone who contributed hardware tests and diagnostic reports.
