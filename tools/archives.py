"""Looks into .7z and .zip files: with bsdtar, or on the player's Windows with what the builder brings, as the tar of older Windows 10 cannot read .7z."""
import os, shutil, subprocess, zipfile
OWN = os.path.join(os.environ['MKD_KIT'], 'bin', '7zr.exe') if os.name == 'nt' and os.environ.get('MKD_KIT') else None

def names(file):
    """The files in it, or none if it cannot be read."""
    if not OWN: r = subprocess.run(['bsdtar', '-tf', file], capture_output=True, text=True); return [] if r.returncode else r.stdout.splitlines()
    if zipfile.is_zipfile(file):
        with zipfile.ZipFile(file) as z: return z.namelist()
    r = subprocess.run([OWN, 'l', '-slt', '-ba', '-sccUTF-8', file], capture_output=True, text=True, encoding='utf-8', errors='replace')
    return [] if r.returncode else [l[7:] for l in r.stdout.splitlines() if l.startswith('Path = ')]

def take(file, name, to):
    """One of them, as the file `to`."""
    if OWN and zipfile.is_zipfile(file):
        with zipfile.ZipFile(file) as z, z.open(name) as a, open(to, 'wb') as b: shutil.copyfileobj(a, b, 1 << 20)
        return
    with open(to, 'wb') as out: subprocess.run([OWN, 'e', '-so', '-spd', file, name] if OWN else ['bsdtar', '-xOf', file, name], stdout=out, stderr=subprocess.DEVNULL if OWN else None, check=True)
