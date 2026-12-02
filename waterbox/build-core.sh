#!/bin/sh
# Builds this core for one flavor, from the MAME 2003-Plus archive build-m2k.sh
# made:
#
#   native: build/native/run-native (the reference: the exports and the driver
#           linked for the host)
#   guest:  waterbox/bin/core.wbx (the exports and the driver in miniBox's
#           sandbox) and waterbox/bin/run-wbx (the host that runs it)
#
# usage: build-core.sh native|guest [-m <miniBox dir>] [-j N]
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
m2k="$root/build/m2k-$flavor/tree"
obj="$root/build/$flavor"
mkdir -p "$obj"

sh "$here/build-m2k.sh" "$flavor" -m "$mb" -j "$jobs" >/dev/null
lib="$m2k/mame2003_plus_libretro.so"

inc="-I$here -I$m2k/src -I$m2k/src/libretro-common/include -I$m2k/src/mame2003"

case "$flavor" in
	native)
		cc="g++"
		flags="-O2 -DCHIMERA_CORE"
		shim="-I$here/native-shim"
		;;
	guest)
		sr="$mb/build/meson-cpp/guest-sysroot"
		gccver="$(gcc -dumpfullversion)"
		guestflags="-specs=$sr/lib/musl-gcc.specs -fvisibility=hidden -mcmodel=large -mstack-protector-guard=global -fno-stack-protector -fno-pic -fno-pie -fcf-protection=none"
		cc="g++ $guestflags -nostdinc++ -I$sr/include/c++/$gccver -I$sr/include/c++/$gccver/x86_64-linux-musl"
		flags="-O2 -DCHIMERA_CORE"
		shim="-I$mb/extern/emulibc"
		;;
esac
guestinc="-I$mb/source/guest/include -I$mb/extern/jsmn"

# The panel the package declares, as the core compiles it in (m2k-driver.cpp).
python3 "$here/gen-panel.py" --check >/dev/null 2>&1 || python3 "$here/gen-panel.py"

compile() { # <source> <object> [extra flags]
	# shellcheck disable=SC2086
	$cc $flags $inc $shim $guestinc "$@" -c
}

# shellcheck disable=SC2086
compile "$here/m2k-driver.cpp" -o "$obj/m2k-driver.o"
# shellcheck disable=SC2086
compile "$here/wbx-entry.cpp" -o "$obj/wbx-entry.o"

case "$flavor" in
	native)
		# shellcheck disable=SC2086
		gcc -O2 -I"$here" -I"$here/native-shim" -c "$here/run-native.c" -o "$obj/run-native.o"
		# shellcheck disable=SC2086
		g++ -o "$obj/run-native" "$obj/m2k-driver.o" "$obj/wbx-entry.o" "$obj/run-native.o" \
			"$lib" -lpthread -ldl -lutil -lm
		echo "built $obj/run-native"
		;;
	guest)
		# shellcheck disable=SC2086
		compile "$here/guest-syscalls.cpp" -o "$obj/guest-syscalls.o"
		mkdir -p "$here/bin"
		# shellcheck disable=SC2086
		g++ -specs "$sr/lib/musl-gcc.specs" -mcmodel=large -fno-pic -fno-pie \
			-static -no-pie -Wl,--eh-frame-hdr,-O2,--no-relax,-z,stack-size=8388608 -T "$mb/source/guest/linkscript.T" \
			-Wl,-u,pthread_once -Wl,-u,pthread_cond_wait -Wl,-u,pthread_cond_broadcast -Wl,-u,pthread_key_create \
			-o "$here/bin/core.wbx" "$obj/m2k-driver.o" "$obj/wbx-entry.o" "$obj/guest-syscalls.o" \
			"$mb/build/meson-cpp/source/guest/cxxglue.c.o" "$mb/build/meson-cpp/source/guest/emulibc.c.o" \
			"$lib" -L"$sr/lib" -lstdc++ -lgcc -lgcc_eh -lc -lm
		# where the code reads its thread pointer, listed in the image
		python3 "$mb/source/guest/wbx-tp-rewrite.py" "$here/bin/core.wbx"
		sh "$mb/source/guest/check-wbx.sh" "$here/bin/core.wbx"
		mbhost="$mb/build/meson-linux/source/host"
		gcc -O2 -Wall -I"$mb/source/host" -I"$here" -o "$here/bin/run-wbx" "$here/run-wbx.c" \
			"$mbhost/libminiboxhost.so" -Wl,-rpath,"$mbhost"
		echo "built $here/bin/core.wbx $here/bin/run-wbx"
		;;
esac
