"""Gets the decompiled source without git, for the builder: the projects as GitHub packs them, and patches/ put in."""
import hashlib, http.client, os, re, shutil, subprocess, time, urllib.request, zipfile

class Trouble(Exception): pass

def patch(root, text):
    """What `git apply --unidiff-zero` does with the plain changes in our patches. Everything has to fit exactly."""
    for part in re.split(r'(?m)^diff --git .*\n', text)[1:]:
        new, = re.findall(r'(?m)^\+\+\+ (.*)$', part)[:1]; file = os.path.join(root, new.split('/', 1)[1].split('\t')[0])
        if '\n--- /dev/null' in '\n' + part: old = []; os.makedirs(os.path.dirname(file), exist_ok=True)
        else:
            with open(file, encoding='utf-8', errors='surrogateescape', newline='') as f: old = f.read().split('\n')
        out = []; at = 0; lines = part.split('\n'); i = next(k for k, l in enumerate(lines) if l.startswith('@@')); bare = False
        while i < len(lines) and lines[i].startswith('@@'):
            a, n, m = re.match(r'@@ -(\d+)(?:,(\d+))? \+\d+(?:,(\d+))? @@', lines[i]).groups(); a = int(a); n = 1 if n is None else int(n); m = 1 if m is None else int(m); i += 1
            start = a - 1 if n else a       # with nothing taken away, the number is that of the line before
            out += old[at:start]; at = start
            while n or m:
                mark, line = lines[i][:1], lines[i][1:]; i += 1
                if mark in (' ', '-', ''):
                    if at >= len(old) or old[at] != line: raise Trouble(f'{new} is not as the patch expects, near line {at + 1}')
                    at += 1; n -= 1
                if mark in (' ', '+', ''): out.append(line); m -= 1
            if i < len(lines) and lines[i].startswith('\\'): bare = True; i += 1
        out += old[at:] if old else ([] if bare else [''])
        with open(file, 'w', encoding='utf-8', errors='surrogateescape', newline='') as f: f.write('\n'.join(out))

def download(address, to):
    """With curl, or by ourselves where that is missing or fails: Proton and Wine lack the one that Windows 10 and 11 have."""
    part = to + '.part'
    if os.path.exists(part): os.remove(part)
    # whether the file is there counts too: with --retry, the curl of macOS 27 reports a refused connection or a missing page as a success
    if not shutil.which('curl') or subprocess.run(['curl', '-fsSL', '--retry', '3', '--connect-timeout', '20', '-o', part, address]).returncode or not os.path.exists(part):
        for left in (3, 2, 1, 0):
            try:
                with urllib.request.urlopen(address, timeout=20) as a, open(part, 'wb') as b: shutil.copyfileobj(a, b, 1 << 20)
                break
            except (OSError, http.client.HTTPException) as e:
                print(f'{address}: {e}', flush=True)
                if not left: raise Trouble('The game\'s source could not be downloaded from GitHub. Is this computer online?')
                time.sleep(2)
    os.replace(part, to)

def fetch(root, projects, say):
    """Each project at its version, with our changes. Nothing is done if they are there already."""
    patches = {'game': 'mk-deception', 'game/extern/gameware': 'gameware'}; read = lambda n: open(os.path.join(root, 'patches', n + '.patch'), encoding='utf-8', errors='surrogateescape', newline='').read().replace('\r\n', '\n')
    want = hashlib.sha1('\n'.join([v for _, _, v in projects] + [read(n) for n in patches.values()]).encode('utf-8', 'surrogateescape')).hexdigest()
    mark = os.path.join(root, 'game', 'fetched.txt'); kept = os.path.join(root, 'downloads'); os.makedirs(kept, exist_ok=True)
    if os.path.exists(mark) and open(mark).read() == want: return
    shutil.rmtree(os.path.join(root, 'game'), ignore_errors=True)
    for folder, address, version in projects:
        pack = os.path.join(kept, f'{os.path.basename(address)[:-4]}-{version}.zip')
        if not os.path.exists(pack): say('fetching ' + address[:-4]); download(f'{address[:-4]}/archive/{version}.zip', pack)
        with zipfile.ZipFile(pack) as z:
            for item in z.infolist():
                name = item.filename.split('/', 1)[1]; to = os.path.normpath(os.path.join(root, folder, name))
                if item.is_dir() or not name: continue
                if not to.startswith(os.path.join(root, 'game')): raise Trouble('an unexpected file in ' + pack)
                os.makedirs(os.path.dirname(to), exist_ok=True)
                with z.open(item) as a, open(to, 'wb') as b: shutil.copyfileobj(a, b)
    for folder, name in patches.items(): patch(os.path.join(root, folder), read(name))
    with open(mark, 'w') as f: f.write(want)
