#!/usr/bin/env python3
# A creature's records: everything Spore stores under one creature's instance id, as the game's own prebuilt creatures
# ship them (Spore_Content.package) and as the editor saves them (EditorSaves.package).
#   python3 creature.py list PACKAGE              the creatures in a package (those with a stored skeleton)
#   python3 creature.py extract PACKAGE ID DIR    write one creature's records to DIR as <type>-<group>.bin
#   python3 creature.py pack DIR ID OUT.package   the reverse, under ID (which may be a new one)
import math, os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'rig'))
import dbpf

SKELETON = 0x0f43029a      # the runtime skeleton: spine, limb and part blocks (tools/rig/runtime.py)
PARTS = 0x1a99b06b         # beside every skeleton; believed to be the part list (not decoded yet)
PICTURE = 0x2f7d0004       # PNG: the thumbnail (group 0x40626200) and the large picture (0x40626201)
METADATA = 0x030bdee3
SUMMARY = 0x02d5c9af
MODEL = 0x00e6bce5         # the baked model (tools/rig/gmdl.py), one per level of detail and use
PROPS = 0x00b1b104         # the baked model's property lists (groups 0x40626200 and 0x41626200): its size and its models
RASTER = 0x2f4e681c        # baked textures: colour (group 0x40622900) and normal map (0x40622901)
CREATURES = 0x40626200     # the group of a creature's own records
MODEL_GROUPS = (0x40627100, 0x40627101, 0x40626202, 0x40626203, 0x41626202, 0x41626203)
COLOR, NORMAL = 0x40622900, 0x40622901
OWN = (SKELETON, PARTS, PICTURE, METADATA, SUMMARY, MODEL, RASTER)

def creatures(package):
    return sorted(e[2] for e in dbpf.index(package) if e[0] == SKELETON and e[1] == CREATURES)

def records(package, cid):
    """{(type, group): bytes} for one creature."""
    f = open(package, 'rb')
    return {(e[0], e[1]): dbpf.read(f, e) for e in dbpf.index(package) if e[2] == cid and e[0] in OWN}

def write(package, cid, recs):
    dbpf.write(package, [(t, g, cid, d) for (t, g), d in sorted(recs.items())])

def model_props(cid, template, lo, hi):
    """The two property lists a baked creature has, from another creature's 0x40626200 one: {group: bytes}. Without
    them the game takes a creature with baked models for half baked, and the creature stage never finishes loading."""
    out = {}
    for group, models in ((0x40626200, (0x40627100, 0x40627101, 0x40626202, 0x40626203)),
                          (0x41626200, (0x40627100, 0x40627101, 0x41626202, 0x41626203))):
        d = bytearray(template)
        def value(prop, size):                         # a property: id, type, flags (big-endian), then its value
            at = d.find(struct.pack('>I', prop)); assert at >= 0, hex(prop)
            return at + 8 + size
        reach = math.sqrt(sum(max(abs(a), abs(b)) ** 2 for a, b in zip(lo, hi)))
        for prop in (0x00f9efb9, 0x0254cf89, 0x0254cf8f): struct.pack_into('>f', d, value(prop, 0), reach)
        struct.pack_into('>f', d, value(0x0254cf97, 0), hi[2])
        struct.pack_into('<6f', d, value(0x00f9efba, 8), *lo, *hi)
        for prop, m in zip((0x00f9efbb, 0x00f9efbc, 0x00f9efbd, 0x00f9efbe), models):
            struct.pack_into('<3I', d, value(prop, 0), cid, MODEL, m)
        struct.pack_into('<I', d, value(0x00b2cccb, 0) + 8, group)      # its parent list is the one for its group
        out[group] = bytes(d)
    return out

def baked(cid, model, color, normal, skeleton, texture_id):
    """The records that give a creature a ready-made look: its model under every key the game asks for, its textures
    (under their own id, which the model's material names) and its skeleton."""
    items = [(MODEL, g, cid, model) for g in MODEL_GROUPS]
    return items + [(RASTER, COLOR, texture_id, color), (RASTER, NORMAL, texture_id, normal), (SKELETON, CREATURES, cid, skeleton)]

if __name__ == '__main__':
    cmd = sys.argv[1] if len(sys.argv) > 1 else ''
    if cmd == 'list':
        for c in creatures(sys.argv[2]): print("0x%08x" % c, " ".join("%08x:%d" % (t, len(d)) for (t, g), d in sorted(records(sys.argv[2], c).items())))
    elif cmd == 'extract':
        r = records(sys.argv[2], int(sys.argv[3], 16)); os.makedirs(sys.argv[4], exist_ok=True)
        for (t, g), d in r.items(): open(os.path.join(sys.argv[4], "%08x-%08x.bin" % (t, g)), 'wb').write(d)
        print("%d records" % len(r))
    elif cmd == 'pack':
        r = {}
        for n in sorted(os.listdir(sys.argv[2])):
            if n.endswith('.bin'): t, g = n[:-4].split('-'); r[(int(t, 16), int(g, 16))] = open(os.path.join(sys.argv[2], n), 'rb').read()
        write(sys.argv[4], int(sys.argv[3], 16), r); print("%d records" % len(r))
    else: sys.exit(__doc__ or "usage: creature.py list|extract|pack ...")
