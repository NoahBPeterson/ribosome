# Build flora.package (into work/flora/; Ribosome builds its own in the game, src/flora/flora_build.cpp): the flora parts' property lists, with the models the game lacks
# replaced by ones it has. Muscle parts (branches, trunks) take the creature editor's limb model; the root takes the
# null part's.
import os, sys, struct, pickle
HERE = os.path.dirname(os.path.abspath(__file__))
# the data: extracted from the game, so kept out of git (README.md)
DATA = os.environ.get('FLORA_DATA') or os.path.join(HERE, '..', '..', 'work', 'flora')
sys.path.insert(0, os.path.join(HERE, '..', 'rig')); sys.path.insert(0, HERE)
import dbpf, prop, rw4, cutout, gen, shade
def cube(h=0.25):
    V = []; T = []
    for ax in range(3):
        for sgn in (1, -1):
            n = [0, 0, 0]; n[ax] = sgn; u = [0, 0, 0]; u[(ax + 1) % 3] = 1; w = [0, 0, 0]; w[(ax + 2) % 3] = 1
            base = len(V)
            for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                p = [n[k] * h + u[k] * a * h + w[k] * b * h for k in range(3)]
                V.append((tuple(p), tuple(n), tuple(u), ((a + 1) / 2, (b + 1) / 2)))
            T += [(base, base + 1, base + 2), (base, base + 2, base + 3)] if sgn > 0 else [(base, base + 2, base + 1), (base, base + 3, base + 2)]
    return rw4.part(open(os.path.join(DATA, 't_6a6d84cc.rw4'), 'rb').read(), V, T)
CUBE = cube()
GEOM = pickle.load(open(os.path.join(DATA, 'parts.pkl'), 'rb'))   # extract.py: geometry cut from Maxis's baked plants
TEMPLATE = open(os.path.join(DATA, 't_6a6d84cc.rw4'), 'rb').read()
def make_model(inst, L):
    verts, tris, _ = GEOM[inst]
    import numpy as np
    P = np.array([v[0] for v in verts]); lo, hi = P.min(0), P.max(0); ax = np.argsort(hi - lo)[::-1][:2]
    uv = (P[:, ax] - lo[ax]) / np.maximum(hi[ax] - lo[ax], 1e-6)
    V = [(v[0], v[1], v[2], (float(v[3][0]), float(v[3][1]))) for q, v in enumerate(verts)]   # baked UVs, normalised
    tex = None
    for q in (0x02424655, 0x02424656, 0x02424657):
        k = int(L[q][0].split('!')[1].split('.')[0], 16) if q in L else None
        if k in LODS: tex = LODS[k]; break
    for q in (0x02424655, 0x02424656, 0x02424657):          # a texture with a cut-out shapes a flat part
        k = int(L[q][0].split('!')[1].split('.')[0], 16) if q in L else None
        m = cutout.mask_of(rw4, LODS[k]) if k in LODS else None
        Pc = P - P.mean(0); ext = np.linalg.svd(Pc, compute_uv=False) if len(P) > 2 else np.array([1, 1, 1])
        flat = ext[-1] < 0.08 * ext[0]                       # a flat part: its shape is the cut-out
        if m is not None and flat:
            V, tris = cutout.cut(V, tris, m); break
    if len(V) > 65000: V, tris = V[:0], []
    key = lambda q: int(L[q][0].split('!')[1].split('.')[0], 16) if q in L else None
    shaded = shade.texture(LODS[key(0x02424656)], LODS[key(0x02424657)]) if key(0x02424656) in LODS and key(0x02424657) in LODS and not os.environ.get('FLORA_NOTEX') else None
    counts['textured'] = counts.get('textured', 0) + (shaded is not None)
    return rw4.part(TEMPLATE, V, tris, texture=shaded)
LODS = pickle.load(open(os.path.join(DATA, 'lods.pkl'), 'rb'))
got = pickle.load(open(os.path.join(DATA, 'floraparts.pkl'), 'rb'))
have = pickle.load(open(os.path.join(DATA, 'have.pkl'), 'rb'))
# TEST: parts whose model becomes a shipped plant's baked model (does the editor draw a .gmdl?)
TEST = {}
TPL_KEY = (0xa4f8d254, 0x2f4e681b, 0x406a2100)  # a shipped flora leaf LOD
ALLTEST = False; MOUTHTEST = False; BAKED = (0x6f9bbc38, 0x2f4e681b, 0x40606000)  # test: the one flora leaf model that shipped
EYE = (0x6676e396, 0x2f4e681b, 0x40606000)
ROOTKEY = (0xf10a0002, 0x2f4e681b, 0x40606000)
LIMB = (0x8e027904, 0x2f4e681b, 0x40606000); NULL = (0x9f679b05, 0x2f4e681b, 0x40606000)
def setkey(b, pid, key):
    tag = struct.pack('>IHH', pid, 0x20, 0)
    at = b.find(tag); assert at > 0
    b[at + 8:at + 20] = struct.pack('<III', *key)
