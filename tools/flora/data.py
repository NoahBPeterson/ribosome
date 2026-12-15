# The flora builder's inputs, read from the game's own packages (Spore's Data folder) and changed by recipe: nothing in
# them is shipped with Ribosome. `python3 tools/flora/data.py <Data> [out]` writes them into out (default work/flora),
# in the files mkpkg.py reads, and says which differ from what is there.
#
# Where two packages hold a key, the game's own order decides: PatchData over Spore_Game over the rest.
import os, re, sys, struct, pickle
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'rig')); sys.path.insert(0, HERE)
import dbpf, prop

ORDER = ('PatchData.package', 'Spore_Game.package', 'Spore_Graphics.package', 'Spore_Content.package')

class Game:
    """Every package's index, highest first; get(type, group, instance) -> bytes or None."""
    def __init__(self, data):
        self.data = data; self.idx = []
        for p in ORDER:
            path = os.path.join(data, p)
            self.idx.append((p, open(path, 'rb'), dbpf.index(path)))
        self.keys = {}
        for p, f, ix in self.idx:
            for e in ix: self.keys.setdefault((e[0], e[1], e[2]), (f, e))
    def get(self, t, g, i):
        fe = self.keys.get((t, g, i)); return dbpf.read(*fe) if fe else None
    def each(self, t, g, packages=None):
        """(instance, bytes) of every resource of that type and group, the highest copy, in index order (highest
        package first)."""
        seen = set()
        for p, f, ix in self.idx:
            if packages and p not in packages: continue
            for e in ix:
                if e[0] == t and e[1] == g and e[2] not in seen:
                    seen.add(e[2]); yield e[2], self.get(t, g, e[2])

# the editor's setup (40600100!1c7eca95): Maxis's flora skin effects never shipped (painting with them leaves the plant
# invisible), so the creature editor's; the skin's bounds raised; no coarse skin cell size (0.21 leaves a painted plant
# invisible)
SKIN_EFFECTS = ((0xda39af7c, 0x8ec5176c), (0xfee8b97f, 0xcf48a38f), (0x3bb13255, 0xdd5391a5))
def setup(game):
    b = bytearray(game.get(0x00b1b104, 0x40600100, 0x1c7eca95))
    for old, new in SKIN_EFFECTS:
        o = struct.pack('>I', old); assert b.count(o) == 1; i = b.find(o); b[i:i + 4] = struct.pack('>I', new)
    for pid, val in ((0x2704959d, 24.0), (0x700db77d, 34.0), (0x44c7f29f, -1.9)):
        tag = struct.pack('>IHH', pid, 0x0d, 0); i = b.find(tag); assert i > 0
        struct.pack_into('>f', b, i + 8, val)
    return prop.build([e for e in prop.entries(bytes(b)) if e[0] not in (0x711306cd, 0x711306ce)])

# the editor's camera (40410100!ef076725): how far out it goes, 40 in the game's
def camera(game):
    b = bytearray(game.get(0x00b1b104, 0x40410100, 0xef076725))
    i = b.find(struct.pack('>IHH', 0x00fe2437, 0x0d, 0)); assert i > 0
    struct.pack_into('>f', b, i + 8, 60.0)
    return bytes(b)

# paint mode's tabs name a picture that never shipped (100d976e!29563736): Ribosome's own instead
# (draw_tabs.py; Theme also goes before Base), and the swatch page starts higher, so its 9 rows fit. Keep as in flora_build.cpp.
def paint_palette(game):
    def put(b, pid, typ, raw):
        i = b.find(struct.pack('>IHH', pid, typ, 0)); assert i >= 0; b[i + 8:i + 12] = raw
    out = {}
    for tab, pic, png in ((0x461c192b, 0xf10a0021, 'theme'), (0x496d5ccb, 0xf10a0022, 'base'),
                          (0xcfbfaa99, 0xf10a0023, 'coat'), (0x43aad7d7, 0xf10a0024, 'detail')):
        b = bytearray(game.get(0x00b1b104, 0x406b6e15, tab)); put(b, 0xe6a31466, 0x20, struct.pack('<I', pic))
        if tab == 0x461c192b: put(b, 0x35eeb8b5, 0x0a, struct.pack('>I', 50))
        out[0x00b1b104, 0x406b6e15, tab] = bytes(b)
        out[0x2f7d0004, 0x100d976e, pic] = open(os.path.join(HERE, 'tabs', png + '.png'), 'rb').read()
    b = bytearray(game.get(0x00b1b104, 0x406b0100, 0xe2ba450d)); put(b, 0xb0a1610d, 0x0d, struct.pack('>f', 5.0))
    out[0x00b1b104, 0x406b0100, 0xe2ba450d] = bytes(b)
    return out

# the start plant (40666200!f10a0001): the editor's own template, paintBuddy (de727fa9), renamed and with the same skin
# effects, and a name record (a shipped plant's, 0695f435, with the instance changed)
def start(game):
    t = game.get(0x438f6347, 0x40666200, 0xde727fa9).decode()
    t = t.replace('<name>paintBuddy</name>', '<name>Untitled Plant</name>')
    for old, new in SKIN_EFFECTS: t = t.replace('0x%08x' % old, '0x%08x' % new)
    m = bytearray(game.get(0x030bdee3, 0x40666200, 0x0695f435)); m[0x14:0x18] = bytes.fromhex('f10a0001')
    return t.encode(), bytes(m)

