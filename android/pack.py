"""Puts the program, SDL and the files of data/ into the app that aapt2 has begun: pack.py begun.apk finished.apk [--without-data]."""
import os, sys
here = os.path.dirname(os.path.abspath(__file__)); root = os.path.dirname(here); sys.path.insert(0, os.path.join(root, 'tools')); import apk
out = os.path.join(here, 'out'); libraries = os.path.join(out, 'lib', 'arm64-v8a')
more = [(os.path.join(out, 'classes.dex'), 'classes.dex', 4)] + [(os.path.join(libraries, n), 'lib/arm64-v8a/' + n, 16384) for n in sorted(os.listdir(libraries))]
if '--without-data' not in sys.argv: more += apk.files(os.path.join(root, 'data'), 'assets/data/')
apk.pack(sys.argv[1], sys.argv[2], more)
