#!/bin/bash
# Plays one recorded mission and compares every rewritten function with the original while it runs.
#
#   scripts/tests/port_check.sh PROGRAM GAME_DIR SCRIPT WORK_DIR [PLAYER_FILE] [MODE]
#
# SCRIPT is a name in tests/saves/scripts without ".txt"; PLAYER_FILE a Profiles file in which the mission is open (default: a new
# player). MODE is check (default), native or original. The counts of each function are in WORK_DIR/report. Without a window, a graphics
# card or sound. HGN_HEAP_FILL=ff, 00 or 41 fills new memory with that byte: compare with each, because the original reads values that it
# never set. A mission then need not end as recorded, but no function may differ. Exit status: 0 the script ended and no function differed.
set -u
program=$(realpath "$1") game=$(realpath "$2") script=$3 work=$(realpath -m "$4") player=${5:--} mode=${6:-check}
[ ! -e "$work/data" ] || { echo "port_check: $work already holds a player; choose an empty folder" >&2; exit 1; }
here=$(cd "$(dirname "$0")/../.." && pwd)
mkdir -p "$work/config/hooligans-native" "$work/data/hooligans-native/saves"
[ "$player" = - ] || cp "$player" "$work/data/hooligans-native/saves/Profiles"
printf '[gameplay]\nskip_intro=true\n' > "$work/config/hooligans-native/config.ini"
export XDG_CONFIG_HOME=$work/config XDG_DATA_HOME=$work/data XDG_CACHE_HOME=$work/cache XDG_STATE_HOME=$work/state SDL_AUDIODRIVER=dummy
export HGN_PORT=$mode HGN_PORT_REPORT=$work/report
[ "$mode" = check ] && export HGN_SCRIPT_PATIENCE=10 # the first calls of every function run twice, which takes long on a busy computer
timeout "${HGN_TIMEOUT:-1800}" "$program" --skip-launcher --headless --resolution 800x600 --game-dir "$game" --script "$here/tests/saves/scripts/$script.txt" --output "$work" > "$work/log" 2>&1
status=$?
grep -oE 'frame [0-9]+ \|.* random [0-9]+' "$work/log" | head -2
grep -E 'rewritten functions|differs|raised a fault' "$work/log" | head -20
[ $status = 0 ] && echo "PASS $script ($mode)" || echo "FAIL $script ($mode): status $status, see $work/log"
exit $status
