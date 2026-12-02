#!/bin/sh
# Builds MAME 2003-Plus itself for one flavor, with its own Makefile:
#
#   native: the host's gcc, for build/native (the reference)
#   guest:  miniBox's musl toolchain, for build/guest (what goes into core.wbx)
#
# The source tree is never built in extern/: a copy of the pinned commit is
# made under build/, the numbered patches are applied to that copy, and the
# objects stay there. Rebuilding from nothing happens when the flags, the
# compiler or the pin change; otherwise make builds only what changed.
#
# usage: build-m2k.sh native|guest [-m <miniBox dir>] [-j N]
set -eu
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/.." && pwd)"
flavor="${1:?native or guest}"; shift
mb="${MINIBOX_DIR:-$HOME/chimera/extern/chimera-common-minibox}"
jobs="$(nproc)"
while getopts "m:j:" opt; do
	case "$opt" in
		m) mb="$OPTARG" ;;
		j) jobs="$OPTARG" ;;
		*) exit 2 ;;
	esac
done
case "$flavor" in
	native|guest) ;;
	*) echo "flavor is native or guest" >&2; exit 2 ;;
esac
mb="$(cd "$mb" && pwd)"
src="$root/extern/mame2003-plus"
build="$root/build/m2k-$flavor"
tree="$build/tree"
stamp="$build/inputs"

mkdir -p "$build"

how="$( {
	cat "$here/build-m2k.sh"
	gcc -dumpfullversion
	[ "$flavor" = guest ] && cat "$mb/build/meson-cpp/guest-sysroot/lib/musl-gcc.specs"
} 2>/dev/null | sha1sum | cut -c1-40)"
what="$( {
	git -C "$src" rev-parse HEAD
	cat "$root"/patches/*.patch
} 2>/dev/null | sha1sum | cut -c1-40)"

if [ -f "$stamp" ] && [ "$(sed -n 1p "$stamp")" != "$how" ]; then
	echo "the $flavor flags or toolchain changed: rebuilding MAME 2003-Plus from nothing"
	rm -rf "$build"
	mkdir -p "$build"
fi
if [ ! -d "$tree" ] || [ "$(sed -n 2p "$stamp" 2>/dev/null)" != "$what" ]; then
	rm -rf "$tree"
	mkdir -p "$tree"
	git -C "$src" archive HEAD | tar -x -C "$tree"
	printf '%s\n%s\n' "$how" "$what" > "$stamp"
fi

sh "$here/apply-patches.sh" "$tree" >/dev/null

case "$flavor" in
	native)
		guestflags=""
		cc="$build/cc"
		;;
	guest)
		sr="$mb/build/meson-cpp/guest-sysroot"
		[ -f "$sr/lib/musl-gcc.specs" ] || {
			echo "miniBox guest sysroot not found at $sr: build it (meson setup $mb/build/meson-cpp $mb -Dguest_cpp=true && ninja -C $mb/build/meson-cpp)" >&2
			exit 1
		}
		gccver="$(gcc -dumpfullversion)"
		guestflags="-specs=$sr/lib/musl-gcc.specs -I$here/guest-shim -fvisibility=hidden -mcmodel=large -mstack-protector-guard=global -fno-stack-protector -fno-pic -fno-pie -fcf-protection=none"
		cc="$build/cc"
		;;
esac

# A wrapper, not CFLAGS on the make command line: a command-line CFLAGS would
# stop the Makefile adding its own defines and include paths. The wrapper puts
# this core's flags in front of every compile and leaves the rest alone.
cat > "$cc" <<EOF
#!/bin/sh
exec gcc $guestflags -DCHIMERA_CORE "\$@"
EOF
chmod +x "$cc"

echo "building MAME 2003-Plus ($flavor) with $jobs jobs"
# -fPIC is empty: the guest links statically at a fixed address, and the host
# does not dlopen this archive. HAVE_THREADS=0 keeps every emulator thread on
# the one the sandbox schedules.
make -C "$tree" -j"$jobs" platform=unix STATIC_LINKING=1 HAVE_THREADS=0 fpic= CHIMERA_CORE=1 \
	CC="$cc" AR=ar CXX="$cc" > "$build/build.log" 2>&1 || {
		tail -40 "$build/build.log" >&2
		exit 1
	}
[ -f "$tree/mame2003_plus_libretro.so" ] || {
	echo "MAME 2003-Plus built no archive" >&2
	exit 1
}
echo "built $tree/mame2003_plus_libretro.so"
