#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Pack an Android boot image (v1) for the SM-P205.

The header copies the fields S-Boot accepted from the stock boot.img. The
ramdisk section stays empty: the initramfs is linked into the kernel.
This tool only writes ordinary files.
"""
import argparse
import hashlib
import pathlib
import struct

PAGE = 2048
PARTITION = 33554432  # size of the boot partition, PARTITIONS.md
TRAILER = b"SEANDROIDENFORCE"


def pack(args):
    kernel = args.kernel.read_bytes()
    if kernel[56:60] != b"ARM\x64":
        raise SystemExit("kernel has no arm64 Image header")
    sha = hashlib.sha1()
    for blob in (kernel, b"", b"", b""):  # kernel, ramdisk, second, dtbo
        sha.update(blob + struct.pack("<I", len(blob)))
    header = struct.pack(
        "<8s10I16s512s32s1024sIQI", b"ANDROID!",
        len(kernel), 0x10008000, 0, 0x11000000, 0, 0x10F00000, 0x10000100,
        PAGE, 1, 0x1800063C, b"SRPSA16A009RU", b"", sha.digest(), b"",
        0, 0, 1648)
    pad = lambda b: b + b"\0" * (-len(b) % PAGE)
    image = pad(header) + pad(kernel) + TRAILER
    if len(image) > PARTITION:
        raise SystemExit(f"image is {len(image)} bytes, boot holds {PARTITION}")
    args.output.write_bytes(image)
    print(f"{args.output.name}: {len(image)} bytes, {100 * len(image) // PARTITION}% of the boot partition")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("kernel", type=pathlib.Path)
    ap.add_argument("output", type=pathlib.Path)
    args = ap.parse_args()
    pack(args)


if __name__ == "__main__":
    main()
