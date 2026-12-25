#!/usr/bin/env python3
"""Quan Chi's leg fatality, from Mortal Kombat 4's movement to Deception's bones: writes src/leg_beat_moves.h.

    python3 tools/leg_beat.py ANI_F088.AP0 ANI_F088.AP1      (the PlayStation disc's files for Quan Chi's fatalities)

A clip there is 72 bytes a frame: the hips' place (three 16.16 numbers) and fifteen joints, each with its turns about x, y and z in 11, 11 and 10 bits.
Its axes are x to the left, y down and z to the back; Deception's are x to the left, y up and z to the front. The two skeletons rest differently, so
the turns can't be copied: every limb is given the direction it had, with its hinge (knee or elbow) turned the same way."""
import math, os, struct, sys

HIM, HIS, LOOP = 0x1A4, 0x1A8, 0x1A5        # his part, the victim's, and the blows that go on
JOINTS = {4: (None, (0, -1.173, 0)), 1: (4, (0, -.117, 0)), 3: (1, (0, 0, 0)), 2: (3, (0, -.539, .086)),
          5: (3, (.247, -.32, .095)), 7: (5, (-.031, -.316, .01)), 9: (7, (.017, -.252, -.003)),
          6: (3, (-.247, -.32, .095)), 8: (6, (.031, -.316, .01)), 10: (8, (-.017, -.252, -.003)),
          11: (4, (.09, .201, -.009)), 13: (11, (-.028, -.467, .023)), 15: (13, (.07, -.497, .027)),
          12: (4, (-.09, .201, -.009)), 14: (12, (.028, -.467, .023)), 16: (14, (-.07, -.497, .027))}
BONES = [0, 3, 6, 9, 13, 16, 12, 15, 20, 22, 24, 14, 17, 21, 23, 25, 1, 4, 7, 2, 5, 8]
PARENT = {3: 0, 6: 3, 9: 6, 13: 9, 16: 13, 12: 9, 15: 12, 20: 15, 22: 20, 24: 22, 14: 9, 17: 14, 21: 17, 23: 21, 25: 23, 1: 0, 4: 1, 7: 4, 2: 0, 5: 2, 8: 5}
SEVERED = 118

