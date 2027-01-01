# Finds object messages whose sender and reader disagree about the layout.
#
# A message (obj::objMsg_s, a 4 byte id, then its fields) is often declared again in each file that uses it. In the
# original every field was 4 bytes, so a file that called a pointer it did not need a plain word still matched. Natively
# a pointer takes 8 bytes at an 8 byte boundary, so every field after it moves, and a sender and a reader that named the
# field differently miss each other. This compares, for each message id, the structs it is sent with against the structs
# it is read as: fields at the same place in the original must be at the same place natively.
#
# Usage: python tools/detip/message_layouts.py [id ...]
#   With ids, every struct seen for those ids is listed with its native offsets as well.
#
# It reads the source as text, so it is a guide and not a proof: it does not see a message handed through a helper, and
# a switch it follows wrongly can pair a struct with an id that is not its own. Check a report at both ends.

import collections
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2] / 'game'
FIRST_ID = 100  # ids below this are mostly the case labels of other switches

SIZES = {'float': 4, 'uint32_t': 4, 'int32_t': 4, 'int': 4, 'uint8_t': 1, 'int8_t': 1, 'char': 1, 'bool': 1,
         'uint16_t': 2, 'int16_t': 2, 'uint64_t': 8, 'int64_t': 8, 'double': 8, 'mlVec': 12, 'mlRot_s': 12, 'mlQuat': 16,
         'objMsg_s': 4, 'gameIdComplete_s': 4, 'supportPinataMsgBifRouting_s': 12, 'bifMsgWord_u': 4}

Field = collections.namedtuple('Field', 'name guest native pointer')


def align(offset, to):
    return (offset + to - 1) // to * to


def read_fields(body, constants):
    """The fields of a struct's body with their offsets in the original and natively; None when one does not read."""
    guest = native = 0
    fields = []
    for statement in body.split(';'):
        statement = re.sub(r'\s*(=.*|\{.*\})$', '', ' '.join(statement.split()))
        if not statement or statement.startswith(('static', 'using')):
            continue
        match = re.match(r'(?:const )?((?:\w+::)*Ptr<.*>|[\w:]+)\s*(\*?)\s*(\w+)((?:\[[^\]]*\])*)$', statement)
        if not match:
            return None
        kind, star, name, dimensions = match.groups()
        kind = kind if 'Ptr<' in kind else kind.split('::')[-1]
        pointer = 'Ptr<' in kind or bool(star)
        # A 64 bit word in a message stands where the original has a pointer sized one.
        wide = pointer or kind in ('uint64_t', 'int64_t')
        size = 8 if wide else SIZES.get(kind, 4)
        guest_size = 4 if wide else size
        count = 1
        for dimension in re.findall(r'\[([^\]]*)\]', dimensions):
            count *= int(dimension, 0) if re.fullmatch(r'0x[0-9A-Fa-f]+|\d+', dimension) else constants.get(dimension.split('::')[-1], 1)
        guest = align(guest, min(guest_size, 4))
        native = align(native, 8 if wide else min(size, 4))
        if kind != 'objMsg_s':
            fields.append(Field(name, guest, native, wide))
        guest += guest_size * count
        native += size * count
    return fields


class Source:
    """Every source file's text, with the structs and constants each declares."""

    def __init__(self):
        self.text = {}
        self.constants = collections.defaultdict(dict)
        self.structs = collections.defaultdict(dict)
        for path in sorted(ROOT.rglob('*')):
            if path.suffix in ('.cpp', '.h'):
                self.text[path] = re.sub(r'//.*', '', path.read_text(encoding='utf8', errors='replace'))
        for path, text in self.text.items():
            for match in re.finditer(r'constexpr (?:u?int32_t|int) (\w+) = (0x[0-9A-Fa-f]+|\d+)u?;', text):
                self.constants[match[1]][path] = int(match[2], 0)
        numbers = {name: next(iter(found.values())) for name, found in self.constants.items()}
        for path, text in self.text.items():
            for match in re.finditer(r'\bstruct (\w+) \{[ ]*\n([^{}]*(?:\{\}[^{}]*)*)\n[ ]*\};', text):
                if 'objMsg_s' in match[2]:
                    self.structs[match[1]][path] = read_fields(match[2], numbers)

    @staticmethod
    def nearest(found, path):
        """What a file sees under a name: its own declaration, else a header's."""
        if path in found:
            return found[path]
        return next((value for other, value in found.items() if other.suffix == '.h'), None)

    def struct(self, name, path):
        return self.nearest(self.structs.get(name, {}), path)

    def message_id(self, text, path):
        text = re.sub(r'^static_cast<\w+>\((.*)\)$', r'\1', text.strip()).split('::')[-1]
        number = re.fullmatch(r'(\d+)u?', text)
        return int(number[1]) if number else self.nearest(self.constants.get(text, {}), path)


