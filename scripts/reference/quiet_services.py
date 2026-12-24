#!/usr/bin/env python3
"""Disables Wine services that the game does not need: quiet_services.py <prefix>/system.reg, while Wine is not running.

On a busy machine they miss their time limit and hold up every start by a minute.
"""
import pathlib
import re
import sys

NAMES = "Eventlog|NDIS|nsiproxy|PlugPlay|winebth|winebus|wineusb"
path = pathlib.Path(sys.argv[1])
text, count = re.subn(rf'(\n\[System\\\\\w+\\\\Services\\\\(?:{NAMES})\][^[]*?"Start"=dword:)\w{{8}}', r"\g<1>00000004",
                      path.read_text("utf-8", "surrogateescape"), flags=re.IGNORECASE)
path.write_text(text, "utf-8", "surrogateescape")
print(f"{count} services disabled")
