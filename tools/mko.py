"""Deception's files of sections and its compiled scripts, read and written: what bosses.py and deadly_fighters.py share."""
import os, re, struct
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
read = lambda *p: open(os.path.join(*p), 'rb').read()
u32 = lambda d, at, n=1: list(struct.unpack_from('<%dI' % n, d, at))
put = lambda d, at, *v: struct.pack_into('<%dI' % len(v), d, at, *(x & 0xFFFFFFFF for x in v))

STEPS = ((303, 2), (541, 3), (611, 4), (1100, 8), (1375, 9), (1427, 10), (1481, 11), (1513, 12), (1570, 13), (1636, 14))    # as in src/arena.c
def functions():
    """The GameCube's number of each script function to the PS2's. Those the PS2 does not have follow at the end."""
    to, by, count = {}, 0, 1713
    for n in range(1, count + 1):
        by = max([by] + [b for a, b in STEPS if a <= n])
        if n + by <= count: to[n + by] = n
    for n in range(1, count + 1): to.setdefault(n, len(to) + 1)
    return to
FUNCTION = functions()
NAMES = re.search(r'ScriptEntryFn script_callable_function_table\[1713\] = \{(.*?)\};', open(ROOT + '/game/src/runtime/script_functions.c').read(), re.S)[1]
NAMES = re.findall(r'(\w+)\s*,', re.sub(r'/\*.*?\*/', '', NAMES) + ',')
assert len(NAMES) == 1713

# ---- scripts ----

class Script:
    def __init__(self, d):
        d = bytes(d); h = u32(d, 0, 8); p = 32
        def take(n):
            nonlocal p
            p += n; return d[p - n:p]
        self.functions = [list(struct.unpack('<3I', take(12))) for _ in range(h[0])]
        self.unused, self.defs = h[5], [list(struct.unpack('<4I', take(16))) for _ in range(h[6])]
        self.names, self.text, self.types, self.cells, self.code = (bytearray(take(n)) for n in (h[2], h[3], h[4], h[7], h[1]))
        assert p <= len(d) and len(d) - p < 128
    def bytes(self):
        while (len(self.names) + len(self.text) + len(self.types)) % 4: self.types += b'\0'
        out = struct.pack('<8I', len(self.functions), len(self.code), len(self.names), len(self.text), len(self.types), self.unused, len(self.defs), len(self.cells))
        out += b''.join(struct.pack('<3I', *f) for f in self.functions) + b''.join(struct.pack('<4I', *t) for t in self.defs)
        return out + bytes(self.names + self.text + self.types + self.cells + self.code)
    def string(self, where, at): return bytes(where[at - 1:where.index(b'\0', at - 1)])
    def add_string(self, where, s): where += s + b'\0'; return len(where) - len(s)
    def calls(self, start=0, end=None):
        """Each call: where its function's number is, that number, how many arguments follow two words later."""
        end = len(self.code) // 4 if end is None else end
        while start < end:
            f = u32(self.code, 4 * start)[0]
            if f == 0: start += 1; continue
            n = u32(self.code, 4 * start + 4)[0] & 0xFFFF
            yield start, f, n
            start += 2 + n

# ---- section files ----

class Section:
    """A list of pictures, models or animations."""
    def __init__(self, d):
        self.head = u32(d, 0, 7); n = self.head[4]; names = 28 + 16 * n; self.items = []
        for i in range(n):
            kind, at, size, name = u32(d, 28 + 16 * i, 4)
            self.items.append([kind, bytes(d[names + name:d.index(b'\0', names + name)]), bytes(d[at:at + size])])
    def find(self, name): return next((i for i in self.items if i[1] == name), None)
    def bytes(self):
        names = b''; rows = []; at = 28 + 16 * len(self.items) + sum(len(i[1]) + 1 for i in self.items); body = b''
        at = start = (at + 127) // 128 * 128
        for kind, name, data in self.items:
            rows.append((kind, at, len(data), len(names))); names += name + b'\0'
            data += bytes(-len(data) % 128); body += data; at += len(data)
        out = struct.pack('<7I', *self.head[:4], len(rows), len(names), at) + b''.join(struct.pack('<4I', *r) for r in rows) + names
        return out + bytes(start - len(out)) + body

