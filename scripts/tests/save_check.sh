#!/bin/bash
# Saves the same moment of mission 1 with the original code and with the rewritten functions, compares the files, and lets each side load
# the save of the other. Without a window, a graphics card or sound.
#
#   scripts/tests/save_check.sh PROGRAM GAME_DIR EMPTY_WORK_DIR
#
# HGN_NATIVE_GAME_DIR is the game folder for our side, for example an imported one without the files of the program.
# HGN_COMPARE_PROGRAM is a developer build (cmake -DHGN_COMPARE=ON) for the side of the original; without it PROGRAM has to be one.
#
# Exit status: 0 the saves are equal except for the time of saving, and each side could load the save of the other and play on. The runs
# after loading are not stopped at a step, so their numbers may differ by a step or two.
set -u
program=$(realpath "$1") game=$(realpath "$2") work=$(realpath -m "$3")
[ ! -e "$work/original" ] || { echo "save_check: $work is not empty" >&2; exit 1; }
here=$(cd "$(dirname "$0")/../.." && pwd)
run() { # NAME MODE SCRIPT [NAME of the run whose saves are used]
    local o=$work/$1
    mkdir -p "$o/config/hooligans-native" "$o/data/hooligans-native"
    [ -z "${4:-}" ] || cp -R "$work/$4/data/hooligans-native/saves" "$o/data/hooligans-native/"
    printf '[gameplay]\nskip_intro=true\n' > "$o/config/hooligans-native/config.ini"
    local game=$game program=$program
    if [ "$2" = native ]; then game=${HGN_NATIVE_GAME_DIR:-$game}; else program=${HGN_COMPARE_PROGRAM:-$program}; fi
    HGN_PORT=$2 XDG_DATA_HOME=$o/data XDG_CONFIG_HOME=$o/config XDG_CACHE_HOME=$o/cache XDG_STATE_HOME=$o/state SDL_AUDIODRIVER=dummy \
        timeout 600 "$program" --skip-launcher --headless --resolution 800x600 --game-dir "$game" --script "$here/tests/saves/scripts/$3.txt" --output "$o" > "$o/log" 2>&1 ||
        { echo "FAIL $1: $(grep -m1 ' error ' "$o/log")"; exit 1; }
}
save() { ls "$work/$1"/data/hooligans-native/saves/save/*.x13; }
run original original save-exact && run native native save-exact
# Bytes 42 to 51 are the time of saving: year, month, day, day of the week, hour, minute, second, millisecond.
different=$(cmp -l "$(save original)" "$(save native)" | awk '$1 < 42 || $1 > 51' | wc -l)
if [ "$(stat -c %s "$(save original)")" != "$(stat -c %s "$(save native)")" ] || [ "$different" != 0 ]; then echo "FAIL the saves differ in $different bytes"; exit 1; fi
echo "PASS equal saves, $(stat -c %s "$(save native)") bytes"
run native-loads-original native load original && run original-loads-native original load native
for r in native-loads-original original-loads-native; do echo "$r: $(grep -oE 'frame [0-9]+ \|.*random [0-9]+' "$work/$r/log" | tail -1)"; done
echo "PASS both sides load the save of the other"
