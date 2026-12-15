#!/usr/bin/env python3
"""Spore's editor icons, out of the game's packages as PNGs, for drawing new Flora Editor icons; and new ones back in.

    python3 extract_icons.py extract "<Spore>/Data" OUT       write the icons, manifest.csv, buttons.csv,
                                                              flora_icons_needed.csv, ARTIST_SPEC.md and index.html
    python3 extract_icons.py check "<Spore>/Data" FOLDER      check new PNGs against what the game has
    python3 extract_icons.py pack "<Spore>/Data" FOLDER OUT.package
                                                              check them and put them in a package

Needs only Python 3.8 or later (and dbpf.py, prop.py and spui.py from this repository). With Pillow installed, extract
also writes contact sheets as PNGs. It only reads the game's files.

What it writes is the game's own artwork: keep it out of the repository (extract and pack refuse to write inside it).

A new icon's file name must end in the key it replaces, GROUP!INSTANCE.png (8 hex digits each), as extract names
them: "fe_leaf_01__023ad4c1!16a9bdb9.png" or just "023ad4c1!16a9bdb9.png".
"""
# Where the icons are: PNG files (type 2f7d0004) in Spore_Graphics, PatchData and Spore_Content.package. Not in the exe.
#   palette (406b6a00!NN, NN the palette's number): 02233661 names its thumbnails' group
#   its items (group 406b6dNN): eeead734; an item's thumbnail has the item's instance, in the thumbnails' group
#   its tabs (group 406b6eNN): e6a31466, one strip of six states, or 044f6c09, nine images (eight states, and the
#     key of a hit mask)
#   other buttons: layouts (.spui), as rectangles of atlas PNGs (group 31a44893), with a tint for each state
# The order of the states is from the game's code (spore-decomp): ButtonDrawableRadio::GetSourceRect 0x00966bb0,
# SPUIStdDrawable::PickImageInfo 0x00831410, WinButton::OnRebuild 0x00964c90.
import argparse, csv, html, os, re, struct, sys, zlib
from collections import defaultdict
HERE = os.path.dirname(os.path.abspath(__file__)); REPO = os.path.realpath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(HERE, '..', 'rig')); sys.path.insert(0, HERE)
import dbpf, prop, spui
from data import Game, ORDER

PNG, PROP, SPUI = 0x2f7d0004, 0x00b1b104, 0x250fe9a2
STRIP = ('normal', 'hover', 'pressed', 'selected', 'selected-hover', 'selected-pressed')
STATES = ('normal', 'disabled', 'hover', 'pressed', 'selected', 'selected-disabled', 'selected-hover', 'selected-pressed')
ATLAS_MAP = (0, 0x0248e873, 0xb038bef1)
FLORA = 0x14, 0x15                                        # the flora editor's palettes: parts, paint
# layouts with the editors' buttons: (group, instance, folder, what)
LAYOUTS = ((0x40464200, 0x5b168eb1, 'build_and_paint_mode', 'editor, build and paint modes'),
           (0x40464200, 0x7d708f46, 'camera', 'editor, camera buttons (CameraControls)'),
           (0x40464200, 0xf5cbe065, 'parts_palette', 'parts palette frame'),
           (0x40464200, 0x7a926123, 'paint_palette', 'paint palette frame'),
           (0x40464200, 0x7518573e, 'test_drive_mode', 'editor, test drive (PlayMode)'),
           (0x40464200, 0x52c07413, 'create_menu', "galaxy screen's Create menu"))
SPOREPEDIA = (0x41464200, 0x0ab75403)
PLANT_FILTERS = {0x5bdcec35: 'all_plants', 0xd318ddca: 'small_plant', 0x3fa39f40: 'medium_plant', 0xe6bdcc2e: 'large_plant'}
# keys for new icons (the mod must point at them): the Create menu's buttons, and a strip for each paint tab
NEW_GLYPHS = {'small': 0xf10a0011, 'medium': 0xf10a0012, 'large': 0xf10a0013}                       # group 100d977c
NEW_TABS = {'Theme': 0xf10a0021, 'Base': 0xf10a0022, 'Coat': 0xf10a0023, 'Detail': 0xf10a0024}      # group 100d976e
CREATE_PICTURES = {0x45b88e68: 'small_plant', 0x2a7280a2: 'medium_plant', 0x213b3d94: 'large_plant'}  # mkbutton.py

# ---- PNG ------------------------------------------------------------------------------------------------------------
def header(b):
    """(width, height, depth, color type, interlace)"""
    if b[:8] != b'\x89PNG\r\n\x1a\n': raise ValueError('not a PNG')
    return struct.unpack_from('>IIBB', b, 16) + (b[28],)

