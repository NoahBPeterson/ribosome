# Spore packages (DBPF 2.0). index(path) -> [(type, group, instance, offset, size, memsize, compressed)];
# read(f, entry) -> the resource's bytes (RefPack-decompressed when needed); write(path, [(type, group, instance, bytes)])
# writes an uncompressed package.
import struct, sys

def index(path):
    f = open(path, 'rb'); h = f.read(96)
    assert h[:4] == b'DBPF', h[:4]
    count, = struct.unpack_from('<I', h, 0x24); isize, = struct.unpack_from('<I', h, 0x2c); ioff, = struct.unpack_from('<I', h, 0x40)
    f.seek(ioff); d = f.read(isize); f.close()
    flags, = struct.unpack_from('<I', d, 0); o = 4
    const = {}
    for bit in range(4):                      # type, group, instance high, (bit 3: unused in practice)
        if flags & (1 << bit): const[bit], = struct.unpack_from('<I', d, o); o += 4
    out = []
    for _ in range(count):
        v = []
        for bit in range(3):
            if bit in const: v.append(const[bit])
            else: v.append(struct.unpack_from('<I', d, o)[0]); o += 4
        inst, off, size, mem, comp, _saved = struct.unpack_from('<IIIIHH', d, o); o += 20
        out.append((v[0], v[1], inst, off, size & 0x7fffffff, mem, comp == 0xffff))
    return out

def refpack(d):
    o = 0; flags = d[0]; o = 2
    if flags & 1: o += 4 if flags & 0x80 else 3
    n = 4 if flags & 0x80 else 3
    size = int.from_bytes(d[o:o + n], 'big'); o += n
    out = bytearray()
    while True:
        b0 = d[o]
        if b0 < 0x80:
            b1 = d[o + 1]; o += 2; lit = b0 & 3; cnt = ((b0 >> 2) & 7) + 3; dist = ((b0 & 0x60) << 3) + b1 + 1
        elif b0 < 0xc0:
            b1, b2 = d[o + 1], d[o + 2]; o += 3; lit = b1 >> 6; cnt = (b0 & 0x3f) + 4; dist = ((b1 & 0x3f) << 8) + b2 + 1
        elif b0 < 0xe0:
            b1, b2, b3 = d[o + 1], d[o + 2], d[o + 3]; o += 4; lit = b0 & 3; cnt = ((b0 & 0x0c) << 6) + b3 + 5
            dist = ((b0 & 0x10) << 12) + (b1 << 8) + b2 + 1
        elif b0 < 0xfc:
            o += 1; lit = ((b0 & 0x1f) << 2) + 4; cnt = 0; dist = 0
        else:
            o += 1; lit = b0 & 3; out += d[o:o + lit]; break
        out += d[o:o + lit]; o += lit
        if cnt:
            if dist >= cnt: s = len(out) - dist; out += out[s:s + cnt]
            else:
                for _ in range(cnt): out.append(out[-dist])
    assert len(out) == size, (len(out), size)
    return bytes(out)

def read(f, e):
    f.seek(e[3]); d = f.read(e[4])
    return refpack(d) if e[6] else d

def write(path, items):
    body = bytearray(); rows = []
    for t, g, i, d in items:
        rows.append(struct.pack('<IIIIIIHH', t, g, i, 96 + len(body), len(d) | 0x80000000, len(d), 0, 1)); body += d
    idx = struct.pack('<II', 4, 0) + b''.join(rows)          # flags 4: every instance's high half is the one constant, 0
    h = bytearray(96); h[:4] = b'DBPF'
    struct.pack_into('<I', h, 4, 2); struct.pack_into('<I', h, 0x24, len(items)); struct.pack_into('<I', h, 0x2c, len(idx))
    struct.pack_into('<I', h, 0x3c, 3); struct.pack_into('<I', h, 0x40, 96 + len(body))
    open(path, 'wb').write(bytes(h) + bytes(body) + idx)

if __name__ == '__main__':
    from collections import Counter
    for p in sys.argv[1:]:
        ix = index(p); c = Counter(e[0] for e in ix)
        print(p, len(ix), "resources")
        for t, n in c.most_common(40): print("  0x%08x %6d" % (t, n))
