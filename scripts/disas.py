#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""
disas.py - annotate a symbolized kernel ELF (from vmlinux-to-elf) with capstone.

Usage:
  python disas.py <vmlinux.elf> <symbol-or-address> [count]

Annotations:
  - adrp+add / adrp+ldr pairs resolved to the target address, with the nearest
    symbol name and a printable string preview when the target looks like .rodata.
  - bl / b targets resolved to symbol names.
"""
import sys, bisect, struct, re

from elftools.elf.elffile import ELFFile
import capstone


class Kernel:
    def __init__(self, path):
        self.path = path
        self.f = open(path, "rb")
        self.e = ELFFile(self.f)
        self.data = open(path, "rb").read()
        self.sections = []
        for s in self.e.iter_sections():
            if s["sh_addr"] and s["sh_size"]:
                self.sections.append((s["sh_addr"], s["sh_addr"] + s["sh_size"], s["sh_offset"], s.name))
        self.syms = []
        for s in self.e.get_section_by_name(".symtab").iter_symbols():
            if s.name and s["st_value"]:
                self.syms.append((s["st_value"], s.name))
        self.syms.sort()
        self.addrs = [x[0] for x in self.syms]

    def read(self, addr, n):
        for start, end, off, _ in self.sections:
            if start <= addr < end:
                o = off + (addr - start)
                return self.data[o:o + n]
        return b""

    def name(self, addr):
        i = bisect.bisect_right(self.addrs, addr) - 1
        if i < 0:
            return "?"
        a, n = self.syms[i]
        return n if a == addr else "%s+0x%x" % (n, addr - a)

    def sym_addr(self, name):
        for a, n in self.syms:
            if n == name:
                return a
        return None

    def string_at(self, addr, limit=64):
        b = self.read(addr, limit)
        m = re.match(rb"[\x20-\x7e\t]{4,}", b)
        if m:
            return m.group(0).decode("ascii", "replace")
        return None


def disas(k, name, count=200):
    addr = None
    try:
        addr = int(name, 0)
    except ValueError:
        addr = k.sym_addr(name)
    if addr is None:
        print("symbol not found:", name)
        return
    code = k.read(addr, 4 * count)
    md = capstone.Cs(capstone.CS_ARCH_ARM64, capstone.CS_MODE_LITTLE_ENDIAN)
    md.detail = True
    print(";; %s @ 0x%x" % (k.name(addr), addr))
    last_adrp = {}
    MASK = 0xFFFFFFFFFFFFFFFF
    for insn in md.disasm(code, addr):
        note = ""
        m = insn.mnemonic
        ops = insn.operands
        if m == "adrp" and len(ops) == 2:
            last_adrp[ops[0].reg] = ops[1].imm & MASK
        elif m in ("add", "sub") and len(ops) == 3 and ops[1].type == capstone.arm64.ARM64_OP_REG:
            base = ops[1].reg
            if base in last_adrp:
                imm = ops[2].imm & MASK if ops[2].type == capstone.arm64.ARM64_OP_IMM else 0
                tgt = (last_adrp[base] + imm) & MASK
                s = k.string_at(tgt)
                note = " ; -> %s%s" % (k.name(tgt), (' = "%s"' % s) if s else "")
        elif len(ops) >= 2 and ops[1].type == capstone.arm64.ARM64_OP_MEM and ops[1].mem.base in last_adrp:
            tgt = (last_adrp[ops[1].mem.base] + (ops[1].mem.disp & MASK)) & MASK
            s = k.string_at(tgt)
            note = " ; -> %s%s" % (k.name(tgt), (' = "%s"' % s) if s else "")
        if m in ("bl", "b", "cbz", "cbnz") and len(ops) >= 1:
            imm = None
            if ops[0].type == capstone.arm64.ARM64_OP_IMM:
                imm = ops[0].imm
            elif len(ops) > 1 and ops[1].type == capstone.arm64.ARM64_OP_IMM:
                imm = ops[1].imm
            if imm is not None:
                note = " ; -> %s" % k.name(imm & MASK)
        print("  0x%x: %-8s %-28s%s" % (insn.address, m, insn.op_str, note))


if __name__ == "__main__":
    k = Kernel(sys.argv[1])
    disas(k, sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 200)
