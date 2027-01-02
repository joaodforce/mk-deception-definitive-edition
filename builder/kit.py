#!/usr/bin/env python3
"""Puts together what the builder brings to a player's computer, in builder/out/kit. Only we run this, on a Mac with Xcode or on GitHub.

    builder/kit.py --llvm FOLDER --lld FILE --sdl SDL3.xcframework [--python FOLDER] [--targets mac,ios,appletv]
    builder/kit.py --targets windows --llvm FOLDER --mingw FOLDER --sdl FOLDER --sevenzip FILE [--python FOLDER]

The second makes the kit for Windows, in builder/out/kit-windows, also on a Mac: --mingw is llvm-mingw for Windows and --sdl is x86_64-w64-mingw32 from SDL's files for MinGW.

The kit holds our own files for the machine, already compiled, a compiler and a linker for the rest, and our source. It holds nothing
from a disc and none of the decompiled game: the player's computer fetches that itself and compiles it (builder/build.py)."""
import argparse, glob, json, os, re, shutil, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(ROOT)
OUT = 'builder/out/kit'
# name: SDK, name for the linker, target, oldest system, extra flags, frameworks beside SDL, folder in SDL3.xcframework, project
APPLE = {
    'mac': ('macosx', 'macos', 'arm64-apple-macos14.0', '14.0', [], ['Foundation', 'CoreFoundation', 'GameController', 'CoreHaptics'], 'macos-arm64_x86_64', 'mac-app/project.yml'),
    'ios': ('iphoneos', 'ios', 'arm64-apple-ios15.0', '15.0', ['-DMKD_PHONE=1'], ['Foundation', 'CoreFoundation', 'GameController', 'CoreHaptics', 'CoreMotion', 'Metal', 'CoreGraphics', 'CoreText'], 'ios-arm64', 'ios/project.yml'),
    'appletv': ('appletvos', 'tvos', 'arm64-apple-tvos17.0', '17.0', [], ['Foundation', 'CoreFoundation', 'GameController', 'CoreHaptics', 'Security', 'TVServices', 'AVFoundation'], 'tvos-arm64', 'apple-tv/project.yml')}
OWN_C = '__cxa_atexit memset_pattern4 memset_pattern8 memset_pattern16 bzero __bzero __stack_chk_fail __stack_chk_guard __memcpy_chk __memset_chk __strcpy_chk __sprintf_chk __snprintf_chk __vsnprintf_chk __strcat_chk __strncpy_chk __error dyld_stub_binder sincosf __sincosf_stret __sincos_stret __sincosf __sincos __exp10 __exp10f'

def run(*c, **k): return subprocess.run([str(x) for x in c], check=True, **k)
def text(*c, **k): return run(*c, capture_output=True, text=True, **k).stdout
def nm(objects, tool):
    have, want = set(), set()
    for l in text(tool, '-g', *objects).splitlines():
        p = l.split()
        if len(p) == 2 and p[0] == 'U': want.add(p[1])
        elif len(p) == 3: have.add(p[2])
    return have, want - have

def from_build(what, target): return subprocess.run(['./build.sh'], env=dict(os.environ, LIST=what, TARGET=target, TVSDL='.', IOSSDL='.', NDK='.', DROIDSDL='.', WINSDL='SDL3-HERE', MKD_ICLOUD=''), capture_output=True, text=True, check=True).stdout
def commands(target, disc):
    """What build.sh would run for the files that need the game."""
    said = from_build(disc, target); out = []
    for l in said.splitlines():
        c = l.rstrip('\0').split('\0')
        while c and not c[0].endswith(('clang', 'clang++')): c.pop(0)
        if not c: continue
        cpp = c[0].endswith('++'); c = [a for a in c[1:] if a != '-g']
        c = [a for a in c if not a.startswith('--target=')]
        if '-target' in c: i = c.index('-target'); del c[i:i + 2]
        out.append({'c++': cpp, 'flags': c[:-2], 'file': c[-2], 'to': c[-1]})
    if len(out) < 200: sys.exit(f'only {len(out)} files to compile for {target}')
    return out

