"""deadly_fighters.py <GameCube disc of Deadly Alliance> <its PS2 disc> <geninclude> <data>
Makes the fighters who are only in Deadly Alliance into fighters of this game, from your own disc of that one. Deception's disc has
ten of them, begun and left unfinished: they stand where those are, and the other five begin as copies of its Johnny Cage. The two
games share most of their fighting, so the scripts with each attack's speed, reach, damage and combinations are rewritten word for
word in Deception's form, and nothing is looked up from the old game while playing. Every fighter gets files of their own, so whoever
shares a style with them keeps the usual one. Deception itself may come from either of its discs. Nothing is written before all of it is ready."""
import bisect, collections, os, re, struct, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
from deadly_alliance import members, animation, picture, chunks, stop, sounds
import deadly_kata, discs
from mko import Files, Script, Section, FUNCTION, NAMES, TABLE, put, read, u32

# ---- the GameCube disc ----

class Cube:
    def __init__(self, file):
        kind, self.disc = discs.open_game(file, os.path.join(os.environ['MKD_KIT'] + '/bin' if 'MKD_KIT' in os.environ else ROOT + '/game/build/tools', 'dtk' + '.exe' * (sys.platform == 'win32')))
        if kind != 'deadly-alliance-gamecube': stop(f'{self.disc.name} is {discs.TITLES[kind]}, and not {discs.TITLES["deadly-alliance-gamecube"]}')
    def file(self, name): return self.disc.whole('files/' + name)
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

# the functions of Deadly Alliance's scripts, in the order of their numbers; the rest are practice and hints for the computer, for which Deception has other ways
CALLS = dict(enumerate('_' + n for n in (
    'script_sleep true_branch branch print set_animation script_exit exit_float_int exit_4 exit_6 blend_to_ani blend_to_stance ani_to_frame_sound '
    'ani_to_frame_x_aniproc ani_to_frame_x ani_to_blend_frame slow_ani_x slow_ani_x_if_miss slow_ani_end if_collision_slow_ani_x back_to_normal set_my_state '
    'set_my_secondary_state set_ani_speed init_move init_ground_move init_ground_move_no_aniproc init_still_move init_air_move init_air_move_no_aniproc '
    'end_air_move init_3d_move init_3d_move_no_face init_3d_move_no_aniproc tightrope_restrictions_on tightrope_restrictions_off init_3d_reaction launch_me_up '
    'launch_n_land_ani land_chores hit_START_chores am_i_flipped am_i_flipped_or_turned is_he_flipped am_i_on_the_left is_my_chest_to_screen '
    'is_his_chest_to_screen am_i_blocking do_i_have_life_left am_i_airborn is_px_airborn was_button_pressed face_opponent_now face_opponent_180 ani_to_end '
    'play_sound2 enable_grounding force_away glitch_to_ani shake_camera blend_to_ani_frame ani_to_fall_to_frame snd_req blend_to_ani_inout '
    'myvel_his_angle_y_inout sweat_from_head newani_to_frame_x stop_me set_player_step set_player_movement_weight set_player_hiframe myvel_his_angle_y '
    'disable_grounding miss_branch block_branch hit_branch check_for_combo_message plyr_rotate_obj_y180 special_move_cam_him disable_impale_check '
    'disable_attack5 player_impale set_my_damage_multiplier random_voice_him add_facial_damage step_throw_into_check step_throw_outof_retract true_xfer_him '
    'super_charge_me clear_my_face_opponent_flag clear_both_face_opponent_flags set_both_face_opponent_flags disable_this_move_exec turn_me_pi '
    'enable_all_my_blocking damage_me damage_him ejb_release_other_player is_fast_getup release_other_player set_my_float_1 two_player_animation '
    'two_player_animation_match_attacker player_feet_land_chores wait_to_land disable_both_repel_flags rotate_towards_him myvel_my_angle_y ejb_call '
    'force_forward back_rollup_check chin3_max_air_hit_check enable_his_blocking disable_blocking disable_joy_temp disable_blocking_temp front_rollup_check '
    'set_ani_weight attack_to_frame_x weapon_trail_on weapon_trail_off air_collision_pause face_bleed_me wall_eligible_on wall_eligible_off disable_my_attacks '
    'shake_hit_voice random_hit_n_voice random_hit random_voice advance_my_moveset adjust_my_damage_multiplier adjust_his_damage_multiplier '
    'set_his_damage_multiplier nick_function noch_function bulvan_function if_collision_autoface_me was_button_and_direction ani_to_frame_x_col '
    'ani_to_frame_x_col2 ani_col_abort was_i_hit_x_times true_branch_next_style if_switching_to branch_next_style').split()))
CALLS.update({177: '_set_block_requirement', 213: '_got_hit_fx', 214: '_set_attack_type', 215: '_set_attackers_attack_region', 218: '_drone_xfer_him', 219: '_branch', 220: '_check_his_state',
    221: '_whoosh_fx', 222: '_special_move_cam_setup', 227: '_jmt_call'})
NUMBER = {}                                         # and in Deception's
for source, number in FUNCTION.items(): NUMBER.setdefault(NAMES[source - 1], number)
BUTTON = {7: 0, 4: 5, 6: 10, 5: 15}                 # the four attacks, as the scripts and as the lists of moves number them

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
VOICE = {0: 0, 1: 1, 2: 2, 3: 2, 4: 3, 5: 4, 6: 4, 7: 5, 8: 6, 9: 7, 10: 8, 11: 9, 12: 10, 13: 11, 14: 12, 15: 13, 16: 14, 17: 15}
SOUND = {}                                          # sounds of fights: Deadly Alliance's numbers and Deception's
for old, new, n in ((376, 3457, 12), (388, 3469, 3), (391, 3472, 4), (395, 3476, 2), (397, 3478, 3), (400, 3481, 4), (404, 3485, 2), (406, 3488, 4), (410, 3492, 3), (413, 3495, 6),
                    (419, 3501, 3), (422, 3504, 4), (426, 3508, 6), (432, 3514, 4), (436, 3518, 5)): SOUND.update({old + i: new + i for i in range(n)})
