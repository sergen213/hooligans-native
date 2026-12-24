#!/bin/bash
# Plays the first minute of level 1 without a window at several picture sizes and saves pictures to look at.
# usage: check_viewport.sh <hooligans-native> <game folder> <output folder> [WINDOW:HEIGHT ...]     needs the original game
# Look for: menus and films centred, map behind the menus up to all edges, panels at the bottom left, units selected in
# "drag", the view at the top left corner of the city in "corner", the station square in "minimap" somewhere else.
set -u
[ $# -ge 3 ] || { sed -n 3p "$0"; exit 2; }
program=$(realpath "$1"); game=$(realpath "$2"); out=$(realpath -m "$3"); shift 3
[ -f "$game/Hooligans.exe" ] || { echo "SKIPPED: no game in $game"; exit 77; }
[ $# -gt 0 ] || set -- 1280x720:720 1280x800:800 1920x1080:720 2560x1080:720 3440x1440:720 5120x1440:590
failed=0
for size in "$@"; do
    window=${size%:*} lines=${size#*:} dir=$out/${size/:/-}
    rm -rf "$dir"; mkdir -p "$dir/config"
    printf '[display]\naspect = wide\ngame_height = %s\nwidth = %s\nheight = %s\n[input]\ncursor = original\n' "$lines" "${window%x*}" "${window#*x}" > "$dir/config/config.ini"
    # Same rule as game::picture_size.
    w=$(awk -v l="$lines" -v a="${window%x*}" -v b="${window#*x}" 'BEGIN { w = int(l * a / b / 8 + 0.5) * 8; print (w > 2120 ? 2120 : w) }')
    x=$(((w - 640) / 2)) y=$(((lines - 480) / 2))
    cat > "$dir/script.txt" <<S
wait 24000
click $((x + 150)) $((y + 92))
wait 3000
click $((x + 433)) $((y + 377))
wait 3000
click $((x + 150)) $((y + 154))
wait 4000
shot menu.png
click $((x + 433)) $((y + 377))
wait 4000
click $((x + 433)) $((y + 377))
wait 7000
shot film.png
key Escape
wait 9000
key F8
wait 4000
shot mission.png
drag $((w - 380)) $((lines - 250)) $((w - 200)) $((lines - 110)) 500
wait 700
shot drag.png
click 60 $((lines - 90))
wait 1000
shot minimap.png
move 0 0
wait 5000
shot corner.png
quit
wait 500
S
    SDL_AUDIODRIVER=dummy timeout 180 "$program" --skip-launcher --headless --config-dir "$dir/config" --data-dir "$dir/data" --game-dir "$game" \
        --script "$dir/script.txt" --output "$dir" > "$dir/log.txt" 2>&1 || { echo "FAIL $size: see $dir/log.txt"; failed=1; continue; }
    if file "$dir/corner.png" | grep -q "$w x $lines" && ! cmp -s "$dir/mission.png" "$dir/corner.png"; then echo "PASS $size: picture ${w}x$lines, now look at $dir"
    else echo "FAIL $size: expected ${w}x$lines and a view that moved"; failed=1; fi
done
exit $failed
