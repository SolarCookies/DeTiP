"""The objparams records: from the native params structs and every objparams asset of the game's pack, the member
tables the objparams loader fills the records by (assets/loaders/objparams/objparams_<family>.cpp and
objparams_kinds.cpp) and the parts the objparams converter reads the assets by (install/converters/objparams.cpp,
between its "generated" markers). docs/native_install.md 10.4, Objparams.

usage: python tools/detip/objparams_records/gen.py [<game folder holding Beta>] [--check]

The records are the native program's own params structs, the ones each class's construct reads (classes.py says which
parts a class's parameters are made of). Their guest layout comes from clang's record layout dump in 32 bit pointer mode
(layout.py), where every native struct is laid out as the guest's. Each member is held against every asset of the
kinds that use it and typed:

  f32, i32, u32, i16, u16, i8, u8   numbers by width and sign, as the struct declares them
  char[N]                            text (a char array whose bytes are clean text, NUL padded, in every asset)
  aid                                eight bytes naming an asset (an 8 byte array that holds zero or an aid of the index)
  hex[N]                             bytes the struct does not name yet (unknown_<offset>) that hold something in an
                                     asset: a string of hex digits
  runtime[N]                         bytes the game sets when it makes the object (the parameters' own aid, pointers):
                                     zero in every asset and not in the json
  zero[N]                            padding and unknown bytes zero in every asset: not in the json, and an asset that
                                     holds anything there is refused
  size                               the parameters' size, which the loader writes as the native record's

Every byte of a part is in one member or in the struct's padding, which must be zero. --check prints what would change
without writing.
"""
import collections
import os
import re
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "..", "fx"))

import classes  # noqa: E402
import layout  # noqa: E402

ROOT = layout.ROOT
NATIVE = layout.NATIVE
LOADER_DIR = os.path.join(NATIVE, "assets", "loaders", "objparams")
CONVERTER = os.path.join(NATIVE, "install", "converters", "objparams.cpp")

CLASS_ID = (74, 64)  # objParams_s.classId: +74, 64 characters

SCALARS = {"float": ("f32", 4), "uint32_t": ("u32", 4), "int32_t": ("i32", 4), "uint16_t": ("u16", 2), "int16_t": ("i16", 2), "uint8_t": ("u8", 1), "int8_t": ("i8", 1), "char": ("char", 1)}
CPP_SCALAR = {"f32": "kF32", "u32": "kU32", "i32": "kI32", "u16": "kU16", "i16": "kI16", "u8": "kU8", "i8": "kI8", "char": "kChar", "aid": "kAid", "hex": "kHex", "runtime": "kRuntime", "zero": "kZero", "size": "kSize"}


# ---------------------------------------------------------------------------------------------------------------------
# The assets
# ---------------------------------------------------------------------------------------------------------------------

def load_assets(game, install_index):
    """Every objparams asset's bytes by name, and every asset's name by its aid: the pack's, and the install's
    index.csv's where there is one (it also names the texts, which the pack does not hold)."""
    import fx_assets as fa
    index = fa.AssetIndex(fa.find_data_dir(game))
    assets = {}
    with open(index.pack_path, "rb") as f:
        for name in index.names_of_type("objparams"):
            caff = fa.Caff(f, index.offsets[index.aid(name)])
            if caff.num_assets != 1 or caff.num_sections != 1:
                raise SystemExit("%s: not one asset in one section" % name)
            assets[name] = caff.asset_data(0)
    names = dict(index.by_aid)
    if os.path.exists(install_index):
        with open(install_index, encoding="utf-8-sig") as f:
            for line in f.read().splitlines()[1:]:
                cells = line.split(",")
                if len(cells) > 2 and cells[1]:
                    names.setdefault(int(cells[1], 16), cells[0])
    return assets, names


def class_of(data):
    start, count = CLASS_ID
    text = data[start:start + count].split(b"\0")[0].decode("latin-1")
    return text[len("objDefId_"):] if text.startswith("objDefId_") else text


def kind_of(name, data):
    return classes.BY_NAME.get(name) or class_of(data)


# ---------------------------------------------------------------------------------------------------------------------
# The native structs
# ---------------------------------------------------------------------------------------------------------------------

