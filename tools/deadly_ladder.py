"""Deadly Alliance's arcade ladder and its fighters' endings, for tools/deadly_alliance.py: src/deadly_ladder.c shows the one and src/endings.c the other.
data/da_ladder.ssf has the globe with its sky, everybody's portrait and a small model of each stage; data/da_endings.ssf the pictures, data/da_endings.bin
what is said over them and when, and a bank of sounds for each fighter what is heard, so that only one of the long speeches is in memory."""
import struct
from deadly_training import functions
MINIS = 17                                          # small models of stages
# Its fighters by its numbers: the name, ours, and which bank has the speech: they are in the order of the alphabet there. Moloch (8) has no ending: his pictures are Scorpion's again, and nothing is said.
SPEECHES = 43
WHO = {0: ('scorpion', 50, 19), 1: ('jax', 33, 6), 2: ('shang', 40, 20), 3: ('kunglao', 36, 11), 4: ('limei', 54, 12), 5: ('kenshi', 53, 9), 6: ('cyrax', 46, 2), 7: ('hsuhao', 49, 5),
       9: ('sonya', 38, 21), 10: ('raiden', 52, 17), 11: ('frost', 41, 4), 12: ('quanchi', 35, 16), 13: ('mavado', 48, 13), 14: ('cage', 37, 7), 15: ('kitana', 42, 10), 16: ('reptile', 47, 18),
       17: ('nitara', 39, 15), 18: ('drahmin', 43, 3), 19: ('subzero', 51, 22), 20: ('boraicho', 55, 1), 21: ('kano', 45, 8), 22: ('blaze', 57, 0), 23: ('mokap', 58, 14)}
CHAMPION, SCRIPT = 24, 25                           # parts of endings.ssf
SLEEP, IMAGE, TEXT = 1, 2, 3                        # src/endings.h
SOUNDS = {'da_ladder': [(97, 4), (96, 3)], **{'da_ending_' + name: [(SPEECHES + bank, 0)] for name, _, bank in WHO.values()}}       # the globe begins to turn; the champion

def convert(tool, file, art):                       # -> the parts of both files, and what is said
    section, members, picture, chunks, stop = tool.section, tool.members, tool.picture, tool.chunks, tool.stop
    shared = members(file('gameart.ssf')[0][1])[1]; flat = [x for kind, x in shared if kind == 3]
    count, first, _ = struct.unpack('<3I', shared[2][1])            # the flip book of portraits
    model = lambda i, textures: (4, 'SKY' if i == 8 else 'GLOBE', struct.pack('<2I', *textures) + chunks(shared[i][1][8:]))
    assert struct.unpack_from('<4I', shared[8][1])[:2] == (42, 42) and struct.unpack_from('<2I', shared[9][1]) == (43, 44)
    out = [model(9, (1, 2)), model(8, (0, 0)), (1, 'PORTRAITS', struct.pack('<3I', count, 3, 0)), (2, 'EMBLEM', picture(shared[0x14][1]))]
    out += [(3, 'TEXTURE_%d' % i, picture(x)) for i, x in enumerate(flat[42:45] + flat[first:first + count])]
    minis = file('ladder_minis.ssf')
    if len(minis) != MINIS or count != 24: stop('the ladder is not as expected')
    ladder = [(1, section(0x700, out, 256))] + [(1, art(0x701 + i, members(x)[1])) for i, (_, x) in enumerate(minis)]

    parts = file('endings.ssf'); thumbs = members(file('galleryart.ssf')[2][1])[1]; endings = []
    if len(thumbs) != 24: stop('the small pictures of the endings are not as expected')
    said, text = functions(parts[SCRIPT][1]); rows = steps = strings = b''
    for who in WHO:
        endings.append((1, art(0x800 + who, members(parts[who][1])[1]))); first, n = len(steps) // 12, 0
        for number, a in said[who][2]:              # there are only three things they do
            if number == 0: step = SLEEP, a[0], 0
            elif len(a) == 1: step = IMAGE, a[0], 0
            else: step = TEXT, len(strings), a[1]; strings += text(a[0]).encode('latin1') + b'\0'
            steps += struct.pack('<3I', *step); n += 1
        rows += struct.pack('<4I', who, WHO[who][1], first, n)
    endings.append((1, art(0x800 + CHAMPION, members(parts[CHAMPION][1])[1])))
    endings.append((1, section(0x819, [(2, 'THUMB_%d' % WHO[who][1], picture(thumbs[who][1])) for who in WHO], 256)))
    return ladder, endings, struct.pack('<4s3I', b'DAEN', 1, len(WHO), len(steps) // 12) + rows + steps + strings
