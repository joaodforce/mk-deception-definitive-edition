#!/usr/bin/env python3
"""Makes data/words.bin, the texts of the other languages (src/words.c reads it).

    tools/words.py FOLDER [data]       FOLDER: the GameCube disc's files of sections, converted; setup.py runs this
    tools/words.py --list FOLDER LANGUAGE     what has no translation yet, for whoever writes languages/LANGUAGE.txt

Most of it comes from the player's own GameCube disc, which has Konquest, the biographies, the endings, chess and the Krypt in Spanish, German,
French and Italian beside the English. The rest is ours and lies in languages/: one line a text, English => translation. A text that
is the original game's is not written out there: a line then begins with # and its mark (see src/words.c). In both, a number can stand as
# for every number, \\n is a new line, and the letters that show a button stay as they are."""
import glob, os, re, struct, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NUMBER = {'spanish': 1, 'german': 2, 'french': 3, 'italian': 4, 'portuguese': 6}
FILES = '''bio_text kon_chaosrealm_1 kon_earthrealm_0 kon_earthrealm_1 kon_earthrealm_2 kon_edenia_1 kon_netherrealm_1 kon_nexus_1 kon_orderrealm_1 kon_outworld_1
    konquest_common kq_cr1_fight kq_ed1_fight kq_er1_fight kq_er2_fight kq_nexus_nis kq_nr1_fight kq_nx1_fight kq_or1_fight kq_ow1_fight krypt mk_chess'''.split()
KOFFINS, KOFFIN = 0x1B7, 40      # as in krypt.c
TO_PS2 = bytes.maketrans(b'<][|}{+=', b']<[|+={}')     # the letters that stand for buttons are others on that disc, see src/sprites.c

def mark(s):
    h = 14695981039346656037
    for c in s: h = (h ^ c) * 1099511628211 & 0xFFFFFFFFFFFFFFFF
    return h
def parts(d):
    n = struct.unpack_from('<I', d, 16)[0]
    for i in range(n):
        kind, at, size, _ = struct.unpack_from('<4I', d, 28 + 16 * i); yield kind, d[at:at + size]
def text_at(t, at):
    end = t.find(b'\0', at); return t[at:end] if 0 <= at < len(t) and end >= 0 else None
