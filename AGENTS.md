# AGENTS.md - MAME 2003-Plus arcade core for Chimera

This repository builds the arcade machines of MAME 2003-Plus as a sandboxed
guest for [Chimera](https://github.com/ToolAssisted-run/chimera), a frontend
for tool-assisted speedruns. MAME 2003-Plus is a libretro core: its emulator
and a small frontend contract are one library. `waterbox/` supplies that
contract (a log, a directory, a settings map, a picture, a sound card and a
joypad) and Chimera's guest ABI over it. The result is one file,
`mame2003plus.chimeraCore`: the guest binary `core.wbx` plus the declarations
Chimera reads.

MAME 2003-Plus is **not forked**: `extern/mame2003-plus` is upstream at a
pinned commit, and every change is a numbered patch in `patches/`.

## Layout

- `extern/mame2003-plus/` - upstream MAME 2003-Plus at a pinned commit
  (submodule). Never commit in it, never build in it.
- `patches/` - numbered patches against `extern/mame2003-plus`.
- `waterbox/m2k-driver.cpp` - the libretro frontend and this core's driver:
  the game, the panel, the picture, the sound, the memory domains.
- `waterbox/m2k-driver.h` - the driver's own interface.
- `waterbox/wbx-entry.cpp` - the exports Chimera calls, over the driver.
- `waterbox/panel.txt` - the panel, one control a line. `waterbox/gen-panel.py`
  GENERATES `panel-list.inc` (what the driver compiles in), `waterbox.config`
  and `default_keybinds.json` from it. Do not edit those three by hand.
- `waterbox/file_slots.json` - what the project wizard asks for.
- `waterbox/languages/` - the texts a person reads.
- `waterbox/package-licenses.json` - the terms of every component.
- `waterbox/run-native.c`, `run-wbx.c`, `gate-harness.h` - the native
  reference, the sandbox runner, and the options both take.
- `waterbox/build-m2k.sh` - builds upstream into `build/m2k-<flavor>` with its
  own Makefile; `build-core.sh` builds this core's objects and links them;
  `build-package.sh` writes the package.
- `waterbox/run-gate.sh` - the test script.
- `tests/make-synthetic-rom.py` - a Pac-Man rom set whose contents are not
  the real ROMs, for a test that needs no copyrighted file.
- `tests/speed.sh` - 3000 frames in each flavor, a game at a time, for a
  frames-a-second table.
- `tests/roms-local/` - where a real rom set goes (ignored by git), with a
  folder per game for its CHD images; `tests/work/` - the test script's work
  folder (ignored).
- `build/`, `waterbox/bin/` - build output (ignored by git).

## Build and test

```sh
export MINIBOX_DIR=<path to chimera-common-minibox>
waterbox/run-gate.sh
```

The test script builds both flavors, checks that the panel files agree with
`panel.txt`, applies the patch series to a fresh copy and checks it says
"already applied" the second time, runs the native reference and the sandbox
with the same controls and diffs their digests, then saves and loads the whole
machine around every frame and carries one state into a new sandbox. It then
builds the package and checks its declarations.

A real game is named with `M2K_TEST_GAME` (a file, or a name in
`tests/roms-local`) and its other sets with `M2K_TEST_FIRMWARE` (a folder).
The main leg uses `tests/roms-local/puckman.zip` when it is there; without it
(a public runner) the synthetic set runs garbage but proves the two builds
agree. A skipped test proves nothing: say so in the report.

## Rules

- **Never commit inside `extern/mame2003-plus`.** A change to MAME 2003-Plus is
  a numbered patch (paths relative to the submodule, the form `git apply`
  takes), with its code under `CHIMERA_CORE` and a comment that says why.
  `waterbox/apply-patches.sh` must print `already applied: all <n> patches`
  on a tree that has them.
- **The panel is generated.** Edit `waterbox/panel.txt` and run
  `waterbox/gen-panel.py`; the test script fails when the three generated
  files disagree with it.
- **One thread, one clock.** The guest must not spawn a thread, sleep, read
  the host clock, or write a file. MAME 2003-Plus's recompilers and its
  threaded video are pinned off for the same reason.
- **The copyright warning goes to the log.** The owner moved MAME 2003-Plus's
  copyright warning off the machine's picture and into the core log (Tools >
  Export Core Log...): the driver enables `skip_disclaimer` and patch 0007
  writes the same text at warning level. This is a deliberate exception to the
  licence's wish that the startup information screens stay; the text is still
  shown. Do not skip the game problem warnings (`skip_warnings`).
- **No ROM, BIOS or disc image is committed or uploaded.** The synthetic set
  in `tests/` is generated from a fixed pattern and is not a game.
- **A test is seen to fail once.** Break the thing on purpose and watch the
  leg go red before trusting it.
- **Write in plain language**, in commits, documents and comments. Prose
  files are ASCII.
- **Commits**: `type(scope): what changed`, a short body with what changed,
  why and how it was tested. Stage paths by name.
- **Publishing is the owner's to decide.** This repository describes how to
  build and test; it does not publish anything by itself.
