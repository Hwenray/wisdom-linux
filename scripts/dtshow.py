#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Show a DTB node subtree and its properties from a .json produced by fdt.py --json."""
import json, sys


def find(node, path):
    parts = [p for p in path.split("/") if p]
    cur = node
    for p in parts:
        nxt = None
        for c in cur["children"]:
            if c["name"] == p:
                nxt = c
                break
        if nxt is None:
            return None
        cur = nxt
    return cur


def show(n, depth=0):
    ind = "  " * depth
    print("%s%s  (%s)" % (ind, n["name"], n["path"]))
    for k, v in sorted(n["properties"].items()):
        if k in ("phandle", "linux,phandle"):
            continue
        if "strings" in v:
            val = ", ".join('"%s"' % s for s in v["strings"])
        elif "cells" in v and v["len"] <= 64:
            val = "<" + " ".join("0x%x" % c for c in v["cells"]) + ">"
        else:
            val = v["hex"][:80]
        print("%s  %-32s = %s" % (ind, k, val))
    for c in n["children"]:
        show(c, depth + 1)


if __name__ == "__main__":
    data = json.load(open(sys.argv[1], encoding="utf-8"))
    for path in sys.argv[2:]:
        n = find(data, path)
        print("=" * 70)
        if n:
            show(n)
        else:
            print("not found:", path)
