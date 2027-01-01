"""The native params structs as the guest lays them out: clang's record layout dump of a probe that includes every
header holding a part, compiled in 32 bit pointer mode (DETIP_NATIVE_POINTER_BITS=32), where each native struct has the
guest's layout (docs/detip_native.md, The native program). Used by gen.py.

Records(dump) parses the dump into Record objects by qualified name: each field with its guest offset, its type as clang
spells it and, for a record typed field, its own fields nested (clang expands them inline). An array of records is not
expanded by clang; its element record is looked up by name among the dumped records.
"""
import os
import re
import subprocess

CLANG = r"C:\LLVM\bin\clang++.exe"
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NATIVE = ROOT


class Field:
    def __init__(self, offset, type_text, name, depth, bits=None):
        self.offset = offset
        self.type = type_text
        self.name = name
        self.depth = depth
        self.bits = bits
        self.fields = []  # a record typed field's own fields, nested by clang

    def __repr__(self):
        return "%d %s %s" % (self.offset, self.type, self.name)


class Record:
    def __init__(self, kind, name):
        self.kind = kind  # struct, union, class
        self.name = name  # qualified
        self.fields = []
        self.size = 0
        self.align = 0

    @property
    def short(self):
        return self.name.split("::")[-1]


LINE = re.compile(r"^\s*(\d+)(?::(\d+)-(\d+))? \|( *)(.*)$")
RECORD_TYPE = re.compile(r"^(struct|union|class) (\S+)(?: (\S+))?$")


def parse(text):
    """Every record of a -fdump-record-layouts-complete dump, by qualified name."""
    records = {}
    for block in text.split("*** Dumping AST Record Layout")[1:]:
        lines = block.strip("\n").split("\n")
        head = LINE.match(lines[0])
        if not head:
            continue
        kind_name = RECORD_TYPE.match(head.group(5).strip())
        if not kind_name:
            continue
        record = Record(kind_name.group(1), kind_name.group(2))
        stack = [(0, record)]
        for line in lines[1:]:
            size = re.search(r"\[sizeof=(\d+), (?:dsize=\d+, )?align=(\d+)", line)
            if size:
                record.size = int(size.group(1))
                record.align = int(size.group(2))
                break
            m = LINE.match(line)
            if not m:
                continue
            depth = len(m.group(4)) // 2
            body = m.group(5).strip()
            bits = (int(m.group(2)), int(m.group(3))) if m.group(2) else None
            rt = RECORD_TYPE.match(body)
            if rt and rt.group(3):
                field = Field(int(m.group(1)), rt.group(1) + " " + rt.group(2), rt.group(3), depth, bits)
            else:
                space = body.rfind(" ")
                field = Field(int(m.group(1)), body[:space], body[space + 1:], depth, bits)
            while stack and stack[-1][0] >= depth:
                stack.pop()
            parent = stack[-1][1]
            parent.fields.append(field)
            stack.append((depth, field))
        records.setdefault(record.name, record)
    return records


def compile_probe(headers, bits, work, dump_layouts):
    """The probe including `headers` compiled with `bits` pointer bits: (compiled, clang's output)."""
    probe = os.path.join(work, "objparams_probe.cpp")
    with open(probe, "w", newline="\n") as f:
        for header in headers:
            f.write('#include "%s"\n' % header)
    args = [CLANG, "-std=c++23", "-DDETIP_NATIVE_POINTER_BITS=%d" % bits, "-DNOMINMAX", "-DWIN32_LEAN_AND_MEAN", "-msse4.1",
            "-I", NATIVE, "-isystem", os.path.join(NATIVE, "thirdparty", "json"), "-fsyntax-only", probe]
    if dump_layouts:
        args[-1:-1] = ["-Xclang", "-fdump-record-layouts-complete"]
    result = subprocess.run(args, capture_output=True, text=True, errors="replace")
    return result.returncode == 0, result.stdout if dump_layouts else result.stderr


def groups(families, work):
    """Headers that compile together, family by family: native module headers do not all compile in one translation
    unit (pending headers redeclare what other modules define), so a family's headers are taken in order and a new
    group starts wherever the next one does not compile with the group so far. Each group becomes one translation unit
    of member tables. families: [(family, [headers])]; gives [(family, [headers])]."""
    out = []
    for family, headers in families:
        current = []
        for header in headers:
            if current and not compile_probe(current + [header], 32, work, False)[0]:
                out.append((family, current))
                current = []
            current.append(header)
            if len(current) == 1:
                ok, errors = compile_probe(current, 32, work, False)
                if not ok:
                    raise SystemExit("%s does not compile alone:\n%s" % (header, errors[:3000]))
        if current:
            out.append((family, current))
    return out


def dump(headers, bits, work):
    """The layouts of every complete record the headers define, compiled with `bits` pointer bits."""
    ok, text = compile_probe(headers, bits, work, True)
    if not ok:
        raise SystemExit("the probe of %s does not compile" % ", ".join(headers))
    return parse(text)
