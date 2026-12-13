#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Redact device identifiers from collected text artifacts before publishing."""
import os, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPLACEMENTS = [
    ("<REDACTED-SERIAL>", "<REDACTED-SERIAL>"),
    ("<REDACTED-APSERIAL>", "<REDACTED-APSERIAL>"),
    ("<REDACTED-APSERIAL>", "<REDACTED-APSERIAL>"),
    ("<REDACTED-APSERIAL>", "<REDACTED-APSERIAL>"),
    ("<REDACTED-SECRET>", "<REDACTED-SECRET>"),
    ("<serial omitido>", "<serial omitido>"),
]
EXTS = (".txt", ".log", ".md", ".json", ".dts", ".sh", ".ps1", ".py")
SKIP_DIRS = {".git"}

changed = 0
for dirpath, dirnames, filenames in os.walk(ROOT):
    dirnames[:] = [d for d in dirnames if d not in SKIP_DIRS]
    for fn in filenames:
        if not fn.lower().endswith(EXTS):
            continue
        p = os.path.join(dirpath, fn)
        try:
            data = open(p, "r", encoding="utf-8", errors="surrogateescape").read()
        except OSError:
            continue
        new = data
        for a, b in REPLACEMENTS:
            new = new.replace(a, b)
        if new != data:
            open(p, "w", encoding="utf-8", errors="surrogateescape", newline="").write(new)
            changed += 1
            print("redacted", os.path.relpath(p, ROOT))

print("files changed:", changed)