def own_objects(target, disc, to, sdl, cc=None, extra=()):
    """Our files that see the machine and not the game, as build.sh compiles them."""
    if not cc: sdk, _, triple, _, extra, _, _, _ = APPLE[target]; cc = ['xcrun', '-sdk', sdk, 'clang', '-target', triple]
    os.makedirs(to); cc = [*cc, '-c', '-O2', '-fstack-protector-strong', '-ffile-prefix-map=' + ROOT + '=.']
    hosts = re.search(r'(?m)^HOST=\((.*?)\)', open('build.sh').read())[1].split() + ['src/snapshot.c'] + (['src/touch.c', 'src/touchart.c'] if target in ('ios', 'android') else []) + (['src/android_host.c', 'src/tilt_android.c'] if target == 'android' else [])
    jobs = [[*cc, 'third_party/monocypher/monocypher.c', '-o', to + '/monocypher.o']]
    for f in glob.glob('third_party/miniupnpc/src/*.c'): jobs.append([*cc, '-w', '-DMINIUPNP_STATICLIB', '-DMINIUPNPC_GET_SRC_ADDR', '-Ithird_party/miniupnpc/include', '-Ithird_party/miniupnpc/src', f, '-o', f'{to}/upnp_{os.path.basename(f)[:-2]}.o'])
    own_tell = lambda f: ['-DNO_OLDNAMES'] if target == 'windows' and re.search(r'(?m)^static \w+ tell\(', open(f).read()) else []       # Windows has a function by that name: such a file goes without its old names
    for f in hosts: jobs.append([*cc, '-ffp-contract=off', '-Wall', *own_tell(f), *sdl, *extra, '-Isrc', '-Ithird_party', '-Ithird_party/miniupnpc/include', '-DMINIUPNP_STATICLIB', f'-DMKD_{disc.upper()}=1', f, '-o', f'{to}/src_{os.path.basename(f)[:-2]}.o'])
    for m in {'mac': ['haptics_apple'], 'ios': ['haptics_apple', 'tilt_apple', 'stay_apple'], 'appletv': ['haptics_apple', 'topshelf']}.get(target, []): jobs.append([*cc, '-fobjc-arc', *sdl, '-Isrc', f'src/{m}.m', '-o', f'{to}/src_{m}.o'])
    from concurrent.futures import ThreadPoolExecutor
    with ThreadPoolExecutor(os.cpu_count()) as pool: done = list(pool.map(lambda j: subprocess.run([str(x) for x in j], capture_output=True, text=True, errors='replace'), jobs))
    lost = [r for r in done if r.returncode]
    for r in lost: print(r.args[r.args.index('-o') - 1] + '\n' + r.stderr[:4000])
    if lost: sys.exit(f'{len(lost)} of our files could not be compiled for {target}')

def libraries(target, to, want):
    """Lists of the system's functions the game may use, by library: the linker needs no more of the system than their names."""
    sdk, plat, _, _, _, frameworks, _, _ = APPLE[target]; S = text('xcrun', '-sdk', sdk, '--show-sdk-path').strip(); os.makedirs(to); libs = {}
    c = set(OWN_C.split())
    for f in glob.glob('builder/include/**/*.h', recursive=True): c |= set(re.findall(r'\b([a-z_]\w*)\s*\(', open(f).read())) | set(re.findall(r'__std\w+p', open(f).read()))
    want = want | {'_' + n for n in c} | {'dyld_stub_binder', '_objc_msgSend'}
    for f in [f'{S}/usr/lib/{n}.tbd' for n in ('libSystem', 'libobjc', 'libcompression')] + [f'{S}/System/Library/Frameworks/{x}.framework/{x}.tbd' for x in frameworks]:
        for doc in open(f).read().split('--- !tapi-tbd')[1:]:
            n = re.search(r"install-name:\s*'?([^'\n]+)'?", doc)[1]; n = '/usr/lib/libSystem.B.dylib' if n.startswith('/usr/lib/system/') else n
            for k, m in re.findall(r'(objc-classes|weak-symbols|symbols):\s*\[([^\]]*)\]', doc):
                libs.setdefault(n, set()).update(p + s for s in re.findall(r"[^\s,']+", m) for p in (('_OBJC_CLASS_$_', '_OBJC_METACLASS_$_') if k == 'objc-classes' else ('',)))
    names = set()
    for n, has in libs.items():
        mine = sorted((want & has) - names); names |= set(mine)
        if not mine: continue
        q = lambda a: ', '.join("'%s'" % x for x in a); cls = sorted({m.split('CLASS_$_')[1] for m in mine if m.startswith(('_OBJC_CLASS_$_', '_OBJC_METACLASS_$_'))})
        with open(f'{to}/{os.path.basename(n)}.tbd', 'w') as f:
            f.write(f"--- !tapi-tbd\ntbd-version: 4\ntargets: [ arm64-{plat} ]\ninstall-name: '{n}'\nexports:\n  - targets: [ arm64-{plat} ]\n    symbols: [ {q(m for m in mine if not m.startswith(('_OBJC_CLASS', '_OBJC_METACLASS')))} ]\n" + (f'    objc-classes: [ {q(cls)} ]\n' if cls else '') + '...\n')
    with open(to + '/known.txt', 'w') as f: f.write('\n'.join(sorted(names)))

