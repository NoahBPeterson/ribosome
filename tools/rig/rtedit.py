# Reshape a creature's runtime skeleton (type 0x0f43029a) to a model's joints.
#   python rtedit.py base.rt targets.json out.rt
# targets.json: {"spine": [[x,y,z] x 17 ...], "limbs": {"17": [x,y,z], ...}, "parts": {"29": [x,y,z], ...}}
# Spine blocks take their new places; a limb block (type 3) takes its new place, and its length ("joint") and
# orientation turn to reach its child (the next limb block, or the part that hangs from it); parts (type 2) without a
# target move with the block they hang from.
import sys, os, struct, json, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import runtime

def rot_between(a, b):
    a = a / np.linalg.norm(a); b = b / np.linalg.norm(b)
    v = np.cross(a, b); c = float(np.dot(a, b))
    if np.linalg.norm(v) < 1e-9: return np.eye(3) if c > 0 else -np.eye(3)
    vx = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + vx + vx @ vx * (1 / (1 + c))

def edit(d, T):
    d = bytearray(d)
    o = 8 + 16; _, o = runtime.rle(bytes(d), o, 0x80)
    _, blocks = runtime.parse(bytes(d))
    new = {}
    for k, p in enumerate(T.get('spine', [])): new[k] = np.array(p, float)
    for k, p in T.get('limbs', {}).items(): new[int(k)] = np.array(p, float)
    for k, p in T.get('parts', {}).items(): new[int(k)] = np.array(p, float)
    old = {k: np.array(b['tr']) for k, b in enumerate(blocks)}
    # parts without a target keep their offset from their parent block
    for k, b in enumerate(blocks):
        if k not in new and b['type'] == 2 and b['parent'] in new:
            new[k] = new[b['parent']] + (old[k] - old[b['parent']])
    for k, p in new.items():
        struct.pack_into('<3f', d, o + k * 0x8c + 0x54, *p)
    # limbs: point at the child (the limb block or part whose parent this is)
    for k, b in enumerate(blocks):
        if b['type'] != 3: continue
        kids = [j for j, c in enumerate(blocks) if c['parent'] == k and c['type'] in (2, 3)]
        if not kids: continue
        j = kids[0]
        cur = np.array(struct.unpack_from('<9f', d, o + k * 0x8c + 0x30)).reshape(3, 3)
        dir_old = runtime.mul(tuple(cur.ravel()), (0, -1, 0))
        tgt = new.get(j, old[j]) - new.get(k, old[k])
        L = float(np.linalg.norm(tgt))
        Rn = rot_between(np.array(dir_old), tgt) @ cur
        struct.pack_into('<9f', d, o + k * 0x8c + 0x30, *Rn.ravel())
        struct.pack_into('<f', d, o + k * 0x8c + 0x70, L)
        print("limb %d -> %d: length %.3f -> %.3f" % (k, j, b['joint'], L))
    return bytes(d)

if __name__ == '__main__':
    base, tj, out = sys.argv[1:4]
    d = edit(open(base, 'rb').read(), json.load(open(tj)))
    _, b = runtime.parse(d)
    ns, nodes, bones = runtime.skeleton(b)
    for k, n in enumerate(nodes): print("node %2d" % k, tuple(round(x, 3) for x in n))
    open(out, 'wb').write(d)
