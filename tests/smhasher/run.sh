#!/bin/bash
# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois and contributors.
#
# Runs rurban's SMHasher on zxhash. Downloads and builds it under build-smhasher/, which git ignores.
#   tests/smhasher/run.sh                       zxhash64, zxhash32 and zxhash128, --test=All,BIC
#   tests/smhasher/run.sh zxhash64              this one only
#   ARGS="--test=Zeroes" tests/smhasher/run.sh  other SMHasher options
#   PARALLEL=1 tests/smhasher/run.sh            hashes run at the same time (default 3)
# All includes speed tests: ignore their figures unless PARALLEL=1 on an idle machine.
# Hashmap is not counted as a failure: it is a speed test, see docs/quality/README.md.
# Logs: build-smhasher/logs-rurban/. Exit code 1 if a test failed.
set -euo pipefail

REV=857c81fb5291a9f2d7e20304f92d7f0b4898ef3e # revision the published results come from
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
WORK=$ROOT/build-smhasher
SRC=$WORK/rurban
LOGS=$WORK/logs-rurban
[ $# -gt 0 ] || set -- zxhash64 zxhash32 zxhash128

mkdir -p "$LOGS"
[ -d "$SRC" ] || git clone -q https://github.com/rurban/smhasher.git "$SRC"
[ "$(git -C "$SRC" rev-parse HEAD)" = "$REV" ] || git -C "$SRC" checkout -q "$REV"
git -C "$SRC" submodule -q update --init

cp "$ROOT/tests/smhasher/zxhash_test.h" "$ROOT/src/lib/zxhash.h" "$SRC/"
if ! grep -q zxhash_test.h "$SRC/Hashes.h"; then
    echo '#include "zxhash_test.h"' >> "$SRC/Hashes.h"
fi
if ! grep -q zxhash64_test "$SRC/main.cpp"; then
    awk '/^\{ rapidhash_test,/ {
        print "{ zxhash64_test,  64,  0xBE01DCB7, \"zxhash64\",  \"zxh64\",  GOOD, {}},"
        print "{ zxhash32_test,  32,  0x5F493F1B, \"zxhash32\",  \"zxh32\",  GOOD, {}},"
        print "{ zxhash128_test, 128, 0x0C30A1EE, \"zxhash128\", \"zxh128\", GOOD, {}},"
    } { print }' "$SRC/main.cpp" > "$WORK/main"
    cp "$WORK/main" "$SRC/main.cpp"
fi

cmake -S "$SRC" -B "$WORK/build-rurban" -DCMAKE_BUILD_TYPE=Release > "$LOGS/cmake.txt" 2>&1 ||
    { tail -30 "$LOGS/cmake.txt"; exit 1; }
cmake --build "$WORK/build-rurban" --target SMHasher --parallel "${JOBS:-4}" > "$LOGS/build.txt" 2>&1 ||
    { tail -30 "$LOGS/build.txt"; exit 1; }

cd "$WORK/build-rurban"
export LOGS ARGS="${ARGS:---test=All,BIC}"
# shellcheck disable=SC2016 # expanded by the inner shell; ARGS is split on purpose
printf '%s\n' "$@" | xargs -P "${PARALLEL:-3}" -I{} sh -c \
    './SMHasher $ARGS "$1" > "$LOGS/$1.txt" 2>&1 || echo "exit code $?: FAIL" >> "$LOGS/$1.txt"' _ {}

rc=0
for h in "$@"; do
    log=$LOGS/$h.txt
    if ! grep -aq 'Testing took' "$log"; then
        echo "$h: incomplete, see $log"
        rc=1
        continue
    fi
    fails=$(grep -a 'FAIL' "$log" | grep -avc 'HashMapTest' || true)
    echo "$h: $fails FAIL, $(grep -ac '!!!!!' "$log" || true) flagged (!!!!!)"
    [ "$fails" -eq 0 ] || rc=1
done
exit $rc
