#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""
fdt.py - minimal, dependency-free Flattened Device Tree reader.
Usage:
  python fdt.py <file.dtb> [-o out.dts] [--json out.json] [--list] [--filter substr]
Handles multiple concatenated DTBs (Samsung dtb.img layout) with --scan.
"""
import struct, sys, json, argparse, os

FDT_MAGIC = 0xD00DFEED
FDT_BEGIN_NODE, FDT_END_NODE, FDT_PROP, FDT_NOP, FDT_END = 1, 2, 3, 4, 9


class FDTError(Exception):
    pass


class Node:
    __slots__ = ("name", "props", "children", "parent")

    def __init__(self, name, parent=None):
        self.name = name
        self.props = {}          # name -> (bytes, raw)
        self.children = []
        self.parent = parent

    def path(self):
        if self.parent is None:
            return "/"
        p = self.parent.path()
        return (p if p != "/" else "") + "/" + self.name

    def child(self, name):
        for c in self.children:
            if c.name == name:
                return c
        return None

    def get(self, name, default=None):
        v = self.props.get(name)
        return v[0] if v else default

    def get_str(self, name):
        v = self.props.get(name)
        if not v:
            return None
        return v[0].split(b"\x00")[0].decode("utf-8", "replace")

    def get_strlist(self, name):
        v = self.props.get(name)
        if not v:
            return []
        return [s.decode("utf-8", "replace") for s in v[0].split(b"\x00") if s]

    def get_u32(self, name):
        v = self.props.get(name)
        if not v or len(v[0]) < 4:
            return None
        return struct.unpack(">I", v[0][:4])[0]

    def walk(self):
        yield self
        for c in self.children:
            yield from c.walk()


def _pad4(n):
    return (n + 3) & ~3


def parse_fdt(data, offset=0):
    if len(data) - offset < 40:
        raise FDTError("too short")
    hdr = struct.unpack(">10I", data[offset:offset + 40])
    if hdr[0] != FDT_MAGIC:
        raise FDTError("bad magic 0x%08x at 0x%x" % (hdr[0], offset))
    (_, totalsize, off_struct, off_strings, off_rsv, version,
     last_comp, boot_cpuid, size_strings, size_struct) = hdr
    if off_struct + size_struct > totalsize or off_strings + size_strings > totalsize:
        raise FDTError("sizes out of range")
    base = offset
    strings = data[base + off_strings: base + off_strings + size_strings]
    p = base + off_struct
    end = p + size_struct
    root = None
    cur = None
    while p < end:
        tok = struct.unpack(">I", data[p:p + 4])[0]
        p += 4
        if tok == FDT_BEGIN_NODE:
            e = data.index(b"\x00", p)
            name = data[p:e].decode("utf-8", "replace")
            p = base + _pad4(p - base + (e - p) + 1)
            n = Node(name, cur)
            if cur is None:
                root = n
            else:
                cur.children.append(n)
            cur = n
        elif tok == FDT_END_NODE:
            if cur is not None:
                cur = cur.parent
        elif tok == FDT_PROP:
            ln, nameoff = struct.unpack(">II", data[p:p + 8])
            p += 8
            val = data[p:p + ln]
            p = base + _pad4(p - base + ln)
            nm = strings[nameoff:strings.index(b"\x00", nameoff)].decode("utf-8", "replace")
            if cur is not None:
                cur.props[nm] = (val, len(val))
        elif tok == FDT_NOP:
            continue
        elif tok == FDT_END:
            break
        else:
            raise FDTError("bad token 0x%x at 0x%x" % (tok, p - 4))
    if root is None:
        raise FDTError("no root node")
    return root, hdr


# ---------- DTS emitter ----------
DEF_STR_PROPS = set()


def _fmt_bytes(b):
    if len(b) == 0:
        return ""
    if b.endswith(b"\x00"):
        body = b[:-1]
        parts = body.split(b"\x00")
        printable = [p for p in parts if p]
        if printable and all(all(32 <= c < 127 for c in p) for p in printable) \
                and all(all(c == 0 or c in (9, 10, 13) or 32 <= c < 127 for c in p) for p in parts):
            if len(parts) == 1:
                return '"%s"' % parts[0].decode("utf-8").replace('\\', '\\\\').replace('"', '\\"')
            return ", ".join(
                ('"%s"' % p.decode("utf-8").replace('\\', '\\\\').replace('"', '\\"'))
                if p else '""' for p in parts)
    if len(b) % 4 == 0 and len(b) <= 256:
        vals = struct.unpack(">%dI" % (len(b) // 4), b)
        if len(vals) == 1:
            return "<0x%x>" % vals[0]
        return "<" + " ".join("0x%x" % v for v in vals) + ">"
    return "[" + " ".join("%02x" % x for x in b) + "]"


def emit_node(n, out, indent=0):
    ind = "\t" * indent
    if n.parent is None:
        out.append("/dts-v1/;\n")
        out.append("/ {\n")
    else:
        out.append("%s%s {\n" % (ind, n.name))
    for k in sorted(n.props):
        v = n.props[k][0]
        out.append("%s\t%s = %s;\n" % (ind, k, _fmt_bytes(v) or "True"))
    for c in n.children:
        emit_node(c, out, indent + 1)
    if n.parent is None:
        out.append("};\n")
    else:
        out.append("%s};\n" % ind)


def to_json(n, base_path=""):
    d = {"name": n.name, "path": n.path(), "properties": {}, "children": []}
    for k, (v, ln) in n.props.items():
        entry = {"len": ln}
        if ln and v.endswith(b"\x00") and all(9 <= c < 127 or c == 0 for c in v):
            entry["strings"] = [s.decode() for s in v.split(b"\x00") if s]
        if ln and ln % 4 == 0:
            entry["cells"] = list(struct.unpack(">%dI" % (ln // 4), v))
        entry["hex"] = v.hex()
        d["properties"][k] = entry
    d["children"] = [to_json(c) for c in n.children]
    return d


def scan_dtbs(data, min_size=0x100):
    """Find all FDT magic occurrences and attempt to parse. Samsung dtb.img concatenates DTBs."""
    res = []
    i = 0
    n = len(data)
    while True:
        i = data.find(b"\xd0\x0d\xfe\xed", i)
        if i < 0:
            break
        try:
            root, hdr = parse_fdt(data, i)
            totalsize = hdr[1]
            if totalsize < min_size:
                i += 4
                continue
            res.append((i, totalsize, root, hdr))
            i += max(totalsize, 4)
        except Exception:
            i += 4
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dtb")
    ap.add_argument("-o", "--out")
    ap.add_argument("--json")
    ap.add_argument("--list", action="store_true", help="list nodes with compatible")
    ap.add_argument("--scan", action="store_true", help="scan for multiple DTBs")
    ap.add_argument("--filter")
    args = ap.parse_args()
    data = open(args.dtb, "rb").read()
    if args.scan:
        found = scan_dtbs(data)
        print("%d FDT(s) found in %s" % (len(found), args.dtb))
        for off, size, root, hdr in found:
            model = root.get_str("model") or "?"
            comp = ", ".join(root.get_strlist("compatible"))
            print("  0x%08x size=%d model=%s compatible=%s" % (off, size, model, comp))
        return
    root, hdr = parse_fdt(data)
    if args.list:
        for n in root.walk():
            c = n.get_strlist("compatible")
            if c:
                print("%-60s %s" % (n.path(), ", ".join(c)))
        return
    if args.json:
        with open(args.json, "w", encoding="utf-8") as f:
            json.dump(to_json(root), f, indent=1)
        print("json ->", args.json)
    out = []
    emit_node(root, out)
    txt = "".join(out)
    if args.out:
        open(args.out, "w", encoding="utf-8").write(txt)
        print("dts ->", args.out, len(txt), "bytes")
    else:
        sys.stdout.write(txt)


if __name__ == "__main__":
    main()
