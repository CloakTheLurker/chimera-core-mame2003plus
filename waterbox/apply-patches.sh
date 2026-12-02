#!/bin/sh
# Applies this repository's numbered patches to a MAME 2003-Plus source tree.
#
# A patch is all-or-nothing: a clean tree gets the whole series, and a tree
# already carrying it says so. Do not try to detect them one by one - a
# neighbour moving its lines makes a single patch's reverse check fail.
#
# usage: apply-patches.sh [<tree>]   (default: extern/mame2003-plus)
set -eu
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/.." && pwd)"
tree="${1:-$root/extern/mame2003-plus}"
n=0
last=""
for patch in "$root"/patches/*.patch; do
	[ -f "$patch" ] || continue
	n=$((n + 1))
	last="$patch"
done
# A later patch may touch a file an earlier one touched, so not every patch
# reverse-applies on a tree carrying the whole series. The last one is the
# marker: it is on top, and a clean tree does not have it.
if [ "$n" -gt 0 ] && git -C "$tree" apply --reverse --check "$last" >/dev/null 2>&1; then
	echo "already applied: all $n patches"
	exit 0
fi
applied=0
for patch in "$root"/patches/*.patch; do
	[ -f "$patch" ] || continue
	if git -C "$tree" apply --reverse --check "$patch" >/dev/null 2>&1; then
		applied=$((applied + 1))
	fi
done
if [ "$applied" -ne 0 ]; then
	echo "the tree carries $applied of $n patches but not the last; a dirty tree is taken to have them all" >&2
	exit 1
fi
for patch in "$root"/patches/*.patch; do
	[ -f "$patch" ] || continue
	echo "applying $(basename "$patch")"
	git -C "$tree" apply "$patch"
done
echo "applied: all $n patches"
