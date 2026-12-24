#!/usr/bin/env python3
"""Drives the original game under Wine: starts it, replays click paths, takes pictures, reads the game's memory.

Run through run.sh, which provides the sandbox, the private screen, the null sound device and the prefix.

    run.sh play PATH... [--trace CHANNELS] [--out DIR]
    run.sh repl         [--trace CHANNELS] [--out DIR]     commands on stdin, one JSON step per line

A path file is {"about": text, "steps": [[verb, args...], ...]}; the verbs are the methods of Player whose names begin
with do_. An optional "files": {name in the game folder: file below .local/Reference} is copied before the start, for
profiles and saves. Coordinates are client pixels of the game's screen, waits are seconds. See docs/reference-baseline.md.
"""
import argparse
import ctypes
import json
import os
import pathlib
import re
import shutil
import signal
import struct
import subprocess
import sys
import threading
import time

import numpy
from PIL import Image
from Xlib import X, XK, display
from Xlib.ext import xtest

HERE = pathlib.Path(__file__).resolve().parent
GAME = pathlib.Path(os.environ["HGN_REF_GAME"])
OUT = pathlib.Path(os.environ["HGN_REF_OUT"])
EXE = "Hooligans.exe"
# Offsets in XIIIGame.dll, which Wine loads at another address than its preferred 0x10000000.
FILMS = 0x47DE0             # the list of open films; +0x18 their number
TIMER = 0x47DE4             # the timer object; +0xC period in ms, +0x10 time of the last call, +0x18 running
# PlayingMovie at 0x10002A0F: "jl" to the end of the film when the position is negative. Wine starts a film 200 ms in
# the future, so its position is negative at first and the game closes every film at once. The new target counts a
# negative position as playing.
FILM_TEST, FILM_JUMP, FILM_PATCH = 0x2A0F, bytes([0x7C, 0x11]), bytes([0x7C, 0x04])

BUTTONS = {"left": 1, "middle": 2, "right": 3}
KEYSYMS = {" ": "space", "-": "minus", ".": "period", "/": "slash", ":": "colon"}


