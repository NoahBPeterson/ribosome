# A creature's runtime data (type 0x0f43029a, magic 0xabb455b7; Spore 0x004bf430 reads it) and the skeleton the
# bake skins it to (SP::cSkinObject::BuildSkeleton, 0x004ca6e0): one bone per block, plus one for each limb block
# flagged 2; each bone runs from a parent node (joint) to a child node.
import struct

def rle(d, o, size):
    out = bytearray(); fill = 0; buf = b''; i = 0
    while len(out) < size:
        if i >= len(buf):
            n = struct.unpack_from('<H', d, o)[0]; o += 2
            buf = d[o:o + n]; o += n; i = 0
        b = buf[i]
        if b == 0xFE:
            i += 1; c = buf[i]
            if c: out += bytes([fill]) * c
            else: out.append(0xFE); fill = 0xFE
        else:
            out.append(b); fill = b
        i += 1
    return bytes(out), o

def parse(d):
    magic, version = struct.unpack_from('<II', d, 0)
    assert magic == 0xabb455b7, hex(magic)
    o = 8
    if version >= 10: ne, nv, nf, nb = struct.unpack_from('<4I', d, o); o += 16
    else: ne, nv, nf = struct.unpack_from('<3I', d, o); nb = 0; o += 12
    payload, o = rle(d, o, 0x80)
    blocks = []
    for i in range(ne):
        r = d[o + i * 0x8c:o + (i + 1) * 0x8c]
        idx, node, parent, sym, flags = struct.unpack_from('<hhhhH', r, 0)
        sub, btype = r[0xa], r[0xb]
        rot = struct.unpack_from('<9f', r, 0x30)
        tr = struct.unpack_from('<3f', r, 0x54)
        jl = struct.unpack_from('<f', r, 0x70)[0]
        blocks.append(dict(index=idx, node=node, parent=parent, sym=sym, flags=flags, submesh=sub, type=btype,
                           rot=rot, tr=tr, joint=jl, raw=r))
    return version, blocks

def mul(m, v):  # row-major 3x3 times a vector, as cSPMatrix3 rotates (checked against the mesh below)
    return tuple(m[3 * r] * v[0] + m[3 * r + 1] * v[1] + m[3 * r + 2] * v[2] for r in range(3))

def skeleton(blocks, transpose=False):
    n = len(blocks)
    i = 0
    while i < n and blocks[i]['type'] == 5: i += 1
    nspine = i
    extra = 0
    while i < n and blocks[i]['type'] == 3:
        if nspine and blocks[i]['flags'] & 2: extra += 1
        i += 1
    limb_end = i
    nnodes = blocks[-1]['node'] + 1
    nodeblock = [-1] * nnodes
    for k, b in enumerate(blocks):
        if b['flags'] & 2: nodeblock[b['node'] - 1] = k
        nodeblock[b['node']] = k
    nodes = [None] * nnodes
    for k in range(nnodes):
        bi = nodeblock[k]; b = blocks[bi]
        if b['type'] == 5:
            if k == 0 or k == nspine: nodes[k] = b['tr']
            else:
                nx = blocks[bi + 1]['tr']; nodes[k] = tuple((b['tr'][j] + nx[j]) / 2 for j in range(3))
        elif b['type'] == 3 and k == b['node']:
            m = b['rot']
            if transpose: m = (m[0], m[3], m[6], m[1], m[4], m[7], m[2], m[5], m[8])
            p = mul(m, (0, -b['joint'], 0)); nodes[k] = tuple(p[j] + b['tr'][j] for j in range(3))
        else:
            nodes[k] = b['tr']
    bones = [None] * (n + extra)
    i = 0
    for i in range(nspine): bones[i] = (i, i + 1)
    i = nspine
    while i < n and blocks[i]['type'] == 3:
        b = blocks[i]
        par = b['node'] - 1 if b['flags'] & 2 else blocks[b['parent']]['node']
        bones[i] = (par, b['node']); i += 1
    while i < n:
        b = blocks[i]
        if nspine:
            par = bones[b['parent']][0] if b['parent'] < nspine // 2 else bones[b['parent']][1]
        elif b['flags'] & 2: par = b['node'] - 1
        else: par = blocks[b['parent']]['node']
        bones[i] = (par, b['node']); i += 1
    k = 0
    if nspine:
        for i in range(nspine, limb_end):
            if blocks[i]['flags'] & 2:
                bones[n + k] = (bones[blocks[i]['parent']][1], blocks[i]['node'] - 1); k += 1
    return nspine, nodes, bones

