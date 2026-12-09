# How badly a rig deforms: skin a baked model (gmdl) with every bone palette captured in game (bones.bin) and measure
# how far each triangle edge stretches or shrinks from its rest length. Needs numpy (Blender's python has it).
#   python stretch.py model.gmdl bones.bin [more bones.bin ...]
# Prints the score (the share of edges, over all poses, more than 30% off their rest length), the worst poses, and
# which bones own the edges that go wrong most often. Also the cracks: how far apart copies of one point (a vertex stored
# once per texture seam) drift, which edge lengths can't show.
import sys, os, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from gmdl import parse

def load(gpath):
    ibs, vbs, ms = parse(open(gpath, 'rb').read())
    mi = max(range(len(ms)), key=lambda m: vbs[ms[m][1]][1] if any(us == 2 for _, _, us, _ in vbs[ms[m][1]][0]) else -1)
    f, cnt, st, vd = vbs[ms[mi][1]]; el = {us: off for off, t, us, ix in f if ix == 0}
    V = np.frombuffer(vd, np.uint8).reshape(cnt, st)
    pos = np.frombuffer(V[:, 0:12].tobytes(), np.float32).reshape(cnt, 3).astype(np.float64)
    bi = V[:, el[2]:el[2] + 4].astype(int) // 3; bw = V[:, el[1]:el[1] + 4] / 255.0
    tris = np.array(ibs[ms[mi][0]]).reshape(-1, 3)
    return pos, bi, bw, tris

def poses(bpath, nb):
    d = np.fromfile(bpath, np.uint8); rec = 8 + 4096; n = len(d) // rec
    C = d[:n * rec].reshape(n, rec)[:, 8:].copy().view(np.float32).reshape(n, 256, 4).astype(np.float64)
    C = C[np.abs(C[:, 1:1 + 3 * nb, :3]).reshape(n, -1).max(1) < 4]
    M = C[:, 1:1 + 3 * nb].reshape(len(C), nb, 3, 4)
    _, keep = np.unique(np.round(M.reshape(len(M), -1), 3), axis=0, return_index=True)
    return M[np.sort(keep)]

def skin(pos, bi, bw, M):
    P = np.zeros_like(pos)
    for j in range(4):
        m = M[bi[:, j]]; P += bw[:, j:j + 1] * (np.einsum('nij,nj->ni', m[:, :, :3], pos) + m[:, :, 3])
    return P

def measure(gpath, bpaths, limit=0.3):
    pos, bi, bw, tris = load(gpath); nb = int(bi.max()) + 1
    E = np.unique(np.sort(np.concatenate([tris[:, [0, 1]], tris[:, [1, 2]], tris[:, [2, 0]]]), axis=1), axis=0)
    rest = np.linalg.norm(pos[E[:, 0]] - pos[E[:, 1]], axis=1); E = E[rest > 1e-6]; rest = rest[rest > 1e-6]
    M = np.concatenate([poses(b, nb) for b in bpaths])
    _, first, same = np.unique(np.round(pos / np.ptp(pos, axis=0).max() * 1e5).astype(np.int64), axis=0, return_index=True, return_inverse=True)
    twin = first[same.ravel()]; crack = []
    bad_edges = np.zeros(len(E)); per_pose = []; used = np.unique(bi[bw > 0])
    for r in range(len(M)):
        P = skin(pos, bi, bw, M[r])
        dets = np.linalg.det(M[r][used, :, :3]); det = dets[0]
        if not 0.05 < det < 20 or np.abs(dets / det - 1).max() > 0.5: continue                        # not a pose of this creature (another draw's record)
        s = det ** (1 / 3)                                      # the creature's scale
        crack.append(np.linalg.norm(P - P[twin], axis=1).max() / s)
        ratio = np.linalg.norm(P[E[:, 0]] - P[E[:, 1]], axis=1) / rest / s
        bad = np.abs(np.log(ratio)) > np.log(1 + limit)
        bad_edges += bad; per_pose.append((bad.mean(), float(np.abs(np.log(ratio)).max())))
    per_pose = np.array(per_pose)
    owner = bi[np.arange(len(bi)), bw.argmax(1)]
    by_bone = np.zeros(nb)
    np.add.at(by_bone, owner[E[:, 0]], bad_edges / 2); np.add.at(by_bone, owner[E[:, 1]], bad_edges / 2)
    return dict(poses=len(per_pose), edges=len(E), score=float(per_pose[:, 0].mean()), per_pose=per_pose, crack=np.array(crack),
                by_bone=by_bone / max(bad_edges.sum(), 1))

if __name__ == '__main__':
    r = measure(sys.argv[1], sys.argv[2:])
    pp = r['per_pose']
    print("%d poses, %d edges" % (r['poses'], r['edges']))
    print("score: %.3f%% of edges are more than 30%% off their rest length (worst pose %.2f%%, median pose %.3f%%)" %
          (100 * r['score'], 100 * pp[:, 0].max(), 100 * np.median(pp[:, 0])))
    print("worst poses:", ", ".join("#%d %.2f%%" % (i, 100 * pp[i, 0]) for i in np.argsort(-pp[:, 0])[:6]))
    print("cracks: widest %.4f, mean of each pose's widest %.4f" % (r['crack'].max(), r['crack'].mean()))
    top = np.argsort(-r['by_bone'])[:8]
    print("where:", ", ".join("bone %d %.0f%%" % (b, 100 * r['by_bone'][b]) for b in top if r['by_bone'][b] > 0.005))
