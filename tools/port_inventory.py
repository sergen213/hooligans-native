#!/usr/bin/env python3
"""Lists every function of the original program and says which ones have been rewritten.

  tools/port_inventory.py GAME_DIR LISTS_DIR [--out inventory.tsv] [--report FILE]... [--markdown]

GAME_DIR    the user's own installation (USA files)
LISTS_DIR   <module>.idx files: "address name size=bytes ..." for each function a disassembler found
--report    files written by the program with HGN_PORT=check and HGN_PORT_REPORT=FILE. They say which functions the program has
            replaced, so use reports of the same program only; without them everything counts as original
--markdown  prints the tables of docs/port-status.md

Functions that are only reached through virtual tables or pointers, or that the program has replaced, are added. Functions with the same code that call the same functions count once. The output
contains addresses, sizes and class names, no code. It belongs into .local and is not tracked.
"""
import argparse, bisect, collections, hashlib, pathlib, re, struct, subprocess, sys

MODULES = {  # file: (name in the bindings, first function of the C runtime, first address behind it; None = up to the helpers of the compiler)
    "Hooligans.exe": ("hooligans", 0x49D180, 0x4B2EE0),
    "Logix.dll": ("logix", 0x100692F0, None),
    "XIIIGame.dll": ("xiiigame", 0x10020230, None),
    "XIIIConnection.dll": ("xiiiconnection", 0x100034D0, None),
}
REPLACED = {"xiiiconnection": "part of src/net", "xiiigame": "part of src/platform, or never called"}  # the program does not load these files any more: nothing in them is left to rewrite


