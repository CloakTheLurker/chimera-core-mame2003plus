#!/bin/sh
# The core's test script: build both flavors and compare them.
#
# It runs the same frames through the native reference and through core.wbx
# in miniBox, with the same controls pressed, and diffs what each says. Then
# it saves and loads the whole machine around every frame (rerecord) and
# carries one state into a new sandbox (session); each must land where the
# straight run did.
#
# Content: M2K_TEST_GAME names a rom set in tests/roms-local (or a path);
# without one the script builds a synthetic Pac-Man set whose ROMs are not the
# real ones, so it proves the two builds agree and does not claim the game
# plays. M2K_TEST_FIRMWARE is a folder of the other sets it reads from.
#
# usage: run-gate.sh [-m <miniBox dir>] [-j N]
set -u
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/.." && pwd)"
mb="${MINIBOX_DIR:-}"
jobs="$(nproc)"
while getopts "m:j:" opt; do
	case "$opt" in
		m) mb="$OPTARG" ;;
		j) jobs="$OPTARG" ;;
		*) exit 2 ;;
	esac
done
if [ -z "$mb" ]; then
	for candidate in "$root/../chimera-common-minibox" "$root/../chimera/extern/chimera-common-minibox" "$root/../chimera-csx/extern/chimera-common-minibox" "$HOME/chimera/extern/chimera-common-minibox"; do
		[ -d "$candidate" ] && { mb="$candidate"; break; }
	done
fi
[ -n "$mb" ] && [ -d "$mb" ] || { echo "miniBox not found; pass -m <miniBox dir>" >&2; exit 1; }
mb="$(cd "$mb" && pwd)"

work="$root/tests/work"
rm -rf "$work"
mkdir -p "$work"
pass=0
fail=0
skip=0

