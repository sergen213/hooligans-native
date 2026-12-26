#!/bin/bash
# Plays the network scripts with two programs in a private network: a match, a guest who leaves the lobby, a guest whom the host removes.
#
#   scripts/tests/lan_check.sh PROGRAM GAME_DIR WORK_DIR [PAIRS] [SCRIPTS]
#
# PAIRS are HOST/GUEST with native, original or check (default: native/native native/original original/native); SCRIPTS are match, leave
# and removal (default: all). HGN_NATIVE_GAME_DIR is the game folder for our side, for example an imported one without the
# files of the program. HGN_COMPARE_PROGRAM is a developer build (cmake -DHGN_COMPARE=ON) for the side of the original; without it PROGRAM has to be one.
# Without a window, a graphics card or sound; nothing reaches the real network. The pictures and logs are in
# WORK_DIR/SCRIPT-HOST-GUEST. Exit status: 0 both programs always reached the end, the random state was equal, no function differed.
set -u
program=$(realpath "$1") game=$(realpath "$2") work=$(realpath -m "$3") pairs=${4:-native/native native/original original/native} scripts=${5:-match leave removal}
[ ! -e "$work" ] || { echo "lan_check: $work exists; choose a new folder" >&2; exit 1; }
here=$(cd "$(dirname "$0")/../.." && pwd)
export program game here work SDL_AUDIODRIVER=dummy HGN_SCRIPT_PATIENCE=4
side() { # NAME MODE SCRIPT_FILE FOLDER
    mkdir -p "$4/config/hooligans-native" "$4/data/hooligans-native/saves"
    [ ! -f "$work/Profiles" ] || cp "$work/Profiles" "$4/data/hooligans-native/saves/"
    printf '[gameplay]\nskip_intro=true\n' > "$4/config/hooligans-native/config.ini"
    export XDG_CONFIG_HOME=$4/config XDG_DATA_HOME=$4/data XDG_CACHE_HOME=$4/cache XDG_STATE_HOME=$4/state HGN_PORT=$2 HGN_PORT_REPORT=$4/report
    if [ "$2" = native ]; then game=${HGN_NATIVE_GAME_DIR:-$game}; else program=${HGN_COMPARE_PROGRAM:-$program}; fi
    timeout "${HGN_TIMEOUT:-600}" "$program" --skip-launcher --headless --resolution 800x600 --game-dir "$game" --script "$3" --output "$4" > "$4/log" 2>&1
    echo $? > "$4/status"
}
states() { grep -oE 'frame [0-9]+ \|.*random [0-9]+' "$1/log"; }
export -f side
# A player for everybody, made on the page that the game shows without one.
mkdir -p "$work"
printf 'wait_page 11 120\nwait 2500\nclick 512 438\nwait_page 5 60\nwait 1000\nquit\n' > "$work/player.txt"
(side player native "$work/player.txt" "$work/player")
if [ "$(cat "$work/player/status")" != 0 ] || ! cp "$work/player/data/hooligans-native/saves/Profiles" "$work/Profiles"; then echo "FAIL: no player could be made, see $work/player/log"; exit 1; fi
failed=0
for script in $scripts; do
    for pair in $pairs; do
        out=$work/$script-${pair/\//-} name=lan-$script
        [ "$script" = match ] && name=lan
        # shellcheck disable=SC2016 # the inner shell expands them
        out=$out name=$name host=${pair%/*} guest=${pair#*/} unshare -Urn bash -c 'ip link set lo up; ip link add d0 type dummy; ip addr add 10.9.0.1/24 brd + dev d0; ip link set d0 up
            ip route add default dev d0; side host $host "$here/tests/saves/scripts/$name-host.txt" "$out/host" & side guest $guest "$here/tests/saves/scripts/$name-guest.txt" "$out/guest" & wait'
        why=
        for w in host guest; do
            [ "$(cat "$out/$w/status")" = 0 ] || why+=" $w: status $(cat "$out/$w/status"), $(grep -m1 -E 'raised a fault| error ' "$out/$w/log" | cut -c1-140);"
            grep -q ' differs in call' "$out/$w/log" && why+=" $w: a function differs;"
        done
        [ "$(states "$out/host")" = "$(states "$out/guest")" ] || why+=" the states differ;"
        [ "$script" = leave ] || [ -n "$(states "$out/host")" ] || why+=" no state was printed;"
        if [ -z "$why" ]; then echo "PASS $script $pair $(states "$out/host" | tr '\n' ';')"; else echo "FAIL $script $pair:$why see $out"; failed=1; fi
    done
done
exit $failed
