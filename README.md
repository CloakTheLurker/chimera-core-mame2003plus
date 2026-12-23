# chimera-core-mame2003plus

MAME 2003-Plus as a [Chimera](https://github.com/ToolAssisted-run/chimera)
core: the arcade machines of the libretro MAME 2003-Plus project, running in
miniBox's sandbox as one `.chimeraCore` package.

MAME 2003-Plus is a derivative of MAME 0.78 with about 350 more games and
years of fixes. This repository does not fork it: `extern/mame2003-plus` is
upstream at a pinned commit, and the numbered patches in `patches/` are the
whole difference. `waterbox/` is the frontend the emulator needs - a log, a
directory, a settings map, a picture, a sound card and a joypad - so a Chimera
frame is one turn of MAME 2003-Plus's own machine loop.

## What a project needs

- **The game's rom set** (`.zip`), named as MAME names the machine:
  `puckman.zip` is the machine `puckman`. The name is how the core knows which
  game it is. The set must be complete: if a file MAME needs is missing, the
  machine will not load: the error says the set is incomplete, and the core log
  names the missing file.
- **The other sets it reads from** (optional): its board's BIOS set
  (`neogeo.zip`), its parent's set if it is a clone, and the sets of the
  devices its board has. Put them in the project's second file slot; each is
  mounted under its own file name and found by name.
- **Disc images** (`.chd`) for a game with a hard disk, a CD or a laserdisc.
  What the game writes to the disc is kept in memory and is part of a
  savestate; the image itself is never changed.
- **Save data** (optional): the `<game>.nv` file Export Save Data wrote.
  The core writes it from the machine's NVRAM, and the Save data slot puts it
  back before the first frame.

The package carries no ROM, BIOS or disc image, and it is **non-commercial**:
MAME 2003-Plus's licence does not allow selling it. See [LICENSE](LICENSE).

## Controls

One panel, `Arcade Panel`: for each of up to eight players, `Up`, `Down`,
`Left`, `Right`, `Start`, `Coin`, and `Button 1` to `Button 10`, plus analog
sticks, a mouse and light-gun axes. A game shows the controls its board has;
the rest leave the input roll. MAME 2003-Plus maps its controller layouts to
its machines, so `P1 Button 1` is the first fire button, `P1 Coin` is the
coin slot, and `P1 Start` is the start button.

A trackball or a spinner is `P1 Mouse X/Y`, movement this frame in the game's
own counts; a paddle or an analog wheel is `P1 Mouse X/Y` as well (bind a
mouse or a stick to it); an analog stick is `P1 Left Stick X/Y`; a pedal is
`P1 Button 1`; a light gun is `P1 Lightgun X/Y` and its trigger is
`P1 Button 1`. OutRun's steering wheel is a paddle, so it is `P1 Mouse X`;
turn it right and hold it while pressing Start to select the song. Lethal
Justice is the light-gun proof. Terminator 2's picture is broken in MAME
2003-Plus, whose gun support is incomplete upstream, so it is not the test.

## Settings

When the game is chosen, the settings page shows each **dip switch** of its
board under MAME's own name (`dip.Cabinet`, `dip.Lives`, ...), at MAME's
default. A switch is part of the machine: a movie needs the same value to
play back. The choice is written into the running machine before its first
frame.

MAME 2003-Plus's other options are pinned by the core for a reproducible run:
no frameskip, no recompiler, no threads, 48 kHz stereo, the X-Y device the
game's controls call for, and no file written. MAME 2003-Plus's copyright
warning is written to the **core log** (Tools > Export Core Log...), not over
the picture: the owner asked for that, and the text is logged at warning level
(patch 0007). Game problem warnings still appear over the picture. The machine's own title and
attract screens play as usual.

## Memory

Each memory region of the machine is a Chimera memory domain under MAME's own
name (`maincpu`, `gfx1`, `sound1`, ...). RAM Search covers them.

## Save data

What a device keeps with the power off (an EEPROM, a battery-backed RAM) is
the machine's NVRAM. **Export Save Data** writes it as `<game>.nv`; the Save
data slot puts that file back before the first frame. A game's built-in
bootstrap NVRAM is used too, so a machine that needs one (Terminator 2) starts
from it. A hard disk's changes are kept in memory, as MAME's own differencing
image, so they are part of a savestate and the CHD is never changed.

## Using it in Chimera

Each GitHub release carries the built package,
`mame2003plus-<version>-x86_64.chimeraCore`. Put it in the `Cores` folder
beside Chimera. Chimera ships no cores and downloads nothing. The package is
built for Chimera upstream and for Chimera CSX 1.6.0.

The guest is one `core.wbx` at guest ABI 1, the ABI both frontends run. It was
run through Chimera CSX 1.6.0's own sandbox host as well as miniBox's current
one, with the same frame digests; the newer host is the more forgiving of the
two, so the older one is the test that matters. The same package also ran
through Chimera upstream's `nightly-2026-11-23` engine, from a project of
Puckman.

## Building and testing

[docs/BUILDING.md](docs/BUILDING.md) has the commands. In short:

```sh
export MINIBOX_DIR=<chimera-common-minibox>
waterbox/run-gate.sh
```

The test script builds both flavors and compares the native reference with
the sandbox frame by frame, then saves and loads the machine around every
frame and carries one state into a new sandbox. The main leg runs the real
`tests/roms-local/puckman.zip` when it is there; a checkout without content (a
public runner) uses a synthetic Pac-Man set, which proves the two builds agree
and does not claim the game plays.

## Licence

This repository's integration is MIT. MAME 2003-Plus is under the classic MAME
Non-Commercial license; the package is therefore non-commercial, and
`waterbox/package-licenses.json` names every component and its terms.
