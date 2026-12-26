"""deadly_ends.py <data>
Repairs files made from Deadly Alliance's disc before 2026-12-26: the end of each animation's last track was 16 bytes early, so the
game read another track there. What the tools make now is right, and running this on it, or twice, changes nothing."""
import glob, os, re, struct, sys
SIZE = {1: 8, 2: 28, 3: 20, 4: 8, 5: 4, 6: 4, 8: 4, 11: 20, 12: 28}
def main():
    total = 0
    for path in sorted(glob.glob(os.path.join(sys.argv[1], '**', '*.s[se][fc]'), recursive=True)):
        b = bytearray(open(path, 'rb').read()); done = right = unknown = 0
        for m in re.finditer(b'MKA\3', b):
            at = m.start(); frames, n = struct.unpack_from('<2I', b, at + 24)
            if not 0 < n < 200: continue
            kind, _, first = struct.unpack_from('<3I', b, at + 60 + 12 * (n - 1)); zero, none, end = struct.unpack_from('<3I', b, at + 60 + 12 * n)
            step = SIZE.get(kind & 0xFF)
            if (zero, none) != (0, 0) or not step: unknown += 1; continue
            o, last, stops = at + first, -1, set()                    # its pictures go up to the animation's length
            while o + 2 <= len(b):
                f, = struct.unpack_from('<H', b, o)
                if f <= last: break
                last = f; o += step; stops.add(o - at)
                if f >= frames: break
            if end == o - at: right += 1
            elif end == o - at - 16: struct.pack_into('<I', b, at + 60 + 12 * n + 8, o - at); done += 1
            elif step % 16 and step > 16 and end in stops: right += 1        # what comes after a short track can look like more of it
            elif step % 16 and step > 16 and end + 16 in stops: struct.pack_into('<I', b, at + 60 + 12 * n + 8, end + 16); done += 1
            else: unknown += 1
        if done: open(path, 'wb').write(b)
        if done or '-v' in sys.argv: print(os.path.basename(path), 'repaired', done, 'right', right, 'not known', unknown)
        total += done
    print(total, 'animations repaired')
if __name__ == '__main__': main()
