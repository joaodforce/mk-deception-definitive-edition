#!/usr/bin/env python3
"""Takes the movement of two finishing moves, Johnny Cage's and Reptile's, from your own Mortal Kombat 4 disc (USA, PlayStation).
   mk4.py <disc image, .bin or .cue, or a folder with the disc's files>
Writes data/mk4.moves, in the shape of src/leg_beat_moves.h. Nothing else in the game needs that disc."""
import hashlib, os, struct, sys
from leg_beat import clips, convert
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
CLIPS = [('F0EE', 0x196), ('F0EE', 0x1BB), ('F0AA', 0x1B0), ('F0AA', 0x1AF)]        # CAGE_TEARS, CAGE_STANDS, REPTILE_BITES and BITTEN in src/older_fatal.h
KNOWN = {'F0EE.AP0': 'acc4390712307a463eb34c1eb05d36a67e478758', 'F0EE.AP1': '760d1aab60b502de722c8ba26dffe11dfa826dd0', 'F0AA.AP0': '7c0cbec15a762da143b0ddc9e463327831e5b773', 'F0AA.AP1': 'c6f9858e5d290e7cf09c422611bfbe8d905fa46d'}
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
    def read(self, name):
        at = dict(self.listing(self.root)).get('ANI'); at = at and dict(self.listing(at)).get(name)
        return at and self.sectors(*at)

class Folder:
    def __init__(self, path): self.path = path
    def read(self, name):
        p = os.path.join(self.path, 'ANI', name)
        return open(p, 'rb').read() if os.path.exists(p) else None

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
    print([len(r) for r in out], 'frames')
if __name__ == '__main__': main()
