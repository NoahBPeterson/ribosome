# The galaxy screen's Create menu (layout 40464200!52c07413) with three more buttons, a plant of each size: copies of
# the UFO button's group, each with its own id, place and picture (flora_build.cpp's CreateMenu does the same).
import os, sys, struct
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
# the data: extracted from the game, so kept out of git (README.md)
DATA = os.environ.get('FLORA_DATA') or os.path.join(HERE, '..', '..', 'work', 'flora')
import spui
# (id, picture: a shipped plant's Sporepedia picture (instance; type 2f7d0004, group 40666200), area in the group's
# coordinates)
BUTTONS = [
    (0xf10a0011, 0x45b88e68, (62.0, -166.0, 114.0, -114.0)),    # small: a low succulent
    (0xf10a0012, 0x2a7280a2, (120.0, -154.0, 172.0, -102.0)),   # medium: a round bush
    (0xf10a0013, 0x213b3d94, (178.0, -150.0, 230.0, -98.0)),    # large: a tree
]
UFO_GROUP, ROOT = 1275, 1276
def build(d):
    L = spui.parse(d); a, b, h, o = L['counts']; total = a + b + h + o; n = len(BUTTONS)
    blocks = {idx: (flags, props, raw) for idx, flags, props, raw in L['blocks']}
    # the group's objects
    sub = []; todo = [UFO_GROUP]
    while todo:
        i = todo.pop()
        if i in sub or i < a + b: continue
        sub.append(i)
        for pid, t, m, v in blocks.get(i, (0, [], b''))[1]:
            if t == 0x13: todo += [r for r in struct.unpack_from('<%dH' % m, v) if r != 0xffff]
    shift = lambda r: r + n if r >= a + b else r      # old numbering -> new
    icon_tex = 55                                     # the UFO icon's texture
    new_blocks = []; classes = []; groups = []
    for c, (bid, picture, area) in enumerate(BUTTONS):
        newtex = a + b + c                            # this button's appended texture
        new = {old: total + n + c * len(sub) + k for k, old in enumerate(sub)}
        def f(r, new=new, newtex=newtex):
            if r in new: return new[r]
            if r == icon_tex: return newtex
            return shift(r)
        for old in sub:
            classes.append(L['classes'][old - (a + b + h)])
            if old not in blocks: continue
            flags, props, raw = blocks[old]
            body = bytearray(); spui.remap_props(raw[6:], 0, len(props), f, body)
            if old == 1268:                           # the button: its id and its place
                body = patch(body, len(props), 0xeec1b001, struct.pack('<I', bid))
                body = patch(body, len(props), 0xeec1b005, struct.pack('<4f', *area))
            if old == 1260:                           # the icon: the whole picture, not the atlas's UFO
                body = patch(body, len(props), 0x01be0002, struct.pack('<4f', 0.0, 0.0, 1.0, 1.0))
            new_blocks.append((new[old], flags, len(props), bytes(body)))
        groups.append(new[UFO_GROUP])
    # the root lists the new groups among its children
    rf, rprops, rraw = blocks[ROOT]
    body = bytearray(); spui.remap_props(rraw[6:], 0, len(rprops), shift, body)
    body = add_children(body, len(rprops), 0xeec1b00b, groups)
    L['blocks'] = [x for x in L['blocks'] if x[0] != ROOT]
    new_blocks.append((shift(ROOT), rf, len(rprops), bytes(body)))
    icons = [struct.pack('<III', picture, 0x2f7d0004, 0x40666200) for _, picture, _ in BUTTONS]
    return spui.write(L, icons, new_blocks, classes)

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

def add_children(body, count, pid, idxs):
    for p, t, n, s, e in walk(body, count):
        if p == pid:
            return (body[:s] + struct.pack('<IHH', p, t, n + len(idxs)) + body[s + 8:e] +
                    struct.pack('<%dH' % len(idxs), *idxs) + body[e:])
    raise KeyError(hex(pid))

if __name__ == '__main__':
    d = open(os.path.join(DATA, 'lay_52c07413.spui'), 'rb').read()
    out = build(d); spui.parse(out); open(os.path.join(DATA, 'create_menu.spui'), 'wb').write(out); print(len(d), '->', len(out))
