#!/bin/sh
# Prints frames per second for both builds, a game at a time.
#
# The harness runs as fast as the machine allows: there is no throttle and no
# host clock in the guest, so this measures emulation work, not a video mode.
# The first frame and the machine's startup are included.
#
# usage: tests/speed.sh [frames] [game...]
#   frames defaults to 3000; games default to the list below, run only where
#   tests/roms-local has the rom set.
set -eu
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/.." && pwd)"
frames="${1:-3000}"
[ $# -gt 0 ] && shift
games="${*:-pacman outrun nbajam biofreak primrage}"
mb="${MINIBOX_DIR:-}"
if [ -z "$mb" ]; then
	for candidate in "$root/../chimera-common-minibox" "$root/../chimera/extern/chimera-common-minibox" "$root/../chimera-csx/extern/chimera-common-minibox"; do
		[ -d "$candidate" ] && { mb="$candidate"; break; }
	done
fi
[ -n "$mb" ] && [ -d "$mb" ] || { echo "miniBox not found; set MINIBOX_DIR" >&2; exit 1; }
native="$root/build/native/run-native"
runwbx="$root/waterbox/bin/run-wbx"
wbx="$root/waterbox/bin/core.wbx"
[ -x "$native" ] && [ -x "$runwbx" ] && [ -f "$wbx" ] || {
	echo "build both flavors first: waterbox/build-core.sh native && waterbox/build-core.sh guest" >&2
	exit 1
}
work="$root/tests/work/speed"
rm -rf "$work"
mkdir -p "$work"
roms="$root/tests/roms-local"
[ -d "$roms" ] || { echo "no $roms" >&2; exit 1; }
cp "$roms"/*.zip "$work/" 2>/dev/null || true
for d in "$roms"/*/; do [ -d "$d" ] && cp "$d"/*.chd "$work/" 2>/dev/null || true; done

printf '%-12s %10s %10s\n' game native guest
for g in $games; do
	[ -f "$work/$g.zip" ] || continue
	python3 - "$work" "$g.zip" <<'PY'
import json, sys
json.dump({"game": [sys.argv[2]]}, open(sys.argv[1] + "/slots", "w"))
json.dump({}, open(sys.argv[1] + "/settings", "w"))
PY
	start=$(date +%s%N)
	"$native" "$work" --frames "$frames" --report "$frames" >/dev/null 2>&1
	stop=$(date +%s%N)
	n=$(awk -v a="$start" -v b="$stop" -v f="$frames" 'BEGIN { printf "%.1f", f * 1e9 / (b - a) }')
	start=$(date +%s%N)
	"$runwbx" "$wbx" "$work" --frames "$frames" --report "$frames" >/dev/null 2>&1
	stop=$(date +%s%N)
	w=$(awk -v a="$start" -v b="$stop" -v f="$frames" 'BEGIN { printf "%.1f", f * 1e9 / (b - a) }')
	printf '%-12s %10s %10s\n' "$g" "$n" "$w"
done