def struct_headers():
    """Every params struct the native program defines (struct <name>Params_s {), by name: the header that defines it.
    Pending headers only where no other defines it."""
    found = collections.defaultdict(list)
    pattern = re.compile(r"^\s*struct (\w+Params_s) \{", re.M)
    for folder, _dirs, files in os.walk(os.path.join(NATIVE, "game")):
        for file in files:
            if not file.endswith(".h"):
                continue
            path = os.path.join(folder, file)
            with open(path, encoding="utf-8", errors="replace") as f:
                for m in pattern.finditer(f.read()):
                    found[m.group(1)].append(os.path.relpath(path, NATIVE).replace("\\", "/"))
    headers = {}
    for name, paths in found.items():
        paths.sort(key=lambda p: ("pending" in p, len(p)))
        headers[name] = paths[0]
    return headers


def family_of(header):
    """The family a part's header belongs to, which names its translation unit of member tables."""
    parts = header.split("/")
    if parts[1] == "entity" and len(parts) > 3:
        return parts[2].replace("entity_", "")  # avatar, scenecontrol, state, mind, ...
    if parts[1] == "entity":
        return "entity"
    return parts[1]  # avatar, actor, obj, scene, cursor, pinataactor, ...


class Leaf:
    """A member of a part as the guest holds it: its path in the part (a C++ member access, which is also its place in
    the json), its type, how many, and its offset in the part."""

    def __init__(self, path, scalar, count, offset, width, name, dims=()):
        self.dims = tuple(dims)  # an array's dimensions as declared
        self.path = path
        self.scalar = scalar  # f32 ... char, or ptr for a Ptr or Fn
        self.count = count
        self.offset = offset
        self.width = width
        self.name = name  # the member's own name, last step of its path

    @property
    def bytes(self):
        return self.width * self.count


ARRAY = re.compile(r"^(.*?)((?:\[\d+\])+)$")


def flatten(fields, prefix, base, records, out):
    """The leaves of a record's fields (clang's nested fields), every array of records expanded by index. base: where
    the record clang dumped these fields in starts in the part."""
    for f in fields:
        if f.bits:
            raise SystemExit("%s%s: a bit field" % (prefix, f.name))
        path = prefix + f.name
        offset = base + f.offset
        if f.type.startswith("class detip::native::Ptr<") or f.type.startswith("class detip::native::Fn<"):
            out.append(Leaf(path, "ptr", 1, offset, 4, f.name))
            continue
        if f.type.startswith("union "):
            raise SystemExit("%s: a union" % path)
        if f.fields:
            # clang gives a nested record's fields at their offsets in the outermost record.
            flatten(f.fields, path + ".", base, records, out)
            continue
        m = ARRAY.match(f.type)
        element, dims = (m.group(1), [int(d) for d in re.findall(r"\d+", m.group(2))]) if m else (f.type, [])
        count = 1
        for d in dims:
            count *= d
        if element in SCALARS:
            scalar, width = SCALARS[element]
            if scalar == "char" and len(dims) == 2:
                # A table of texts: one text a row.
                for row in range(dims[0]):
                    out.append(Leaf("%s[%d]" % (path, row), "char", dims[1], offset + row * dims[1], 1, f.name))
                continue
            out.append(Leaf(path, scalar, count, offset, width, f.name, dims))
            continue
        if element.startswith("Ptr<") or element.startswith("Fn<"):
            out.append(Leaf(path, "ptr", count, offset, 4, f.name))
            continue
        record = find_record(element, records)
        if len(dims) != 1:
            raise SystemExit("%s: an array of records of %d dimensions" % (path, len(dims)))
        for i in range(dims[0]):
            flatten(record.fields, "%s[%d]." % (path, i), offset + i * record.size, records, out)


def find_record(spelled, records):
    short = spelled.split("::")[-1]
    found = [r for r in records.values() if r.short == short]
    if len(found) != 1:
        raise SystemExit("%s: %d records of that name" % (spelled, len(found)))
    return found[0]


# ---------------------------------------------------------------------------------------------------------------------
# Typing the leaves against the assets
# ---------------------------------------------------------------------------------------------------------------------

def be(data, offset, width):
    return int.from_bytes(data[offset:offset + width], "big")


def is_text(raw):
    end = raw.find(b"\0")
    end = len(raw) if end < 0 else end
    return all(b == 0 for b in raw[end:]) and all(0x20 <= b < 0x7F for b in raw[:end])


LOCTEXT_TYPE = 16  # the texts' type number (game/asset/asset_type.cpp)
AID_NAME = re.compile(r"(^|[a-z_])(aid|Aid|AID)|Aid$|^aid")


