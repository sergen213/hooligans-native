#!/usr/bin/env python3
"""Converts reference click paths (scripts/reference/paths/*.json) to the script format of the native build.

    scripts/path-to-script.py PATH.json... > script.txt

The script format is described in src/app/script.h. Steps that read the original's memory have no native counterpart;
a path gives the native wait beside them as a ["native", LINE] step.
"""
import json
import pathlib
import sys

REFERENCE_ONLY = {"wait_film", "skip_film", "wait_timer", "wait_pixel", "burst", "measure", "latency", "peek", "timer"}
KEYS = {"Return": "Enter"}


def milliseconds(seconds):
    return round(seconds * 1000)


def lines(path):
    for step in json.loads(path.read_text())["steps"]:
        op, args = step[0], step[1:]
        if op == "include":
            yield from lines(path.with_name(args[0] + ".json"))
        elif op == "native":
            yield args[0]
        elif op in REFERENCE_ONLY:
            yield f"# {op}"
        elif op == "wait":
            yield f"wait {milliseconds(args[0])}"
        elif op == "shot":
            yield f"shot {args[0]}.png"
        elif op == "stable":
            seconds, timeout = (args + [0.5, 30][len(args):])
            yield f"stable {milliseconds(seconds)} {milliseconds(timeout)}"
        elif op == "change":
            yield f"change {milliseconds(args[0] if args else 30)}"
        elif op == "hold":
            yield f"hold {KEYS.get(args[0], args[0])} {milliseconds(args[1])}"
        elif op == "key":
            yield f"key {KEYS.get(args[0], args[0])}"
        elif op == "keep":
            yield "copy " + args[0].replace("/", "\\") + " " + pathlib.Path(args[1]).name
        elif op == "drag":
            x0, y0, x1, y1, *rest = args
            button, seconds = (rest + ["left", 0.6][len(rest):])
            yield f"drag {x0} {y0} {x1} {y1} {milliseconds(seconds)} {button}"
        else:
            yield " ".join([op, *map(str, args)])


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    for source in sys.argv[1:]:
        print("\n".join(lines(pathlib.Path(source))))
    print("quit")
