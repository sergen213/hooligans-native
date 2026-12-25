#!/usr/bin/env python3
"""Compares how our functions are connected with what the original's machine code does. No game is run.

  tools/port_audit.py GAME_DIR REPORT

GAME_DIR  the user's own installation (USA files)
REPORT    written by the program with HGN_PORT=check and HGN_PORT_REPORT=REPORT

A comparison in the running game goes on with the original's result and stack, so it does not show these mistakes well:
  arguments  the original removes another number of arguments from the stack ("ret N") than ours
  result     ours returns nothing, but a caller of the original reads eax or the floating-point register after the call
The second list can contain false alarms: a register may be read only to be saved. Calls through tables of functions are not seen.
Exit status: 1 when the number of arguments differs somewhere.
"""
import argparse, bisect, pathlib, re, subprocess, sys

FILES = {"hooligans": "Hooligans.exe", "logix": "Logix.dll"}
EAX = re.compile(r"\b(eax|ax|al|ah)\b")

class Code:
    def __init__(self, file):
        out = subprocess.run(["objdump", "-d", "-Mintel", "--no-show-raw-insn", file], capture_output=True, text=True, check=True).stdout
        self.lines = [(int(m[1], 16), m[2].strip()) for m in re.finditer(r"^\s*([0-9a-f]+):\t(.*)$", out, re.M)]
        self.at = [a for a, _ in self.lines]

    def index(self, address):
        i = bisect.bisect_left(self.at, address)
        return i if i < len(self.at) and self.at[i] == address else None

    def removed(self, start, starts, depth=0):
        """Numbers of arguments that the ways out of a function remove."""
        seen, todo, found = set(), [start], set()
        while todo:
            i = self.index(todo.pop())
            while i is not None and i < len(self.lines) and i not in seen:
                seen.add(i)
                a, text = self.lines[i]
                if m := re.match(r"ret\s*(0x[0-9a-f]+)?", text): found.add(int(m[1] or "0", 16) // 4); break
                if m := re.match(r"(j\w+)\s+0x([0-9a-f]+)", text):
                    target = int(m[2], 16)
                    if m[1] == "jmp":
                        if target in starts and target != start:
                            if depth < 3: found |= self.removed(target, starts, depth + 1)
                            break
                        i = self.index(target); continue
                    todo.append(target)
                elif re.match(r"jmp|int3|\(bad\)", text): break
                i += 1
        return found

    def reader(self, i):
        """The instruction behind the call at i that reads a result, if there is one."""
        for a, text in self.lines[i + 1:i + 14]:
            if re.match(r"(call|ret|j\w+)\b", text): return None
            if re.match(r"f(st|mul|add|sub|div|com|chs|abs|xch|sqrt|ist)", text): return a, text
            if re.match(r"f(ld|ild)", text): return None
            if EAX.search(text):
                op, _, rest = text.partition(" ")
                first, _, others = rest.strip().partition(",")
                if (op in ("mov", "movsx", "movzx", "lea") or op.startswith("set")) and EAX.fullmatch(first) and not EAX.search(others): return None
                if op == "pop" or re.match(r"xor\s+(\w+),\1$|or\s+eax,0xffffffff", text): return None
                return a, text
        return None

def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("game", type=pathlib.Path); p.add_argument("report", type=pathlib.Path)
    o = p.parse_args()
    bound = {name: {} for name in FILES}
    for m in re.finditer(r"^(\w+) ([0-9a-f]{8}) (.*?) library=[01] .*?stack=(\d+) result=(\S)", o.report.read_text(), re.M):
        if m[1] in bound: bound[m[1]][int(m[2], 16)] = (m[3], int(m[4]), m[5])
    wrong = 0
    for name, functions in bound.items():
        code = Code(o.game / FILES[name])
        for at, (what, stack, _) in sorted(functions.items()):
            found = code.removed(at, functions)
            if found and found != {stack}: wrong += 1; print(f"arguments {name} {at:#x} {what}: ours {stack}, original {sorted(found)}")
        silent = {at: what for at, (what, _, result) in functions.items() if result == "-"}
        for i, (a, text) in enumerate(code.lines):
            m = re.match(r"call\s+0x([0-9a-f]+)$", text)
            if m and int(m[1], 16) in silent and (use := code.reader(i)): print(f"result {name} {int(m[1], 16):#x} {silent[int(m[1], 16)]}: called at {a:#x}, read at {use[0]:#x}: {use[1]}")
        print(f"{name}: {len(functions)} connected functions examined", file=sys.stderr)
    return 1 if wrong else 0

if __name__ == "__main__":
    sys.exit(main())
