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
