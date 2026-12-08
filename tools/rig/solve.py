# Solve a creature's skeleton from captured bone palettes (bones.bin, Ribosome's [debug] bone_capture).
# Each record holds the bone matrices (3 float4 rows each, from register `base`) that move the bind-pose model to
# the drawn pose. Two bones joined at a joint send it to the same place in every record: for each pair the point
# c minimising sum |(M_a - M_b) [c,1]|^2 is their joint, and the fit's error says whether they are joined. The
# joints of the best-fitting pairs make a tree (a minimum spanning tree over the errors), rooted at bone 0.
# A joint must also lie near the vertices its two bones move (from the model, model.gmdl): bones that hardly move
# against each other give fits that are exact but meaningless, far from both.
#   blender -b -P tools/rig/solve.py -- bones.bin bones base out.txt model.gmdl
# Writes Skeleton's text (src/core/gltf.h): one bone a line, "index parent x y z" (nan: unknown).
import os, sys, json, struct, numpy as np
argv = sys.argv[sys.argv.index("--") + 1:]
path, NB, base, out, gmdl = argv[0], int(argv[1]), int(argv[2]), argv[3], argv[4]
def parse(d):
    o = [0]
    def u():
        v = struct.unpack_from('<I', d, o[0])[0]; o[0] += 4; return v
    def ub():
        v = struct.unpack_from('>I', d, o[0])[0]; o[0] += 4; return v
    u(); refs = ub(); o[0] += refs * 12; meshes = u(); o[0] += 28
    ibs = []
    for _ in range(u()):
        prim, cnt, bits, by = u(), u(), u(), u(); ibs.append(None); o[0] += by
    fmts = []
    for _ in range(u()):
        f = []
        for _ in range(u()):
            s_, off, t, m, us, ix, rw = struct.unpack_from('<HHBBBBI', d, o[0]); o[0] += 12; f.append((off, t, us, ix))
        fmts.append(f)
    vbs = []
    for _ in range(u()):
        fm, cnt, by = u(), u(), u(); vbs.append((fmts[fm], cnt, by // cnt, d[o[0]:o[0] + by])); o[0] += by
    ms = [(u(), u()) for _ in range(meshes)]
    return ibs, vbs, ms
gd = open(gmdl, 'rb').read(); ibs, vbs, ms = parse(gd)
f, cnt, st, vd = vbs[ms[0][1]]; el = {us: (off, t) for off, t, us, ix in f if ix == 0}
V = np.frombuffer(vd, np.uint8).reshape(cnt, st)
pos = np.frombuffer(V[:, 0:12].tobytes(), np.float32).reshape(cnt, 3).astype(np.float64)
bi = V[:, el[2][0]:el[2][0] + 4] // 3; bw = V[:, el[1][0]:el[1][0] + 4]
verts = [pos[((bi == k) & (bw > 60)).any(1)] for k in range(NB)]
size = np.linalg.norm(pos.max(0) - pos.min(0))
def near(c, a, b):
    vs = [v for v in (verts[a], verts[b]) if len(v)]
    if not vs: return 0.0
    return min(np.linalg.norm(v - c, axis=1).min() for v in vs)
d = np.fromfile(path, np.uint8)
rec = 8 + 256 * 16; n = len(d) // rec
C = d[:n * rec].reshape(n, rec)[:, 8:].copy().view(np.float32).reshape(n, 256, 4).astype(np.float64)
M = np.stack([C[:, base + 3 * k:base + 3 * k + 3, :] for k in range(NB)], 1)  # n, NB, 3, 4
# drop records that aren't bone matrices (now and then a draw of the same size holds other numbers): a bone moves the
# creature's vertices by no more than its size, and scales them by no more than a few times
sane = (np.abs(M[:, :, :, :3]).max((1, 2, 3)) < 4) & (np.abs(M[:, :, :, 3] - M[:, :1, :, 3]).max((1, 2)) < 4 * size)
print("records with other numbers, dropped:", int((~sane).sum()))
M = M[sane]; n = len(M)
# drop duplicate records (the same pose drawn twice, e.g. for shadows)
flat = M.reshape(n, -1)
_, keep = np.unique(np.round(flat, 4), axis=0, return_index=True)
M = M[np.sort(keep)]
print("records", n, "distinct poses", len(M))
# remove each record's shared rigid motion (the creature's place in the world) so the numbers stay small:
# express every bone relative to bone 0's matrix of that record
def inv34(m):
    R = m[:, :, :3]; t = m[:, :, 3]
    Ri = np.transpose(R, (0, 2, 1))
    return np.concatenate([Ri, -np.einsum('nij,nj->ni', Ri, t)[:, :, None]], 2)
def mul34(a, b):
    R = np.einsum('nij,njk->nik', a[:, :, :3], b[:, :, :3])
    t = np.einsum('nij,nj->ni', a[:, :, :3], b[:, :, 3]) + a[:, :, 3]
    return np.concatenate([R, t[:, :, None]], 2)
W0 = inv34(M[:, 0])
L = np.stack([mul34(W0, M[:, k]) for k in range(NB)], 1)
err = np.full((NB, NB), np.inf); joint = np.zeros((NB, NB, 3))
for a in range(NB):
    for b in range(a + 1, NB):
        D = L[:, a] - L[:, b]                     # n,3,4
        A = D[:, :, :3].reshape(-1, 3); y = -D[:, :, 3].reshape(-1)
        sv = np.linalg.svd(A, compute_uv=False)
        if sv[-1] < 1e-3 * max(sv[0], 1e-9) or sv[0] < 1e-6:
            continue                              # no relative rotation: the joint can't be told
        c, *_ = np.linalg.lstsq(A, y, rcond=None)
        r = np.sqrt(np.mean((A @ c - y) ** 2))
        dist = near(c, a, b)
        if dist > float(os.environ.get("NEAR", 0.08)) * size:   # NEAR: looser when the model is not the one drawn
            continue                              # far from both bones' skin: not their joint
        err[a, b] = err[b, a] = r + 0.05 * dist; joint[a, b] = joint[b, a] = c
# minimum spanning tree (Prim), from the bone joined to the most others (bone 0 can be the creature's place in the
# world rather than a body part, joined to nothing)
root = int(np.argmax(np.isfinite(err).sum(1)))
parent = [-1] * NB; inside = {root}
while len(inside) < NB:
    best = None
    for a in inside:
        for b in range(NB):
            if b in inside or not np.isfinite(err[a, b]): continue
            if best is None or err[a, b] < best[0]: best = (err[a, b], a, b)
    if best is None:
        rest = [b for b in range(NB) if b not in inside]
        print("unattached (joined to no attached bone; left as roots):", rest)
        for b in rest: parent[b] = -1; inside.add(b)
        break
    _, a, b = best; parent[b] = a; inside.add(b)
heads = [None] * NB
for b in range(NB):
    heads[b] = joint[parent[b], b].tolist() if parent[b] >= 0 and np.isfinite(err[parent[b], b]) else None
errs = [float(err[parent[b], b]) if parent[b] >= 0 else 0.0 for b in range(NB)]
fit = [e for b, e in enumerate(errs) if parent[b] >= 0]
print("root bone %d; joint fit error: median %.5f, max %.5f" % (root, np.median(fit), max(fit)))
with open(out, "w") as f:
    f.write("# solved from %d draws (%d distinct poses); joint fit error median %.5f\n" % (n, len(M), float(np.median(fit))))
    for b in range(NB):
        h = heads[b] or [float("nan")] * 3
        f.write("%d %d %.6f %.6f %.6f\n" % (b, parent[b], *h))
print("wrote", out)
