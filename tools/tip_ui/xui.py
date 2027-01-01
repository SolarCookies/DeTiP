#!/usr/bin/env python3
"""XUI packages of Viva Pinata: Trouble in Paradise: the XUIZ container, the XUIB (XUR version 5) binary scene format,
and a reader that turns every scene and skin into a plain object tree (docs/re/ui_style.md).

An aid_xuipackage_* asset is a caff whose .data section is an XUIZ archive of .xur files. Each .xur is an XUIB file:
a header, a section table (STRN strings, VECT vectors, QUAT quaternions, CUST figure paths, DATA objects) and a tree of
objects whose properties are encoded against the property tables of the XUI classes the game registers. Those tables
are built at run time by the XEX, so xui_classes.json (exported from the IDB) lists them: for every class its base
class and its properties in order, with the XUI property type of each.

Run with python -I. Used by tip_ui.py; on its own it prints one package's tree:
  python -I xui.py aid_xuipackage_pinata_starmenu
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))

# XUI property types (XUI_EPT_*), as the property definitions store them at +20
BOOL, INTEGER, UNSIGNED, FLOAT, STRING, COLOR, VECTOR, QUATERNION, OBJECT, CUSTOM = range(1, 11)
INDEXED = 1  # property definition flag: the property holds a counted list of values


def _be(fmt, data, offset):
    return struct.unpack_from(">" + fmt, data, offset)


def read_xuiz(data):
    """The files of an XUIZ archive: [(name, bytes)]. Layout: "XUIZ", u32 version, u32 size, u32 0, u32 header size,
    u16 count, then per file u32 size, u32 offset (from the end of the header), u8 name length, UTF-16 name."""
    if data[:4] != b"XUIZ":
        raise ValueError("not an XUIZ archive")
    _, _, _, header_size, count = _be("IIIIH", data, 4)
    at, files = 0x16, []
    for _ in range(count):
        size, offset, name_len = _be("IIB", data, at)
        at += 9
        name = data[at:at + 2 * name_len].decode("utf-16-be")
        at += 2 * name_len
        start = 0x16 + header_size + offset
        files.append((name, data[start:start + size]))
    return files


class ClassTable:
    """Property definitions of every registered XUI class, from xui_classes.json."""

    def __init__(self, path=os.path.join(HERE, "xui_classes.json")):
        with open(path) as f:
            raw = json.load(f)
        self.classes = raw["classes"]
        self.subs = raw["subs"]

    def chain(self, name):
        """The class and its bases, root first."""
        out = []
        while name:
            if name not in self.classes:
                raise KeyError(f"unknown XUI class {name}")
            out.append(name)
            name = self.classes[name]["base"]
        return out[::-1]

    def props(self, name):
        return self.classes[name]["props"]

    def sub_props(self, prop):
        return self.subs[prop["sub"]]


class Xur:
    """One XUIB file: its tables and its object tree.

    Header: "XUIB", u32 version 5, u32 flags, u16 tool version 12, u32 file size, u16 section count, ten u32 counts
    when flags bit 0 is set (only used to size the loader's memory), then {4cc, u32 offset, u32 size} per section."""

    def __init__(self, data, classes):
        if data[:4] != b"XUIB":
            raise ValueError("not an XUIB file")
        version, flags, _, _, section_count = _be("IIHIH", data, 4)
        if version != 5:
            raise ValueError(f"XUIB version {version}, expected 5")
        at = 20 + (40 if flags & 1 else 0)
        self.sections = {}
        for _ in range(section_count):
            tag, offset, size = _be("4sII", data, at)
            at += 12
            self.sections[tag.decode("latin-1")] = data[offset:offset + size]
        self.strings = self._strings(self.sections.get("STRN", b""))
        vect = self.sections.get("VECT", b"")
        self.vectors = [_be("3f", vect, i) for i in range(0, len(vect) - len(vect) % 12, 12)]
        quat = self.sections.get("QUAT", b"")
        self.quats = [_be("4f", quat, i) for i in range(0, len(quat) - len(quat) % 16, 16)]
        self.cust = self.sections.get("CUST", b"")
        self.classes = classes
        self._data = self.sections["DATA"]
        self._at = 0
        self.root = self._object()

    @staticmethod
    def _strings(blob):
        out, at = [], 0
        while at + 2 <= len(blob):
            n = _be("H", blob, at)[0]
            at += 2
            out.append(blob[at:at + 2 * n].decode("utf-16-be"))
            at += 2 * n
        return out

    # -- reading primitives ------------------------------------------------------------------------------------------

    def _u8(self):
        v = self._data[self._at]
        self._at += 1
        return v

    def _u16(self):
        v = _be("H", self._data, self._at)[0]
        self._at += 2
        return v

    def _u32(self):
        v = _be("I", self._data, self._at)[0]
        self._at += 4
        return v

    def _f32(self):
        v = _be("f", self._data, self._at)[0]
        self._at += 4
        return v

    def _string(self, index):
        return self.strings[index - 1] if index else ""

    def _packed_count(self):
        """A count: one byte, or with bit 7 set the low bits give the width (1, 2 or 4) of the count that follows."""
        b = self._u8()
        if not b & 0x80:
            return b
        width = b & 0x7F
        return {1: self._u8, 2: self._u16, 4: self._u32}.get(width, lambda: 0)()

    # -- properties --------------------------------------------------------------------------------------------------

    def _value(self, prop):
        kind = prop["type"]
        if kind == BOOL:
            return bool(self._u8())
        if kind == INTEGER:
            v = self._u32()
            return v - (1 << 32) if v & 0x80000000 else v
        if kind == UNSIGNED:
            return self._u32()
        if kind == FLOAT:
            return round(self._f32(), 4)
        if kind == STRING:
            return self._string(self._u16())
        if kind == COLOR:
            return f"#{self._u32():08X}"
        if kind == VECTOR:
            return [round(x, 4) for x in self.vectors[self._u32()]]
        if kind == QUATERNION:
            return [round(x, 4) for x in self.quats[self._u32()]]
        if kind == OBJECT:
            self._u16()  # how many properties the object sets, for the loader's allocation
            return self._properties(self.classes.sub_props(prop))
        if kind == CUSTOM:
            return {"cust_offset": self._u32()}
        raise ValueError(f"property {prop['name']} has unknown type {kind}")

    def _properties(self, defs):
        """One class level of properties: a mask width byte (low 3 bits: 0, 1, 2 or 4), the mask (bit i set = property
        i present), then each present property's value (a counted list when the property is indexed)."""
        width = self._u8() & 7
        mask = {0: lambda: 0, 1: self._u8, 2: self._u16, 4: self._u32}[width]()
        out = {}
        for i, prop in enumerate(defs):
            if not mask & (1 << i):
                continue
            if prop["flags"] & INDEXED:
                out[prop["name"]] = [self._value(prop) for _ in range(self._packed_count())]
            else:
                out[prop["name"]] = self._value(prop)
        return out

    # -- objects and timelines ---------------------------------------------------------------------------------------

    def _object(self):
        """An object: u16 class name string, u8 flags (1 properties, 2 children, 4 timeline), then a u16 property count
        and one property level per class of the chain (root first), a u32 child count and the children, the timeline."""
        cls = self._string(self._u16())
        flags = self._u8()
        obj = {"class": cls}
        if flags & 1:
            self._u16()
            props = {}
            for name in self.classes.chain(cls):
                props.update(self._properties(self.classes.props(name)))
            obj["props"] = props
        children = []
        if flags & 2:
            children = [self._object() for _ in range(self._u32())]
            obj["children"] = children
        if flags & 4:
            obj["timeline"] = self._timeline(children)
        return obj

    def _timeline(self, children):
        """Named frames (u32 count; u16 name, u32 frame, u8 command, u16 target) and, when the object has children, sub
        timelines: u32 count; per sub timeline u16 child id, u32 property count, the property paths, u32 key count and
        the keyframes (u32 frame, u8 interpolation, three ease bytes, one value per animated property)."""
        named = []
        for _ in range(self._u32()):
            name, frame, command, target = self._u16(), self._u32(), self._u8(), self._u16()
            named.append({"name": self._string(name), "frame": frame, "command": command, "target": self._string(target)})
        tl = {"named_frames": named}
        if not children:
            return tl
        by_id = {c.get("props", {}).get("Id"): c for c in children}
        subs = []
        for _ in range(self._u32()):
            target = self._string(self._u16())
            child = by_id.get(target)
            if child is None:
                raise ValueError(f"timeline names a child {target!r} the object does not have")
            paths = [self._timeline_prop(child["class"]) for _ in range(self._u32())]
            keys = []
            for _ in range(self._u32()):
                frame = self._u32()
                interp = self._u8()
                ease = (self._u8(), self._u8(), self._u8())
                values = {}
                for name, prop in paths:
                    if prop["type"] not in (OBJECT, CUSTOM):
                        values[name] = self._value(prop)
                keys.append({"frame": frame, "interp": interp, "ease": ease, "values": values})
            subs.append({"target": target, "props": [p[0] for p in paths], "keys": keys})
        tl["sub_timelines"] = subs
        return tl

    def _timeline_prop(self, cls):
        """A property path: u8 depth (bit 7: a u32 list index follows the path), then a class depth byte and a property
        index byte, then one sub property index byte per further level."""
        head = self._u8()
        depth, indexed = head & 0x7F, head & 0x80
        prop, name = None, ""
        if depth:
            up, index = self._u8(), self._u8()
            chain = self.classes.chain(cls)
            level = chain[len(chain) - 1 - up]
            prop = self.classes.props(level)[index]
            name = prop["name"]
            for _ in range(depth - 1):
                prop = self.classes.sub_props(prop)[self._u8()]
                name += "." + prop["name"]
        if indexed:
            name += f"[{self._u32()}]"
        return name, prop


def walk(obj, path=""):
    """Every object of a tree with its path of ids."""
    oid = obj.get("props", {}).get("Id", "")
    here = f"{path}/{oid or obj['class']}"
    yield here, obj
    for child in obj.get("children", []):
        yield from walk(child, here)


def main(argv):
    sys.path.insert(0, os.path.join(HERE, "..", "fx"))
    import fx_assets
    index = fx_assets.AssetIndex(fx_assets.find_data_dir(None))
    classes = ClassTable()
    with open(index.pack_path, "rb") as f:
        for name in argv:
            caff = fx_assets.Caff(f, index.offsets[index.aid(name)])
            for file_name, blob in read_xuiz(caff.asset_data(0)):
                xur = Xur(blob, classes)
                print(f"== {file_name}")
                for path, obj in walk(xur.root):
                    print(path, obj["class"], json.dumps(obj.get("props", {})))


if __name__ == "__main__":
    main(sys.argv[1:])
