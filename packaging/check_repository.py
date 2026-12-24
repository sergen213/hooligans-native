#!/usr/bin/env python3
"""Checks every file that is tracked, or would be added by `git add -A`: no game files, images or decompiler output."""
from pathlib import Path
import re
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from content_gate import GAME_EXTENSIONS, HASHES, embedded_error, sha256  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
MAX_TRACKED = 2 << 20
EXEMPT = {"scripts/reference/relay.reg"}  # our own trace settings for the reference Wine prefix
IMAGE_EXTENSIONS = {".png", ".jpg", ".jpeg", ".jxl", ".avif", ".webp", ".gif", ".bmp", ".tif", ".tiff", ".tga", ".pcx", ".qoi",
                    ".dds", ".ktx", ".ktx2", ".psd", ".xcf", ".kra", ".ico", ".svg"}
IMAGE_FOLDERS = ("packaging/icon/", "src/launcher/art/")
IMAGE_MAGIC = (b"\x89PNG\r\n", b"\xff\xd8\xff", b"GIF8", b"DDS ", b"qoif", b"\xffTGA", b"8BPS", b"gimp xcf")
# Names that Ghidra and IDA invent. A few may be quoted in documents; a listing has many.
DECOMPILER = re.compile(rb"\b(?:FUN_[01][0-9a-f]{7}|DAT_[01][0-9a-f]{7}|undefined[1248]|[a-z]{1,3}Var[0-9]+|unaff_[A-Z]+|in_FS_OFFSET"
                        rb"|sub_[0-9A-F]{6,8}|dword_[0-9A-F]{6,8}|__thiscall|LAB_[01][0-9a-f]{7})\b")
MAX_DECOMPILER = 12


def problems_in(name, path, hashes):
    data = path.read_bytes()
    suffix = path.suffix.lower()
    if data and sha256(path) in hashes:
        yield "is an original game file"
    if len(data) > MAX_TRACKED:
        yield f"larger than {MAX_TRACKED} bytes"
    if suffix in IMAGE_EXTENSIONS or data.startswith(IMAGE_MAGIC) or data[:4] == b"RIFF" and data[8:12] == b"WEBP":
        if not name.startswith(IMAGE_FOLDERS):
            yield "image outside packaging/icon and src/launcher/art"
    elif suffix in GAME_EXTENSIONS and name not in EXEMPT:
        yield f"extension {path.suffix} is not allowed"
    if error := embedded_error(data):
        yield error
    if len(found := DECOMPILER.findall(data)) > MAX_DECOMPILER and name != "packaging/check_repository.py":
        yield f"looks like decompiler output ({len(found)} generated names, such as {found[0].decode()})"


def check(root, hashes):
    names = subprocess.run(["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"], cwd=root, check=True,
                           stdout=subprocess.PIPE).stdout.split(b"\0")
    result = []
    for name in sorted({n.decode() for n in names if n}):
        path = root / name
        if path.is_file() and not path.is_symlink():
            result += [f"{name}: {problem}" for problem in problems_in(name, path, hashes)]
    return result


def main():
    problems = check(ROOT, set(HASHES.read_text().split()))
    print("\n".join(problems) or "repository content: passed")
    return bool(problems)


if __name__ == "__main__":
    sys.exit(main())
