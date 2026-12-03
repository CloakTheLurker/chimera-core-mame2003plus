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
   core keeps the text (the copyright warning is in the core log by the owner's
   decision, patch 0007) and does not touch verification.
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
7. **What can a public runner test?** The local gate runs the real
   `tests/roms-local/puckman.zip`. A public runner has no copyrighted ROM, so
   it gets the synthetic Pac-Man set in `tests/`, whose file names and sizes
   are MAME's and whose contents are not the real ROMs. MAME loads it with
   checksum warnings (not errors) and runs garbage: that proves the native
   reference and the sandbox are the same machine, frame for frame, and that
   savestates round-trip, and it does not prove a game plays.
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
subfolders, and the X-Y device the game calls for. The owner moved the startup
copyright warning to the core log: the driver enables `skip_disclaimer` and
patch 0007 writes the same text at warning level. This is a deliberate
exception to MAME 2003-Plus's wish that its startup information screens stay;
the text is still shown. The game problem warnings (`skip_warnings`) are not
skipped.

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
| 0002 | The sandbox root joins with one separator, and a file asked for inside a folder is fetched by its own name. A bare rom's content folder is `/` or `.`; a CHD is asked for as `biofreak/biofreak.chd`. The flat file system has only the files a project mounts. |
| 0003 | A static archive carries libretro-common. `STATIC_LINKING=1` leaves those files out because RetroArch supplies them; `CHIMERA_CORE=1` asks for them. |
| 0004 | A hard disk's changes go to MAME's differencing image in memory, not a file beside the CHD. The sandbox has no writable folder; what a game writes is part of its savestate. |
| 0005 | NVRAM is a RAM file: a write replaces the stored copy, a read begins from it. The sandbox has no writable file, and a game's bootstrap (a built-in first NVRAM image) needs the same path. |
| 0006 | OutRun's steering wheel is a paddle, as MAME names it, not an analog stick. Both OutRun and Turbo OutRun carry the same wheel. |
| 0007 | The startup copyright warning is a warning-level line in the core log when the picture skips it. The owner asked for it; the text is still shown. |
| 0008 | Every region MAME does not erase is cleared, not only those up to 4 MB. A larger region otherwise carries the host allocator's bytes, which the native reference and the sandbox do not share. |

## Measured

On this machine (8 cores, 13 GiB, gcc 14, miniBox at its own path):

- MAME 2003-Plus at `86b12a8` (2026-12-02) builds with gcc and with miniBox's
  musl toolchain. A build from nothing is about five minutes each; the guest
  is sandbox-clean (`check-wbx.sh`).
- The archive is 69,204,282 bytes natively and 66,812,122 bytes for the guest.
  `core.wbx` is 39,909,080 bytes (38.1 MiB); the native runner is 37,438,584
  bytes.
- The panel is 128 buttons and 64 axes: eight players of sixteen buttons and
  eight axes each.
- The synthetic Pac-Man set (`puckman`, 224x288 upright) runs 300 frames in
  both flavors with identical lines: RAM `72766b26ac5ddc9e`, picture
  `23fcefaff8904243`, 792 stereo sample frames at `f381f7187e915803`. The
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
- The package is one deterministic zip; the build of `7ae7a63` is 10,053,024
  bytes, SHA-1 `7089b4c248f55e2e7ad8f10816e872c9c90ec0ac`.
- The test script: 40 passed, 0 failed, 0 skipped with the real
  `tests/roms-local/puckman.zip`; a runner without it gets the synthetic set
  and skips the "read its controls" leg. The local list has 16 games. One leg
  removes a required ROM from Puckman and checks that the error says the set is
  incomplete and the log names the file; another checks the copyright warning
  is in the log; another turns Gunbird's Service Mode on and checks the
  sandbox follows.

### 2026-12-02: real games, their switches, and a disc

Thirty-two rom sets were put in `tests/roms-local`. 29 run in both flavors and
give identical RAM, picture and audio digests. Three do not load, and each
says why: `1944` has three files missing (`nffe.03`, `nffe.05`, `1944.key`),
`polepos` has a set of its own from another version, and `tekken` lacks
`c2verc.2l`/`te2verc.2j` and the C76 device set. Those are content, not the
core.

