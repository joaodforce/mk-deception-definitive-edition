#!/usr/bin/env python3
"""What stands between the camera and the fighters? Muted and without a window, in every arena:
  python3 tools/clear_view.py            the fighters are led round the edge
  python3 tools/clear_view.py fights     two computer players, four pairs
  ... [arena...]                         only these
MKD_CLEAR=0 switches the fading off, to see what it does. Says for each arena how often at least 3 and 9 of 18 lines from the camera to the fighters are
blocked, and by which part, with its worst tick. Pictures: the same line with --run TICK --shot FILE."""
import collections, concurrent.futures, os, subprocess, sys
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
DA = 'acidbath canvastraining cruins dragonfly drum_arena icepalace lavashrine losttomb molochlair portal sb_center shang_palace shangentrance ship temple'
args = sys.argv[1:]; fights = args[:1] == ['fights']; args = args[fights:]
arenas = args or [l.split()[0] for l in open('tools/same.txt') if l.strip()] + ['da_' + a for a in DA.split()]
PAIRS = [(0, 12), (23, 41), (5, 9), (17, 3)] if fights else [(0, 12)]
env = dict(os.environ, SDL_AUDIODRIVER='dummy', MKD_BLOCKED='10', **({} if fights else {'MKD_ROUND': '1'}))
def run(job):
    arena, (a, b) = job
    line = ['nice', './scorpion', '--fight', f'#{a}', f'#{b}', '--arena', f'data/{arena}.ssf', '--run', '5000' if fights else '15000', '--size', '320x180', '--shot', os.devnull] + (['--cpu', '3'] if fights else [])
    return arena, a, subprocess.run(line, env=env, capture_output=True, text=True, errors='replace').stdout
total = {}; why = collections.defaultdict(dict)
with concurrent.futures.ThreadPoolExecutor(4) as pool:
    for arena, who, out in pool.map(run, [(a, p) for a in arenas for p in PAIRS]):
        c = total.setdefault(arena, [0, 0, 0]); seen = []; before = None; rests = 0
        for l in out.splitlines():
            w = l.split()
            if w[:1] == ['by']: seen.append(w)
            elif w[:1] == ['blocked']:
                tick, lines, eye = int(w[1]), int(w[2]), [float(x) for x in w[12:15]]
                rests = rests + 1 if before and sum(abs(p - q) for p, q in zip(eye, before)) < 0.15 else 0; before = eye
                if tick >= 200 and w[4] == '0' and (fights or rests >= 2):      # the usual camera; led round, only once it has arrived
                    c[0] += 1; c[1] += lines >= 3; c[2] += lines >= 9
                    for s in seen:
                        e = why[arena].setdefault((s[5], s[10]), [0, 0, 0]); n = int(s[11]); e[0] += 1
                        if n > e[1]: e[1:] = [n, f'{who} at {tick}']
                seen = []
for arena, c in total.items():
    n = max(c[0], 1)
    print(f'{arena:18}{c[0]:6} seen {100 * c[1] / n:5.1f}% partly {100 * c[2] / n:5.1f}% half | ' + '; '.join(f'{k[0]} {k[1]} x{e[0]}, worst {e[1]}, fighter {e[2]}' for k, e in sorted(why[arena].items(), key=lambda x: -x[1][0])[:4]))
