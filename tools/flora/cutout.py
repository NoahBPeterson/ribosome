# Flat flora parts (leaves, petals) are quads whose shape is their texture's alpha. The editor draws parts opaque, so
# cut the shape into the geometry: each triangle is subdivided on a grid in UV space and only the cells inside the
# alpha mask are kept (positions, normals, tangents interpolated).
import struct
import numpy as np

def dxt5_alpha(b, w, h):
    a = np.zeros((h, w), np.uint8); o = 0
    for by in range(0, h, 4):
        for bx in range(0, w, 4):
            a0, a1 = b[o], b[o + 1]; bits = int.from_bytes(b[o + 2:o + 8], 'little')
            if a0 > a1: al = [a0, a1] + [((7 - i) * a0 + i * a1) // 7 for i in range(1, 7)]
            else: al = [a0, a1] + [((5 - i) * a0 + i * a1) // 5 for i in range(1, 5)] + [0, 255]
            for i in range(16):
                y, x = divmod(i, 4); a[by + y, bx + x] = al[(bits >> (3 * i)) & 7]
            o += 16
    return a

def mask_of(rw4mod, tex):
    """The alpha of a part texture (.rw4 holding one DXT5 raster), or None when it has no cut-out."""
    S = rw4mod.sections(tex); r = next(s for s in S if s['tc'] == 0x20003)
    if bytes(r['body'][:4]) != b'DXT5': return None
    w, h = struct.unpack_from('<HH', r['body'], 12)
    a = dxt5_alpha(bytes(S[struct.unpack_from('<I', r['body'], 28)[0]]['body']), w, h)
    clear = (a < 128).mean()
    return a if 0.05 < clear < 0.95 else None

def cut(verts, tris, mask, n=40, flipv=False):
    """verts [(pos, normal, tangent, uv)] -> new verts, tris keeping the mask's opaque cells."""
    h, w = mask.shape
    P = np.array([v[0] for v in verts]); N = np.array([v[1] for v in verts]); T = np.array([v[2] for v in verts]); U = np.array([v[3] for v in verts])
    out_v = []; out_t = []
    def inside(uv):
        u, v = uv; x = min(w - 1, max(0, int(u * w))); y = min(h - 1, max(0, int((1 - v if flipv else v) * h)))
        return mask[y, x] >= 128
    for a, b, c in tris:
        # barycentric grid over the triangle: n subdivisions per edge
        idx = {}
        def vert(i, j):
            if (i, j) not in idx:
                l1, l2 = i / n, j / n; l0 = 1 - l1 - l2
                p = l0 * P[a] + l1 * P[b] + l2 * P[c]; nn = l0 * N[a] + l1 * N[b] + l2 * N[c]; tt = l0 * T[a] + l1 * T[b] + l2 * T[c]
                uv = l0 * U[a] + l1 * U[b] + l2 * U[c]
                nn = nn / max(np.linalg.norm(nn), 1e-6)
                idx[(i, j)] = len(out_v); out_v.append((tuple(p), tuple(nn), tuple(tt), tuple(uv)))
            return idx[(i, j)]
        def keep(cells):
            uv = sum((1 - i / n - j / n) * U[a] + (i / n) * U[b] + (j / n) * U[c] for i, j in cells) / 3
            return inside(uv)
        for i in range(n):
            for j in range(n - i):
                t1 = ((i, j), (i + 1, j), (i, j + 1))
                if keep(t1): out_t.append(tuple(vert(*q) for q in t1))
                if i + j < n - 1:
                    t2 = ((i + 1, j), (i + 1, j + 1), (i, j + 1))
                    if keep(t2): out_t.append(tuple(vert(*q) for q in t2))
    return out_v, out_t