def with_libraries(file, bin):
    """A program and the libraries from Homebrew or LLVM's own folder that it needs, all next to each other."""
    todo = [(file, os.path.join(bin, os.path.basename(file)))]; done = {}
    while todo:
        a, b = todo.pop(); real = os.path.realpath(a)
        if b in done: continue
        shutil.copyfile(real, b); os.chmod(b, 0o755); done[b] = 1; places = [os.path.dirname(real), os.path.join(os.path.dirname(os.path.dirname(real)), 'lib')]
        for l in text('otool', '-L', real).splitlines()[1:]:
            n = l.split(' (')[0].strip()
            if n.startswith(('/usr/lib', '/System')): continue
            found = n if n.startswith('/') else next((os.path.join(p, os.path.basename(n)) for p in places if os.path.exists(os.path.join(p, os.path.basename(n)))), None)
            if not found or os.path.basename(n) == os.path.basename(b): continue
            todo.append((found, os.path.join(bin, os.path.basename(n)))); run('install_name_tool', '-change', n, '@loader_path/' + os.path.basename(n), b, stderr=subprocess.DEVNULL)
        run('codesign', '-f', '-s', '-', b, stderr=subprocess.DEVNULL)

def apple_tv(here):
    """What only Xcode can make: the icon, our own plain one as the disc's is not ours to give away, and the program for the shortcuts on the home screen."""
    run('xcrun', 'actool', 'builder/apple-tv/Assets.xcassets', '--compile', here, '--platform', 'appletvos', '--minimum-deployment-target', '17.0', '--app-icon', 'Icon', '--target-device', 'tv', '--output-partial-info-plist', here + '/icon.plist', stdout=subprocess.DEVNULL)
    run('xcrun', '-sdk', 'appletvos', 'clang', '-target', 'arm64-apple-tvos17.0', '-O2', '-fobjc-arc', '-fapplication-extension', 'apple-tv/shelf/ContentProvider.m', '-framework', 'Foundation', '-framework', 'TVServices', '-framework', 'Security', '-e', '_NSExtensionMain', '-o', here + '/TopShelf')
    run('xcrun', 'swiftc', '-O', '-target', 'arm64-apple-macos14.0', '-file-prefix-map', ROOT + '=.', 'apple-tv/shelf/pictures.swift', '-o', OUT + '/bin/shelf-pictures')

