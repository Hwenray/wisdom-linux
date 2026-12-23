#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Offline checks of the SM-P205 boot artifacts. Touches no device.

A pass means the files are consistent with each other and with the recorded
memory map. It does not mean that they boot.
"""
import pathlib
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts" / "lib" / "pyfdt"))
import libfdt  # noqa: E402

MIB = 1 << 20
BOARD = sys.argv[1] if len(sys.argv) > 1 else "wisdom"
CFG = dict(line.split("=", 1) for line in
           (ROOT / "configs/uniloader-wisdom_defconfig").read_text().splitlines()
           if line.startswith("CONFIG_") and "=" in line)
TEXT, PAYLOAD, RAMDISK = (int(CFG[f"CONFIG_{k}"], 0) for k in
                          ("TEXT_BASE", "PAYLOAD_ENTRY", "RAMDISK_ENTRY"))
SBOOT_KERNEL, SBOOT_RAMDISK = 0x80080000, 0x89000000  # audit/logs/last_kmsg.txt
failures = 0


def check(ok, what):
    global failures
    failures += not ok
    print(("PASS: " if ok else "FAIL: ") + what)


def tree(blob):
    fdt, nodes = libfdt.Fdt(blob), {}

    def walk(node, path):
        props, p = {}, fdt.first_property_offset(node)
        while p >= 0:
            prop = fdt.get_property_by_offset(p)
            props[prop.name] = bytes(prop)
            p = fdt.next_property_offset(p)
        nodes[path or "/"] = props
        child = fdt.first_subnode(node)
        while child >= 0:
            walk(child, f"{path}/{fdt.get_name(child)}")
            child = fdt.next_subnode(child)
    walk(0, "")
    return nodes


def regions(reg):  # two address cells, one size cell
    return [(hi << 32 | lo, (hi << 32 | lo) + size)
            for hi, lo, size in struct.iter_unpack(">3I", reg)]


def overlap(a, b):
    return a[0] < b[1] and b[0] < a[1]


obj = ROOT / "build" / f"uniloader-{BOARD}"
image = (obj / "blob/Image").read_bytes()
ramdisk = (obj / "blob/ramdisk").read_bytes()
dtb = (obj / "blob/dtb").read_bytes()
loader = (obj / "uniLoader").read_bytes()
boot = (ROOT / f"build/out/boot-{BOARD}-UNVALIDATED.img").read_bytes()

check(image[56:60] == b"ARMd", "kernel is an arm64 Image")
text_offset, image_size = struct.unpack_from("<2Q", image, 8)
check(text_offset == 0, "kernel may be placed at any 2 MiB boundary")
check(PAYLOAD % (2 * MIB) == 0, f"payload address {PAYLOAD:#x} is 2 MiB aligned")
check(loader[56:60] == b"ARMd", "uniLoader carries an arm64 Image header")
for name, blob in (("kernel", image), ("ramdisk", ramdisk), ("DTB", dtb)):
    check(loader.count(blob) == 1, f"uniLoader embeds the {name} unchanged")

ksize, _, rsize, *_, page, version = struct.unpack_from("<9I", boot, 8)
check(boot[:8] == b"ANDROID!" and page == 2048 and version == 1, "Android boot image v1, 2048-byte pages")
check(boot[page:page + ksize] == loader and rsize == 0, "boot image holds exactly uniLoader")
check(len(boot) <= 32 * MIB, f"boot image fits the 32 MiB partition ({len(boot) / MIB:.1f} MiB)")

used = {
    "kernel (with BSS)": (PAYLOAD, PAYLOAD + image_size),
    "ramdisk placeholder": (RAMDISK, RAMDISK + len(ramdisk)),
    "relocated uniLoader": (TEXT, TEXT + len(loader) + 2 * MIB),
}
names = list(used)
for i, a in enumerate(names):
    for b in names[i + 1:]:
        check(not overlap(used[a], used[b]), f"{a} and {b} do not overlap")
check(not overlap((SBOOT_KERNEL, SBOOT_KERNEL + len(loader)), used["relocated uniLoader"]),
      "uniLoader relocation does not overwrite its source")
check(used["relocated uniLoader"][1] <= SBOOT_RAMDISK, "uniLoader stays below S-Boot's ramdisk address")

dt = tree(dtb)
banks = [r for n, p in dt.items() if n.startswith("/memory@") for r in regions(p["reg"])]
reserved = {n: r for n, p in dt.items() if n.startswith("/reserved-memory/") and "reg" in p
            for r in regions(p["reg"])}
check(sum(e - s for s, e in banks) == 0x3D500000 + 2 * 0x40000000, "memory banks match the stock map")
for name, span in used.items():
    check(any(s <= span[0] and span[1] <= e for s, e in banks), f"{name} lies in RAM")
    hit = [n for n, r in reserved.items() if overlap(r, span)]
    check(not hit, f"{name} avoids reserved memory {hit or ''}".rstrip())
items = sorted(reserved.items(), key=lambda kv: kv[1])
check(all(a[1][1] <= b[1][0] for a, b in zip(items, items[1:])), "reserved regions do not overlap")
for want in ((0xE0000000, 0xE0D00000), (0xEC000000, 0xED400000), (0xF5400000, 0xFCC00000)):
    check(want in reserved.values(), f"firmware region {want[0]:#x} is reserved")
check("linux,initrd-start" not in dt["/chosen"], "DTB names no external initrd")
check((ROOT / "build/out/initramfs.cpio.gz").read_bytes() in image, "kernel contains the initramfs")

# Owner's rules: no charger control in the first-boot profile. The DVFS tables
# and CPU rail regulators come from the platform patch; the SD profile adds the
# microSD rails.
text = "\n".join(n + " " + p.get("compatible", b"").decode("latin1") for n, p in dt.items()
                 if p.get("status", b"okay\0") != b"disabled\0").lower()
check("operating-points-v2" in text, "CPU operating points present")
check("samsung,s2mu004-charger" in text, "S2MU004 charger node present")
check("samsung,s2mpu08-acpm-buck2" in text and "samsung,s2mpu08-acpm-buck3" in text,
      "CPU rail regulators present")
if BOARD == "wisdom":
    check("acpm-ldo" not in text, "no PMIC LDO node in the eMMC profile")
else:
    check("samsung,s2mpu08-acpm-ldo35" in text and "samsung,s2mpu08-acpm-ldo2" in text,
          "microSD rail regulators present")
for path in ("/soc@0/gpu@11500000", "/soc@0/dsi@14870000", "/soc@0/display-controller@14860000"):
    check(dt[path].get("status") == b"disabled\0", f"{path} disabled")

print(f"{failures} failure(s)")
sys.exit(bool(failures))
