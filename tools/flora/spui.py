# Spore's binary UI layouts (.spui, type 0x250fe9a2), as SPUISerialization (0x0082cd30) reads them: a header (magic
# 0xE3FE3FB8, version, counts of image keys, texture keys, hit masks, objects), the keys, the hit masks, each object's
# class id, then property blocks <0x5FF5, object index, flags (0x8000: a top-level window; low 15 bits: count)> of
# properties <u32 id, u16 type, u16 count, values>, ending with <0x5FF5, 0xFFFF, 0x1C01C047>.
import struct
SIZES = {0x09: 4, 0x0b: 4, 0x01: 1, 0x02: 1, 0x03: 1, 0x04: 2, 0x05: 2, 0x06: 4, 0x07: 4, 0x08: 4, 0x0a: 4, 0x0c: 8,
         0x0d: 8, 0x32: 8, 0x33: 12, 0x34: 16, 0x35: 16, 0x36: 4, 0x37: 4}
def parse(d, sizes=SIZES, verbose=False):
    magic, ver, a, b, h, o = struct.unpack_from('<IHHHHH', d, 0); p = 14 + 12 * a + 12 * b
    for i in range(h):
        k = d[p]; p += 1
        if k == 1: w, hh, n = struct.unpack_from('<iii', d, p); p += 12 + 2 * n
        elif k == 0: p += 12
    head_end = p
    cls = list(struct.unpack_from('<%dI' % o, d, p)); p += 4 * o
    blocks = []
    while True:
        marker, idx = struct.unpack_from('<HH', d, p)
        assert marker == 0x5ff5, (hex(p), hex(marker))
        if idx == 0xffff: break
        flags, = struct.unpack_from('<H', d, p + 4); start = p; p += 6; props = []
        for k in range(flags & 0x7fff):
            pid, t, n = struct.unpack_from('<IHH', d, p); q = p + 8
            if t not in sizes: raise KeyError('type %x at %x (prop %08x, count %d): %s' % (t, p, pid, n, d[p:p + 48].hex()))
            sz = sizes[t]
            if callable(sz): q = sz(d, q, n)
            else: q += sz * n
            props.append((pid, t, n, d[p + 8:q])); p = q
        blocks.append((idx, flags, props, d[start:p]))
    return dict(ver=ver, counts=(a, b, h, o), head=d[:head_end], classes=cls, blocks=blocks, tail=d[p:])

def _text(d, q, n):
    for _ in range(n):
        ln, = struct.unpack_from('<H', d, q); q += 2
        q += 8 if ln == 0xffff else 2 * ln
    return q

def _props(d, q, count):
    for _ in range(count):
        pid, t, n = struct.unpack_from('<IHH', d, q); q += 8
        sz = SIZES[t]
        q = sz(d, q, n) if callable(sz) else q + sz * n
    return q

def _struct(d, q, n):
    q += 4                                     # the struct's type
    for _ in range(n):
        c, = struct.unpack_from('<H', d, q); q += 2
        q = _props(d, q, c)
    return q

SIZES.update({0x13: 2, 0x10: 16, 0x0f: 8, 0x11: 8, 0x12: _text, 0x14: _struct})

# the game's own sizes (its property skipper 0x0082b160 and its table at 0x0082b2f0)
SIZES.clear()
SIZES.update({2: 1, 3: 1, 7: 1, 4: 2, 8: 2, 0x13: 2, 5: 4, 9: 4, 0xb: 4, 6: 8, 0xa: 8, 0xc: 8, 0xf: 8, 0x11: 8,
              0xe: 16, 0x10: 16, 0x12: _text, 0x14: _struct})

def remap_props(data, q, count, f, out):
    """Copy `count` properties from data[q:], rewriting object references (type 0x13) through f; returns new q."""
    for _ in range(count):
        pid, t, n = struct.unpack_from('<IHH', data, q); out += data[q:q + 8]; q += 8
        if t == 0x13:
            for k in range(n):
                r, = struct.unpack_from('<H', data, q); out += struct.pack('<H', r if r == 0xffff else f(r)); q += 2
        elif t == 0x14:
            out += data[q:q + 4]; q += 4
            for k in range(n):
                c, = struct.unpack_from('<H', data, q); out += data[q:q + 2]; q += 2
                q = remap_props(data, q, c, f, out)
        else:
            sz = SIZES[t]; e = sz(data, q, n) if callable(sz) else q + sz * n
            out += data[q:e]; q = e
    return q

def block_bytes(idx, flags, props_raw_count, body, f):
    """A property block, its object index and references rewritten through f. body: the props' bytes."""
    out = bytearray(struct.pack('<HHH', 0x5ff5, f(idx), flags))
    remap_props(body, 0, props_raw_count, f, out)
    return bytes(out)

def write(L, extra_textures, new_blocks, new_classes):
    """Rebuild a layout: L as parse() read it, with textures appended (keys), objects appended (classes) and blocks
    (list of (index, flags, count, body) in the NEW numbering) added; existing indices past the textures shift."""
    a, b, h, o = L['counts']; head = L['head']; shift = len(extra_textures)
    f = lambda r: r + shift if r >= a + b else r
    out = bytearray(struct.pack('<IHHHHH', 0xE3FE3FB8, L['ver'], a, b + shift, h, o + len(new_classes)))
    keys_end = 14 + 12 * a + 12 * b
    out += head[14:keys_end] + b''.join(extra_textures) + head[keys_end:]
    out += struct.pack('<%dI' % (o + len(new_classes)), *(L['classes'] + new_classes))
    for idx, flags, props, raw in L['blocks']:
        out += block_bytes(idx, flags, len(props), raw[6:], f)
    for idx, flags, count, body in new_blocks:
        out += struct.pack('<HHH', 0x5ff5, idx, flags) + body
    out += L['tail']
    return bytes(out)
