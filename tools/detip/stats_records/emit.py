"""Writes the generated parts into the native files: the records (stats_types.h), the member tables (stats_members.h)
and the converter's parts (statspinata.cpp), each between its markers."""
import json, os, re
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..') + '/'
BEGIN, END = '// ---- generated: begin ----\n', '// ---- generated: end ----\n'


def splice(path, body):
    s = open(path, encoding='utf-8').read()
    a, b = s.index(BEGIN) + len(BEGIN), s.index(END)
    open(path, 'w', newline='\n', encoding='utf-8').write(s[:a] + body + s[b:])


records = open('records.txt').read().rstrip() + '\n'
splice(ROOT + 'game/stats/stats_types.h', records)

tables = open('tables.txt').read().rstrip() + '\n'
tables = re.sub(r'inline constexpr StatsPart (k[A-Za-z]+Part)\{"([A-Za-z_]+)", ', r'inline constexpr StatsPart \1{"\2", sizeof(\2), ', tables)
kinds = json.load(open('parts.json'))['kinds']
part = lambda s: 'k%sPart' % (s[0].upper() + s[1:-2])
tables += '\ninline constexpr StatsKind kStatsKinds[] = {\n' + ''.join('    {"%s", &%s},\n' % (k, part(s)) for k, s in kinds.items()) + '};\n'
splice(ROOT + 'game/stats/stats_members.h', tables)

parts = open('conv_parts.txt').read()
blocks = parts.split('\n    {"')
blocks = [blocks[0].lstrip()[2:] if i == 0 else b for i, b in enumerate(blocks)]
named = {b.split('"', 1)[0]: '    {"' + b.rstrip() for b in blocks}
first = ['statsCommon_s', 'statsAvatarCommon_s', 'statsAvatarBifCommon_s', 'statsActorCommon_s']
body = '\n'.join(named[k] for k in first + [k for k in named if k not in first]) + '\n'
body += '};\n\nconstexpr KindText kKinds[] = {\n' + ''.join('    {"%s", "%s"},\n' % (k, s) for k, s in kinds.items())
splice(ROOT + 'install/converters/statspinata.cpp', body)
print('written')
