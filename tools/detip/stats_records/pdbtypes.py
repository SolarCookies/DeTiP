"""Dump struct layouts from the beta PDB's TPI stream. usage: pdbtypes.py <pdb> <regex of names> [--flat]"""
import os
import re
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from pdb_msf import read_streams

BASE = {0x03: ("void", 0), 0x10: ("char", 1), 0x20: ("uchar", 1), 0x68: ("int8", 1), 0x69: ("uint8", 1), 0x11: ("short", 2), 0x21: ("ushort", 2), 0x72: ("int16", 2), 0x73: ("uint16", 2), 0x12: ("long", 4), 0x22: ("ulong", 4), 0x74: ("int32", 4), 0x75: ("uint32", 4), 0x13: ("int64", 8), 0x23: ("uint64", 8), 0x76: ("int64", 8), 0x77: ("uint64", 8), 0x40: ("float", 4), 0x41: ("double", 8), 0x30: ("bool", 1), 0x70: ("char", 1), 0x71: ("wchar", 2), 0x7a: ("char16", 2), 0x7b: ("char32", 4)}


def numeric(buf, pos):
    v = struct.unpack_from("<H", buf, pos)[0]
    pos += 2
    if v < 0x8000:
        return v, pos
    fmt = {0x8000: "<b", 0x8001: "<h", 0x8002: "<H", 0x8003: "<i", 0x8004: "<I", 0x8009: "<q", 0x800A: "<Q"}[v]
    val = struct.unpack_from(fmt, buf, pos)[0]
    return val, pos + struct.calcsize(fmt)


def cstr(buf, pos):
    end = buf.index(b"\0", pos)
    return buf[pos:end].decode("latin-1"), end + 1