def android(out, a):
    """Our part of the Android app, with Google's tools: they stay here, and nothing of them goes into the kit but the names of the system's functions
    and LLVM's small library for what the chip cannot do itself. The app is begun here; the player's computer adds the game and the files, and signs it."""
    print('== our files for android'); here = out + '/targets/android'; os.makedirs(here + '/system'); os.makedirs(here + '/lib')
    ndk, = glob.glob(os.path.abspath(a.ndk) + '/toolchains/llvm/prebuilt/*'); cc = [ndk + '/bin/clang', '--target=aarch64-linux-android29']; nm_ = ndk + '/bin/llvm-nm'
    with tempfile.TemporaryDirectory() as t:
        pictures, icon = t + '/icon/drawable-xxxhdpi', t + '/icon/mipmap-anydpi'; os.makedirs(pictures); os.makedirs(icon); sys.path.insert(0, ROOT + '/tools'); import icon as icons
        for k, w, h in icons.ANDROID: run('sips', '-z', w, h, 'builder/icon.png', '--out', f'{pictures}/{k}.png', stdout=subprocess.DEVNULL)       # the player's own disc has the real one
        with open(icon + '/icon.xml', 'w') as f: f.write(icons.ANDROID_XML)
        run('android/build.sh', 'kit', t + '/out', t + '/icon', env=dict(os.environ, MKD_APP_ID='local.mkdeception', MKD_NDK=os.path.abspath(a.ndk), MKD_TEST=''))
        for n in 'base.apk', 'classes.dex': shutil.copy(f'{t}/out/{n}', here)
        for n in 'libmain.so', 'libSDL3.so': shutil.copy(f'{t}/out/lib/arm64-v8a/{n}', here + '/lib')
        shutil.copy('android/game.ld', here); flags = re.search(r'PIC=\(-fPIC\); WINFLAGS=\((.*?)\)', open('build.sh').read())[1].split(); want = set()
        for disc in 'ps2', 'gamecube':
            own_objects('android', disc, f'{here}/{disc}', ['-Iandroid/SDL3/include'], cc, [*flags, '-DMKD_PHONE=1']); run(*cc, '-c', '-O2', '-fPIC', 'builder/android_start.c', '-o', f'{here}/{disc}/start.o')
            for o in glob.glob(f'{here}/{disc}/*.o'): run(ndk + '/bin/llvm-strip', '-g', o)
            want |= nm(glob.glob(f'{here}/{disc}/*.o'), nm_)[1]
            with open(f'{here}/{disc}.json', 'w') as f: json.dump(commands('android', disc), f)
        builtins, = glob.glob(ndk + '/lib/clang/*/lib/linux/libclang_rt.builtins-aarch64-android.a'); shutil.copy(builtins, here + '/system/builtins.a')
        for f in glob.glob('builder/include/**/*.h', recursive=True): s = open(f).read(); want |= set(re.findall(r'\b([a-z_]\w*)\s*\(', s)) | {'stdin', 'stdout', 'stderr'}
        want |= set('__stack_chk_fail __errno __assert2 memcpy memmove memset memcmp __cxa_atexit __cxa_finalize sincosf sincos exp10 exp10f'.split()); names = {'atexit', '__dso_handle'}
        for n in 'c', 'm', 'dl', 'log', 'android':
            has = {l.split()[2].split('@')[0] for l in text(nm_, '-D', '--defined-only', f'{ndk}/sysroot/usr/lib/aarch64-linux-android/29/lib{n}.so').splitlines() if len(l.split()) == 3}; mine = sorted((want & has) - names); names |= set(mine)
            with open(t + '/a.s', 'w') as f: f.write('.text\n' + ''.join(f'.globl {x}\n.type {x},%function\n{x}:\n' for x in mine) + 'nop\n')
            run(*cc, '-shared', '-nostdlib', '-s', f'-Wl,-soname,lib{n}.so', t + '/a.s', '-o', f'{here}/system/lib{n}.so')
        names |= {l.split()[2] for l in text(nm_, '-g', '--defined-only', builtins).splitlines() if len(l.split()) == 3}
        with open(here + '/system/known.txt', 'w') as f: f.write('\n'.join(sorted(names)))
    with open(here + '/link.json', 'w') as f: json.dump('-EL --fix-cortex-a53-843419 -z now -z relro -z defs -z max-page-size=16384 --hash-style=gnu --eh-frame-hdr --build-id -m aarch64linux -shared -s'.split(), f)

def our_source(out):
    print('== our source')
    for f in text('git', 'ls-files', '-co', '--exclude-standard', 'src', 'tools', 'languages', 'patches', 'compat', 'setup.py', 'stubs.py', 'LICENSE', 'NOTICE.md').splitlines():
        if os.path.exists(f): os.makedirs(os.path.dirname(f'{out}/source/{f}') or '.', exist_ok=True); shutil.copy(f, f'{out}/source/{f}')
    shutil.copy('builder/build.py', out)

