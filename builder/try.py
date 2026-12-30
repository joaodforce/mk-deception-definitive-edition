#!/usr/bin/env python3
"""Tries a packed builder without any disc, with the builder's own Python: try.py KIT [THE WINDOW'S PROGRAM]
Its tools have to start, its compiler has to make programs, and its window has to draw. GitHub runs this on a Mac and on Windows."""
import glob, json, os, subprocess, sys, tempfile, zipfile
sys.dont_write_bytecode = True; KIT = os.path.abspath(sys.argv[1]); sys.path.insert(0, KIT); sys.argv[1:] = [os.path.abspath(x) for x in sys.argv[1:]]; import build
bad = 0
def tell(what, ok, said=''):
    global bad; bad += not ok; print('good' if ok else 'BAD ', what, '' if ok else '\n' + str(said)[-3000:], flush=True)
def go(what, *c, want=(0,), **k):
    try: r = build.quiet(*c, **k); tell(what, r.returncode in want, f'{r.returncode}\n{r.stdout}\n{r.stderr}'); return r
    except OSError as e: tell(what, False, e)

with tempfile.TemporaryDirectory(prefix='a folder ') as t:
    at = lambda *p: os.path.join(t, *p)
    print(sys.version); os.makedirs(at('empty')); os.environ['MKD_KIT'] = KIT
    r = go('it says what a folder without a game is', build.PYTHON, KIT + '/build.py', '--look', at('empty'), want=(1,)); tell('  in words', r and '@! ' in r.stdout, r)
    with zipfile.ZipFile(at('Deception GameCube.zip'), 'w') as z: z.writestr('Deception.ciso', b'x')
    r = go('it looks into an archive', build.PYTHON, KIT + '/build.py', '--look', at('Deception GameCube.zip')); tell('  and knows the game', r and '@? gamecube' in r.stdout, r)
    go('the GameCube reader starts', build.tool('dtk'), '--version'); go('the converter starts', build.tool('converter'), want=(2,)); go('the icon maker starts', build.tool('icon'), want=range(1, 256))
    if build.WINDOWS: go('the archive reader starts', build.tool('7zr'), 'i')
    code = '#include <stdio.h>\n#include <string.h>\n#include <math.h>\nint main(void) { char b[40]; snprintf(b, sizeof b, "%.0f %s", sqrt(1764.0), "yes"); puts(b); return strcmp(b, "42 yes"); }\n'
    with open(at('a.c'), 'w') as f: f.write(code)
    with open(at('b.cpp'), 'w') as f: f.write('extern "C" int four() { return 4; }\n')
    for target in sorted(os.listdir(KIT + '/targets')):
        here = f'{KIT}/targets/{target}'; triple, plat, low = build.TARGETS[target]; android = target == 'android'
        base = [] if target == 'windows' else ['-target', triple, '-nostdlibinc', '-isystem', KIT + ('/include-android' if android and build.WINDOWS else '/include'), *['-fPIC'] * android]
        go(f'{target}: C', build.tool('clang'), *base, '-O1', '-c', 'a.c', '-o', 'a.o', cwd=t); go(f'{target}: C++', build.tool('clang'), '--driver-mode=g++', *base, '-fno-exceptions', '-c', 'b.cpp', '-o', 'b.o', cwd=t)
        if target == 'windows':
            with open(at('i.rc'), 'w') as f: f.write('1 RCDATA { "x" }\n')
            go('windows: the icon', build.tool('llvm-windres'), 'i.rc', 'i.o', cwd=t); sdl = here + '/SDL3'
            go('windows: link', build.tool('clang'), 'a.o', 'b.o', 'i.o', '-o', 'a.exe', *[sdl.join(x.split('SDL3-HERE')) for x in json.load(open(here + '/libs.json')) if x != '-mwindows'], cwd=t)
        elif android:
            go('android: link', build.tool('ld.lld'), *json.load(open(here + '/link.json')), '-o', 'a.so', 'a.o', 'b.o', here + '/gamecube/start.o', *glob.glob(here + '/system/*.so'), here + '/system/builtins.a', cwd=t)
            sys.path.insert(0, KIT + '/source/tools'); import apk; key = apk.key_in(at('key.json')); apk.pack(here + '/base.apk', at('a.apk'), [(at('a.so'), 'lib/arm64-v8a/libmkd.so', 16384)]); apk.sign(at('a.apk'), key); tell('android: an app with a signature', b'APK Sig Block 42' in open(at('a.apk'), 'rb').read())
        else: go(f'{target}: link', build.tool('ld64.lld'), '-arch', 'arm64', '-platform_version', plat, low, open(here + '/sdk.txt').read(), '-adhoc_codesign', '-o', 'a.exe', 'a.o', 'b.o', *glob.glob(here + '/system/*.tbd'), cwd=t)
        go(f'{target}: names and code', build.tool('llvm-objdump'), '-dr', 'a.o', cwd=t)
        if target in ('mac', 'windows'): go(f'{target}: the program runs', at('a.exe'))
    if len(sys.argv) > 2: go('the window draws', sys.argv[2], '--shot', at('w.png'), '--work', at('work')); tell('  a picture', os.path.exists(at('w.png')) and os.path.getsize(at('w.png')) > 20000)
print('all good' if not bad else f'{bad} bad'); sys.exit(bad > 0)
