#!/usr/bin/env python3
"""The game's version, as src/version.h says it, for whatever is not written in C.

    tools/version.py NAME ICON      the .rc of a Windows program: its icon, and what its properties show"""
import os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

def words(root=ROOT):
    with open(os.path.join(root, 'src/version.h'), encoding='utf-8') as f: return re.search(r'MKD_VERSION "(.*)"', f.read())[1]
def number(root=ROOT): return re.match(r'[\d.]*\d', words(root))[0]

def resource(name, icon, root=ROOT):
    four = ','.join((number(root).split('.') + ['0'] * 4)[:4])
    says = {'FileDescription': name, 'ProductName': 'Mortal Kombat Deception Definitive Edition', 'FileVersion': words(root), 'ProductVersion': words(root), 'OriginalFilename': name + '.exe'}
    # numbers in place of names, as there is no preprocessor: for 32-bit Windows and later, a program, in American English with Unicode letters
    return f'1 ICON "{icon}"\n1 VERSIONINFO\nFILEVERSION {four}\nPRODUCTVERSION {four}\nFILEOS 0x40004\nFILETYPE 1\nBEGIN\n BLOCK "StringFileInfo"\n BEGIN\n  BLOCK "040904B0"\n  BEGIN\n' + \
        ''.join(f'   VALUE "{k}", "{v}\\0"\n' for k, v in says.items()) + '  END\n END\n BLOCK "VarFileInfo"\n BEGIN\n  VALUE "Translation", 0x409, 1200\n END\nEND\n'

if __name__ == '__main__': print(resource(*sys.argv[1:3]), end='')
