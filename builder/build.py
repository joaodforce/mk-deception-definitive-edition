#!/usr/bin/env python3
"""Makes the game on the player's computer with what is in the kit around this file. The builder's window runs it; so can you:

    build.py --work FOLDER --gamecube GAME [--ps2 GAME] [--deadly-alliance GAME] [--deadly-alliance-gamecube GAME]
             [--armageddon GAME] [--mortal-kombat-4 GAME] --make mac=FOLDER

Lines that start with "@" are for the window: "@ 3/7 text" is a step, "@! text" what went wrong, "@= file" what was made."""
import argparse, glob, json, os, plistlib, shutil, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
KIT = os.path.dirname(os.path.abspath(__file__)); GAMES = 'gamecube', 'ps2', 'deadly-alliance', 'deadly-alliance-gamecube', 'armageddon', 'mortal-kombat-4'
WINDOWS = sys.platform == 'win32'; EXE = '.exe' if WINDOWS else ''; NAME = 'MK Deception'
MARK = 'made by the builder.txt'; OURS = {(NAME + '.exe').lower(), 'sdl3.dll', 'mkdnet.exe', 'data', MARK}        # all that the builder puts into the game's folder on Windows
TARGETS = {'windows': ('x86_64-w64-windows-gnu', '', ''), 'mac': ('arm64-apple-macos14.0', 'macos', '14.0'), 'ios': ('arm64-apple-ios15.0', 'ios', '15.0'), 'appletv': ('arm64-apple-tvos17.0', 'tvos', '17.0'), 'android': ('aarch64-linux-android29', '', '')}

class Trouble(Exception):
    """What went wrong, in words for the player."""
def tool(name): return os.path.join(KIT, 'bin', name + EXE)
PYTHON = sys.executable.replace('pythonw.exe', 'python.exe'); HIDDEN = {'creationflags': subprocess.CREATE_NO_WINDOW} if WINDOWS else {}       # or each program would show a black window
def quiet(*c, **k): return subprocess.run([str(x) for x in c], capture_output=True, text=True, encoding='utf-8', errors='replace', **HIDDEN, **k)

def together():
    """On Windows, Stop ends only this program: what it started would go on reading discs. In a job, all of them end with this one."""
    import ctypes; k = ctypes.WinDLL('kernel32'); k.CreateJobObjectW.restype = k.GetCurrentProcess.restype = ctypes.c_void_p
    job = ctypes.c_void_p(k.CreateJobObjectW(None, None)); limits = (ctypes.c_uint32 * 36)(); limits[4] = 0x2000        # a JOBOBJECT_EXTENDED_LIMIT_INFORMATION that ends all when its last handle closes, as it does with us
    k.SetInformationJobObject(job, 9, limits, ctypes.sizeof(limits)); k.AssignProcessToJobObject(job, ctypes.c_void_p(k.GetCurrentProcess()))

