#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Write a reproducible newc cpio.gz from the initramfs directory.

Building the archive here rather than with cpio keeps the owners, modes and
/dev/console node correct on Windows, where the file system has none of them.
"""
import argparse
import gzip
import pathlib
import stat


def entry(ino, name, mode, data=b"", rdev=(0, 0)):
    raw = name.encode() + b"\0"
    fields = (ino, mode, 0, 0, 2 if stat.S_ISDIR(mode) else 1, 0, len(data),
              0, 0, rdev[0], rdev[1], len(raw), 0)
    out = b"070701" + b"".join(b"%08X" % f for f in fields) + raw
    out += b"\0" * (-len(out) % 4)
    return out + data + b"\0" * (-len(data) % 4)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("source", type=pathlib.Path)
    ap.add_argument("busybox", type=pathlib.Path)
    ap.add_argument("output", type=pathlib.Path)
    args = ap.parse_args()

    items = {}
    for d in ("bin", "dev", "etc", "proc", "sys"):
        items[d] = (stat.S_IFDIR | 0o755, b"", (0, 0))
    items["dev/console"] = (stat.S_IFCHR | 0o600, b"", (5, 1))
    items["dev/null"] = (stat.S_IFCHR | 0o666, b"", (1, 3))
    items["bin/busybox"] = (stat.S_IFREG | 0o755, args.busybox.read_bytes(), (0, 0))
    items["bin/sh"] = (stat.S_IFLNK | 0o777, b"busybox", (0, 0))
    for path in sorted(args.source.rglob("*")):
        name = path.relative_to(args.source).as_posix()
        if path.is_dir():
            items.setdefault(name, (stat.S_IFDIR | 0o755, b"", (0, 0)))
            continue
        data = path.read_bytes().replace(b"\r\n", b"\n")
        mode = 0o755 if data.startswith(b"#!") else 0o644
        items[name] = (stat.S_IFREG | mode, data, (0, 0))

    blob = b"".join(entry(i, n, *items[n]) for i, n in enumerate(sorted(items), 1))
    blob += entry(0, "TRAILER!!!", 0)
    blob += b"\0" * (-len(blob) % 512)
    args.output.write_bytes(gzip.compress(blob, 9, mtime=0))
    print(f"{args.output}: {len(items)} entries, {args.output.stat().st_size} bytes")


if __name__ == "__main__":
    main()
