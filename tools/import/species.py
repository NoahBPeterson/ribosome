#!/usr/bin/env python3
# Make a new species out of a creature that exists: the records Spore lists a creature by, under an id and a name of
# their own, so an imported model no longer takes over the creature it was made from.
#   python3 species.py --from PACKAGE:ID --id NEWID --name "Kitty Cat" --skeleton base.rt --joints joints.json \
#           --look MOD.package --thumbnail 128.png --picture 256.png --out OUT.package [--swap 0xOLD:0xNEW ...]
#   --skeleton  the creature's stored skeleton before its joints were moved; --joints as import_model.py's. The part
#               list's parts move to the same places, so a skeleton made from it again comes out the same.
#   --look      a package import_model.py wrote for NEWID: its model, textures and skeleton.
#   --swap      use another part in place of one: rigblock instance ids. A swapped pair is put on the middle line.
import argparse, json, os, struct, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(HERE, '..', 'rig'))
import creature, dbpf, parts, runtime

def rename(meta, cid, name):
    """The metadata record (0x030bdee3, big-endian): its own id and the creation's name (UTF-16, after the author's)."""
    m = bytearray(meta)
    at = m.find(struct.pack('>I', 0x2b978c46)); assert at >= 0, "no key in the metadata"
    struct.pack_into('>I', m, at + 8, cid)
    o = 0x50                                       # the author's name, then the creation's: a length, then UTF-16
    n, = struct.unpack_from('>I', m, o); o += 4 + 2 * n
    n, = struct.unpack_from('>I', m, o)
    return bytes(m[:o]) + struct.pack('>I', len(name)) + name.encode('utf-16-le') + bytes(m[o + 4 + 2 * n:])

def swap_blocks(rt, swaps):
    """Swap rigblocks in a stored skeleton; returns the new bytes and which blocks changed."""
    d = bytearray(rt); o = 24 if struct.unpack_from('<I', d, 4)[0] >= 10 else 20
    _, o = runtime.rle(bytes(d), o, 0x80); _, blocks = runtime.parse(rt); hit = []
    for k in range(len(blocks)):
        at = o + k * 0x8c + 0x84
        i, g = struct.unpack_from('<I', d, at + 4)[0], struct.unpack_from('<I', d, at)[0]
        for old, new in swaps:
            if i == old or (g == old): struct.pack_into('<I', d, at + 4 if i == old else at, new); hit.append(k)
    return bytes(d), hit

def retag(rt, old, new):
    """Change an ability tag in a stored skeleton (4 letters each, after the blocks): "herb" to "carn" for a mouth
    that now eats meat. They must agree with the summary's diet, or the creature stage never finishes loading."""
    v10 = struct.unpack_from('<I', rt, 4)[0] >= 10
    ne, nv = struct.unpack_from('<2I', rt, 8); _, o = runtime.rle(rt, 24 if v10 else 20, 0x80); o += ne * 0x8c
    tags = [rt[o + 4 * i:o + 4 * i + 4] for i in range(nv)]
    a, b = old.encode(), new.encode()
    assert a in tags or a[::-1] in tags, "no tag " + old
    tags = [b if t == a else b[::-1] if t == a[::-1] else t for t in tags]
    return rt[:o] + b''.join(tags) + rt[o + 4 * nv:]

def move_parts(bem, old_rt, joints, swaps):
    """The part list with every part moved to where the joints file puts its block."""
    head, ps = parts.parse(bem); _, blocks = runtime.parse(old_rt)
    to = {k: v for k, v in enumerate(joints.get('spine', []))}
    to.update({int(k): v for s in ('limbs', 'parts') for k, v in joints.get(s, {}).items()})
    moved = 0; used = set()
    for p in ps:
        pos = struct.unpack_from('<3f', p, 0x14)
        best = min((k for k in range(len(blocks)) if k not in used), key=lambda k: sum((a - b) ** 2 for a, b in zip(pos, blocks[k]['tr'])))
        if sum((a - b) ** 2 for a, b in zip(pos, blocks[best]['tr'])) < 1e-3:            # (the two files differ by a small shift)
            used.add(best)
            if best in to: struct.pack_into('<3f', p, 0x14, *to[best]); moved += 1
        i, = struct.unpack_from('<I', p, 4)
        for old, new in swaps:
            if i == old: struct.pack_into('<I', p, 4, new)
    print("part list: %d parts, %d moved" % (len(ps), moved))
    return parts.build(head, ps)

if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    for a in ('from', 'id', 'name', 'skeleton', 'joints', 'look', 'thumbnail', 'picture', 'out'): ap.add_argument('--' + a, required=True)
    ap.add_argument('--summary', help="a summary record (0x02d5c9af) to list it with: the Sporepedia shows only creations that have one")
    ap.add_argument('--part-list', help='a part list (0x1a99b06b) to use as it is, instead of the creature\'s own with its parts moved')
    ap.add_argument('--model-props', help='any baked creature\'s 0x00b1b104-40626200 record: the template for its property lists')
    ap.add_argument('--swap', action='append', default=[])
    ap.add_argument('--retag', action='append', default=[], help='old:new ability tag in the skeleton, such as herb:carn')
    a = vars(ap.parse_args())
    pkg, src = a['from'].rsplit(':', 1); cid = int(a['id'], 16)
    recs = creature.records(pkg, int(src, 16)); joints = json.load(open(a['joints']))
    swaps = [tuple(int(x, 16) for x in s.split(':')) for s in a['swap']]
    f = open(a['look'], 'rb'); items = [(e[0], e[1], e[2], dbpf.read(f, e)) for e in dbpf.index(a['look'])]
    items = [(t, g, i, swap_blocks(d, swaps)[0] if t == creature.SKELETON else d) for t, g, i, d in items]
    for r in a['retag']:
        items = [(t, g, i, retag(d, *r.split(':')) if t == creature.SKELETON else d) for t, g, i, d in items]
    items += [(creature.PARTS, creature.CREATURES, cid, open(a['part_list'], 'rb').read() if a['part_list'] else move_parts(recs[(creature.PARTS, creature.CREATURES)], open(a['skeleton'], 'rb').read(), joints, swaps)),
              (creature.METADATA, creature.CREATURES, cid, rename(recs[(creature.METADATA, creature.CREATURES)], cid, a['name'])),
              (creature.PICTURE, 0x40626200, cid, open(a['thumbnail'], 'rb').read()),
              (creature.PICTURE, 0x40626201, cid, open(a['picture'], 'rb').read())]
    if a['model_props']:
        g = next(d for t, grp, i, d in items if t == creature.MODEL); refs, = struct.unpack_from('>I', g, 4)
        box = struct.unpack_from('<6f', g, 8 + 12 * refs + 4)
        for grp, d in creature.model_props(cid, open(a['model_props'], 'rb').read(), box[:3], box[3:]).items():
            items.append((creature.PROPS, grp, cid, d))
    if a['summary']: items.append((creature.SUMMARY, creature.CREATURES, cid, open(a['summary'], 'rb').read()))
    dbpf.write(a['out'], items)
    print("wrote %s: %d records for %s (0x%08x)" % (a['out'], len(items), a['name'], cid))