class Module:
    def __init__(self, game, lists, file, bound):
        self.file, (self.name, self.runtime, self.runtime_end) = file, MODULES[file]
        self.bytes = (game / file).read_bytes()
        pe = self.word(0x3C)
        count, optional = struct.unpack_from("<H", self.bytes, pe + 6)[0], struct.unpack_from("<H", self.bytes, pe + 20)[0]
        self.base = self.word(pe + 52)
        self.sections = []
        for i in range(count):
            at = pe + 24 + optional + 40 * i
            size, rva, raw_size, raw = struct.unpack_from("<IIII", self.bytes, at + 8)
            self.sections.append((self.base + rva, size, raw_size, raw, bool(self.word(at + 36) & 0x20)))
        self.text = next((a, a + n) for a, n, _, _, code in self.sections if code)
        self.data = [(a, a + r, raw) for a, _, r, raw, code in self.sections if r and not code]
        out = subprocess.run(["objdump", "-d", "-Mintel", "--no-show-raw-insn", game / file], capture_output=True, text=True, check=True).stdout
        self.code = [(int(m[1], 16), m[2].strip()) for m in re.finditer(r"^\s*([0-9a-f]+):\t(.*)$", out, re.M)]
        self.at = [a for a, _ in self.code]
        listed = (re.match(r"([0-9a-f]{8}) \S+ size=(\d+)", line) for line in (lists / (file + ".idx")).open())
        self.functions = {int(m[1], 16): int(m[2]) for m in listed if m}
        self.tables, self.bases = self.classes()
        self.add_unlisted({a for name, a in bound if name == self.name})
        self.helpers = self.first_helper()

    def word(self, offset): return struct.unpack_from("<I", self.bytes, offset)[0]

    def offset(self, address):
        for a, _, r, raw, _ in self.sections:
            if a <= address < a + r: return address - a + raw
        return None

    def read(self, address):
        o = self.offset(address)
        return self.word(o) if o is not None and o + 4 <= len(self.bytes) else None

    def classes(self):
        """Virtual tables by the type information of the compiler: {table: (class, offset, methods)} and {class: bases}."""
        def plain(name):
            m = re.match(r"\.\?A[VUW]4?(.*)@@$", name)
            name = m[1] if m else name
            return name if name.startswith("?$") else "::".join(reversed(name.split("@")))
        types = {}
        for m in re.finditer(rb"\.\?A[VUW][\w@$?]+@@\0", self.bytes):
            for lo, hi, raw in self.data:
                if raw <= m.start() < raw + hi - lo: types[lo + m.start() - raw - 8] = plain(m[0][:-1].decode())
        locators, tables, bases = {}, {}, {}
        for lo, hi, _ in self.data:
            for a in range(lo, hi - 24, 4):
                if self.read(a) == 0 and self.read(a + 12) in types and self.read(a + 16): locators[a] = (types[self.read(a + 12)], self.read(a + 4), self.read(a + 16))
        for name, _, hierarchy in locators.values():
            array, n = self.read(hierarchy + 12), self.read(hierarchy + 8) or 0
            entries = [self.read(array + 4 * i) for i in range(n)] if array else []
            bases[name] = [types[t] for e in entries if e and (t := self.read(e)) in types]
        for lo, hi, _ in self.data:
            for a in range(lo, hi - 8, 4):
                if (locator := locators.get(self.read(a))) is None: continue
                methods, p = [], a + 4
                while (f := self.read(p)) is not None and self.text[0] <= f < self.text[1]: methods.append(f); p += 4
                if methods: tables[a + 4] = (locator[0], locator[1], methods)
        return tables, bases

    def add_unlisted(self, bound):
        spans = sorted((a, a + n) for a, n in self.functions.items())
        starts = [s for s, _ in spans]
        def inside(x):
            i = bisect.bisect_right(starts, x) - 1
            return i >= 0 and spans[i][0] < x < spans[i][1]
        def boundary(x):
            i = bisect.bisect_left(self.at, x)
            return x % 16 == 0 and 0 < i < len(self.at) and self.at[i] == x and re.match(r"nop|int3|ret|jmp", self.code[i - 1][1])
        pointed = bound | {f for _, _, methods in self.tables.values() for f in methods}
        loose = set()
        for _, text in self.code:
            if m := re.search(r"(?:push|,)\s*(0x[0-9a-f]{6,8})$|^call\s+(0x[0-9a-f]+)$", text): loose.add(int(m[1] or m[2], 16))
        for lo, hi, _ in self.data: loose.update(v for a in range(lo, hi - 4, 4) if (v := self.read(a)))
        loose = {x for x in loose if self.text[0] <= x < self.text[1] and boundary(x)}
        every = sorted(set(self.functions) | {x for x in pointed | loose if not inside(x)})
        for i, a in enumerate(every):
            if a in self.functions: continue
            end = every[i + 1] if i + 1 < len(every) else self.text[1]
            k = bisect.bisect_left(self.at, end) - 1
            while k >= 0 and self.at[k] > a and re.match(r"nop|int3", self.code[k][1]): k -= 1
            self.functions[a] = (self.at[k + 1] if k + 1 < len(self.at) else end) - a

    def first_helper(self):
        """The compiler puts the code that cleans up after exceptions behind everything else."""
        found = [self.text[1]]
        for (_, a), (_, b) in zip(self.code, self.code[1:]):
            if a.replace(" ", "") == "push0xffffffff" and (m := re.match(r"push\s+0x([0-9a-f]+)$", b)) and self.runtime < int(m[1], 16) < self.text[1]: found.append(int(m[1], 16))
        return min(found) & ~15

    def kind(self, a): return "helper" if a >= self.helpers or self.is_import(a) or self.is_tail(a) else "runtime" if self.runtime <= a < (self.runtime_end or self.helpers) else "game"

    def is_tail(self, a):
        """The end of an exception handler, which the disassembler took for a function: it uses the frame of another function."""
        first = self.code[bisect.bisect_left(self.at, a)][1]
        return "[ebp-0x" in first

    def is_import(self, a):
        """A jump through the import table."""
        return bool(re.match(r"jmp\s+DWORD PTR ds:", self.code[bisect.bisect_left(self.at, a)][1]))

    def meaning(self, address):
        """What a constant points to, as far as copies in other modules can be recognised by it."""
        if address in self.tables: return "table of " + self.tables[address][0]
        o = self.offset(address)
        if o is not None and not self.text[0] <= address < self.text[1] and (m := re.match(rb"[\x20-\x7e]{3,}\0", self.bytes[o:o + 200])): return "text " + m[0][:-1].decode()
        return "address"

    def shape(self, a, size):
        """The code of a function without addresses, and the functions it calls."""
        lines, calls = [], []
        for i in range(bisect.bisect_left(self.at, a), len(self.at)):
            if self.at[i] >= a + size: break
            line = self.code[i][1]
            if m := re.match(r"(call|jmp)\s+0x([0-9a-f]+)", line):
                target = int(m[2], 16)
                if not a <= target < a + size: calls.append(target); lines.append(m[1] + " function"); continue
            line = re.sub(r"^(j\w+|loop\w*)\s+0x([0-9a-f]+)", lambda m: f"{m[1]} {int(m[2], 16) - a:+d}", line)
            lines.append(re.sub(r"0x[0-9a-f]{6,8}", lambda m: self.meaning(int(m[0], 16)), line))
        while lines and re.match(r"nop|int3", lines[-1]): lines.pop()
        return "\n".join(lines), calls

    def owners(self):
        """The most basic class whose table holds a function."""
        found = {}
        for name, offset, methods in self.tables.values():
            if offset: continue
            for slot, f in enumerate(methods):
                key = (len(self.bases.get(name, [])), name, slot)
                if f not in found or key < found[f]: found[f] = key
        return {f: f"{name}[{slot}]" for f, (_, name, slot) in found.items()}