class Build:
    def __init__(self, a): self.a = a; self.work = os.path.abspath(a.work); self.step = 0; self.drawer = None; self.steps = 2 + 2 * len(a.make)
    def say(self, text): self.step += 1; print(f'@ {self.step}/{self.steps} {text}', flush=True)
    def path(self, *p): return os.path.join(self.work, *p)

    def source(self):
        """Our source as it is in this kit; what was read from the discs stays."""
        os.makedirs(self.work, exist_ok=True)
        for n in os.listdir(KIT + '/source'):
            a, b = os.path.join(KIT, 'source', n), self.path(n)
            if os.path.isdir(a): shutil.rmtree(b, ignore_errors=True); shutil.copytree(a, b)
            else: shutil.copy(a, b)

    def tidy(self):
        """Large files of a build that was stopped or failed, before we look how much room there is."""
        sys.path.insert(0, self.path('tools')); import leftovers
        leftovers.tidy(self.work)

    def discs(self):
        """Runs setup, unless the same games were read by the same setup before."""
        games = {g: getattr(self.a, g.replace('-', '_')) for g in GAMES}; games = {g: os.path.abspath(f) for g, f in games.items() if f}
        def stamp(f): s = os.stat(f); return [f, s.st_size, int(s.st_mtime)]
        for f in games.values():
            if not os.path.exists(f): raise Trouble(f'{f} is not there any more.')
        if 'deadly-alliance-gamecube' in games and 'deadly-alliance' not in games: raise Trouble('The fighters of Deadly Alliance need its PlayStation 2 disc too. Add that one, or take its GameCube disc away.')
        rules = [open(f, 'rb').read().hex() for f in sorted(glob.glob(self.path('tools', '*.py')) + glob.glob(self.path('patches', '*')) + glob.glob(self.path('languages', '*')) + [self.path('setup.py')])]
        import hashlib
        now = json.dumps([hashlib.sha1(''.join(rules).encode()).hexdigest(), {g: stamp(f) for g, f in games.items()}]); mark = self.path('read.json')
        if os.path.exists(mark) and open(mark).read() == now: return
        if os.path.exists(mark): os.remove(mark)
        shutil.rmtree(self.path('data'), ignore_errors=True)
        free = shutil.disk_usage(self.work).free; size = {'gamecube': 1.4, 'deadly-alliance-gamecube': 1.4, 'mortal-kombat-4': 0.7}
        packed = {g: size.get(g, 4.4) for g, f in games.items() if f.lower().endswith(('.7z', '.zip'))}; both = sum(packed.get(g, 0) for g in ('deadly-alliance', 'deadly-alliance-gamecube'))     # these two are read together
        need = 1.8 + 1.5 * ('ps2' in games) + max([both, *packed.values()])      # what is made, and the largest images while they are unpacked
        if free < need * (1 << 30): raise Trouble(f'There is not enough free space: {need:.1f} GB are needed, and {free / (1 << 30):.1f} GB are free.')
        for d in 'apple-tv', 'ios': os.makedirs(self.path(d), exist_ok=True)
        p = subprocess.Popen([PYTHON, self.path('setup.py'), *(x for g, f in games.items() for x in ('--' + g, f))], cwd=self.work, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding='utf-8', errors='replace', **HIDDEN); last = ''; at = 'reading your discs'
        for l in p.stdout:
            print(l, end='', flush=True)
            if l.startswith('== '): at = l[3:].strip(); print('@. ' + at, flush=True)
            if l.strip(): last = l.strip()
        if p.wait():
            if 'No space left' in last or shutil.disk_usage(self.work).free < 50 << 20: raise Trouble('The disk is full. Make some room and press Build again.')
            raise Trouble(last[7:] if last.startswith('setup: ') else f'It stopped at "{at}": {last[:200]}')
        with open(mark, 'w') as f: f.write(now)

    def objects(self, target, base):
        """Compiles the game for one kind of machine, puts our own files beside it, and says where."""
        here = os.path.join(KIT, 'targets', target); disc = 'gamecube' if os.path.exists(self.path('data/gamecube')) else 'ps2'
        out = self.path('obj', target); shutil.rmtree(out, ignore_errors=True); os.makedirs(out)
        jobs = json.load(open(f'{here}/{disc}.json'))
        def one(j):
            r = quiet(tool('clang'), *(['--driver-mode=g++'] if j['c++'] else []), *base, *j['flags'], '-w', j['file'], '-o', os.path.join(out, j['to']), cwd=self.work)
            if r.returncode: print(j['file'], r.stderr[:2000], flush=True)
            return r.returncode
        with ThreadPoolExecutor(os.cpu_count() or 4) as pool: failed = sum(map(bool, pool.map(one, jobs)))
        if failed: raise Trouble(f'{failed} of the game\'s files could not be compiled. The log says more.')
        for o in glob.glob(f'{here}/{disc}/*.o'): shutil.copy(o, out)
        return here, out

    def windows_program(self):
        """The kit has all that LLVM needs to link on Windows. Names are kept short, as a command there may not be long."""
        here, out = self.objects('windows', []); sdl = os.path.join(here, 'SDL3'); libs = [sdl.join(x.split('SDL3-HERE')) for x in json.load(open(here + '/libs.json'))]; clang = tool('clang')
        def do(*c, **k):
            r = quiet(*c, cwd=out, **k)
            if r.returncode: print(r.stderr[-4000:]); raise Trouble('The game could not be put together. The log says more.')
            return r.stdout
        env = dict(os.environ, CC=json.dumps([clang]), LIBS=json.dumps(libs), OBJDUMP=tool('llvm-objdump'), TARGET='windows')
        with open(out + '/stubs.c', 'w') as f: f.write(do(PYTHON, self.path('stubs.py'), '.', env=env))
        do(clang, '-c', '-w', '-fno-builtin', 'stubs.c', '-o', 'stubs.o'); shutil.copy(self.path('icons', 'mkd.ico'), out)
        with open(out + '/icon.rc', 'w') as f: f.write(self.version().resource(NAME, 'mkd.ico', self.work))
        do(tool('llvm-windres'), 'icon.rc', 'icon.o'); do(clang, *sorted(glob.glob('*.o', root_dir=out)), '-o', 'game.exe', *libs); shutil.copy(sdl + '/SDL3.dll', out); return out + '/game.exe'

    def program(self, target):
        """The game's program for one kind of Apple's machines."""
        triple, plat, low = TARGETS[target]; base = ['-target', triple, '-nostdlibinc', '-isystem', KIT + '/include']; here, out = self.objects(target, base)
        env = dict(os.environ, MKD_KIT=KIT, MKD_KNOWN=here + '/system/known.txt', NM=tool('llvm-nm'), OBJDUMP=tool('llvm-objdump'), TARGET=target)
        r = quiet(PYTHON, self.path('stubs.py'), out, env=env)
        if r.returncode: print(r.stderr); raise Trouble('The game could not be put together. The log says more.')
        with open(out + '/stubs.c', 'w') as f: f.write(r.stdout)
        r = quiet(tool('clang'), *base, '-c', '-w', '-fno-builtin', out + '/stubs.c', '-o', out + '/stubs.o')
        if not r.returncode:
            r = quiet(tool('ld64.lld'), '-arch', 'arm64', '-platform_version', plat, low, open(here + '/sdk.txt').read(), '-exported_symbol', '_main', '-adhoc_codesign', '-stack_size', '0x800000', '-rpath', '@executable_path/../Frameworks' if target == 'mac' else '@executable_path/Frameworks',
                      '-o', out + '/game', *sorted(glob.glob(out + '/*.o')), *glob.glob(here + '/system/*.tbd'), '-F' + here, '-framework', 'SDL3')
        if r.returncode: print(r.stderr); raise Trouble('The game could not be put together. The log says more.')
        beside = self.path('obj/Frameworks')       # so that the Mac's program runs here too
        if target == 'mac':
            if os.path.lexists(beside): os.remove(beside)
            os.symlink(here, beside)
        return out + '/game'

    def android_program(self):
        """As for Apple's: the linker knows the system by names alone, here from empty libraries."""
        base = ['--target=' + TARGETS['android'][0], '-nostdlibinc', '-isystem', KIT + ('/include-android' if WINDOWS else '/include')]; here, out = self.objects('android', base)       # Windows' own headers are in the plain one
        def do(*c, **k):
            r = quiet(*c, **k)
            if r.returncode: print(r.stderr[-4000:]); raise Trouble('The Android game could not be put together. The log says more.')
            return r.stdout
        env = dict(os.environ, MKD_KIT=KIT, MKD_KNOWN=here + '/system/known.txt', OBJDUMP=tool('llvm-objdump'), TARGET='android')
        with open(out + '/stubs.c', 'w') as f: f.write(do(PYTHON, self.path('stubs.py'), '.', env=env, cwd=out))       # with short names, as a command on Windows may not be long
        do(tool('clang'), *base, '-c', '-w', '-fno-builtin', '-fPIC', out + '/stubs.c', '-o', out + '/stubs.o')
        with open(out + '/link.txt', 'w', encoding='utf-8') as f: f.write('\n'.join(sorted(glob.glob('*.o', root_dir=out))))
        do(tool('ld.lld'), *json.load(open(here + '/link.json')), '-T', here + '/game.ld', '-o', 'libmkd.so', '@link.txt', *sorted(glob.glob(here + '/system/*.so')), here + '/lib/libSDL3.so', here + '/system/builtins.a', cwd=out)
        return out + '/libmkd.so'

    def version(self): sys.path.insert(0, self.path('tools')); import version; return version

    def info(self, target, more):
        i = json.load(open(os.path.join(KIT, 'targets', target, 'info.json')))['MKDeception']
        return dict(i, CFBundleExecutable=NAME, CFBundleIdentifier='local.mkdeception', CFBundleName=NAME, CFBundlePackageType='APPL', CFBundleVersion='1', CFBundleInfoDictionaryVersion='6.0', CFBundleShortVersionString=self.version().number(self.work), **more)

    def data_to(self, to):
        """The game's files: on a Mac's own disk a copy takes no room."""
        if WINDOWS or quiet('/bin/cp', '-Rc', self.path('data'), to).returncode: shutil.copytree(self.path('data'), to, dirs_exist_ok=True)

    def others(self, app):
        try:
            with open(app + '/Contents/Info.plist', 'rb') as f: return plistlib.load(f).get('CFBundleIdentifier') != 'local.mkdeception'
        except OSError: return False

    def mac(self, folder):
        self.say('Compiling the game for the Mac'); game = self.on_mac()
        app = os.path.join(folder, NAME + '.app')
        if self.others(app): app = os.path.join(folder, NAME + ' (built).app')       # someone's own, signed app stays
        new = app + '.new'; inside = new + '/Contents'
        if not quiet('/usr/bin/pgrep', '-f', app + '/Contents/MacOS/').returncode: raise Trouble(f'{NAME} is running. Quit it and press Build again.')
        shutil.rmtree(new, ignore_errors=True)
        for d in 'MacOS', 'Resources', 'Frameworks', 'Helpers': os.makedirs(f'{inside}/{d}')
        shutil.copy(game, f'{inside}/MacOS/{NAME}'); shutil.copytree(KIT + '/targets/mac/SDL3.framework', inside + '/Frameworks/SDL3.framework', symlinks=True); shutil.copy(self.path('icons/mkd.icns'), inside + '/Resources')
        if os.path.exists(tool('mkdnet')): shutil.copy(tool('mkdnet'), inside + '/Helpers')
        with open(inside + '/Info.plist', 'wb') as f: plistlib.dump(self.info('mac', {'LSMinimumSystemVersion': '14.0'}), f)
        self.say('Putting the Mac app together'); self.data_to(inside + '/Resources/data')
        for f in [inside + '/Frameworks/SDL3.framework', *glob.glob(inside + '/Helpers/*'), new]:
            r = quiet('/usr/bin/codesign', '-f', '-s', '-', f)
            if r.returncode: print(r.stderr); raise Trouble('The app could not be finished. The log says more.')
        shutil.rmtree(app, ignore_errors=True); os.rename(new, app); return app

    def keep(self, old, to):
        """Moves what the builder did not put into the game's folder, such as a player's script, into the new one, and deletes the rest. What cannot be moved stays where it is."""
        for n in os.listdir(old):
            a, b = os.path.join(old, n), os.path.join(to, n); name, end = os.path.splitext(n); i = 1
            if n.lower() in OURS: (shutil.rmtree if os.path.isdir(a) else os.remove)(a); continue
            while os.path.lexists(b): i += 1; b = os.path.join(to, f'{name} ({i}){end}')
            os.rename(a, b)
        os.rmdir(old)

    def windows(self, folder):
        """A folder that is ready to play."""
        self.say('Compiling the game'); game = self.on_desk(); to = os.path.join(folder, NAME)
        if os.path.exists(to + '.old') and not os.path.exists(to): os.rename(to + '.old', to)        # the computer went off in the middle of the last time
        if os.path.exists(to) and not os.path.exists(os.path.join(to, MARK)): to = os.path.join(folder, NAME + ' (built)')      # someone's own folder stays
        self.say('Putting the game together'); new = to + '.new'; shutil.rmtree(new, ignore_errors=True); os.makedirs(new)
        shutil.copy(game, os.path.join(new, NAME + '.exe')); shutil.copy(KIT + '/targets/windows/SDL3/SDL3.dll', new)
        if os.path.exists(tool('mkdnet')): shutil.copy(tool('mkdnet'), new)
        def put(a, b):       # on the same drive a second name for a file takes no room
            try: os.link(a, b)
            except OSError: shutil.copy2(a, b)
        shutil.copytree(self.path('data'), os.path.join(new, 'data'), copy_function=put)
        with open(os.path.join(new, MARK), 'w') as f: f.write('MK Deception Builder made this folder and replaces the game and its data folder when you build again. Other files next to them stay. Saved games are not in here.\n')
        old = to + '.old'
        try:
            if os.path.exists(old): self.keep(old, to)       # something in it was in use the last time
            if os.path.exists(to): os.rename(to, old)
            os.rename(new, to)
        except OSError:
            if os.path.exists(old) and not os.path.exists(to): os.rename(old, to)
            raise Trouble(f'{NAME} is running, or its folder is open. Close it and press Build again.')
        try:
            if os.path.exists(old): self.keep(old, to)
        except OSError as e: print('left for the next time:', old, e)
        return os.path.join(to, NAME + '.exe')

    def ios(self, folder): return self.phone(folder, 'ios', 'iPhone and iPad', 'iPhoneOS', [1, 2])
    def appletv(self, folder): return self.phone(folder, 'appletv', 'Apple TV', 'AppleTVOS', [3])

    def android(self, folder):
        """An app that is ready to install, signed with the player's own key. The key is made once and stays in the work folder, as Android takes an update only with the same one."""
        self.say('Compiling the game for Android'); game = self.android_program(); here = os.path.join(KIT, 'targets', 'android'); self.on_desk()       # its pictures of the arenas
        self.say('Putting the Android app together'); sys.path.insert(0, self.path('tools')); import apk, icon
        video = next(f for f in (self.path('data/movies', n + '.SFD') for n in ('TITLEW', 'TITLEN')) if os.path.exists(f)); pictures = {f'res/drawable-xxxhdpi-v4/{k[0]}.png': v for k, v in icon.draw(video, icon.ANDROID).items()}
        more = [(here + '/classes.dex', 'classes.dex', 4), *((f, 'lib/arm64-v8a/' + os.path.basename(f), 16384) for f in (here + '/lib/libSDL3.so', here + '/lib/libmain.so', game)), *apk.files(self.path('data'), 'assets/data/')]
        to = os.path.join(folder, f'{NAME} for Android.apk'); need = sum(os.path.getsize(f) for f, _, _ in more); free = shutil.disk_usage(folder).free
        if need > (4 << 30) - (64 << 20): raise Trouble('The Android app would be larger than the 4 GB that Android allows. Leave out one of the optional discs.')
        if free < need + (200 << 20): raise Trouble(f'There is not enough free space for the Android app: {need / (1 << 30):.1f} GB are needed, and {free / (1 << 30):.1f} GB are free.')
        try: key = apk.key_in(self.path('android-key.json'))
        except (ValueError, KeyError): raise Trouble(f'The key for the Android app cannot be read: {self.path("android-key.json")}')
        apk.pack(here + '/base.apk', to + '.part', more, pictures); apk.sign(to + '.part', key); os.replace(to + '.part', to); return to

    def phone(self, folder, target, what, system, family):
        """The app as an .ipa, which is a zip file."""
        import zipfile
        self.say(f'Compiling the game for the {what}'); game = self.program(target); here = os.path.join(KIT, 'targets', target); app = 'Payload/MKDeception.app/'
        info = self.info(target, {'MinimumOSVersion': TARGETS[target][2], 'CFBundleSupportedPlatforms': [system], 'UIDeviceFamily': family}); info['CFBundleExecutable'] = info['CFBundleName'] = 'MKDeception'; add = {}
        if target == 'ios':
            sizes = {'Icon60x60@2x': 120, 'Icon60x60@3x': 180, 'Icon76x76@2x~ipad': 152, 'Icon83.5x83.5@2x~ipad': 167}
            for n, data in self.icons(sorted(set(sizes.values()))).items(): add.update({f'{k}.png': data for k, v in sizes.items() if v == n})
            info['CFBundleIcons'] = {'CFBundlePrimaryIcon': {'CFBundleIconFiles': ['Icon60x60']}}; info['CFBundleIcons~ipad'] = {'CFBundlePrimaryIcon': {'CFBundleIconFiles': ['Icon60x60', 'Icon76x76', 'Icon83.5x83.5']}}
        files = [(game, 'MKDeception')]; made = self.path('data')
        if target == 'appletv':
            with open(here + '/icon.plist', 'rb') as f: info.update(plistlib.load(f))
            files.append((here + '/Assets.car', 'Assets.car')); shelf = 'PlugIns/TopShelf.appex/'; files.append((here + '/TopShelf', shelf + 'TopShelf'))
            more = json.load(open(here + '/info.json'))['TopShelf']; add[shelf + 'Info.plist'] = plistlib.dumps(dict(more, CFBundleExecutable='TopShelf', CFBundleIdentifier=info['CFBundleIdentifier'] + '.shelf', CFBundleName='TopShelf', CFBundlePackageType='XPC!',
                CFBundleVersion='1', CFBundleInfoDictionaryVersion='6.0', MinimumOSVersion='17.0', CFBundleSupportedPlatforms=[system], UIDeviceFamily=family), fmt=plistlib.FMT_BINARY)
            files += [(f, shelf + os.path.basename(f)) for f in self.shelf()]
        else: self.on_mac()       # its pictures of the arenas
        add['Info.plist'] = plistlib.dumps(info, fmt=plistlib.FMT_BINARY); add['PkgInfo'] = b'APPL????'
        self.say(f'Putting the {what} app together')
        for top, into in ((here + '/SDL3.framework', 'Frameworks/SDL3.framework/'), (made, 'data/')):
            for r, dirs, names in os.walk(top):
                dirs[:] = [d for d in dirs if d not in ('Headers', '_CodeSignature')]
                files += [(os.path.join(r, n), into + os.path.relpath(os.path.join(r, n), top)) for n in names if n != '.DS_Store']
        ipa = os.path.join(folder, f'{NAME} for {what}.ipa'); need = sum(os.path.getsize(f) for f, _ in files); free = shutil.disk_usage(folder).free
        if free < need + (200 << 20): raise Trouble(f'There is not enough free space for the {what} app: {need / (1 << 30):.1f} GB are needed, and {free / (1 << 30):.1f} GB are free.')
        with zipfile.ZipFile(ipa + '.part', 'w', zipfile.ZIP_STORED) as z:       # its files hardly get smaller
            for n, data in add.items(): i = zipfile.ZipInfo(app + n, (2026, 1, 1, 0, 0, 0)); i.external_attr = 0o100644 << 16; z.writestr(i, data)
            for f, n in files:
                i = zipfile.ZipInfo(app + n, (2026, 1, 1, 0, 0, 0)); i.external_attr = (0o100755 if os.path.basename(n) in ('MKDeception', 'SDL3', 'TopShelf') else 0o100644) << 16; i.file_size = os.path.getsize(f)
                with open(f, 'rb') as a, z.open(i, 'w') as b: shutil.copyfileobj(a, b, 1 << 20)
        os.replace(ipa + '.part', ipa); return ipa

    def icons(self, sizes):
        sys.path.insert(0, self.path('tools')); import icon
        video = next(f for f in (self.path('data/movies', n + '.SFD') for n in ('TITLEW', 'TITLEN')) if os.path.exists(f)); return {k[1]: v for k, v in icon.draw(video, [('title', n, n) for n in sizes]).items()}

    def on_desk(self):
        """This computer's own program, for the pictures it draws."""
        if not WINDOWS: return self.on_mac()
        if not self.drawer: self.drawer = self.windows_program(); self.pictures(self.drawer)
        return self.drawer

    def on_mac(self):
        """The Mac's program, which draws pictures for the others."""
        if not self.drawer: self.drawer = self.program('mac'); self.pictures(self.drawer)
        return self.drawer

    def shelf(self):
        to = self.path('shelf'); game = self.on_mac(); r = quiet(tool('shelf-pictures'), to, env=dict(os.environ, MKD_ROOT=self.work, MKD_GAME=game)); print(r.stdout, r.stderr[-500:])
        return glob.glob(to + '/*.jpg')

    def pictures(self, game):
        """Those the game draws itself, for the arena choice; kept with what was read from the discs."""
        r = quiet(PYTHON, self.path('tools/stage_pictures.py'), game, cwd=self.work); print(r.stdout, r.stderr[-500:])

    def reach(self, folder):
        """The place for the game, tried before the discs are read: an SD card or a drive may not be there for us."""
        try:
            os.makedirs(folder, exist_ok=True)
            with tempfile.TemporaryDirectory(dir=folder): pass       # a folder, as Windows lets a player make those in C: but no files
        except OSError as e:
            if e.errno == 28: raise
            raise Trouble(f'The game cannot be put into {folder}. Go back, press Change and choose another folder.')

    def all(self):
        for m in self.a.make: self.reach(m.partition('=')[2])
        self.say('Preparing'); self.source(); self.tidy(); self.say('Reading your discs'); os.environ['MKD_KIT'] = KIT; self.discs()
        for m in self.a.make:
            what, _, folder = m.partition('='); self.reach(folder); print('@=', getattr(self, what)(os.path.abspath(folder)), flush=True)