def find_sends(source, path, text):
    """The (id, struct) pairs a file sends."""
    for match in re.finditer(r'objMsgInit\(&(\w+)(?:\.\w+)?, ([^;]+?)\);', text):
        before = text[max(0, match.start() - 3000):match.start()]
        declared = re.findall(r'([\w:]+)\s+%s(?:\{\}|\s*=\s*\{\})?;' % match[1], before)
        if declared:
            yield source.message_id(match[2], path), declared[-1].split('::')[-1]
    for match in re.finditer(r'\b(?:MakeMsg|NewMsg)<([\w:]+)>\(([^;]+?)\);', text):
        yield source.message_id(match[2], path), match[1].split('::')[-1]


def find_reads(source, path, text):
    """The (id, struct) pairs a file reads: the casts under each case label or test of an id, up to its end."""
    label = r'(\w+|static_cast<\w+>\(\w+\))'
    events = [(m.start(), 'id', m[1]) for m in re.finditer(r'case ' + label + ':', text)]
    events += [(m.start(), 'id', m[1]) for m in re.finditer(r'(?:id\)?|msgId) [!=]= ' + label + r'\)', text)]
    events += [(m.start(), 'cast', (m[1] or m[2]).split('::')[-1]) for m in re.finditer(r'AsMsg<(?:const )?([\w:]+)>\(|reinterpret_cast<(?:const )?([\w:]*[Mm]sg\w*)\*>\(msg', text)]
    events += [(m.start(), 'end', '') for m in re.finditer(r'\b(?:break|return)\b[^;]*;|\n\}', text)]
    ids, last = [], 'end'
    for _, kind, value in sorted(events):
        if kind == 'id':
            ids = (ids if last == 'id' else []) + [source.message_id(value, path)]
        elif kind == 'end':
            ids = ids if last == 'cast' else []
        else:
            for each in ids:
                yield each, value
        last = kind


def compare(sent, read):
    """The fields of `read` that are elsewhere, or as wide as a pointer on one side only, in `sent`."""
    by_guest = {field.guest: field for field in sent}
    for field in read:
        other = by_guest.get(field.guest)
        if other and not field.name.startswith(('unknown', 'unused', 'pad')) and (other.native != field.native or other.pointer != field.pointer):
            yield field, other


def main():
    source = Source()
    uses = collections.defaultdict(set)
    for path, text in source.text.items():
        for direction, pairs in (('sent', find_sends(source, path, text)), ('read', find_reads(source, path, text))):
            for number, name in pairs:
                fields = source.struct(name, path)
                if number is not None and number >= FIRST_ID and fields is not None:
                    uses[number].add((direction, name, path, tuple(fields)))
    wanted = [int(argument) for argument in sys.argv[1:]]
    for number in wanted:
        for direction, name, path, fields in sorted(uses[number], key=lambda use: use[:3]):
            print(f'{number} {direction} {name} [{path.name}]: ' + ', '.join(f'{f.name}@{f.native}' + ('*' if f.pointer else '') for f in fields))
    mismatched = 0
    for number in wanted or sorted(uses):
        reports = set()
        for sender in uses[number]:
            for other in uses[number]:
                if sender[0] == 'sent' and other is not sender:
                    for field, against in compare(sender[3], other[3]):
                        reports.add(f'  {other[1]}.{field.name}@{field.native} [{other[2].name}] is {sender[1]}.{against.name}@{against.native} [{sender[2].name}]')
        if reports:
            mismatched += 1
            print(f'message {number}')
            print('\n'.join(sorted(reports)))
    print(f'{mismatched} of {len(uses)} messages to check')


if __name__ == '__main__':
    main()
