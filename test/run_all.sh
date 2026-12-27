#!/bin/sh
# Every test, side by side. No console and no game file needed. The launcher's need its payload
# (make -C src) and Dear ImGui (tools/get_deps.sh).
cd "$(dirname "$0")/.." || exit 1
T=$(mktemp -d) || exit 1
trap 'rm -rf "$T"' EXIT
c_test() {
    clang -std=gnu11 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined \
        -fno-sanitize-recover=all -Itest/stub "test/core/test_$1.c" -o "$T/$1" -lm && "$T/$1"
}
# the real core in a made-up game: the PS5's processor, which Rosetta stands in for on a newer Mac
L=${LLVM:-/opt/homebrew/opt/llvm@18/bin} D=${LLD:-/opt/homebrew/opt/lld/bin/ld.lld}
mkdir "$T/image"
game_test() {
    clang -arch x86_64 -std=gnu11 -Wall -Wextra -Werror -O2 -g -I"$T/image" test/core/test_game.c -o "$T/game" || return 1
    for k in 0 1 2 3; do
        { PART=$k/4 "$T/game" >"$T/part$k" 2>&1; echo $? >"$T/end$k"; } &
    done
    wait
    cat "$T"/part?
    awk '/ rows on / { r += $1; p += $4 } END { print r, "rows on", p, "pages in all"; exit r < 3000 || p < 200 }' "$T"/part? || return 1
    # a function that none of the parts called
    if cat "$T"/part? | grep 'not tried' | sort | uniq -c | grep '^ *4 '; then
        echo "FAIL: functions nobody tried"
        return 1
    fi
    [ "$(sort -u "$T"/end?)" = 0 ]
}
# The mods, in a made-up game, and in 1.32 itself when RDR2_EBOOT is your own decrypted eboot.bin. Rosetta
# stops now and then with an assertion of its own when code is changed; only then it is tried again.
files_test() {
    real=
    clang -arch x86_64 -std=gnu11 -Wall -Wextra -Werror -Wno-unused-function -O1 -g -I"$T/image" test/core/test_files.c -o "$T/$1" || return 1
    if [ "$1" = realfiles ]; then
        mkdir "$T/real" && python3 test/real_image.py "$RDR2_EBOOT" "$T/real" || return 1
        real=$T/real
    fi
    for k in 1 2 3 4 5 6; do
        "$T/$1" ${real:+"$real"} >"$T/$1.out" 2>&1
        end=$?
        grep -q 'handle_jit_breakpoint' "$T/$1.out" || break
    done
    cat "$T/$1.out"
    return $end
}
# the code that keeps the frames in order, run as it is with a made-up graphics chip
order_test() {
    clang -arch x86_64 -std=gnu11 -Wall -Wextra -Werror -O1 -g test/core/test_order.c -o "$T/order" && "$T/order"
}
# src/room_image.h is what core/room.c makes
room_test() {
    python3 tools/embed_core.py --room "$L/clang" "$D" "$T/image/room_image.h" && cmp "$T/image/room_image.h" src/room_image.h &&
        echo "1/1 checks passed"
}
# the payload's start code, out of the finished file, on every 14.xx firmware
firmware_test() {
    clang -arch x86_64 -std=gnu11 -Wall -Wextra -Werror -O1 -g test/core/test_start.c -o "$T/firmware" &&
        "$T/firmware" src/rdr2-ps5-port.elf
}
start() { n=$1; shift; { "$@" >"$T/$n.log" 2>&1; echo $? >"$T/$n.exit"; } & }
for k in 0 1 2; do
    start "patcher$k" python3 test/part.py test/run_tests.py $k 3
done
for k in 0 1 2 3 4 5 6; do # these mostly wait for the made-up game's clock
    start "resolution$k" python3 test/part.py test/run_tests_combined.py $k 7
done
start handoff python3 test/test_handoff.py
start american env RDR2_TITLE=CUSA03041 python3 test/test_handoff.py
start eboot python3 test/test_eboot.py
start payload python3 test/test_payload.py
start firmware firmware_test
start feel c_test feel
start haptic c_test haptic
start words c_test words
start keep c_test keep
start stats c_test stats
start pads c_test pads
start pictures c_test pictures
start ptwalk c_test ptwalk
start xomguard c_test xomguard
start order order_test
start room c_test room
start roomcode room_test
if [ -n "$RDR2_EBOOT" ]; then # the same in the game's own memory code
    for k in 0 1 2; do start "realroom$k" "${PYTHON:-python3}" test/real_room.py "$RDR2_EBOOT" $k; done
fi
if python3 tools/embed_core.py "$L/clang" "$D" "$T/image/core_image.h" >"$T/image/log"; then
    start game game_test
    start files files_test files
    [ -z "$RDR2_EBOOT" ] || start realfiles files_test realfiles
else
    echo 1 >"$T/game.exit"
    cp "$T/image/log" "$T/game.log"
fi
start launcher make -s -j4 -C launcher test
wait
bad=0
for e in "$T"/*.exit; do
    n=$(basename "$e" .exit)
    if [ "$(cat "$e")" = 0 ]; then
        echo "ok    $n: $(grep 'checks passed' "$T/$n.log" | paste -sd , -)"
    else
        bad=1
        echo "FAILED $n"
        grep -E 'FAIL|rror|passed' "$T/$n.log" | head -20
    fi
done
exit $bad
