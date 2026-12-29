"""Puts the program, SDL and the files of data/ into the app that aapt2 has begun: pack.py begun.apk finished.apk [--without-data].
Nothing is packed, so the game reads the files where they lie, and everything begins where Android wants it."""
import os, sys, zipfile
here = os.path.dirname(os.path.abspath(__file__)); data = os.path.join(os.path.dirname(here), 'data')
begun, finished = sys.argv[1:3]
zipfile.ZIP64_LIMIT = (1 << 32) - 2     # as far as the format goes and Android reads it; Python would stop at half of that

def put(z, name, read, size, edge):
    info = zipfile.ZipInfo(name, (1981, 1, 1, 1, 1, 2)); info.external_attr = 0o644 << 16; info.file_size = size
    head = z.fp.tell() + 30 + len(name.encode())
    gap = -head % edge
    if 0 < gap < 4: gap += edge         # an extra field has a head of its own
    if gap: info.extra = b'\x35\xd9' + (gap - 4).to_bytes(2, 'little') + bytes(gap - 4)
    with z.open(info, 'w') as to:
        while part := read(1 << 22): to.write(part)

def files():
    for folder, below, names in os.walk(data):
        below.sort()
        for n in sorted(names):
            if not n.startswith('.'): p = os.path.join(folder, n); yield p, 'assets/data/' + os.path.relpath(p, data).replace(os.sep, '/')

with zipfile.ZipFile(begun) as old, zipfile.ZipFile(finished, 'w', zipfile.ZIP_STORED, allowZip64=False) as z:
    for i in old.infolist():
        with old.open(i) as f: put(z, i.filename, f.read, i.file_size, 4)
    more = [(os.path.join(here, 'out', 'classes.dex'), 'classes.dex', 4)]
    libraries = os.path.join(here, 'out', 'lib', 'arm64-v8a')
    more += [(os.path.join(libraries, n), 'lib/arm64-v8a/' + n, 16384) for n in sorted(os.listdir(libraries))]
    if '--without-data' not in sys.argv: more += [(p, n, 4) for p, n in files()]
    for path, name, edge in more:
        with open(path, 'rb') as f: put(z, name, f.read, os.path.getsize(path), edge)