Ten of the 29 are in the test script's local list: pacman, puckman, cclimber,
centiped, commando, outrun, nemesis, 1941, nbajam and biofreak (a CHD). 120
frames each, with controls pressed, are the same in both flavors.

The game's own dip switches are now settings. They are read from the driver's
input-port table: a name entry with a mask and a default, then one entry per
setting. `GetGameSettings` declares each as `dip.<MAME's name>` with its
settings as an enum, and the program's chosen value is written into the
running machine's copy of the table before its first frame. Pac-Man has six:
Cabinet, Coinage, Lives, Bonus Life, Difficulty, Ghost Names. A run with
`dip.Cabinet=Cocktail` and `dip.Lives=5` differs from the default in RAM,
picture and sound, and the sandbox gives the same changed run.

`biofreak` (a CHD) needed two things: the disc is asked for inside a folder
named after the game (`biofreak/biofreak.chd`), which the flat sandbox does
not have (patch 0002 now fetches it by name), and MAME writes a differencing
file beside the CHD, which the sandbox cannot create (patch 0004 keeps it in
memory). The native and sandbox runs then agree, and the whole machine's
savestate holds the disc's changes.

### 2026-12-02: NVRAM, the peripherals, and the picture

**The picture was wrong and the digests could not see it.** The driver wrote
each row of its BGRA buffer 2048 pixels after the last, while the frontend
reads the picture as `width * height` pixels packed. Both flavors produced the
same digests, so the tests agreed on a garbage picture for every game. It was
found by dumping a frame and reading it: the raw RGB565 the emulator handed
over was legible, the BGRA copy was not. The driver now packs the rows, and
Pac-Man, Centipede, OutRun, Narc and the others show their own pictures. The
test script still compares digests, so this class of fault needs a dumped
frame read by a person; the pictures that were checked are in the test run.

**NVRAM** is a RAM file (patch 0005). A machine's handler reads it at startup
and writes it at shutdown; the stored copy is handed to Chimera as save data,
and the Save data slot's `<game>.nv` is put back before the first frame. A
game's bootstrap NVRAM (a built-in first image) takes the same path, so a
machine that needs one starts from it. `nbajam.nv` (16 KiB) and
`centiped.nv` (64 bytes) go out, come back, and round-trip byte for byte; the
native and sandbox runs with a saved file agree.

**Peripherals**, each driven through the core's own harness on the real
machine, with the same run in both flavors:

| Game | Control | Result |
|---|---|---|
| Centipede | trackball (`P1 Mouse X`) | the axis changes the machine; native == sandbox |
| Tempest | spinner (`P1 Mouse X`) | the axis changes the machine; native == sandbox |
| Paperboy | analog handlebar (`P1 Mouse X`) | the axis changes the machine; native == sandbox |
| Lethal Justice | light gun (`P1 Lightgun X/Y`, `P1 Button 1`) | free play, trigger to start, aim changes the machine; native == sandbox |

**OutRun**, with its own sequence: coin, turn the wheel right to select the
song, start, wait for the countdown, then drive. MAME names this machine's
steering wheel a **paddle** (patch 0006), so the test turns `P1 Mouse X`; the
accelerator is `P1 Button 1`. The wheel is **held through Start**: that is
when the game latches the song, and the music changes — the screen text stays
on "Passing Breeze", so the music is the proof. The sequence then reaches the
start line and the road: the car drives, the wheel turns it, and the sandbox
gives the same song and the same drive.

Terminator 2 was used for the light-gun test first and replaced with Lethal
Justice: the core asks Terminator 2's gun for its X/Y and trigger and receives
them, but its picture is broken in MAME 2003-Plus and its gun support is
incomplete upstream. The peripherals are the harness's axis values, not a
physical mouse or gun.

**Speed**, 3000 frames from boot, no throttle, on this 8-core machine. The
figures are frames a second, startup included; the guest is miniBox.

