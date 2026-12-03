# A Bug's Life (PC, 1998) on Windows 11: notes

Goal: run the game on Windows 10/11, English or Italian at the player's choice, without mounting an ISO.
Same family of work as `../small soldiers port` (own `ddraw.dll`), `../crazy drake port` and
`../kinder fetta al latte port`.

## Material

| Path | Contents |
| --- | --- |
| `abugslife/A Bug's Life versione inglese/A_Bugs_Life.iso` | EN disc, ISO 1998-12-18 |
| `abugslife/A Bug's Life versione italiana/BUGS_PC.iso` | IT disc. `BUGS_PC.mdf/.mds` hold the same single data track (2448-byte raw sectors, 231081 sectors = the ISO), no CD audio |
| `extracted/en`, `extracted/it` | both discs unpacked with 7-Zip |
| `decomp/bugs_it.exe`, `decomp/bugs_en.exe` | copies of the two executables |
| `ghidra_project/` | Ghidra project `Bugs` (IT exe analysed) |
| `decomp/it/` | `all.c`, `functions.tsv` (1245 functions), `strings.tsv` from `tools/ghidra/ExportDecomp.java` |

## The game

- Traveller's Tales engine (`E:\pc\Bugs\bugs.cpp`, `Render8.cpp`, `soft.cpp`, `switch.cpp`), MSVC, no MFC.
- Imports: DDRAW (`DirectDrawCreate`, `DirectDrawEnumerateA`), DINPUT, DSOUND, WINMM (mmio), ole32. No ADVAPI32:
  no registry use. Saves in `save\` next to the data.
- Rendering: DirectDraw2 + Direct3D 5 (`IDirect3D2`, `IDirect3DDevice2`, Viewport2, Material2, Texture2),
  pre-transformed vertices only (`DrawIndexedPrimitive(D3DPT_TRIANGLELIST, D3DVT_TLVERTEX, ...)`), Z-buffer,
  8-bit palettized or 16-bit textures, colour key, alpha blend/test. A "native software render" mode also exists.
- FMV: `.bug` files are MPEG-1 system streams (352x288, 25 fps, MP2 audio), played through `CLSID_AMMultiMediaStream`
  + `IDirectDrawMediaStream` on the game's DirectDraw (same scheme as Small Soldiers' AVIs).
- Command line (IT exe, `FUN_00403c10`): `-cheat`, `-mpeg` (no FMV), `-high` (hi-quality MPEG), `-demo`
  (toggles a demo build flag and reads `<cwd>\LOADPATH.TXT`; it changes gameplay paths too, do not use).

### Data location (IT exe)

`FUN_004af920`: if the current drive is a CD-ROM it is used, otherwise drives C:..Z: are scanned with
`GetDriveTypeA == DRIVE_CDROM`; the first one becomes the root (`DAT_0086b490`, flag `DAT_0086b524`). Every file
path is `root + DAT_004ed470 ("\pc\bugs\cd\", 128-byte buffer) + name` (inlined in ~6 places, e.g. around
`FUN_` at all.c:19260, 27802, 72227, 78602, 78764). Then `cd.txt` is opened; failing that: "Inserite il CD-ROM."
The EN exe has the same routine and strings ("Please insert A Bug's Life CD.") without LOADPATH/demo.

### Languages

- The IT exe (1999-04-06) is the later European build: it reads `bugs.ini` (`LANGUAGE = IT`, codes US DE FR NL
  DK SW IT CT FN NW; `DEFTEXT KEY/JOY/MESSAGE` overrides per language, no US block = built-in text) and builds
  voice names as `sfx\<LANG><id>.wav`. Its built-in menu strings, though, are Italian ("salva/carica",
  "illuminazione", "risoluzione schermo", "Inserite il CD-ROM."), so it cannot pass for the English game.
- The EN exe (1998-12-16) has English strings and hard-coded `sfx\USxxxx.WAV` names; no `bugs.ini`.
- Hence: one exe per language, each with its own data.

Data comparison (`pc\bugs\cd`): 292 files (216 MB) identical; 96 files differ (FMV `temp\*.bug`, `audio\less*.wav`
tutorial speech, `gfx\*.raw` level title cards, `levelNN\level*.raw` textures); voices only EN `us*` (32 MB) /
only IT `it*` (19 MB). Texture files share the same compressed format across versions. EN also carries unused
PlayStation `.vb/.vh` banks and dev leftovers.

## How the port works

Usage, settings, build and test tools: `README.md`.

1. Our `ddraw.dll` (started from the Small Soldiers wrapper): DirectDraw + Direct3D 5 on a Direct3D 11 back end (or a
   software rasterizer), DirectInput made non-exclusive, AMMultiMediaStream for the `.bug` movies on our surfaces.
   The original exes are untouched.
2. Per-build patches in memory, the build recognised by PE timestamp (`Build` table in `wrapper/src/game.c`, with the
   addresses for both exes): the CD scan sees the game folder as the CD, the load path becomes `?:\data\`, the
   "software / hardware" screen is skipped (`[game] driver`), the draw distance (below).
3. File-open hooks (CreateFileA, mmioOpenA, DeleteFileA in the exe's IAT, and the movie stream) resolve every game
   file through `data\<lang>` then `data\common`; saves go to `save\<lang>`.
4. `BugsLife.exe` picks the language and starts `bugs_en.exe` or `bugs_it.exe`.
5. `tools/build.py` builds `game\` straight from the two ISO images.

## Rendering facts and fixes

- The engine is a PlayStation-style fixed-point renderer. Every vertex is a TLVERTEX already projected to 640x480
  integer pixels; z enable, z write, alpha test and colour key are on for almost every draw. Render mode
  `DAT_005a8e00` (it): 1 = software (soft.cpp, its 0x2800-polygon pool), 2 = Direct3D.
- Depth sent to Direct3D is (camera depth / 4 + offset) / 4096; the offset pushes some pieces back. Depth is a
  short. Vertices behind the camera get a made-up screen position and a negative depth: `gpu.c` clips depth below
  0 (SV_ClipDistance) but not above 1.
- Cracks between polygons at high resolution: the polygons only meet at 640x480 pixel centres. A post pass
  (`fill_cracks()` in `gpu.c`, `[display] fill_cracks`) fills pixels left uncovered between opaque neighbours, using
  the depth buffer and an "opaque" mark written through dual-source blending.
- Lines along texture edges (pause menu, grass): the geometry shader passes each triangle's texture-coordinate box
  and the pixel shader keeps samples inside it (1/100 texel), so neighbouring pictures of a texture page never bleed.
- The faint dots in the sky are the texture's own 16-bit dithering.
- Closing the window: the game posts WM_QUIT on WM_DESTROY but during play only peeks keyboard messages, so the
  process stayed alive. `present_frame` ends the process once the game window has been gone for 1 s.
- Draw distance (`patch_draw_distance` in `game.c`): each frame has a normal pass out to distance - 0x200
  (distance = 0x680; each level piece's offset byte * 8 brings its own limit nearer, below 0 for big background
  pieces like the ant-hill trunk) and a quarter-scale far scenery pass from distance - 0x100 on, depth offset 0x640.
  The port keeps the distance and the scenery pass, multiplies the normal pass's checks (piece selection, polygon
  cull, fade-in) by K/4 with K = 5, 8 or 9, objects by min(K, 6)/4, and raises the scenery's depth offset so the
  normal pass stays in front. Raising 0x680 itself broke the trunk (missing polygons, then a ghost fade-in).
  A small detail change on the trunk while walking towards it remains.
