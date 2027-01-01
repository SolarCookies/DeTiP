"""From fields.json: the stats parts (a struct each), their fields and bases; the converter's part table, the records'
structs and the loader's member tables (C++ text)."""
import json, re, collections
import retail

D = json.load(open('fields.json'))
PT = D['pathtype']
COMMON = D['common']
WIDTH = {'aid': 8, 'u8': 1, 'i8': 1, 'u16': 2, 'i16': 2}
CTYPE = {'f32': 'float', 'i32': 'int32_t', 'u32': 'uint32_t', 'cue': 'uint32_t', 'xui': 'uint32_t', 'u8': 'uint8_t', 'i8': 'int8_t', 'u16': 'uint16_t', 'i16': 'int16_t'}
LTYPE = {'cue': 'u32', 'xui': 'u32'}
SCALAR = {'f32': 'kF32', 'i32': 'kI32', 'u32': 'kU32', 'cue': 'kU32', 'xui': 'kU32', 'u8': 'kU8', 'i8': 'kI8', 'u16': 'kU16', 'i16': 'kI16', 'aid': 'kAid'}
BASES = {'statsActorCommon_s', 'statsAvatarCommon_s', 'statsAvatarBifCommon_s', 'statsCommon_s'}


def width(t):
    return int(t[5:-1]) if t.startswith('char[') else WIDTH.get(t, 4)


def beta_common_member(struct):
    """The member of a beta struct that holds statsCommon_s, if it has one directly."""
    ti = retail.T.by_name.get(struct)
    if ti is None:
        return None
    for kind, name, t, off in retail.T.members(ti):
        if kind == 'member' and retail.T.name(t) == 'statsCommon_s':
            return name
    return None


PREFIX = {'statsCommon_s': None}  # struct -> a beta path prefix it sits at, for its members' types
PARTS = collections.OrderedDict()  # struct -> {'bases': [(member, struct)], 'leaves': [(relpath, type, guest offset)]}


def part(struct):
    return PARTS.setdefault(struct, {'bases': [], 'leaves': []})


def add_leaf(struct, rel, t, o):
    p = part(struct)
    if (rel, t, o) not in p['leaves']:
        p['leaves'].append((rel, t, o))


def add_base(struct, member, base):
    p = part(struct)
    if (member, base) not in p['bases']:
        p['bases'].append((member, base))


KIND_STRUCT = collections.OrderedDict()
for kind, info in D['kinds'].items():
    struct = info['struct']
    KIND_STRUCT[kind] = struct
    if struct == 'statsCommon_s':
        continue
    for o, t, n, j in info['fields']:
        parts = n.split('.')
        owner, start = struct, 0
        for i in range(len(parts) - 1):
            prefix = '.'.join(parts[:i + 1])
            if PT.get(struct + ':' + prefix) in BASES:
                add_base(owner, parts[i] if i == start else '.'.join(parts[start:i + 1]), PT[struct + ':' + prefix])
                owner, start = PT[struct + ':' + prefix], i + 1
        add_leaf(owner, '.'.join(parts[start:]), t, o)
        PREFIX.setdefault(owner, struct + ':' + '.'.join(parts[:start]) + ('.' if start else ''))
for struct in list(PARTS):
    m = beta_common_member(struct)
    if m:
        add_base(struct, m, 'statsCommon_s')
        PARTS[struct]['bases'].sort(key=lambda b: b[1] != 'statsCommon_s')
for o, t, n in COMMON:
    add_leaf('statsCommon_s', n, t, o)
PARTS.move_to_end('statsCommon_s', last=False)


def joined(leaves):
    """Arrays of scalars joined: (relpath, type, count, guest offset)."""
    out = []
    for rel, t, o in sorted(leaves, key=lambda x: x[2]):
        m = re.match(r'^(.*)\[(\d+)\]$', rel)
        if m and out and out[-1][0] == m.group(1) and out[-1][1] == t and o == out[-1][3] + width(t) * out[-1][2]:
            out[-1] = (out[-1][0], t, out[-1][2] + 1, out[-1][3])
        elif m:
            out.append((m.group(1), t, 1, o))
        else:
            out.append((rel, t, 1, o))
    return out


COMMON_TYPES = {'assetFilters': 'statsCommon_AssetFilters_s', 'pricing': 'statsCommon_Pricing_s'}

# Beta types whose name another module of the native program already uses, given a stats name of their own.
TYPE_RENAME = {'mlRot_s': 'statsAvatarProjectile_RotationSpeed_s'}


def type_name(struct, path, part):
    """The struct name of a nested member's type, the beta's (unnamed ones named after their parent and member)."""
    if part == 'statsCommon_s':
        return COMMON_TYPES[path]
    t = PT.get(PREFIX[part] + path)
    if t is None:
        raise KeyError(PREFIX[part] + path)
    if t.endswith('<unnamed-tag>'):
        parent = type_name(struct, path.rsplit('.', 1)[0], part) if '.' in path else struct
        member = re.sub(r'\[\d+\]$', '', path.rsplit('.', 1)[-1]).lstrip('_')
        return parent[:-2] + '_' + member[0].upper() + member[1:] + '_s'
    t = t.split('::')[-1]
    return TYPE_RENAME.get(t, t)


