"""How a finishing move flows, from what the game writes with MKD_MOTION=file: where the joints jump, where a body stands still, where feet slide.
   python tools/motion.py FILE... ; needs numpy"""
import sys, numpy as np
BONES = 17; HANDS = (15, 16); FEET = (9, 10); HIPS = 0
def load(path):
    out = []
    for line in open(path):
        w = line.split(); n = 6 + 2 * (2 + 3 * BONES)
        if len(w) != n: continue
        out.append((int(w[0]), [float(x) for x in w[1:6]], [(w[6 + i * 53], float(w[7 + i * 53]), np.array(w[8 + i * 53:59 + i * 53], float).reshape(BONES, 3)) for i in (0, 1)]))
    return out
def body(rows, who):
    p = np.array([r[2][who][2] for r in rows]); names = [r[2][who][0] for r in rows]; frames = np.array([r[2][who][1] for r in rows])
    return p, names, frames
def shape(p):            # the pose alone: seen from the hips
    return p - p[:, HIPS:HIPS + 1]
def study(rows, who=0):
    p, names, frames = body(rows, who); q = shape(p); v = np.diff(p, axis=0); u = np.diff(q, axis=0)
    a = np.linalg.norm(np.diff(u, axis=0), axis=2).max(1)          # how suddenly the fastest-changing joint changes
    move = np.linalg.norm(v, axis=2).mean(1)
    cam = np.array([r[1][:3] for r in rows]); cut = np.r_[False, np.linalg.norm(np.diff(cam, axis=0), axis=1) > 0.35]
    joins = [i for i in range(1, len(names)) if names[i] != names[i - 1] or abs(frames[i] - frames[i - 1]) > 4]
    still = []; i = 0; slow = move < 0.0025
    while i < len(slow):
        j = i
        while j < len(slow) and slow[j]: j += 1
        if j - i >= 12: still.append((i, j - i))
        i = max(j, i + 1)
    foot = p[:, FEET, :]; low = foot[:, :, 1] - foot[:, :, 1].min(); slide = np.linalg.norm(np.diff(foot[:, :, [0, 2]], axis=0), axis=2) * (low[1:] < 0.05)
    return dict(p=p, q=q, sudden=a, move=move, cut=cut, joins=joins, still=still, slide=slide, names=names, frames=frames)
if __name__ == '__main__':
    for path in sys.argv[1:]:
        rows = load(path)
        if len(rows) < 100: print(path, 'nothing'); continue
        s = study(rows); a = s['sudden']; top = [int(i) + 1 for i in np.argsort(a)[::-1][:60]]; seen = []
        for i in top:
            if all(abs(i - k) > 6 for k in seen): seen.append(i)
        print(path.split('/')[-1], len(rows), 'ticks; jumps', ' '.join(f"{i}{'c' if s['cut'][max(0, i - 2):i + 3].any() else ''}:{100 * a[i - 1]:.0f}cm" for i in seen[:6]), '; still', s['still'][:8], '; joins', [(i, s['names'][i][:14], round(float(s['frames'][i]))) for i in s['joins'][:14]])