class Player:
    def __init__(self, out, options):
        self.out = out
        self.offset = tuple(map(int, options.offset.split(",")))
        self.films = not options.wine_films
        self.out.mkdir(parents=True, exist_ok=True)
        self.trace = options.trace
        self.display = display.Display()
        self.root = self.display.screen().root
        self.pointer = None
        self.pid = None
        self.wine = None
        self.memory = None
        self.log = []
        self.started = time.monotonic()
        # Wine's processes detach from us; adopt them so that ptrace_scope=1 still lets us read their memory.
        ctypes.CDLL(None).prctl(36, 1, 0, 0, 0)

    def note(self, **fields):
        fields = {"t": round(time.monotonic() - self.started, 3), **fields}
        self.log.append(fields)
        print(json.dumps(fields), flush=True)

    def reset(self):
        """Every run starts like the first one, without settings, profiles or saves (the folder is a working copy).

        The settings belong in the Windows folder: the game names the file without a path. In its own folder the file
        has no effect, and the game then looks for films with the extension .avi.
        """
        settings = pathlib.Path(os.environ["WINEPREFIX"]) / "drive_c/windows/XIIIHooligans.ini"
        if not os.environ.get("HGN_REF_KEEP"):
            shutil.rmtree(GAME / "save", ignore_errors=True)
            (GAME / "save").mkdir()
            (GAME / "Profiles").unlink(missing_ok=True)
            shutil.copyfile(GAME / "XIIIHooligans.ini", settings)
        text = settings.read_bytes()
        for name, value in zip((b"ScreenWidth", b"ScreenHeight"), os.environ["HGN_REF_SCREEN"].encode().split(b"x")):
            text = re.sub(name + rb"=\d*", name + b"=" + value, text)
        settings.write_bytes(text)

    def put_files(self, files):
        for target, source in files.items():
            (GAME / target).parent.mkdir(exist_ok=True)
            shutil.copyfile(OUT.parent / source, GAME / target)

    def do_keep(self, source, target):
        """Keeps a file the game wrote (path relative to its folder) below .local/Reference."""
        target = OUT.parent / target
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(GAME / source, target)
        self.note(event="keep", source=source, size=target.stat().st_size)

    # process -------------------------------------------------------------------------------------------------------
    def start(self):
        environment = dict(os.environ)
        environment["WINEDEBUG"] = self.trace or "-all"
        errors = open(self.out / "wine.log", "wb")
        self.started = time.monotonic()
        self.wine = subprocess.Popen(["wine", EXE], cwd=GAME, env=environment,
                                     stdin=subprocess.DEVNULL, stdout=errors, stderr=errors)
        for _ in range(3600):
            self.pid = self.find_game()
            if self.pid:
                break
            time.sleep(0.05)
        else:
            subprocess.run(["ps", "-eo", "pid,stat,etimes,wchan:20,args"], check=False)
            raise SystemExit("the game did not start")
        self.memory = os.open(f"/proc/{self.pid}/mem", os.O_RDWR)
        self.note(event="process", pid=self.pid)
        if self.films:
            self.repair_films()

    def repair_films(self):
        """Changes one byte of the running program, not of its file."""
        for _ in range(3000):
            try:
                address = self.base() + FILM_TEST
                code = self.peek(address, 2)
                break
            except (RuntimeError, OSError):
                time.sleep(0.01)
        else:
            raise SystemExit("XIIIGame.dll was not loaded")
        if code != FILM_JUMP:
            raise SystemExit(f"unexpected code {code.hex()} at XIIIGame+{FILM_TEST:#x}")
        os.pwrite(self.memory, FILM_PATCH, address)

    def base(self, module="XIIIGame.dll"):
        """Address where a module is loaded; the program does not start before its modules are mapped."""
        for line in pathlib.Path(f"/proc/{self.pid}/maps").read_text().splitlines():
            fields = line.split()
            if len(fields) > 5 and fields[5].lower().endswith("/" + module.lower()) and int(fields[2], 16) == 0:
                return int(fields[0].split("-")[0], 16)
        raise RuntimeError(f"{module} is not loaded")

    def find_game(self):
        """The process that has the program mapped at its fixed address."""
        for entry in pathlib.Path("/proc").iterdir():
            if not entry.name.isdigit():
                continue
            try:
                command = (entry / "cmdline").read_bytes().split(b"\0")[0]
                if command.lower().endswith(EXE.lower().encode()) and "\n00400000-" in "\n" + (entry / "maps").read_text():
                    return int(entry.name)
            except OSError:
                continue
        return None

    def alive(self):
        try:
            return self.pid is not None and \
                pathlib.Path(f"/proc/{self.pid}/stat").read_text().rsplit(")", 1)[1].split()[0] != "Z"
        except OSError:
            return False

    def stop(self):
        if self.memory is not None:
            os.close(self.memory)
            self.memory = None
        if self.alive():
            os.kill(self.pid, signal.SIGKILL)
        if self.wine:
            try:
                self.wine.wait(10)
            except subprocess.TimeoutExpired:
                self.wine.kill()
        self.pid = None

    def peek(self, address, size=4):
        return os.pread(self.memory, size, address)

    def u32(self, address):
        return struct.unpack("<I", self.peek(address))[0]

    def timer(self):
        """(period in ms, timeGetTime of the last call, running) of the game's only timer, or None before it exists."""
        try:
            pointer = self.u32(self.base() + TIMER)
            if not pointer:
                return None
            data = self.peek(pointer, 0x19)
            return struct.unpack_from("<I", data, 0xC)[0], struct.unpack_from("<I", data, 0x10)[0], bool(data[0x18])
        except (OSError, struct.error, RuntimeError):
            return None

    def films_open(self):
        try:
            films = self.u32(self.base() + FILMS)
            return self.u32(films + 0x18) if films else 0
        except (OSError, struct.error, RuntimeError):
            return 0

    # picture -------------------------------------------------------------------------------------------------------
    def grab(self):
        geometry = self.root.get_geometry()
        image = self.root.get_image(0, 0, geometry.width, geometry.height, X.ZPixmap, 0xFFFFFFFF)
        pixels = numpy.frombuffer(image.data, numpy.uint8).reshape(geometry.height, geometry.width, 4)
        return pixels[:, :, 2::-1]

    # input ---------------------------------------------------------------------------------------------------------
    def move(self, x, y):
        self.pointer = [int(x) + self.offset[0], int(y) + self.offset[1]]
        xtest.fake_input(self.display, X.MotionNotify, x=self.pointer[0], y=self.pointer[1])
        self.display.sync()

    def button(self, name, press):
        xtest.fake_input(self.display, X.ButtonPress if press else X.ButtonRelease, BUTTONS[name])
        self.display.sync()

    def key(self, name, press):
        code = self.display.keysym_to_keycode(XK.string_to_keysym(name))
        if not code:
            raise ValueError(f"unknown key {name}")
        xtest.fake_input(self.display, X.KeyPress if press else X.KeyRelease, code)
        self.display.sync()

    # steps ---------------------------------------------------------------------------------------------------------
    def do_wait(self, seconds):
        time.sleep(seconds)

    def do_move(self, x, y):
        self.move(x, y)

    def let_step(self, seconds, steps=2):
        """Waits, and then until the game's timer has called it some times since the start of the wait.

        The game looks at pointer and keys once per step. On a busy machine a step can take longer than any fixed wait.
        """
        seen, last, end = 0, self.timer(), time.monotonic() + 3
        due = time.monotonic() + seconds
        while time.monotonic() < due or (seen < steps and time.monotonic() < end):
            time.sleep(0.005)
            state = self.timer()
            if state and state != last:
                seen, last = seen + 1, state

    def do_click(self, x, y, button="left", settle=0.25, hold=0.12):
        self.move(x, y)
        self.let_step(settle)
        self.button(button, True)
        self.let_step(hold)
        self.button(button, False)
        self.let_step(settle)

    def do_dblclick(self, x, y):
        self.do_click(x, y, hold=0.05)
        self.do_click(x, y, hold=0.05, settle=0.05)     # Windows allows 500 ms between the clicks

    def do_drag(self, x0, y0, x1, y1, button="left", seconds=0.6):
        self.move(x0, y0)
        time.sleep(0.25)
        self.button(button, True)
        time.sleep(0.12)
        steps = max(2, int(seconds / 0.03))
        for step in range(1, steps + 1):
            self.move(x0 + (x1 - x0) * step / steps, y0 + (y1 - y0) * step / steps)
            time.sleep(0.03)
        time.sleep(0.12)
        self.button(button, False)
        time.sleep(0.25)

    def do_down(self, x, y, button="left"):
        self.move(x, y)
        time.sleep(0.1)
        self.button(button, True)

    def do_up(self, x, y, button="left"):
        self.move(x, y)
        time.sleep(0.1)
        self.button(button, False)

    def do_key(self, name, hold=0.1):
        self.key(name, True)
        self.let_step(hold)
        self.key(name, False)
        self.let_step(0.1)

    def do_hold(self, name, seconds):
        self.do_key(name, seconds)

    def do_native(self, line):
        """A line for the native script only (path-to-script.py), where this program waits for something in memory."""

    def do_chord(self, modifier, name):
        self.key(modifier, True)
        time.sleep(0.05)
        self.do_key(name)
        self.key(modifier, False)
        time.sleep(0.05)

    def do_text(self, text):
        for letter in text:
            if letter.isupper():
                self.key("Shift_L", True)
            self.do_key(KEYSYMS.get(letter, letter.lower()))
            if letter.isupper():
                self.key("Shift_L", False)

    def do_shot(self, name):
        Image.fromarray(self.grab()).save(self.out / f"{name}.png")
        self.note(event="shot", name=name, pointer=self.pointer)

    def do_burst(self, name, count, interval=0.05, timeout=10):
        """Saves the next pictures that differ from the one before, for screens that are visible only briefly."""
        end = time.monotonic() + timeout
        last, number = None, 0
        while number < count and time.monotonic() < end:
            picture = self.grab()
            if last is None or not numpy.array_equal(picture, last):
                Image.fromarray(picture).save(self.out / f"{name}-{number:02d}.png")
                self.note(event="shot", name=f"{name}-{number:02d}")
                last, number = picture, number + 1
            time.sleep(interval)

    def do_stable(self, seconds=0.5, timeout=30):
        """Waits until the picture has not changed for the given time."""
        end = time.monotonic() + timeout
        last, since = None, time.monotonic()
        while time.monotonic() < end:
            picture = self.grab().tobytes()
            if picture != last:
                last, since = picture, time.monotonic()
            elif time.monotonic() - since >= seconds:
                return
            time.sleep(0.05)
        self.note(event="not-stable", seconds=seconds)

    def do_change(self, timeout=30):
        """Waits until the picture differs from the one at the start of this step."""
        first = self.grab().tobytes()
        self.wait_for(lambda: self.grab().tobytes() != first, timeout, "a change")

    def do_wait_pixel(self, x, y, rgb, timeout=60, tolerance=8):
        self.wait_for(lambda: numpy.abs(self.grab()[y, x].astype(int) - rgb).max() <= tolerance, timeout,
                      f"pixel {x},{y} = {rgb}")

    def wait_for(self, condition, timeout, what):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if condition():
                return
            if not self.alive():
                raise RuntimeError(f"the game ended while waiting for {what}")
            time.sleep(0.02)
        raise TimeoutError(f"{what} was not reached")

    def do_peek(self, name, address, size=4, module=None):
        """Bytes at an address, or at an offset in a module."""
        address = (int(address, 0) if isinstance(address, str) else address) + (self.base(module) if module else 0)
        self.note(event="peek", name=name, address=hex(address), value=self.peek(address, size).hex())

    def do_wait_timer(self, period, timeout=180):
        """Waits until the timer runs with this period: 41 ms in the menu, 83 ms in a mission. Notes how long it took."""
        start, ticks = time.monotonic(), set()

        def running():
            state = self.timer()
            if not state or not state[2] or state[0] != period:
                ticks.clear()
                return False
            ticks.add(state[1])
            return len(ticks) > 5
        self.wait_for(running, timeout, f"a timer period of {period} ms")
        self.note(event="timer-running", period=period, waited=round(time.monotonic() - start, 2))

    def do_wait_film(self, timeout=90):
        """Waits until a film is open."""
        self.wait_for(self.films_open, timeout, "a film")

    def do_skip_film(self, watch=1, timeout=90):
        """Waits for a film, watches it for some seconds and ends it with Escape."""
        self.do_wait_film(timeout)
        self.note(event="film", open=self.films_open())
        time.sleep(watch)
        while self.films_open() and timeout > 0:
            self.do_key("Escape")
            time.sleep(0.5)
            timeout -= 0.7

    def do_timer(self):
        self.note(event="timer", timer=self.timer())

    def do_mark(self, text):
        self.note(event="mark", text=text)

    def do_include(self, name):
        self.play(json.loads((HERE / "paths" / f"{name}.json").read_text())["steps"])

    def do_wait_exit(self, timeout=20):
        end = time.monotonic() + timeout
        while self.alive() and time.monotonic() < end:
            time.sleep(0.02)
        self.note(event="exit", alive=self.alive())

    # measurements --------------------------------------------------------------------------------------------------
    def usage(self):
        ticks = os.sysconf("SC_CLK_TCK")
        threads = {}
        for task in pathlib.Path(f"/proc/{self.pid}/task").iterdir():
            try:
                fields = (task / "stat").read_text().rsplit(")", 1)[1].split()
            except OSError:
                continue
            threads[int(task.name)] = (int(fields[11]) + int(fields[12])) / ticks
        status = pathlib.Path(f"/proc/{self.pid}/status").read_text()
        return threads, int(status.split("VmRSS:")[1].split()[0]) // 1024

    def do_measure(self, name, seconds):
        """Timer calls, changed pictures, CPU load and memory over the next seconds.

        The timer object keeps the timeGetTime value of its last call, so sampling it every 0.5 ms sees every call
        without disturbing the program. With --trace +fps the log adds the rate of DirectDraw's screen updates.
        """
        log = self.out / "wine.log"
        offset = log.stat().st_size if self.trace else 0
        first, _ = self.usage()
        calls, pictures = [], 0
        stop = threading.Event()

        def count_pictures():
            nonlocal pictures
            last, other = None, display.Display()
            root = other.screen().root
            geometry = root.get_geometry()
            while not stop.is_set():
                data = root.get_image(0, 0, geometry.width, geometry.height, X.ZPixmap, 0xFFFFFFFF).data
                pictures += last is not None and data != last
                last = data
                time.sleep(0.01)
        watcher = threading.Thread(target=count_pictures)
        watcher.start()
        start = time.monotonic()
        while time.monotonic() - start < seconds:
            state = self.timer()
            if state and state[1] and (not calls or state[1] != calls[-1]):
                calls.append(state[1])
            time.sleep(0.0005)
        elapsed = time.monotonic() - start
        stop.set()
        watcher.join()
        last, memory = self.usage()
        used = [time_ - first.get(task, 0) for task, time_ in last.items()]
        steps = numpy.diff(calls)
        result = {"seconds": round(elapsed, 2), "load_average": round(os.getloadavg()[0]), "timer": self.timer(), "calls": len(calls),
                  "changed_pictures_per_second": round(pictures / elapsed, 2),
                  "threads": len(last), "rss_mib": memory, "cpu_percent": round(100 * sum(used) / elapsed, 1),
                  "busiest_threads_percent": sorted((round(100 * t / elapsed, 1) for t in used), reverse=True)[:4]}
        if len(steps):
            values, counts = numpy.unique(steps, return_counts=True)
            result |= {"calls_per_second": round(1000 * len(steps) / (calls[-1] - calls[0]), 3),
                       "step_ms": {"min": int(steps.min()), "median": float(numpy.median(steps)), "max": int(steps.max())},
                       "steps": {int(v): int(c) for v, c in zip(values, counts)}}
        if self.trace and "fps" in self.trace:
            with open(log, "rb") as file:
                file.seek(offset)
                rates = {}
                for function, rate in re.findall(rb"(\w+) [^\n]*approx ([0-9.]+)fps", file.read()):
                    rates.setdefault(function.decode(), []).append(float(rate))
            result["wine_fps"] = {k: [min(v), round(sum(v) / len(v), 2), max(v)] for k, v in rates.items()}
        self.note(event="measure", name=name, **result)

    def do_latency(self, name, x0, y0, x1, y1, repeat=10):
        """Time from moving the pointer from (x0,y0) to (x1,y1) until the picture around the target changes."""
        times = []
        for _ in range(repeat):
            self.move(x0, y0)
            time.sleep(0.5)
            before = self.region(x1, y1)
            start = time.monotonic()
            self.move(x1, y1)
            while time.monotonic() - start < 1:
                if self.region(x1, y1) != before:
                    times.append(round(1000 * (time.monotonic() - start), 1))
                    break
        self.note(event="latency", name=name, milliseconds=sorted(times), missed=repeat - len(times))

    def region(self, x, y):
        x, y = x + self.offset[0], y + self.offset[1]
        return self.root.get_image(max(0, x - 8), max(0, y - 8), 48, 48, X.ZPixmap, 0xFFFFFFFF).data

    def play(self, steps):
        for step in steps:
            getattr(self, "do_" + step[0])(*step[1:])


