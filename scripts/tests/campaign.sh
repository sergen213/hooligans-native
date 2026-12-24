#!/bin/bash
# Plays the first missions to victory with one new player and compares the end of each with the recorded one.
#
#   scripts/tests/campaign.sh PROGRAM GAME_DIR [WORK_DIR]
#
# Runs without a window, a graphics card or sound. The game is stopped for every order, so each run must end at exactly the same step
# with the same random number. Exit status: 0 all are identical, 1 otherwise.
set -u
program=$(realpath "$1") game=$(realpath "$2") work=$(realpath -m "${3:-$(mktemp -d)}") # absolute: relative XDG folders are ignored, and the user's own would be used
[ ! -e "$work/data" ] || { echo "campaign: $work already holds a player; choose an empty folder" >&2; exit 1; }
here=$(cd "$(dirname "$0")/../.." && pwd)
mkdir -p "$work/config/hooligans-native"
printf '[gameplay]\nskip_intro=true\n%s' "${HGN_EXTRA_CONFIG:-}" > "$work/config/hooligans-native/config.ini"
export XDG_CONFIG_HOME=$work/config XDG_DATA_HOME=$work/data XDG_CACHE_HOME=$work/cache XDG_STATE_HOME=$work/state SDL_AUDIODRIVER=dummy
result=0
while read -r script frame random; do
    log=$work/$script.log
    timeout 900 "$program" --skip-launcher --headless --resolution 800x600 --game-dir "$game" --script "$here/tests/saves/scripts/$script.txt" --output "$work" > "$log" 2>&1
    status=$?
    if [ $status = 0 ] && grep -qE "script: .*frame $frame \|.* random $random " "$log"; then echo "PASS $script: step $frame, random $random"
    else echo "FAIL $script: status $status, expected step $frame and random $random, got: $(grep -oE 'frame [0-9]+ \|.* random [0-9]+' "$log" | tail -1) $(grep -m1 error "$log")"; result=1; break; fi
done <<'LIST'
victory 2699 7868536
victory2 9282 7590903
victory3 11333 13701084
victory4 33003 13150746
victory5 27565 6977441
LIST
exit $result
