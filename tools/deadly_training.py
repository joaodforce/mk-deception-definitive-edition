"""The training of Deadly Alliance's Konquest, for tools/deadly_alliance.py: its lessons (journey_*.ssf, ten for each fighter), and the room they are in.
A lesson is a small script: what is said, how long a round takes, which moves have to be done. src/lessons.c runs them. Its first function is what the map says
before the fight, its second the lesson's first part. The numbers of that program's functions, fighters and conditions become ours here, so nothing there has to know them.
data/da_training.bin, all words little endian, places counted from the file's start:
   'DATR', 1, how many fighters; for each: our number, the region, its table of moves, how many, and its lessons, ten times (place, size)
   a move: part (0: the fighter's own script, 1 to 3: a style), type (3: a special move, else 4: the style's), number, how often it says so, what it counts (0: nothing), place of its name
   a lesson: title's place, how many functions, where each begins (words from the code's start), then the code: function << 16 | arguments, arguments, ... 0"""
import struct

ROOM = dict(file='da_training.ssf', row=20, models=[None, None, None, 'BACKGROUND', 'WALLS_4', 'WALLS_5', 'WALLS_6', 'WALLS_7'],
            pictures=[None, None] + ['GROUND_%d' % i for i in range(10, 23)] + [None] * 12, sounds=[(84, i) for i in (10, 11, 12, 15, 16, 17, 20, 21, 22)])
# its number in that game, the file of its lessons, the file of its moves, ours, the region that it is trained in, the names of its styles
FIGHTERS = ((0, 'scorpion', 'scorpion', 50, 2, 'Hapkido', 'Pi Gua', 'Ninja Sword'), (1, 'jax', 'jax', 33, 1, 'Muay Thai', 'Judo', 'Tonfa'), (2, 'shangtsung', 'shangtsung', 40, 0, 'Snake', 'Crane', 'Straight Sword'),
            (3, 'kunglao', 'kunglao', 36, 2, 'Mantis', 'Shaolin Fist', 'Broadsword'), (4, 'limei', 'limei', 54, 4, 'Baji Quan', 'Lui He Ba Fa', 'Sai'), (5, 'blind', 'blind', 53, 7, 'Tai Chi', 'San Shou', 'Katana'),
            (6, 'cyrax', 'cyrax', 46, 9, 'Ninjitsu', 'Sambo', 'Pulse Blade'), (7, 'khan', 'khan', 49, 2, 'Shuai Chiao', 'Wrestling', 'Sun Moon'), (9, 'sonya', 'sonya', 38, 2, 'Kenpo', 'Tae Kwon Do', 'Kali'),
            (10, 'raiden', 'rayden', 52, 2, 'Nan Chuan', 'Jujutsu', 'Staff'), (11, 'frost', 'subzerette', 41, 3, 'Tong Bei', 'Yuan Yang', 'Daggers'), (12, 'quanchi', 'quanchi', 35, 8, 'Tang Soo Do', 'Escrima', 'Broadswords'),
            (13, 'mavado', 'mavado', 48, 6, 'Long Fist', 'Wing Chun', 'Hookswords'), (14, 'cage', 'cage', 37, 0, 'Karate', 'Jeet Kune Do', 'Nunchaku'), (15, 'kitana', 'kitana', 42, 2, 'Eagle Claw', 'Ba Gua', 'Steel Fan'),
            (16, 'reptile', 'reptile', 47, 5, 'Hung Gar', 'Crab', 'Kirehashi'), (17, 'nitara', 'vamp_f', 39, 10, 'Leopard', 'Fu Jow Pai', 'Kama'), (18, 'drahmin', 'drahmin', 43, 2, 'Netherrealm', 'Oni', 'Iron Club'),
            (19, 'subzero', 'subzero', 51, 3, 'Shotokan', 'Dragon', 'Kori Blade'), (20, 'fatman', 'drunkenfighter', 55, 4, 'Drunken Fist', 'Mi Zong', 'Jojutsu'), (21, 'kano', 'kano', 45, 1, 'Xing Yi', 'Aikido', 'Butterfly Knives'))
OURS = {f[0]: f[3] for f in FIGHTERS}
# that program's number of a function: what src/lessons.c calls it, and which arguments are places of functions and of texts. None: left out
CALLS = {}
def call(number, ours, functions=(), texts=()): CALLS[number] = ours, functions, texts
SLEEP, WORDS, KOINS, ROUNDS, TIMER, TICK, ENDINGS, HEALTH, FIGHT, CONDITION, COUNTDOWN, TYPE, SHOWN, SEQUENCE, ATTACK, SWITCHES, DISPATCH, STYLE, SPECIAL, NEXT, MOVE, LEVEL, DIRECTIONS, DAMAGE = range(1, 25)
for number, *rest in ((0, SLEEP), (145, WORDS, (), (4,)), (146, KOINS), (147, ROUNDS), (148, TIMER), (149, TICK, (0,)), (150, ENDINGS, (0, 1)), (151, HEALTH), (157, FIGHT), (159, CONDITION), (160, COUNTDOWN), (161, TYPE),
                      (162, SHOWN, (), (2,)), (165, SEQUENCE, (), (0, 1)), (166, ATTACK), (167, ATTACK), (172, SWITCHES), (173, DISPATCH), (174, STYLE), (176, SPECIAL), (178, NEXT, (0,)), (179, MOVE, (), (0, 1)), (180, LEVEL),
                      (181, DIRECTIONS), (183, None), (184, DAMAGE), (185, None)): call(number, *rest)
