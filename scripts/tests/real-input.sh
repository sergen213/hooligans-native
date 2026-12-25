#!/bin/bash
# Real compositor input against the real program: every press must arrive on the intended pixel of the game's picture.
#
#   scripts/headless.sh --size WxH [--scale S] scripts/tests/real-input.sh BUILD_DIR GAME_DIR S W H [program options...]
#
# Presses the right mouse button, which the main menu ignores, on the corners, edges and centre of the picture and on both
# sides of its border, and compares the positions that the program logs. HGN_RENDERER=vulkan|opengl chooses the backend,
# HGN_GUEST=WxH the size of the game's picture (default 800x600). A picture is left in $HGN_SHOT when set.
# Exit status: 0 all positions match, 1 otherwise, 77 when the program or the input tool was not built.
set -u
build=$1 game=$2 scale=$3 width=$4 height=$5
shift 5
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
program=$(find "$build" -name hooligans-native -type f -perm -u+x | head -1)
feeder=$(find "$build" -name hgn-fake-input -type f | head -1)
if [ -z "$program" ] || [ -z "$feeder" ]; then echo "real-input: hooligans-native or hgn-fake-input is missing in $build" >&2; exit 77; fi
"$program" --skip-launcher --game-dir "$game" --config-dir "$work/c" --data-dir "$work/d" --log-level debug --borderless \
    --renderer "${HGN_RENDERER:-auto}" "$@" 2>"$work/log" &
pid=$!
sleep "${HGN_MENU_SECONDS:-22}" # logos and the first film; input before the menu would skip them at an unknown moment
python3 - "$scale" "$width" "$height" "${HGN_GUEST:-800x600}" "$work/expected" <<'P' | "$feeder"
import sys
scale, width, height = map(float, sys.argv[1:4])
guest_w, guest_h = map(int, sys.argv[4].split("x"))
zoom = min(width / guest_w, height / guest_h)  # as in src/app/layout.h
left, top = round((width - guest_w * zoom) / 2), round((height - guest_h * zoom) / 2)
xs = (0, 1, guest_w // 3, guest_w // 2, guest_w - 2, guest_w - 1)
ys = (0, 1, guest_h // 3, guest_h // 2, guest_h - 2, guest_h - 1)
with open(sys.argv[5], "w") as expected:
    for y in ys:
        for x in xs:
            px, py = left + (x + .5) * zoom, top + (y + .5) * zoom
            print(f"move {px / scale} {py / scale}\nsleep 40\ndown right\nsleep 60\nup right\nsleep 60")
            expected.write(f"down at {x},{y}\n")
P
[ -z "${HGN_SHOT:-}" ] || "$(dirname "$0")/../headless.sh" shot "$HGN_SHOT"
kill -TERM $pid
wait $pid
status=$?
grep -oE 'down at [0-9.,-]+' "$work/log" >"$work/got"
diff "$work/expected" "$work/got" && [ $status = 0 ] && echo "real-input: $(wc -l <"$work/got") positions match" && exit 0
echo "real-input: failed, program status $status" >&2
tail -5 "$work/log" >&2
exit 1
