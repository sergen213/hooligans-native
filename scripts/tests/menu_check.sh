#!/bin/bash
# Compares the first three menu pages with those of the original functions, pixel by pixel.
#
#   scripts/tests/menu_check.sh PROGRAM GAME_DIR WORK_DIR
#
# port_check.sh cannot see a fault that lies between functions, for example a button that is not painted again because a new picture got
# the address of a deleted one. Therefore the program runs with HGN_PORT=original first and then as usual, with other contents of unused
# memory too. Without a window, a graphics card or sound. Exit status: 0 all pages are equal.
set -u
program=$(realpath "$1") game=$(realpath "$2") work=$(realpath -m "$3")
[ ! -e "$work" ] || { echo "menu_check: $work exists; choose a new folder" >&2; exit 1; }
here=$(cd "$(dirname "$0")" && pwd)
failed=0
play() { # NAME MODE
    local out=$work/$1
    mkdir -p "$out/config/hooligans-native" "$out/data/hooligans-native/saves"
    printf '[gameplay]\nskip_intro=true\n' > "$out/config/hooligans-native/config.ini"
    XDG_CONFIG_HOME=$out/config XDG_DATA_HOME=$out/data XDG_CACHE_HOME=$out/cache XDG_STATE_HOME=$out/state SDL_AUDIODRIVER=dummy HGN_PORT=$2 \
        timeout "${HGN_TIMEOUT:-200}" "$program" --skip-launcher --headless --resolution 800x600 --game-dir "$game" \
        --script "$here/menu-pages.txt" --output "$out" > "$out/log" 2>&1 || { echo "FAIL $1: the script did not end, see $out/log"; failed=1; }
}
compare() { # NAME
    for page in title menu season; do
        if cmp -s "$work/original/$page.png" "$work/$1/$page.png"; then echo "PASS $1 $page"; else echo "FAIL $1 $page"; failed=1; fi
    done
}
play original original
play native native; compare native
HGN_HEAP_FREED='dd' play freed native; compare freed
HGN_HEAP_FILL=ff play filled native; compare filled
exit $failed