THERE = dict(gamecube=False, columns=6, letters=bytes.maketrans(b'BYAX', b'YAXB'))      # Deception's disc, and its lists of moves for the pause menu: a row's words, and how it names the four attacks
def from_gamecube():
    """When Deception's own files are its GameCube disc's: they number functions as the source does, and the sounds of fights 53 lower."""
    NUMBER.clear()
    for n, name in enumerate(NAMES, 1): NUMBER.setdefault(name, n)
    for old in SOUND: SOUND[old] -= 53
    THERE.update(gamecube=True, columns=5, letters=bytes(range(256)))
HARM = 0.75 / 0.8                                  # a hit takes 0.75 of its number there and 0.8 here
whole = lambda v: struct.unpack('<f', struct.pack('<I', v))[0]
real = lambda v: struct.unpack('<I', struct.pack('<f', v))[0]
ID = 0x100                                          # a style's number here is this and its number there

class Convert:
    """Writes Deadly Alliance's functions into one of Deception's scripts, in the place of those it has."""
    def __init__(self, script, reactions, shared, slots, keep=False):
        self.s, self.reactions, self.shared, self.slots, self.impale = script, reactions, shared, slots, None; self.more = None; self.first = len(script.functions) if keep else 0
        if not keep: script.functions = []; script.code = bytearray()
    def pose(self, n):
        if n >= 200 and n < 400: return 100 + self.shared[n - 200]
        if n >= 400: return n - 595 + 500 if 595 <= n < 600 else n
        return self.slots(n)
    def call(self, name, *args): self.s.code += struct.pack('<2I%dI' % len(args), NUMBER[name], 1 << 16 | len(args), *(a & 0xFFFFFFFF for a in args))
    def add(self, name, calls, target):
        """target(offset) is the number that a function gets here."""
        self.s.functions.append([self.s.add_string(self.s.names, name.encode()), len(self.s.code) // 4, 0]); hits = 0; fresh = True      # a blow there forgets the one before it, which may have been in the function that went on to this one
        said = None                                 # a press is used up once a check here has found it; there the same check may be made again, first to hold the opponent and then to go on
        for n, a in calls:
            f = CALLS.get(n); a = list(a)
            if self.more and self.more(self, n, a, target): continue
            if f is None or f == '_print': continue
            if name == 'kahn_foot_yes' and f == '_ani_to_frame_x' and 60 in (a[0], whole(a[0])): self.call('_ejb_call', 5000)      # a wall keeps the opponent near: he goes back himself
            if f in ('_was_button_pressed', '_was_button_and_direction', '_if_switching_to'):
                if said == (f, a): continue
                said = (f, a[:])
            elif f != '_true_xfer_him': said = None
            if f in ('_true_branch', '_branch', '_miss_branch', '_block_branch', '_hit_branch'): a = [target(a[0])]
            elif f == '_check_his_state': a[1] = target(a[1])
            elif f == '_true_branch_next_style': a = [a[0] + 1]
            elif f == '_if_switching_to': a = [ID + a[0]]
            elif f in ('_attack_to_frame_x', '_blend_to_ani', '_glitch_to_ani', '_two_player_animation', '_blend_to_ani_frame', '_launch_n_land_ani'): a[0] = self.pose(a[0])
            elif f == '_ani_to_frame_x_col': a[4] = self.reactions(a[4]); a[5] = real(whole(a[5]) * HARM)
            elif f == '_ani_to_frame_x_col2':       # the last argument is whether this blow counts even if one before it did
                if a.pop(): hits += 1
                else: hits = 0; fresh = False
                f = '_ani_to_frame_x_col'; a[4] = self.reactions(a[4]); a[5] = real(whole(a[5]) * HARM)
            elif f == '_ani_col_abort':
                if hits or fresh: self.call('_clear_collision_result')
                a[4] = self.reactions(a[4]); a[5] = real(whole(a[5]) * HARM); hits = 0; fresh = False; self.call('_set_attackers_attack_region', a[1]); self.call(f, *a); self.call('_wait_for_collision_result'); hits = 1; continue
            elif f in ('_damage_me', '_damage_him'): a = [real(whole(a[0]) * HARM)]
            elif f == '_chin3_max_air_hit_check': f = '_popup_reaction_max_hit_rules'
            elif f == '_bulvan_function': f, a = '_ejb_call', [200 + a[0]]
            elif f == '_ejb_release_other_player': a = [self.reactions(a[0])]
            elif f in ('_random_voice', '_random_voice_him'): a = [VOICE[a[0]]]
            elif f == '_shake_hit_voice': a[3] = VOICE.get(a[3], a[3])      # or none
            elif f == '_snd_req':
                if a[0] in SOUND: a = [SOUND[a[0]]]
                else: f, a = '_ejb_call', [1000 + a[0]]        # one that Deception lacks
            elif f == '_ejb_call' and a[0] == 50: a = [109]        # Drahmin's blow into the ground, for which Deception has another number of what it does
            elif f == '_player_impale': self.impale = a[0]; f, a = '_ejb_call', [25]           # with the weapon in the fighter's hand; where it goes in is in the weapon's data
            elif f == '_exit_4': f = '_exit_6'; a = [a[0], a[1], a[1], a[1], a[2], a[3]]
            elif f == '_nick_function' and a[0] in (5, 6, 12): f, a = '_ejb_call', [3000 + a[0]]   # the trail and the rings of Jax's punch into the ground, and the ice that Sub-Zero leaves
            elif f == '_noch_function' and a[0] in (3, 4): f, a = '_ejb_call', [4000 + a[0]]      # dust under Bo' Rai Cho's foot, and Scorpion's fire out of the ground
            elif f in ('_nick_function', '_jmt_call'): continue
            elif f not in NUMBER and f != '_ani_to_frame_x_col2': stop('a function of a script that is not known: ' + f)
            if f == '_attack_to_frame_x': hits = 0
            if f == '_ani_to_frame_x_col':
                hits += 1
                if hits > 1: self.call('_collision_result_dont_care')         # so that the next blow counts too
                elif fresh: self.call('_clear_collision_result')
                fresh = False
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

THROW = 23                          # its place among the attacks of a style
LISTS = ('quick', 'med_range', 'long_range', 'low_attack', 'threed_attack', 'reversal_attack', 'escape_attack', 'taunt_attack', 'charge_attack', 'knock_down_attack', 'pop_up_attack', 'throw_attack', 'anti_air_attack')
STAY = 0xFFFFFFFF

BY_CALL = {'throw_spear': 110, 'throw_iceball': 111, 'subzero_shaker': 112, 'blind_esp_push': 113, 'blind_esp_throw': 114, 'jax_fire_gun': 101, 'super_slide': 102, 'kano_ball': 103, 'kano_eye_laser2': 104, 'cyrax_spin': 105, 'cyrax_slice_and_dice': 106, 'the_whip_switch': 107, 'cyrus_stomp': 108}
START = 100                         # what src/deadly.c does as a fighter begins
class Fighter:
    OWN, COMMON, POSES, CLIPS = 3, 2, 10, {5: 11, 7: 12, 9: 13}      # which part of the file has the fighter's own script, what goes with it, the own movements, and those of each style
    like = {}                       # attacks of a style that lead nowhere, and which ones to put there: five for each button, by where the stick is
    more = None                     # what else a function of the scripts may mean: tools/deadly_moloch.py
    def __init__(self, cube, two, program, files, name, row, here):
        self.program, self.files, self.here, self.cube, self.who, self.row = program, files, here, cube, name, row
        self.parts = cube_members(cube.file('artgc/%s.ssf' % name)); self.two = two(name + '.ssf'); self.programs = {}       # its functions that a script of this one's calls
        self.common = Old(cube_members(cube.file('artgc/misc_anims_list.ssf'))[0][1])
        hands = [clip_name(x, True) for _, x in cube_members(cube_members(cube.file('artgc/misc_anims_list.ssf'))[2][1])]
        there = {i[1].split(b'__')[-1].decode(): k for k, i in enumerate(Section(files.part('misc_anims_list', 'shared_anims.sec')).items) if i[2]}
        self.shared = {k: there.get(n[:19]) for k, n in enumerate(hands) if n}
        self.shared = {k: next((v for t, v in there.items() if t[:len(n)] == n or n[:len(t)] == t), None) for k, n in enumerate(hands) if n}
        self.reactions = Reactions(program, self.common, files); self.new = here not in ('mkda_jax', 'mkda_shang'); short = here[5:]; self.sh = 'sh_%s.sec' % here; self.both = here[5:].upper() in BOTH; self.anims = 'da_' * self.both + short + '_anims.sec'
        if self.new: self.reactions.new.update(self.reactions.more)
    def weapon_table(self, s, c, name, rows, impale=None):
        """The description of a weapon, or of something else to hold, from the program's list of them. -> the table's number"""
        u = self.program.u; kinds = lambda b: (s.types.extend(struct.pack('>I', len(b)) + b), len(s.types) - 4 - len(b))[1]; numbers = kinds(b'\0')
        def until_0(p):
            out = [u(p)]
            while out[-1]: p += 4; out.append(u(p))
            return out
        w = u(self.program.at['weapon_tbl'] + 88 * rows, 22); part = lambda v: s.add_string(s.text, b'DA_%d' % (v & 0xFFFF)) if v & 0xFFFF else 0
        bones = c.table(name + '_bones', numbers, [[v] for v in until_0(w[1])]); trail = ends = anchors = hangs = 0
        if w[6]:
            trail = c.table(name + '_trail_bones', numbers, [[0x2001], [0]]); ends = c.table(name + '_trail_tails', numbers, [[v] for v in until_0(w[10])])
            anchors = c.table(name + '_trail_anchors', kinds(b'\1\1\0\2\2\2'), [u(w[9] + 24 * i, 6) for i in range(w[8])])
        if impale is not None: hangs = c.table(name + '_impale', kinds(b'\0' + b'\2' * 13), [u(self.program.at['impale_tbl'] + 112 * impale[0] + 56 * impale[1], 14)])
        return c.table(name + '_desc', kinds(bytes.fromhex('04850102020202020202020204850085850403020202020102020285')),
                       [[part(w[0]), bones, w[2], *u(w[3], 3), *u(w[4], 3), *u(w[5], 3), part(w[6]), trail, w[8], anchors, ends, part(w[11]), 0, *w[13:17], *((206, 0, real(-0.2), real(0.5)) if w[17] else (0, 0, 0, 0)), hangs]])
    def clips(self, part):
        return [animation(x) if x else b'' for _, x in self.members(part)]
    def style(self, part, row, new, base, poses, keep, weapon=None, impale=0, weapons=()):
        """One style: its script and its animations, both in the shape of one that Deception has, and the sign with its name in that game's lettering."""
        old = Old(self.parts[part][1]); s = Script(self.files.part(*base)); u = self.program.u; 
        there = self.clips(self.CLIPS[part]); slots = Slots(); slots.prepare([i for i, x in enumerate(there) if x])
        d = s.defs[s.unused - 1]; label = s.string(s.names, d[0]).decode(); word = u32(s.cells, 4 * d[2], 110)   # what the style is, and its lists for the computer
        moves_kind = next(t[1] for t in s.defs if s.types[t[1] + 3] == 16); s.defs = s.defs[:keep]; s.cells = s.cells[:4 * (s.defs[-1][2] + s.types[s.defs[-1][1] + 3] * s.defs[-1][3]) if s.defs else 0]; c = Convert(s, self.reactions, self.shared, slots); c.more = self.more
        target = lambda at: old.starts[at] + 1
        for name, calls in old.functions: c.add(name, calls, target)
        at = self.program.at['fstyle_table'] + 332 * row; r = u(at, 83)
        attacks = []
        for i in range(25):
            kind, which = r[33 + 2 * i:35 + 2 * i]
            if kind == 0: attacks += [0, which + 1]
            elif kind == 2: attacks += [2, self.own(which)]
            elif kind == 3:                         # from the script that all fighters share: this style gets one of its own
                name, calls = self.common.functions[which]; have = [s.string(s.names, f[0]).decode() for f in s.functions]
                attacks += [0, have.index(name) + 1 if name in have else c.add(name, calls, target)]
            elif self.program.name(which) in self.programs: attacks += [2, self.programs[self.program.name(which)]]
            else: attacks += [0, attacks[1]]; print('a button that leads to the program:', self.program.name(which))
        for empty, like in self.like.items(): attacks[2 * empty:2 * empty + 2] = attacks[2 * like:2 * like + 2]
        word[0] = ID + row; word[7:32] = r[7:32]
        for i in (13, 17, 26): word[i] = SOUND.get(word[i], 0)
        word[60:110] = attacks; word[32:60] = [0] * 28
        for i, moves in enumerate(self.lists(old, r[32], attacks)):
            if moves: word[33 + 2 * i] = c.table('%s_%s' % (label[:-5], LISTS[i]), moves_kind, moves + [[STAY] + [0] * 15])
        word[6] = s.add_string(s.text, new.encode() + b'_anims.sec')
        if weapons:
            hands = [self.weapon_table(s, c, new + '_' + 'rl'[i], w, None if c.impale is None else (c.impale, i)) for i, w in enumerate(weapons)]; word[1], word[2] = (hands + [0])[:2]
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
    def moves(self, base, styles, extra=()):
        """The fighter's own script: the special moves come after what Deception has there. A throw among them uses the style's animations, so its numbers move too."""
        old = Old(self.parts[3][1]); s = Script(self.files.part(self.here, base)); c = Convert(s, self.reactions, self.shared, lambda n: Slots().to.get(n, n), True); self.first = c.first + 1
        for name, calls in old.functions: c.add(name, [] if name.endswith('_cam') else calls, lambda at: old.starts[at] + self.first)
        if base == 'mkda_jax.mko':                  # his gun is on his back from the start
            s.functions[0][1] = len(s.code) // 4; s.functions[1][1] = len(s.code) // 4; c.call('_ejb_call', START); s.code += bytes(4)
        t = next(t for t in s.defs if s.string(s.names, t[0]).endswith(b'_styles'))
        if self.new:                                # nothing of what Deception's own body wore, and the names of this one's files
            mine = 4 * next(t for t in s.defs if s.string(s.names, t[0]).endswith(b'_player_data'))[2]
            for at in (8, 9, 17, 18):
                f = u32(s.cells, mine + 4 * at)[0]
                if f: s.functions[f - 1][1] = len(s.code) // 4; c.call('_ejb_call', START) if at in (8, 17) else None; s.code += bytes(4)
            t[2:] = [len(s.cells) // 4 + 1, 3]; s.cells += struct.pack('<4I', s.defs.index(t) + 1, 0, 0, 0)
            for at in (3, 12): put(s.cells, mine + 4 * at, s.add_string(s.text, self.anims.encode()))
            put(s.cells, mine + 4 * 23, s.add_string(s.text, self.sh.encode()))
            for name, w in extra: self.weapon_table(s, c, name, w)
        for i, n in enumerate(styles): put(s.cells, 4 * (t[2] + i), s.add_string(s.text, n.encode() + b'.mko'))
        self.specials(s, c, base[:-4])
        listed = next(t for t in s.defs if s.string(s.names, t[0]).endswith(b'_movelist')); rows = self.listed(); s.cells += struct.pack('<I', s.defs.index(listed) + 1); listed[2:] = [len(s.cells) // 4, len(rows)]
        for style, name, buttons in rows: s.cells += struct.pack('<%dI' % THERE['columns'], style, s.add_string(s.text, name), 0, *(s.add_string(s.text, buttons) for _ in range(THERE['columns'] - 4)), 0)
        return s.bytes()
    def specials(self, s, c, name):
        """Which special moves the computer has at each distance. Deadly Alliance keeps one list for each fighter and says with bits where a move
        is good: 1 close by, 2 and 4 further away, 8 far away, 128 against someone in the air. Deception has a list for each of those; the bits are the last word of a row, so that ai.c can tell 2 from 4."""
        u = self.program.u; code = u(self.program.at['drone_ai_get_random_special_move'], 5)
        count, rows = u((((code[2] & 0xFFFF) << 16) + (code[4] & 0xFFFF) + 8 * self.row) & 0xFFFFFFFF, 2); lists = {0: [], 1: [], 2: [], 12: []}
        for i in range(u(count)):
            kind, which, locked, good = u(rows + 16 * i, 4)
            if kind == 2: which = self.own(which)
            elif self.program.name(which) in BY_CALL:       # it is in the program there and in src/deadly.c here
                call = BY_CALL[self.program.name(which)]; s.functions.append([s.add_string(s.names, self.program.name(which).encode()), len(s.code) // 4, 0]); c.call('_ejb_call', call); s.code += bytes(8); which = len(s.functions)
            else: stop('a special move for the computer that is not known: %s' % self.program.name(which))
            row = ([] if locked == STAY else [0x40000000 | locked]) + [0x04000000 | which, STAY]
            for at, bits in ((0, 1), (1, 6), (2, 8), (12, 128)):
                if good & bits: lists[at].append((row + [0] * 15)[:15] + [good])
        s.types += b'\0\0\0\20' + bytes(16)
        kind = len(s.types) - 20; mine = next(t for t in s.defs if s.string(s.names, t[0]).endswith(b'_player_data'))
        for at, moves in lists.items():
            if moves: put(s.cells, 4 * (mine[2] + 48 + 2 * at), c.table('%s_%s' % (name, LISTS[at]), kind, moves + [[STAY] + [0] * 15]))
    def listed(self):
        """The moves list of the pause menu: style (3: special moves), name and buttons, as Deadly Alliance has it."""
        who = {'subzerette': b'frost', 'vamp_f': b'f_vamp', 'rayden': b'raiden', 'drunkenfighter': b'fatman'}.get(self.who, self.who.encode())
        x = next(x for _, x in cube_members(self.cube.file('artgc/movelist_data.ssf')) if x[24:].startswith(who + b'_movelist\0'))
        text = 24 + (len(who) + 10 + 3 & ~3); at = x.index(b'\1\3\0\xd0', text); out = []; word = lambda o: x[text + o:x.index(b'\0', text + o)]
        while x[at:at + 4] == b'\1\3\0\xd0':
            style, name, buttons = struct.unpack_from('>3I', x, at + 4); at += 16
            out.append((style, word(name).replace(b'\n', b' ').upper(), word(buttons).translate(THERE['letters'])))
        return out
def clip_name(x, big): return re.sub(r'\.M?K?A?$', '', x[4:24].split(b'\0')[0].decode('latin1').upper()) if x else ''

OWN = {155: 0, 100: 1, 196: 2, 197: 2, 198: 3, 175: 4, 176: 5, 44: 6, 45: 7, 76: 8, 77: 9, 109: 10, 10: 11, 12: 12, 32: 13, 33: 14, 52: 15, 149: 17, 193: 47}       # those that Deception lacks or changed and src/deadly.c has
OWN_REACTIONS = 315                  # what Deception has; src/deadly.c numbers its own after them
SCRIPTS = (34, 35, 37, 71, 75, 78, 87, 98, 105, 106, 138, 142, 143, 156, 158, 162, 163, 164, 165, 168, 154, 169, 177, 199, 129, 190, 157)      # those that are scripts there and missing or over sooner or later here: brought over
MORE = {101: 18, 94: 19, **{n: 20 + i if i < 20 else 22 + i if i < 24 else 24 + i for i, n in enumerate(SCRIPTS)}}
def reaction_scripts(program, common, files, shared):
    """Deadly Alliance's own scripts of what a hit does, at the end of the one that all fighters share."""
    def add(d):
        s = Script(d); c = Convert(s, None, shared, lambda n: n, True); at = program.at['tbl_xfer_addresses$658']; wanted = []
        for n in SCRIPTS: kind, f = program.u(at + 20 * n, 2); assert kind == 3; wanted.append(f)
        first = len(s.functions) + 1
        def target(start):
            f = common.starts[start]
            if f not in wanted: wanted.append(f)
            return first + wanted.index(f)
        for f in wanted: name, calls = common.functions[f]; c.add('da_' + name, calls, target)
        print('the first of the reactions is function', first); return s.bytes()
    files.change('misc_anims_list', {'script_reactions.mko': add})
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
        assert len(here) == OWN_REACTIONS
        for i, n in OWN.items(): self.new[i] = len(here) + n
        self.more = {i: len(here) + n for i, n in MORE.items()}
    def __call__(self, n):
        if n not in self.new: self.lost.add(self.names[n]); return 34
        return self.new[n]

BOTH = ('SCORPION', 'SUBZERO', 'RAIDEN', 'KENSHI', 'LIMEI', 'BORAICHO')      # those who are in both games: here as they are in Deadly Alliance, besides Deception's own
# The fighters: name of their files there, their row in the program's list, their file here, and the names of the three styles with their rows
CAST = (('jax', 1, 'mkda_jax'), ('shangtsung', 2, 'mkda_shang'),
        ('kunglao', 3, 'mkda_kunglao', ('mantis', 33), ('shaolin_fist', 15), ('broadsword', 20)), ('cage', 14, 'mkda_cage', ('karate', 0), ('jeet_kune_do', 10), ('nunchaku', 44)),
        ('sonya', 9, 'mkda_sonya', ('kenpo', 9), ('tae_kwon_do', 3), ('kali', 21)), ('kitana', 15, 'mkda_kitana', ('eagle_claw', 30), ('bagua', 26), ('steel_fan', 54)),
        ('vamp_f', 17, 'mkda_nitara', ('leopard', 48), ('fu_jow_pai', 63), ('kama', 22)), ('subzerette', 11, 'mkda_frost', ('tong_bei', 34), ('yuan_yang', 29), ('daggers', 52)),
        ('quanchi', 12, 'mkda_quanchi', ('tang_soo_do', 5), ('escrima', 7), ('broadswords', 24)), ('drahmin', 18, 'mkda_drahmin', ('netherealm', 51), ('oni', 50), ('iron_club', 53)),
        ('kano', 21, 'mkda_kano', ('xing_yi', 28), ('aikido', 47), ('butterfly_knives', 23)), ('mavado', 13, 'mkda_mavado', ('long_fist', 38), ('wing_chun', 27), ('hooksword', 35)),
        ('reptile', 16, 'mkda_reptile', ('hung_gar', 1), ('crab', 14), ('kirehashi', 56)), ('cyrax', 6, 'mkda_cyrax', ('ninjitsu', 39), ('sambo', 59), ('pulse_blade', 55)),
        ('khan', 7, 'mkda_hsuhao', ('shuai_chiao', 62), ('wrestling', 61), ('sun_moon', 60)),
        ('scorpion', 0, 'mkda_scorpion', ('hapkido', 12), ('pi_gua', 36), ('ninja_sword', 25)), ('subzero', 19, 'mkda_subzero', ('shotokan', 45), ('dragon', 32), ('kori_blade', 57)),
        ('rayden', 10, 'mkda_raiden', ('nan_chuan', 41), ('jujutsu', 58), ('staff', 18)), ('blind', 5, 'mkda_kenshi', ('tai_chi', 2), ('san_shou', 40), ('katana', 19)),
        ('limei', 4, 'mkda_limei', ('baji_quan', 13), ('lui_he_ba_fa', 11), ('sai', 37)), ('drunkenfighter', 20, 'mkda_boraicho', ('drunken_fist', 16), ('mi_zong', 42), ('jojutsu', 43)))
HOLDS = {'scorpion': (('spear_hand', 19), ('spear_hip', 20)), 'kunglao': (('hat_hand', 37), ('hat_head', 38), ('hat_chest', 39)), 'cyrax': (('cutter_chest', 40), ('cutter_back', 41)), 'drahmin': (('mask', 42),)}        # what they have besides the weapon of their style
def make(fighter, common_pictures, styles):
    """The files of one of the thirteen that this game has no more than a beginning of."""
    f, files, here, short = fighter, fighter.files, fighter.here, fighter.here[5:]
    if not re.search(TABLE % here, files.listing, re.S):        # Deception has nothing of them: a copy of Johnny Cage to begin with
        d = files.read('mkda_cage.ssf')
        files.listing = 'extern const MkFileEntry %s_file_table[];\n' % here + files.listing; rows = files.new_part('ssf_' + here, here + '.ssf', here); contents = []
        for v, n, at, size in files.parts('mkda_cage')[1:]:
            if n in ('sh_mkda_cage.sec', 'cage_anims.sec'): name = f.sh if n[:2] == 'sh' else f.anims; v = files.new_part(name.replace('.', '_'), name, here)
            elif n == 'mkda_cage.mko': v = files.new_part('cmo_' + here, here + '.mko', here)
            elif n.startswith('da_') or n.startswith('style_') or n.endswith('_anims.sec') and n != 'pz_jax_anims.sec' or n in ('karate.mko', 'jeetkunedo.mko', 'nunchaku.mko'): continue
            contents.append((v, d[at:at + size]))
        files.write(here, rows, contents); files.listing = files.listing.replace('native_disc_files[] = {', 'native_disc_files[] = {%s_file_table, ' % here)
    names = ['da_' + n for n, _ in styles]; own = f.moves(here + '.mko', names, HOLDS.get(f.who, ())); add = []; u = f.program.u
    weapons = [w & 0xFF for w in u(f.program.at['plyr_table'] + 272 * f.row + 176, 2) if w != 0xFFFFFFFF and w]
    for part, name, (_, row) in zip((5, 7, 9), names, styles):
        add += f.style(part, row, name, ('mkda_jax', 'muaythai.mko'), ('mkda_jax', 'muaythai_anims.sec'), 0, weapons=weapons if part == 9 else ())
    def art(d):                                     # the weapons and pictures are Deadly Alliance's: DA_ and the number that its program knows them by
        s = Section(d); there = f.members(1 if f.who == 'subzerette' else 2); s.items = [i for i in s.items if i[0] not in (3, 4) and not i[1].startswith(b'DA_')]; at = next(i for i, x in enumerate(s.items) if x[0] == 2)
        s.items[at:at] = [[4, b'DA_%d' % n, x[:8] + chunks(x[8:])] for n, (kind, x) in enumerate(there) if kind == 4]
        s.items += [[kind, b'DA_%d' % n, picture(x)] for n, (kind, x) in enumerate(there) if kind == 3 or kind == 2 and common_pictures[x] < 4]
        first = {'reptile': 7, 'cyrax': 9}.get(f.who)       # their blood is not red
        if first:
            for i in range(11): s.find(b'BLOOD%d' % (i + 1))[2] = s.find(b'DA_%d' % (first + i))[2]
            s.items = [i for i in s.items if i[1] not in [b'DA_%d' % n for n in range(first, first + 11)]]
        s.items += [[2, n, picture(members(f.gameart[0][1])[1][i][1])] for n, i in ((b'DA_REVERSAL', 0x85), (b'DA_POWERUP', 0x86), (b'DA_SMOKE', 0x7B), (b'DA_SPARK', 0x7C), *[(b'DA_MIST', 0x82)] * (f.who in ('subzerette', 'subzero')), *[(b'DA_SHARDS', 0x12)] * (f.who == 'cyrax'))]
        if f.face: lil = s.find(b'LILHEAD'); lil[2] = small_face(picture(members(f.gameart[0][1])[1][0x15][1]) if THERE['gamecube'] else lil[2], *f.face)      # in the place of a picture of its size in the PS2's form
        return s.bytes()
    def poses(d):
        s = Section(d); there = f.clips(10)
        for i, item in enumerate(s.items[:33]): x = there[i] if i < len(there) else b''; item[0], item[1], item[2] = 5, item[1].split(b'__')[0] + b'__' + (clip_name(x, False).encode() or b'NULL'), x
        return s.bytes()
    files.change(here, {here + '.mko': lambda d: own, f.sh: art, f.anims: poses}, add)

LARGE = {'SONYA': (1, 10), 'KITANA': (0, 53), 'FROST': (1, 0), 'REPTILE': (1, 14), 'NITARA': (1, 16), 'KANO': (0, 59), 'CYRAX': (0, 63), 'HSU_HAO': (0, 65), 'MAVADO': (0, 55), 'DRAHMIN': (0, 51),
         'DA_SCORPION': (0, 45), 'DA_SUBZERO': (0, 47), 'DA_RAIDEN': (1, 4), 'DA_KENSHI': (0, 49), 'DA_LIMEI': (0, 67), 'DA_BORAICHO': (1, 8)}
EYES = {'SONYA': (147, 63), 'KITANA': (165, 56), 'FROST': (163, 93), 'NITARA': (122, 95), 'DRAHMIN': (148, 58), 'KANO': (143, 68), 'CYRAX': (150, 82), 'REPTILE': (98, 54), 'MAVADO': (134, 60), 'HSU_HAO': (118, 84),
        'DA_SCORPION': (126, 68), 'DA_SUBZERO': (169, 72), 'DA_RAIDEN': (147, 66), 'DA_KENSHI': (137, 62), 'DA_LIMEI': (116, 54), 'DA_BORAICHO': (121, 79)}
class Pixels:
    """A picture of the PS2 with 256 colours, to be read and changed; src/ps2texture.c has how they lie."""
    def __init__(self, x):
        tag = bytes((3, 0, 0, 0, 0, 0, 0, 16, 14)) + bytes(7); at = []; i = x.find(tag); self.x = bytearray(x); self.w, self.h = struct.unpack_from('<2I', x, 1)
        while i >= 0: at.append(i + 80); i = x.find(tag, i + 80)
        self.image, self.palette = at[0], at[-1]
    def at(self, x, y): return self.image + (y & ~15) * self.w + (x & ~15) * 2 + ((((y & ~3) >> 1) + (y & 1)) & 7) * self.w * 2 + ((x + (((y + 2) >> 2) & 1) * 4) & 7) * 4 + (y >> 1 & 1) + (x >> 2 & 2)
    def colour(self, i): return self.palette + 4 * (i & ~0x18 | (i & 8) << 1 | (i & 16) >> 1)
    def __getitem__(self, xy): i = self.colour(self.x[self.at(*xy)]); return self.x[i:i + 4]
def small_face(like, top, body, middle):
    """The strip with the eyes that stands under the life bar, 17 lines high, from the large picture of the character select."""
    WIDE, SMALLER = 46, 1.45; to = Pixels(like); parts = Pixels(top), Pixels(body); out = {}
    def part(at): i = int(at); return [(i, 1 - at + i), (i + 1, at - i)]
    for y in range(17):
        for x in range(WIDE):
            s = [0.0] * 4
            for dy in (0.25, 0.75):
                for dx in (0.25, 0.75):
                    for u, a in part(middle[0] + (x + dx - WIDE / 2) * SMALLER):
                        for v, b in part(middle[1] + (y + dy - 8) * SMALLER):
                            c = parts[v >= parts[0].h][u, v - parts[0].h if v >= parts[0].h else v]; k = a * b * c[3] / 4
                            for i in range(3): s[i] += c[i] * k
                            s[3] += k
            if s[3] >= 8: out[10 + x, 7 + y] = tuple(min(255, round(c / s[3])) for c in s[:3]) + (min(128, round(s[3])),)
    boxes = [sorted(out.values())]              # as many groups of like colours as there is room for
    while len(boxes) < 255:
        spread = lambda b: max((max(c[i] for c in b) - min(c[i] for c in b), i) for i in range(4))
        n = max(range(len(boxes)), key=lambda n: spread(boxes[n])[0]); size, i = spread(boxes[n])
        if size == 0: break
        b = sorted(boxes.pop(n), key=lambda c: c[i]); half = next((k for k in range(len(b) // 2, len(b)) if b[k][i] > b[0][i]), 0); half = next(k for k in range(half + 1) if b[k][i] == b[half][i]); boxes += [b[:half], b[half:]]
    which = {c: n + 1 for n, b in enumerate(boxes) for c in b}; to.x[to.palette:to.palette + 1024] = bytes(1024)
    for n, b in enumerate(boxes): i = to.colour(n + 1); to.x[i:i + 4] = bytes(round(sum(c[k] for c in b) / len(b)) for k in range(4))
    for y in range(to.h):
        for x in range(to.w): to.x[to.at(x, y)] = which.get(out.get((x, y)), 0)
    return bytes(to.x)

def main():
    if len(sys.argv) != 5: stop('the fighters need both of its discs: deadly_fighters.py <GameCube disc> <PS2 disc> <geninclude> <data>')
    files = Files(sys.argv[3], sys.argv[4])
    if 'da_tonfa' in files.listing: stop('the fighters are there already: run setup.py first')
    cube = Cube(sys.argv[1]); program = Program(cube.file('mk5gc_release.elf'))
    kind, iso = discs.open_game(sys.argv[2])
    if kind != 'deadly-alliance': stop(f'{iso.name} is {discs.TITLES[kind]}, and not {discs.TITLES["deadly-alliance"]}')
    names = discs.packed_files(iso)
    two = lambda name: members(iso.read(*names[name]))[1]
    if os.path.exists(sys.argv[4] + '/gamecube'): from_gamecube()            # whose files setup.py found
    jax = Fighter(cube, two, program, files, 'jax', 1, 'mkda_jax'); reaction_scripts(program, jax.common, files, jax.shared); here = 'mkda_jax'; own = jax.moves('mkda_jax.mko', ('da_muay_thai', 'da_judo', 'da_tonfa'))
    add = jax.style(5, 4, 'da_muay_thai', (here, 'muaythai.mko'), (here, 'muaythai_anims.sec'), 0) + jax.style(7, 46, 'da_judo', (here, 'judo.mko'), (here, 'judo_anims.sec'), 0)
    add += jax.style(9, 31, 'da_tonfa', (here, 'j_tonfa.mko'), (here, 'tonfa_anims.sec'), 6)
    def reversal(d):                                # the word that slides in when one of them turns a blow around
        s = Section(d)
        s.items.append([2, b'DA_REVERSAL', picture(members(two('gameart.ssf')[0][1])[1][0x85][1])])
        return s.bytes()
    files.change(here, {'mkda_jax.mko': lambda d: own, 'sh_mkda_jax.sec': reversal}, add)
    shang = Fighter(cube, two, program, files, 'shangtsung', 2, 'mkda_shang'); here = 'mkda_shang'; mine = shang.moves('mkda_shang.mko', ('da_snake', 'da_crane', 'da_straight_sword'))
    add = shang.style(5, 8, 'da_snake', (here, 'snake.mko'), (here, 'snake_anims.sec'), 0) + shang.style(7, 6, 'da_crane', (here, 'mantis.mko'), (here, 'mantis_anims.sec'), 0)
    add += shang.style(9, 17, 'da_straight_sword', ('kenshi', 'katana.mko'), ('kenshi', 'katana_anims.sec'), 5, 16, 4)
    def sword(d):
        s = Section(d); art = shang.members(2); at = next(i for i, x in enumerate(s.items) if x[0] == 2)
        s.items[at:at] = [[4, n, struct.pack('<2i', *which) + chunks(x[8:])] for n, (_, x), which in zip((b'WEAPON', b'WEAPON_TR', b'WEAPON_RF'), art[4:7], ((0, 0), (1, 1), (2, 1)))]      # and which pictures here are theirs
        s.items += [[3, b'WP_STRAIGHTSWORD_000', picture(art[24][1])], [3, b'STRAIGHTSWORD_TRAIL_000', picture(art[25][1])]] + [[2, n, picture(art[i][1])] for n, i in ((b'DA_FIRE', 19), (b'DA_GLOW', 20), (b'DA_SOUL', 22))]
        return reversal(s.bytes())
    files.change(here, {'mkda_shang.mko': lambda d: mine, 'sh_mkda_shang.sec': sword}, add)
    def pictures(d):                                # for the character select: the small one of each, then the large one in two pieces
        s = Section(d); art = [members(x)[1] for kind, x in two('pselart.ssf')[:2]]
        for name, small, page, large in ((b'JAX', 9, 1, 12), (b'SHANG_TSUNG', 15, 1, 2), (b'SONYA', 17, 1, 10), (b'KITANA', 27, 0, 53), (b'CAGE', 23, 0, 61), (b'QUAN_CHI', 13, 0, 57), (b'KANO', 25, 0, 59), (b'CYRAX', 21, 0, 63),
                                         (b'HSU_HAO', 39, 0, 65), (b'FROST', 33, 1, 0), (b'REPTILE', 43, 1, 14), (b'NITARA', 5, 1, 16), (b'KUNG_LAO', 29, 1, 6), (b'MAVADO', 37, 0, 55), (b'DRAHMIN', 35, 0, 51),
                                         (b'DA_SCORPION', 3, 0, 45), (b'DA_SUBZERO', 19, 0, 47), (b'DA_RAIDEN', 31, 1, 4), (b'DA_KENSHI', 7, 0, 49), (b'DA_LIMEI', 11, 0, 67), (b'DA_BORAICHO', 41, 1, 8)):
            s.items += [[2, n + name + m, picture(x[1])] for n, m, x in ((b'HEAD_', b'', art[0][small]), (b'BODY_', b'_TOP', art[page][large]), (b'BODY_', b'', art[page][large + 1]))]
        return s.bytes()
    files.change('pselect', {'pselect_art.sec': pictures})
    lost = jax.reactions.lost | shang.reactions.lost
    count = collections.Counter(x for who, *_ in CAST for kind, x in members(two(who + '.ssf')[2][1])[1] if kind == 2)
    for who, row, here, *styles in CAST[2:]:
        f = Fighter(cube, two, program, files, who, row, here); f.gameart = two('gameart.ssf'); name = 'DA_' * f.both + here[5:].upper().replace('HSUHAO', 'HSU_HAO'); f.face = name in EYES and (*(members(two('pselart.ssf')[LARGE[name][0]][1])[1][LARGE[name][1] + i][1] for i in (0, 1)), EYES[name]); make(f, count, styles); lost |= f.reactions.lost
    deadly_moloch.add(files, cube, two, program)
    files.changed['sound/da_fighters.bank'] = sounds(iso.read(*iso.find('SNDSPS2/MSLASSET.MS2')), cues(program)); deadly_kata.add(files, iso); files.save()
    print('reactions not found:', lost)
# The PS2's numbers of the banks of sounds: what the fighters shout, and by the GameCube's number the announcer, the sounds of fights and the fighters' own
SHOUTS = (72, 71, 67, 70, 73, 75, 68, 69, 77, 76, 74)      # the last is Moloch's
BANKS = {1: 1, 2: 2, 3: 66, 62: 25, 63: 41, 64: 36, 65: 39, 66: 42, 67: 29, 68: 28, 70: 24, 71: 21, 72: 27, 73: 31, 74: 33, 75: 30, 76: 22, 78: 40, 80: 26, 81: 35, 83: 38, 69: 23, 77: 37, 79: 32, 82: 34, 84: 20, 85: 78, 86: 79, 87: 80,
         95: 72, 90: 71, 89: 67, 88: 70, 91: 73, 92: 75, 93: 68, 94: 69, 97: 77, 98: 76, 96: 74, 19: 96}
def cues(program):
    """What the fighters shout, then every sound by its number in Deadly Alliance: src/deadly.c counts on it. Those of others are left empty."""
    at = program.at['mk_sound_table']; out = [(bank, i) for bank in SHOUTS for i in range(117)]
    for i in range(1410):
        bank, cue = program.u(at + 28 * i, 2); out.append((BANKS[bank], cue) if bank in BANKS else (1, 0xFFFFFF))
    return out
if __name__ == '__main__':
    sys.modules['deadly_fighters'] = sys.modules['__main__']; import deadly_moloch
    try: main()
    except discs.Problem as e: stop(str(e))
