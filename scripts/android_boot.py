#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""
android_boot.py - parse Android boot/recovery images (header v0-v4, Samsung layout).
Read-only. Never executes payloads.
"""
import struct, sys, hashlib, json, os, argparse

MAGIC = b"ANDROID!"


def parse(path):
    data = open(path, "rb").read()
    info = {"file": os.path.basename(path), "size": len(data),
            "sha256": hashlib.sha256(data).hexdigest()}
    off = 0 if data[:8] == MAGIC else data.find(MAGIC, 0, 4096)
    info["magic_offset"] = off
    if off < 0:
        info["format"] = "not-android-boot"
        return info, data, None
    (magic, kernel_size, kernel_addr, ramdisk_size, ramdisk_addr, second_size,
     second_addr, tags_addr, page_size, header_version, os_version,
     name) = struct.unpack("<8s10I16s", data[off:off + 64])
    hdr = {
        "header_version": header_version,
        "os_version_raw": "0x%08x" % os_version,
        "page_size": page_size,
        "kernel_size": kernel_size,
        "kernel_addr": "0x%08x" % kernel_addr,
        "ramdisk_size": ramdisk_size,
        "ramdisk_addr": "0x%08x" % ramdisk_addr,
        "second_size": second_size,
        "second_addr": "0x%08x" % second_addr,
        "tags_addr": "0x%08x" % tags_addr,
        "board_name": name.rstrip(b"\x00").decode("utf-8", "replace"),
    }
    cmdline = data[off + 0x40: off + 0x240].split(b"\x00")[0]
    hdr["cmdline"] = cmdline.decode("utf-8", "replace")
    hdr["id_sha1_hex"] = data[off + 0x240: off + 0x260].hex()
    extra = data[off + 0x260: off + 0x660].split(b"\x00")[0]
    if extra:
        hdr["extra_cmdline"] = extra.decode("utf-8", "replace")
    if header_version >= 1:
        hdr["recovery_dtbo_size"] = struct.unpack("<I", data[off + 0x660: off + 0x664])[0]
        hdr["recovery_dtbo_offset"] = struct.unpack("<Q", data[off + 0x664: off + 0x66c])[0]
        hdr["header_size"] = struct.unpack("<I", data[off + 0x66c: off + 0x670])[0]
    if header_version >= 2:
        hdr["dtb_size"] = struct.unpack("<I", data[off + 0x670: off + 0x674])[0]
        hdr["dtb_addr"] = "0x%016x" % struct.unpack("<Q", data[off + 0x674: off + 0x67c])[0]
    info["header"] = hdr
    info["avb0_offset_in_file"] = data.find(b"AVB0")
    # payload regions are page aligned after the header page(s)
    p = off + page_size
    regions = []

    def take(name_, size):
        nonlocal p
        start = p
        p = p + ((size + page_size - 1) // page_size) * page_size
        if size:
            regions.append({"name": name_, "offset": start, "size": size})
        return start

    take("kernel", kernel_size)
    take("ramdisk", ramdisk_size)
    take("second", second_size)
    if header_version >= 2 and hdr.get("dtb_size"):
        take("dtb", hdr["dtb_size"])
    if hdr.get("recovery_dtbo_size"):
        take("recovery_dtbo", hdr["recovery_dtbo_size"])
    info["regions"] = regions
    info["payload_end"] = p
    info["tail_bytes"] = len(data) - p
    return info, data, regions


def look(data):
    out = {}
    if data[:2] == b"\x1f\x8b":
        out["compression"] = "gzip"
    elif data[:4] == b"\x04\x22\x4d\x18":
        out["compression"] = "lz4"
    elif data[:4] == b"\xfd7zX":
        out["compression"] = "xz"
    elif data[:5] == b"\x5d\x00\x00\x80\x00":
        out["compression"] = "lzma"
    elif data[:4] == b"\x02\x21\x4c\x18":
        out["compression"] = "lz4-legacy"
    if len(data) > 0x40 and data[0x38:0x3c] == b"ARM\x64":
        out["payload"] = "arm64-Image"
    if len(data) > 0x30 and data[0x30:0x34] == b"\xd0\x0d\xfe\xed":
        out["payload"] = "fdt"
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("image")
    ap.add_argument("--extract")
    ap.add_argument("--json")
    a = ap.parse_args()
    info, data, regions = parse(a.image)
    for r in info.get("regions", []):
        chunk = data[r["offset"]:r["offset"] + min(r["size"], 0x400)]
        r.update(look(chunk))
    print(json.dumps(info, indent=2))
    if a.json:
        open(a.json, "w", encoding="utf-8").write(json.dumps(info, indent=2))
    if a.extract:
        os.makedirs(a.extract, exist_ok=True)
        for r in info.get("regions", []):
            p = os.path.join(a.extract, r["name"] + ".bin")
            with open(p, "wb") as f:
                f.write(data[r["offset"]:r["offset"] + r["size"]])
            print("wrote", p, r["size"])


if __name__ == "__main__":
    main()