def windows(a):
    """Windows' own names may be passed on, as MinGW has them, so that kit holds a whole compiler and links like build.sh."""
    out = OUT + '-windows'; M = a.mingw.rstrip('/'); T = 'x86_64-w64-mingw32'; here = out + '/targets/windows'; shutil.rmtree(out, ignore_errors=True); os.makedirs(out + '/bin'); os.makedirs(here + '/SDL3')
    print('== the compiler')
    for n in 'clang.exe', 'ld.lld.exe', 'llvm-objdump.exe', 'llvm-windres.exe': shutil.copy(f'{M}/bin/{n}', out + '/bin')
    with open(out + '/bin/x86_64-w64-windows-gnu.cfg', 'w') as f: f.write('-rtlib=compiler-rt\n-unwindlib=none\n-fuse-ld=lld\n')       # llvm-mingw's own names further files and settings for C++ that we don't need
    for f in glob.glob(M + '/bin/clang-[0-9]*.exe'): shutil.copy(f, out + '/bin')
    for f in glob.glob(M + '/bin/*.dll'):
        if re.match('lib(LLVM|clang-cpp|c\\+\\+|unwind|winpthread|xml2|z)', os.path.basename(f)): shutil.copy(f, out + '/bin')
    version, = glob.glob(M + '/lib/clang/*'); to = f'{out}/lib/clang/{os.path.basename(version)}'; os.makedirs(to + '/lib/windows'); shutil.copytree(version + '/include', to + '/include')
    builtins = version + '/lib/windows/libclang_rt.builtins-x86_64.a'; shutil.copy(builtins, to + '/lib/windows')
    heads, = [d for d in ('include', T + '/include') if os.path.exists(f'{M}/{d}/windows.h')][:1]       # one for all kinds of Windows, or one for each
    shutil.copytree(f'{M}/{heads}', f'{out}/{heads}', ignore=shutil.ignore_patterns('c++')); shutil.copytree(f'{M}/{T}/lib', f'{out}/{T}/lib', ignore=shutil.ignore_patterns('*c++*', '*asan*'))
    # the Mac's LLVM makes ours, with the same system files
    cc = [os.path.realpath(a.llvm) + '/bin/clang', '--no-default-config', '--target=x86_64-w64-windows-gnu', '--sysroot=' + os.path.abspath(f'{M}/{T}'), '-isystem', os.path.abspath(f'{M}/{heads}')]; flags = re.search(r'WINFLAGS=\((-mno-ms.*?)\)', open('build.sh').read())[1].split()
    link = ['-fuse-ld=lld', '--ld-path=' + a.lld, '-nostartfiles', '-nodefaultlibs', f'{M}/{T}/lib/crt2.o', '-Wl,--start-group', *(['-l' + n for n in ('mingw32', 'moldname', 'mingwex', 'msvcrt', 'kernel32', 'user32', 'shell32', 'advapi32')]), os.path.abspath(builtins), '-Wl,--end-group', '-s']
    print('== small tools')
    run(*cc, '-O2', '-Wno-four-char-constants', 'tools/gamecube.c', '-o', out + '/bin/converter.exe', *link); run(*cc, '-O2', '-D_USE_MATH_DEFINES', 'tools/icon.c', 'src/movie_file.c', '-o', out + '/bin/icon.exe', *link)
    for f, n in (a.dtk, 'dtk.exe'), (a.mkdnet, 'mkdnet.exe'), (a.sevenzip, '7zr.exe'):
        if f: shutil.copy(f, f'{out}/bin/{n}')
    if a.python: shutil.copytree(a.python, out + '/python', ignore=shutil.ignore_patterns('__pycache__'))
    our_source(out); print('== our files for windows')
    for disc in 'ps2', 'gamecube':
        own_objects('windows', disc, f'{here}/{disc}', ['-I' + os.path.abspath(a.sdl + '/include')], cc, flags)
        with open(f'{here}/{disc}.json', 'w') as f: json.dump(commands('windows', disc), f)
    with open(here + '/libs.json', 'w') as f: json.dump(['-LSDL3-HERE' if x.startswith('-LSDL3-HERE') else x for x in from_build('libs', 'windows').split()], f)
    shutil.copy(a.sdl + '/bin/SDL3.dll', here + '/SDL3'); shutil.copy(a.sdl + '/lib/libSDL3.dll.a', here + '/SDL3')
    if a.ndk: shutil.copytree('builder/include', out + '/include-android'); android(out, a)
    print(text('du', '-sh', out).strip())

