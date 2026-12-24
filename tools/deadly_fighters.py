"""deadly_fighters.py <GameCube disc of Deadly Alliance> <its PS2 disc, or -> <geninclude> <data>
Makes Deadly Alliance's Jax and Shang Tsung into fighters of this game, from your own disc of that one. Deception's disc has both,
begun and left unfinished: they stand where those are. The two games share most of their fighting, so the scripts with each
attack's speed, reach, damage and combinations are rewritten word for word in Deception's form, and nothing is looked up from
the old game while playing. Both fighters get files of their own, so whoever shares a style with them keeps the usual one."""
import bisect, os, re, struct, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
from deadly_alliance import Iso, members, animation, picture, chunks, stop, sounds

from mko import Files, Script, Section, FUNCTION, NAMES, put, u32

# ---- the GameCube disc ----

class Cube:
    def __init__(self, file):
        self.f = open(file, 'rb'); head = self.read(0, 0x440)
        if head[:4] not in (b'GMKE', b'GMKP'): stop('that is not the GameCube disc')
        at, size = struct.unpack('>2I', head[0x424:0x42C]); t = self.read(at, size); n, = struct.unpack_from('>I', t, 8); names = t[12 * n:]
        self.files = {}; inside = [(n, '')]
        for i in range(1, n):
            name, a, b = struct.unpack_from('>3I', t, 12 * i)
            while i >= inside[-1][0]: inside.pop()
            path = inside[-1][1] + names[name & 0xFFFFFF:].split(b'\0')[0].decode('latin1')
            if name >> 24: inside.append((b, path + '/'))
            else: self.files[path.lower()] = a, b
    def read(self, at, size): self.f.seek(at); return self.f.read(size)
    def file(self, name): return self.read(*self.files[name])
def cube_members(b):
    n, = struct.unpack_from('>I', b, 16)
    return [(kind, b[at:at + size]) for kind, at, size in (struct.unpack_from('>3I', b, 24 + 12 * i) for i in range(n))]