class Types:
    def __init__(self, path):
        tpi = read_streams(path)[2]
        _ver, hdr, begin, end, nbytes = struct.unpack_from("<5I", tpi, 0)
        pos = hdr
        self.recs = {}
        ti = begin
        while ti < end:
            length, kind = struct.unpack_from("<HH", tpi, pos)
            self.recs[ti] = (kind, tpi[pos + 4:pos + 2 + length])
            pos += 2 + length
            ti += 1
        self.by_name = {}
        for ti, (kind, data) in self.recs.items():
            if kind in (0x1504, 0x1505, 0x1506, 0x1507):
                info = self.udt(ti)
                if info and not info["fwd"]:
                    self.by_name[info["name"]] = ti

    def udt(self, ti):
        kind, d = self.recs[ti]
        if kind in (0x1504, 0x1505):
            count, prop, field, derived, vshape = struct.unpack_from("<HHIII", d, 0)
            size, p = numeric(d, 16)
            name, p = cstr(d, p)
            return {"kind": "struct", "name": name, "size": size, "field": field, "fwd": bool(prop & 0x80)}
        if kind == 0x1506:
            count, prop, field = struct.unpack_from("<HHI", d, 0)
            size, p = numeric(d, 8)
            name, p = cstr(d, p)
            return {"kind": "union", "name": name, "size": size, "field": field, "fwd": bool(prop & 0x80)}
        if kind == 0x1507:
            count, prop, utype, field = struct.unpack_from("<HHII", d, 0)
            name, p = cstr(d, 12)
            return {"kind": "enum", "name": name, "size": self.size(utype), "field": field, "utype": utype, "fwd": bool(prop & 0x80)}
        return None

    def resolve(self, ti):
        if ti < 0x1000:
            return ti
        kind, d = self.recs[ti]
        if kind in (0x1504, 0x1505, 0x1506, 0x1507):
            info = self.udt(ti)
            if info["fwd"] and info["name"] in self.by_name:
                return self.by_name[info["name"]]
        if kind == 0x1001:
            return self.resolve(struct.unpack_from("<I", d, 0)[0])
        return ti

    def size(self, ti):
        ti = self.resolve(ti)
        if ti < 0x1000:
            if ti & 0xF00:
                return 4
            return BASE.get(ti & 0xFF, ("?", 0))[1]
        kind, d = self.recs[ti]
        if kind == 0x1002:
            return 4
        if kind == 0x1503:
            return numeric(d, 8)[0]
        if kind == 0x1205:
            return self.size(struct.unpack_from("<I", d, 0)[0])
        info = self.udt(ti)
        return info["size"] if info else 0

    def name(self, ti):
        ti = self.resolve(ti)
        if ti < 0x1000:
            if ti & 0xF00:
                return BASE.get(ti & 0xFF, ("?",))[0] + "*"
            return BASE.get(ti & 0xFF, ("base%x" % ti,))[0]
        kind, d = self.recs[ti]
        if kind == 0x1002:
            return self.name(struct.unpack_from("<I", d, 0)[0]) + "*"
        if kind == 0x1503:
            elem = struct.unpack_from("<I", d, 0)[0]
            total = numeric(d, 8)[0]
            es = self.size(elem)
            return "%s[%d]" % (self.name(elem), total // es if es else 0)
        if kind == 0x1205:
            t, length, posn = struct.unpack_from("<IBB", d, 0)
            return "%s:%d@%d" % (self.name(t), length, posn)
        if kind == 0x1008:
            return "fn"
        info = self.udt(ti)
        return info["name"] if info else "kind%x" % kind

    def members(self, ti):
        ti = self.resolve(ti)
        info = self.udt(ti)
        if info is None or info["field"] == 0:
            return []
        out = []
        field = info["field"]
        while field:
            kind, d = self.recs[field]
            field = 0
            pos = 0
            while pos < len(d):
                if d[pos] >= 0xF0:
                    pos += d[pos] & 0x0F
                    continue
                leaf = struct.unpack_from("<H", d, pos)[0]
                pos += 2
                if leaf == 0x150D:
                    attr, t = struct.unpack_from("<HI", d, pos)
                    off, pos = numeric(d, pos + 6)
                    nm, pos = cstr(d, pos)
                    out.append(("member", nm, t, off))
                elif leaf == 0x1502:
                    attr = struct.unpack_from("<H", d, pos)[0]
                    val, pos = numeric(d, pos + 2)
                    nm, pos = cstr(d, pos)
                    out.append(("enum", nm, val, 0))
                elif leaf == 0x150E:
                    attr, t = struct.unpack_from("<HI", d, pos)
                    nm, pos = cstr(d, pos + 6)
                elif leaf == 0x1510:
                    pad, t = struct.unpack_from("<HI", d, pos)
                    nm, pos = cstr(d, pos + 6)
                elif leaf == 0x150F:
                    cnt, ml = struct.unpack_from("<HI", d, pos)
                    nm, pos = cstr(d, pos + 6)
                elif leaf == 0x1511:
                    attr, t = struct.unpack_from("<HI", d, pos)
                    pos += 6
                    if ((attr >> 2) & 7) in (4, 6):
                        pos += 4
                    nm, pos = cstr(d, pos)
                elif leaf == 0x1400:
                    attr, t = struct.unpack_from("<HI", d, pos)
                    off, pos = numeric(d, pos + 6)
                    out.append(("base", "base", t, off))
                elif leaf == 0x1409:
                    pos += 6
                elif leaf == 0x1404:
                    pad, nxt = struct.unpack_from("<HI", d, pos)
                    pos += 6
                    field = nxt
                else:
                    raise ValueError("leaf %x" % leaf)
        return out

    def dump(self, name, seen, out):
        ti = self.by_name.get(name)
        if ti is None or name in seen:
            return
        seen.add(name)
        info = self.udt(ti)
        out.append("%s %s  // size %d" % (info["kind"], name, info["size"]))
        nested = []
        for kind, nm, t, off in self.members(ti):
            if kind == "enum":
                out.append("  %s = %d" % (nm, t))
                continue
            out.append("  +%-5d %-40s %s  (%d)" % (off, self.name(t), nm, self.size(t)))
            r = self.resolve(t)
            while r >= 0x1000 and self.recs[r][0] in (0x1503, 0x1002):
                if self.recs[r][0] == 0x1002:
                    r = 0
                    break
                r = self.resolve(struct.unpack_from("<I", self.recs[r][1], 0)[0])
            if r >= 0x1000 and self.udt(r):
                nested.append(self.udt(r)["name"])
        out.append("")
        for n in nested:
            self.dump(n, seen, out)


if __name__ == "__main__":
    types = Types(sys.argv[1])
    pat = re.compile(sys.argv[2])
    out = []
    seen = set()
    for n in sorted(types.by_name):
        if pat.fullmatch(n):
            types.dump(n, seen, out)
    print("\n".join(out))