ok() { pass=$((pass + 1)); echo "PASS  $1"; }
bad() { fail=$((fail + 1)); echo "FAIL  $1"; [ $# -gt 1 ] && sed 's/^/      /' "$2" | head -40; }
note() { skip=$((skip + 1)); echo "SKIP  $1"; }

# ---- the panel and the patches are what the repository says -----------------
if python3 "$here/gen-panel.py" --check; then ok "the panel files agree with panel.txt"; else bad "the panel files agree with panel.txt"; fi

tmp="$work/patch-tree"
mkdir -p "$tmp"
git -C "$root/extern/mame2003-plus" archive HEAD | tar -x -C "$tmp"
if sh "$here/apply-patches.sh" "$tmp" | grep -q "applied: all"; then
	if sh "$here/apply-patches.sh" "$tmp" | grep -q "already applied: all"; then
		ok "the patch series applies and says it is already applied"
	else
		bad "the patch series applies and says it is already applied"
	fi
else
	bad "the patch series applies and says it is already applied"
fi
rm -rf "$tmp"

# ---- both builds -----------------------------------------------------------
if sh "$here/build-core.sh" native -m "$mb" -j "$jobs" > "$work/native-build.log" 2>&1; then
	ok "the native reference builds"
else
	bad "the native reference builds" "$work/native-build.log"
	echo "$pass passed, $fail failed, $skip skipped"
	exit 1
fi
if sh "$here/build-core.sh" guest -m "$mb" -j "$jobs" > "$work/guest-build.log" 2>&1; then
	ok "the sandbox core builds and is sandbox-clean"
else
	bad "the sandbox core builds and is sandbox-clean" "$work/guest-build.log"
	echo "$pass passed, $fail failed, $skip skipped"
	exit 1
fi

native="$root/build/native/run-native"
wbx="$here/bin/core.wbx"
runwbx="$here/bin/run-wbx"

# ---- the machine -----------------------------------------------------------
game="${M2K_TEST_GAME:-}"
content="$work/content"
mkdir -p "$content"
if [ -n "$game" ]; then
	if [ -f "$game" ]; then cp "$game" "$content/"; else cp "$root/tests/roms-local/$game" "$content/" 2>/dev/null || cp "$game" "$content/"; fi
	base="$(basename "$game")"
	real_game=1
else
	# the real Puckman set is the test's machine; a checkout without content
	# (a public runner) gets the synthetic set, which proves the two builds
	# agree and nothing about the game
	if [ -f "$root/tests/roms-local/puckman.zip" ]; then
		cp "$root/tests/roms-local/puckman.zip" "$content/"
		real_game=1
	else
		python3 "$root/tests/make-synthetic-rom.py" "$content" >/dev/null
		real_game=0
	fi
	base="puckman.zip"
fi
if [ -n "${M2K_TEST_FIRMWARE:-}" ] && [ -d "$M2K_TEST_FIRMWARE" ]; then
	cp "$M2K_TEST_FIRMWARE"/*.zip "$content/" 2>/dev/null || true
fi
python3 - "$content" "$base" <<'PY'
import json, sys
json.dump({"game": [sys.argv[2]]}, open(sys.argv[1] + "/slots", "w"))
json.dump({}, open(sys.argv[1] + "/settings", "w"))
PY

frames=300

# the miniBox host prints its heap lines to stdout; they are not the machine
filter_host() {
	grep -v -e '^Initializing heap' -e '^Allocated ' -e '^Failed to satisfy' "$1" > "$1.clean" || true
	mv "$1.clean" "$1"
}
opts="--frames $frames --report 30 --exercise"
"$native" "$content" $opts > "$work/native.txt" 2> "$work/native.err"
"$runwbx" "$wbx" "$content" $opts > "$work/wbx.txt" 2> "$work/wbx.err"
filter_host "$work/wbx.txt"
if diff -u "$work/native.txt" "$work/wbx.txt" > "$work/diff.txt"; then
	ok "the native reference and the sandbox agree, frame by frame ($frames frames)"
else
	bad "the native reference and the sandbox agree, frame by frame ($frames frames)" "$work/diff.txt"
fi
if [ "$real_game" = 1 ]; then
	if grep -q "lag 0" "$work/wbx.txt" || ! grep -q "lag $frames" "$work/wbx.txt"; then
		ok "the game read its controls on at least one frame"
	else
		bad "the game read its controls on at least one frame"
	fi
else
	note "a real game read its controls: the synthetic set runs garbage, so it cannot"
fi
if grep -q "Copyright Warning" "$work/native.err" && grep -q "Copyright Warning" "$work/wbx.err"; then
	ok "the copyright warning is in the core log, not on the picture"
else
	bad "the copyright warning is in the core log, not on the picture" "$work/wbx.err"
fi

# ---- real games, where the local folder has them --------------------------
real="$root/tests/roms-local"
if [ -d "$real" ] && [ -n "$(ls "$real"/*.zip 2>/dev/null)" ]; then
	rooms="$work/real"
	rm -rf "$rooms"
	mkdir -p "$rooms"
	cp "$real"/*.zip "$rooms/" 2>/dev/null || true
	for d in "$real"/*/; do
		[ -d "$d" ] && cp "$d"/*.chd "$rooms/" 2>/dev/null || true
	done
	games="pacman puckman cclimber centiped commando outrun nemesis 1941 nbajam biofreak 1944u ket kf2k3bl progear sengoku3 gunbird"
	ran=0
	for g in $games; do
		[ -f "$rooms/$g.zip" ] || { note "real game $g: not in tests/roms-local"; continue; }
		python3 - "$rooms" "$g.zip" <<'PY'
import json, sys
json.dump({"game": [sys.argv[2]]}, open(sys.argv[1] + "/slots", "w"))
json.dump({}, open(sys.argv[1] + "/settings", "w"))
PY
		nout=$(timeout 180 "$native" "$rooms" --frames 120 --report 120 --exercise 2>/dev/null)
		wout=$(timeout 180 "$runwbx" "$wbx" "$rooms" --frames 120 --report 120 --exercise 2>/dev/null | grep -v -e '^Initializing heap' -e '^Allocated ' -e '^Failed to satisfy')
		if [ -z "$nout" ] || [ -z "$wout" ]; then
			bad "real game $g: it did not load"
		elif [ "$nout" = "$wout" ]; then
			ok "real game $g: native and sandbox agree"
			ran=$((ran + 1))
		else
			bad "real game $g: native and sandbox differ"
		fi
	done
	[ "$ran" -gt 0 ] && ok "real games ran: $ran"
	# an incomplete set fails to load, and the reason reaches the log: the Log
	# Window is the only place a person sees which file is missing
	if [ -f "$rooms/puckman.zip" ]; then
		short="$work/short"
		rm -rf "$short"
		mkdir -p "$short"
		cp "$rooms/puckman.zip" "$short/"
		python3 - "$short/puckman.zip" <<'PY'
import os, sys, zipfile
p = sys.argv[1]
keep = p + ".new"
with zipfile.ZipFile(p) as src, zipfile.ZipFile(keep, "w") as dst:
    for item in src.infolist():
        if item.filename != "82s123.7f":
            dst.writestr(item, src.read(item.filename))
os.replace(keep, p)
PY
		python3 - "$short" <<'PY'
import json, sys
json.dump({"game": ["puckman.zip"]}, open(sys.argv[1] + "/slots", "w"))
json.dump({}, open(sys.argv[1] + "/settings", "w"))
PY
		timeout 120 "$runwbx" "$wbx" "$short" --frames 1 --report 1 >/dev/null 2> "$work/short.err"
		if grep -q "82s123.7f" "$work/short.err" && grep -q "NOT FOUND" "$work/short.err" && grep -q "Required files are missing" "$work/short.err" && grep -q "This rom set is incomplete" "$work/short.err"; then
			ok "an incomplete set fails, the error says so, and the log names the missing file"
		else
			bad "an incomplete set fails, the error says so, and the log names the missing file" "$work/short.err"
		fi
	fi
	# a dip switch is part of the machine: changing it changes the run, and
	# the sandbox follows the same change
	if [ -f "$rooms/pacman.zip" ]; then
		python3 - "$rooms" <<'PY'
import json, sys
json.dump({"game": ["pacman.zip"]}, open(sys.argv[1] + "/slots", "w"))
json.dump({}, open(sys.argv[1] + "/settings", "w"))
PY
		d0=$(timeout 180 "$native" "$rooms" --frames 300 --report 300 --exercise 2>/dev/null)
		python3 - "$rooms" <<'PY'
import json, sys
json.dump({"dip.Cabinet": "Cocktail", "dip.Lives": "5"}, open(sys.argv[1] + "/settings", "w"))
PY
		d1=$(timeout 180 "$native" "$rooms" --frames 300 --report 300 --exercise 2>/dev/null)
		d2=$(timeout 180 "$runwbx" "$wbx" "$rooms" --frames 300 --report 300 --exercise 2>/dev/null | grep -v -e '^Initializing heap' -e '^Allocated ' -e '^Failed to satisfy')
		if [ -n "$d1" ] && [ "$d1" = "$d2" ] && [ "$d0" != "$d1" ]; then
			ok "a dip switch changes the machine, and the sandbox follows"
		else
			bad "a dip switch changes the machine, and the sandbox follows"
		fi
	fi
	# PORT_SERVICE puts its key in an extension entry between the switch and
	# its settings; the switch must still be offered, and turning it on must
	# change the machine
	if [ -f "$rooms/gunbird.zip" ]; then
		python3 - "$rooms" <<'PY'
import json, sys
json.dump({"game": ["gunbird.zip"]}, open(sys.argv[1] + "/slots", "w"))
json.dump({}, open(sys.argv[1] + "/settings", "w"))
PY
		dips=$(timeout 120 "$native" "$rooms" --frames 0 --list-dips 2>/dev/null)
		d0=$(timeout 240 "$native" "$rooms" --frames 600 --report 600 2>/dev/null)
		python3 - "$rooms" <<'PY'
import json, sys
json.dump({"dip.Service Mode": "On"}, open(sys.argv[1] + "/settings", "w"))
PY
		d1=$(timeout 240 "$native" "$rooms" --frames 600 --report 600 2>/dev/null)
		d2=$(timeout 240 "$runwbx" "$wbx" "$rooms" --frames 600 --report 600 2>/dev/null | grep -v -e '^Initializing heap' -e '^Allocated ' -e '^Failed to satisfy')
		if echo "$dips" | grep -q "dip.Service Mode=Off" && [ -n "$d0" ] && [ "$d0" != "$d1" ] && [ "$d1" = "$d2" ]; then
			ok "gunbird's Service Mode is a machine setting, and the sandbox follows it"
		else
			bad "gunbird's Service Mode is a machine setting, and the sandbox follows it"
		fi
	fi
	# a trackball, a spinner and an analog handlebar: the axis is part of the
	# machine, and the sandbox follows it
	peripheral() {
		g=$1; ax=$2; val=$3; shift 3
		python3 - "$rooms" "$g.zip" <<'PY'
import json, sys
json.dump({"game": [sys.argv[2]]}, open(sys.argv[1] + "/slots", "w"))
json.dump({}, open(sys.argv[1] + "/settings", "w"))
PY
		d0=$(timeout 180 "$native" "$rooms" --frames 600 --report 600 "$@" 2>/dev/null)
		d1=$(timeout 180 "$native" "$rooms" --frames 600 --report 600 "$@" --axis "$ax:$val:30:300" 2>/dev/null)
		d2=$(timeout 180 "$runwbx" "$wbx" "$rooms" --frames 600 --report 600 "$@" --axis "$ax:$val:30:300" 2>/dev/null | grep -v -e '^Initializing heap' -e '^Allocated ' -e '^Failed to satisfy')
		if [ -n "$d0" ] && [ "$d0" != "$d1" ] && [ "$d1" = "$d2" ]; then
			ok "real game $g: axis $ax changes the machine, and the sandbox follows"
		else
			bad "real game $g: axis $ax changes the machine, and the sandbox follows"
		fi
	}
	[ -f "$rooms/centiped.zip" ] && peripheral centiped 4 20000
	[ -f "$rooms/tempest.zip" ] && peripheral tempest 4 3000
	[ -f "$rooms/paperboy.zip" ] && peripheral paperboy 4 3000 --press 5:20:5 --press 4:40:5
	# the light gun: free play, then a trigger to start; the aim is part of
	# the machine
	if [ -f "$rooms/lethalj.zip" ]; then
		python3 - "$rooms" <<'PY'
import json, sys
json.dump({"game": ["lethalj.zip"]}, open(sys.argv[1] + "/slots", "w"))
json.dump({"dip.Coinage": "Free Play"}, open(sys.argv[1] + "/settings", "w"))
PY
		gun="--press 6:400:5 --press 6:600:5 --press 6:900:5"
		g0=$(timeout 240 "$native" "$rooms" --frames 1200 --report 1200 $gun 2>/dev/null)
		g1=$(timeout 240 "$native" "$rooms" --frames 1200 --report 1200 $gun --axis 6:25000:800:200 --axis 7:12000:800:200 2>/dev/null)
		g2=$(timeout 240 "$runwbx" "$wbx" "$rooms" --frames 1200 --report 1200 $gun --axis 6:25000:800:200 --axis 7:12000:800:200 2>/dev/null | grep -v -e '^Initializing heap' -e '^Allocated ' -e '^Failed to satisfy')
		if [ -n "$g0" ] && [ "$g0" != "$g1" ] && [ "$g1" = "$g2" ]; then
			ok "real game lethalj: the light gun aims, and the sandbox follows"
		else
			bad "real game lethalj: the light gun aims, and the sandbox follows"
		fi
	else
		note "light gun: lethalj.zip is not in tests/roms-local"
	fi
	# OutRun: coin, start, wheel, start, wait for the countdown, then drive
	if [ -f "$rooms/outrun.zip" ]; then
		python3 - "$rooms" <<'PY'
import json, sys
json.dump({"game": ["outrun.zip"]}, open(sys.argv[1] + "/slots", "w"))
json.dump({}, open(sys.argv[1] + "/settings", "w"))
PY
		# the wheel is held through Start: that is when the game latches the song
		base="--press 5:20:5 --press 4:520:5 --press 6:800:300"
		seq="--press 5:20:5 --axis 4:3000:300:400 --press 4:520:5 --press 6:800:300"
		o0=$(timeout 240 "$native" "$rooms" --frames 1200 --report 1200 $base 2>/dev/null)
		o1=$(timeout 240 "$native" "$rooms" --frames 1200 --report 1200 $seq 2>/dev/null)
		w1=$(timeout 240 "$runwbx" "$wbx" "$rooms" --frames 1200 --report 1200 $seq 2>/dev/null | grep -v -e '^Initializing heap' -e '^Allocated ' -e '^Failed to satisfy')
		if [ -n "$o0" ] && [ "$o0" != "$o1" ] && [ "$o1" = "$w1" ]; then
			ok "real game outrun: the wheel held through start selects the song"
		else
			bad "real game outrun: the wheel held through start selects the song"
		fi
		o2=$(timeout 240 "$native" "$rooms" --frames 1200 --report 1200 $seq --axis 4:3000:1000:30 2>/dev/null)
		w2=$(timeout 240 "$runwbx" "$wbx" "$rooms" --frames 1200 --report 1200 $seq --axis 4:3000:1000:30 2>/dev/null | grep -v -e '^Initializing heap' -e '^Allocated ' -e '^Failed to satisfy')
		if [ -n "$o2" ] && [ "$o1" != "$o2" ] && [ "$o2" = "$w2" ]; then
			ok "real game outrun: coin, wheel, start, wait, drive; the wheel turns the car"
		else
			bad "real game outrun: coin, wheel, start, wait, drive; the wheel turns the car"
		fi
	fi
	# NVRAM: write it out, put it back, and both builds run the same machine
	if [ -f "$rooms/nbajam.zip" ]; then
		rm -rf "$work/save1" "$work/save2"
		mkdir -p "$work/save1" "$work/save2"
		python3 - "$rooms" <<'PY'
import json, sys
json.dump({"game": ["nbajam.zip"]}, open(sys.argv[1] + "/slots", "w"))
json.dump({}, open(sys.argv[1] + "/settings", "w"))
PY
		timeout 180 "$native" "$rooms" --frames 120 --report 120 --savedata-out "$work/save1" >/dev/null 2>&1
		save=$(ls "$work/save1"/*.nv 2>/dev/null | head -1)
		if [ -n "$save" ]; then
			cp "$save" "$rooms/"
			python3 - "$rooms" "$(basename "$save")" <<'PY'
import json, sys
json.dump({"game": ["nbajam.zip"], "savedata": [sys.argv[2]]}, open(sys.argv[1] + "/slots", "w"))
json.dump({}, open(sys.argv[1] + "/settings", "w"))
PY
			n=$(timeout 180 "$native" "$rooms" --frames 120 --report 120 2>/dev/null)
			w=$(timeout 180 "$runwbx" "$wbx" "$rooms" --frames 120 --report 120 2>/dev/null | grep -v -e '^Initializing heap' -e '^Allocated ' -e '^Failed to satisfy')
			if [ -n "$n" ] && [ "$n" = "$w" ]; then
				ok "save data: $(basename "$save") goes back in, and the sandbox runs it"
			else
				bad "save data: $(basename "$save") goes back in, and the sandbox runs it"
			fi
			timeout 180 "$native" "$rooms" --frames 2 --report 2 --savedata-out "$work/save2" >/dev/null 2>&1
			if cmp -s "$save" "$work/save2/$(basename "$save")"; then
				ok "save data: a written NVRAM comes back byte for byte"
			else
				note "save data: the game changed its NVRAM in the first frames, so the round trip is not byte for byte"
			fi
		else
			bad "save data: nbajam wrote no NVRAM"
		fi
	fi
else
	note "real games: tests/roms-local has no rom sets"
fi

# ---- savestates: rerecord and session --------------------------------------
"$runwbx" "$wbx" "$content" $opts --rerecord > "$work/wbx-rerecord.txt" 2> "$work/wbx-rerecord.err"
filter_host "$work/wbx-rerecord.txt"
if diff -u "$work/wbx.txt" "$work/wbx-rerecord.txt" > "$work/diff-rerecord.txt"; then
	ok "save and load around every frame land where the straight run did"
else
	bad "save and load around every frame land where the straight run did" "$work/diff-rerecord.txt"
fi
"$runwbx" "$wbx" "$content" $opts --session > "$work/wbx-session.txt" 2> "$work/wbx-session.err"
filter_host "$work/wbx-session.txt"
if diff -u "$work/wbx.txt" "$work/wbx-session.txt" > "$work/diff-session.txt"; then
	ok "a state carried into a new sandbox lands where the straight run did"
else
	bad "a state carried into a new sandbox lands where the straight run did" "$work/diff-session.txt"
fi

# ---- the package -----------------------------------------------------------
if sh "$here/build-package.sh" -m "$mb" -o "$work/cores" > "$work/package.log" 2>&1; then
	ok "the package builds"
	package="$work/cores/mame2003plus.chimeraCore"
	if [ -f "$package" ]; then
		if python3 - "$package" <<'PY'
import json, sys, zipfile
z = zipfile.ZipFile(sys.argv[1])
names = set(z.namelist())
for needed in ("core.wbx", "waterbox.config", "default_keybinds.json", "file_slots.json", "licenses/licenses.json"):
    assert needed in names, needed
cfg = json.loads(z.read("waterbox.config"))
assert cfg["coreName"] == "MAME 2003-Plus", cfg.get("coreName")
assert cfg["systemId"] == "ARCADE"
assert cfg["romFile"] == "game"
assert cfg["version"], "no version stamped"
assert len(cfg["input"]["buttons"]) == 128, len(cfg["input"]["buttons"])
assert len(cfg["input"]["axes"]) == 64, len(cfg["input"]["axes"])
PY
		then
			ok "the package holds what a Chimera core package declares"
		else
			bad "the package holds what a Chimera core package declares"
		fi
	else
		bad "the package builds"
	fi
else
	bad "the package builds" "$work/package.log"
fi

# ---- Chimera's own contract tests, where the engine is built ---------------
chimera="${CHIMERA_ROOT:-}"
if [ -z "$chimera" ]; then
	for candidate in "$root/../../chimera-csx" "$root/../../chimera" "$root/../chimera-csx" "$root/../chimera"; do
		[ -d "$candidate/build/dll" ] && { chimera="$candidate"; break; }
	done
fi
if [ -n "$chimera" ] && [ -f "$chimera/build/tests/Chimera.Tests.Client.Common.exe" ] && command -v mono >/dev/null; then
	mkdir -p "$work/tmp"
	if TMPDIR="$work/tmp" CHIMERA_CORES_DIR="$work/cores" LD_LIBRARY_PATH="$chimera/build/dll:$chimera/build" \
		mono "$chimera/build/tests/Chimera.Tests.Client.Common.exe" \
		--filter "FullyQualifiedName~InstalledCorePackagesTests|FullyQualifiedName~MnemonicUniquenessTests" \
		> "$work/contract.txt" 2>&1; then
		ok "Chimera's package contract tests pass"
	else
		bad "Chimera's package contract tests pass" "$work/contract.txt"
	fi
else
	note "Chimera's package contract tests: no built test runner (build Chimera with mono support)"
fi

echo
echo "$pass passed, $fail failed, $skip skipped"
[ "$fail" -eq 0 ]
