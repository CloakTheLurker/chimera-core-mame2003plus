# Building

## What is needed

- Linux x86_64, gcc and g++, make, python3, git, unzip.
- miniBox, the sandbox and its guest toolchain:
  `ToolAssisted-run/chimera-common-minibox`, at a checkout whose
  `build/meson-cpp/guest-sysroot` was built AT ITS OWN PATH. The specs file
  the toolchain writes names absolute paths, so a sysroot built somewhere
  else cannot be moved. The submodule inside an older Chimera checkout is
  often built under another path; build miniBox in its own checkout and pass
  it with `MINIBOX_DIR`.

      mb=<your chimera-common-minibox>
      meson setup "$mb/build/meson-cpp" "$mb" -Dguest_cpp=true
      meson compile -C "$mb/build/meson-cpp" musl-gcc emulibc.c.o cxxglue.c.o

- Chimera, only for the package contract tests and the window test.

## Sources

`extern/mame2003-plus` is a submodule at the pinned commit. `patches/` holds
three small changes:

1. a game's read of an input port is noted, which is how a lag frame is told
   from a frame the game read a control in;
2. the sandbox root joins with one separator, so a bare rom's `//name` finds
   the mounted `name`;
3. a static archive carries libretro-common, which RetroArch supplies itself
   when it links a core in.

`waterbox/apply-patches.sh` applies them all or none, and says when they are
already there. The build works on a copy of the pinned commit under `build/`,
so the submodule is never dirtied.

## The two builds

```sh
export MINIBOX_DIR=<chimera-common-minibox>
waterbox/build-core.sh native -m "$MINIBOX_DIR"   # build/native/run-native
waterbox/build-core.sh guest  -m "$MINIBOX_DIR"   # waterbox/bin/core.wbx + run-wbx
```

The first build compiles MAME 2003-Plus from nothing with the guest toolchain
(about 1,800 source files); later builds use make and compile only what
changed. The archive and its objects live in `build/m2k-<flavor>/tree`.

## The package

```sh
waterbox/build-package.sh -m "$MINIBOX_DIR" -r <chimera checkout>
```

writes `mame2003plus.chimeraCore` into `<chimera>/build/Cores`. `-o <dir>`
writes it elsewhere. The package is one deterministic zip: sorted entries,
fixed timestamps, fixed compression. Its SHA-1 is the core's identity.

## Tests

```sh
export MINIBOX_DIR=<chimera-common-minibox>
waterbox/run-gate.sh
```

Names a real game with `M2K_TEST_GAME` and its other sets with
`M2K_TEST_FIRMWARE`. The main machine leg uses
`tests/roms-local/puckman.zip` when it is there. Without it (a public runner)
the script uses `tests/make-synthetic-rom.py`, whose Pac-Man set has the file
names and sizes MAME expects and contents that are not the real ROMs: MAME
loads it with checksum warnings and runs garbage. That proves the native
reference and the sandbox are the same machine; it does not prove Pac-Man
plays.

With rom sets in `tests/roms-local/` the script also runs ten of them in both
flavors: pacman, puckman, cclimber, centiped, commando, outrun, nemesis, 1941,
nbajam and biofreak (a CHD). A CHD is read from the folder root, as a project's
disc slot mounts it. It also changes two of Pac-Man's dip switches, drives a
trackball (Centipede), a spinner (Tempest) and an analog handlebar (Paperboy)
through their axes, plays Lethal Justice with a light gun, drives OutRun after
its coin/wheel/start sequence, and writes NBA Jam's NVRAM out, puts it back and
compares the round trip.

`tests/speed.sh [frames] [game...]` prints frames a second for both flavors;
without arguments it measures pacman, outrun, nbajam, biofreak and primrage
for 3000 frames.

Chimera's own contract tests run when a built test runner is found:

```sh
CHIMERA_CORES_DIR=<folder with the package> \
  LD_LIBRARY_PATH=<chimera>/build/dll:<chimera>/build \
  mono <chimera>/build/tests/Chimera.Tests.Client.Common.exe \
  --filter "FullyQualifiedName~InstalledCorePackagesTests|FullyQualifiedName~MnemonicUniquenessTests"
```

## Windows

The guest is one file for Linux and Windows. The package is built on Linux;
the same `core.wbx` runs under Chimera's Windows host. The core reads no host
clock, opens no thread and writes no file, which is what makes that true.

## Troubleshooting

- **`stdio.h: No such file or directory` from the guest compiler**: the
  toolchain's specs name another machine's path. Build miniBox at the path you
  are using, or pass that one with `MINIBOX_DIR`.
- **A missing libretro-common symbol at link time**: the archive was built
  without `CHIMERA_CORE=1`; patch 0003 is what asks the Makefile for those
  files.
- **The first frames are black, then the game's title screen**: MAME
  2003-Plus's copyright warning is in the core log (Tools > Export Core Log...)
  rather than over the picture (patch 0007); the owner asked for that. The text
  is there at warning level once the machine starts.
- **A set will not load**: the error says the rom set is incomplete, and the
  core log says `NOT FOUND` for each missing file. The zip is incomplete; a
  complete MAME 2003-Plus set for the machine is required. (The driver logs
  every level, errors included, so the file names are in the core log.)
- **A game does not start**: its rom set must be named after the MAME machine
  (`puckman.zip`), and a clone's parent or a board's BIOS set goes in the
  firmware slot.
