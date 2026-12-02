# The plan

MAME 2003-Plus as a Chimera core, for Chimera upstream and for Chimera CSX
1.6.0. This page is the design log: what was read, what was decided, what was
measured, and what is not done.

## What was asked

Port [MAME 2003-Plus](https://github.com/libretro/mame2003-plus-libretro) as a
core for both Chimera upstream and Chimera CSX 1.6.0.

## What was read (2026-12-02)

- **MAME 2003-Plus's libretro frontend** (`src/mame2003/mame2003.c`): the
  emulator is MAME 0.78 plus backports; the frontend contract is
  `retro_init`, `retro_load_game`, `retro_run`, and callbacks for a log, a
  system and save directory, options, a picture, a sound card and a joypad.
  A game is named by the file's base name (`puckman.zip` is `puckman`). Its
  ROM loading searches the content file's folder for the game's set and the
  other sets it reads from.
- **`chimera-core-mame`**: the integration shape, the license and package
  files, the native/sandbox runners and the test script.
- **Chimera's `docs/new-core.md`, `porting-a-core.md`**: the eight questions,
  the order of work, and what each step has to prove.

## The eight questions

1. **A new core?** Yes. MAME 2003-Plus is an older, smaller MAME with about
   350 games backported from later versions. The MAME core here builds newer
   MAME and cannot be pinned back to 0.78 without being a different emulator.
2. **Licence.** MAME 2003-Plus is under the classic MAME Non-Commercial
   license (MAME 0.78 terms): source may be modified and redistributed, the
   source must stay freely available, it may not be sold, and a derivative
   may not call itself MAME. The package is therefore declared
   non-commercial. Two clauses shape the code: the startup information
   screens may not be removed, and ROM verification may not be changed. This
   core keeps the screens and does not touch verification.
3. **One thread on one clock?** Yes. The libretro core runs its machine in one
   turn per frame and has no frontend thread. It is built with
   `HAVE_THREADS=0`; the threaded ST-V video bands and the MIPS/ADSP/SH
   recompilers are pinned off, so both flavors run the same portable code.
4. **The picture.** MAME's own software renderer. The core is asked for
   32-bit XRGB and each frame is copied to BGRA. No GPU, no window server.
5. **A recompiler?** MAME 2003-Plus has x86 and ARM back ends. Both are off:
   they are not portable, they are not part of the sandbox contract, and the
   machine must run the same on every host.
6. **What does the user bring?** The game's rom set, named after the MAME
   machine, and the other sets it reads from: a BIOS set, a clone's parent,
   or a board's device sets. Nothing is committed.
7. **What can a public runner test?** The synthetic Pac-Man set in `tests/`
   has the file names and sizes MAME expects and contents that are not the
   real ROMs. MAME loads it with checksum warnings (not errors) and runs
   garbage. That proves the native reference and the sandbox are the same
   machine, frame for frame, and that savestates round-trip. It does not
   prove a game plays.
8. **Size.** Measured below.

## The design

### The game and its files

A project's first slot is the game's rom set. The file's base name names the
machine. A second slot takes the other sets; each is mounted under its own
file name, and MAME's content path is the folder they are in, so its own ROM
loader finds them. Nothing is unpacked or repacked.

A missing file is MAME's own error: the libretro load fails and the core
returns the emulator's message. The machine is not built.

### The panel

MAME 2003-Plus maps one RetroPad layout to each player's machine controls.
This core declares that layout once for up to eight players:

- `P<n> Up`, `Down`, `Left`, `Right`;
- `P<n> Start` and `P<n> Coin` (the core's Select);
- `P<n> Button 1` to `Button 10`;
- `P<n> Left Stick X/Y`, `Right Stick X/Y` (analog controls);
- `P<n> Mouse X/Y` (a trackball, dial or paddle, as movement);
- `P<n> Lightgun X/Y` (absolute, the screen edge to edge).

The driver forces the classic controller layout for every port, so Button 1
is the first fire button in the core's own mapping. `IsButtonActive` follows
the controls the core describes for the loaded game. The X-Y device is chosen
from the machine's own controls: a light gun if it has one, mouse movement
for a trackball, dial or paddle, and neither otherwise.

### Settings and determinism

MAME 2003-Plus's core options are read through the frontend's settings map.
The driver pins what a reproducible run needs: no frameskip, 48 kHz stereo,
no recompiler, no thread, no remapping UI, no hiscore autosave, no file
subfolders, and the X-Y device the game calls for. The startup copyright and
warning screens stay, as the licence requires.

MAME 2003-Plus does not expose a game's dip switches through the libretro
interface, so this core has no per-game switches. A game runs at MAME's
defaults.

### Savestates and memory

A savestate is the whole sandbox, as for every Chimera core. The machine's
state is in the guest's own memory; the picture and the audio scratch buffer
are output only and live in invisible memory.

Each of MAME's memory regions is a memory domain under MAME's own name:
`maincpu`, `cpu2`..., `gfx1`..., `proms`, `sound1`..., `user1`... RAM Search
covers them.

### Patches

| Patch | What |
|---|---|
| 0001 | A game's read of its own input port is noted, which is what tells a lag frame from a frame the game read a control in. MAME's once-a-frame update does not go through that function. |
| 0002 | The sandbox root joins with one separator. A bare rom is mounted at `/<name>`; MAME's content folder is then `/`, and its own join made `//name`, which the flat file system does not have. |
| 0003 | A static archive carries libretro-common. `STATIC_LINKING=1` leaves those files out because RetroArch supplies them; `CHIMERA_CORE=1` asks for them. |

## Measured

On this machine (8 cores, 13 GiB, gcc 14, miniBox at its own path):

- MAME 2003-Plus at `86b12a8` (2026-12-02) builds with gcc and with miniBox's
  musl toolchain. A build from nothing is about five minutes each; the guest
  is sandbox-clean (`check-wbx.sh`).
- The archive is 69,202,196 bytes natively and 66,809,652 bytes for the guest.
  `core.wbx` is 39,865,824 bytes (38.0 MiB); the native runner is 37,403,104
  bytes.
- The panel is 128 buttons and 64 axes: eight players of sixteen buttons and
  eight axes each.
- The synthetic Pac-Man set (`puckman`, 224x288 upright) runs 300 frames in
  both flavors with identical lines: RAM `72766b26ac5ddc9e`, picture
  `39044dbf13172c43`, 792 stereo sample frames at `f381f7187e915803`. The
  whole machine's state is 1,864,876 bytes.
- Save-and-load around every frame gives the same 300 frames, and a state
  carried into a new sandbox at frame 150 lands where the straight run did.
- The same `core.wbx` (guest ABI 1) runs under Chimera CSX 1.6.0's own
  miniBox host library as well as the current one, with the same digest.
- Chimera CSX 1.6.0's engine opened a project of the synthetic set and ran
  120 frames through the package, recording them.
- Chimera upstream's engine (the `nightly-2026-11-23` build) opened the same
  project and ran 60 frames through the same package.
- Chimera's package contract tests against the package: 26 passed, 0 failed
  (`InstalledCorePackagesTests` 17 and `MnemonicUniquenessTests` 9).
- The package is 10,030,876 bytes, one deterministic zip (SHA-1
  `e81094da0b5da9edf0278873cb52b523d8d69524` for the build of `b871571`).

## Not done

- No real arcade rom set was available here. The two builds are proven equal
  on the synthetic set only; no game was booted, and no input was seen to
  reach a real machine.
- No per-game dip switches or BIOS choice: the libretro interface does not
  offer them.
- No save data export: NVRAM is not written out or taken back in; the whole
  machine's savestate is the only way settings survive.
- No CHD or hard-disk game was tried; the core has libchdr and hard-disk
  support, but the sandbox mounts files flat and the disc path was not
  exercised.
- No light-gun, mouse or analog-stick game was tried.
- No speed measurement.
- A movie recorded from the project was not replayed in a new process through
  the bare-rom form: that form mounts the game under the movie's name, and
  this core names a machine by its rom set's own name. The project form ran
  and recorded 120 frames through Chimera CSX 1.6.0's engine; the frontend's
  own replay of a project movie was not run.
- The window test against a real frontend was not run; the package was checked
  with Chimera's contract tests and run through its headless engine.