def type_leaf(leaf, values, aid_names, part):
    """The leaf's json type given its raw bytes in every asset of the part (values: [bytes])."""
    zero = all(not any(v) for v in values)
    if leaf.path.endswith("objParamsAid") and leaf.scalar == "u8" and leaf.count == 8:
        if not zero:
            raise SystemExit("%s.%s: an asset holds its own aid" % (part, leaf.path))
        return "runtime"
    if leaf.scalar == "ptr":
        if not zero:
            raise SystemExit("%s.%s: a pointer is not zero in an asset" % (part, leaf.path))
        return "runtime"
    if leaf.name == "size" and leaf.path.split(".")[-2:-1] in (["__objParameters"], ["objParams"], ["params"]) and leaf.scalar == "u16":
        return "size"
    unknown = leaf.name.startswith("unknown") or leaf.name.startswith("pad") or leaf.name.startswith("_pad")
    if unknown and zero:
        return "zero"
    if leaf.scalar == "u8" and leaf.dims and leaf.dims[-1] == 8 and not unknown:
        # Eight byte rows (one or a table of them) that hold zero or aids of the index: aids.
        # An aid the index does not name (a text of a language's bundle no asset lists) still has a type's number.
        words = [be(v, i, 8) for v in values for i in range(0, len(v), 8)]
        known = [w for w in words if w != 0]
        types = {aid >> 57 for aid in aid_names}
        if all(w in aid_names or (w >> 57) in types and (w >> 57) == LOCTEXT_TYPE for w in known) and (known or AID_NAME.search(leaf.name)):
            return "aid"
    if leaf.scalar == "u8" and leaf.count > 8 and all(is_text(v) for v in values) and not zero:
        # A byte array that holds one text in every asset (a name the struct keeps as bytes): text.
        return "char"
    if unknown:
        return "hex"
    if leaf.scalar == "char":
        bad = [v for v in values if not is_text(v)]
        if bad:
            raise SystemExit("%s.%s: not text in %d assets (%r)" % (part, leaf.path, len(bad), bad[0][:32]))
    return leaf.scalar


# ---------------------------------------------------------------------------------------------------------------------
# The output
# ---------------------------------------------------------------------------------------------------------------------

def count_of(leaf, scalar):
    """How many values the tables give a leaf: bytes for runtime, zero and hex, rows of 8 for aids, else its count."""
    if scalar in ("runtime", "zero", "hex"):
        return leaf.bytes
    if scalar == "aid":
        return leaf.bytes // 8
    return leaf.count


def item_text(leaf, scalar):
    count = count_of(leaf, scalar)
    if scalar in ("runtime", "zero", "hex", "char") or (scalar == "aid" and count > 1):
        return "%s[%d] %s@%d" % (scalar, count, leaf.path, leaf.offset)
    if scalar in ("aid", "size"):
        return "%s %s@%d" % (scalar, leaf.path, leaf.offset)
    if scalar == "char" or leaf.count > 1:
        return "%s[%d] %s@%d" % (scalar, leaf.count, leaf.path, leaf.offset)
    return "%s %s@%d" % (scalar, leaf.path, leaf.offset)


def converter_block(parts, kinds, by_name):
    lines = ["constexpr PartText kParts[] = {"]
    for name in sorted(parts):
        p = parts[name]
        lines.append('    {"%s", %d, %d,' % (name, p["size"], p["align"]))
        items = [item_text(leaf, scalar) for leaf, scalar in p["leaves"]]
        for i, item in enumerate(items):
            lines.append('     "%s;"%s' % (item, "}," if i == len(items) - 1 else ""))
    lines.append("};")
    lines.append("")
    lines.append("constexpr KindText kKinds[] = {")
    for kind in sorted(kinds):
        lines.append('    {"%s", "%s"},' % (kind, " ".join(kinds[kind])))
    lines.append("};")
    lines.append("")
    lines.append("constexpr NamedText kNamed[] = {")
    for name in sorted(by_name):
        lines.append('    {"%s", "%s"},' % (name, by_name[name]))
    lines.append("};")
    return "\n".join(lines)


GROUP_HEAD = """// The objparams records' member tables, {family} family (docs/native_install.md 10.4, Objparams): for each params
// struct below, every member an objparams asset's json gives or the asset holds, with where it is in the native struct
// and in the console's asset, for the objparams loader (objparams.cpp) and its check. Written by
// tools/detip/objparams_records/gen.py from the structs as they are; run it again when one changes.

#include <cstddef>
#include <utility>

#include "assets/loaders/objparams/objparams_members.h"
{includes}

namespace detip::native::assets::objparams {{

// clang-format off
"""


