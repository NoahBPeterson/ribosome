# Spore's RenderWare 4 models (.rw4, type 0x2f4e681b), as the editors' parts use them: rebuild a part's model around
# new geometry, keeping a template's material, texture and layout.
#
# A file is a header, sections (each: position, size, alignment, type index, type code; a table of them at +0x30),
# then a buffer-data area (+0x44, size +0x4c, also at +0x12c and +0x130) holding the raw blobs (type 0x10030).
# A simple rigid part (e.g. 40606000!6a6d84cc) has:
#   0x80005 bounding box: min (3 floats), a word, max (3 floats), a word
#   0x80003 the picking tree: bounding box (32 bytes), a type word, a depth word, triangle count, 0, vertex count,
#           then absolute file offsets of the triangles, the vertices, the node block and a per-triangle nibble block.
#           Vertices are 16 bytes (xyz, 0), triangles 16 (three indices, 0), then 4 bits a triangle, then the node
#           block {nodes, node count, triangle count, 0} and a bounding box. A tree with no nodes is one leaf with
#           every triangle (as the null part 9f679b05 has).
#   0x20004 vertex description: position float3, normal ubyte4, tangent ubyte4, uv float2 (28 bytes)
#   0x20005 vertex buffer: description, -, base vertex, count, flags, stride, data blob (section numbers)
#   0x20007 index buffer: -, start, count, usage, format (0x65: 16-bit), primitive (4: triangles), data blob
#   0x20009 mesh: -, primitive, index buffer, triangle count, buffers, first index, index count, first vertex,
#           vertex count, vertex buffer
#   0x2000b compiled material, 0x2001a mesh-to-material link, 0x20003 texture (its data a blob)
import struct

def sections(d):
    n, = struct.unpack_from('<I', d, 0x20); table, = struct.unpack_from('<I', d, 0x30); buf, = struct.unpack_from('<I', d, 0x44)
    out = []
    for i in range(n):
        pos, z, size, align, ti, tc = struct.unpack_from('<6I', d, table + i * 24)
        start = buf + pos if tc == 0x10030 else pos
        out.append(dict(pos=pos, z=z, size=size, align=align, ti=ti, tc=tc, body=bytearray(d[start:start + size])))
    return out

def pack_dir(v):
    return bytes(max(0, min(255, int(round(c * 127.5 + 127.5)))) for c in v) + b'\0'

def bbox(points):
    lo = [min(p[k] for p in points) for k in range(3)]; hi = [max(p[k] for p in points) for k in range(3)]
    return lo, hi

def kdtree(pts, tris, leaf=8):
    """The picking tree over triangles, as the shipped parts have it: nodes in pre-order, each
    (parent, axis, left count, left index, right count, right index, left max, right min) where a child is a leaf
    (its triangle count and first triangle) or (-1, node index); the triangles reordered leaf by leaf.
    -> (triangle order, nodes)."""
    cen = [[sum(pts[i][k] for i in t) / 3 for k in range(3)] for t in tris]
    order = []; nodes = []
    def lo_hi(ids, ax):
        vals = [pts[i][ax] for t in ids for i in tris[t]]
        return (min(vals), max(vals)) if vals else (0.0, 0.0)
    def child(ids, parent):
        if len(ids) <= leaf:
            start = len(order); order.extend(ids); return (len(ids), start)
        return (-1, build(ids, parent))
    def build(ids, parent):
        me = len(nodes); nodes.append(None)
        if len(ids) <= leaf:                      # a root over few triangles: everything left, nothing right
            ax = 0; L, R = ids, []
        else:
            ext = [max(cen[t][k] for t in ids) - min(cen[t][k] for t in ids) for k in range(3)]
            ax = ext.index(max(ext)); ids = sorted(ids, key=lambda t: cen[t][ax]); h = len(ids) // 2; L, R = ids[:h], ids[h:]
        lmax = lo_hi(L, ax)[1] if L else lo_hi(ids, ax)[0]
        lc = child(L, me) if L else (0, len(order))
        rmin = lo_hi(R, ax)[0] if R else lo_hi(ids, ax)[1]
        rc = child(R, me) if R else (0, len(order))
        nodes[me] = (parent, ax, lc[0], lc[1], rc[0], rc[1], lmax, rmin)
        return me
    build(list(range(len(tris))), 0)
    return order, nodes

