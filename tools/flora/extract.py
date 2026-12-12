# Cut the flora editor's rigid parts (leaves, fruit, caps, roots) out of the plants Maxis baked: each shipped plant
# (Spore_Content.package, group 40666200) has its part list (1a99b06b), its skeleton (0f43029a, one bone per block) and
# its baked model (40667100, one skinned mesh). A rigid block's vertices are the ones bound to its bone; moved into the
# block's frame (local = R (p - t) / scale) they are the part's own geometry. For each part, the copy with the most
# triangles wins. Writes parts.pkl: {part instance: (vertices [(pos, normal, tangent)], triangles, source plant)}.
import os, sys, struct, pickle
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
# the data: extracted from the game, so kept out of git (README.md)
DATA = os.environ.get('FLORA_DATA') or os.path.join(HERE, '..', '..', 'work', 'flora')
sys.path.insert(0, os.path.join(HERE, '..', 'rig'))
import dbpf, gmdl, runtime, parts
D = os.path.expanduser('~/Library/Application Support/CrossOver/Bottles/Steam/drive_c/Program Files (x86)/Steam/steamapps/common/Spore/Data')
pkg = os.path.join(D, 'Spore_Content.package'); f = open(pkg, 'rb')
res = {}
for e in dbpf.index(pkg):
    if (e[1] == 0x40666200 and e[0] in (0x1a99b06b, 0x0f43029a)) or (e[1] == 0x40667100 and e[0] == 0x00e6bce5):
        res[(e[2], e[0])] = e
    if e[1] == 0x406b6200 and e[0] in (0x1a99b06b, 0x0f43029a, 0x00e6bce5):   # the palette's prebuilt assemblies (roots)
        res.setdefault((e[2], e[0]), e)
plants = sorted({i for i, t in res if t == 0x1a99b06b and (i, 0x0f43029a) in res and (i, 0x00e6bce5) in res})
best = {}
def unpack(b): return (b.astype(float) - 127.5) / 127.5
for inst in plants:
    try:
        _, ps = parts.parse(dbpf.read(f, res[(inst, 0x1a99b06b)]))
        _, bl = runtime.parse(dbpf.read(f, res[(inst, 0x0f43029a)]))
        ibs, vbs, ms = gmdl.parse(dbpf.read(f, res[(inst, 0x00e6bce5)]))
    except Exception as x:
        print('skip %08x: %s' % (inst, x)); continue
    P = [(struct.unpack_from('<II', p, 0), struct.unpack_from('<f', p, 0x10)[0], np.array(struct.unpack_from('<3f', p, 0x14))) for p in ps]
    for ib, vb in ms:
        fmt, cnt, st, vd = vbs[vb]; el = {us: off for off, t, us, ix in fmt if ix == 0}
        if 2 not in el: continue
        V = np.frombuffer(vd, np.uint8).reshape(cnt, st)
        pos = np.frombuffer(V[:, 0:12].tobytes(), np.float32).reshape(cnt, 3).astype(float)
        nrm = unpack(V[:, el[3]:el[3] + 3]); uvs = np.frombuffer(V[:, el[5]:el[5] + 8].tobytes(), np.float32).reshape(cnt, 2).astype(float); tan = unpack(V[:, el[6]:el[6] + 3]) if 6 in el else np.tile([1.0, 0, 0], (cnt, 1))
        bi = V[:, el[2]:el[2] + 4].astype(int); bw = V[:, el[1]:el[1] + 4] / 255.0
        dom = bi[np.arange(cnt), bw.argmax(1)] // 3
        tris = np.array(ibs[ib]).reshape(-1, 3)
        for k, b in enumerate(bl):
            if b['type'] != 2: continue                      # rigid blocks only (limbs are skinned by the editor)
            t = np.array(b['tr']); R = np.array(b['rot']).reshape(3, 3)
            j = min(range(len(P)), key=lambda j: np.sum((P[j][2] - t) ** 2))
            if np.sum((P[j][2] - t) ** 2) > 1e-4: continue
            group, part = P[j][0]; scale = P[j][1] or 1.0
            if group != 0x40666000: continue
            sel = dom == k
            keep = sel[tris].all(1)
            if not keep.any(): continue
            idx = np.where(sel)[0]; remap = -np.ones(cnt, int); remap[idx] = np.arange(len(idx))
            T = remap[tris[keep]]
            lp = (pos[idx] - t) @ R.T / scale; ln = nrm[idx] @ R.T; lt = tan[idx] @ R.T
            if part not in best or len(T) > len(best[part][1]):
                u = uvs[idx]; u = (u - u.min(0)) / np.maximum(u.max(0) - u.min(0), 1e-6)   # the part's own layout, out of the atlas
                best[part] = ([(tuple(lp[q]), tuple(ln[q]), tuple(lt[q]), tuple(u[q])) for q in range(len(idx))], [tuple(x) for x in T], inst)
pickle.dump(best, open(os.path.join(DATA, 'parts.pkl'), 'wb'))
print(len(plants), 'plants;', len(best), 'parts:', sorted((len(v[1]) for v in best.values()), reverse=True)[:20], '... triangles each')
