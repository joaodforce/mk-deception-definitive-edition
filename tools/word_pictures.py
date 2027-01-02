#!/usr/bin/env python3
"""Makes data/word_pictures.bin: the words of the game that are pictures, in the languages the game offers (src/sections.c shows them).

    tools/word_pictures.py FOLDER [data]       FOLDER: the GameCube disc's files of sections, converted; setup.py runs this
    tools/word_pictures.py --deadly [data]     adds EXIT and PURCHASE of Deadly Alliance's Krypt, once data/da_krypt.ssf is there

The weekdays, the messages and the buttons of Konquest and the Krypt, some words in Chess Kombat and LOADING are pictures. The GameCube disc has them
in English, Spanish, German, French and Italian, and the French ones are taken as they are. The Portuguese ones are put together here from the letters in those, on the player's own computer:
each letter is cut out with its outline, what is missing (Q, X and the accents) is made from other letters or drawn, and the glow around the red and
the fiery words is laid anew. Nothing of the pictures is in the repository, only which letters to take and where they go.
It needs nothing but Python. Pictures are lists of rows, a dot is [red, green, blue, alpha] with 0 to 255 each."""
import math, os, struct, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ENGLISH, SPANISH, GERMAN, FRENCH, ITALIAN, PORTUGUESE = 0, 1, 2, 3, 4, 6
FILES = {'konquest_common': 5, 'kq_er1_fight': 6, 'krypt': 1, 'loading_images': 0, 'mk_chess': 0}      # which section is the English one; the other languages follow
DAYS = 'SUNDAY MONDAY TUESDAY WEDNESDAY THURSDAY FRIDAY SATURDAY'.split()

# ---- the disc's pictures