class Program:
    """The GameCube's program still has the names of everything in it."""
    def __init__(self, b):
        self.b = b; at, = struct.unpack_from('>I', b, 32); size, count = struct.unpack_from('>2H', b, 46)
        self.parts = [struct.unpack_from('>10I', b, at + size * i) for i in range(count)]
        table = next(s for s in self.parts if s[1] == 2); text = self.parts[table[6]][4]; self.at, named = {}, {}
        for i in range(table[5] // 16):
            name, value, _, info, _, part = struct.unpack_from('>3I2BH', b, table[4] + 16 * i)
            if part and info & 15 in (1, 2):
                name = b[text + name:b.index(b'\0', text + name)].decode('latin1'); self.at.setdefault(name, value); named[value] = name
        self.places = sorted(named.items()); self.starts = [a for a, _ in self.places]
    def u(self, a, n=None):
        for s in self.parts:
            if s[3] and s[1] != 8 and s[3] <= a < s[3] + s[5]: v = struct.unpack_from('>%dI' % (n or 1), self.b, s[4] + a - s[3]); return v if n else v[0]
        raise KeyError(hex(a))
    def name(self, a): i = bisect.bisect(self.starts, a) - 1; return self.places[i][1] if self.starts[i] == a else None

# ---- the scripts ----

# the number of each function in Deadly Alliance's scripts that these fighters use
CALLS = {
    0: '_script_sleep', 1: '_true_branch', 5: '_script_exit', 6: '_exit_float_int', 7: '_exit_4', 8: '_exit_6', 9: '_blend_to_ani', 13: '_ani_to_frame_x',
    14: '_ani_to_blend_frame', 15: '_slow_ani_x', 20: '_set_my_state', 21: '_set_my_secondary_state', 22: '_set_ani_speed', 24: '_init_ground_move',
    27: '_init_air_move', 30: '_init_3d_move', 50: '_was_button_pressed', 51: '_face_opponent_now', 53: '_ani_to_end', 56: '_force_away', 57: '_glitch_to_ani',
    61: '_snd_req', 72: '_miss_branch', 73: '_block_branch', 74: '_hit_branch', 76: '_plyr_rotate_obj_y180', 79: '_disable_attack5', 80: '_player_impale',
    81: '_set_my_damage_multiplier', 84: '_step_throw_into_check', 91: '_disable_this_move_exec', 96: '_ejb_release_other_player', 100: '_two_player_animation',
    102: '_player_feet_land_chores', 107: '_ejb_call', 111: '_enable_his_blocking', 117: '_attack_to_frame_x', 118: '_weapon_trail_on', 125: '_shake_hit_voice',
    127: '_random_hit', 128: '_random_voice', 132: '_set_his_damage_multiplier', 133: '_nick_function', 137: '_was_button_and_direction', 138: '_ani_to_frame_x_col',
    142: '_true_branch_next_style', 143: '_if_switching_to', 177: '_set_block_requirement', 214: '_set_attack_type', 220: '_check_his_state', 221: '_whoosh_fx',
    222: '_special_move_cam_setup', 227: '_jmt_call',
}
NUMBER = {}                                         # and in Deception's
for source, number in FUNCTION.items(): NUMBER.setdefault(NAMES[source - 1], number)
BUTTON = {7: 0, 4: 5, 6: 10, 5: 15}                 # the four attacks, as the scripts and as the lists of moves number them
HIT_SOUNDS = {**{376 + i: 3457 + i for i in range(4)}}

class Old:
    """One of Deadly Alliance's scripts: its functions, each a list of calls."""
    def __init__(self, b):
        count, code, names, _ = struct.unpack_from('>4I', b); w = struct.unpack('>%dI' % (len(b) // 4), b); at = 16 + 8 * count; first = len(w) - code // 4
        self.functions = []; self.starts = {}; ends = []
        for i in range(count):
            name, start = struct.unpack_from('>2I', b, 16 + 8 * i); self.starts[start] = i
            out = []; k = first + start
            while w[k] != 0x02000000:
                assert w[k] >> 24 == 1; n = w[k] >> 16 & 255; out.append((w[k] & 0xFFFF, list(w[k + 1:k + 1 + n]))); k += 1 + n
            self.functions.append((b[at + name:b.index(b'\0', at + name)].decode(), out))
    def named(self, name): return next(i for i, f in enumerate(self.functions) if f[0] == name)
    def next(self, i):
        """What can follow this attack: (button of the list of moves, which function), and the other style that can."""
        f, waiting = self.functions[i][1], None
        for k, (n, a) in enumerate(f):
            name = CALLS.get(n)
            if name == '_was_button_pressed': waiting = BUTTON.get(a[0])
            elif name == '_was_button_and_direction': waiting = BUTTON[a[0]] + a[1] if a[0] in BUTTON else None
            elif name == '_if_switching_to': waiting = -1 - a[0]
            elif name in ('_true_branch', '_true_branch_next_style') and waiting is not None: yield waiting, self.starts[a[0]] if name == '_true_branch' else a[0]; waiting = None

# Groups of voices: the kinds of cry that Deception has numbered anew
VOICE = {0: 0, 1: 1, 2: 2, 3: 3, 4: 4, 5: 5, 6: 5, 7: 5, 8: 6, 9: 7, 10: 8, 11: 9, 12: 10, 13: 11, 14: 12, 15: 13, 16: 14, 17: 15}
SOUND = {}                                          # sounds of fights: Deadly Alliance's numbers and Deception's
for old, new, n in ((376, 3457, 12), (388, 3469, 3), (391, 3472, 4), (395, 3476, 2), (397, 3478, 3), (400, 3481, 4), (404, 3485, 2), (406, 3488, 4), (410, 3492, 3), (413, 3495, 6),
                    (419, 3501, 3), (422, 3504, 4), (426, 3508, 6), (432, 3514, 4), (436, 3518, 5)): SOUND.update({old + i: new + i for i in range(n)})
HARM = 0.75 / 0.8                                  # a hit takes 0.75 of its number there and 0.8 here
whole = lambda v: struct.unpack('<f', struct.pack('<I', v))[0]
real = lambda v: struct.unpack('<I', struct.pack('<f', v))[0]
ID = 0x100                                          # a style's number here is this and its number there

class Convert:
    """Writes Deadly Alliance's functions into one of Deception's scripts, in the place of those it has."""
    def __init__(self, script, reactions, shared, slots, keep=False):
        self.s, self.reactions, self.shared, self.slots = script, reactions, shared, slots; self.first = len(script.functions) if keep else 0
        if not keep: script.functions = []; script.code = bytearray()
    def pose(self, n):
        if n >= 200 and n < 400: return 100 + self.shared[n - 200]
        if n >= 400: return n - 595 + 500 if 595 <= n < 600 else n
        return self.slots(n)
    def call(self, name, *args): self.s.code += struct.pack('<2I%dI' % len(args), NUMBER[name], 1 << 16 | len(args), *(a & 0xFFFFFFFF for a in args))
    def add(self, name, calls, target):
        """target(offset) is the number that a function gets here."""
        self.s.functions.append([self.s.add_string(self.s.names, name.encode()), len(self.s.code) // 4, 0]); hits = 0
        for n, a in calls:
            f = CALLS.get(n); a = list(a)
            if f is None: continue                  # practice, and hints for the computer: Deception has other ways for both
            if f in ('_true_branch', '_miss_branch', '_block_branch', '_hit_branch'): a = [target(a[0])]
            elif f == '_check_his_state': a[1] = target(a[1])
            elif f == '_true_branch_next_style': a = [a[0] + 1]
            elif f == '_if_switching_to': a = [ID + a[0]]
            elif f in ('_attack_to_frame_x', '_blend_to_ani', '_glitch_to_ani', '_two_player_animation'): a[0] = self.pose(a[0])
            elif f == '_ani_to_frame_x_col': a[4] = self.reactions(a[4]); a[5] = real(whole(a[5]) * HARM)
            elif f == '_ejb_release_other_player': a = [self.reactions(a[0])]
            elif f == '_random_voice': a = [VOICE[a[0]]]
            elif f == '_shake_hit_voice': a[3] = VOICE[a[3]]
            elif f == '_snd_req':
                if a[0] in SOUND: a = [SOUND[a[0]]]
                elif 99 <= a[0] < 124 or 309 <= a[0] < 320: f, a = '_ejb_call', [1000 + a[0]]     # one of their own
                else: continue
            elif f == '_player_impale': f, a = '_ejb_call', [25]           # with the weapon in the fighter's hand; where it goes in is in the weapon's data
            elif f == '_exit_4': f = '_exit_6'; a = [a[0], a[1], a[1], a[1], a[2], a[3]]
            elif f == '_nick_function' and a[0] in (5, 6): f, a = '_ejb_call', [2000 + a[0]]       # the trail and the rings of Jax's punch into the ground
            elif f in ('_nick_function', '_jmt_call'): continue
            elif f == '_attack_to_frame_x': pass
            if f == '_attack_to_frame_x': hits = 0
            if f == '_ani_to_frame_x_col':
                hits += 1
                if hits > 1: self.call('_collision_result_dont_care')         # so that the next blow counts too
                self.call('_set_attackers_attack_region', a[1])
            self.call(f, *a)
            if name == 'shang_forward_zap' and f == '_blend_to_ani': self.call('_set_ani_speed', real(0.65))      # as after a step to the side there, which is slower than here
        self.s.code += bytes(4); return len(self.s.functions)
    def table(self, name, types, rows):
        """A table whose columns are those of another; its cells are after a word with its number."""
        s = self.s; s.cells += struct.pack('<I', len(s.defs) + 1); s.defs.append([s.add_string(s.names, name.encode()), types, len(s.cells) // 4, len(rows)])
        for r in rows: s.cells += struct.pack('<%dI' % len(r), *(v & 0xFFFFFFFF for v in r))
        return len(s.defs)

class Slots:
    """Where each of a style's 116 animations goes among Deception's 78. Those with no place of their own get a free one."""
    def __init__(self):
        self.to = {**{i: i for i in range(23)}, **{61 + i: 23 + i for i in range(7)}, 68: 30, 69: 31, **{70 + i: 32 + i for i in range(20)},
                   **{90 + i: 52 + i for i in range(5)}, **{95 + i: 57 + i for i in range(20)}, 115: 77}
    def __call__(self, n):
        if n not in self.to: self.to[n] = next(i for i in range(51, 31, -1) if i not in self.used)
        self.used.add(self.to[n]); return self.to[n]
    def prepare(self, there): self.used = {self.to[i] for i in there if i in self.to}

def clip(x, big):                                   # an animation, from either disc
    if not x: return b''
    if big: x = turned(x)
    return animation(x)
def turned(x): sys.exit('the GameCube disc alone is not enough yet')

THROW = 23                          # its place among the attacks of a style
LISTS = ('quick', 'med_range', 'long_range', 'low_attack', 'threed_attack', 'reversal_attack', 'escape_attack', 'taunt_attack', 'charge_attack', 'knock_down_attack', 'pop_up_attack', 'throw_attack', 'anti_air_attack')
STAY = 0xFFFFFFFF

NUMBERS = {'jax': 1, 'shangtsung': 2}      # of the fighters in Deadly Alliance's program
BY_CALL = {'jax_fire_gun': 46}
class Fighter:
    def __init__(self, cube, two, program, files, name, here, bank):
        self.program, self.files, self.here, self.bank, self.cube, self.who = program, files, here, bank, cube, name
        self.parts = cube_members(cube.file('artgc/%s.ssf' % name)); self.two = two(name + '.ssf') if two else None
        self.common = Old(cube_members(cube.file('artgc/misc_anims_list.ssf'))[0][1])
        hands = [clip_name(x, True) for _, x in cube_members(cube_members(cube.file('artgc/misc_anims_list.ssf'))[2][1])]
        there = {i[1].split(b'__')[-1].decode(): k for k, i in enumerate(Section(files.part('misc_anims_list', 'shared_anims.sec')).items) if i[2]}
        self.shared = {k: there.get(n[:19]) for k, n in enumerate(hands) if n}
        self.shared = {k: next((v for t, v in there.items() if t[:len(n)] == n or n[:len(t)] == t), None) for k, n in enumerate(hands) if n}
        self.reactions = Reactions(program, self.common, files)
    def clips(self, part):
        if self.two: return [clip(x, False) for _, x in members(self.two[part][1])[1]]
        return [clip(x, True) for _, x in cube_members(self.parts[part][1])]
    def style(self, part, row, new, base, poses, keep, weapon=None, impale=0):
        """One style: its script and its animations, both in the shape of one that Deception has, and the sign with its name in that game's lettering."""
        old = Old(self.parts[part][1]); s = Script(self.files.part(*base)); u = self.program.u; 
        there = self.clips({5: 11, 7: 12, 9: 13}[part]); slots = Slots(); slots.prepare([i for i, x in enumerate(there) if x])
        d = s.defs[s.unused - 1]; label = s.string(s.names, d[0]).decode(); word = u32(s.cells, 4 * d[2], 110)   # what the style is, and its lists for the computer
        moves_kind = next(t[1] for t in s.defs if s.types[t[1] + 3] == 16); s.defs = s.defs[:keep]; s.cells = s.cells[:4 * (s.defs[-1][2] + s.types[s.defs[-1][1] + 3] * s.defs[-1][3]) if s.defs else 0]; c = Convert(s, self.reactions, self.shared, slots)
        for name, calls in old.functions: c.add(name, calls, lambda at: old.starts[at] + 1)
        at = self.program.at['fstyle_table'] + 332 * row; r = u(at, 83)
        attacks = []
        for i in range(25):
            kind, which = r[33 + 2 * i:35 + 2 * i]
            if kind == 0: attacks += [0, which + 1]
            elif kind == 2: attacks += [2, self.own(which)]
            elif kind == 3:                         # from the script that all fighters share: this style gets one of its own
                name, calls = self.common.functions[which]; have = [s.string(s.names, f[0]).decode() for f in s.functions]
                attacks += [0, have.index(name) + 1 if name in have else c.add(name, calls, None)]
            else: attacks += [0, attacks[1]]; print('a button that leads to the program:', self.program.name(which))
        word[0] = ID + row; word[7:32] = r[7:32]
        for i in (13, 17, 26): word[i] = SOUND.get(word[i], 0)
        word[60:110] = attacks; word[32:60] = [0] * 28
        for i, moves in enumerate(self.lists(old, r[32], attacks)):
            if moves: word[33 + 2 * i] = c.table('%s_%s' % (label[:-5], LISTS[i]), moves_kind, moves + [[STAY] + [0] * 15])
        word[6] = s.add_string(s.text, new.encode() + b'_anims.sec')
        if weapon:                                  # what it looks like in the hand is the fighter's own, the rest as in the program
            w = u(self.program.at['weapon_tbl'] + 88 * weapon, 22); kind = s.defs[keep - 1]; assert s.types[kind[1] + 3] == 28; at = 4 * kind[2]
            put(s.cells, at, *(s.add_string(s.text, n) if n else 0 for n in (b'WEAPON',))); put(s.cells, at + 48, s.add_string(s.text, b'WEAPON_TR')); put(s.cells, at + 68, s.add_string(s.text, b'WEAPON_RF'))
            put(s.cells, at + 8, w[2], *u(w[3], 3), *u(w[4], 3), *u(w[5], 3)); put(s.cells, at + 76, *w[13:17])
            put(s.cells, 4 * s.defs[0][2], *u(w[9], 18))
            s.types += b'\0\0\0\16' + bytes([0] + [2] * 13)          # how the victim hangs on it
            put(s.cells, at + 108, c.table('impale', len(s.types) - 18, [u(self.program.at['impale_tbl'] + 112 * impale, 14)]))
        sign = Section(self.files.part(base[0], next(n for _, n, _, _ in self.files.parts(base[0]) if n.encode() == s.string(s.text, word[5]))))
        name = b'TGA_STYLE_' + new.upper().encode(); sign.items[0][1:] = name, picture(self.members(part - 1)[0][1])
        word[3], word[4], word[5] = s.add_string(s.text, name), r[1], s.add_string(s.text, b'style_' + new.encode() + b'.sec')
        s.unused = c.table(label, d[1], [word])
        clips = Section(self.files.part(*poses)); by = {v: k for k, v in slots.to.items()}
        for i, item in enumerate(clips.items):
            x = there[by[i]] if i in by and by[i] < len(there) else b''
            item[0], item[1], item[2] = 5, item[1].split(b'__')[0] + b'__' + (clip_name(x, False).encode() or b'NULL'), x
        out = [(new + '.mko', s.bytes()), (new + '_anims.sec', clips.bytes())]
        return [(self.files.new_part(n.replace('.sec', '_sec').replace('.mko', '_mko'), n, self.here), x) for n, x in out + [('style_' + new + '.sec', sign.bytes())]]
    def members(self, part): return members(self.two[part][1])[1]
    def lists(self, old, at, attacks):
        """What the computer can do at each distance: single attacks as Deadly Alliance lists them, and their combinations."""
        u = self.program.u
        singles = []
        for i in range(13):
            p = u(at + 8 * i + 4); one = []
            while p and u(p) != STAY: one.append(u(p)); p += 4
            singles.append(one)
        singles[1] = sorted({*singles[1], *singles[2]}); singles[2] = []
        out = []
        for i, one in enumerate(singles):
            rows = [[m] for m in one if m < 20 or i == 7 or i == 11 and m == THROW]
            if i in (0, 1):
                for m in one:
                    if m >= 20 or attacks[2 * m]: continue
                    def grow(path, f):
                        for b, g in old.next(f):
                            if b < 0 or len(path) > 5 or g in seen: continue
                            seen.add(g); rows.append(path + [b]); grow(path + [b], g); seen.discard(g)
                    seen = {attacks[2 * m + 1] - 1}; grow([m], attacks[2 * m + 1] - 1)
            out.append([(r + [STAY] + [0] * 15)[:16] for r in rows[:40]] if i in (0, 1, 3, 9, 10, 11, 12) else [])
        return out
    def own(self, which): return self.first + which
    def moves(self, base, styles):
        """The fighter's own script: the special moves come after what Deception has there. A throw among them uses the style's animations, so its numbers move too."""
        old = Old(self.parts[3][1]); s = Script(self.files.part(self.here, base)); c = Convert(s, self.reactions, self.shared, lambda n: Slots().to.get(n, n), True); self.first = c.first + 1
        for name, calls in old.functions: c.add(name, [] if name.endswith('_cam') else calls, lambda at: old.starts[at] + self.first)
        if base == 'mkda_jax.mko':                  # his gun is on his back from the start
            s.functions[0][1] = len(s.code) // 4; s.functions[1][1] = len(s.code) // 4; c.call('_ejb_call', 45); s.code += bytes(4)
        t = next(t for t in s.defs if s.string(s.names, t[0]) == base[:-4].encode() + b'_styles')
        for i, n in enumerate(styles): put(s.cells, 4 * (t[2] + i), s.add_string(s.text, n.encode() + b'.mko'))
        self.specials(s, c, base[:-4])
        listed = next(t for t in s.defs if s.string(s.names, t[0]).endswith(b'_movelist')); rows = self.listed(); s.cells += struct.pack('<I', s.defs.index(listed) + 1); listed[2:] = [len(s.cells) // 4, len(rows)]
        for style, name, buttons in rows: s.cells += struct.pack('<6I', style, s.add_string(s.text, name), 0, *(s.add_string(s.text, buttons) for _ in 'ab'), 0)
        return s.bytes()
    def specials(self, s, c, name):
        """Which special moves the computer has at each distance. Deadly Alliance keeps one list for each fighter and says with bits where a move
        is good: 1 and 2 close by, 4 further away, 8 far away, 128 against someone in the air. Deception has a list for each of those."""
        u = self.program.u; code = u(self.program.at['drone_ai_get_random_special_move'], 5)
        count, rows = u((((code[2] & 0xFFFF) << 16) + (code[4] & 0xFFFF) + 8 * NUMBERS[self.who]) & 0xFFFFFFFF, 2); lists = {0: [], 1: [], 2: [], 12: []}
        for i in range(u(count)):
            kind, which, locked, good = u(rows + 16 * i, 4)
            if kind == 2: which = self.own(which)
            elif self.program.name(which) in BY_CALL:       # it is in the program there and in src/deadly.c here
                call = BY_CALL[self.program.name(which)]; s.functions.append([s.add_string(s.names, self.program.name(which).encode()), len(s.code) // 4, 0]); c.call('_ejb_call', call); s.code += bytes(8); which = len(s.functions)
            else: stop('a special move for the computer that is not known: %s' % self.program.name(which))
            row = ([] if locked == STAY else [0x40000000 | locked]) + [0x04000000 | which, STAY]
            for at, bits in ((0, 3), (1, 4), (2, 8), (12, 128)):
                if good & bits: lists[at].append((row + [0] * 16)[:16])
        s.types += b'\0\0\0\20' + bytes(16)
        kind = len(s.types) - 20; mine = next(t for t in s.defs if s.string(s.names, t[0]).endswith(b'_player_data'))
        for at, moves in lists.items():
            if moves: put(s.cells, 4 * (mine[2] + 48 + 2 * at), c.table('%s_%s' % (name, LISTS[at]), kind, moves + [[STAY] + [0] * 15]))
    def listed(self):
        """The moves list of the pause menu: style (3: special moves), name and buttons, as Deadly Alliance has it."""
        x = next(x for _, x in cube_members(self.cube.file('artgc/movelist_data.ssf')) if x[24:].startswith(self.who.encode() + b'_movelist\0'))
        text = 24 + (len(self.who) + 10 + 3 & ~3); at = x.index(b'\1\3\0\xd0', text); out = []; word = lambda o: x[text + o:x.index(b'\0', text + o)]
        while x[at:at + 4] == b'\1\3\0\xd0':
            style, name, buttons = struct.unpack_from('>3I', x, at + 4); at += 16
            out.append((style, word(name).replace(b'\n', b' ').upper(), word(buttons).translate(bytes.maketrans(b'BYAX', b'YAXB'))))
        return out
def clip_name(x, big): return re.sub(r'\.M?K?A?$', '', x[4:24].split(b'\0')[0].decode('latin1').upper()) if x else ''

OWN = {155: 0, 100: 1, 196: 2, 197: 2, 198: 3, 175: 4, 176: 5, 44: 6, 45: 7, 76: 8, 77: 9, 109: 10, 10: 11, 12: 12, 32: 13, 33: 14, 52: 15, 149: 17}       # those that Deception lacks or changed and src/deadly.c has
class Reactions:
    """Deadly Alliance's list of what a hit does, matched with Deception's by the names they have in common."""
    def __init__(self, program, common, files):
        self.new = {}; at = program.at['tbl_xfer_addresses$658']; own = Script(files.part('misc_anims_list', 'script_reactions.mko'))
        names = [own.string(own.names, f[0]).decode() for f in own.functions]; here = []
        for kind, f, *rest in re.findall(r'\{\{(\w+), (?:\(ReactionEntry\))?(\w+)\}, (\w+), (\w+), (\w+)\}', open(files.gen + '/src/game/reactions_table.inc').read()):
            here.append((names[int(f, 16) - 1] if int(kind, 16) == 4 else f, tuple(int(x, 16) for x in rest)))
        self.names = {}; self.lost = set()
        for i in range(200):
            kind, f, *rest = program.u(at + 20 * i, 5); name = common.functions[f][0] if kind == 3 else program.name(f) if kind == 1 else None; self.names[i] = name
            same = [j for j, (n, _) in enumerate(here) if n == name]
            if same: self.new[i] = min(same, key=lambda j: (sum(a != b for a, b in zip(here[j][1], rest)), abs(j - i)))
        for i, n in OWN.items(): self.new[i] = len(here) + n
    def __call__(self, n):
        if n not in self.new: self.lost.add(self.names[n]); return 34
        return self.new[n]

def main():
    cube = Cube(sys.argv[1]); files = Files(sys.argv[3], sys.argv[4]); two = None; program = Program(cube.file('mk5gc_release.elf'))
    if sys.argv[2] != '-':
        iso = Iso(sys.argv[2]); pak, _ = iso.find('MKDA.PAK'); count, at, text = struct.unpack_from('<3I', iso.read(pak, 20), 8)
        index = iso.read(pak + at, 12 * count + text); names = {}
        for i in range(count):
            n, start, size = struct.unpack_from('<3I', index, 12 * i); n += 12 * count
            names[index[n:index.index(b'\0', n)].decode().split('\\')[-1].lower()] = pak + start, size
        two = lambda name: members(iso.read(*names[name]))[1]
    jax = Fighter(cube, two, program, files, 'jax', 'mkda_jax', 'c_jax'); here = 'mkda_jax'; own = jax.moves('mkda_jax.mko', ('da_muay_thai', 'da_judo', 'da_tonfa'))
    add = jax.style(5, 4, 'da_muay_thai', (here, 'muaythai.mko'), (here, 'muaythai_anims.sec'), 0) + jax.style(7, 46, 'da_judo', (here, 'judo.mko'), (here, 'judo_anims.sec'), 0)
    add += jax.style(9, 31, 'da_tonfa', (here, 'j_tonfa.mko'), (here, 'tonfa_anims.sec'), 6)
    def reversal(d):                                # the word that slides in when one of them turns a blow around
        s = Section(d)
        if two: s.items.append([2, b'DA_REVERSAL', picture(members(two('gameart.ssf')[0][1])[1][0x85][1])])
        return s.bytes()
    files.change(here, {'mkda_jax.mko': lambda d: own, 'sh_mkda_jax.sec': reversal}, add)
    shang = Fighter(cube, two, program, files, 'shangtsung', 'mkda_shang', 'c_shangtsung'); here = 'mkda_shang'; mine = shang.moves('mkda_shang.mko', ('da_snake', 'da_crane', 'da_straight_sword'))
    add = shang.style(5, 8, 'da_snake', (here, 'snake.mko'), (here, 'snake_anims.sec'), 0) + shang.style(7, 6, 'da_crane', (here, 'mantis.mko'), (here, 'mantis_anims.sec'), 0)
    add += shang.style(9, 17, 'da_straight_sword', ('kenshi', 'katana.mko'), ('kenshi', 'katana_anims.sec'), 5, 16, 4)
    def sword(d):
        s = Section(d); art = shang.members(2); at = next(i for i, x in enumerate(s.items) if x[0] == 2)
        s.items[at:at] = [[4, n, struct.pack('<2i', *which) + chunks(x[8:])] for n, (_, x), which in zip((b'WEAPON', b'WEAPON_TR', b'WEAPON_RF'), art[4:7], ((0, 0), (1, 1), (2, 1)))]      # and which pictures here are theirs
        s.items += [[3, b'WP_STRAIGHTSWORD_000', picture(art[24][1])], [3, b'STRAIGHTSWORD_TRAIL_000', picture(art[25][1])]] + [[2, n, picture(art[i][1])] for n, i in ((b'DA_FIRE', 19), (b'DA_GLOW', 20), (b'DA_SOUL', 22))]
        return reversal(s.bytes())
    files.change(here, {'mkda_shang.mko': lambda d: mine, 'sh_mkda_shang.sec': sword}, add); files.save()
    def pictures(d):                                # for the character select: the small one of each, then the large one in two pieces
        s = Section(d); art = [members(x)[1] for kind, x in two('pselart.ssf')[:2]]
        for name, small, page, large in ((b'JAX', 9, 1, 12), (b'SHANG_TSUNG', 15, 1, 2), (b'SONYA', 17, 1, 10), (b'KITANA', 27, 0, 53), (b'CAGE', 23, 0, 61), (b'QUAN_CHI', 13, 0, 57), (b'KANO', 25, 0, 59), (b'CYRAX', 21, 0, 63),
                                         (b'HSU_HAO', 39, 0, 65), (b'FROST', 33, 1, 0), (b'REPTILE', 43, 1, 14), (b'NITARA', 5, 1, 16), (b'KUNG_LAO', 29, 1, 6), (b'MAVADO', 37, 0, 55), (b'DRAHMIN', 35, 0, 51)):
            s.items += [[2, n + name + m, picture(x[1])] for n, m, x in ((b'HEAD_', b'', art[0][small]), (b'BODY_', b'_TOP', art[page][large]), (b'BODY_', b'', art[page][large + 1]))]
        return s.bytes()
    if two: files.change('pselect', {'pselect_art.sec': pictures}); files.save()
    if two:                                         # what they shout, then the sounds of their moves, numbered as src/deadly.c does
        b = iso.read(*iso.find('SNDSPS2/MSLASSET.MS2')); wanted = [(bank, i) for bank, n in ((72, 117), (71, 117), (25, 33), (40, 18)) for i in range(n)] + [(1, 52), (1, 57), (66, 193), (1, 82), (1, 87)]        # their names, the sound of a reversal, and that they win
        open(sys.argv[4] + '/sound/da_fighters.bank', 'wb').write(sounds(b, wanted))
    print('reactions not found:', jax.reactions.lost | shang.reactions.lost)
if __name__ == '__main__': main()