def decode(b):
    """(width, height, RGBA bytes) of an 8-bit PNG without interlacing (all of the game's are)"""
    w, h, depth, color, lace = header(b); ch = {0: 1, 2: 3, 4: 2, 6: 4}.get(color)
    if depth != 8 or lace or not ch: raise ValueError('depth %d, color type %d, interlace %d' % (depth, color, lace))
    o = 8; z = []
    while o < len(b):
        n, = struct.unpack_from('>I', b, o)
        if b[o + 4:o + 8] == b'IDAT': z.append(b[o + 8:o + 8 + n])
        o += 12 + n
    raw = zlib.decompress(b''.join(z)); stride = w * ch; prev = bytearray(stride); out = bytearray()
    for y in range(h):
        f = raw[y * (stride + 1)]; line = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        if f == 1:
            for x in range(ch, stride): line[x] = (line[x] + line[x - ch]) & 255
        elif f == 2:
            line = bytearray((p + q) & 255 for p, q in zip(line, prev))
        elif f == 3:
            for x in range(stride): line[x] = (line[x] + ((line[x - ch] if x >= ch else 0) + prev[x] >> 1)) & 255
        elif f == 4:
            for x in range(stride):
                a, c = (line[x - ch], prev[x - ch]) if x >= ch else (0, 0); p = prev[x]
                pa, pb, pc = abs(p - c), abs(a - c), abs(a + p - 2 * c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else p if pb <= pc else c)) & 255
        out += line; prev = line
    if ch == 4: return w, h, bytes(out)
    px = bytearray(b'\xff') * (w * h * 4)
    for c in range(3): px[c::4] = out[c if ch == 3 else 0::ch]
    if ch == 2: px[3::4] = out[1::2]
    return w, h, bytes(px)

def encode(w, h, px):
    chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    raw = b''.join(b'\0' + px[y * w * 4:(y + 1) * w * 4] for y in range(h))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))

def crop(im, x, y, w, h):
    """a rectangle of an image; what is outside the image is clear"""
    W, H, px = im; out = bytearray(w * h * 4); x0, x1 = max(x, 0), min(x + w, W)
    for r in range(h):
        if 0 <= y + r < H and x1 > x0:
            o = (r * w + x0 - x) * 4; s = ((y + r) * W + x0) * 4; out[o:o + (x1 - x0) * 4] = px[s:s + (x1 - x0) * 4]
    return w, h, bytes(out)

def visible(im):
    """an image's pixels, the hidden colors under clear pixels left out: two images that look the same are equal"""
    w, h, px = im; px = bytearray(px)
    for i in range(3, len(px), 4):
        if not px[i]: px[i - 3:i] = b'\0\0\0'
    return w, h, bytes(px)

def alpha_use(im):
    """(how alpha is used, 'left top right bottom' clear margins)"""
    w, h, px = im; a = px[3::4]
    if not any(a): return 'blank: every pixel is clear', ''
    if min(a) == 255: return 'opaque', '0 0 0 0'
    rows = [y for y in range(h) if any(a[y * w:(y + 1) * w])]; cols = [x for x in range(w) if any(a[x::w])]
    soft = any(0 < v < 255 for v in a)
    return 'cut-out, soft edges' if soft else 'cut-out, hard edges', '%d %d %d %d' % (cols[0], rows[0], w - 1 - cols[-1], h - 1 - rows[-1])

# ---- the game -------------------------------------------------------------------------------------------------------
KEY = re.compile(r'([0-9a-f]{8})!([0-9a-f]{8})')
def key(text): return tuple(int(x, 16) for x in KEY.match(text).groups())
def slug(s): return re.sub(r'[^A-Za-z0-9]+', '_', s).strip('_') or 'unnamed'

