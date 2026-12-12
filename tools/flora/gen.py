# Geometry for the palette's flora parts that no shipped plant contains (their models never shipped): trunk
# segments as tapered tubes along -y to the part's end connector, the "creature perch" as a cluster of pyramids,
# and borrowed Maxis geometry for the rest. Returns verts [(pos, normal, tangent, uv)], tris.
import math
import numpy as np

def tube(length, r0, r1, sides=12, rings=16, bump=0.0, bulb=0.0):
    V = []; T = []
    for i in range(rings + 1):
        s = i / rings; y = -length * s
        r = r0 + (r1 - r0) * s
        r *= 1 + bump * math.sin(s * math.pi * 7) + bulb * math.exp(-((s - 0.15) / 0.08) ** 2)
        for j in range(sides + 1):
            a = 2 * math.pi * j / sides; c, sn = math.cos(a), math.sin(a)
            V.append(((r * c, y, r * sn), (c, 0.0, sn), (-sn, 0.0, c), (j / sides, s)))
    for i in range(rings):
        for j in range(sides):
            a = i * (sides + 1) + j; b = a + sides + 1
            T += [(a, b, a + 1), (a + 1, b, b + 1)]
    # caps
    for end, y, ny in ((0, 0.0, 1.0), (rings, -length, -1.0)):
        c = len(V); V.append(((0.0, y, 0.0), (0.0, ny, 0.0), (1.0, 0.0, 0.0), (0.5, 0.5)))
        base = end * (sides + 1)
        for j in range(sides):
            T.append((c, base + j + 1, base + j) if ny > 0 else (c, base + j, base + j + 1))
    return V, T

class Rand:
    """A small generator the C++ build shares (src/flora/flora_build.cpp), so the perch is the same in both."""
    def __init__(self, seed): self.s = seed
    def next(self):
        self.s = (self.s * 6364136223846793005 + 1442695040888963407) & 0xffffffffffffffff
        return (self.s >> 11) / 9007199254740992.0
    def uniform(self, a, b): return a + (b - a) * self.next()

def pyramids(n=7, seed=3):
    rng = Rand(seed); V = []; T = []
    for k in range(n):
        ctr = np.array([rng.uniform(-0.6, 0.6) for _ in range(3)]); s = rng.uniform(0.25, 0.45)
        yaw, pitch, roll = rng.uniform(0, 2 * math.pi), rng.uniform(-math.pi / 2, math.pi / 2), rng.uniform(0, 2 * math.pi)
        cy, sy, cp, sp, cr, sr = math.cos(yaw), math.sin(yaw), math.cos(pitch), math.sin(pitch), math.cos(roll), math.sin(roll)
        R = np.array([[cy * cp, cy * sp * sr - sy * cr, cy * sp * cr + sy * sr],
                      [sy * cp, sy * sp * sr + cy * cr, sy * sp * cr - cy * sr],
                      [-sp, cp * sr, cp * cr]])
        pts = [np.array(p) * s for p in ((0, 1.2, 0), (-1, 0, -0.8), (1, 0, -0.8), (0, 0, 1))]
        pts = [ctr + R @ p for p in pts]
        for f in ((0, 1, 2), (0, 2, 3), (0, 3, 1), (1, 3, 2)):
            a, b, c = (pts[q] for q in f); nrm = np.cross(b - a, c - a); nrm /= np.linalg.norm(nrm) or 1
            t = (b - a) / (np.linalg.norm(b - a) or 1); base = len(V)
            for p, uv in zip((a, b, c), ((0, 0), (1, 0), (0.5, 1))): V.append((tuple(p), tuple(nrm), tuple(t), uv))
            T.append((base, base + 1, base + 2))
    return V, T

SEGMENTS = {  # name: (radius at the base, at the tip, bump, bulb)
    '01: 750-1250': (0.28, 0.16, 0.0, 0.25), '02: 700-1500': (0.26, 0.18, 0.0, 0.35), '03: 700-2000': (0.26, 0.2, 0.08, 0.0),
    '01: 70-480': (0.07, 0.06, 0.0, 0.0), '02: 70-440': (0.08, 0.05, 0.04, 0.0), '03: 70-750': (0.08, 0.06, 0.12, 0.0),
    '04: 70-520': (0.09, 0.06, 0.06, 0.2), '05: 70-330': (0.05, 0.05, 0.0, 0.0)}