def write_index():
    """captures/index.json: every picture below the capture folder with its path and time."""
    index = {}
    for run in sorted(OUT.glob("**/run.json")):
        shots = [entry for entry in json.loads(run.read_text())["log"] if entry["event"] == "shot"]
        index[str(run.parent.relative_to(OUT))] = {"about": json.loads(run.read_text())["about"],
                                  "pictures": {shot["name"] + ".png": shot["t"] for shot in shots}}
    (OUT / "index.json").write_text(json.dumps(index, indent=1) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("mode", choices=["play", "repl"])
    parser.add_argument("paths", nargs="*")
    parser.add_argument("--trace", help="WINEDEBUG channels; the log goes to <out>/wine.log")
    parser.add_argument("--offset", default="0,0", metavar="X,Y",
                        help="added to every pointer position; 112,84 centres the menu clicks at 1024x768")
    parser.add_argument("--wine-films", action="store_true",
                        help="leave Wine's film start alone: the game then closes every film at once")
    parser.add_argument("--out", help="folder below .local/Reference/captures for the results, one folder per path in it")
    options = parser.parse_args()
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(1))

    if options.mode == "repl":
        player = Player(OUT / (options.out or "repl"), options)
        player.reset()
        player.start()
        for line in sys.stdin:
            line = line.strip()
            if line == "quit":
                break
            if line:
                try:
                    player.play([json.loads(line)])
                    print("ok", flush=True)
                except Exception as error:  # an interactive session goes on after a typing error
                    print("error", repr(error), flush=True)
        player.stop()
        return 0

    status = 0
    for name in options.paths:
        script = json.loads((HERE / "paths" / f"{name}.json").read_text())
        player = Player(OUT / (f"{options.out}/{name}" if options.out else name), options)
        player.reset()
        try:
            player.put_files(script.get("files", {}))
            player.start()
            player.play(script["steps"])
        except (TimeoutError, RuntimeError, OSError) as error:
            player.note(event="failed", error=str(error))
            status = 1
        finally:
            if player.alive():
                player.do_shot("last")
            player.stop()
            (player.out / "run.json").write_text(
                json.dumps({"about": script.get("about", ""), "screen": os.environ["HGN_REF_SCREEN"], "log": player.log}, indent=1))
    write_index()
    return status


sys.exit(main())
