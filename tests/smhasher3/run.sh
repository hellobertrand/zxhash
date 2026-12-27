#!/bin/bash
# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois and contributors.
#
# Runs SMHasher3 on zxhash. Downloads and builds it under build-smhasher/, which git ignores.
#   tests/smhasher3/run.sh                        every variant, all tests but speed, with --extra
#   tests/smhasher3/run.sh zxhash-64 zxhash-32    these variants only
#   ARGS="--test=Zeroes" tests/smhasher3/run.sh   other SMHasher3 options
#   PARALLEL=2 tests/smhasher3/run.sh             variants run at the same time (default 3)
# Logs: build-smhasher/logs/. Exit code 1 if a test failed.
set -euo pipefail

REV=45f870d # revision the published results come from
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
WORK=$ROOT/build-smhasher
SRC=$WORK/smhasher3
[ $# -gt 0 ] || set -- zxhash-64 zxhash-32 zxhash-128 zxhash-128.hi zxhash-64.pad zxhash-128.pad \
    zxhash-64.mid zxhash-128.mid

mkdir -p "$WORK/logs"
[ -d "$SRC" ] || git clone -q https://gitlab.com/fwojcik/smhasher3.git "$SRC"
[ "$(git -C "$SRC" rev-parse --short=7 HEAD)" = "$REV" ] || git -C "$SRC" checkout -q "$REV"

cp "$ROOT/tests/smhasher3/zxhash.cpp" "$ROOT/src/lib/zxhash.h" "$SRC/hashes/"
if ! grep -q 'hashes/zxhash.cpp' "$SRC/hashes/Hashsrc.cmake"; then
    awk '{ print } /hashes\/x17.cpp/ { print "  hashes/zxhash.cpp" }' \
        "$SRC/hashes/Hashsrc.cmake" > "$WORK/list"
    cp "$WORK/list" "$SRC/hashes/Hashsrc.cmake"
fi

cmake -S "$SRC" -B "$WORK/build" -DCMAKE_BUILD_TYPE=Release > "$WORK/logs/cmake.txt" 2>&1 ||
    { tail -30 "$WORK/logs/cmake.txt"; exit 1; }
cmake --build "$WORK/build" --parallel "${JOBS:-4}" > "$WORK/logs/build.txt" 2>&1 ||
    { tail -30 "$WORK/logs/build.txt"; exit 1; }

cd "$WORK/build"
export ARGS="${ARGS:---test=All --extra --notest=Speed,SpeedSmall,SpeedBulk,Hashmap}"
# shellcheck disable=SC2016 # expanded by the inner shell; ARGS is split on purpose
printf '%s\n' "$@" | xargs -P "${PARALLEL:-3}" -I{} sh -c \
    './SMHasher3 $ARGS --force-summary "$1" > "../logs/$1.txt" 2>&1 || true' _ {}

rc=0
for h in "$@"; do
    line=$(grep -a 'Overall result' "$WORK/logs/$h.txt" || echo "no result, see the log")
    printf '%-16s %s\n' "$h" "$line"
    case $line in *"result: pass"*) ;; *) rc=1 ;; esac
done
exit $rc
