/* chimera: libretro-common's VFS names the kernel's fallocate flags. The
 * guest sysroot carries musl and no kernel headers; the values are the
 * kernel's, and this core never asks for the VFS (its environment says no),
 * so the declarations only have to compile. */
#pragma once
#define FALLOC_FL_KEEP_SIZE 0x01
#define FALLOC_FL_PUNCH_HOLE 0x02
#define FALLOC_FL_NO_HIDE_STALE 0x04
#define FALLOC_FL_COLLAPSE_RANGE 0x08
#define FALLOC_FL_ZERO_RANGE 0x10
#define FALLOC_FL_INSERT_RANGE 0x20
#define FALLOC_FL_UNSHARE_RANGE 0x40
