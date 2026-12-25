#!/usr/bin/env python3
"""Packs builder/out/kit and the window as one app that a player downloads: builder/pack.py --sdl SDL3.xcframework [--version 1.0]
Only we run this. The app has no developer's signature, so macOS asks before its first start."""
import argparse, os, plistlib, shutil, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(ROOT); OUT = 'builder/out'; NAME = 'MK Deception Builder'
def run(*c, **k): subprocess.run([str(x) for x in c], check=True, **k)

def main():
    p = argparse.ArgumentParser(description=__doc__); p.add_argument('--sdl', required=True); p.add_argument('--version', default='0'); a = p.parse_args()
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
            for k, x in (n, ''), (2 * n, '@2x'): run('sips', '-z', k, k, 'builder/icon.png', '--out', f'{s}/icon_{n}x{n}{x}.png', stdout=subprocess.DEVNULL)
        run('iconutil', '-c', 'icns', s, '-o', c + '/Resources/icon.icns')
    with open(c + '/Info.plist', 'wb') as f: plistlib.dump(dict(CFBundleExecutable=NAME, CFBundleIdentifier='local.mkdeception.builder', CFBundleName=NAME, CFBundlePackageType='APPL', CFBundleIconFile='icon', CFBundleShortVersionString=a.version,
        CFBundleVersion='1', CFBundleInfoDictionaryVersion='6.0', LSMinimumSystemVersion='14.0', NSHighResolutionCapable=True, LSApplicationCategoryType='public.app-category.utilities'), f)
    run('codesign', '-f', '-s', '-', c + '/Frameworks/SDL3.framework'); run('codesign', '-f', '-s', '-', app)
    run(sys.executable, 'builder/check.py', app); z = f'{OUT}/MK-Deception-Builder-mac.zip'
    if os.path.exists(z): os.remove(z)
    if a.version != '0': run('ditto', '-c', '-k', '--keepParent', app, z); print(z, os.path.getsize(z) >> 20, 'MB')

if __name__ == '__main__': main()
