#!/usr/bin/env python3
"""Shell scripts: syntax, help, the check mode of the dependency script on stand-ins for three distributions, and equal pins."""
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
PACKAGING = ROOT / "packaging"
SCRIPTS = [*PACKAGING.glob("*.sh"), *PACKAGING.glob("container/*.sh"), ROOT / "scripts/install-deps.sh", ROOT / "scripts/build.sh"]

# Package databases of three distributions, reduced to "is it installed / can it be installed".
TOOLS = {
    "pacman": 'case $1 in -Q) grep -qx "$2" "$DB/installed" ;; -Si) grep -qx "$2" "$DB/available" ;; *) echo "pacman $*" >>"$DB/changes" ;; esac',
    "dpkg-query": 'for last; do :; done; if grep -qx "$last" "$DB/installed"; then echo installed; else exit 1; fi',
    "apt-cache": 'if grep -qx "$2" "$DB/available"; then printf "%s:\\n  Installed: (none)\\n  Candidate: 1.0\\n" "$2"; fi',
    "apt-get": 'echo "apt-get $*" >>"$DB/changes"',
    "rpm": 'grep -qx "$2" "$DB/installed"',
    "dnf": 'case $1 in -q) grep -qx "$3" "$DB/available" ;; *) echo "dnf $*" >>"$DB/changes" ;; esac',
    "sudo": 'echo "sudo $*" >>"$DB/changes"',
    "pkg-config": "exit 0",
    "cmake": "echo cmake version 4.0.0",
}


class Scripts(unittest.TestCase):
    def test_syntax_and_help(self):
        for script in SCRIPTS:
            with self.subTest(script.name):
                subprocess.run(["bash", "-n", script], check=True)
                if "--help)" in script.read_text():
                    text = subprocess.run([script, "--help"], check=True, capture_output=True, text=True).stdout
                    self.assertIn("Usage:", text)
                    self.assertNotIn("set -", text)

    def test_unknown_options_are_refused(self):
        for script in ("packaging/build-appimage.sh", "packaging/smoke-test.sh", "scripts/install-deps.sh", "scripts/build.sh"):
            with self.subTest(script):
                self.assertEqual(subprocess.run([ROOT / script, "--no-such-option"], capture_output=True).returncode, 2)

    def test_clean_test_refuses_modes_without_media(self):
        for option in ("--not-playable", "--campaign"):
            with self.subTest(option):
                result = subprocess.run([ROOT / "packaging/smoke-test.sh", option, "/bin/true"], capture_output=True, text=True)
                self.assertEqual(result.returncode, 2)
                self.assertIn("need --media", result.stderr)

    def test_container_builds_the_sources_that_are_offered(self):
        pins = json.loads((PACKAGING / "sources.json").read_text())
        for name, script in (("ffmpeg", "build-libraries.sh"), ("qt", "setup-noble.sh")):
            text = (PACKAGING / "container" / script).read_text()
            for file in pins[name]["files"]:
                self.assertIn(file["sha256"], text)
        self.assertIn(f"licence ffmpeg {pins['ffmpeg']['version']} LGPL-2.1-or-later", (PACKAGING / "container/build-libraries.sh").read_text())

    def test_both_container_engines_know_the_same_files(self):
        copied = re.search(r"^COPY (.*) /tmp/$", (PACKAGING / "container/Containerfile").read_text(), re.M)[1].split()
        stamped = re.search(r"container/\{(.*?)\}", (PACKAGING / "build-in-container.sh").read_text())[1].split(",")
        self.assertEqual(sorted(copied), sorted(stamped))


class Dependencies(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.db = Path(scratch.name)
        for name, body in TOOLS.items():
            tool = self.db / "bin" / name
            tool.parent.mkdir(exist_ok=True)
            tool.write_text(f"#!/bin/sh\n{body}\n")
            tool.chmod(0o755)
        text = (ROOT / "scripts/install-deps.sh").read_text()
        self.lists = dict(re.findall(r"^(arch|debian|fedora)\) list='(.*?)'$", text, re.M | re.S))

    def packages(self, family):
        return [line.split(": ", 1)[1].split("|") for line in self.lists[family].splitlines()]

    def run_script(self, family, installed, available, *options):
        (self.db / "installed").write_text("".join(f"{p}\n" for p in installed))
        (self.db / "available").write_text("".join(f"{p}\n" for p in available))
        (self.db / "os-release").write_text(f"ID={family}\n")
        script = self.db / "scripts/install-deps.sh"  # a copy, so that it reads our os-release and has no build/deps
        script.parent.mkdir(exist_ok=True)
        script.write_text((ROOT / "scripts/install-deps.sh").read_text().replace(". /etc/os-release", f". '{self.db}/os-release'"))
        env = os.environ | {"PATH": f"{self.db}/bin:{os.environ['PATH']}", "DB": str(self.db)}
        return subprocess.run(["bash", script, *options], capture_output=True, text=True, env=env)

    def test_everything_installed(self):
        for family in ("arch", "debian", "fedora"):
            with self.subTest(family):
                result = self.run_script(family, [names[0] for names in self.packages(family)], [], "--check")
                self.assertNotRegex(result.stdout, r"(?i)\n  missing")

    def test_missing_package_is_offered_and_nothing_changes(self):
        for family, package in (("arch", "ffmpeg"), ("debian", "libavcodec-dev"), ("fedora", "ffmpeg-free-devel")):
            with self.subTest(family):
                installed = [names[0] for names in self.packages(family) if names[0] != package]
                result = self.run_script(family, installed, [package], "--check")
                self.assertEqual(result.returncode, 1)
                self.assertRegex(result.stdout, rf"missing +FFmpeg \(films\) +{package}\n")
                self.assertFalse((self.db / "changes").exists())

    def test_alternative_and_unavailable_package(self):
        installed = [names[0] for names in self.packages("fedora") if names[0] not in ("ffmpeg-free-devel", "libarchive-devel")]
        result = self.run_script("fedora", installed, ["ffmpeg-devel"], "--check")
        self.assertIn("ffmpeg-devel (ffmpeg-free-devel is not available here)", result.stdout)
        self.assertRegex(result.stdout, r"MISSING +archives +none of: libarchive-devel")
        self.assertEqual(result.returncode, 1)

    def test_dry_run_prints_the_command_only(self):
        for family, command in (("arch", "pacman -Syu --needed"), ("debian", "apt-get install"), ("fedora", "dnf install")):
            with self.subTest(family):
                everything = [name for names in self.packages(family) for name in names]
                result = self.run_script(family, [], everything, "--dry-run")
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn(command, result.stdout)
                self.assertFalse((self.db / "changes").exists())

    def test_unknown_distribution(self):
        result = self.run_script("slackware", [], [], "--check")
        self.assertEqual(result.returncode, 1)
        self.assertIn("docs/building.md", result.stderr)


if __name__ == "__main__":
    unittest.main()