# The moves that an opponent makes on being told to: that game presses buttons for them. (his number there, the move's): its script
TOLD = {(10, 45): 'raiden_zap', (18, 24): 'drahmin_shoot_flies', (15, 24): 'kitana_fan_lift'}
REGISTER, COUNTED = 164, 171                # in a fighter's own scripts
# What a lesson counts: that game's number and ours. Four of them this game does not count, so they get places that it leaves free, and src/lessons.c counts them
CONDITIONS = {1: 1, 2: 2, 3: 3, 4: 4, 6: 5, 7: 6, 8: 7, 9: 8, 10: 9, 11: 10, 15: 14, 16: 15, 17: 16, 18: 17, 19: 18, 20: 19, 21: 20, 22: 21, 23: 22, 24: 23, 26: 24, 27: 33, 28: 34, 30: 27, 31: 28, 32: 30, 33: 31}

def functions(x):                       # a script of that game: [(name, where it begins, its calls)], and its texts
    count, code, names, texts = struct.unpack_from('<4I', x); at = 16 + 8 * count; words = struct.unpack_from('<%dI' % (code // 4), x, at + names + texts); out = []
    for i in range(count):
        name, start = struct.unpack_from('<2I', x, 16 + 8 * i); calls = []; k = start
        while words[k] != 0x02000000: n = words[k] >> 16 & 255; assert words[k] >> 24 == 1; calls.append((words[k] & 0xFFFF, words[k + 1:k + 1 + n])); k += 1 + n
        out.append((x[at + name:x.index(b'\0', at + name)].decode(), start, calls))
    return out, lambda o: x[at + names + o:x.index(b'\0', at + names + o)].decode('latin1').strip('\n')

def title(lesson, text, styles, last):      # those of that game have none: what it is about
    kinds, named, conditions = set(), [], set()
    for _, _, calls in lesson:
        for f, a in calls:
            if f == 165 and text(a[0]).strip() and text(a[0]) not in named: named.append(text(a[0]))
            if f == 179 and text(a[0]).strip() and text(a[0]) not in named: named.append(text(a[0]))
            if f in (166, 167) and a[0] != 255: kinds.add(a[0])
            if f == 159: conditions.add(a[0])
    if last: return 'The Last Fight'
    if len(named) == 1: return named[0]
    if not kinds and 26 in conditions: return 'Trial of Blood'
    if kinds == {3} or not kinds: return 'Special Moves' if len(named) != 1 else named[0]
    combos = any(sum(f in (166, 167) for f, _ in calls) > sum(f == 165 for f, _ in calls) for _, _, calls in lesson)
    ways = kinds - {3}
    if len(ways) == 1: return styles[ways.pop()] + (' Kombos' if combos and not any(f == 165 and ',' not in text(a[1]) for _, _, calls in lesson for f, a in calls) else '')
    return 'All Styles' if len(named) == 0 else ' and '.join(styles[i] for i in sorted(ways)) if len(ways) == 2 else 'All Styles'

def convert(load):                      # load: a file's parts
    out = bytearray(); strings = {}
    def put(b):
        while len(out) % 4: out.append(0)
        at = len(out); out.extend(b); return at
    def string(s):
        if s not in strings: strings[s] = put(s.encode('latin1') + b'\0')
        return strings[s]
    put(b'DATR' + struct.pack('<2I', 1, len(FIGHTERS)) + bytes(len(FIGHTERS) * 4 * 24)); rows = []
    for who, journey, own, ours, region, *styles in FIGHTERS:
        parts = load(own + '.ssf'); moves = []
        for part, i in enumerate((3, 5, 7, 9)):
            for name, _, calls in functions(parts[i][1])[0]:
                said = [a for f, a in calls if f == REGISTER]; state = [a[0] for f, a in calls if f == COUNTED and a[0] in (27, 28)]
                if not said and not state: continue
                kind = 3 if part == 0 or said and said[0][0] in (3, 6) else 4
                numbers = list(dict.fromkeys(a[1] for a in said))
                for n in numbers or [0]: moves.append((part, kind if said else 0, n, sum(a[1] == n for a in said), CONDITIONS[state[0]] if state else 0, string(name)))
        table = put(b''.join(struct.pack('<6I', *m) for m in moves)); lessons = []
        scripts = [x for k, x in load('journey_%s.ssf' % journey) if x[:4] != b' CES']; assert len(scripts) == 10
        for n, x in enumerate(scripts):
            lesson, text = functions(x); place = {start: i for i, (_, start, _) in enumerate(lesson)}; other, = [a[2] for _, _, calls in lesson for f, a in calls if f == 157]; code = []; begins = []
            for _, _, calls in lesson:
                begins.append(len(code))
                for f, a in calls:
                    here, there, texts = CALLS[f]
                    if here is None: continue
                    a = list(a)
                    if here == FIGHT: assert a[1] == region; a = [OURS[a[2]], a[3], a[4]]
                    elif here == CONDITION: a[0] = CONDITIONS[a[0]]
                    elif here == SPECIAL: a[1] = string(TOLD[other, a[1]])
                    elif here == ATTACK: a.append(2 if f == 166 else 0)
                    for i in there: a[i] = place[a[i]] if a[i] else 0           # the first is what the map says, so no lesson points there
                    for i in texts: a[i] = string(text(a[i]))
                    code += [here << 16 | len(a), *a]
                code.append(0)
            b = struct.pack('<%dI' % (2 + len(begins) + len(code)), string(title(lesson, text, styles, n == 9)), len(begins), *begins, *code); lessons += [put(b), len(b)]
        rows.append(struct.pack('<4I', ours, region, table, len(moves)) + struct.pack('<20I', *lessons))
    out[12:12 + 96 * len(FIGHTERS)] = b''.join(rows)
    return bytes(out)