def from_565(v): r, g, b = v >> 11, v >> 5 & 63, v & 31; return [r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2, 255]
def from_5a3(v):
    if v >> 15: return [(x << 3 | x >> 2) for x in (v >> 10 & 31, v >> 5 & 31, v & 31)] + [255]
    return [(v >> 8 & 15) * 17, (v >> 4 & 15) * 17, (v & 15) * 17, (v >> 12 & 7) * 255 // 7]
def decode(d):
    """A picture with 256 colours or with 16 bits a dot, in the console's small tiles."""
    at = 1 + d[0] + 108; _, w, h, _, _, kind, colours = struct.unpack_from('>IHHBBBB', d, at); size, = struct.unpack_from('>I', d, at + 16); at += 20 + size % 32
    if kind not in (5, 9): sys.exit(f'word pictures: a picture of kind {kind}')
    tw, bytes_ = (8, 1) if kind == 9 else (4, 2); wide, high = (w + tw - 1) // tw * tw, (h + 3) // 4 * 4; count = wide * high
    data = d[at:at + count] if kind == 9 else struct.unpack_from('>%dH' % count, d, at)
    table = [(from_565 if colours == 1 else from_5a3)(v) for v in struct.unpack_from('>256H', d, at + count)] if kind == 9 else None
    return [[list(table[v]) if table else from_5a3(v) for v in (data[y // 4 * 4 * wide + x // tw * tw * 4 + y % 4 * tw + x % tw] for x in range(w))] for y in range(h)]
def pictures_of(folder):
    """{(name, language): picture}, decoded when asked for"""
    class Pictures(dict):
        def __missing__(self, key): self[key] = p = decode(raw[key]); return p
    raw = {}
    for name, first in FILES.items():
        d = open(os.path.join(folder, name + '.ssf'), 'rb').read()
        for language in range(5):
            _, at, size, _ = struct.unpack_from('<4I', d, 28 + 16 * (first + language)); s = d[at:at + size]; n, = struct.unpack_from('<I', s, 16); names = 28 + 16 * n
            for i in range(n):
                kind, at, size, spot = struct.unpack_from('<4I', s, 28 + 16 * i)
                if kind == 2: raw[s[names + spot:s.index(b'\0', names + spot)].decode('latin1'), language] = s[at:at + size]
    return Pictures()

# ---- working with them

def blank(w, h): return [[[0., 0., 0., 0.] for _ in range(w)] for _ in range(h)]
def copy(p): return [[list(c) for c in row] for row in p]
def columns(p, a, b): return [[list(c) for c in row[a:b]] for row in p]
def mask(w, h): return [[False] * w for _ in range(h)]
def over(to, p, left):
    """p on top of `to`"""
    for row, line in zip(to, p):
        for x in range(max(0, -left), min(len(line), len(row) - left)):
            r, g, b, a = line[x]
            if a <= 0: continue
            c = row[left + x]; s = a / 255; u = c[3] / 255 * (1 - s); o = s + u
            c[0] = (r * s + c[0] * u) / o; c[1] = (g * s + c[1] * u) / o; c[2] = (b * s + c[2] * u) / o; c[3] = o * 255
INSIDE = {      # which dots are a letter's own, without its outline and glow
    'day': lambda r, g, b, a: a > 128 and r + g + b > 330, 'message': lambda r, g, b, a: a > 128 and r > 150, 'red': lambda r, g, b, a: a > 128 and r > 120 and b < 90,
    'green': lambda r, g, b, a: a > 100 and g > 75 and r < 80, 'fire': lambda r, g, b, a: a > 120 and (g < 70 and r > 105 and b < 80 and a > 200 or b > 105), 'grey': lambda r, g, b, a: a > 90 and r > 90,
    'plain': lambda r, g, b, a: a > 128 and max(r, g, b) > 20}
def inside(p, style): f = INSIDE[style]; return [[f(*c) for c in row] for row in p]
def pieces(m):
    """What hangs together in a mask: lists of (x, y), in reading order."""
    h, w = len(m), len(m[0]); seen = mask(w, h); out = []
    for y in range(h):
        for x in range(w):
            if not m[y][x] or seen[y][x]: continue
            piece, to_do = [], [(x, y)]; seen[y][x] = True
            while to_do:
                a, b = to_do.pop(); piece.append((a, b))
                for c, d in ((a + 1, b), (a - 1, b), (a, b + 1), (a, b - 1)):
                    if 0 <= c < w and 0 <= d < h and m[d][c] and not seen[d][c]: seen[d][c] = True; to_do.append((c, d))
            out.append(piece)
    return out
def span(points): xs = [x for x, _ in points]; return min(xs), max(xs)
def points_of(m): return [(x, y) for y, row in enumerate(m) for x, v in enumerate(row) if v]
def mask_of(points, w, h, dx=0):
    m = mask(w, h)
    for x, y in points: m[y][x + dx] = True
    return m
def distances(m):
    """How far every dot is from the mask, squared."""
    h, w = len(m), len(m[0]); FAR = 10 ** 9; up = [[FAR] * w for _ in range(h)]
    for x in range(w):
        for order in (range(h), range(h - 1, -1, -1)):
            d = FAR
            for y in order:
                d = 0 if m[y][x] else d + 1 if d < FAR else FAR
                if d < up[y][x]: up[y][x] = d
    out = []
    for line in up:             # the lowest of the parabolas that stand on each column
        f = [(x, v * v) for x, v in enumerate(line) if v < FAR]; row = [float(FAR)] * w; out.append(row)
        if not f: continue
        stand, since = [f[0]], [-1e18]
        for x, v in f[1:]:
            while True:
                x0, v0 = stand[-1]; s = (v + x * x - v0 - x0 * x0) / (2 * (x - x0))
                if s > since[-1]: break
                stand.pop(); since.pop()
            stand.append((x, v)); since.append(s)
        k = 0
        for x in range(w):
            while k + 1 < len(stand) and since[k + 1] < x: k += 1
            row[x] = float((x - stand[k][0]) ** 2 + stand[k][1])
    return out
def stroke(p, points, wide, colour):
    """A line with round ends on top of p."""
    FINE = 8; r = (wide / 2) ** 2; xs = [x for x, _ in points]; ys = [y for _, y in points]
    for y in range(max(0, int(min(ys) - wide)), min(len(p), int(max(ys) + wide) + 2)):
        for x in range(max(0, int(min(xs) - wide)), min(len(p[0]), int(max(xs) + wide) + 2)):
            hit = 0
            for i in range(FINE * FINE):
                a, b = x + (i % FINE + .5) / FINE, y + (i // FINE + .5) / FINE
                for (x0, y0), (x1, y1) in zip(points, points[1:]):
                    u, v = x1 - x0, y1 - y0; t = min(1, max(0, ((a - x0) * u + (b - y0) * v) / (u * u + v * v)))
                    if (a - x0 - t * u) ** 2 + (b - y0 - t * v) ** 2 <= r: hit += 1; break
            if hit: over([p[y]], [[[*colour, 255 * hit / FINE ** 2]]], x)
def accent(p, points, wide, colour, edge=1.6):
    """The same with a dark edge, which goes behind the letter."""
    letter = copy(p); stroke(p, points, wide + 2 * edge, (0, 0, 0)); over(p, letter, 0); stroke(p, points, wide, colour); return p

# ---- letters with an outline: the weekdays and the buttons

def letters(p, style):
    """[(the letter with its outline, where it begins in that, how wide it is)]: every dot goes with the nearest letter."""
    h, w = len(p), len(p[0]); found = []
    for piece in sorted((span(q), i, q) for i, q in enumerate(pieces(inside(p, style))) if len(q) >= 3):
        (l, r), _, q = piece
        if found and l <= found[-1][1] - min(3, (r - l) // 2): found[-1][1] = max(found[-1][1], r); found[-1][2] += q
        else: found.append([l, r, list(q)])
    near = [distances(mask_of(q, w, h)) for _, _, q in found]; own = [blank(w, h) for _ in found]
    for y in range(h):
        for x in range(w):
            if p[y][x][3] > 0 and found: k = min(range(len(found)), key=lambda i: near[i][y][x]); own[k][y][x] = list(p[y][x])
    out = []
    for (l, r, _), o in zip(found, own):
        used = [x for x in range(w) if any(row[x][3] for row in o)]; out.append((columns(o, used[0], used[-1] + 1), l - used[0], r - l + 1))
    return out
def learn(alphabet, p, style, word):
    found = letters(p, style)
    if len(found) == len(word):         # some hang together in some words
        for c, letter in zip(word, found): alphabet.setdefault(c, letter)
def write(alphabet, word, space=5):
    """-> the word with 6 dots of room on each side, and how wide it is"""
    x, row = 0, []
    for c in word:
        if c == ' ': x += space; continue
        row.append((alphabet[c], x)); x += alphabet[c][2] + 2
    out = blank(x + 10, len(row[0][0][0]))
    for (p, begins, _), at in row: over(out, p, 6 + at - begins)
    return out, x - 2

def weekdays(disc, out):
    a = {}
    for language, words in ((ENGLISH, DAYS), (SPANISH, 'DOMINGO LUNES MARTES MIERCOLES JUEVES VIERNES SABADO'.split()), (FRENCH, 'DIMANCHE LUNDI MARDI MERCREDI JEUDI VENDREDI SAMEDI'.split())):
        for day, word in zip(DAYS, words): learn(a, disc[day, language], 'day', word)
    p = disc['MONDAY', ENGLISH]; m = inside(p, 'day'); used = [y for y in range(32) if any(m[y])]; top, bottom = used[0], used[-1]; shade = []       # the letters' colours go with the height
    for y in range(32): dots = [c for c, v in zip(p[y], m[y]) if v]; shade.append([sum(c[i] for c in dots) / len(dots) for i in range(3)] if dots else [0, 0, 0])
    y_, begins, wide = a['Y']; twice = top + bottom; x_ = [copy(y_)[y] if y <= twice // 2 else copy(y_)[twice - y] if twice - y >= 0 else [[0., 0., 0., 0.] for _ in y_[0]] for y in range(32)]
    for y, row in enumerate(x_):        # an X: the upper half of a Y, and that turned over
        g = shade[min(max(y, top + 1), bottom - 1)]
        for c in row: k = min(1, max(c[:3]) / max(max(g), 2.55)); c[:3] = [v * k for v in g]
    a['X'] = x_, begins, wide
    p, begins, wide = a['O']; x = begins + wide / 2; q = [row + [[0., 0., 0., 0.] for _ in range(4)] for row in copy(p)]
    a['Q'] = accent(q, [(x - 2, bottom - 4), (x + 2, bottom - 2.5), (x + 5, bottom + 1.5), (x + 8, bottom + 1.5)], 2.2, shade[bottom - 1]), begins, wide
    p, begins, wide = a['C']; x = begins + wide / 2 + .5
    a['Ç'] = accent(copy(p), [(x, bottom + .5), (x, bottom + 2), (x + 1.8, bottom + 3.2), (x, bottom + 4.8), (x - 2, bottom + 4.6)], 1.5, shade[bottom - 1], 1.2), begins, wide
    for day, word in zip(DAYS[1:6], 'SEGUNDA TERÇA QUARTA QUINTA SEXTA'.split()):
        p, wide = write(a, word); out[day] = blank(256 if wide > 116 else 128, 32); over(out[day], p, len(out[day][0]) - 10 - wide)
    out['SUNDAY'], out['SATURDAY'] = disc['SUNDAY', SPANISH], disc['SATURDAY', SPANISH]

SIGN = 24       # the round button takes the first or the last 24 dots, and src/sprites.c draws the player's own there
def buttons(disc, out):
    red, green = {}, {}; back = disc['RETURN_BUTTON', SPANISH]; yes = disc['OPEN_BUTTON', SPANISH]; leave = disc['EXIT_BUTTON', SPANISH]
    for name, language, word in (('RETURN_BUTTON', SPANISH, 'VOLVERALMAPA'), ('RETURN_BUTTON', ENGLISH, [*'RETURNTO', 'MA', 'P']), ('BUTTONCANCEL', SPANISH, 'CANCELAR'), ('EXIT_BUTTON', SPANISH, 'SALIR'), ('EXIT_BUTTON', GERMAN, 'BEENDEN')):
        learn(red, columns(disc[name, language], SIGN, None), 'red', word)
    for name, language, word in (('TRY_AGAIN_BUTTON', SPANISH, [*'REINTEN', 'TA', 'R']), ('OPEN_BUTTON', SPANISH, 'ABRIR'), ('YES_BUTTON', ENGLISH, 'YES'), ('OPEN_BUTTON', ENGLISH, 'OPEN'), ('TRY_AGAIN_BUTTON', ITALIAN, 'RIPROVA')):
        learn(green, columns(disc[name, language], 0, -SIGN), 'green', word)
    mean = lambda dots: [sum(c[i] for c in dots) / len(dots) for i in range(3)]
    dots = [c for row in yes for c in row[:100]]; most = max(c[1] for c in dots); light = mean([c for c in dots if c[1] > most * .95]); most = max(c[0] for row in back for c in row[SIGN:])
    for c in 'MD':                      # there are only red ones
        p, begins, wide = red[c]; green[c] = [[[v * d[0] / most for v in light] + [d[3]] for d in row] for row in p], begins, wide
    p, begins, wide = red['A']; x = begins + wide / 2; top = next(y for y, row in enumerate(inside(leave, 'red')) if any(row[SIGN + 4:]))
    red['Ã'] = accent(copy(p), [(x - 3.5, top - 2.2), (x - 1.7, top - 3.6), (x + 1.2, top - 2.4), (x + 3, top - 3.8)], 1.3, mean([c for row in back for c in row[SIGN + 4:] if c[0] > most * .95]), 1.2), begins, wide
    for name, word, wide in (('RETURN_BUTTON', 'VOLTAR AO MAPA', 256), ('EXIT_BUTTON', 'SAIR', 128), ('NO_BUTTON', 'NÃO', 128)):
        out[name] = o = blank(wide, 32); over(o, columns(leave, 0, SIGN), 0); over(o, write(red, word)[0], SIGN + 4 - 6)
    for name, word, wide in (('YES_BUTTON', 'SIM', 128), ('TRY_AGAIN_BUTTON', 'TENTAR DE NOVO', 256)):
        out[name] = o = blank(wide, 32); over(o, columns(yes, -SIGN, None), wide - SIGN); p, n = write(green, word); over(o, p, wide - SIGN - 4 - n - 6)
    out['BUTTONCANCEL'], out['OPEN_BUTTON'] = disc['BUTTONCANCEL', SPANISH], yes

# ---- words with a glow: Konquest's messages

def cut(p, mine, others, near):
    """The letters in the mask `mine` without the glow around them -> (picture, left, right, mask)"""
    d, e = distances(mine), distances(others); out = copy(p)
    for row, ds, es in zip(out, d, e):
        for c, a, b in zip(row, ds, es): c[3] = c[3] * min(1, max(0, near + 1 - math.sqrt(a))) if a <= b else 0
    return (out, *span(points_of(mine)), mine)
def whole(p, l, r, slant=None):
    """What has its middle between l and r. slant: of two slanting letters that touch, only the left one, up to there on the lowest row"""
    h, w = len(p), len(p[0]); mine, others = [], []
    for q in pieces(inside(p, 'message')): (mine if l <= sum(span(q)) / 2 <= r else others).extend(q)
    if slant: others += [q for q in mine if q[0] - (31 - q[1]) * .28 >= slant]; mine = [q for q in mine if q[0] - (31 - q[1]) * .28 < slant]
    return cut(p, mask_of(mine, w, h), mask_of(others, w, h), 1.6)
def strip(p, l, r):
    m = inside(p, 'fire'); return cut(p, [[v and l <= x <= r for x, v in enumerate(row)] for row in m], [[v and not l <= x <= r for x, v in enumerate(row)] for row in m], 1)
def glow(like, style, m):
    """The colours that `like` has at each distance from its letters, laid around the mask."""
    REACH = 25; d = distances(inside(like, style)); sums = [[0.] * 4 + [0] for _ in range(REACH + 1)]; table = []
    for y, row in enumerate(like):
        for x in range(40, 216):
            away = math.sqrt(d[y][x]); c = row[x]
            for r in range(max(0, int(away) - 1), min(REACH, int(away) + 2) + 1):
                if abs(away - r) <= .7:
                    s = sums[r]; s[4] += 1; s[3] += c[3]
                    for i in range(3): s[i] += c[i] * c[3]
    for r, g, b, a, n in sums: table.append([r / max(a, 1e-6), g / max(a, 1e-6), b / max(a, 1e-6), a / n if n else 0])
    out = blank(len(m[0]), len(m))
    for row, ds in zip(out, distances(m)):
        for x, v in enumerate(ds):
            if v > REACH * REACH: continue
            v = math.sqrt(v); i = min(int(v), REACH - 1); t = v - i; row[x] = [a + (b - a) * t for a, b in zip(table[i], table[i + 1])]
    return out
def narrower(p, wide):
    """Lanczos, from side to side only"""
    w = len(p[0]); each = w / wide; out = blank(wide, len(p)); sinc = lambda x: math.sin(math.pi * x) / (math.pi * x) if x else 1.
    for x in range(wide):
        middle = (x + .5) * each; a, b = max(0, int(middle - 3 * each + .5)), min(w, int(middle + 3 * each + .5))
        weights = [sinc(t) * sinc(t / 3) if -3 <= t < 3 else 0 for t in ((i + .5 - middle) / each for i in range(a, b))]; total = sum(weights)
        for row, to in zip(p, out):
            s = [0.] * 4
            for c, k in zip(row[a:b], weights):
                k *= c[3] / 255 if c[3] else 0; s[0] += c[0] * k; s[1] += c[1] * k; s[2] += c[2] * k; s[3] += 255 * k
            s = [min(255, max(0, v / total)) for v in s]; to[x] = [*(min(255, v * 255 / s[3]) if s[3] > 1 else 0. for v in s[:3]), s[3]]
    return out
def line(parts, like, style, room, gap=0):
    """Letters side by side, with one glow around them all. Among them ' ' is a space and a number moves the next one."""
    x, row = 0, []
    for p in parts:
        if p == ' ': x += 7
        elif isinstance(p, int): x += p
        else: row.append((p, x - p[1])); x += p[2] - p[1] + 1 + gap
    wide = x - gap; ROOM = 40; word = blank(wide + 2 * ROOM, 64); m = mask(wide + 2 * ROOM, 64)
    for (p, _, _, own), dx in row:
        over(word, p, dx + ROOM)
        for a, b in points_of(own): m[b][a + dx + ROOM] = True
    both = glow(like, style, m); over(both, word, 0)
    if room < wide: both = narrower(both, round(len(both[0]) * room / wide))
    out = blank(256, 64); over(out, both, round(128 - len(both[0]) / 2)); return out

def messages(disc, out):
    like = p = disc['TRAINING_MESSAGE', ENGLISH]; P, R, O, N, T, I, E = (whole(p, *s) for s in ((4, 18), (164, 177), (119, 131), (200, 214), (151, 164), (214, 223), (86, 100))); A, AR = whole(p, 58, 86, 72.5), whole(p, 58, 86)
    ready = [P, R, O, N, T, O, ' ', P, -1, AR, A, ' ']
    out['TRAINING_MESSAGE'] = line(ready + [T, R, E, I, N, O], like, 'message', 240)
    like = disc['FIGHT_MESSAGE', ENGLISH]; out['FIGHT_MESSAGE'] = line(ready + [whole(disc['FIGHT_MESSAGE', ITALIAN], 140, 230), -5, E], like, 'message', 240)
    like = disc['EXCELLENT', ENGLISH]; french, italian = (lambda l, r, p=disc['OUTSTANDING', n]: strip(p, l, r) for n in (FRENCH, ITALIAN)); M = french(57, 81)
    out['EXCELLENT'] = line([strip(disc['EXCELLENT', SPANISH], 20, 240)], like, 'fire', 225)
    out['WELLDONE'] = line([M, french(139, 155), italian(132, 141), italian(197, 213), italian(141, 156), ' ', french(176, 193), french(208, 226), M, french(228, 238)], like, 'fire', 225, 1)
    out['OUTSTANDING'] = line([italian(12, 174), 1, italian(176, 193), 1, italian(158, 174), 1, italian(197, 240)], like, 'fire', 238, 1)

# ---- single words

def chess(disc, out):
    out['READY_MSG'], out['TURN_LOST_MSG'], out['DISARMED_MSG'] = disc['READY_MSG', ITALIAN], disc['TURN_LOST_MSG', SPANISH], disc['DISARMED_MSG', SPANISH]
    p = disc['SPELL_LIST_TOP', SPANISH]; m = [[18 <= y < 46 and 100 <= x < 210 and c[0] + c[1] + c[2] < 260 and c[3] > 200 for x, c in enumerate(row)] for y, row in enumerate(p)]; dots = [p[y][x] for x, y in points_of(m)]; ink = [sum(c[i] for c in dots) / len(dots) for i in range(3)]
    o = sorted((*span(q), min(y for _, y in q)) for q in pieces(m) if len(q) > 12)[5]; x = (o[0] + o[1]) / 2        # GRIMORIO wants an accent on its first O
    out['SPELL_LIST_TOP'] = p = copy(p); stroke(p, [(x - .5, o[2] - 2.2), (x + 2.6, o[2] - 5)], 2, ink)
def loading(disc, out):
    a, b = disc['LOADING_IMAGE', SPANISH], disc['LOADING_IMAGE', FRENCH]; used = [y for y, row in enumerate(inside(a, 'grey')) if y >= 40 and any(row[90:172])]; rows = range(used[0] - 2, min(64, used[-1] + 4)); p = copy(a)
    row = [(a, 88, 96), (a, 100, 108), (a, 111, 117), (a, 111, 117), (b, 135, 141), (a, 120, 130), (a, 132, 140), (a, 144, 151), (a, 154, 163), (a, 165, 174)]        # CARGANDO's letters, and an E of the French
    x = 131 - (sum(r - l + 1 for _, l, r in row) + 3 * (len(row) - 1)) // 2
    for y in rows:
        for i in range(70, 186): p[y][i] = list(a[y][190 + i % 20])
    for q, l, r in row:
        for y in rows: p[y][x - 1:x + r - l + 2] = [list(c) for c in q[y][l - 1:r + 2]]
        x += r - l + 4
    out['LOADING_IMAGE'] = p

# ---- EXIT and PURCHASE in Deadly Alliance's Krypt, and its question, which that disc has in English only

def decode_ps2(d):
    """A picture with 256 colours as the PS2 keeps them: dots and colours each behind a list of commands, the dots shuffled if they travel as wider ones."""
    TAG = bytes.fromhex('0300000000000010'); i = d.index(bytes.fromhex('0100000040000000ffff0318')); w, h, depth = struct.unpack_from('<3I', d, i + 12)
    if depth != 8: sys.exit(f'word pictures: a picture with {depth} bits')
    a = i + 76
    while True:
        a = d.index(TAG, a)
        if a % 128 == 0 and struct.unpack_from('<Q', d, a + 8)[0] == 14: break
        a += 4
    c = a + 80 + (struct.unpack_from('<I', d, a + 64)[0] & 0x7FFF) * 16
    c = d.find(TAG, c, c + 136)        # some begin at the next 128 bytes
    if c < 0: sys.exit('word pictures: a picture without colours')
    sent = next(struct.unpack_from('<2I', d, a + 16 * q) for q in (1, 2, 3) if struct.unpack_from('<Q', d, a + 16 * q + 8)[0] == 0x52)
    dots, colours = d[a + 80:a + 80 + w * h], [d[c + 80 + 4 * k:c + 84 + 4 * k] for k in range(256)]; out = []
    for y in range(h):
        row = []; out.append(row)
        for x in range(w):
            at = y * w + x
            if sent != (w, h): swap = (y + 2 >> 2 & 1) * 4; at = ((y & ~15) * w + (x & ~15) * 2 + ((y & ~3) // 2 + (y & 1) & 7) * w * 2 + (x + swap & 7) * 4 + (y >> 1 & 1) + (x >> 2 & 2)) % (w * h)
            v = dots[at]; r, g, b, alpha = colours[v & ~24 | (v & 8) << 1 | (v & 16) >> 1]; row.append([r, g, b, min(255, alpha * 255 // 128)])
    return out
def rows_of(d):
    for i in range(struct.unpack_from('<I', d, 4)[0]): language, name, w, h, at = struct.unpack_from('<I32s3I', d, 8 + 48 * i); yield language, name.rstrip(b'\0').decode(), w, h, d[at:at + w * h * 4]
def save(rows, file):
    at = 8 + 48 * len(rows); head, body = b'MKDP' + struct.pack('<I', len(rows)), b''
    for language, name, w, h, dots in rows: head += struct.pack('<I32s3I', language, name.encode(), w, h, at + len(body)); body += dots
    with open(file, 'wb') as f: f.write(head + body)
    print(f'{len(rows)} pictures, {len(head + body)} bytes')
def dots_of(p): return bytes(min(255, max(0, int(v))) for row in p for c in row for v in c)
def sized(p, wide, high):
    """p made smaller or larger"""
    h, w = len(p), len(p[0]); out = blank(wide, high); FINE = 4
    for y in range(high):
        for x in range(wide):
            total = [0., 0., 0., 0.]
            for i in range(FINE * FINE):
                u = min(w - 1, max(0, (x + (i % FINE + .5) / FINE) * w / wide - .5)); v = min(h - 1, max(0, (y + (i // FINE + .5) / FINE) * h / high - .5)); a, b = int(u), int(v)
                for c, d, part in ((a, b, (1 - u + a) * (1 - v + b)), (a + 1, b, (u - a) * (1 - v + b)), (a, b + 1, (1 - u + a) * (v - b)), (a + 1, b + 1, (u - a) * (v - b))):
                    if part: q = p[d][c]; weight = part * q[3]; total = [total[0] + q[0] * weight, total[1] + q[1] * weight, total[2] + q[2] * weight, total[3] + weight]
            if total[3]: out[y][x] = [total[0] / total[3], total[1] / total[3], total[2] / total[3], total[3] / FINE ** 2]
    return out
def bare(p, left, right, top, bottom, side=0):
    """Takes what is written there away: the stone beside it goes on, mirrored from both sides or from one (-1 the left, 1 the right)."""
    middle = (left + right) / 2; SOFT = 6
    for y in range(top, bottom):
        row = copy([p[y]])[0]
        for x in range(left, right):
            part = min(1, max(0, (x - middle + SOFT) / (2 * SOFT))) if side == 0 else (side + 1) // 2; a, b = row[2 * left - 1 - x if part < 1 else 0], row[2 * right - x if part > 0 else 0]
            p[y][x] = [a[i] * (1 - part) + b[i] * part for i in range(4)]
def most_of(p): return max((c for row in p for c in row if c[3] > 200), key=lambda c: sum(c[:3]))[:3]
def question(disc, buttons):
    """What the box asks, and its answers. ARE YOU SURE in the box itself is never seen: one of the two strips covers it."""
    gold = lambda c: c[3] > 128 and c[0] > 70 and c[0] - c[2] > 45
    rows = []; signs = disc['PICTURE_8']
    def rows_used(m): used = [y for y, row in enumerate(m) if any(row)]; return used[0], used[-1]
    def sign(c): i = ord(c) - 65; return [row[i % 8 * 32:i % 8 * 32 + 32] for row in signs[i // 8 * 32:i // 8 * 32 + 32]]
    for name, words in (('PICTURE_20', ('SAIR', 'QUITTER')), ('PICTURE_21', ('COMPRAR', 'ACHETER'))):
        strip = disc[name]; m = [[gold(c) for c in row] for row in strip]; top, bottom = rows_used(m); across = [x for x in range(256) if any(row[x] for row in m)]; left, right = across[0], across[-1]
        ask = right
        while any(row[ask] for row in m) or ask > right - 6: ask -= 1          # the mark stands apart
        own = mask(256, 32)
        for y in range(32): own[y][ask + 1:] = m[y][ask + 1:]
        far = distances(own); mark = columns([[[*c[:3], 255 if d <= 1 else 130 if d <= 2 else 0] for c, d in zip(*two)] for two in zip(strip, far)], ask - 1, right + 4)
        e, (high, low) = sign('E'), rows_used([[gold(c) for c in row] for row in sign('E')]); size = (bottom - top + 1) / (low - high + 1)
        mean = lambda p, ours: [sum(c[i] for row, r in zip(p, ours) for c, o in zip(row, r) if o) / max(1, sum(map(sum, ours))) for i in range(3)]
        here, there = mean(strip, m), mean(e, [[gold(c) for c in row] for row in e]); dye = [a / max(b, 1) for a, b in zip(here, there)]; dye[2] = min(dye)
        if name == 'PICTURE_20': empty = copy(strip); bare(empty, left - 2, right + 4, top - 2, 32)        # both have the same stone, and this one the shorter word
        for language, word in zip((PORTUGUESE, FRENCH), words):
            put, x = [], 0
            for c in word:
                p = sign(c); g = [[gold(d) for d in row] for row in p]; used = [i for i in range(32) if any(row[i] for row in g)]
                tall = (bottom - top + 1) / (rows_used(g)[1] - rows_used(g)[0] + 1) if c == 'A' else size      # theirs is taller than the others
                q = sized(p, round(32 * size), round(32 * tall)); q = [[[v * k for v, k in zip(d, dye)] + [d[3]] for d in row] for row in q]
                put.append((shifted(q, bottom + 1 - round((low + 1) * tall), 32), x - used[0] * size)); x += (used[-1] - used[0] + 1) * size + .6
            wide = x + 4 + right - ask; begin = 128 - wide / 2; o = copy(empty)
            for q, at in put: over(o, q, round(begin + at))
            over(o, mark, round(begin + x + 4) - 2); rows.append((language, 'DA_' + name, 256, 32, dots_of(o)))
    box = [a + b for a, b in zip(disc['DA_ASK_NO'], disc['DA_ASK_YES'])]; TOP, END = 60, 86
    green = lambda c: c[1] > 45 and c[0] < 25 and c[2] < 40; blue = lambda c: c[2] > 50 and c[0] < 40 and c[2] > c[0] + 30
    alphabet = {}; places = {}
    for word, ours, a, b in (('NO', green, 105, 142), ('YES', blue, 212, 255)):
        m = [[a <= x < b and TOP <= y < END and ours(c) for x, c in enumerate(row)] for y, row in enumerate(box)]; far = distances(m); xs = [x for row in m for x, v in enumerate(row) if v]; places[word] = min(xs), max(xs), *rows_used(m)
        full = most_of([[c for c, v in zip(row, r) if v] for row, r in zip(box, m)]); cut = [[[*(c[:3] if v else (0, 0, 0)), 255 if d <= 2 else 200 if d <= 4 else 110 if d <= 5 else 0] for c, v, d in zip(*three)] for three in zip(box, m, far)]
        places[word] += full,
        for c, letter in zip(word, letters(columns(cut, a - 4, b), 'plain')): alphabet.setdefault(c, letter)
    top, bottom = places['NO'][2:4]; buttons = {**buttons, 'M': em(buttons['I'], rows_used(inside(buttons['I'][0], 'plain'))[0], most_of(buttons['I'][0]))}
    for c in 'IAMU':
        p, begins, wide = buttons[c]; t, b = rows_used(inside(p, 'plain')); by = (bottom - top + 1) / (b - t + 1); q = sized(p, round(len(p[0]) * by), round(32 * by)); alphabet[c] = shifted(q, top - round(t * by), 128), round(begins * by), round(wide * by)
    def dyed(c, colour): p, begins, wide = alphabet[c]; most = max(most_of(p)); return [[[v * max(d[:3]) / most for v in colour] + [d[3]] for d in row] for row in p], begins, wide
    for word, side, more in (('NO', 1, 4), ('YES', -1, 2)): bare(box, places[word][0] - 2, places[word][1] + more, places[word][2] - 3, places[word][3] + 4, side)        # the buttons are on the other side
    for language, no, yes in ((PORTUGUESE, 'NAO', 'SIM'), (FRENCH, 'NON', 'OUI')):
        o = copy(box); a = {c: dyed(c, places['NO'][4]) for c in no}; b = {c: dyed(c, places['YES'][4]) for c in yes}
        if language == PORTUGUESE: p, begins, wide = a['A']; x = begins + wide / 2; a['A'] = accent(copy(p), [(x - 4, top - 3), (x - 1.8, top - 4.4), (x + 1.8, top - 3), (x + 4, top - 4.4)], 1.7, places['NO'][4], 1.3), begins, wide
        p, _ = write(a, no); over(o, p, places['NO'][0] - 6); p, wide = write(b, yes); over(o, p, places['YES'][1] + 1 - wide - 6)
        rows += [(language, 'DA_DA_ASK_NO', 256, 128, dots_of(columns(o, 0, 256))), (language, 'DA_DA_ASK_YES', 128, 128, dots_of(columns(o, 256, 384)))]
    return rows
def shifted(p, down, high):
    """p that many rows lower, in a picture that is so high"""
    return [list(map(list, p[y - down])) if 0 <= y - down < len(p) else [[0., 0., 0., 0.] for _ in p[0]] for y in range(high)]
def em(i, top, colour):
    """An M, which the buttons do not have, from two of the letter I"""
    p, begins, wide = i; m = blank(len(p[0]) + 9, 32); x = begins + wide / 2
    over(m, p, 0); over(m, p, 9); return accent(m, [(x, top + 2), (x + 4.5, top + 8), (x + 9, top + 2)], 2.6, colour, 2), begins, wide + 9
def deadly(to):
    with open(os.path.join(to, 'da_krypt.ssf'), 'rb') as f:
        head = f.read(44); f.seek(struct.unpack_from('<I', head, 32)[0]); room = f.read(struct.unpack_from('<I', head, 36)[0])
    n, = struct.unpack_from('<I', room, 16); disc = {}
    for i in range(n):
        _, at, size, spot = struct.unpack_from('<4I', room, 28 + 16 * i); spot += 28 + 16 * n; name = room[spot:room.index(b'\0', spot)].decode()
        if name in ('EXIT_BUTTON', 'OK_BUTTON', 'OPEN_BUTTON', 'PICTURE_8', 'PICTURE_20', 'PICTURE_21', 'DA_ASK_NO', 'DA_ASK_YES'): disc[name] = decode_ps2(room[at:at + size])
    leave, buy = disc['EXIT_BUTTON'], disc['OPEN_BUTTON']; LEFT, RIGHT = 31, 100       # the buttons end and begin there
    found = {}; learn(found, columns(leave, LEFT, None), 'plain', 'EXIT'); learn(found, columns(buy, 0, RIGHT), 'plain', 'PURCHASE'); learn(found, columns(disc['OK_BUTTON'], 0, RIGHT), 'plain', 'OK')
    green, blue = (max((c for row in columns(p, a, b) for c in row), key=lambda c: sum(c[:3]))[:3] for p, a, b in ((leave, LEFT, None), (buy, 0, RIGHT)))
    def dyed(colour):
        out = {}
        for c, (p, begins, wide) in found.items(): most = max(max(d[:3]) for row in p for d in row); out[c] = [[[v * max(d[:3]) / most for v in colour] + [d[3]] for d in row] for row in p], begins, wide
        return out
    used = [y for y, row in enumerate(inside(buy, 'plain')) if any(row[:RIGHT - 2])]; top, bottom = used[0], used[-1]; rows = []
    p, begins, wide = found['O']; lower = next(y for y, row in enumerate(inside(p, 'plain')) if any(row)) - top; found['O'] = p[lower:] + blank(len(p[0]), lower), begins, wide        # the OK stands a dot lower
    for language, out, take in ((PORTUGUESE, 'SAIR', 'COMPRAR'), (FRENCH, 'QUITTER', 'ACHETER')):
        for name, like, word, colour in (('DA_EXIT_BUTTON', leave, out, green), ('DA_OPEN_BUTTON', buy, take, blue)):
            a = dyed(colour); a['M'] = em(a['I'], top, colour)
            p, begins, wide = a['O']; q = [row + [[0., 0., 0., 0.] for _ in range(3)] for row in copy(p)]; a['Q'] = accent(q, [(begins + wide - 4.5, bottom - 3), (begins + wide, bottom + 1)], 2.4, colour, 1.6), begins, wide
            p, wide = write(a, word); o = blank(128, 32)
            if like is leave: over(o, columns(like, 0, LEFT), 0); over(o, p, LEFT + 2 - 6)
            else: over(o, p, RIGHT - 2 - wide - 6); over(o, columns(like, RIGHT, None), RIGHT)
            rows.append((language, name, 128, 32, dots_of(o)))
    rows += question(disc, found)
    file = os.path.join(to, 'word_pictures.bin')
    with open(file, 'rb') as f: save([r for r in rows_of(f.read()) if not r[1].startswith('DA_')] + rows, file)

def make(folder, to):
    disc, out = pictures_of(folder), {}
    for part in (weekdays, buttons, messages, chess, loading): part(disc, out)
    save([(PORTUGUESE, name, len(p[0]), len(p), dots_of(p)) for name, p in out.items()] + [(FRENCH, name, len(p[0]), len(p), dots_of(p)) for name in out for p in [disc[name, FRENCH]]],     # the French ones are the disc's own
         os.path.join(to, 'word_pictures.bin'))

if __name__ == '__main__':
    to = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, 'data')
    if sys.argv[1] == '--deadly': deadly(to)
    else: make(sys.argv[1], to)