def cpp_part(name, p):
    qualified = "::" + p["qualified"]
    lines = ["namespace part_%s {" % name, "using P = %s;" % qualified, "constexpr Member kMembers[] = {"]
    for leaf, scalar in p["leaves"]:
        count = count_of(leaf, scalar)
        lines.append('    DETIP_OBJPARAMS_MEMBER(%s, %s, %d, %d),' % (leaf.path, CPP_SCALAR[scalar], count, leaf.offset))
    lines.append("};")
    lines.append("}  // namespace part_%s" % name)
    lines.append('extern const Part kPart_%s{"%s", sizeof(part_%s::P), alignof(part_%s::P), %d, %d, part_%s::kMembers};' % (name, name, name, name, p["size"], p["align"], name))
    return "\n".join(lines)


def group_file(family, headers, parts):
    head = GROUP_HEAD.format(family=family, includes="\n".join('#include "%s"' % h for h in headers))
    body = "\n\n".join(cpp_part(name, parts[name]) for name in sorted(parts))
    return head + body + "\n// clang-format on\n\n}  // namespace detip::native::assets::objparams\n"


KINDS_HEAD = """// The objparams kinds (docs/native_install.md 10.4, Objparams): each class an objparams asset names, and the native
// params structs its parameters are made of, in order (classes.py of the generator says why); then the assets read
// by name rather than by class. Written by tools/detip/objparams_records/gen.py; the parts are defined in the
// objparams_<family>.cpp files beside this one.

#include <algorithm>
#include <string_view>

#include "assets/loaders/objparams/objparams_members.h"

namespace detip::native::assets::objparams {

// clang-format off
"""


def kinds_file(kinds, by_name):
    parts = sorted({p for ps in kinds.values() for p in ps})
    lines = [KINDS_HEAD.rstrip("\n")]
    lines += ["extern const Part kPart_%s;" % p for p in parts]
    lines.append("")
    lines.append("namespace {")
    lines.append("")
    for kind in sorted(kinds):
        lines.append("constexpr const Part* kParts_%s[] = {%s};" % (kind, ", ".join("&kPart_%s" % p for p in kinds[kind])))
    lines.append("")
    lines.append("constexpr Kind kKinds[] = {")
    for kind in sorted(kinds):
        lines.append('    {"%s", kParts_%s},' % (kind, kind))
    lines.append("};")
    lines.append("")
    lines.append("constexpr Named kNamed[] = {")
    for name in sorted(by_name):
        lines.append('    {"%s", "%s"},' % (name, by_name[name]))
    lines.append("};")
    lines.append("")
    lines.append("}  // namespace")
    lines.append("// clang-format on")
    lines.append("")
    lines.append("std::span<const Kind> Kinds() { return kKinds; }")
    lines.append("")
    lines.append("std::span<const Named> NamedAssets() { return kNamed; }")
    lines.append("")
    lines.append("const Kind* FindKind(std::string_view name) {")
    lines.append("  const auto found = std::find_if(std::begin(kKinds), std::end(kKinds), [&](const Kind& kind) { return kind.name == name; });")
    lines.append("  return found == std::end(kKinds) ? nullptr : &*found;")
    lines.append("}")
    lines.append("")
    lines.append("}  // namespace detip::native::assets::objparams")
    return "\n".join(lines) + "\n"


def read_text(path):
    """A file's text with LF line endings, and the line ending it was written with (a checkout may have either)."""
    with open(path, encoding="utf-8", newline="") as f:
        raw = f.read()
    return raw.replace("\r\n", "\n"), "\r\n" if "\r\n" in raw else "\n"


def write(path, text, check, changed):
    old, newline = read_text(path) if os.path.exists(path) else (None, "\n")
    if old == text:
        return
    changed.append(os.path.relpath(path, ROOT))
    if not check:
        with open(path, "w", encoding="utf-8", newline=newline) as f:
            f.write(text)


def replace_generated(path, block, check, changed):
    text, _ = read_text(path)
    begin = text.index("// ---- generated: begin ----\n") + len("// ---- generated: begin ----\n")
    end = text.index("// ---- generated: end ----")
    write(path, text[:begin] + block + "\n" + text[end:], check, changed)


# ---------------------------------------------------------------------------------------------------------------------