BYNAME = {}
for _k, _v in GEOM.items():
    _n = dict((q, v) for q, t_, v in prop.parse(got[_k])).get(0x00b2ccca, ['?'])[0]; BYNAME[_n] = (_v[0], _v[1])
items = []; counts = {}
def leaf():
    # test shape: a flat two-sided leaf, 1 long (+y), 0.5 wide
    P = [(0, 0, 0), (0.25, 0.35, 0), (0, 1, 0), (-0.25, 0.35, 0)]
    V = [(p, (0, 0, 1), (1, 0, 0), (p[0] + 0.5, p[1])) for p in P] + [(p, (0, 0, -1), (1, 0, 0), (p[0] + 0.5, p[1])) for p in P]
    T = [(0, 1, 2), (0, 2, 3), (4, 6, 5), (4, 7, 6)]
    return rw4.part(open(os.path.join(DATA, 't_6a6d84cc.rw4'), 'rb').read(), V, T)
LEAF = leaf()
for inst, raw in got.items():
    L = dict((p, v) for p, t, v in prop.parse(raw))
    model = L.get(0x00f9efbb, [None])[0]
    if not model: continue
    g, rest = model.split('!'); i, t = rest.split('.')
    if (int(t, 16), int(g, 16), int(i, 16)) in have: continue
    name = L.get(0x00b2ccca, ['?'])[0]
    kind = 'muscle' if 0x105f54ff in L else 'root' if name == 'fe_root_dummy' else 'test' if (inst in TEST or ALLTEST) else None
    if not kind:
        # a rigid part (leaf, fruit, cap): a model at the key it already names
        if inst in GEOM and name != 'fe_root_dummy':
            items.append((int(t, 16), int(g, 16), int(i, 16), make_model(inst, L))); counts["maxis"] = counts.get('maxis', 0) + 1; continue
        if name in gen.SEGMENTS:   # trunk segments carry limb connectors but no muscle: make them limbs like fe_muscle_04
            mine = dict(prop.entries(raw)); E = prop.entries(got[0xe6b1310a])
            E = [(q, mine.get(q, r)) if q in (0x00b2ccca, 0x3061e2b3, 0x3061e2b8, 0x02424655, 0x02424656, 0x02424657) else (q, r) for q, r in E]
            b = bytearray(prop.build(E)); setkey(b, 0x00f9efbb, LIMB)
            items.append((0x00b1b104, 0x40666000, inst, bytes(b))); counts['limb'] = counts.get('limb', 0) + 1; continue
        made = gen.make(name, L, BYNAME)
        if made:
            items.append((int(t, 16), int(g, 16), int(i, 16), rw4.part(TEMPLATE, *made))); counts['made'] = counts.get('made', 0) + 1; continue
        items.append((int(t, 16), int(g, 16), int(i, 16), CUBE)); counts['cube'] = counts.get('cube', 0) + 1; continue
        lod = next((int(L[q][0].split('!')[1].split('.')[0], 16) for q in (0x02424655, 0x02424656, 0x02424657)
                    if q in L and int(L[q][0].split('!')[1].split('.')[0], 16) in LODS), None)
        if lod is None: counts['no model'] = counts.get('no model', 0) + 1; continue
        # Maxis shipped the parts' lower-detail models (group 406a2100): the most detailed one becomes the model
        items.append((int(t, 16), int(g, 16), int(i, 16), LODS[lod])); counts['model'] = counts.get('model', 0) + 1
        if MOUTHTEST:  # the mouth's own part file, with our model
            mb = bytearray(open(os.path.join(DATA, 'mouth.prop'), 'rb').read()); setkey(mb, 0x00f9efbb, TPL_KEY)
            items.append((0x00b1b104, 0x40666000, inst, bytes(mb)))
        continue
    b = bytearray(raw); setkey(b, 0x00f9efbb, TEST.get(inst, BAKED if ALLTEST and kind == 'test' else ROOTKEY if kind == 'root' else LIMB))
    items.append((0x00b1b104, 0x40666000, inst, bytes(b))); counts[kind] = counts.get(kind, 0) + 1
