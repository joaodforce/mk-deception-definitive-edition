"""deadly_kata.py <Deadly Alliance's PS2 disc> <geninclude> <data>
Adds to Cyrax's file the kata with two broadswords that Deadly Alliance shows, for the end of his second fatality (src/saber.h). A file that has it stays as it is."""
import os, struct, sys
from deadly_alliance import Iso, members, animation, stop
from mko import Files, Section
def section(iso):
    pak, _ = iso.find('MKDA.PAK'); count, at, text = struct.unpack_from('<3I', iso.read(pak, 20), 8); index = iso.read(pak + at, 12 * count + text)
    for i in range(count):
        n, start, size = struct.unpack_from('<3I', index, 12 * i); n += 12 * count
        if index[n:index.index(b'\0', n)].decode().split('\\')[-1].lower() == 'doublebroadsword_kata.ssf': return members(members(iso.read(pak + start, size))[1][1][1])[1][0][1]
    stop('the kata is not on this disc')
def add(files, iso):
    if any(n == NAME for _, n, *_ in files.parts('mkda_cyrax')): return False
    s = Section(files.part('mkda_cyrax', 'da_pulse_blade_anims.sec')); first = next(i for i in s.items if i[2]); s.items = [[first[0], first[1], animation(section(iso))]]
    files.change('mkda_cyrax', {}, [(files.new_part('sec_da_kata_anims', NAME, 'mkda_cyrax'), s.bytes())]); return True
NAME = 'da_kata_anims.sec'
if __name__ == '__main__':
    if len(sys.argv) != 4: sys.exit(__doc__)
    files = Files(*sys.argv[2:])
    if add(files, Iso(sys.argv[1])): files.save()
