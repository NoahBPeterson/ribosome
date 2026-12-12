# Decode a Spore binary property list (.prop): id, type, value(s).
import struct, sys
SZ = {1:1,2:1,5:1,6:1,7:2,8:2,9:4,0xa:4,0xb:8,0xc:8,0xd:4,0xe:8,0x20:12,0x30:8,0x31:12,0x32:12,0x33:16,0x34:16,0x38:None,0x39:24}
def parse(b):
    global SPANS
    n, = struct.unpack_from('>I', b, 0); o = 4; out = []; SPANS = []
    for _ in range(n):
        start = o
        pid, t, fl = struct.unpack_from('>IHH', b, o); o += 8
        arr = fl & 0x30
        if arr:
            cnt, isz = struct.unpack_from('>II', b, o); o += 8
        else: cnt, isz = 1, None
        vals = []
        for i in range(cnt):
            if t in (0x12, 0x13):
                if arr and isz == 0x10 or (not arr):
                    l, = struct.unpack_from('>I', b, o); o += 4
                else:
                    l, = struct.unpack_from('>I', b, o); o += 4
                w = 1 if t == 0x12 else 2
                s = b[o:o+l*w]; o += l*w
                vals.append(s.decode('utf-16-le' if w == 2 else 'latin1'))
            elif t == 0x22:  # text: table id, instance, 512 bytes inline
                tid, inst = struct.unpack_from('<II', b, o); o += 8
                s = b[o:o+512]; o += 512
                vals.append((hex(tid), hex(inst), s.decode('utf-16-le').split('\0')[0]))
            elif t == 0x20:
                inst, typ, grp = struct.unpack_from('<III', b, o); o += 12
                if not arr: o += 4
                vals.append('%08x!%08x.%08x' % (grp, inst, typ))
            elif t == 0x38:
                o += 56; vals.append('transform')
            else:
                sz = SZ[t]; raw = b[o:o+sz]; o += sz
                if not arr and t in (0x31, 0x32): o += 4
                if not arr and t == 0x30: o += 8
                if t == 1: vals.append(bool(raw[0]))
                elif t in (9,): vals.append(struct.unpack('>i', raw)[0])
                elif t == 0xa: vals.append('0x%08x' % struct.unpack('>I', raw)[0])
                elif t == 0xd: vals.append(round(struct.unpack('>f', raw)[0], 4))
                elif t in (0x30,0x31,0x32,0x33,0x34,0x39): vals.append(tuple(round(x,3) for x in struct.unpack('<%df' % (sz//4), raw)))
                else: vals.append(raw.hex())
        out.append((pid, t, vals)); SPANS.append((pid, start, o))
    return out
if __name__ == '__main__':
    for pid, t, v in parse(open(sys.argv[1], 'rb').read()):
        print('%08x %02x %s' % (pid, t, v if len(v) != 1 else v[0]))

def entries(b):
    """[(id, raw bytes of the whole entry)], to rebuild a list with entries dropped or replaced."""
    parse(b); return [(pid, b[s:e]) for pid, s, e in SPANS]

def build(es):
    return struct.pack('>I', len(es)) + b''.join(r for _, r in es)