def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    check = "--check" in sys.argv
    game = args[0] if args else os.path.join(ROOT, "game_files")
    assets, aid_names = load_assets(game, os.path.join(ROOT, "out", "install", "full", "content", "index.csv"))
    headers = struct_headers()
    own = set(headers)

    kinds = {}
    asset_kind = {}
    for name, data in sorted(assets.items()):
        kind = kind_of(name, data)
        parts = classes.parts_of(kind, own)
        if parts is None:
            raise SystemExit("%s: no parts for the class %r" % (name, kind))
        kinds[kind] = parts
        asset_kind[name] = kind
    by_name = {n: k for n, k in classes.BY_NAME.items() if n in assets}

    needed = sorted({p for parts in kinds.values() for p in parts})
    missing = [p for p in needed if p not in headers]
    if missing:
        raise SystemExit("no header defines " + ", ".join(missing))
    work = tempfile.mkdtemp(prefix="objparams_")
    families = collections.defaultdict(list)
    for header in sorted({headers[p] for p in needed}):
        families[family_of(header)].append(header)
    grouped = layout.groups(sorted(families.items()), work)

    # Each part's record from the dump of its own group (a name may mean another struct in another group).
    parts = {}
    group_of = {}
    for family, group in grouped:
        records = layout.dump(group, 32, work)
        for part in needed:
            if headers[part] not in group:
                continue
            found = [r for r in records.values() if r.short == part]
            if len(found) != 1:
                raise SystemExit("%s: %d records of that name in the dump of %s" % (part, len(found), family))
            leaves = []
            flatten(found[0].fields, "", 0, records, leaves)
            parts[part] = {"qualified": found[0].name, "size": found[0].size, "align": found[0].align, "raw": leaves}
            group_of[part] = (family, tuple(group))

    # Where each part sits in each asset, by the guest's alignment rule.
    placed = collections.defaultdict(list)  # part -> [(asset, offset)]
    for name, data in assets.items():
        offset = 0
        for part in kinds[asset_kind[name]]:
            p = parts[part]
            offset = (offset + p["align"] - 1) & ~(p["align"] - 1)
            placed[part].append((name, offset))
            offset += p["size"]
        if offset != len(data):
            raise SystemExit("%s: its kind %s's parts are %d bytes, the asset %d" % (name, asset_kind[name], offset, len(data)))

    # The leaves typed against every asset; the bytes no leaf covers must be zero.
    summary = collections.Counter()
    for part, p in parts.items():
        typed = []
        covered = bytearray(p["size"])
        for leaf in p["raw"]:
            values = [assets[a][o + leaf.offset:o + leaf.offset + leaf.bytes] for a, o in placed[part]]
            scalar = type_leaf(leaf, values, aid_names, part)
            typed.append((leaf, scalar))
            summary[scalar] += 1
            for i in range(leaf.bytes):
                covered[leaf.offset + i] = 1
        for a, o in placed[part]:
            for i, c in enumerate(covered):
                if not c and assets[a][o + i]:
                    raise SystemExit("%s: %s +%d is in no member and not zero" % (a, part, i))
        p["leaves"] = typed

    changed = []
    by_group = collections.defaultdict(dict)
    for part, (family, group) in group_of.items():
        by_group[(family, group)][part] = parts[part]
    index = collections.Counter()
    names = []
    for (family, group), members in sorted(by_group.items()):
        index[family] += 1
        file = "objparams_%s%s.cpp" % (family, "" if index[family] == 1 else "_%d" % index[family])
        names.append(file)
        write(os.path.join(LOADER_DIR, file), group_file(family, group, members), check, changed)
    for stale in sorted(os.listdir(LOADER_DIR)) if os.path.isdir(LOADER_DIR) else []:
        if re.fullmatch(r"objparams_\w+\.cpp", stale) and stale not in names and stale not in ("objparams_kinds.cpp",):
            changed.append("remove " + stale)
            if not check:
                os.remove(os.path.join(LOADER_DIR, stale))
    write(os.path.join(LOADER_DIR, "objparams_kinds.cpp"), kinds_file(kinds, by_name), check, changed)
    replace_generated(CONVERTER, converter_block(parts, kinds, by_name), check, changed)

    print("%d assets, %d kinds, %d parts in %d files; members: %s" % (len(assets), len(kinds), len(parts), len(names), ", ".join("%s %d" % kv for kv in sorted(summary.items()))))
    print(("would change: " if check else "changed: ") + (", ".join(changed) if changed else "nothing"))


if __name__ == "__main__":
    main()
