"""The records' layouts, as the compiler lays them out: every field's offset, type and size.

    layout.records()      {record: Record}  -- Dgroup (the data segment) among them

Read from clang's record layout dump (-fdump-record-layouts-complete) of the port's headers, so a
field is found by its name in records.h or dgroup.h and never by an offset written by hand.
Cached in build/rules/layout.json, made again when a header changes.
"""
import hashlib
import json
import os
import re
import subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
CACHE = os.path.join(ROOT, 'build', 'rules', 'layout.json')
HEADERS = ['src/include/records.h', 'src/include/dgroup.h', 'src/port/mem.h']
SCALARS = {'int8_t': ('b', 1), 'uint8_t': ('B', 1), 'char': ('b', 1), 'int16_t': ('h', 2), 'uint16_t': ('H', 2),
           'int32_t': ('i', 4), 'uint32_t': ('I', 4)}
LINE = re.compile(r'^\s*(\d+) \|( *)(.*)$')


class Field:
    def __init__(self, name, type_, offset, children=None):
        self.name, self.type, self.offset = name, type_, offset
        self.children = children or {}         # an unnamed or named struct/union inside a record

    def to_json(self):
        return [self.name, self.type, self.offset, {k: v.to_json() for k, v in self.children.items()}]

    @staticmethod
    def from_json(j):
        return Field(j[0], j[1], j[2], {k: Field.from_json(v) for k, v in j[3].items()})


class Record:
    def __init__(self, name, size, fields):
        self.name, self.size, self.fields = name, size, fields


def _dump():
    src = os.path.join(ROOT, 'build', 'rules', 'layout.cpp')
    os.makedirs(os.path.dirname(src), exist_ok=True)
    # every record the headers declare, used once so that clang lays it out
    text = open(os.path.join(ROOT, 'src/include/records.h')).read()
    recs = sorted(set(re.findall(r'^struct (\w+) \{', text, re.M)))
    with open(src, 'w') as f:
        f.write('#include "port.h"\n')
        for r in recs + ['Dgroup']:
            f.write('int sizeof_%s = sizeof(%s);\n' % (r, r))
    r = subprocess.run(['clang++', '-std=c++17', '-fsigned-char', '-w', '-Isrc/include', '-Isrc/port', '-Isrc/game',
                        '-Ithird_party/libx86emu/include', '-Ithird_party/ymfm', '-fsyntax-only', '-Xclang',
                        '-fdump-record-layouts-complete', src], cwd=ROOT, capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit('layout: clang++ failed:\n' + r.stderr[-2000:])
    return r.stdout


def _parse(dump):
    records = {}
    for block in dump.split('*** Dumping AST Record Layout')[1:]:
        lines = block.strip('\n').split('\n')
        head = LINE.match(lines[0])
        if not head:
            continue
        m = re.match(r'(?:struct|class|union) (\w+)$', head.group(3).strip())
        if not m:
            continue                            # unnamed members are laid out inside their record
        name = m.group(1)
        size = int(re.search(r'sizeof=(\d+)', block).group(1))
        root = Field(name, name, 0)
        stack = [(0, root)]                     # (indent, field)
        for l in lines[1:]:
            mm = LINE.match(l)
            if not mm:
                continue
            off, indent, decl = int(mm.group(1)), len(mm.group(2)), mm.group(3).strip()
            dm = re.match(r'(.*\S)\s+(\w+)$', decl)
            if not dm:
                continue
            type_, fname = dm.group(1), dm.group(2)
            while stack and stack[-1][0] >= indent:
                stack.pop()
            parent = stack[-1][1]
            fld = Field(fname, re.sub(r'^(struct|union|class) ', '', type_), off)
            parent.children[fname] = fld
            if '(unnamed' in type_ or re.match(r'(struct|union) ', type_):
                stack.append((indent, fld))     # its own fields follow, deeper
        records[name] = Record(name, size, root.children)
    return records


def records():
    key = hashlib.sha256(b''.join(open(os.path.join(ROOT, h), 'rb').read() for h in HEADERS)).hexdigest()
    if os.path.exists(CACHE):
        j = json.load(open(CACHE))
        if j.get('key') == key:
            return {n: Record(n, r[0], {k: Field.from_json(v) for k, v in r[1].items()}) for n, r in j['records'].items()}
    recs = _parse(_dump())
    os.makedirs(os.path.dirname(CACHE), exist_ok=True)
    json.dump({'key': key, 'records': {n: [r.size, {k: v.to_json() for k, v in r.fields.items()}]
                                       for n, r in recs.items()}}, open(CACHE, 'w'))
    return recs


def array_dims(type_):
    """'Unit[301]' -> ('Unit', [301]); 'uint8_t[4][16]' -> ('uint8_t', [4, 16]); 'int16_t' -> ('int16_t', [])"""
    m = re.match(r'(.*?)((?:\[\d+\])+)$', type_)
    if not m:
        return type_, []
    return m.group(1).strip(), [int(x) for x in re.findall(r'\[(\d+)\]', m.group(2))]
