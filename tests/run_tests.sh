#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Deviant's tests: the whole app in fm1-base's simulator (app/tests/basic.txt: transport, pages, engines, keys,
# saving, MIDI), the manual's screenshots (app/tests/screens.txt), and the update path against Deviant's package when
# one is built (./build.sh first). Screenshots and sound in app/build/host. fm1-base's own tests: base/tests/run_tests.sh.
#   tests/run_tests.sh
set -u
cd "$(dirname "$0")/.."
CC="${CC:-cc}"
PY="${PYTHON:-python3}"
B=app/build
OUT=$B/tests
FAIL=0
mkdir -p "$OUT"
run() {
    name="$1"; shift
    if "$@" > "$OUT/$name.log" 2>&1 && ! grep -q '^FAIL\|  FAIL' "$OUT/$name.log"; then
        echo "  ok   $name"
    else
        echo "  FAIL $name (see $OUT/$name.log)"
        grep 'FAIL' "$OUT/$name.log" | head -10 | sed 's/^/       /'
        tail -5 "$OUT/$name.log" | sed 's/^/       /'
        FAIL=1
    fi
}
run host-build sh build.sh --host
run host-basic $B/host/deviant_host app/tests/basic.txt $B/host
run host-midi $B/host/deviant_host app/tests/midi.txt $B/host
run host-lfo $B/host/deviant_host app/tests/lfo.txt $B/host
run host-cyc $B/host/deviant_host app/tests/cyc.txt $B/host
run host-patterns $B/host/deviant_host app/tests/patterns.txt $B/host
run host-poly $B/host/deviant_host app/tests/poly.txt $B/host
run host-speaker $PY tests/speaker_test.py $B/host/deviant_host $OUT/speaker
run host-screens $B/host/deviant_host app/tests/screens.txt app/docs/img
if [ -f $B/deviant.fwsc ]; then
    run ota-entry sh -c "$CC -w -o $OUT/ota_test base/tests/ota_test.c && $OUT/ota_test $B/deviant.fwsc"
    run update-loader sh -c "head -c 100000 $B/deviant.bin > $OUT/old_app.bin && \
        $PY base/tools/fm1pkg_make.py $OUT/old_app.bin $B/loader/ota.bin $OUT/old.fwsc >/dev/null && \
        $CC -w -o $OUT/ldr_test base/tests/ldr_test.c && $OUT/ldr_test $OUT/old.fwsc $B/deviant.fwsc"
else
    echo "  skip update path (no $B/deviant.fwsc: ./build.sh)"
fi
exit $FAIL
