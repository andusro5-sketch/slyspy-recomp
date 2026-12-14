# Sly Spy — native PC port

An unofficial native Windows/Linux port of the Commodore 64 version of **Sly Spy** (Ocean, 1990; its title screen
reads "Secret Agent"; the arcade game by Data East. C64 conversion by Software Creations: programming Mike Ager and
John Buckley, graphics Martin Holland and Chris J. Collins, music and sound Geoff Follin).

> **This repository contains no game data.** You need your own copy of the original two-sided cassette.
> The port reads what it needs from your two `.tap` images the first time you run it.

> **Early version.** The title, the agent code, the briefing, the skydive and the first street level are tested.
> The later levels load and start when jumped to directly (`-part`, below) but have not been played through yet.

- **Exact:** the game runs on a cycle-exact C64 core, so it plays like the 1990 tape. The cassette's own boot and
  turbo loader run as they would on a real C64 when the tapes are first read.
- **No loading waits:** the original loads each level from tape (12 parts over both sides, about 45 minutes of tape
  in all) and asks you to stop the cassette and press fire after each one. The port reads every part once, on the
  first start (under a minute), and afterwards each load is instant.
- **No Commodore ROMs:** the game needs no ROM; the few KERNAL entry points around the boot are the port's own (see
  [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md)).
- **Sound:** reSID, the reference SID chip emulation (6581 or 8580).
- **Modern controls:** any controller or keyboard, remappable in `slyspy.ini` (see [`docs/CONTROLS.md`](docs/CONTROLS.md)).
- **Extras:** a pause menu, a CRT filter and integer scaling.

## Playing (Windows)

1. Download `SlySpy-<version>-Windows-x64.zip` from the [Releases](../../releases) page and unzip it.
2. Put **your own images of both sides of the original Ocean cassette** (two `.tap` files, any names) in the same
   folder as `SlySpy.exe`, and start `SlySpy.exe`. The first time, the port plays both tapes internally (a progress
   bar shows; under a minute) and creates `slyspy_tape.bin`. Running `SlySpy.exe side_a.tap side_b.tap` (either
   order), or `--game <folder>` pointing at a folder that holds them, also works.
3. After that, just run `SlySpy.exe`. Controls, sound and window options are in `slyspy.ini` (created on first
   start) and in the pause menu (Esc / Start).

You can also extract separately: `slyspy-extract-tape side_a.tap side_b.tap [folder]`.

The "security clearance code" the game asks for before the briefing is your agent number, chosen with the joystick
(left/right, fire for each of three digits). Any number works; it is shown in the briefing and on the high-score line.

### With RecompLauncher
The release ships a [`recomplauncher.json`](recomplauncher.json), so [RecompLauncher](https://recomplauncher.com) can
install it, ask for both `.tap` files (with a "verified" badge for the known dumps below), and show every setting on
the game's page. Under the launcher, settings and the prepared game data live in the launcher's `recompdata` folder
(`--data <folder>` or `RECOMPLAUNCHER_DATA`). The launcher reads the cassette once during setup
(`--prepare --data <folder> <side_a> <side_b>`, no window), so the first start is instant.

### Requirements
- Windows 10 or 11, 64-bit, or a current 64-bit Linux (AppImage; it runs on the Steam Deck too).
- Graphics: any GPU with Direct3D 11 or OpenGL 2.1 (SDL2 picks automatically).
- Any XInput / DirectInput / PlayStation / Switch Pro controller supported by SDL2, or keyboard.
- A sound device is optional (without one the game runs silently at the correct speed).

## Supported game images

The port is built on the **original 1990 Ocean cassette**. Both sides start with the same short boot file
("SECRET AGENT"); side A also holds the rest of the boot and parts 0-5, side B parts 6-11. The two known recordings
were mastered with different pulse timings, and the port reads each side with its own, so any side A goes with any
side B. After reading, the extractor prints a fingerprint of the game it found (every part's bytes).

| Image | Size | SHA-1 | CRC32 |
|---|---|---|---|
| Sly Spy Secret Agent (1990)(Ocean)(Side A).tap | 1887944 | `8d8e57bd4fdeb8e00675ec6d7a7e24705b557466` | `9de37b4f` |
| Sly Spy Secret Agent (1990)(Ocean)(Side A)[a].tap | 1888074 | `65e45b83cddb7b8e0c3290bafadb33d8c32739d7` | `07761a41` |
| Sly Spy Secret Agent (1990)(Ocean)(Side B).tap | 2168148 | `2378fcf45063b899cff813315227c382dd4545fe` | `4c438034` |
| Sly Spy Secret Agent (1990)(Ocean)(Side B)[a].tap | 2168102 | `99081ada9c686495c65f0fb0d389572bff6126f3` | `c738f8ed` |

Every pairing of these gives the fingerprint **`49510fb8`** (reference). The `[b]` images of this cassette are
damaged (they have no valid TAP header) and are not read. If another recording gives a different fingerprint, please
open an issue with its size, checksums and fingerprint.

## Building

Requirements: CMake 3.16+, a C11/C++11 compiler (Visual Studio 2019+, GCC, Clang), Git.

```sh
git clone <this repo> && cd slyspy-recomp
cmake -S . -B build -DSLYSPY_FETCH_SDL=ON     # on Windows SDL2 is fetched automatically
cmake --build build --config Release
```

- **SDL2**: found via `find_package`, or downloaded and built with `-DSLYSPY_FETCH_SDL=ON` (default on Windows).
- **reSID** (SID sound emulation, GPL): downloaded from `github.com/daglem/reSID` by default, or point
  `-DSLYSPY_RESID_DIR=<dir>` at any reSID source folder containing `sid.cc` (for example VICE's `src/resid`).
- Without SDL2, only `slyspy-extract-tape` and `slyspy-headless` are built (useful for tests and CI).

### Tests
```sh
ctest --test-dir build -C Release
```
`test_input`, `test_settings`, `test_menu`, `test_keymatrix` and `test_kernal` always run. `tape_check` plays both
sides, checks the game's fingerprint, runs the title and checks that fire on it gets the next part from the native
loader. It needs your own cassette: set `SLYSPY_TEST_SIDE_A` and `SLYSPY_TEST_SIDE_B` before configuring.

### Headless runs
`slyspy-headless slyspy_tape.bin 6000 -press 800 -shot 5999:frame.ppm` runs the game without a window, with
scripted input, saving frames and SID register logs. `-part N` (3 to 10) starts that level when the game asks for part
1 (after the title). The options are listed at the top of `src/main_headless.c`.

## Contributing
Never commit game data, memory dumps, the generated `recomp_gen.c` or disassembly listings containing the game's
bytes. `.gitignore` blocks the common file types.

## Licence
GPL-3.0-or-later (see `LICENSE`); reSID is GPL as well. Sly Spy is © Data East; the C64 version © 1990 Ocean
Software. This project is not affiliated with or endorsed by any rights holder, and distributes none of their data.