def part(template, verts, tris, texture=None):
    """verts: [(pos, normal, tangent, uv)], tris: [(a, b, c)] -> a new .rw4 with the template's material and, unless
    texture (another .rw4 holding one texture: a raster 0x20003 and its blob) is given, its texture."""
    d = bytes(template); S = sections(d)
    find = lambda tc: next(i for i, s in enumerate(S) if s['tc'] == tc)
    if texture:
        T2 = sections(texture); r2 = next(s for s in T2 if s['tc'] == 0x20003)
        ir = find(0x20003); blob = struct.unpack_from('<I', S[ir]['body'], 28)[0]
        body = bytearray(r2['body']); struct.pack_into('<I', body, 28, blob)
        S[ir]['body'] = body; S[blob]['body'] = bytearray(T2[struct.unpack_from('<I', r2['body'], 28)[0]]['body'])
    ivb, iib, imesh, ibox, itree = find(0x20005), find(0x20007), find(0x20009), find(0x80005), find(0x80003)
    vblob = struct.unpack_from('<I', S[ivb]['body'], 24)[0]; iblob = struct.unpack_from('<I', S[iib]['body'], 24)[0]
    pts = [v[0] for v in verts]; lo, hi = bbox(pts)
    # blobs
    S[vblob]['body'] = bytearray(b''.join(struct.pack('<3f', *p) + pack_dir(n) + pack_dir(t) + struct.pack('<2f', uv[0], -uv[1])
                                          for p, n, t, uv in verts))
    S[iblob]['body'] = bytearray(struct.pack('<%dH' % (3 * len(tris)), *[i for t in tris for i in t]))
    # buffers and mesh
    b = S[ivb]['body']; struct.pack_into('<I', b, 12, len(verts))
    b = S[iib]['body']; struct.pack_into('<I', b, 8, 3 * len(tris))
    b = S[imesh]['body']; struct.pack_into('<I', b, 12, len(tris)); struct.pack_into('<I', b, 24, 3 * len(tris)); struct.pack_into('<I', b, 32, len(verts))
    b = S[ibox]['body']; struct.pack_into('<3f', b, 0, *lo); struct.pack_into('<3f', b, 16, *hi)
    # the picking tree is laid out once positions are known
    nt = len(tris); nv = len(verts)
    torder, tnodes = kdtree(pts, tris) if nt else ([], [])
    tree_len = 0x50 + 16 * nv + 16 * nt + ((nt + 1) // 2 + 15) // 16 * 16 + 16 + 32 + 32 * len(tnodes)
    S[itree]['body'] = bytearray(tree_len)
    # layout: sections in their old order of position, then the table, then the blobs
    order = sorted((i for i, s in enumerate(S) if s['tc'] != 0x10030), key=lambda i: S[i]['pos'])
    first = min(S[i]['pos'] for i in order)
    out = bytearray(d[:first]); pos = first
    for i in order:
        a = max(S[i]['align'], 1); pos = (pos + a - 1) // a * a
        out += bytes(pos - len(out)); S[i]['pos'] = pos; out += S[i]['body']; pos += len(S[i]['body'])
    table = (pos + 3) // 4 * 4; out += bytes(table - len(out))
    out += bytes(24 * len(S))
    buf = len(out); bpos = 0
    for i in sorted((i for i, s in enumerate(S) if s['tc'] == 0x10030), key=lambda i: S[i]['pos']):
        a = max(S[i]['align'], 1); bpos = (bpos + a - 1) // a * a
        out += bytes(buf + bpos - len(out)); S[i]['pos'] = bpos; out += S[i]['body']; bpos += len(S[i]['body'])
    for i, s in enumerate(S):
        s['size'] = len(s['body'])
        struct.pack_into('<6I', out, table + i * 24, s['pos'], s['z'], s['size'], s['align'], s['ti'], s['tc'])
    struct.pack_into('<I', out, 0x30, table); struct.pack_into('<I', out, 0x44, buf); struct.pack_into('<I', out, 0x4c, len(out) - buf)
    struct.pack_into('<I', out, 0x12c, buf); struct.pack_into('<I', out, 0x130, buf)
    # the picking tree, now that it has a place
    t0 = S[itree]['pos']; t = bytearray(tree_len)
    box = struct.pack('<3fI3fI', *lo, 0, *hi, 0)
    vp = t0 + 0x50; tp = vp + 16 * nv; np_ = tp + 16 * nt; nodes = np_ + ((nt + 1) // 2 + 15) // 16 * 16
    t[0:32] = box
    struct.pack_into('<9I', t, 32, 0x00d59208, 0xa if tnodes else 2, nt, 0, nv, tp, vp, nodes, np_)
    o = 0x50
    for p in pts: struct.pack_into('<3fI', t, o, *p, 0); o += 16
    for k in torder: struct.pack_into('<4I', t, o, *tris[k], 0); o += 16
    t[o:o + (nodes - np_)] = b'\xff' * (nodes - np_); o = nodes - t0
    # the node block: where the nodes are (the section's position + their offset from this block, as shipped), count
    struct.pack_into('<4I', t, o, t0 + 48 if tnodes else 0, len(tnodes), nt, 0); t[o + 16:o + 48] = box
    for k, n in enumerate(tnodes): struct.pack_into('<6i2f', t, o + 48 + 32 * k, *n)
    out[t0:t0 + tree_len] = t
    return bytes(out)

def check(d):
    """Re-read a file: its sections' types and sizes, the counts its buffers claim."""
    S = sections(d)
    return [(hex(s['tc']), s['size']) for s in S]
