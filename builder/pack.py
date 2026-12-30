#!/usr/bin/env python3
"""Packs builder/out/kit and the window as one app that a player downloads: builder/pack.py --sdl SDL3.xcframework [--version 1.0]
For Windows a folder in a .zip, made on a Mac too: builder/pack.py --windows --llvm FOLDER --lld FILE --mingw FOLDER --sdl FOLDER, as in kit.py
Only we run this. The app has no developer's signature, so macOS asks before its first start."""
import argparse, glob, os, plistlib, shutil, struct, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(ROOT); OUT = 'builder/out'; NAME = 'MK Deception Builder'
sys.path.insert(0, ROOT + '/tools'); sys.dont_write_bytecode = True; import version
def run(*c, **k): subprocess.run([str(x) for x in c], check=True, **k)

def picture(n, to): run('sips', '-z', n, n, 'builder/icon.png', '--out', to, stdout=subprocess.DEVNULL)

def windows(a):
    top = f'{OUT}/windows/{NAME}'; shutil.rmtree(OUT + '/windows', ignore_errors=True); os.makedirs(top); M = a.mingw.rstrip('/'); T = f'{M}/x86_64-w64-mingw32'; B, = glob.glob(M + '/lib/clang/*/lib/windows/libclang_rt.builtins-x86_64.a')
    cc = [os.path.realpath(a.llvm) + '/bin/clang', '--no-default-config', '--target=x86_64-w64-windows-gnu', '--sysroot=' + os.path.abspath(T), '-isystem', os.path.abspath(M + '/include')]
    with tempfile.TemporaryDirectory() as t:
        sizes = 16, 32, 48, 256; made = []
        for n in sizes:
            picture(n, f'{t}/{n}.png')
            with open(f'{t}/{n}.png', 'rb') as f: made.append(f.read())
        at = 6 + 16 * len(sizes); head = struct.pack('<3H', 0, 1, len(sizes))
        for n, d in zip(sizes, made): head += struct.pack('<4B2H2I', n & 255, n & 255, 0, 0, 1, 32, len(d), at); at += len(d)
        with open(t + '/icon.ico', 'wb') as f: f.write(head + b''.join(made))
        with open(t + '/icon.rc', 'w') as f: f.write(version.resource(NAME, 'icon.ico'))
        run(os.path.realpath(a.llvm) + '/bin/llvm-windres', '--no-preprocess', '--target=pe-x86-64', 'icon.rc', 'icon.o', cwd=t)
        run(*cc, '-O2', '-ffile-prefix-map=' + ROOT + '=.', '-I' + a.sdl + '/include', 'builder/window.c', t + '/icon.o', '-o', f'{top}/{NAME}.exe', '--ld-path=' + a.lld, '-nostartfiles', '-nodefaultlibs', T + '/lib/crt2.o', '-L' + a.sdl + '/lib', '-lSDL3', '-mwindows',
            '-Wl,--start-group', *('-l' + n for n in ('mingw32', 'moldname', 'mingwex', 'msvcrt', 'kernel32', 'user32', 'shell32', 'advapi32')), os.path.abspath(B), '-Wl,--end-group', '-s')
    shutil.copy(a.sdl + '/bin/SDL3.dll', top); run('cp', '-Rc', OUT + '/kit-windows', top + '/kit'); run(sys.executable, 'builder/check.py', top); z = f'{OUT}/MK-Deception-Builder-windows.zip'
    if os.path.exists(z): os.remove(z)
    if a.version != '0': run('ditto', '-c', '-k', '--norsrc', '--keepParent', top, z); print(z, os.path.getsize(z) >> 20, 'MB')

def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter); p.add_argument('--sdl', required=True); p.add_argument('--version', default='0'); p.add_argument('--windows', action='store_true')
    for n in 'llvm', 'lld', 'mingw': p.add_argument('--' + n)
    a = p.parse_args()
    if a.windows: windows(a); return
    app = f'{OUT}/{NAME}.app'; shutil.rmtree(app, ignore_errors=True); c = app + '/Contents'; fw = f'{a.sdl}/macos-arm64_x86_64'
    for d in 'MacOS', 'Resources', 'Frameworks': os.makedirs(f'{c}/{d}')
    run('ditto', fw + '/SDL3.framework', c + '/Frameworks/SDL3.framework')
    run('xcrun', 'clang', '-target', 'arm64-apple-macos14.0', '-O2', '-ffile-prefix-map=' + ROOT + '=.', '-F' + fw, 'builder/window.c', '-framework', 'SDL3', '-Wl,-rpath,@executable_path/../Frameworks', '-o', f'{c}/MacOS/{NAME}')
    for d in '/Headers', '/Versions/A/Headers':
        d = c + '/Frameworks/SDL3.framework' + d; (os.remove if os.path.islink(d) else shutil.rmtree)(d)
    run('cp', '-Rc', OUT + '/kit', c + '/Resources/kit')
    with tempfile.TemporaryDirectory() as t:
        s = t + '/icon.iconset'; os.makedirs(s)
        for n in 16, 32, 128, 256, 512:
            for k, x in (n, ''), (2 * n, '@2x'): picture(k, f'{s}/icon_{n}x{n}{x}.png')
        run('iconutil', '-c', 'icns', s, '-o', c + '/Resources/icon.icns')
    with open(c + '/Info.plist', 'wb') as f: plistlib.dump(dict(CFBundleExecutable=NAME, CFBundleIdentifier='local.mkdeception.builder', CFBundleName=NAME, CFBundlePackageType='APPL', CFBundleIconFile='icon', CFBundleShortVersionString=version.number(),
        CFBundleVersion='1', CFBundleInfoDictionaryVersion='6.0', LSMinimumSystemVersion='14.0', NSHighResolutionCapable=True, LSApplicationCategoryType='public.app-category.utilities'), f)
    run('codesign', '-f', '-s', '-', c + '/Frameworks/SDL3.framework'); run('codesign', '-f', '-s', '-', app)
    run(sys.executable, 'builder/check.py', app); z = f'{OUT}/MK-Deception-Builder-mac.zip'
    if os.path.exists(z): os.remove(z)
    if a.version != '0': run('ditto', '-c', '-k', '--keepParent', app, z); print(z, os.path.getsize(z) >> 20, 'MB')

if __name__ == '__main__': main()