class Files:
    """The disc's files as setup keeps them in data, and the lists of what each holds, which are compiled into the game. What is changed
    stays in memory until save, so that a tool that stops halfway leaves everything as it was."""
    def __init__(self, gen, data):
        self.gen, self.data, self.changed = gen, data, {}; self.listing = open(gen + '/src/runtime/mk_fileinfo_data.inc').read()
    def read(self, file): return self.changed[file] if file in self.changed else read(self.data, file)
    def save(self):
        """All the new files stand complete beside the old ones before the first takes its place."""
        new = [(os.path.join(self.data, file), d) for file, d in self.changed.items()] + [(self.gen + '/src/runtime/mk_fileinfo_data.inc', self.listing.encode())]
        try:
            for to, d in new:
                with open(to + '.new', 'wb') as f: f.write(d)
        except BaseException:
            for to, _ in new:
                if os.path.exists(to + '.new'): os.remove(to + '.new')
            raise
        for to, _ in new: os.replace(to + '.new', to)
        self.changed = {}
    def write(self, file, rows, contents):
        """A file with these parts, and its list: (variable, contents) after the entry for the file itself."""
        out = bytearray(); lines = ['    {&%s, 0, 0},' % rows]
        for variable, data in contents:
            out += bytes(-len(out) % 2048 or (0 if out else 2048)); lines.append('    {&%s, %d, %d},' % (variable, len(out), len(data))); out += data
        text = 'const MkFileEntry %s_file_table[%d] = {\n%s\n    {0, 0, 0},\n};' % (file, len(lines) + 1, '\n'.join(lines))
        old = re.search(TABLE % file, self.listing, re.S)
        self.listing = self.listing[:old.start()] + text + self.listing[old.end():] if old else self.listing + text + '\n'
        self.changed[file + '.ssf'] = bytes(out + bytes(-len(out) % 2048))
    def new_part(self, variable, name, file):
        """A part the PS2 has under the same name is the same part to the game."""
        for v, n in re.findall(r'MkFileInfo (\w+) = \{"([^"]+)"', self.listing):
            if n == name: return v
        kind = 4 if name.endswith('.ssf') else 3 if name.endswith('.mko') else 1
        first, rest = self.listing.split('\n', 1); self.listing = '%s\nextern MkFileInfo %s;\n%s' % (first, variable, rest)
        self.listing += 'MkFileInfo %s = {"%s", %s_file_table, %d};\n' % (variable, name, file, kind)
        return variable
    def parts(self, file): return parts(self.listing, file)
    def part(self, file, name): return next(self.read(file + '.ssf')[at:at + size] for _, n, at, size in self.parts(file) if n == name)
    def change(self, file, change, add=()):
        """Rewrites some parts of a file and adds others."""
        d = self.read(file + '.ssf'); all_parts = self.parts(file); assert all(n in {p[1] for p in all_parts} for n in change), change
        contents = [(v, change[n](d[at:at + size]) if n in change else d[at:at + size]) for v, n, at, size in all_parts[1:]]
        self.write(file, all_parts[0][0], contents + list(add))

TABLE = r'const MkFileEntry %s_file_table\[\d+\] = \{(.*?)\n\};'
def parts(text, file):
    names = dict(re.findall(r'MkFileInfo (\w+) = \{"([^"]+)"', text))
    return [(v, names[v], int(at, 0), int(size, 0)) for v, at, size in re.findall(r'\{&(\w+), (\w+), (\w+)\}', re.search(TABLE % file, text, re.S)[1])]
