# A Bug's Life Revived

*[Leggi in italiano](README.it.md)*

[![Support me on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/xsauroxplayer)

![The training level at 1920x1440](docs/screenshot.png)

**Disney/Pixar's A Bug's Life** (Traveller's Tales, 1998), in English or Italian, running on Windows 10 and 11.
The game was made for DirectDraw and Direct3D 5 on Windows 95/98. This project gives it a new `ddraw.dll`: DirectDraw and
Direct3D 5, written from scratch, that draws the game's 3D with Direct3D 11 at the resolution of your monitor.

The original executables are unchanged. The fix is a DLL next to them, a small launcher and a settings file.

## Play

1. Download `ABugsLife-Revived.zip` from the [Releases](../../releases) page and unzip it.
2. Run `A Bug's Life\BugsLife.exe` and pick English or Italian.

You don't need to install anything, mount an image or have the CD. The game runs in a borderless full-screen window,
scaled to your monitor with its original 4:3 shape. Keyboard and gamepad controls are set in the game's own options
menu. Saves go to `save\en\` and `save\it\` inside the game folder.

## What it fixes

- **Graphics.** The new `ddraw.dll` implements everything the game uses from DirectDraw and Direct3D 5. The 3D is
  drawn by the graphics card at the size it has on screen; a software renderer stays as a fallback.
- **High resolution artefacts.** The game's polygons only meet at 640x480 pixel centres: the thin gaps they leave at
  high resolution are filled, and texture edges no longer bleed into the next picture of the texture page.
- **Draw distance.** The landscape is drawn up to 2.25 times farther than the original, with far less pop-in.
- **The CD.** The game reads its data from the game folder; both languages share the files they have in common.
- **Closing.** The game process used to stay alive after its window was closed.

## Settings

`bugslife.ini`, next to the game:

| Section | Key | Values (default first) | Effect |
| --- | --- | --- | --- |
| `[game]` | `draw_distance` | `225`, `100`, `125`, `200` | 3D draw distance in percent of the original (other values round down; 100 if the key is missing) |
| `[game]` | `driver` | `hardware`, `ask` | `hardware` skips the game's "software / hardware" screen |
| `[display]` | `mode` | `fullscreen`, `window` | fullscreen is a borderless window scaled to the monitor |
| `[display]` | `topmost` | `1`, `0` | keep the game window above other windows |
| `[display]` | `filter` | `sharp`, `smooth` | scaling of the 2D picture |
| `[display]` | `integer_scale` | `1`, `0` | scale the 2D picture by whole numbers only |
| `[display]` | `render_scale` | `0`, `1`..`4` | 3D resolution: 0 = as high as the screen allows, 1 = 640x480, n = n times |
| `[display]` | `renderer` | `gpu`, `cpu` | Direct3D 11, or the software renderer if the graphics card gives trouble |
| `[display]` | `fill_cracks` | `1`, `0` | close the thin gaps between polygons |
| `[mouse]` | `capture` | `auto`, `on`, `off` | keep the cursor in the game (auto = in fullscreen only) |
| `[debug]` | `log` | `1`, `0`, `2` | `ddraw_log.txt`: 0 none, 1 problems, 2 everything |
| `[launcher]` | `language` | `ask`, `en`, `it` | always start that language (the launcher's "remember" box sets it) |
| `[keys]` | *GameKey* | *YourKey*`, `*YourKey*... | remap keys, e.g. `Space = LCtrl, Enter`; names as in `wrapper\src\input.c` |

`BugsLife.exe [--lang en|it] [--ask] [game arguments...]`: `--lang` starts a language without the window, `--ask`
shows the window even if a language is remembered. Other arguments go to the game: `-log` writes `bugs.log`,
`-mpeg` skips the movies.

## Building

Needs Python 3, 7-Zip and Visual Studio 2022 with C++. The disc images are not in this repository: the English
`A_Bugs_Life.iso` and the Italian `BUGS_PC.iso` go in `abugslife\` (or pass their paths).

```
powershell -ExecutionPolicy Bypass -File tools/make_dist.ps1 [-EnIso A_Bugs_Life.iso] [-ItIso BUGS_PC.iso]
```

It runs `build.bat` (the DLL and the launcher), `tools\build.py` (the game folder, read straight from the ISO images:
the original executables, `data\common` for the files both discs share, `data\en` and `data\it` for the rest), then
writes `dist\A Bug's Life\` and `dist\ABugsLife-Revived.zip`.

| Path | Contents |
| --- | --- |
| `wrapper\src\` | the `ddraw.dll` sources (C); `game.c` holds the per-build patches |
| `wrapper\bugslife.ini` | the default settings |
| `launcher\` | `BugsLife.exe`, the language choice |
| `tools\` | `build.py`, `make_dist.ps1`, `run_test.ps1` (automated test runs), `disasm.py`, `render_dump.py`, `crack_check.py`, `ghidra\` export script |
| `NOTES.md` | how the game and the port work, and the findings behind each fix |

`wrapper\build\logger\Release\ddraw.dll` is a second DLL with the same name: a diagnostic proxy that logs every
DirectDraw / Direct3D call and passes it to the system's DirectDraw.

## Testing

`tools\run_test.ps1` starts a game, sends keys at given seconds, closes it and prints what happened:

```
powershell -File tools/run_test.ps1 -Lang en -Seconds 60 -FrameShots 3 -Keys "8:ENTER 14:ENTER 20:ENTER 26:ENTER"
```

Test windows stay on top. Environment variables read by `ddraw.dll`:

| Variable | Effect |
| --- | --- |
| `BLW_LOG_LEVEL=n` | log level, overrides `[debug] log` |
| `BLW_LOG=path` | log file instead of `ddraw_log.txt` |
| `BLW_BACKGROUND_INPUT=1` | keyboard input also when the window is not in front (needed for `run_test.ps1`) |
| `BLW_SHOTS=n` | save the shown frame every n seconds in `shots\` (16-bit BMP) |
| `BLW_DUMP_FRAME=n` / `key` | write every 3D draw of frame n (or of the frame after F12) to `dump_frame.txt`; `tools\render_dump.py` draws it, `tools\crack_check.py` checks it for gaps |
| `BLW_FILL_DEBUG=1` | draw the gap filling in magenta |
| `BLW_TEST_CLOSE_AT=s` | destroy the game window after s seconds |
| `BLW_ADD16=1` | offer every 32-bit display mode also as 16-bit |
| `BLW_LIMIT=n` | with the logger DLL: log each kind of call only n times (default 30) |

## License

The code in this repository is under the [MIT License](LICENSE). A Bug's Life and its data belong to their rights
holders.

## Support

This project is free. If it is useful to you, you can [buy me a coffee on Ko-fi](https://ko-fi.com/xsauroxplayer).