def bank(d):
    """The texts of a compiled script that holds nothing else."""
    if len(d) < 32: return None
    functions, code, names, texts, types, _, tables, cells = struct.unpack_from('<8I', d)
    at = 32 + 12 * functions + 16 * tables + names
    if functions or tables != 1 or cells == 0 or cells % 4 or at + texts + types + cells > len(d): return None
    t = d[at:at + texts]; return [text_at(t, c - 1) if c else None for c in struct.unpack_from('<%dI' % (cells // 4), d, at + texts + types)]
def koffins(d):
    """The captions in the Krypt: a table, each with the places of its short and its long text."""
    if len(d) < KOFFINS * KOFFIN + 1000: return None
    t = d[KOFFINS * KOFFIN:]; out = []
    for i in range(KOFFINS):
        row = struct.unpack_from('<10I', d, i * KOFFIN)
        for at in (row[5], row[9]):
            s = text_at(t, at)
            if s is None: return None
            out.append(s)
    return out
def signs(e, t):
    """Some translations on the disc name another button than the English, or begin with a mark of whoever wrote them."""
    if t.startswith(b'{> '): t = t[3:]
    a, b = (re.findall(rb'[<\]\[|}{+=]', x) for x in (e, t))
    if a != b and len(a) == len(b): a = iter(a); t = re.sub(rb'[<\]\[|}{+=]', lambda m: next(a), t)
    return t
def from_disc(folder):
    """{number of the language: {English: translation}}, and every English text."""
    words, english = {n: {} for n in (1, 2, 3, 4)}, {}
    for name in FILES:
        rows = list(parts(open(os.path.join(folder, name + '.ssf'), 'rb').read())); i = 0
        while i < len(rows):
            kind, d = rows[i]; read = bank if kind == 2 else koffins if kind == 1 and name == 'krypt' else None; first = read(d) if read else None; run = [first]
            while first and len(run) < 6 and i + len(run) < len(rows) and rows[i + len(run)][0] == kind and len(next_ := read(rows[i + len(run)][1]) or []) == len(first): run.append(next_)
            i += len(run)
            if len(run) < 5: continue
            for j, e in enumerate(first):
                if not e or not re.search(rb'[A-Za-z]', e): continue
                english.setdefault(e, name)
                for n in words:
                    if run[n][j] and run[n][j] != e: words[n].setdefault(e, signs(e, run[n][j]))
    return words, english
def ours(language):
    """{mark: translation} of languages/LANGUAGE.txt"""
    out = {}; file = os.path.join(ROOT, 'languages', language + '.txt')
    if not os.path.exists(file): return out
    for number, line in enumerate(open(file, encoding='utf8'), 1):
        line = line.rstrip('\n')
        if not line.strip() or line.startswith('//'): continue
        if ' => ' not in line: sys.exit(f'{file}, line {number}: no =>')
        a, b = (x.replace('\\n', '\n') for x in line.split(' => ', 1)); m = re.fullmatch(r'#([0-9a-f]{16})', a)
        try: a, b = a.encode('cp1252'), b.encode('cp1252')
        except UnicodeEncodeError as e: sys.exit(f'{file}, line {number}: the game has no letter for {e.object[e.start]!r}')
        key = int(m[1], 16) if m else mark(a)
        if key in out: sys.exit(f'{file}, line {number}: twice')
        if m is None and sorted(re.findall(rb'%[-.\d]*[a-z%]', a)) != sorted(re.findall(rb'%[-.\d]*[a-z%]', b)): sys.exit(f'{file}, line {number}: not the same % in both')
        out[key] = b
    return out
def make(folder, to):
    words, english = from_disc(folder); tables = []
    for language, n in NUMBER.items():
        own = ours(language); table = {}
        if not own: continue        # without the menus it is not offered
        for e, t in words.get(n, {}).items():
            table[mark(e)] = t
        for e in english:
            if mark(e) in own: table[mark(e)] = own[mark(e)]
        for e in english:
            t = table.get(mark(e))
            if not t: continue
            if b':' in e: table.setdefault(mark(e.replace(b':', b'\n', 1)), t.replace(b':', b'\n', 1))      # show_description in krypt.c does this
            if e != e.translate(TO_PS2): table.setdefault(mark(e.translate(TO_PS2)), t.translate(TO_PS2))
        table.update(own); tables.append((n, table))
    head = 8 + 12 * len(tables); at = (head + 7) // 8 * 8; index, body, places = b'', b'', {}; rows = b''
    size = at + sum((12 * len(t) + 7) // 8 * 8 for _, t in tables)
    for n, table in tables:
        rows += struct.pack('<3I', n, len(table), at + len(index)); marks = sorted(table); spots = []
        for m in marks:
            t = table[m]
            if t not in places: places[t] = size + len(body); body += t + b'\0'
            spots.append(places[t])
        block = struct.pack('<%dQ%dI' % (len(marks), len(marks)), *marks, *spots); index += block + bytes(-len(block) % 8)
    out = b'MKDW' + struct.pack('<I', len(tables)) + rows; out += bytes(-len(out) % 8) + index + body
    with open(os.path.join(to, 'words.bin'), 'wb') as f: f.write(out + b'\0')
    print(', '.join(f'language {n}: {len(t)} texts' for n, t in tables) or 'no language', f'{len(out)} bytes')

if __name__ == '__main__':
    if sys.argv[1] == '--list':
        words, english = from_disc(sys.argv[2]); own = ours(sys.argv[3]); have = words.get(NUMBER[sys.argv[3]], {})
        for e, name in english.items():
            if e not in have and mark(e) not in own: print(f'#{mark(e):016x}', name, e.decode('cp1252').replace('\n', '\\n'), sep='\t')
    else: make(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, 'data'))
