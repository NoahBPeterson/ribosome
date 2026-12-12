# Compare two flora packages resource by resource (mkpkg.py's and the C++ build's, src/flora): python3 compare.py A B
# Models: same sections, triangles and vertex counts; positions and UVs within 1e-4, packed directions within 1;
# textures by their mean and largest difference. Everything else byte for byte.
import os, sys, struct
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, '..', 'rig'))
import dbpf, rw4

def load(p):
    f = open(p, 'rb'); return {(e[0], e[1], e[2]): dbpf.read(f, e) for e in dbpf.index(p)}

def model(a, b):
    A, B = rw4.sections(a), rw4.sections(b)
    if [s['tc'] for s in A] != [s['tc'] for s in B]: return 'sections differ'
    vb = next(i for i, s in enumerate(A) if s['tc'] == 0x20005); ib = next(i for i, s in enumerate(A) if s['tc'] == 0x20007)
    va, vbb = A[struct.unpack_from('<I', A[vb]['body'], 24)[0]]['body'], B[struct.unpack_from('<I', B[vb]['body'], 24)[0]]['body']
    ia, ibb = A[struct.unpack_from('<I', A[ib]['body'], 24)[0]]['body'], B[struct.unpack_from('<I', B[ib]['body'], 24)[0]]['body']
    if len(va) != len(vbb): return 'vertices %d vs %d' % (len(va) // 28, len(vbb) // 28)
    if ia != ibb: return 'triangles differ'
    worst = 0; dirs = 0
    for o in range(0, len(va), 28):
        fa = struct.unpack_from('<3f', va, o) + struct.unpack_from('<2f', va, o + 20)
        fb = struct.unpack_from('<3f', vbb, o) + struct.unpack_from('<2f', vbb, o + 20)
        worst = max(worst, max(abs(x - y) for x, y in zip(fa, fb)))
        dirs = max(dirs, max(abs(x - y) for x, y in zip(va[o + 12:o + 20], vbb[o + 12:o + 20])))
    note = []
    if worst > 1e-4: note.append('positions off by %.2g' % worst)
    if dirs > 1: note.append('directions off by %d' % dirs)
    ra = next((s for s in A if s['tc'] == 0x20003), None)
    if ra:
        ta = A[struct.unpack_from('<I', ra['body'], 28)[0]]['body']; rb = next(s for s in B if s['tc'] == 0x20003)
        tb = B[struct.unpack_from('<I', rb['body'], 28)[0]]['body']
        if len(ta) != len(tb): note.append('texture sizes differ')
        elif ta != tb:
            d = [abs(x - y) for x, y in zip(ta, tb)]; note.append('texture: mean %.2f, at most %d' % (sum(d) / len(d), max(d)))
    tree = [s for s in A if s['tc'] == 0x80003][0]['body'] == [s for s in B if s['tc'] == 0x80003][0]['body']
    if not tree and not note: note.append('picking tree differs')
    return '; '.join(note) or 'same'

A, B = load(sys.argv[1]), load(sys.argv[2])
print('only in the first:', [k for k in A if k not in B][:10], 'only in the second:', [k for k in B if k not in A][:10])
from collections import Counter
c = Counter()
for k in A:
    if k not in B: continue
    if A[k] == B[k]: c['identical'] += 1; continue
    r = model(A[k], B[k]) if k[0] == 0x2f4e681b else 'differs (%d vs %d bytes)' % (len(A[k]), len(B[k]))
    c[r.split(':')[0] if r.startswith('texture') else r] += 1
    if not r.startswith('texture') and r != 'same': print('%08x!%08x.%08x: %s' % (k[1], k[2], k[0], r))
print(dict(c))