class Icons:
    def __init__(self, data):
        for p in ORDER:
            if not os.path.isfile(os.path.join(data, p)): sys.exit("No %s in %s: give Spore's Data folder" % (p, data))
        self.game = Game(data); self.where = {}; self.images = {}; self.groups = defaultdict(list)
        for p, f, ix in self.game.idx:
            for e in ix: self.where.setdefault(e[:3], p)
        for t, g, i in self.game.keys: self.groups[t, g].append(i)
        self.atlased = {}                                 # PNG key -> the atlas the game draws it from instead
        m = self.game.get(*ATLAS_MAP) or b''
        for o in range(4, len(m) - 47, 48):
            t, g, i, t2, g2, i2 = struct.unpack_from('>6I', m, o); self.atlased[g, i] = (g2, i2)
    def png(self, k): return self.game.get(PNG, *k)
    def image(self, k):
        if k not in self.images: b = self.png(k); self.images[k] = decode(b) if b else None
        return self.images[k]
    def props(self, g, i):
        b = self.game.get(PROP, g, i); return {p: v for p, t, v in prop.parse(b)} if b else {}
    def name(self, g, i):
        try: return (self.props(g, i).get(0x00b2ccca) or [''])[0]
        except Exception: return ''

    def palette(self, nn):
        """{name, thumbs: group, tabs: [(name, strip key or None, [nine keys])], items: [(key, page, row, column)]}"""
        P = self.props(0x406b6a00, nn); grp = lambda c: (0x406b6000 | c << 8 | nn)
        tabs = []
        for i in self.groups[PROP, grp(0xe)]:
            c = self.props(grp(0xe), i); title = c.get(0x2e1942a8, [('', '', '')])[0][2]
            tabs.append((c.get(0x35eeb8b5, ['0'])[0], title, key(c[0xe6a31466][0]) if 0xe6a31466 in c else None,
                         [key(k) for k in c.get(0x044f6c09, [])]))
        items = []
        for i in self.groups[PROP, grp(0xd)]:
            c = self.props(grp(0xd), i)
            if 0xeeead734 not in c: continue
            page = self.name(grp(0xc), key(c[0x1f7d3cf3][0])[1]) if 0x1f7d3cf3 in c else ''
            for n, k in enumerate(c[0xeeead734]):
                at = lambda p: c[p][n] if p in c and n < len(c[p]) else -1
                items.append((key(k), page, at(0xf8e99c4f), at(0x22c47931)))
        return {'name': P.get(0x00b2ccca, [''])[0], 'thumbs': key(P[0x02233661][0])[0] if 0x02233661 in P else 0,
                'tabs': [t[1:] for t in sorted(tabs)], 'items': items}

    def buttons(self, g, i):
        """The buttons of a layout: [(window id, area, inside: id of the button it is in or None, {state: (image
        rectangle or None, tint, icon rectangle or None, tint, icon scale)})]. A rectangle: (atlas key, x, y, w, h)."""
        d = self.game.get(SPUI, g, i); L = spui.parse(d); a, b, h, o = L['counts']; base = a + b + h
        keys = [struct.unpack_from('<III', d, 14 + 12 * k) for k in range(a + b)]
        B = {k: {p: v for p, t, m, v in ps} for k, f, ps, r in L['blocks']}; out = []
        cls = lambda k: L['classes'][k - base] if 0 <= k - base < o else 0
        num = lambda q, p, default=0: int.from_bytes(q[p][:4], 'little') if p in q else default
        refs = lambda q, p: struct.unpack('<%dH' % (len(q[p]) // 2), q[p]) if p in q else ()
        def rect(k):
            if k == 0xffff: return None
            if k < a + b: n, t, gg = keys[k]; im = self.image((gg, n)); return ((gg, n), 0, 0) + im[:2] if im else None
            q = B.get(k, {}); r = refs(q, 0x01be0001)
            if not r or r[0] >= a + b: return None
            n, t, gg = keys[r[0]]; im = self.image((gg, n)) if t == PNG else None
            if not im: return None
            u = struct.unpack('<4f', q[0x01be0002]); w, hh = struct.unpack('<2i', q[0x01be0003])
            return (gg, n), round(u[0] * im[0]), round(u[1] * im[1]), w, hh
        def states(k):
            q = B.get(k, {}); st = {}
            for n, r in enumerate(refs(q, 0x0f3ac75e)[:8]):
                if r != 0xffff: st[n] = (rect(r), 0xffffffff, None, 0xffffffff, 1.0)
            for n in range(8):
                for r in refs(q, 0x054010a0 + n):
                    z = B.get(r)
                    if z: st[n] = (rect((refs(z, 1) or (0xffff,))[0]), num(z, 3, 0xffffffff), rect((refs(z, 2) or (0xffff,))[0]),
                                   num(z, 4, 0xffffffff), round(struct.unpack('<2f', z[6])[0], 2) if 6 in z else 1.0)
            for r in refs(q, 0x4f3c4a26):
                if r != 0xffff: st[0] = (rect(r), 0xffffffff, None, 0xffffffff, 1.0)
            return st
        def walk(k, inside):
            q = B.get(k, {}); wid = num(q, 0xeec1b001); button = cls(k) == 0xeeefe2c3
            if button or inside is not None:
                area = struct.unpack('<4f', q[0xeec1b005]) if 0xeec1b005 in q else (0, 0, 0, 0)
                for dr in refs(q, 0xeec1b007):
                    st = {n: s for n, s in states(dr).items() if s[0] or s[2] or n}
                    if any(s[0] or s[2] for s in st.values()): out.append((wid, area, None if button else inside, num(q, 0xeec1b004, 0xffffffff), st))
            for c in refs(q, 0xeec1b00b): walk(c, wid if button else inside)
        for k, f, ps, r in L['blocks']:
            if f & 0x8000: walk(k, None)
        return out

# ---- extract --------------------------------------------------------------------------------------------------------
COLUMNS = ('file', 'for', 'status', 'group', 'instance', 'type', 'package', 'width', 'height', 'format', 'mips', 'alpha',
           'clear margins (left top right bottom)', 'states', 'drawn from atlas', 'notes')
class Writer:
    def __init__(self, icons, out): self.I = icons; self.out = out; self.rows = []; self.done = {}
    def put(self, rel, data):
        path = os.path.join(self.out, *rel.split('/')); os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f: f.write(data)
    def row(self, **v): self.rows.append({c: v.get({'for': 'what'}.get(c, c.split(' (')[0].replace(' ', '_')), '') for c in COLUMNS})
    def icon(self, folder, name, k, what, states='', status='', notes=''):
        """One of the game's PNGs, byte for byte."""
        rel = '%s/%s__%08x!%08x.png' % (folder, slug(name), *k); b = self.I.png(k)
        base = dict(what=what, group='%08x' % k[0], instance='%08x' % k[1], type='2f7d0004 (.png)', states=states)
        if rel in self.done: return rel
        self.done[rel] = 1
        if not b: self.row(status='MISSING from the game', notes=notes, **base); return None
        w, h, depth, color, lace = header(b); use, pad = alpha_use(self.I.image(k)); self.put(rel, b)
        at = self.I.atlased.get(k)
        self.row(file=rel, status=status or ('BLANK' if use.startswith('blank') else 'ok'), package=self.I.where[PNG, k[0], k[1]], width=w, height=h,
                 format='PNG, %d-bit %s' % (depth, {2: 'RGB', 4: 'gray+alpha', 6: 'RGBA'}[color]), mips=1, alpha=use, clear_margins=pad,
                 drawn_from_atlas='%08x!%08x' % at if at else '', notes=notes, **base)
        return rel
    def cut(self, rel, im, what, atlas, at, states='', notes=''):
        """A rectangle of one of the game's PNGs, as a PNG of its own."""
        if rel in self.done: return rel
        self.done[rel] = 1; use, pad = alpha_use(im); self.put(rel, encode(*im))
        self.row(file=rel, what=what, status='ok', group='%08x' % atlas[0], instance='%08x' % atlas[1], type='2f7d0004 (.png)', states=states,
                 package=self.I.where[PNG, atlas[0], atlas[1]], width=im[0], height=im[1], format='PNG, 8-bit RGBA', mips=1, alpha=use,
                 clear_margins=pad, notes='cut from that PNG at x %d, y %d. %s' % (*at, notes))
        return rel

def tabs(W, folder, P, what):
    for title, strip, nine in P['tabs']:
        if nine:
            for n, k in enumerate(nine[:8]): W.icon(folder, '%s_%d_%s' % (title, n, STATES[n]), k, '%s: tab "%s"' % (what, title), 'image %d of 8: %s' % (n, STATES[n]))
        elif strip:
            im = W.I.image(strip); six = im and im[0] > 4 * im[1]
            W.icon(folder, title + ('_strip' if six else ''), strip, '%s: tab "%s"' % (what, title), 'one strip, 6 frames left to right: ' + ', '.join(STRIP) if six or not im else '')
            if six:
                fw = im[0] // 6
                for n, s in enumerate(STRIP): W.cut('%s/frames/%s_%d_%s.png' % (folder, slug(title), n, s), crop(im, n * fw, 0, fw, im[1]), '%s: tab "%s"' % (what, title), strip, (n * fw, 0), 'frame %d of 6: %s' % (n, s), 'For reference: the game reads the whole strip.')

def thumbs(W, folder, P, what, status={}):
    for (g, i), page, row, col in P['items']:
        W.icon('%s/%s' % (folder, slug(page)), W.I.name(g, i) or 'item', (P['thumbs'], i), '%s: page "%s", row %s, column %s' % (what, page, row + 1, col + 1), status=status.get(i, ''))

def standalone(I, wanted):
    """{what an image looks like: key}, for the game's PNGs of the wanted sizes outside the atlases"""
    out = {}
    for t, g in I.groups:
        if t != PNG or g in (0x31a44893, 0x40626200, 0x40636200, 0x40646200, 0x40656200, 0x40666200, 0x40616200): continue
        for i in I.groups[t, g]:
            f, e = I.game.keys[t, g, i]; b = I.png((g, i))
            if header(b)[:2] in wanted: out.setdefault(visible(decode(b)), (g, i))
    return out

def layouts(W, buttons):
    cuts = {r for _, _, _, bs in buttons for b in bs for s in b[4].values() for r in (s[0], s[2]) if r}
    same = standalone(W.I, {r[3:] for r in cuts}); lines = []
    for folder, what, k, bs in buttons:
        for wid, area, inside, shade, st in bs:
            win = 'window %08x' % wid + (' (in button %08x)' % inside if inside is not None else '')
            def save(r, n, part):
                if not r: return ''
                im = crop(W.I.image(r[0]), *r[1:]); src = same.get(visible(im)); label = PLANT_FILTERS.get(wid, '%08x' % wid)
                rel = '%s/%s_%d_%s%s__%s.png' % (folder, label, n, STATES[n], '_glyph' if part == 'glyph' else '', 'from_%08x_%d_%d' % (r[0][1], r[1], r[2]))
                have = seen.get((folder, r))
                if have: return have
                seen[folder, r] = rel
                return W.cut(rel, im, '%s: %s, %s' % (what, win, part), r[0], r[1:3], STATES[n] if part == 'image' else 'tinted for each state: buttons.csv',
                             'The same picture as %08x!%08x.' % src if src else '')
            first = st.get(0, (None,) * 5)                # a state with no picture of its own shows the normal one
            for n, (im, t1, ic, t2, scale) in sorted(st.items()):
                im, ic = im or first[0], ic or first[2]
                lines.append(dict(layout='%08x!%08x' % k, what=what, window='%08x' % wid, inside='%08x' % inside if inside is not None else '',
                                  area='%g %g %g %g' % area, window_tint_argb='%08x' % shade, state='%d %s' % (n, STATES[n]), image=save(im, n, 'image'), image_tint_argb='%08x' % t1,
                                  glyph=save(ic, n, 'glyph'), glyph_tint_argb='%08x' % t2, glyph_scale=scale))
    return lines
seen = {}

def outside_repo(path):
    p = os.path.realpath(path)
    if p == REPO or p.startswith(REPO + os.sep): sys.exit("%s is inside the repository: the game's artwork must stay out of it" % path)

def extract(data, out, say=print):
    outside_repo(out)
    if os.path.isdir(out) and os.listdir(out) and not os.path.exists(os.path.join(out, 'manifest.csv')): sys.exit('%s is not empty' % out)
    I = Icons(data); W = Writer(I, out)
    parts, paint = (I.palette(n) for n in FLORA); F = 'flora_editor'
    looks = defaultdict(set)
    for (g, i), *_ in parts['items']: looks[visible(I.image((parts['thumbs'], i)))].add(i)
    stand_in = {i: 'PLACEHOLDER: %d parts share this picture' % len(s) for im, s in looks.items() if len(s) > 2 and any(im[2]) for i in s}
    stand_in.update({0xf80fc958: 'PLACEHOLDER (by look): a cube', 0xe253ae02: 'PLACEHOLDER (by look): pyramids'})
    tabs(W, F + '/category_tabs', parts, 'Flora editor, build mode'); thumbs(W, F + '/part_thumbnails', parts, 'Flora editor, parts', stand_in)
    tabs(W, F + '/paint_tabs', paint, 'Flora editor, paint mode'); thumbs(W, F + '/paint_thumbnails', paint, 'Flora editor, paints')
    for i, n in CREATE_PICTURES.items():
        W.icon(F + '/create_menu_buttons_now', n, (0x40666200, i), 'Create menu: "%s" button' % n.replace('_', ' '), 'one picture, tinted for each state (buttons.csv, window 04656452)',
               'BORROWED', "the Sporepedia picture of one of the game's plants, used by the flora-editor mod")
    say('flora editor done; the other editors...')
    for nn in sorted(I.groups[PROP, 0x406b6a00]):
        if nn in FLORA: continue
        P = I.palette(nn)
        if 'Planner' in P['name'] or not P['items'] and not P['tabs']: continue
        n = slug(re.sub(r' (Palette|Editor|Parts)\b', '', P['name']))
        tabs(W, 'other_editors/category_tabs/' + n, P, P['name']); thumbs(W, 'other_editors/thumbnails/' + n, P, P['name'])
    say('buttons...')
    B = [('editor_buttons/' + f, w, (g, i), I.buttons(g, i)) for g, i, f, w in LAYOUTS]
    B.insert(0, (F + '/sporepedia_buttons', 'Sporepedia, plant filters', SPOREPEDIA, [b for b in I.buttons(*SPOREPEDIA) if b[0] in PLANT_FILTERS]))
    lines = layouts(W, B)
    for g, what in ((0x100d976e, 'editors: palette frames, dice, brushes, dropper, pills'), (0x100d977c, 'editors: build, paint and test mode buttons and tabs')):
        for i in sorted(I.groups[PNG, g]): W.icon('editor_buttons/loose_pngs_%08x' % g, 'ui', (g, i), what + ' (by look, not by code)')
    for k in sorted({r[0] for _, _, _, bs in B for b in bs for s in b[4].values() for r in (s[0], s[2]) if r}): W.icon('editor_buttons/atlases', 'atlas', k, 'the whole picture the buttons are cut from')
    need = needed(W.rows)
    for fn, rows in (('manifest.csv', W.rows), ('buttons.csv', lines), ('flora_icons_needed.csv', need)):
        with open(os.path.join(out, fn), 'w', newline='', encoding='utf-8-sig') as f:
            c = csv.DictWriter(f, list(rows[0])); c.writeheader(); c.writerows(rows)
    with open(os.path.join(out, 'ARTIST_SPEC.md'), 'w', encoding='utf-8') as f: f.write(spec(W.rows, need))
    with open(os.path.join(out, 'index.html'), 'w', encoding='utf-8') as f: f.write(page(W.rows))
    count = defaultdict(lambda: [0, 0])
    for r in W.rows: count['/'.join((r['file'] or 'no file').split('/')[:2])][0] += 1
    for k, (n, _) in count.items(): say('%5d  %s' % (n, k))
    sheets(out, W.rows, say)

def needed(rows):
    """What the flora editor needs drawn."""
    out = []
    def add(k, what, now, order, w, h, states, have=''):
        out.append({'file name to deliver': k + '.png', 'what': what, 'now': now, 'priority': order, 'width': w, 'height': h, 'format': 'PNG, 8-bit RGBA', 'states': states, 'present picture': have})
    for r in rows:
        k = '%s!%s' % (r['group'], r['instance'])
        if r['file'].startswith('flora_editor/part_thumbnails') and r['status'] != 'ok':
            by_look = 'by look' in r['status']; name = r['file'].rsplit('/', 1)[1].split('__')[0]
            add(k, 'part "%s"; %s' % (name, r['for']), r['status'], '3 optional' if by_look else '2 first check that the part works' if r['status'] == 'BLANK' else '1 needed', 128, 128, 'none: one picture', r['file'])
        elif r['file'].startswith('flora_editor/category_tabs') and '/frames/' not in r['file']:
            add(k, r['for'], "Maxis's unfinished icon", '2 restyle', 384, 64, r['states'], r['file'])
    for t, i in NEW_TABS.items(): add('100d976e!%08x' % i, 'Flora editor, paint mode: tab "%s"' % t, 'MISSING: the tab does not show', '1 needed (new key: the mod must point at it)', 384, 64, 'one strip, 6 frames left to right: ' + ', '.join(STRIP))
    for t, i in NEW_GLYPHS.items(): add('100d977c!%08x' % i, 'Create menu: %s plant button' % t, 'BORROWED picture', '1 needed (new key: the mod must point at it)', 62, 62, 'one white glyph: the game tints it for each state', 'flora_editor/create_menu_buttons_now/')
    return sorted(out, key=lambda r: r['priority'][0])

def spec(rows, need):
    thumb = [r for r in rows if r['file'].startswith('flora_editor/part_thumbnails')]; tab = [r for r in rows if r['states'].startswith('one strip') and r['file'].startswith('flora')]
    n = lambda s: sum(r['status'].startswith(s) for r in thumb)
    good = [tuple(map(int, r['clear margins (left top right bottom)'].split())) for r in thumb if r['status'] == 'ok']
    mid = [sorted(g[k] for g in good)[len(good) // 2] for k in range(4)]
    return SPEC % dict(thumbs=len(thumb), blank=n('BLANK'), stand=n('PLACEHOLDER:'), l=mid[0], t=mid[1], r=mid[2], b=mid[3],
                       tabs='\n'.join('- `%s!%s.png`, %s x %s, six frames of %d x %s: %s' % (r['group'], r['instance'], r['width'], r['height'], r['width'] // 6, r['height'], r['for'].split('tab ')[1]) for r in tab))

SPEC = '''# Flora Editor icons: what to draw

`flora_icons_needed.csv` lists every file to deliver. Open `index.html` to browse the game's icons for style.
These pictures are the game's copyrighted artwork: for reference only, not for sharing.

## Every icon

- PNG, 8 bits a channel, RGBA, not interlaced. One size: no mipmaps. No DDS or other conversion.
- Straight (not premultiplied) alpha; clear background. Keep the edge color under soft and clear edge pixels, so
  that scaling leaves no dark fringe.
- Exactly the size listed, in pixels.
- The file's name must end in its key, `group!instance.png`, as listed.

## Part thumbnails: 128 x 128, one picture, no states

Of %(thumbs)d: %(stand)d fruit show the same placeholder pyramid (draw these first); %(blank)d are blank (ready-made roots and
branches: ask which of them work in the editor, and for a picture of each, before drawing); the cube (fe_root_dummy) and
the pyramids (Creature Perch) look like placeholders too. The rest are Maxis's finished renders and need no work.

- The part alone, seen from slightly above, stem to the upper right, cream (leaves, fruit) or white (stems), lit
  from the upper left, with a soft black shadow to the lower right.
- Maxis's usual clear margins: left %(l)d, top %(t)d, right %(r)d, bottom %(b)d pixels. Keep the shadow inside the picture.
- The palette draws them at about 45%% size: avoid thin detail.

## Category tabs: one strip of six frames

Frames are equal in width and touch: total width = 6 x frame width, no gaps. Left to right:
normal, hover, pressed, selected, selected + hover, selected + pressed. There is no disabled frame.

%(tabs)s

Paint mode needs four more, and has none now: its tabs (Theme, Base, Coat, Detail) name a picture the game doesn't
have, `100d976e!29563736`, so they don't show. One strip with that key would give all four the same icon; a strip for
each, with the new keys in `flora_icons_needed.csv`, is better, and needs a change in the mod.

Make every new strip 384 x 64 (Trunks is 378 x 65 now, and so sits slightly differently). Keep the icon in the same
place in every frame, with at least 4 clear pixels around it: in Maxis's Leaves strip one frame shows a speck of the next.
The selected tab gets a yellow arch behind it from the game: don't draw one. The creature editor's tabs
(`other_editors/category_tabs/Creature`) show Spore's finished style: thick dark outline on a cream icon (normal),
yellower on hover, dark gold pressed, bright with a yellow glow when selected, orange-brown selected + pressed.
Those are separate images, eight to a tab with two gray disabled ones; the flora tabs are strips of six.

## Create menu buttons: 62 x 62, one white glyph each

White (255, 255, 255) with alpha for the shape, as the game's own Create menu glyphs; leave no color in it. The game
puts it on a round button, at 80%% of the button's size, and tints it: normal 89e4f5, hover ffffff, pressed
01547c, selected 472906, selected + hover 7c480b, selected + pressed 472906. The mod shows three borrowed pictures
there now and must be pointed at the new keys. Maxis's own small, medium and large plant icons are in
`flora_editor/sporepedia_buttons`.

## Nothing to draw

Paint thumbnails and the Sporepedia's plant buttons are finished. The size list is text.
The build, paint, undo, save and camera buttons are shared with every editor (`editor_buttons`); changing one changes it everywhere.

## Measured, and inferred

- Measured from the game's files: sizes, pixel format, margins, the states' tints, keys, what is blank or missing.
- From the game's code: the states' order, the six equal frames, no tab without a picture.
- From screenshots of the flora editor: the palette shows these PNGs, at about 45%% size; paint mode shows no tabs.
- By eye: the light, the shadow and the pose.
- Inferred: straight alpha (the game's hand-drawn icons have it; its rendered thumbnails can't settle it), the 4-pixel
  gap, 384 x 64 for Trunks. The new keys are proposals. No new icon has been tried in the game yet.

## Check

    python3 extract_icons.py check "<Spore>/Data" <folder with the new PNGs>
'''

def page(rows):
    by = defaultdict(list)
    for r in rows:
        if r['file']: by[r['file'].rsplit('/', 1)[0]].append(r)
    out = ['<!doctype html><meta charset="utf-8"><title>Spore editor icons</title><style>body{font:13px sans-serif;background:#4d6478;color:#fff;margin:20px}'
           'a{color:#cfe8ff}figure{display:inline-block;margin:4px;vertical-align:top;width:140px;overflow-wrap:anywhere}img{max-width:100%}figcaption{font-size:10px}'
           '.bad{color:#ffd27a}.wide figure{width:400px}</style><h1>Spore editor icons</h1><p>Each icon under its folder. Hover for what it is for.</p><ul>']
    out += ['<li><a href="#%s">%s</a> (%d)' % (f, f, len(v)) for f, v in by.items()]; out.append('</ul>')
    for f, v in by.items():
        out.append('<h2 id="%s">%s</h2><div%s>' % (f, f, ' class="wide"' if any('strip' in r['states'] for r in v) else ''))
        for r in v:
            out.append('<figure title="%s"><img loading="lazy" src="%s"><figcaption>%s<br>%sx%s <span class="bad">%s</span></figcaption></figure>' % (
                html.escape('%s. %s' % (r['for'], r['states']), True), html.escape(r['file'], True), html.escape(r['file'].rsplit('/', 1)[1][:-4]), r['width'], r['height'], '' if r['status'] == 'ok' else html.escape(r['status'])))
        out.append('</div>')
    return '\n'.join(out)

def sheets(out, rows, say):
    try: from PIL import Image, ImageDraw
    except ImportError: say('(no Pillow: index.html is the contact sheet)'); return
    by = defaultdict(list)
    for r in rows:
        if r['file']: p = r['file'].split('/'); by['_'.join(p[:3] if p[0] == 'other_editors' else p[:2])].append(r)
    os.makedirs(os.path.join(out, 'contact_sheets'), exist_ok=True)
    for name, v in by.items():
        big = max(r['width'] for r in v); cw = min(max(big, 92), 400) + 8; ch = min(max(r['height'] for r in v), 400) + 28; cols = max(1, 1600 // cw)
        im = Image.new('RGB', (cw * cols, ch * -(-len(v) // cols)), (77, 100, 120)); d = ImageDraw.Draw(im)
        for n, r in enumerate(v):
            a = Image.open(os.path.join(out, *r['file'].split('/'))).convert('RGBA'); a.thumbnail((cw - 8, ch - 28)); x, y = n % cols * cw, n // cols * ch
            im.paste(a, (x + 2, y + 25), a); label = r['file'].rsplit('/', 1)[1][:-4]; wide = cw // 6
            d.text((x + 2, y), label.split('__')[0][:wide], fill='white'); d.text((x + 2, y + 11), (r['status'][:11] if r['status'] != 'ok' else label.split('__')[-1])[-wide:], fill='white' if r['status'] == 'ok' else 'orange')
        im.save(os.path.join(out, 'contact_sheets', name + '.png'))

# ---- check and pack -------------------------------------------------------------------------------------------------
def load_new(data, folder):
    """[(key, bytes)] of a folder's PNGs, and what is wrong with them"""
    I = Icons(data); items = {}; bad = []; strips = {t[1] for nn in FLORA for t in I.palette(nn)['tabs'] if t[1]}
    fresh = {(0x100d977c, i) for i in NEW_GLYPHS.values()}; strips |= {(0x100d976e, i) for i in NEW_TABS.values()}
    for root, dirs, files in os.walk(folder):
        for fn in sorted(files):
            if not fn.lower().endswith('.png'): continue
            m = re.search(r'([0-9a-fA-F]{8})!([0-9a-fA-F]{8})\.png$', fn, re.I); err = lambda s: bad.append('%s: %s' % (fn, s))
            if not m: err('its name does not end in GROUP!INSTANCE.png'); continue
            k = tuple(int(x, 16) for x in m.groups())
            with open(os.path.join(root, fn), 'rb') as f: b = f.read()
            try: w, h, depth, color, lace = header(b); im = decode(b)
            except Exception as e: err('not an 8-bit PNG without interlacing (%s)' % e); continue
            if k in items: err('a second file for the same key')
            old = I.png(k)
            if old and header(old)[:2] != (w, h) and not (k in strips and (w, h) == (384, 64)): err('is %dx%d; the game has %dx%d' % (w, h, *header(old)[:2]))
            if k in strips and not old and (w, h) != (384, 64): err('is %dx%d, should be 384x64' % (w, h))
            if not old and k in fresh and (w, h) != (62, 62): err('is %dx%d, should be 62x62' % (w, h))
            if not old and k not in fresh and k not in strips: err('the game has no icon with this key')
            if color != 6 and not (old and b == old): err('has no alpha channel (save it as RGBA)')
            if not any(im[2][3::4]) and b != old: err('is blank')
            if k in I.atlased and b != old: err('the game\'s atlas list has this one (in %08x!%08x): a new PNG would probably not show' % I.atlased[k])
            items[k] = b
    return items, bad

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='do', required=True, metavar='{extract,check,pack}')
    for name, text, extra in (('extract', 'write the game\'s editor icons into OUT', (('out', 'a new folder, outside the repository'),)), ('check', 'check new PNGs', (('folder', 'the new PNGs'),)),
                              ('pack', 'check new PNGs and make a package of them', (('folder', 'the new PNGs'), ('out', 'the .package to write')))):
        s = sub.add_parser(name, help=text, description=text); s.add_argument('data', help="Spore's Data folder (it holds Spore_Graphics.package)")
        for a, h in extra: s.add_argument(a, help=h)
    a = ap.parse_args()
    if a.do == 'extract': return extract(a.data, a.out)
    if a.do == 'pack':
        outside_repo(a.out)
        if os.path.realpath(a.out).startswith(os.path.realpath(os.path.dirname(os.path.abspath(a.data))) + os.sep): sys.exit("%s is in the game's folder: write it elsewhere" % a.out)
    items, bad = load_new(a.data, a.folder)
    for b in bad: print('WRONG  ' + b)
    print('%d PNGs, %d problems' % (len(items), len(bad)))
    if bad or not items: sys.exit(1)
    if a.do == 'pack':
        dbpf.write(a.out, [(PNG, g, i, b) for (g, i), b in sorted(items.items())])
        with open(a.out, 'rb') as f: back = {(e[1], e[2]): dbpf.read(f, e) for e in dbpf.index(a.out)}
        if back != items: sys.exit('the package does not read back as written')
        print('wrote %s; read back, every PNG is the same byte for byte' % a.out)

if __name__ == '__main__': main()
