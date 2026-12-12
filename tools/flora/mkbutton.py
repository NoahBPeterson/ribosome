# The galaxy screen's Create menu (layout 40464200!52c07413) with a seventh button, the Flora Editor's: a copy of the
# UFO button's group with its own id (FLORA_BUTTON), a plant icon and a place at the top right of the arc.
import os, sys, struct
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
# the data: extracted from the game, so kept out of git (README.md)
DATA = os.environ.get('FLORA_DATA') or os.path.join(HERE, '..', '..', 'work', 'flora')
import spui
FLORA_BUTTON = 0xf10a0010
ICON = struct.pack('<III', 0x825c3e51, 0x2f7d0004, 0x023ad4c1)   # canopy 01's palette icon (instance, type, group)
UFO_GROUP, ROOT = 1275, 1276
AREA = (104.0, -148.0, 162.0, -90.0)                              # in the group's coordinates
def build(d):
    L = spui.parse(d); a, b, h, o = L['counts']; total = a + b + h + o
    blocks = {idx: (flags, props, raw) for idx, flags, props, raw in L['blocks']}
    # the group's objects
    sub = []; todo = [UFO_GROUP]
    while todo:
        i = todo.pop()
        if i in sub or i < a + b: continue
        sub.append(i)
        for pid, t, n, v in blocks.get(i, (0, [], b''))[1]:
            if t == 0x13: todo += [r for r in struct.unpack_from('<%dH' % n, v) if r != 0xffff]
    newtex = a + b                                    # the appended texture's index
    shift = lambda r: r + 1 if r >= a + b else r      # old numbering -> new
    new = {old: total + 1 + k for k, old in enumerate(sub)}
    icon_tex = 55                                     # the UFO icon's texture
    def f(r):
        if r in new: return new[r]
        if r == icon_tex: return newtex
        return shift(r)
    new_blocks = []; classes = []
    for old in sub:
        classes.append(L['classes'][old - (a + b + h)])
        if old not in blocks: continue
        flags, props, raw = blocks[old]
        body = bytearray(); spui.remap_props(raw[6:], 0, len(props), f, body)
        if old == 1268:                               # the button: its id and its place
            body = patch(body, len(props), 0xeec1b001, struct.pack('<I', FLORA_BUTTON))
            body = patch(body, len(props), 0xeec1b005, struct.pack('<4f', *AREA))
        if old == 1260:                               # the icon: the whole picture, not the atlas's UFO
            body = patch(body, len(props), 0x01be0002, struct.pack('<4f', 0.0, 0.0, 1.0, 1.0))
        new_blocks.append((new[old], flags, len(props), bytes(body)))
    # the root lists the new group among its children
    rf, rprops, rraw = blocks[ROOT]
    body = bytearray(); spui.remap_props(rraw[6:], 0, len(rprops), shift, body)
    body = add_child(body, len(rprops), 0xeec1b00b, new[UFO_GROUP])
    L['blocks'] = [x for x in L['blocks'] if x[0] != ROOT]
    new_blocks.append((shift(ROOT), rf, len(rprops), bytes(body)))
    return spui.write(L, [ICON], new_blocks, classes)

def walk(body, count):
    q = 0; out = []
    for _ in range(count):
        pid, t, n = struct.unpack_from('<IHH', body, q); s = q; q += 8
        sz = spui.SIZES[t]; q = sz(body, q, n) if callable(sz) else q + sz * n
        out.append((pid, t, n, s, q))
    return out

def patch(body, count, pid, value):
    for p, t, n, s, e in walk(body, count):
        if p == pid: return body[:s + 8] + value + body[s + 8 + len(value):]
    raise KeyError(hex(pid))

def add_child(body, count, pid, idx):
    for p, t, n, s, e in walk(body, count):
        if p == pid:
            return body[:s] + struct.pack('<IHH', p, t, n + 1) + body[s + 8:e] + struct.pack('<H', idx) + body[e:]
    raise KeyError(hex(pid))

if __name__ == '__main__':
    d = open(os.path.join(DATA, 'lay_52c07413.spui'), 'rb').read()
    out = build(d); spui.parse(out); open(os.path.join(DATA, 'create_menu.spui'), 'wb').write(out); print(len(d), '->', len(out))
