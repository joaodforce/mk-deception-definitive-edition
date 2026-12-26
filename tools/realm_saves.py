#!/usr/bin/env python3
"""Takes the copies of the save that the game keeps for each realm of Konquest off a device, each into a folder for MKD_SAVES.

    tools/realm_saves.py <folder with profiles.mkd, or an Apple TV's preferences file> <where to>

Every folder is named like netherrealm-arrived or netherrealm-saved, with the date; what is there already stays. The save as it is
now goes along as "now". An Apple TV's file comes from: xcrun devicectl device copy from --domain-type appDataContainer"""
import datetime, pathlib, plistlib, struct, sys, zlib

REALMS = "village earthrealm netherrealm chaosrealm outworld orderrealm edenia nexus".split()

def unpacked(data):
    return zlib.decompress(data[16:], -15) if data[:7] == b"MKDPACK" else data

def main(source, to):
    source, to = pathlib.Path(source).expanduser(), pathlib.Path(to).expanduser()
    names = ["now"] + [f"{r}-{how}" for r in REALMS for how in ("arrived", "saved")]
    if source.is_dir():
        files = {n: source / ("profiles.mkd" if n == "now" else f"profiles.mkd.{n}") for n in names}
        saves = {n: (f.read_bytes(), f.stat().st_mtime) for n, f in files.items() if f.exists()}
    else:
        kept = plistlib.loads(source.read_bytes())
        saves = {n: (unpacked(kept[k]), source.stat().st_mtime) for n in names if (k := "profiles" if n == "now" else n) in kept}
    for name, (data, when) in saves.items():
        if data[:7] != b"MKDSAVE":
            print(f"{name}: not a save, left out"); continue
        folder = to / f"{name}-{datetime.datetime.fromtimestamp(when):%Y%m%d-%H%M}"
        if any((old / "profiles.mkd").read_bytes() == data for old in to.glob(name + "-2*") if (old / "profiles.mkd").exists()):
            print(f"{name}: there already"); continue
        folder.mkdir(parents=True, exist_ok=True)
        (folder / "profiles.mkd").write_bytes(data)
        print(folder)

if len(sys.argv) != 3: sys.exit(__doc__)
main(*sys.argv[1:])