if __name__ == '__main__':
    for s, p in PARTS.items():
        print(s, 'bases', p['bases'], len(p['leaves']))
    json.dump({'parts': PARTS, 'kinds': KIND_STRUCT}, open('parts.json', 'w'), indent=0)


# ---------------------------------------------------------------------------------------------------------------------
# C++ text

def converter_text():
    lines = []
    for s, p in PARTS.items():
        items = ['base %s %s' % (b, m) for m, b in p['bases']]
        for rel, t, c, o in joined(p['leaves']):
            ty = LTYPE.get(t, t)
            if c > 1:
                ty = '%s[%d]' % (ty, c)
            items.append('%s %s@%d' % (ty, rel, o))
        lines.append('    {"%s",' % s)
        for i, item in enumerate(items):
            lines.append('     "%s;"%s' % (item, '},' if i == len(items) - 1 else ''))
    return '\n'.join(lines)


def tree_of(leaves):
    tree = collections.OrderedDict()
    for rel, t, c, o in leaves:
        parts = rel.split('.')
        node = tree
        for part_ in parts[:-1]:
            node = node.setdefault(part_, collections.OrderedDict())
        node[parts[-1]] = (t, c, o)
    return tree


STRUCTS = collections.OrderedDict()


def emit_struct(name, tree, prefix, part, bases=()):
    lines = [('%s %s;' % (b, m), 'base') for m, b in bases]
    seen_arrays = set()
    for member, sub in tree.items():
        if isinstance(sub, tuple):
            t, c, o = sub
            arr = '[%d]' % c if c > 1 else ''
            if t == 'aid':
                decl = 'uint8_t %s%s[kAidSize];' % (member, arr)
            elif t.startswith('char'):
                decl = 'char %s[%d];' % (member, width(t))
            else:
                decl = '%s %s%s;' % (CTYPE[t], member, arr)
            lines.append((decl, '+%d' % o if not prefix else ''))
            continue
        m = re.match(r'^(.*)\[(\d+)\]$', member)
        if m:
            base = m.group(1)
            if base in seen_arrays:
                continue
            seen_arrays.add(base)
            count = sum(1 for k in tree if re.match(r'^%s\[\d+\]$' % re.escape(base), k))
            tname = type_name(part, prefix + member, part)
            emit_struct(tname, sub, prefix + member + '.', part)
            lines.append(('%s %s[%d];' % (tname, base, count), ''))
            continue
        tname = type_name(part, prefix + member, part)
        emit_struct(tname, sub, prefix + member + '.', part)
        lines.append(('%s %s;' % (tname, member), ''))
    if name in STRUCTS and STRUCTS[name] != lines:
        print('// CONFLICT', name, [l[0] for l in STRUCTS[name]], [l[0] for l in lines])
    STRUCTS[name] = lines


def records_text():
    for s in reversed(list(PARTS)):
        pass
    order = ['statsCommon_s', 'statsAvatarCommon_s', 'statsAvatarBifCommon_s', 'statsActorCommon_s'] + [s for s in PARTS if s not in BASES]
    for s in order:
        p = PARTS[s]
        emit_struct(s, tree_of(joined(p['leaves'])), '', s, p['bases'])
    out = []
    for name, lines in STRUCTS.items():
        out.append('struct %s {' % name)
        for decl, com in lines:
            out.append('  %s%s' % (decl, '  // ' + com if com and com != 'base' else ''))
        out.append('};\n')
    return '\n'.join(out)


def tables_text():
    out = []
    order = ['statsCommon_s', 'statsAvatarCommon_s', 'statsAvatarBifCommon_s', 'statsActorCommon_s'] + [s for s in PARTS if s not in BASES]
    for s in order:
        p = PARTS[s]
        out.append('// %s' % s)
        if p['bases']:
            out.append('inline constexpr StatsBase k%sBases[] = {%s};' % (s[0].upper() + s[1:-2], ', '.join('{"%s", &k%sPart, offsetof(%s, %s)}' % (m, b[0].upper() + b[1:-2], s, m) for m, b in p['bases'])))
        if p['leaves']:
            out.append('inline constexpr StatsMember k%sMembers[] = {' % (s[0].upper() + s[1:-2]))
        for rel, t, c, o in joined(p['leaves']):
            sc = 'kChar' if t.startswith('char') else SCALAR[t]
            n = width(t) if t.startswith('char') else c
            out.append('    {"%s", StatsScalar_e::%s, %d, offsetof(%s, %s), %d},' % (rel, sc, n, s, rel, o))
        if p['leaves']:
            out.append('};')
        bases = 'k%sBases' % (s[0].upper() + s[1:-2]) if p['bases'] else '{}'
        members = 'k%sMembers' % (s[0].upper() + s[1:-2]) if p['leaves'] else '{}'
        out.append('inline constexpr StatsPart k%sPart{"%s", %s, %s};\n' % (s[0].upper() + s[1:-2], s, members, bases))
    return '\n'.join(out)


if __name__ == '__main__':
    open('conv_parts.txt', 'w').write(converter_text())
    open('records.txt', 'w').write(records_text())
    open('tables.txt', 'w').write(tables_text())
    print('kinds', ', '.join('{"%s", "%s"}' % (k, s) for k, s in KIND_STRUCT.items()))