# Maxis's plants and the flora paint themes (406a0200) name skin-effect scripts that never shipped
# (skinpaint_floracoat_turtle): most are the creature's (skinpaint_coat_turtle) and the rest get a near one, each the
# creature script with the plant's name in it. Keep as in flora_build.cpp.
NEAR = dict((
    ('base_auratus', 'base_amphibian'),
    ('base_banded', 'base_stripeslm'),
    ('base_bark', 'base_leather'),
    ('base_morinda', 'base_spotted'),
    ('base_striated', 'base_zebra'),
    ('base_valuegradientlight', 'base_gradient'),
    ('base_vittatum1', 'base_vittatum4'),
    ('base_vittatum2', 'base_vittatum4'),
    ('base_vittatum3', 'base_vittatum4'),
    ('coat_stripesll', 'coat_stripeslm'),
    ('coat_stripesml', 'coat_stripeslm'),
    ('coat_suckers', 'coat_polkadot'),
    ('detail_banded', 'detail_stripeslm'),
    ('detail_giraffe', 'detail_giraffelimbs'),
    ('detail_quilted', 'detail_lateral'),
    ('detail_stripesll', 'detail_stripeslm'),
    ('detail_stripesml', 'detail_stripeslm'),
    ('detail_turtle', 'detail_plateslarge'),
    ('detail_walrus', 'detail_walruslimbs'),
    ('detail_zebra', 'detail_stripeslm'),
))
def name_hash(s):
    h = 0x811c9dc5
    for c in s.lower().encode('latin1'): h = (h * 0x1000193 & 0xffffffff) ^ c
    return h
def effects(game):
    creature = {}; shipped = set()
    for i, b in game.each(0x497767b9, 0xea5118b1):
        shipped.add(i); t = b.decode('latin1'); m = re.findall(r'effect (skinpaint_[^ \t\r\n]*)', t.lower())
        if m: creature.setdefault(m[-1], t)
    out = {}
    for k, b in game.each(0x00b1b104, 0x406a0200, ('PatchData.package', 'Spore_Game.package')):
        n = next((v[0] for q, t, v in prop.parse(b) if q == 0x00b2ccca), '').lower()
        if not n.startswith('skinpaint_flora') or '_' not in n[15:] or name_hash(n) in shipped: continue
        rest = n[15:]; c = NEAR.get(rest, rest); kind = rest.split('_')[0]
        c = next(x for x in (c, c.replace('topside', 'underside'), kind + ('_blankmatte' if kind == 'base' else '_blank'))
                 if 'skinpaint_' + x in creature)
        out[name_hash(n)] = re.sub(re.escape('skinpaint_' + c), n, creature['skinpaint_' + c], flags=re.I).encode('latin1')
    return out

# the Sporepedia's filter lists that leave plants out (group cc489c6f: UserCreated, editable, UserPollinated), with the
# game's own plant filter (flora) added after vehicles; Galactic Adventures' copies when it's there (they list adventures)
def filters(game):
    ep1 = os.path.join(game.data.rstrip('/') + 'EP1', 'Spore_EP1_Data.package'); over = {}
    if os.path.exists(ep1):
        with open(ep1, 'rb') as f:
            for e in dbpf.index(ep1):
                if e[0] == 0x00b1b104 and e[1] == 0xcc489c6f: over[e[2]] = dbpf.read(f, e)
    out = {}; child = lambda i: struct.pack('<III', i, 0, 0)
    for i in (0x37216f9c, 0xd59e9335, 0x89ca8a12):
        es = []; changed = False
        for q, r in prop.entries(over.get(i) or game.get(0x00b1b104, 0xcc489c6f, i)):
            if q == 0x7435a2d3:
                n, = struct.unpack_from('>I', r, 8); kids = [r[16 + 12 * k:28 + 12 * k] for k in range(n)]
                if child(0x5bdcec35) not in kids:
                    ids = [k[:4] for k in kids]; v = struct.pack('<I', 0x39e64a16)
                    kids.insert(ids.index(v) + 1 if v in ids else n, child(0x5bdcec35)); changed = True
                    r = r[:8] + struct.pack('>I', n + 1) + r[12:16] + b''.join(kids)
            es.append((q, r))
        if changed: out[i] = prop.build(es)
    return out

def inputs(data):
    game = Game(data)
    first = ('Spore_Game.package', 'PatchData.package')    # mkpkg's part order: Spore_Game's, then PatchData's new ones
    parts = {}
    for p in first:
        for i, b in game.each(0x00b1b104, 0x40666000, (p,)): parts.setdefault(i, None)
    for i in parts: parts[i] = game.get(0x00b1b104, 0x40666000, i)
    have = set()
    for p, f, ix in game.idx:
        if p != 'Spore_Content.package': have.update((e[0], e[1], e[2]) for e in ix)
    lods = {i: b for i, b in game.each(0x2f4e681b, 0x406a2100)}
    tmpl, name = start(game)
    return {'floraparts.pkl': parts, 'have.pkl': have, 'lods.pkl': lods, 'effects.pkl': effects(game),
            'filters.pkl': filters(game), 'paintpalette.pkl': paint_palette(game),
            'setup.prop': setup(game), 'camera.prop': camera(game), 'start.438f6347': tmpl, 'start.030bdee3': name,
            't_6a6d84cc.rw4': game.get(0x2f4e681b, 0x40606000, 0x6a6d84cc),
            'lay_52c07413.spui': game.get(0x250fe9a2, 0x40464200, 0x52c07413)}

if __name__ == '__main__':
    data = sys.argv[1]; out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, '..', '..', 'work', 'flora')
    for fn, v in inputs(data).items():
        path = os.path.join(out, fn)
        old = (pickle.load(open(path, 'rb')) if fn.endswith('.pkl') else open(path, 'rb').read()) if os.path.exists(path) else None
        print('%-20s %s' % (fn, 'same' if old == v else 'new' if old is None else 'DIFFERS'))
        if fn.endswith('.pkl'): pickle.dump(v, open(path, 'wb'))
        else: open(path, 'wb').write(v)