out = DATA   # the reference build, to compare with Ribosome's (src/flora; compare.py)
# a new plant: just the root, the part every other one grows from (the editor's own template fails to load)
items.append((0x2f4e681b, 0x40606000, ROOTKEY[0], rw4.part(TEMPLATE, *gen.dome())))   # the root's base
# a start plant of each size (the model's type): small, medium, large; each with its name record
start = open(os.path.join(DATA, 'start.438f6347'), 'rb').read()
assert b'<modeltype>0xbcd73e89</modeltype>' in start
# a bigger one with a longer stalk (its length handle's setting, where its end is), as Maxis's plants have
assert b'">0.209074</weight>' in start and b'<position>0,0,2.146149</position>' in start
for inst, mtype, length, end in ((0xf10a0001, b'0xbcd73e89', b'0.209074', b'2.146149'),
                                 (0xf10a0005, b'0xb8669ec9', b'0.355032', b'2.972536'),
                                 (0xf10a0006, b'0x37148141', b'0.5', b'3.922359')):
    items.append((0x438f6347, 0x40666200, inst, start.replace(b'<modeltype>0xbcd73e89<', b'<modeltype>' + mtype + b'<')
                  .replace(b'">0.209074</weight>', b'">' + length + b'</weight>')
                  .replace(b'<position>0,0,2.146149</position>', b'<position>0,0,' + end + b'</position>')))
    name = bytearray(open(os.path.join(DATA, 'start.030bdee3'), 'rb').read()); name[0x14:0x18] = struct.pack('>I', inst)
    items.append((0x030bdee3, 0x40666200, inst, bytes(name)))
def roundtrip():
    d = open(os.path.join(DATA, 't_6a6d84cc.rw4'), 'rb').read(); S = rw4.sections(d)
    vb = next(x for x in S if x['tc'] == 0x20005); ib = next(x for x in S if x['tc'] == 0x20007)
    vbl = S[struct.unpack_from('<I', vb['body'], 24)[0]]['body']; ibl = S[struct.unpack_from('<I', ib['body'], 24)[0]]['body']
    nv = struct.unpack_from('<I', vb['body'], 12)[0]; ni = struct.unpack_from('<I', ib['body'], 8)[0]; V = []
    for k in range(nv):
        o = k * 28; p = struct.unpack_from('<3f', vbl, o); u, v = struct.unpack_from('<2f', vbl, o + 20)
        V.append((p, [(x - 127.5) / 127.5 for x in vbl[o + 12:o + 15]], [(x - 127.5) / 127.5 for x in vbl[o + 16:o + 19]], (u, -v)))
    I = struct.unpack_from('<%dH' % ni, ibl, 0)
    return rw4.part(d, V, [I[k:k + 3] for k in range(0, ni, 3)])
def cube(h=0.25):
    V = []; T = []
    for ax in range(3):
        for sgn in (1, -1):
            n = [0, 0, 0]; n[ax] = sgn; u = [0, 0, 0]; u[(ax + 1) % 3] = 1; w = [0, 0, 0]; w[(ax + 2) % 3] = 1
            base = len(V)
            for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                p = [n[k] * h + u[k] * a * h + w[k] * b * h for k in range(3)]
                V.append((tuple(p), tuple(n), tuple(u), ((a + 1) / 2, (b + 1) / 2)))
            T += [(base, base + 1, base + 2), (base, base + 2, base + 3)] if sgn > 0 else [(base, base + 2, base + 1), (base, base + 3, base + 2)]
    return rw4.part(open(os.path.join(DATA, 't_6a6d84cc.rw4'), 'rb').read(), V, T)

# the editor's setup, with skin effects that exist (Maxis's flora ones, da39af7c fee8b97f 3bb13255, never shipped:
# painting with them leaves the plant invisible); the creature editor's defaults instead
items.append((0x00b1b104, 0x40600100, 0x1c7eca95, open(os.path.join(DATA, 'setup.prop'), 'rb').read()))
items.append((0x00b1b104, 0x40410100, 0xef076725, open(os.path.join(DATA, 'camera.prop'), 'rb').read()))
# the skin-paint effects Maxis's plants and paint themes name, which never shipped
for k, b in pickle.load(open(os.path.join(DATA, 'effects.pkl'), 'rb')).items():
    items.append((0x497767b9, 0xea5118b1, k, b))
# the galaxy screen's Create menu with a button for each size (mkbutton.py; its clicks: init.luau's editor.createButton)
import mkbutton
items.append((0x250fe9a2, 0x40464200, 0x52c07413, mkbutton.build(open(os.path.join(DATA, 'lay_52c07413.spui'), 'rb').read())))
# the paint swatches' colours
for k, b in pickle.load(open(os.path.join(DATA, 'swatches.pkl'), 'rb')).items(): items.append((0x00b1b104, 0x406a0200, k, b))
for k, b in pickle.load(open(os.path.join(DATA, 'swatchpics.pkl'), 'rb')).items(): items.append((0x2f7d0004, 0xf13d3d23, k, b))
# paint mode's tabs and swatch page
for k, b in pickle.load(open(os.path.join(DATA, 'paintpalette.pkl'), 'rb')).items(): items.append(k + (b,))
# the Sporepedia's lists of creations, with plants in them
for k, b in pickle.load(open(os.path.join(DATA, 'filters.pkl'), 'rb')).items(): items.append((0x00b1b104, 0xcc489c6f, k, b))
dbpf.write(os.path.join(out, 'flora.package'), items)
print(counts)
