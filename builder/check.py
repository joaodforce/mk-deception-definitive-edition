#!/usr/bin/env python3
"""The last look before anything is given out: check.py FOLDER stops when the folder holds something from a disc, a trace of who made it, or the
path of someone's home. The words are general ones, so that this file gives nothing away either."""
import os, re, subprocess, sys
GAME = ('.iso', '.ciso', '.gcm', '.rvz', '.7z', '.ssf', '.sfd', '.pss', '.afs', '.adx', '.dol', '.elf', '.mkh', '.bnk', '.mko', '.vag', '.xbe')
TRACES = [(rb'/Users/(?!runner/|\.\.\.|Shared/)[A-Za-z0-9_.-]+/', 'a path in someone\'s home'), (rb'Apple (Development|Distribution): ', 'the name of a certificate'), (rb'Developer ID Application: ', 'the name of a certificate'),
          (rb'iCloud\.[a-z]+\.[a-z]+', 'an iCloud container')]

def main(top):
    bad = []; seen = 0
    for r, _, names in os.walk(top):
        for n in names:
            f = os.path.join(r, n); short = os.path.relpath(f, top)
            if os.path.islink(f): continue
            seen += 1
            if n.lower().endswith(GAME): bad.append(f'{short}: from a disc?')
            if n.endswith(('.mobileprovision', '.provisionprofile', '.p12')): bad.append(f'{short}: for signing')
            with open(f, 'rb') as x: data = x.read()
            for t, what in TRACES:
                m = re.search(t, data)
                if m and '/tools/' not in f and not (n == 'check.py'): bad.append(f'{short}: {what}: {m[0][:60]!r}')
            if data[:4] == b'\xcf\xfa\xed\xfe' and sys.platform == 'darwin':
                team = re.search(r'TeamIdentifier=(.*)', subprocess.run(['codesign', '-dv', f], capture_output=True, text=True).stderr)
                if team and team[1] != 'not set': bad.append(f'{short}: signed by a team')
    print('\n'.join(bad)); print(f'{seen} files looked at, {len(bad)} with something in them that must not be given out')
    return 1 if bad else 0

if __name__ == '__main__': sys.exit(main(sys.argv[1]))