def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for n in 'llvm', 'lld', 'sdl', 'python', 'dtk', 'mkdnet', 'mingw', 'sevenzip', 'ndk': p.add_argument('--' + n)
    p.add_argument('--targets', default='mac'); a = p.parse_args(); targets = a.targets.split(',')
    if not os.path.exists('game/src'):       # on GitHub: only to know which of its files are compiled and how, none of it goes into the kit
        sys.path[:0] = [ROOT, ROOT + '/tools']; import setup, sources; sources.fetch(ROOT, setup.SOURCES, print)
    if targets == ['windows']: windows(a); return
    shutil.rmtree(OUT, ignore_errors=True); bin = OUT + '/bin'; os.makedirs(bin)
    print('== the compiler'); L = os.path.realpath(a.llvm) + '/'
    for f in L + 'bin/clang', L + 'bin/llvm-nm', L + 'bin/llvm-objdump', a.lld:
        with_libraries(f, bin); name = {a.lld: 'ld64.lld'}.get(f, os.path.basename(f))
        if name != os.path.basename(f): os.rename(os.path.join(bin, os.path.basename(f)), os.path.join(bin, name))
    version, = glob.glob(L + 'lib/clang/*/include'); to = os.path.join(OUT, 'lib', *version.split('/')[-3:]); os.makedirs(to)
    for f in 'stddef.h stdarg.h stdint.h stdbool.h float.h limits.h __stddef_*.h __float_*.h __stdarg_*.h arm_neon.h arm_vector_types.h arm_bf16.h'.split():
        for g in glob.glob(f'{version}/{f}'): shutil.copy(g, to)
    shutil.copytree('builder/include', OUT + '/include')
    print('== small tools')
    run('xcrun', 'clang', '-target', 'arm64-apple-macos14.0', '-O2', '-Wno-four-char-constants', 'tools/gamecube.c', '-o', bin + '/converter')
    run('xcrun', 'clang', '-target', 'arm64-apple-macos14.0', '-O2', 'tools/icon.c', 'src/movie_file.c', '-o', bin + '/icon')
    if a.dtk: shutil.copy(a.dtk, bin + '/dtk')
    if a.mkdnet: shutil.copy(a.mkdnet, bin + '/mkdnet')
    if a.python: shutil.copytree(a.python, OUT + '/python', symlinks=True, ignore=shutil.ignore_patterns('__pycache__'))
    our_source(OUT)
    from concurrent.futures import ThreadPoolExecutor
    with ThreadPoolExecutor(6) as pool: lists = {(t, d): pool.submit(commands, t, d) for t in targets for d in ('ps2', 'gamecube')}
    for t in targets:
        print('== our files for', t); sdk, _, _, _, _, _, slice, project = APPLE[t]; here = f'{OUT}/targets/{t}'; fw = here + '/SDL3.framework'; os.makedirs(here)
        shutil.copytree(f'{a.sdl}/{slice}/SDL3.framework', fw, symlinks=True)
        want = set()
        for disc in 'ps2', 'gamecube':
            own_objects(t, disc, f'{here}/{disc}', ['-F' + os.path.abspath(here)]); want |= nm(glob.glob(f'{here}/{disc}/*.o'), bin + '/llvm-nm')[1]
            json.dump(lists[t, disc].result(), open(f'{here}/{disc}.json', 'w'))
        libraries(t, here + '/system', want)
        for d in 'Headers', 'Versions/A/Headers', 'CMake':       # only compiling needed them
            d = f'{fw}/{d}'
            if os.path.islink(d): os.remove(d)
            elif os.path.exists(d): shutil.rmtree(d)
        with open(here + '/sdk.txt', 'w') as f: f.write(text('xcrun', '-sdk', sdk, '--show-sdk-version').strip())
        if t == 'appletv': apple_tv(here)
        info = json.loads(text('ruby', '-ryaml', '-rjson', '-e', 'puts JSON.generate(YAML.load_file(ARGV[0]))', project)); json.dump({n: x['info']['properties'] for n, x in info['targets'].items()}, open(here + '/info.json', 'w'))
    if a.ndk: android(OUT, a); shutil.copy(bin + '/ld64.lld', bin + '/ld.lld')      # one program that goes by its name
    print(text('du', '-sh', OUT).strip())

if __name__ == '__main__': main()