| Game | Native | Guest | Note |
|---|---|---|---|
| Pac-Man | 3449.5 | 1218.3 | small board, no sound chip strain |
| OutRun | 1000.3 | 628.3 | 68000 road renderer |
| NBA Jam | 417.4 | 277.4 | TMS34010 and DCS sound |
| Primal Rage | 406.8 | 321.5 | 3D board |
| BioFreak | 55.2 | 50.0 | a CHD, below 60 in both |

Everything but the CHD game is far above 60 frames a second; BioFreak is not,
even natively, and would need the recompiler this core deliberately does not
build.

### 2026-12-02: eight more sets, and a region MAME left uninitialised

Eight sets were added to `tests/roms-local`: 1944u, ket, kf2k3bl, progear,
sengoku3, tekken, vf and vr. Five load and play, with the same RAM, picture and
audio digests in both flavors: 1944u (CPS2), ket (Cave PGM), kf2k3bl (a Neo
Geo bootleg that carries its own BIOS), progear (CPS2) and sengoku3 (Neo Geo,
with the BIOS files inside the set). Each was run for 300 frames with controls
pressed and its last picture dumped and read.

**ket first disagreed.** Its picture and sound were identical in native and
sandbox, but its RAM digest was not, at frame 30 and every frame after. The
difference was in `sound1`, an 8 MB region; MAME clears a region only up to
4 MB and leaves the rest as the host allocator gave it. The two hosts do not
share an allocator, so the region's untouched tail differed. This is patch
0008: every region MAME does not ask to erase is cleared. With it, ket agrees
in both flavors. This is the fault class the digest exists to find.

Three sets do not load, and each says so: `tekken.zip` carries the Tekken
(Asia, TE4/VER.C) program (`te4verc`) under the name of the World set
(`te2verc`), and `c76.bin` from the `namcoc76` device set is absent; `vf.zip`
lacks `opr14742.bin`, `opr14743.bin` and `315-5724.bin`; `vr.zip` lacks
`opr14742.bin`, `opr14743.bin` and `315-5573.bin`. Those are content, not the
core. `sengoku3.zip` was still being copied during the first attempt and
looked incomplete; the settled file loads.

**gunbird** offered every switch but Service Mode. MAME's `PORT_SERVICE`
writes its F2 key into an extension entry between the switch's name and its
Off/On settings; the driver's scan stopped at that entry, found no settings and
dropped the switch. The scan steps over it now. Service Mode is a setting named
`dip.Service Mode`; On reaches the operator menu, and native and sandbox agree
at 600 frames.

The test script's local list now has 16 games: the ten before plus 1944u, ket,
kf2k3bl, progear, sengoku3 and gunbird.

The test script on this run: 40 passed, 0 failed, 0 skipped. The main machine
leg ran the real `tests/roms-local/puckman.zip`; a runner without that file
uses the synthetic set instead and skips its input check. One leg removes a
required ROM and checks that the error says the set is incomplete and the log
names the file; another checks the copyright warning is in the log; another
turns Gunbird's Service Mode on. Chimera's 26 package contract tests pass
against the package.

## Not done

- 35 of the 38 local sets load; `tekken`, `vf` and `vr` are incomplete or carry
  another version's program (above). A set whose BIOS must be mounted
  separately (a `neogeo.zip` beside a game) was not tried; the two Neo Geo sets
  here carry their BIOS inside the game's own zip.
- OutRun's song-selection proof is the music, not the screen text: the radio
  display does not update before Start in this `outrun.zip` (World set).
- Terminator 2 is not used: its picture is broken in MAME 2003-Plus, whose gun
  support is incomplete. Lethal Justice is the light-gun proof.
- The peripherals were driven as axis values, not with a physical mouse, gun
  or wheel.
- BioFreak runs below 60 frames a second (see the table); the recompiler is
  not built.
- A movie recorded from the project was not replayed in a new process through
  the bare-rom form: that form mounts the game under the movie's name, and
  this core names a machine by its rom set's own name. The project form ran
  and recorded 120 frames through Chimera CSX 1.6.0's engine; the frontend's
  own replay of a project movie was not run.
- The window test against a real frontend was not run; the package was checked
  with Chimera's contract tests and run through its headless engine.