# ---- the whole record, to take apart and put together again ----
def take(d):
    """{head, payload, blocks: [{raw, tags: [(4 bytes, byte)], channels: [(u32, float, float)]}], flags, bones}"""
    magic, version = struct.unpack_from('<II', d, 0)
    ne, nv, nf = struct.unpack_from('<3I', d, 8); nb = struct.unpack_from('<I', d, 20)[0] if version >= 10 else 0
    payload, o = rle(d, 24 if version >= 10 else 20, 0x80)
    raws = [d[o + i * 0x8c:o + (i + 1) * 0x8c] for i in range(ne)]; o += ne * 0x8c
    val = [d[o + 4 * i:o + 4 * i + 4] for i in range(nv)]; o += 4 * nv
    vb = list(d[o:o + nv]); o += nv
    sc = struct.unpack_from('<%dI' % nf, d, o); f0 = struct.unpack_from('<%df' % nf, d, o + 4 * nf)
    f1 = struct.unpack_from('<%df' % nf, d, o + 8 * nf); o += 12 * nf
    flags, = struct.unpack_from('<I', d, o); o += 4
    blocks = []
    for r in raws:                              # +0xc, +0xe: where the block's tags and channels start; +0x10, +0x11: counts
        a, c, na, nc = struct.unpack_from('<HHBB', r, 0xc)
        blocks.append(dict(raw=bytearray(r), tags=list(zip(val, vb))[a:a + na], channels=list(zip(sc, f0, f1))[c:c + nc]))
    return dict(payload=payload, blocks=blocks, flags=flags, bones=d[o:])

def put(k):
    """The reverse of take: numbers every block's tags and channels again."""
    from parts import pack
    a = c = 0; tags = []; ch = []; raws = []
    for b in k['blocks']:
        r = bytearray(b['raw']); struct.pack_into('<HHBB', r, 0xc, a, c, len(b['tags']), len(b['channels']))
        tags += b['tags']; ch += b['channels']; a = len(tags); c = len(ch); raws.append(bytes(r))
    out = struct.pack('<6I', 0xabb455b7, 10, len(raws), len(tags), len(ch), len(k['bones']) // 0x38) + pack(k['payload']) + b''.join(raws)
    out += b''.join(t for t, _ in tags) + bytes(x for _, x in tags)
    for j, f in enumerate('Iff'): out += struct.pack('<%d%s' % (len(ch), f), *[x[j] for x in ch])
    return out + struct.pack('<I', k['flags']) + k['bones']

def drop(k, i):
    """Take out part block i (its node goes with it; everything after is numbered one lower)."""
    node, = struct.unpack_from('<h', k['blocks'][i]['raw'], 2); sub = k['blocks'][i]['raw'][10]; del k['blocks'][i]
    for n, b in enumerate(k['blocks']):
        v = list(struct.unpack_from('<4h', b['raw'], 0)); v[0] = n
        if v[1] > node: v[1] -= 1
        v[2] -= v[2] > i; v[3] = -1 if v[3] == i else v[3] - (v[3] > i)
        struct.pack_into('<4h', b['raw'], 0, *v)
        if sub and b['raw'][10] > sub: b['raw'][10] -= 1           # which of the model's parts this block is
