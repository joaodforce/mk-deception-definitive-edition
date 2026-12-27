#!/usr/bin/env python3
"""Takes the movement and the sounds of two finishing moves, Johnny Cage's and Reptile's, from your own Mortal Kombat 4 disc (USA, PlayStation).
   mk4.py <disc image, .bin or .cue, or a folder with the disc's files>
Writes data/mk4.moves, in the shape of src/leg_beat_moves.h, and data/sound/mk4.bank. Nothing else in the game needs that disc."""
import hashlib, os, struct, sys
from leg_beat import clips, convert
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
CLIPS = [('F0EE', 0x196), ('F0EE', 0x1BB), ('F0AA', 0x1B0), ('F0AA', 0x1AF), ('F0EE', 0x19A), ('F0EE', 0x198)]        # CAGE_TEARS to TORN_OFF in src/older_fatal.h
KNOWN = {'F0EE.AP0': 'acc4390712307a463eb34c1eb05d36a67e478758', 'F0EE.AP1': '760d1aab60b502de722c8ba26dffe11dfa826dd0', 'F0AA.AP0': '7c0cbec15a762da143b0ddc9e463327831e5b773', 'F0AA.AP1': 'c6f9858e5d290e7cf09c422611bfbe8d905fa46d'}
# the file, where in it, how many a second and how loud: as that game plays them, in the order of GROWL and so on in src/older_fatal.h
SOUNDS = [('CH_REPT', 0x4C00, 6546, 0.9), ('CH_REPT', 0x18570, 6546, 1), ('FX', 0xF8D0, 6546, 1), ('FX', 0x7250, 6546, 1), ('FX', 0x15280, 8742, 1), ('FX', 0xBA00, 6546, 0.8), ('FX', 0x15D80, 7795, 1),
          ('FX', 0xA780, 6546, 1), ('FX', 0x7AB0, 5835, 0.9), ('FX', 0x7AB0, 6546, 0.9), ('FX', 0x1CF0, 3875, 1)] + [('FX', at, rate, 0.4) for at in (0xD3F0, 0xD9C0) for rate in (5835, 6546, 7353)]
def stop(text): sys.exit('Mortal Kombat 4: ' + text)

class Disc:                                         # ISO 9660 in sectors of 2352 bytes, or of 2048
    def __init__(self, path):
        self.f = open(path, 'rb'); head = self.f.read(16); self.raw = head[:12] == b'\0' + b'\xff' * 10 + b'\0'
        top = self.sectors(16, 2048)
        if top[1:6] != b'CD001': stop('this is not a PlayStation disc image')
        self.root = struct.unpack_from('<I', top, 158)[0], struct.unpack_from('<I', top, 166)[0]
    def sectors(self, at, size):
        out = b''
        for n in range(at, at + (size + 2047) // 2048): self.f.seek(n * 2352 + 24 if self.raw else n * 2048); out += self.f.read(2048)
        return out[:size]
    def listing(self, where):
        d, i = self.sectors(*where), 0
        while i < len(d):
            if d[i] == 0: i = (i // 2048 + 1) * 2048; continue
            yield d[i + 33:i + 33 + d[i + 32]].decode('latin1').split(';')[0].upper(), (struct.unpack_from('<I', d, i + 2)[0], struct.unpack_from('<I', d, i + 10)[0])
            i += d[i]
    def read(self, name, folder='ANI'):
        at = dict(self.listing(self.root)).get(folder); at = at and dict(self.listing(at)).get(name)
        return at and self.sectors(*at)

class Folder:
    def __init__(self, path): self.path = path
    def read(self, name, folder='ANI'):
        p = os.path.join(self.path, folder, name)
        return open(p, 'rb').read() if os.path.exists(p) else None

def bank(files):                                    # both consoles pack sounds alike, so they only need the port's own list (tools/sounds.py)
    waves, commands, data, at = [], [], b'', {}
    for name, start, rate, loud in SOUNDS:
        d, end = files[name], start
        while not d[end + 1] & 1: end += 16
        size = end + 16 - start
        if (name, start) not in at: at[name, start] = len(data); data += d[start:start + size]
        waves.append(struct.pack('<4I', rate, 1, at[name, start], size)); n = len(waves) - 1
        commands += [struct.pack('<8i2hi', n, 1, 0, 1, 0, 0, 0, 0, round(16383 * loud), 0, 4096), struct.pack('<8i2hi', -1, 7, 0, 0, 0, 0, size // 16 * 28 * 1000 // rate, 0, 0, 0, 0)]
    n = len(waves)
    return struct.pack('<4s4I', b'BANK', n, n, 2 * n, n) + b''.join(waves) + b''.join(struct.pack('<2I', 2 * i, 2) for i in range(n)) + b''.join(commands) + struct.pack('<%dH' % n, *range(1, n + 1)) + bytes(2 * n & 2) + data

def image(path):                                    # a .cue names its .bin
    if not path.lower().endswith('.cue'): return path
    for line in open(path, encoding='latin1'):
        if line.strip().upper().startswith('FILE'): return os.path.join(os.path.dirname(path), line.split('"')[1])
    stop('the .cue file names no image')

def main():
    if len(sys.argv) != 2: sys.exit(__doc__)
    disc = Folder(sys.argv[1]) if os.path.isdir(sys.argv[1]) else Disc(image(sys.argv[1])); files = {}
    for name, known in KNOWN.items():
        files[name] = disc.read(name)
        if files[name] is None or hashlib.sha1(files[name]).hexdigest() != known: stop('that is not the USA PlayStation disc (SLUS-00605)')
    noises = {name: disc.read(name + '.VB', 'SND') for name in ('CH_REPT', 'FX')}
    if None in noises.values(): stop('the sounds are missing')
    out = []
    for name, number in CLIPS:
        clip = clips(files[name + '.AP0'], files[name + '.AP1'])[number]; rows = []
        for i in range(0, len(clip), 72):           # where the leg has the direction of what he holds, here is his head
            place, turns, _, _ = convert(clip[i:i + 72], lambda P, R: P[2])
            rows.append(struct.pack('<%dh' % (len(place) + 3 * len(turns)), *[round(v * 4096) for v in place], *[round(v * 32767) for q in turns for v in q[:3]]))
        out.append(rows)
    os.makedirs(os.path.join(ROOT, 'data'), exist_ok=True)
    with open(os.path.join(ROOT, 'data', 'mk4.moves'), 'wb') as f:
        f.write(b'MK4M' + struct.pack('<2I', len(out), len(out[0][0]) // 2) + struct.pack('<%dI' % len(out), *map(len, out)) + b''.join(r for rows in out for r in rows))
    os.makedirs(os.path.join(ROOT, 'data', 'sound'), exist_ok=True)
    with open(os.path.join(ROOT, 'data', 'sound', 'mk4.bank'), 'wb') as f: f.write(bank(noises))
    print([len(r) for r in out], 'frames,', len(SOUNDS), 'sounds')
if __name__ == '__main__': main()