def look(file):
    """Which game a file is. An archive is only told by the names in it: the build opens it."""
    sys.path.insert(0, KIT + '/source/tools'); sys.path.insert(1, KIT + '/source'); os.environ['MKD_KIT'] = KIT; sys.dont_write_bytecode = True; import archives, discs, setup, mk4
    def older():
        try: disc = mk4.Folder(file) if os.path.isdir(file) else mk4.Disc(discs.image(file)); return disc.read('F0EE.AP0') and disc.read('FX.VB', 'SND')
        except (SystemExit, OSError, ValueError, LookupError, struct.error, discs.Problem): return None
    if os.path.isdir(os.path.join(file, 'ANI')):
        if not older(): raise Trouble(f'{os.path.basename(file)} is not the PlayStation disc of Mortal Kombat 4.')
        return 'mortal-kombat-4'
    if os.path.isfile(file) and not file.lower().endswith(discs.IMAGES):
        inside = discs.inside(archives.names(file))
        if not inside: raise Trouble(f'{os.path.basename(file)} is not a disc image or an archive with one inside.')
        name = (os.path.basename(file) + ' ' + inside[0]).lower(); cube = 'gamecube' in name or inside[0].lower().endswith(('.gcm', '.ciso', '.rvz'))
        if 'kombat 4' in name or 'mk4' in name: return 'mortal-kombat-4'
        return ('deadly-alliance-gamecube' if cube else 'deadly-alliance') if 'deadly' in name else 'armageddon' if 'armageddon' in name and not cube else ('gamecube' if cube else 'ps2') if 'deception' in name else 'archive'
    try:
        kind, disc = discs.open_game(file, setup.DTK)
        try: wanted = setup.needs(kind)
        except OSError: wanted = [], []       # some lists come out of the game's source, which is not here yet; setup looks again
        discs.check(kind, disc, *wanted); return kind
    except discs.Problem as e:
        if os.path.isfile(file) and older(): return 'mortal-kombat-4'
        raise Trouble(str(e)[:1].upper() + str(e)[1:] + '.')

def main():
    sys.stdout.reconfigure(encoding='utf-8', errors='replace'); os.environ['PYTHONUTF8'] = os.environ['PYTHONDONTWRITEBYTECODE'] = '1'        # Windows would take its own old letters
    if sys.argv[1:2] == ['--look']:
        try: print('@?', look(sys.argv[2]), os.path.basename(sys.argv[2]), flush=True); return
        except Trouble as e: print('@!', e, flush=True); sys.exit(1)
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--work', required=True); p.add_argument('--make', action='append', required=True)
    for g in GAMES: p.add_argument('--' + g, required=g == 'gamecube')
    a = p.parse_args()
    if WINDOWS: together()
    try: Build(a).all()
    except Trouble as e: print('@!', e, flush=True); sys.exit(1)
    except Exception as e:
        if getattr(e, 'errno', 0) == 28: print('@! The disk is full. Make some room and press Build again.', flush=True); sys.exit(1)
        import traceback; traceback.print_exc(); print('@! Something unexpected went wrong. The log says more.', flush=True); sys.exit(1)

if __name__ == '__main__': main()
