"""The fatalities of the six fighters who are in Deadly Alliance too, and of the two who come from there, for tools/deadly_alliance.py: what each one's file has for it. What happens at which moment is in src/deadly_fatal.c."""
import struct
# file, how many animations its fatality has for the one who does it (from 33 on) and for the victim (from 38 on), models among the fighter's own: (which, name)
# and pictures of effects, some of them shared by all
FATALITIES = [('rayden', 1, 1, (), ((23, 'DA_ARC'), (20, 'DA_SPARK'), (24, 'DA_BURNT'), (14, 'DA_BURST'), ('gameart', 0x6F, 'DA_CHUNKS'), ('gameart', 0x7B, 'DA_SMOKE'))), ('scorpion', 1, 5, ((3, 'DA_SKULL'),), ()), ('subzero', 1, 2, ((6, 'DA_SPINE'),), ()), ('limei', 2, 2, (), (('gameart', 0x6F, 'DA_CHUNKS'), ('gameart', 0x70, 'DA_SKINS'))),
              ('blind', 5, 13, ((5, 'DA_EYE'), (6, 'DA_MIND')), ((18, 'DA_AURA'),)), ('drunkenfighter', 3, 1, (), (('gameart', 0x6F, 'DA_CHUNKS'), ('gameart', 0x70, 'DA_SKINS'), ('gameart', 0x7B, 'DA_SMOKE'))), ('shangtsung', 1, 1, ((2, 'DA_BEAM'),), ((21, 'DA_SOUL'), (22, 'DA_SOUL_TAIL'), ('gameart', 0x6F, 'DA_CHUNKS'), ('gameart', 0x70, 'DA_SKINS'))),
              ('jax', 1, 0, (), (('gameart', 0x70, 'DA_SKINS'),)),
              # of these every animation from 33 to 42, and their own pictures and models are with their moves
              *((name, 10, 0, (), (('gameart', 0x6F, 'DA_CHUNKS'), ('gameart', 0x70, 'DA_SKINS'))) for name in ('kunglao', 'cage', 'sonya', 'kitana', 'subzerette', 'vamp_f', 'quanchi', 'drahmin', 'kano', 'reptile', 'mavado', 'cyrax', 'khan'))]
NUMBERS = 0x7E00
# their sounds, as (bank, number) in MSLASSET.MS2 and in the order of src/deadly_fatal.c: Raiden's, Sub-Zero's, Scorpion's, Li Mei's, Kenshi's, Bo' Rai Cho's, Shang Tsung's, Jax's
SOUNDS = [(66, 55), (37, 14), (37, 0), *((37, i) for i in range(15, 20)), (37, 13), *((42, i) for i in range(30, 37)), (39, 0), (39, 30), (39, 31), *((39, i) for i in range(34, 38)),
          (32, 10), (32, 11), (32, 12), (66, 122), (66, 120), *((29, i) for i in (2, 3, 10, 11, 13, 15, 16, 17)), (66, 101), (23, 0), (23, 10),
          *((40, i) for i in (10, 11, 12, 13, 14, 15, 17)), (66, 80), (66, 81), (66, 82), (25, 10)]

def camera(b):                          # -> four words a time: the number of a function there, and what it is given
    count, code, names, _ = struct.unpack_from('<4I', b); w = struct.unpack('<%dI' % (len(b) // 4), b); at = 16 + 8 * count; first = len(w) - code // 4
    for i in range(count):
        name, start = struct.unpack_from('<2I', b, 16 + 8 * i); out = b''; k = first + start
        if not b[at + name:b.index(b'\0', at + name)].endswith(b'_fatality_cam'): continue
        while w[k] != 0x02000000: n = w[k] >> 16 & 255; out += struct.pack('<4I', w[k] & 0xFFFF, *(w[k + 1:k + 1 + n] + (0, 0, 0))[:3]); k += 1 + n
        return out

def convert(tool, load):                # -> three parts for each: animations, models with their pictures, the camera
    out = []; shared = tool.members(load('gameart.ssf')[0][1])[1]
    for n, (file, mine, his, models, effects) in enumerate(FATALITIES):
        parts = load(file + '.ssf'); clips = tool.members(parts[10][1])[1]; art = tool.members(parts[2][1])[1]
        chosen = [clips[33 + i][1] for i in range(mine)] + [clips[38 + i][1] for i in range(his)]
        if file == 'limei': chosen.append(tool.members(load('misc_anims_list.ssf')[2][1])[1][110][1])       # skids on his back: one that all shared
        assert all(chosen[:1]) and (mine == 10 or all(chosen)), file
        textures = [x for kind, x in art if kind == 3]; items = []; pictures = []
        for which, name in models:
            first, last = struct.unpack_from('<2i', art[which][1]); items.append((4, name, struct.pack('<2i', len(pictures), len(pictures) + last - first) + tool.chunks(art[which][1][8:])))
            pictures += textures[first:last + 1]
        out += [(3, tool.section(NUMBERS + 2 * n, [(5, 'DA_FATAL_%d' % i, x and tool.animation(x)) for i, x in enumerate(chosen)], 16)),
                (1, tool.section(NUMBERS + 2 * n + 1, items + [(3, 'TEXTURE_%d' % i, tool.picture(x)) for i, x in enumerate(pictures)] + [(3, e[-1], tool.picture((shared if len(e) == 3 else art)[e[-2]][1])) for e in effects], 256)), (1, camera(parts[3][1]))]
    return out