BORROW = {'canopy 03: 735': 'canopy 01: 355', 'canopy 04: 820': 'canopy 06: 885', 'canopy 07: 300': 'canopy 11: 300',
          'canopy 09: 820': 'canopy 05: 610', 'FE_cap_07a': '01: 195'}

# Parts no palette page or assembly uses (Maxis left them without models): the nearest family's shape, so none is a cube.
FAMILY = {'FE_flat leaf_02': 'flat_01: 200', 'FE_flat leaf_05': 'flat_04: 170', 'FE_leaf_19': '18: 780', 'FE_leaf_33': '34: 480',
          'FE_leaves_deciduous_01a': 'canopy 02: 575', 'FE_leaves_deciduous_02a': 'canopy 05: 610',
          'FE_leaves_palm_01a': '27: 810', 'FE_leaves_palm_02a': '28: 660', 'FE_leaves_palm_03a': '29: 855',
          'FE_leaves_palm_04a': '31: 1000', 'FE_leaves_palm_05a': '35: 540', 'FE_leaves_palm_06a': '26: 830',
          'FE_leaves_palm_08a': '25: 550', 'FE_leaves_stalk_01a': '16: 710'}
TUBES = {'fruit 01': (0.35, 0.14, 0.05, 12, 16, 0.0, 0.6), 'fruit 02': (0.4, 0.12, 0.06, 12, 16, 0.0, 0.8),
         'fruit 03': (0.3, 0.16, 0.08, 12, 16, 0.0, 0.5), 'Vertebra': (0.4, 0.12, 0.12, 12, 16, 0.3, 0.0)}
for _n in ('FE_branch_01a', 'FE_branch_02a', 'FE_branch_04a', 'FE_branch_05a', 'FE_branch_06a', 'FE_branch_07a'):
    TUBES[_n] = (1.0, 0.08, 0.03, 10, 16, 0.1, 0.0)
for _n in ('fe_root_01a', 'fe_root_02a', 'fe_root_03a', 'fe_roots_01', 'fe_roots_02', 'fe_roots_03'):
    TUBES[_n] = (0.8, 0.12, 0.02, 10, 16, 0.2, 0.0)

def make(name, L, by_name):
    """L: the part's properties; by_name: {name: (verts, tris)} of extracted parts. None when nothing fits."""
    if name in SEGMENTS:
        end = L.get(0x3061e2b8, [(0, -1.0, 0)])[0]; r0, r1, bump, bulb = SEGMENTS[name]
        return tube(abs(end[1]) or 1.0, r0, r1, bump=bump, bulb=bulb)
    if name == 'Creature Perch': return pyramids()
    if name in FAMILY and FAMILY[name] in by_name:
        v, t = by_name[FAMILY[name]]; return [x if len(x) == 4 else (*x[:3], (0.5, 0.5)) for x in v], t
    if name in TUBES: return tube(*TUBES[name])
    if name in BORROW and BORROW[name] in by_name:
        v, t = by_name[BORROW[name]]; return [x if len(x) == 4 else (*x[:3], (0.5, 0.5)) for x in v], t
    return None

def dome(r=0.4, h=0.15, sides=24, rings=6):
    """The plant's base: a low dome on the soil, for the root part (limbs grow from it)."""
    V = []; T = []
    for i in range(rings + 1):
        a = (math.pi / 2) * i / rings; rr = r * math.cos(a); y = h * math.sin(a)
        for j in range(sides + 1):
            b = 2 * math.pi * j / sides; c, s = math.cos(b), math.sin(b)
            n = np.array([math.cos(a) * c / r, math.sin(a) / h, math.cos(a) * s / r]); n /= np.linalg.norm(n)
            V.append(((rr * c, y, rr * s), tuple(n), (-s, 0.0, c), (j / sides, i / rings)))
    for i in range(rings):
        for j in range(sides):
            a = i * (sides + 1) + j; b = a + sides + 1
            T += [(a, a + 1, b), (a + 1, b + 1, b)]
    return V, T