add = lambda a, b, k=1: [x + k * y for x, y in zip(a, b)]
dot = lambda a, b: sum(x * y for x, y in zip(a, b))
cross = lambda a, b: [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
unit = lambda a: [x / (math.sqrt(dot(a, a)) or 1) for x in a]
flip = lambda v: [v[0], -v[1], -v[2]]                      # their axes to ours
mul = lambda a, b: [[dot(r, c) for c in zip(*b)] for r in a]
turn = lambda m, v: [dot(r, v) for r in m]
column = lambda m, i: [r[i] for r in m]
columns = lambda x, y, z: [list(r) for r in zip(x, y, z)]


def angles(x, y, z, hips):
    (a, b, c), (d, e, f) = [[g(-v * math.pi / 2048) for v in (x, y, z)] for g in (math.cos, math.sin)]
    X, Y, Z = [[1, 0, 0], [0, a, -d], [0, d, a]], [[b, 0, e], [0, 1, 0], [-e, 0, b]], [[c, -f, 0], [f, c, 0], [0, 0, 1]]
    return mul(mul(X, Y), Z) if hips else mul(mul(Z, Y), X)


def clips(table, data):
    table, data, at, found = open(table, 'rb').read()[0x200:], open(data, 'rb').read(), 0, {}
    for i in range(0, len(table) - 3, 4):
        n, size = struct.unpack_from('<2H', table, i)
        if n == 0xFFFF: break
        found[n] = data[at:at + size]; at += size
    return found


def pose(b):
    """where the joints are, and how they are turned, in our axes"""
    root = [v / 65536 for v in struct.unpack_from('<3i', b)]; words = struct.unpack_from('<15I', b, 12); P, R = {}, {}
    for j, (p, o) in JOINTS.items():
        w = words[j - 2] if j > 1 else 0; r = angles((w & 2047) * 2, (w >> 11 & 2047) * 2, (w >> 22) * 4, j == 4)
        P[j] = add(o, root) if p is None else add(P[p], turn(R[p], o)); R[j] = r if p is None else mul(R[p], r)
    return {j: flip(v) for j, v in P.items()}, R


def ours(m): return [[m[i][k] * (1 if (i == 0) == (k == 0) else -1) for k in range(3)] for i in range(3)]      # a turn in their axes, in ours
def frame(axis, along, near, other):
    """the turn that takes `axis` to `along`, and `other` as near as it can to `near`"""
    def basis(a, b): a = unit(a); b = unit(add(b, a, -dot(a, b))); return columns(a, b, cross(a, b))
    return mul(basis(along, near), [list(r) for r in zip(*basis(axis, other))])


def quat(m):
    t = [1 + m[0][0] - m[1][1] - m[2][2], 1 - m[0][0] + m[1][1] - m[2][2], 1 - m[0][0] - m[1][1] + m[2][2], 1 + m[0][0] + m[1][1] + m[2][2]]
    i = t.index(max(t)); s = 2 * math.sqrt(t[i])
    if i == 3: q = [(m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s, s / 4]
    elif i == 0: q = [s / 4, (m[0][1] + m[1][0]) / s, (m[0][2] + m[2][0]) / s, (m[2][1] - m[1][2]) / s]
    elif i == 1: q = [(m[0][1] + m[1][0]) / s, s / 4, (m[1][2] + m[2][1]) / s, (m[0][2] - m[2][0]) / s]
    else: q = [(m[0][2] + m[2][0]) / s, (m[1][2] + m[2][1]) / s, s / 4, (m[1][0] - m[0][1]) / s]
    return [-v for v in q] if q[3] < 0 else q


def matrix(q):
    x, y, z, w = q
    return [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
            [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]


def between(a, b, k):
    p, q = quat(a), quat(b); s = 1 if dot(p, q) >= 0 else -1
    return matrix(unit([x * (1 - k) + s * y * k for x, y in zip(p, q)]))


back = lambda m: [list(r) for r in zip(*m)]
smooth = lambda x: (lambda v: v * v * (3 - 2 * v))(max(0, min(1, x)))


def convert(b, shaft):
    P, R = pose(b); R = {j: ours(m) for j, m in R.items()}; W = {0: R[4], 9: R[3], 16: R[2]}
    W[3], W[6], W[13] = between(W[0], W[9], 1 / 3), between(W[0], W[9], 2 / 3), between(W[9], W[16], 0.5)
    for side, clavicle, upper, lower, twist, hand, s, e, h in (1, 12, 15, 20, 22, 24, 5, 7, 9), (-1, 14, 17, 21, 23, 25, 6, 8, 10):
        rest, u, f = [side, 0, 0], unit(add(P[e], P[s], -1)), unit(add(P[h], P[e], -1)); bend = cross(u, f); much = smooth((math.sqrt(dot(bend, bend)) - 0.25) / 0.5)
        hinge = unit(add([v * (1 - much) for v in unit(column(R[e], 0))], unit(bend), much)); mine = [0, -side, 0]
        W[upper], W[lower] = frame(rest, u, hinge, mine), frame(rest, f, hinge, mine)
        lift = side * 0.12 * math.asin(max(-1, min(1, dot(u, column(W[9], 1))))); W[clavicle] = mul(W[9], matrix([0, 0, math.sin(lift), math.cos(lift)]))
        fingers = column(R[h], 1); W[hand] = frame([0, 0, 1], column(R[h], 2), [side * v for v in fingers], [1, 0, 0])
        q = quat(mul(back(W[lower]), W[hand])); a = math.atan2(q[0], q[3]) / 2; W[twist] = mul(W[lower], matrix([math.sin(a), 0, 0, math.cos(a)]))
    for thigh, shin, foot, h, k, a in (1, 4, 7, 11, 13, 15), (2, 5, 8, 12, 14, 16):
        hinge = [-v for v in column(R[k], 0)]
        W[thigh], W[shin] = frame([0, -1, 0], add(P[k], P[h], -1), hinge, [1, 0, 0]), frame([0, -1, 0], add(P[a], P[k], -1), hinge, [1, 0, 0])
        W[foot] = columns(cross(column(R[a], 2), column(R[a], 1)), column(R[a], 2), column(R[a], 1))
    hips = [(x + y) / 2 for x, y in zip(P[11], P[12])]
    return hips + P[15] + P[16] + shaft(P, R), [quat(W[i] if i == 0 else mul(back(W[PARENT[i]]), W[i])) for i in BONES], W, P


def leg(P): return unit(add(P[14], P[16], -1))


def main():
    found = clips(*sys.argv[1:3]); cut = lambda n: [found[n][i:i + 72] for i in range(0, len(found[n]), 72)]
    his = [pose(b)[0] for b in cut(HIS)]; out = []
    def shaft(i):
        def at(P, R):              # held by both fists, thumbs to the knee
            own, k = unit(add(column(R[9], 2), column(R[10], 2))), smooth((i - SEVERED) / 6)
            return unit(add([v * (1 - k) for v in leg(his[min(i, SEVERED)])], own, k))
        return at
    for name, clip, first in ('HIM', HIM, 0), ('HIS', HIS, 0), ('BLOW', LOOP, 252):
        rows = []
        for i, b in enumerate(cut(clip)):
            place, quats, _, _ = convert(b, shaft(i + first))
            rows.append([round(v * 4096) for v in place] + [round(v * 32767) for q in quats for v in q[:3]])
        out.append((name, rows))
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'leg_beat_moves.h')
    with open(here, 'w') as f:
        f.write('/* Made by tools/leg_beat.py from Mortal Kombat 4\'s Quan Chi. A row is a frame: the hips, the left ankle and the right one (4096 is a metre), which way\n   the torn leg points from his hands, and then x, y and z of each bone\'s quaternion, whose w is never negative. */\n')
        f.write('enum { MOVED = %d, ROW = %d, SEVERED = %d };\nstatic const unsigned char moved[MOVED] = {%s};\nstatic const signed char moved_by[MOVED] = {%s};      /* the bone before it */\n' % (len(BONES), 12 + 3 * len(BONES), SEVERED, ', '.join(map(str, BONES)), ', '.join(str(PARENT.get(b, -1)) for b in BONES)))
        for name, rows in out:
            f.write('static const short %s[%d][ROW] = {\n' % (name.lower() + '_frames', len(rows)))
            for r in rows: f.write('{' + ','.join(map(str, r)) + '},\n')
            f.write('};\n')
    print({n: len(r) for n, r in out}, os.path.getsize(here))


if __name__ == '__main__': main()