def group(modules):
    """Copies of a function: the same code, and the functions it calls are copies of each other as well."""
    shapes = {(m.name, a): m.shape(a, n) for m in modules for a, n in m.functions.items()}
    digest = lambda text: hashlib.md5(text.encode()).hexdigest()[:12]
    signature, count = {k: digest(code) for k, (code, _) in shapes.items()}, 0
    fixed = {(m.name, a) for m in modules for a in m.functions if m.kind(a) == "runtime"}  # what the C library calls does not matter
    while (now := len(set(signature.values()))) != count:  # finer in every round until nothing changes
        count = now
        signature = {k: digest(code) if k in fixed else digest(code + "".join(signature.get((k[0], c), "?") for c in calls)) for k, (code, calls) in shapes.items()}
    groups = collections.defaultdict(list)
    for m in modules:
        for a, n in sorted(m.functions.items()): groups[signature[(m.name, a)]].append((m, a, n))
    return groups, signature


def read_reports(files):
    """Only an installed parent can claim its unwind code. Never copy the parent's comparison count."""
    bound, unwind_owners = {}, {}
    compared, different = collections.Counter(), collections.Counter()
    entry = re.compile(r"^(\w+) ([0-9a-f]{8}) (.*?) library=([01]) calls=\d+ compared=(\d+) different=(\d+)"
                       r"(?: unwind=([0-9a-f]{8}))?", re.M)
    for file in files:
        for module, address, name, library, matches, differences, unwind in entry.findall(file.read_text()):
            key = (module, int(address, 16))
            bound[key] = (name, library == "1")
            compared[key] += int(matches)
            different[key] += int(differences)
            if unwind and int(unwind, 16):
                fragment = (module, int(unwind, 16))
                if unwind_owners.setdefault(fragment, key) != key:
                    raise ValueError(f"{module} {unwind} has conflicting exception handlers")
    if conflict := bound.keys() & unwind_owners.keys():
        raise ValueError(f"exception code also registered as a callable function: {conflict}")
    return bound, unwind_owners, compared, different


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("game", type=pathlib.Path); p.add_argument("lists", type=pathlib.Path)
    p.add_argument("--out", type=pathlib.Path); p.add_argument("--report", type=pathlib.Path, action="append", default=[]); p.add_argument("--markdown", action="store_true")
    o = p.parse_args()
    bound, unwind_owners, compared, different = read_reports(o.report)
    modules = [Module(o.game, o.lists, f, bound) for f in MODULES]
    for m in modules:
        if m.name in REPLACED: bound.update({(m.name, x): bound.get((m.name, x), (REPLACED[m.name], False)) for x in m.functions})
    groups, signature = group(modules)
    # The disassembler gives some catch handlers their own row. They resume in the caller's
    # frame and cannot be hooked as functions. Don't use their addresses to discover new code.
    for module, address in unwind_owners:
        if not any(m.name == module and address in m.functions and m.kind(address) == "game" for m in modules):
            p.error(f"unknown exception code at {module} {address:#x}")
    implemented = bound.keys() | unwind_owners.keys()
    if o.out:
        owners = {m.name: m.owners() for m in modules}
        with o.out.open("w") as f:
            f.write("module\taddress\tsize\tkind\tcopies\tclass[slot]\tstatus\tname\tgroup\n")
            for m in modules:
                for a, n in sorted(m.functions.items()):
                    key, s = (m.name, a), signature[(m.name, a)]
                    if key in unwind_owners:
                        owner = unwind_owners[key]
                        status, name = "in_parent", f"{bound[owner][0]} exception path ({owner[1]:08x})"
                    elif key in bound:
                        name, library = bound[key]
                        status = "library" if library else "different" if different[key] else "equal" if compared[key] else "rewritten"
                    else:
                        status, name = "-", "-"
                    f.write(f"{m.name}\t{a:08x}\t{n}\t{m.kind(a)}\t{len(groups[s])}\t{owners[m.name].get(a, '-')}\t{status}\t{name}\t{s}\n")
    # One line for each different function; it belongs to the module that has it first in MODULES.
    rows = collections.defaultdict(collections.Counter)
    for members in groups.values():
        game = [x for x in members if x[0].kind(x[1]) == "game"]
        if not game: continue
        m, _, n = game[0]
        keys = [(x[0].name, x[1]) for x in game]
        c = rows[m.file]
        c["functions"] += 1; c["bytes"] += n
        if all(key in implemented for key in keys):
            c["rewritten"] += 1
            c["rewritten bytes"] += n
            if any(compared[key] for key in keys) and not any(different[key] for key in keys):
                c["equal"] += 1
    runtime = [x for v in groups.values() for x in v if x[0].kind(x[1]) == "runtime"]
    if o.markdown:
        print("| Module | Groups | KB | Rewritten | KB rewritten | Share of the code | Compared, no difference | Unmapped |\n|---|---:|---:|---:|---:|---:|---:|---:|")
        total = collections.Counter()
        for m in modules:
            c = rows[m.file]; total.update(c)
            print(f"| `{m.file}` | {c['functions']} | {c['bytes'] / 1000:.0f} | {c['rewritten']} | {c['rewritten bytes'] / 1000:.0f} | {100 * c['rewritten bytes'] / c['bytes']:.1f} % | {c['equal']} | {c['functions'] - c['rewritten']} |")
        print(f"| **Together** | **{total['functions']}** | **{total['bytes'] / 1000:.0f}** | **{total['rewritten']}** | **{total['rewritten bytes'] / 1000:.0f}** | **{100 * total['rewritten bytes'] / total['bytes']:.1f} %** | **{total['equal']}** | **{total['functions'] - total['rewritten']}** |")
        print(f"\nException entries implemented inside their parent functions: {len(unwind_owners)}.")
        done = sum((x[0].name, x[1]) in bound for x in runtime)
        print(f"\nC library in the four files: {len(runtime)} functions, {sum(x[2] for x in runtime) / 1000:.0f} KB; {done} replaced, or gone with a file that is no longer needed.")
    unknown = [k for k in bound if not any(m.name == k[0] and k[1] in m.functions for m in modules)]
    for module, a in unknown: print(f"no function starts at {module} {a:#x} ({bound[(module, a)][0]})", file=sys.stderr)
    return 1 if unknown or any(different.values()) else 0


if __name__ == "__main__":
    sys.exit(main())
