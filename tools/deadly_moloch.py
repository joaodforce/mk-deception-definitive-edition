"""Moloch, the boss of Deadly Alliance, as a fighter of this game: called by tools/deadly_fighters.py, which has what all its fighters share.
He has one style, in all three places as Deception's own boss has his, and Deception's code for that boss is his grown further: a bit in the
fighter's data turns it on. What was in Deadly Alliance's program and not in a script is in src/deadly_moves_boss.h, reached by number.

deadly_moloch.py <GameCube disc of Deadly Alliance> <its PS2 disc> <geninclude> <data> adds him where the others are already."""
import struct, sys
import deadly_fighters as d
from deadly_fighters import CALLS, STAY, THERE, SOUND, Convert, Fighter, Old, members, real, whole
from mko import Files, Script, Section, put, u32

HERE, STYLE, ROW, BOSS = 'mkda_moloch', 'da_moloch', 49, 5             # 5: the first cell of his data: a fighter, and a boss
CHAIN, ON_AND_ON = 5100, 5175                                          # numbers for src/deadly_moves_boss.h: the three of _jmt_call, and whether a blow goes on into the next
BREATH, INTRO = 5180, 5181
HITS = {172: 'r_thrown_moloch', 174: 'r_thrown2_moloch', 195: 'r_moloch_faceonfront'}       # scripts all fighters share there, which only his blows lead to
# What his blows do, by the numbers src/deadly.c gives them, and then what blows do to him
REACTIONS = {172: 368, 174: 369, 194: 370, 195: 371, 173: 372}
# Close by, further away, and far away: his attacks by their place in the style, and his own moves by name. Deadly Alliance lists them in fstyle_table and moloch_moves
MOVES = {1: ('z_moloch_ground_pound', 'z_moloch_leap_forward', 'breath'), 2: ('z_moloch_ground_pound', 'z_moloch_leap_forward', 'breath'), 12: ('z_moloch_leap_forward', 'breath')}
# There he has no list of moves, as nobody plays him: the names are ours. Buttons as in that game's lists: B, Y, A and X are the four attacks, / towards, : away, { down, r the throw
LISTED = ((0, b'SWINGING BALL', b'B'), (0, b'RISING BALL', b'Y'), (0, b'BACKHAND', b'A'), (0, b'LEAP', b'/+A'), (0, b'CRUSHING BALL', b'X'), (0, b'THROW', b'r'), (0, b'BAD BREATH', b':+X'),
          (0, b'GROUND POUND', b'{+r'), (0, b'TAUNT', b'/+X'), (0, b'BATTER UP', b'{+Y,Y'), (0, b'ONE TWO', b':+Y,Y'), (0, b'BALL AND CHAIN', b'/+Y,Y,Y'))

def more(c, n, a, target):
    """What only his scripts call."""
    if n in (164, 189): return True                                     # for the practice mode
    if n == 175: c.call('_ejb_call', ON_AND_ON); c.call('_true_branch', target(a[0])); return True       # the same place at every difficulty
    if CALLS.get(n) == '_jmt_call': c.call('_ejb_call', CHAIN + a[0]); return True

