# Star Trek: Legacy — Static Recompilation

A static recompilation of Mad Doc Software's **Star Trek: Legacy** (Bethesda,
2006), version 1.2, from its shipping Win32 binaries to native C, targeting
**macOS** with a Metal renderer and **Linux** (the Steam Deck among them)
with a Vulkan one. Built on the
[pcrecomp](https://github.com/sp00nznet/pcrecomp) toolchain and its
`runtime/win32hle`, the same way as
[tpw-recomp](https://github.com/cpressland/tpw-recomp).

**Status: Phase 4 of [the plan](docs/PLAN.md), early but drawing.** The
game's folder is built from the disc image and the 1.2 patch with no
Windows and no installer; the game and the three Microsoft DLLs it brings
are lifted to C; and the native host runs it on Direct3D 9 implemented on
Metal, with the game's shaders translated to Metal's: the main menu, and
the first campaign mission's ship, planets, nebula and HUD, draw. The movies
play (Bink, through ffmpeg). On Metal, missing vertex and pixel shaders use fixed-function stages, including
lighting and texture blending. Table fog and sRGB texture and target views
are supported. Vulkan still skips fixed-function draws. Doppler, sound cones
and broader gameplay tests remain open.

## What you need

Nothing from the game is in this repository, and nothing generated from it.
You supply two files:

1. **The disc image**, `star_trek_legacy.iso` (2.2 GB,
   MD5 `30c793de689aa708e658af4473237054`). Local installs also accept the English
   DVD of 2,381,676,544 bytes (MD5 `884a7a24160cc34d99f1e8bb01732dc2`).
2. **The 1.2 patch**, `star_trek_legacy_1_2_patch.exe` (5.3 MB,
   MD5 `d48cc0e5aeac1bc51df3d11ac59c22bb`).

`--download` fetches both from `files.cpressland.io` (`STL_DOWNLOAD_BASE`
for elsewhere), resuming a download that stopped, and checks their MD5s.

## The game folder

Python 3.10+ and one package, olefile (the rest of `requirements.txt` is for
the lift, later):

```
uv venv .venv && uv pip install --python .venv/bin/python -r requirements.txt
.venv/bin/python -I tools/install/install.py --iso star_trek_legacy.iso --patch star_trek_legacy_1_2_patch.exe
```

or `--download` in place of `--iso` and `--patch`. It takes under half a
minute from local files and writes `game/` (3.1 GB, 14,490 files) into
`~/Library/Application Support/Star Trek Legacy` (`--dest` for elsewhere),
with `Legacy.exe` checked against the 1.2 build's MD5
(`853616c05b540bf81afbd6e7b738d2f0`). Run again, it does nothing unless the
game folder is gone or its steps changed; `--status` says what a run would
redo.

What it does, each part usable on its own:

| Tool | What |
|---|---|
| `tools/disc/iso.py` | the files of an ISO 9660 image (from tpw-recomp) |
| `tools/disc/msi.py` | a Windows Installer database's tables, streams, and where it installs each file (`--tree`) |
| `tools/disc/cab.py` | a Microsoft cabinet set: spanned across files, read in place inside the disc image, stored, MSZIP or LZX |
| `tools/disc/lzx.py` | LZX decompression, in plain Python |
| `tools/disc/isstream.py` | the files inside an InstallShield 11 `setup.exe` (the patch) |
| `tools/install/install.py` | all of it, in order: the disc's database and cabinets, then the patch's |

The disc is an InstallShield 11 install: `Star Trek Legacy.msi` says where
each file goes, and `Data1.cab` + `Data11.cab` hold them under database
keys. The patch replaces 15 whole files (no deltas), from a cabinet inside
its own database inside its setup program. The `DirectX/` redistributable
on the disc is left out. Neither `Legacy.exe` 1.0 nor 1.2 has copy
protection. See [docs/PLAN.md](docs/PLAN.md) for the whole survey.

## The lift

The game's modules are lifted, each at its own fixed base (`tools/gen/modules.py`)
so that one dispatch table holds them all, and a call through one module's
import slot finds the other module's lifted function once the host binds it:

| Module | Base | What |
|---|---|---|
| `Legacy.exe` 1.2 | `0x00400000` | the game: Mad Doc's Mad3D engine, MSVC 7.1 |
| `d3dx9_27.dll` | `0x01000000` (moved from `0x00400000`) | D3DX, August 2005: the HLSL compiler and effects the game builds its shaders with at startup, texture loading, maths |
| `msvcr71.dll`, `msvcp71.dll` | their own | the Visual C++ 7.1 C runtime and C++ standard library |
| `missions/*.dsl`, `*.drl` (38) | `0x02000000` up, 256 KB apart (all moved from `0x10000000`) | each mission's script (an S) and its runner (an R), which the game loads with `LoadLibrary` as the mission starts: the briefing, the objectives, the mission's events |

```
.venv/bin/python -I tools/install/install.py --dest DIR     # after the game folder: analyse and lift
```

or by hand, with pcrecomp at `app/pcrecomp.lock`'s commit beside this repository
(below):

```
.venv/bin/python -I tools/gen/analyse.py GAME work/analysis   # catalogs, a few minutes
.venv/bin/python run_lift.py --work work/analysis --out work/gen
cmake -S . -B build-macos -G Ninja && cmake --build build-macos   # compiles the lifted C
```

Guest C++ exceptions are caught by the guest's own catch blocks: msvcr71's
`_CxxThrowException` is pcrecomp's `hle_eh_throw` (win32hle `eh32.c`), and
every function with a catch gets a landing pad (`tools/lift/eh32.py`),
including the ones msvcp71 opens through `__EH_prolog`.

### Local build on Apple Silicon with macOS 15

With the pinned pcrecomp checkout beside this repository, run from the
repository root. Set `ISO` and `PATCH` to the paths of the two files above.
This builds the native executable independently of the macOS 26 app.

```sh
export MACOSX_DEPLOYMENT_TARGET=15.0
OUT=build-local app/toolchain.sh
T="$PWD/build-local/toolchain"
"$T/python/bin/python3" -I tools/install/install.py --dest "$PWD/work/local" \
  --iso "$ISO" --patch "$PATCH" --sdl-frameworks "$T/Frameworks" --ffmpeg "$T/ffmpeg"
```

Open `Play.command` in Finder. Subsequent builds can reuse the same tools
and omit `--iso` and `--patch` once the game data has been installed.
Keep `work/local` to preserve settings and saves.

## Playing it

`tools/install/install.py` (below) ends with the compiled game in
`DIR/build/host`; then:

```
DIR/build/host/stl --game DIR/game --run --windowed      # or full screen without --windowed
```

### Text language

Open **Options → Game/Controls → Language** (**Options → Jeu et commandes → Langue**
in French). Use the left and right arrows to switch between **Français** and **English**.
Restart the game to load the selected language. Your choice is saved in
`User/language.txt` alongside the game settings. The command-line flag
`--language fr` or `--language en` overrides that choice for one run.

The installer builds separate menus and French XML tables from the local
English files and `tools/install/fr.json`. The French catalog covers menus,
campaign objectives and tutorial text. Voices and movies retain their original
audio. After editing the catalog, run
`python3 tools/install/languages.py DIR/game` to refresh the files.

### Campaign saves

During a campaign mission, open the pause menu and choose **Save**.
Use **Campaign → Load Game** to select a manual save, including after a
restart. **Continue** uses the separate campaign autosave. The game decides
when a mission can be saved.

Back up the whole `User/My Documents/STLSave` folder while the game is
closed. Manual saves use `IG_*.sav`. The local launcher keeps this folder
under `work/local`. With `STL_USER`, the profile path is resolved from the
launch directory before the host enters the game directory.

### Controls

The game's own keys and mouse are as on Windows; Options, Game/Controls
lists and changes them. Around the game, the window has these:

| | |
|---|---|
| F11, or Alt+Enter | full screen or a window (the game opens full screen; `--windowed` for a window) |
| F12 | the scaling, through sharp, smooth, crt, nearest and integer in turn |
| Ctrl+Cmd | lets go of the mouse; a click in the picture takes it back |
| the window's close button | quits, as the game's own Exit does |

While the window has the mouse it holds it inside the picture and gives the
game the mouse's movement, not the pointer's place, so turning the camera
or the power wheel (E) goes on past the window's edge, as on Windows; the
game draws its own cursor. `--free-mouse` turns that off: the pointer
leaves the picture freely, and the camera stops turning at the edge.

A game controller (an Xbox pad, a PlayStation pad, a Steam Deck's
controls: anything SDL knows as one) is the game's, as an Xbox 360 pad is
on Windows: the game's own controller support does the rest, the menus
included (Options, Game/Controls has its settings). The game looks for one
as it starts, so plug it in first. `--no-pad` leaves controllers alone.

The game draws at most 60 frames a second, each held to the display's
refresh (2 refreshes on a 120 Hz display), and waits rather than spins
in between: on Windows its monitor's refresh held it, and uncapped it drew
nearly 500 a second for the same picture. `HLE_MAX_FPS=N` sets another cap
(0: the display's own refresh, 120 a second on a 120 Hz one).

`--resolution WxH` picks the display mode (any size from 640x480, widescreen
and ultrawide included), `native` the Mac's own (its desktop size), and
`options` leaves it to the game's Video options. It is kept for later runs
in `User/resolution.txt`, and so is a mode chosen in the game's Video
options, whose list is the game's own nine (800x600 to 1920x1200). The app
starts the game at `native` the first time.

**Star Trek Legacy.app** does all of it: `app/build-app.sh` makes
`build-app/Star Trek Legacy.app`, which downloads the two files (or takes
your own), builds the game into `~/Library/Application Support/Star Trek
Legacy` (about 15 minutes the first time) and opens on Play. It needs only
Xcode's command line tools. It carries the movies' decoders too: a static
ffmpeg with Bink alone, built by `app/toolchain.sh` from a pinned source
tarball and linked into the game (`install.py --ffmpeg`, CMake's
`STL_FFMPEG`); built by hand, the game uses Homebrew's ffmpeg if
pkg-config finds it. It is tpw-recomp's launcher; see that README
for its options (`STL_HOME`, `STL_ISO`, `STL_PATCH`, `STL_SNAPSHOT`, ...).

For testing, headless, with scripted input and screenshots:

```
stl --game DIR/game                                          # map and bind: says what is missing
STL_SHOT=shots STL_SHOT_EVERY=5000 stl --game DIR/game --run --headless --mute --watchdog 200 \
    --click 512,408@75 --click 512,393@95                    # the menu, then the first mission
```

Input is `--move x,y@s`, `--click x,y@s`, `--rclick x,y@s`, `--key vk@s`, and
`--keydown vk@s` / `--keyup vk@s` for a key held (E, 0x45, for the power
wheel), and `--rel dx,dy@s` for the mouse moved by dx, dy (as in the window,
where the mouse is held as relative motion: the camera turns past the edge),
at `s` seconds from the start, in the game's 1024x768; `--quit @s` closes the
window, as its close button does.

`STL_VPAD=FILE` gives the game a virtual controller, driven by FILE: lines
`seconds control value` (`a b x y back start ls rs lb rb up down left
right`, 0 or 1; `lx ly rx ry lt rt`, -1 to 1).

`STL_USER=DIR` keeps the game's saves and settings in DIR instead of `User`
beside the game folder; the smoke test uses an empty one, since with a
save the same clicks continue the campaign rather than start it.

For "it's slow here": `STL_VULKAN_STATS=1` (Linux) writes, every 5
seconds, the frame rate and where a frame's time went: the game's own code,
the renderer, waiting for the GPU, and held to the display (with the draws,
uploads and new shaders and pipelines a frame). `STL_PROFILE=N` (10 with no
number) samples the game's thread every millisecond of its CPU time and
names, every N seconds, the functions the time went to: the lifted game's
`sub_ADDRESS`es, D3DX's (from `0x01000000`), win32hle's and the libraries'.
`HLE_PRESENTTRACE=1` says the frames shown a second and the late ones. In
the Flatpak, e.g. as Steam's launch options:
`flatpak run --env=STL_VULKAN_STATS=1 --env=STL_PROFILE=10 io.cpressland.StarTrekLegacy`;
the lines go to `logs/stl.log`.

`--shot FILE.bmp` saves the screen 10 seconds in (`--shot-after S` for
another time), and with `--shot-every S` every S seconds after that, as
`FILE_1.bmp`, `FILE_2.bmp`, and so on.

`tools/test/smoke.sh BUILD/stl GAME` does that and checks it: the intro,
the menu and the first mission all draw, the ship takes the throttle,
nothing faults (about four minutes).

`STL_SHOT=DIR` writes the back buffer every `STL_SHOT_EVERY` frames;
`STL_TRACE_FRAME=N` lists every draw, clear and StretchRect of frame N;
`STL_TRACE_LAYOUT=1` how each pipeline matched shader inputs to the vertex
declaration; `STL_CHECK_WINDOW=1` what the window shows, and `STL_WINDOW_SHOT=DIR` keeps
every 500th frame it shows as a BMP.

`--verbose` lists every import still a stub and every Direct3D 9 call as
it is made; at exit the run prints how often each Direct3D 9 method was
called. `STL_DUMP_SHADERS=DIR` writes each shader D3DX compiles,
`HLE_TRACE_EH=1` each C++ throw and where it lands. The game's saves and
settings go to a drive `U:`, `DIR/User`, beside the game folder.

What the host is (`src/host`): `loader.c` maps the modules at their
bases (the missions' scripts attached when the game loads them) and binds them to each other (D3DX's `msvcrt.dll` imports to
msvcr71) and to win32hle; `wide.c` the Unicode calls; `shims.c` the rest
win32hle lacks; `setjmp.c` D3DX's `setjmp`/`longjmp` on eh32's landing
pads; `d3d9.c` Direct3D 9's interfaces and state, `d3d9_metal.m` the same
on Metal, `d3d9_vulkan.c` on Vulkan (Linux),
`dxso.c` the shaders (D3D9 bytecode to Metal Shading Language, or to GLSL
for Vulkan; `tools/dxso/build.sh`, then `work/dxso_check work/shaders` and
`work/dxso_glsl work/shaders` compile every dumped shader both ways);
`cpu.c` the CPU it reports (a Pentium III);
`script.c` scripted input.

## Releases

Pushing a tag `v1.2.3` runs `.github/workflows/release.yml`, which runs
`app/release.sh` and publishes the release: `Star-Trek-Legacy-1.2.3.dmg`,
the zip that Sparkle and `install.sh` fetch, `install.sh`, and
`appcast.xml`, Sparkle's feed. Nothing of the game is in any of them; the
app builds it on the player's Mac. pcrecomp is the commit
`app/pcrecomp.lock` names.

Once there is one, a release installs with

```
curl -fsSL https://github.com/cpressland/stl-recomp/releases/latest/download/install.sh | sh
```

or from the disk image (not notarized: the first open needs **Open
Anyway** in System Settings, Privacy & Security). The app checks for
updates as it opens and asks before installing one.

The app is signed ad hoc. Sparkle checks each update with its own Ed25519
signature: the workflow signs with the `SPARKLE_PRIVATE_KEY` secret (the
private key, base64), and the app holds the public half,
`app/sparkle-public-key.txt`. The private key is kept in the maintainer's
login Keychain (service `https://sparkle-project.org`, account
`stl-recomp`), where Sparkle's `generate_keys --account stl-recomp` finds
it. To try a release locally:

```
SPARKLE_PRIVATE_KEY="$(security find-generic-password -s https://sparkle-project.org -a stl-recomp -w)" VERSION=0.0.1 app/release.sh
```

### Linux: the Flatpak

`app/linux` is the Flatpak, made as tpw-recomp's is
([docs/linux.md](docs/linux.md)): `io.cpressland.StarTrekLegacy`, on the
freedesktop SDK 26.08, carrying a launcher (`launcher.c`, SDL, made for a
controller as much as a mouse), the installer and the sources it builds
from, and the lift's Python packages: none of the game. Its first run
downloads the disc image and the patch and builds the game into
`~/.var/app/io.cpressland.StarTrekLegacy/data/star-trek-legacy` (about an
hour on a Steam Deck); the runtime brings the rest (gcc, ffmpeg's Bink
decoders, the Vulkan loader, shaderc). To build and try one:

```
app/linux/build-flatpak.sh OUT        # flatpak-builder: OUT/repo
flatpak --user remote-add --no-gpg-verify stl-local OUT/repo
flatpak --user install stl-local io.cpressland.StarTrekLegacy
```

A tag also runs `.github/workflows/flatpak.yml`: x86-64 and arm64 builds,
attached to the `flatpak` release, which cpressland/flatpak signs and
publishes at flatpak.cpressland.io once its `apps.json` lists the app.

## pcrecomp

This builds against upstream [pcrecomp](https://github.com/sp00nznet/pcrecomp),
at the commit `app/pcrecomp.lock` pins. Clone it beside this repository at
that commit (or pass `--pcrecomp DIR` to install.py, and `-DPCRECOMP=DIR` to
CMake, where it is elsewhere):

```
git clone https://github.com/sp00nznet/pcrecomp ../pcrecomp
git -C ../pcrecomp checkout "$(sed -n 's/^ref=//p' app/pcrecomp.lock)"
```

Until v0.7.6 this game's own changes sat on top of it, on
[cpressland/pcrecomp](https://github.com/cpressland/pcrecomp)'s branch `stl`;
all are upstream now. The fork's branches stay for the releases whose lock
names them: `stl-lock` (up to v0.4.1), `stl-v0.7.4` (v0.4.2 to v0.7.4),
`stl-v0.7.5` and `stl` (v0.7.6).

## Tests

Two need no game files, and CI runs them on each pull request
(`.github/workflows/ci.yml`):

```
.venv/bin/python -I tools/test/test_tools.py       # the tools, on made-up inputs (fixtures.py)
PCRECOMP=../pcrecomp tools/test/host_build.sh      # the host, on a stand-in for the lifted code
```

`host_build.sh` is the real CMake build with no lifted functions: it shows
that the host and `app/pcrecomp.lock`'s pcrecomp compile, link and start
together, so run it when the lock moves.

On a Mac, `tools/dxso/build.sh && work/dxso_test` draws hand-made shaders on
the GPU and checks the numbers; CI runs that too. `tools/test/smoke.sh`
needs the game (Playing it, above). With an installed copy,
`tools/test/saves.sh DIR/build/host/stl DIR/game` exercises a save and reload
in two processes with a separate profile under `work/`.

Before a tag, on a computer with the game, one command builds this checkout
with the locked pcrecomp in `work/release-check` and tests it all: the two
above, then it runs the smoke test and, on a Mac, the shader test:

```
tools/test/release_check.sh --iso ISO --patch PATCH    # then: again
```

Each Monday `.github/workflows/pcrecomp-next.yml` runs the checks that need no
game on upstream pcrecomp's newest `main` (`tools/test/pcrecomp_next.sh`), so
a change there that does not fit shows before the lock moves.

## License

MIT for this repository's own code. Star Trek: Legacy is © CBS Studios and
Bethesda Softworks; none of its files, and nothing generated from them, is in
this repository.
