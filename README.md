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
  game it is.
- **The other sets it reads from** (optional): its board's BIOS set
  (`neogeo.zip`), its parent's set if it is a clone, and the sets of the
  devices its board has. Put them in the project's second file slot; each is
  mounted under its own file name and found by name.
- **Save data**: this core keeps the machine's memory in a Chimera savestate;
  it does not export NVRAM files yet.

The package carries no ROM, BIOS or disc image, and it is **non-commercial**:
MAME 2003-Plus's licence does not allow selling it. See [LICENSE](LICENSE).

## Controls

One panel, `Arcade Panel`: for each of up to eight players, `Up`, `Down`,
`Left`, `Right`, `Start`, `Coin`, and `Button 1` to `Button 10`, plus analog
sticks, a mouse and light-gun axes. A game shows the controls its board has;
the rest leave the input roll. MAME 2003-Plus maps its controller layouts to
its machines, so `P1 Button 1` is the first fire button, `P1 Coin` is the
coin slot, and `P1 Start` is the start button.

## Settings

MAME 2003-Plus's own options are pinned by the core for a reproducible run:
no frameskip, no recompiler, no threads, 48 kHz stereo, the X-Y device the
game's controls call for, and no file written. The startup information
screens are **not** skipped: MAME 2003-Plus's licence forbids removing them,
so a run begins with the emulator's own copyright screen for a few seconds.

MAME 2003-Plus does not expose its games' dip switches through the libretro
interface, so this core has no per-game switches. A game plays at MAME's
defaults.

## Memory

Each memory region of the machine is a Chimera memory domain under MAME's own
name (`maincpu`, `gfx1`, `sound1`, ...). RAM Search covers them.

## Using it in Chimera

Put `mame2003plus.chimeraCore` in the `Cores` folder beside Chimera. Chimera
ships no cores and downloads nothing. The same package is built for Chimera
upstream and for Chimera CSX 1.6.0.

The guest is one `core.wbx` at guest ABI 1, the ABI both frontends run. It was
run through Chimera CSX 1.6.0's own sandbox host as well as miniBox's current
one, with the same frame digests; the newer host is the more forgiving of the
two, so the older one is the test that matters. The same package also ran
through Chimera upstream's `nightly-2026-11-23` engine, from a project of the
synthetic set.

## Building and testing

[docs/BUILDING.md](docs/BUILDING.md) has the commands. In short:

```sh
export MINIBOX_DIR=<chimera-common-minibox>
waterbox/run-gate.sh
```

The test script builds both flavors and compares the native reference with
the sandbox frame by frame, then saves and loads the machine around every
frame and carries one state into a new sandbox. Without a real rom set it uses
a synthetic Pac-Man set, which proves the two builds agree and does not claim
the game plays.

## Licence

This repository's integration is MIT. MAME 2003-Plus is under the classic MAME
Non-Commercial license; the package is therefore non-commercial, and
`waterbox/package-licenses.json` names every component and its terms.