class Boss(Fighter):
    OWN, COMMON, POSES, CLIPS, more = 2, 1, 9, {4: 10}, staticmethod(more)
    like = {2: 0, 12: 10, 17: 15, 20: 23}       # nobody plays him there, and some buttons do nothing
    def clips(self, part):              # he blocks as whoever holds a weapon does here, and what is low as what is high: he cannot duck
        there = super().clips(part)
        if part == 10:
            for to, at in ((9, 17), (10, 21), (13, 17), (14, 21), (15, 18)): there[to] = there[at]
        return there
    def script(self):
        s = Script(self.files.part(HERE, HERE + '.mko')); poses = d.Slots(); c = Convert(s, self.reactions, self.shared, lambda n: poses.to.get(n, n), True); c.more = more
        old, common = Old(self.parts[4][1]), self.common; names = [s.string(s.names, f[0]).decode() for f in s.functions]; first = c.first + 1
        for name, calls in old.functions: c.add(name, calls, lambda at: old.starts[at] + first)       # all of his style's here too: what hits do to him, and what the computer does from afar
        wanted = [common.named(n) for n in HITS.values()]; shared = len(s.functions) + 1
        def target(at):
            f = common.starts[at]
            if f not in wanted: wanted.append(f)
            return shared + wanted.index(f)
        for f in wanted: c.add(common.functions[f][0], common.functions[f][1], target)
        for name, number in (('moloch_bad_breath', BREATH), ('moloch_taunt_cam_cut', INTRO)):
            s.functions.append([s.add_string(s.names, name.encode()), len(s.code) // 4, 0]); c.call('_ejb_call', number); s.code += bytes(8); self.programs[name] = len(s.functions)
        named = lambda n: next(i + 1 for i, f in enumerate(s.functions) if i >= first - 1 and s.string(s.names, f[0]).decode() == n)
        table = lambda end: next(t for t in s.defs if s.string(s.names, t[0]).endswith(end))
        data = 4 * table(b'_player_data')[2]
        for at in (8, 9, 17, 18):                                       # nothing of what the body that this file begins with wore
            f = u32(s.cells, data + 4 * at)[0]
            if f: s.functions[f - 1][1] = len(s.code) // 4; c.call('_ejb_call', d.START) if at in (8, 17) else None; s.code += bytes(4)
        put(s.cells, data, BOSS); text = lambda t: s.add_string(s.text, t.encode())
        for at in (3, 12): put(s.cells, data + 4 * at, text(self.anims))
        put(s.cells, data + 4 * 23, text(self.sh)); row = self.program.at['plyr_table'] + 272 * self.row
        for at in (7, 16): put(s.cells, data + 4 * at, self.program.u(row + 36))
        put(s.cells, data + 4 * 35, *self.program.u(row + 240, 3)); put(s.cells, data + 4 * 47, *[0] * 28)
        t = table(b'_styles'); t[2:] = [len(s.cells) // 4 + 1, 3]; s.cells += struct.pack('<4I', s.defs.index(t) + 1, *[text(STYLE + '.mko')] * 3)
        t = table(b'_ground_collision'); at = self.program.at['moloch_ground_colls']; rows = []
        while not rows or rows[-1][0] != STAY: rows.append(self.program.u(at + 20 * len(rows), 5))
        t[2:] = [len(s.cells) // 4 + 1, len(rows)]; s.cells += struct.pack('<I', s.defs.index(t) + 1) + b''.join(struct.pack('<5I', *r) for r in rows)
        s.types += b'\0\0\0\20' + bytes(16); kind = len(s.types) - 20
        does = {n: named(n.replace('z_moloch_', 'moloch_')) if n != 'breath' else self.programs['moloch_bad_breath'] for v in MOVES.values() for n in v}
        for at, moves in MOVES.items(): put(s.cells, data + 4 * (48 + 2 * at), c.table('moloch_%s' % d.LISTS[at], kind, [([0x04000000 | does[n], STAY] + [0] * 14) for n in moves] + [[STAY] + [0] * 15]))
        t = table(b'_movelist'); s.cells += struct.pack('<I', s.defs.index(t) + 1); t[2:] = [len(s.cells) // 4, len(LISTED)]
        for style, name, buttons in LISTED: s.cells += struct.pack('<%dI' % THERE['columns'], style, s.add_string(s.text, name), 0, *(s.add_string(s.text, buttons.translate(THERE['letters'])) for _ in range(THERE['columns'] - 4)), 0)
        self.first = first; return s.bytes()

def add(files, cube, two, program):
    f = Boss(cube, two, program, files, 'moloch', 8, HERE); f.reactions.new.update(REACTIONS)
    begun = files.read('mkda_cage.ssf'); files.listing = 'extern const MkFileEntry %s_file_table[];\n' % HERE + files.listing; rows = files.new_part('ssf_' + HERE, HERE + '.ssf', HERE); contents = []       # as for those of whom Deception has nothing: Johnny Cage to begin with
    for v, n, at, size in files.parts('mkda_cage')[1:]:
        if n in ('sh_mkda_cage.sec', 'cage_anims.sec'): name = f.sh if n[:2] == 'sh' else f.anims; v = files.new_part(name.replace('.', '_'), name, HERE)
        elif n == 'mkda_cage.mko': v = files.new_part('cmo_' + HERE, HERE + '.mko', HERE)
        elif n.startswith(('da_', 'style_')) or n.endswith('_anims.sec') and n != 'pz_jax_anims.sec' or n in ('karate.mko', 'jeetkunedo.mko', 'nunchaku.mko'): continue
        contents.append((v, begun[at:at + size]))
    files.write(HERE, rows, contents); files.listing = files.listing.replace('native_disc_files[] = {', 'native_disc_files[] = {%s_file_table, ' % HERE)
    own = f.script(); parts = f.style(4, ROW, STYLE, ('mkda_jax', 'muaythai.mko'), ('mkda_jax', 'muaythai_anims.sec'), 0)
    def art(x):                                                         # blood and what else fighters share stays; the smoke, the glow of his eyes and the crack in the ground are his
        s = Section(x); s.items = [i for i in s.items if i[0] not in (3, 4) and not i[1].startswith(b'DA_')]
        s.items += [[kind, b'DA_%d' % n, d.picture(p)] for n, (kind, p) in enumerate(f.members(1)) if kind in (2, 3)]
        fights = members(two('gameart.ssf')[0][1])[1]; s.items += [[2, n, d.picture(fights[i][1])] for n, i in ((b'DA_REVERSAL', 0x85), (b'DA_POWERUP', 0x86), (b'DA_SMOKE', 0x7B), (b'DA_SPARK', 0x7C))]
        return s.bytes()
    def poses(x):
        s = Section(x); there = f.clips(9)
        for i, item in enumerate(s.items[:33]): p = there[i] if i < len(there) else b''; item[0], item[1], item[2] = 5, item[1].split(b'__')[0] + b'__' + (d.clip_name(p, False).encode() or b'NULL'), p
        return s.bytes()
    files.change(HERE, {HERE + '.mko': lambda x: own, f.sh: art, f.anims: poses}, parts)
    print('Moloch:', len(f.reactions.lost), 'reactions not found', f.reactions.lost)

def main():
    if len(sys.argv) != 5: d.stop(__doc__)
    import os, discs
    files = Files(sys.argv[3], sys.argv[4])
    if 'da_tonfa' not in files.listing or HERE + '_file_table[' in files.listing.replace(HERE + '_file_table[]', ''): d.stop('the other fighters of Deadly Alliance are not there yet, or he is already')
    if os.path.exists(sys.argv[4] + '/gamecube'): d.from_gamecube()
    cube = d.Cube(sys.argv[1]); program = d.Program(cube.file('mk5gc_release.elf')); _, iso = discs.open_game(sys.argv[2]); names = discs.packed_files(iso)
    add(files, cube, lambda name: members(iso.read(*names[name]))[1], program)
    files.changed['sound/da_fighters.bank'] = d.sounds(iso.read(*iso.find('SNDSPS2/MSLASSET.MS2')), d.cues(program)); files.save()
if __name__ == '__main__': main()
