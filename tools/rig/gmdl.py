# A baked creature model (Spore's .gmdl, type 0x00e6bce5): index buffers, vertex buffers with their element formats, meshes.
# parse(bytes) -> (index buffers, vertex buffers (elements [(offset, type, usage, usage index)], count, stride, data), meshes [(ib, vb)])
import struct,sys,collections
def parse(d):
    o=[0]
    def u(): v=struct.unpack_from('<I',d,o[0])[0]; o[0]+=4; return v
    def ub(): v=struct.unpack_from('>I',d,o[0])[0]; o[0]+=4; return v
    u(); refs=ub(); o[0]+=refs*12; meshes=u(); o[0]+=28
    ibs=[]
    for _ in range(u()):
        prim,cnt,bits,by=u(),u(),u(),u(); ibs.append(struct.unpack_from('<%d%s'%(cnt,'H' if bits==16 else 'I'),d,o[0])); o[0]+=by
    fmts=[]
    for _ in range(u()):
        f=[]
        for _ in range(u()):
            s,off,t,m,us,ix,rw=struct.unpack_from('<HHBBBBI',d,o[0]); o[0]+=12; f.append((off,t,us,ix))
        fmts.append(f)
    vbs=[]
    for _ in range(u()):
        fm,cnt,by=u(),u(),u(); vbs.append((fmts[fm],cnt,by//cnt,d[o[0]:o[0]+by])); o[0]+=by
    ms=[(u(),u()) for _ in range(meshes)]
    return ibs,vbs,ms

# ---- the parts at the end of a baked creature's model: one record per rigid part (eyes, mouth, feet), in the order of
# the skeleton's part blocks. Each starts with the part's rest pose (the inverse: local = scale * R * p + t, R the
# block's rotation), then at +116 its rig's key (instance, type, group), at +132 its count of bones, then 160 bytes a bone.
HEAD, BONE = 136, 160
def part_records(d):
    """[(offset, length, rig instance, bones)]"""
    out = []; o = 0
    while True:
        o = d.find(struct.pack('<II', 0x2f4e681b, 0x41606100), o)
        if o < 0: return out
        at = o - 4 - 116; n, = struct.unpack_from('<I', d, at + 132)
        if struct.unpack_from('<I', d, at + 128)[0] == 1 and n < 64:
            out.append((at, HEAD + BONE * n, struct.unpack_from('<I', d, o - 4)[0], n))
        o += 8

def set_part(d, at, rot, pos):
    """Set a part record's rest pose from its block's rotation (9 floats, rows) and place."""
    s, = struct.unpack_from('<f', d, at + 16)
    t = [-s * sum(rot[3 * r + c] * pos[c] for c in range(3)) for r in range(3)]
    struct.pack_into('<3f', d, at + 4, *t)
    struct.pack_into('<9f', d, at + 20, *[rot[3 * r + c] for c in range(3) for r in range(3)])
