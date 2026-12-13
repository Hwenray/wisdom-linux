# SPDX-License-Identifier: GPL-2.0-only
"""Read-only stand-in for the few libfdt calls that dtschema makes.

pylibfdt has no Windows or Cygwin wheel and needs SWIG to build. Offsets are
indices into a parsed tree rather than byte offsets; dtschema treats them as
opaque, with a negative value meaning "not found".
"""
import struct

FDT_ERR_NOTFOUND = 1
QUIET_NOTFOUND = (FDT_ERR_NOTFOUND,)


class Property(bytearray):
    def __init__(self, name, value):
        super().__init__(value)
        self.name = name


class Fdt:
    def __init__(self, data):
        data = bytes(data)
        magic, _, struct_off, strings = struct.unpack_from(">4I", data)
        if magic != 0xD00DFEED:
            raise ValueError("bad device tree magic")
        self._names, self._child, self._next = [], [], []
        self._props, self._first_prop, self._last_prop = [], [], set()
        stack, pos = [], struct_off
        while True:
            token, = struct.unpack_from(">I", data, pos)
            pos += 4
            if token == 1:
                end = data.index(b"\0", pos)
                node = len(self._names)
                self._names.append(data[pos:end].decode())
                self._child.append(-1)
                self._next.append(-1)
                self._first_prop.append(-1)
                if stack:
                    parent, last = stack[-1]
                    if last < 0:
                        self._child[parent] = node
                    else:
                        self._next[last] = node
                    stack[-1] = (parent, node)
                stack.append((node, -1))
                pos = (end + 4) & ~3
            elif token == 2:
                stack.pop()
            elif token == 3:
                size, name = struct.unpack_from(">2I", data, pos)
                start = strings + name
                prop = Property(data[start:data.index(b"\0", start)].decode(),
                                data[pos + 8:pos + 8 + size])
                node = stack[-1][0]
                if self._first_prop[node] < 0:
                    self._first_prop[node] = len(self._props)
                else:
                    self._last_prop.discard(len(self._props) - 1)
                self._last_prop.add(len(self._props))
                self._props.append(prop)
                pos = (pos + 8 + size + 3) & ~3
            elif token == 9:
                break
            elif token != 4:
                raise ValueError(f"bad token {token}")

    def first_subnode(self, node, quiet=()):
        # libfdt yields the root for offset -1.
        return 0 if node < 0 else self._child[node]

    def next_subnode(self, node, quiet=()):
        return self._next[node]

    def first_property_offset(self, node, quiet=()):
        return self._first_prop[node]

    def next_property_offset(self, prop, quiet=()):
        return -1 if prop in self._last_prop else prop + 1

    def get_property_by_offset(self, prop):
        return self._props[prop]

    def get_name(self, node):
        return self._names[node]
