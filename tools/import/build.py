# Blender: turn a glTF model into a Spore creature's baked model, textures and skeleton, and write them as a mod.
# Run by import_model.py:  blender -b --factory-startup -P build.py -- job.json
# The creature keeps animating on Spore's own creature rig: its stored skeleton (type 0x0f43029a) is reshaped to the
# model's joints, and the model is weighted to that skeleton's bones with Blender's bone heat.
import bpy, sys, struct, math, os, json
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'rig'))
import dbpf, runtime, rtedit
sys.path.insert(0, HERE)
import creature

job = json.load(open(sys.argv[sys.argv.index("--") + 1]))
outdir = job['out']; name = job['name']; cid = int(job['id'], 16); tid = int(job.get('texture_id', '0xca7f0001'), 16)
os.makedirs(os.path.join(outdir, 'packages'), exist_ok=True)
joints = json.load(open(job['joints'])) if job.get('joints') else {}

# ---- the base model: its vertex format, materials and everything after the meshes are kept ----
d = open(job['base_model'], 'rb').read()
o = 0
def u32():
    global o
    v = struct.unpack_from('<I', d, o)[0]; o += 4; return v
version = u32()
refs = struct.unpack_from('>I', d, o)[0]; o += 4 + refs * 12
mesh_count_at = o
mesh_count = u32()
bmin = np.array(struct.unpack_from('<3f', d, o)); bmax = np.array(struct.unpack_from('<3f', d, o + 12)); o += 28
ibs = []
for _ in range(u32()):
    prim, cnt, bits, nbytes = u32(), u32(), u32(), u32()
    ibs.append((prim, cnt, bits, d[o:o + nbytes])); o += nbytes
fmt_at = o
fmts = []
for _ in range(u32()):
    fmts.append([d[o + 12 * k:o + 12 * k + 12] for k in range(u32())]); o += 12 * len(fmts[-1])
fmt_end = o
vbs = []
for _ in range(u32()):
    f, cnt, nbytes = u32(), u32(), u32()
    vbs.append((f, cnt, d[o:o + nbytes])); o += nbytes
meshes = [(u32(), u32()) for _ in range(mesh_count)]
mat_ids = [u32() for _ in range(mesh_count)]
rest = bytearray(d[o:])
def elements(fi):
    out = {}
    for e in fmts[fi]:
        stream, off, typ, meth, usage, uidx, rw = struct.unpack('<HHBBBBI', e)
        if uidx == 0: out[usage] = (off, typ)
    return out
best = max(range(mesh_count), key=lambda m: vbs[meshes[m][1]][1] if 2 in elements(vbs[meshes[m][1]][0]) else -1)
fi, vcount, vdata = vbs[meshes[best][1]]
el = elements(fi); stride = len(vdata) // vcount
print("base model: %d meshes; the skinned one has %d vertices, stride %d" % (mesh_count, vcount, stride))
# the material's colour texture: (instance, group 0x40622900); the normal map is the same instance in the next group
at = rest.find(struct.pack('<I', 0x40622900))
assert at >= 4, "no creature texture reference in the base model's materials"
struct.pack_into('<I', rest, at - 4, tid)

# ---- the skeleton ----
rt = open(job['base_skeleton'], 'rb').read()
if joints.get('spine') or joints.get('limbs') or joints.get('parts'): rt = rtedit.edit(rt, joints)
_, blocks = runtime.parse(rt)
nspine, nodes, rbones = runtime.skeleton(blocks)
nodes = [np.array(n, float) for n in nodes]
# The bones the model is weighted to: the spine, the limbs, and parts that end a limb (feet, hands). Parts on the spine
# (eyes, mouths) and their own inner bones get no weight.
wb = job.get('weight_bones')
if wb is None:
    wb = [k for k, b in enumerate(blocks) if b['type'] in (5, 3) or (b['type'] == 2 and blocks[b['parent']]['type'] == 3)]
print("skeleton: %d blocks (%d spine)" % (len(blocks), nspine))

# ---- the model ----
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=job['model'])
ob = max((x for x in bpy.context.scene.objects if x.type == 'MESH'), key=lambda x: len(x.data.vertices))
me = ob.data
me.calc_loop_triangles()
uvl = me.uv_layers.active.data
key_to_index = {}
P, N, T, tris = [], [], [], []     # one Spore vertex per (vertex, texture coordinate)
mw = ob.matrix_world
nm = mw.to_3x3().inverted().transposed()
for lt in me.loop_triangles:
    tri = []
    for li in lt.loops:
        loop = me.loops[li]
        uv = tuple(round(c, 6) for c in uvl[li].uv)
        k = (loop.vertex_index, uv)
        if k not in key_to_index:
            key_to_index[k] = len(P)
            P.append(tuple(mw @ me.vertices[loop.vertex_index].co))
            N.append(tuple((nm @ loop.normal).normalized()))
            T.append((uv[0], 1.0 - uv[1]))
        tri.append(key_to_index[k])
    tris.append(tri)
P = np.array(P); N = np.array(N); T = np.array(T); tris = np.array(tris, np.uint32)
print("model: %d vertices, %d triangles" % (len(P), len(tris)))
# Place it: turned to face where the creature faces, standing on the ground, as tall and centred as the joints file
# says (or as the base model is).
pl = joints.get('placement', {})
yaw = math.radians(float(job.get('yaw', pl.get('yaw', 0))))
c, s = math.cos(yaw), math.sin(yaw)
R = np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])
P = P @ R.T; N = N @ R.T
lo = np.array(pl.get('min', bmin), float); hi = np.array(pl.get('max', bmax), float)
cmin, cmax = P.min(0), P.max(0)
scale = (hi[2] - lo[2]) / (cmax[2] - cmin[2])
P[:, :2] = (P[:, :2] - (cmin[:2] + cmax[:2]) / 2) * scale + (lo[:2] + hi[:2]) / 2
P[:, 2] = (P[:, 2] - cmin[2]) * scale + lo[2]
cmin, cmax = P.min(0), P.max(0)
print("placed", cmin.round(3), cmax.round(3), "scale %.3f" % scale)

# ---- the bone segments the heat spreads from ----
# A foot's or hand's bone starts where its limb ends and has no length of its own: it runs to its tip, which the joints
# file gives ("tips": {"block": [x,y,z]}), or else through the middle of the model below and around that joint.
tips = {int(k): np.array(v, float) for k, v in joints.get('tips', {}).items()}
segs = []
ends = [nodes[rbones[k][1]] for k in wb if blocks[k]['type'] == 2]
for k in wb:
    h, t = nodes[rbones[k][0]], nodes[rbones[k][1]]
    if blocks[k]['type'] == 2:
        h = t
        if k in tips: t = tips[k]
        else:
            r = max(h[2] - cmin[2], 1e-3) * 1.5
            dist = np.linalg.norm(P - h, axis=1)
            mine = np.all([dist <= np.linalg.norm(P - e, axis=1) for e in ends], axis=0)   # nearer this joint than another
            near = P[mine & (dist < r) & (P[:, 2] < h[2])]
            t = h + 2 * (near.mean(0) - h) if len(near) else h - np.array([0, 0, r])
            print("tip of bone %d:" % k, t.round(3), "(from %d vertices)" % len(near))
    if np.linalg.norm(t - h) > 1e-5: segs.append((k, h, t))
print("weighting to %d bones" % len(segs))

# ---- weights: bone heat ----
# glTF stores a vertex once per texture seam, so the imported mesh is in pieces; heat doesn't cross between pieces, and
# each would move on its own. Weld by position first: copies of one point then share their weights.
size = float(np.linalg.norm(cmax - cmin))
_, first, weld = np.unique(np.round(P / (size * 1e-5)).astype(np.int64), axis=0, return_index=True, return_inverse=True)
SRC = weld.ravel()
Q = P[first]; nv = len(Q)
welded = [t for t in SRC[tris].tolist() if len(set(t)) == 3]
print("welded %d vertices to %d" % (len(P), nv))
wm = bpy.data.meshes.new("placed"); wm.from_pydata(Q.tolist(), [], welded)
wo = bpy.data.objects.new("placed", wm); bpy.context.scene.collection.objects.link(wo)
ad = bpy.data.armatures.new("rig"); ao = bpy.data.objects.new("rig", ad); bpy.context.scene.collection.objects.link(ao)
bpy.context.view_layer.objects.active = ao; bpy.ops.object.mode_set(mode='EDIT')
for k, h, t in segs:
    eb = ad.edit_bones.new("b%d" % k); eb.head = h.tolist(); eb.tail = t.tolist()
bpy.ops.object.mode_set(mode='OBJECT')
bpy.ops.object.select_all(action='DESELECT'); wo.select_set(True); ao.select_set(True)
bpy.context.view_layer.objects.active = ao
bpy.ops.object.parent_set(type='ARMATURE_AUTO')
smooth = int(job.get('smooth', 0))
if smooth:
    bpy.ops.object.select_all(action='DESELECT'); wo.select_set(True); bpy.context.view_layer.objects.active = wo
    bpy.ops.object.mode_set(mode='WEIGHT_PAINT')
    bpy.ops.object.vertex_group_smooth(group_select_mode='ALL', factor=0.5, repeat=smooth)
    bpy.ops.object.vertex_group_normalize_all(lock_active=False)
    bpy.ops.object.mode_set(mode='OBJECT')
names = {vg.index: int(vg.name[1:]) for vg in wo.vertex_groups}
Wv = [dict() for _ in range(nv)]
for v in wm.vertices:
    for g in v.groups:
        if g.weight > 1e-4: Wv[v.index][names[g.group]] = g.weight
for w in Wv:                                   # "merge": {"from bone": "to bone"} moves one bone's weights to another
    for a, b in job.get('merge', {}).items():
        if int(a) in w: w[int(b)] = w.get(int(b), 0) + w.pop(int(a))
def nearest_bone(p):
    best = None
    for k, h, tl in segs:
        dd = tl - h; t = np.clip(np.dot(p - h, dd) / max(np.dot(dd, dd), 1e-12), 0, 1)
        dist = np.linalg.norm(p - (h + t * dd))
        if best is None or dist < best[0]: best = (dist, k)
    return best[1]
empty = 0
for i in set(SRC):
    if not Wv[i]: Wv[i] = {nearest_bone(Q[i]): 1.0}; empty += 1
print("heat weights: %d vertices, %d left empty (given the nearest bone)" % (nv, empty))
n = len(P)
idx = np.zeros((n, 4), np.uint8); wt = np.zeros((n, 4), np.uint8)
for i in range(n):
    top = sorted(Wv[SRC[i]].items(), key=lambda kv: -kv[1])[:4]
    tot = sum(x for _, x in top)
    q = [int(round(255 * x / tot)) for _, x in top]; q[0] += 255 - sum(q)
    for j, (k, _) in enumerate(top): idx[i, j] = 3 * k; wt[i, j] = q[j]     # the palette holds 3 rows per bone

# ---- tangents along +u ----
tan = np.zeros_like(P)
for a, b, cc in tris:
    e1, e2 = P[b] - P[a], P[cc] - P[a]
    du1, dv1 = T[b] - T[a]; du2, dv2 = T[cc] - T[a]
    det = du1 * dv2 - du2 * dv1
    if abs(det) < 1e-12: continue
    tan[[a, b, cc]] += (e1 * dv2 - e2 * dv1) / det
tan -= N * (tan * N).sum(1, keepdims=True)
tan /= np.maximum(np.linalg.norm(tan, axis=1, keepdims=True), 1e-9)

def ubyte(v): return np.clip(np.round(v * 127.5 + 127.5), 0, 255).astype(np.uint8)
out = np.zeros((n, stride), np.uint8)
def put(usage, arr):
    off = el[usage][0]
    b = np.ascontiguousarray(arr).view(np.uint8).reshape(n, -1)
    out[:, off:off + b.shape[1]] = b
put(0, P.astype(np.float32))
put(3, np.concatenate([ubyte(N), np.zeros((n, 1), np.uint8)], 1))
put(5, T.astype(np.float32))
if 6 in el: put(6, np.concatenate([ubyte(tan), np.zeros((n, 1), np.uint8)], 1))
put(2, idx); put(1, wt)
for usage in el:
    if usage not in (0, 1, 2, 3, 5, 6): print("left zero: vertex element usage", usage)

# ---- the model file: one mesh in the base's format, with its material ----
bits = 16 if n < 65536 else 32
ib_bytes = tris.astype(np.uint16 if bits == 16 else np.uint32).tobytes()
g = bytearray(d[:mesh_count_at])
g += struct.pack('<I', 1)
g += struct.pack('<7f', *cmin, *cmax, float(np.linalg.norm(P - (cmin + cmax) / 2, axis=1).max()))
g += struct.pack('<I', 1) + struct.pack('<4I', 4, len(tris) * 3, bits, len(ib_bytes)) + ib_bytes
g += d[fmt_at:fmt_end]
vb = out.tobytes()
g += struct.pack('<I', 1) + struct.pack('<3I', fi, n, len(vb)) + vb
g += struct.pack('<2I', 0, 0) + struct.pack('<I', mat_ids[best]) + rest
g = bytes(g)

# ---- textures: A8R8G8B8 (D3DFORMAT 21) with every mip level ----
def raster(rgba):
    h, w, _ = rgba.shape
    levels = []
    img = rgba.astype(np.float32)
    while True:
        levels.append(img[:, :, [2, 1, 0, 3]].round().clip(0, 255).astype(np.uint8).tobytes())
        if img.shape[0] == 1 and img.shape[1] == 1: break
        hh, ww = max(1, img.shape[0] // 2), max(1, img.shape[1] // 2)
        img = img[:hh * 2, :ww * 2].reshape(hh, 2, ww, 2, 4).mean((1, 3)) if img.shape[0] > 1 and img.shape[1] > 1 else img[::2, ::2]
    blob = struct.pack('<6I', 1, w, h, len(levels), 8, 21)
    for lv in levels: blob += struct.pack('<I', len(lv)) + lv
    return blob
if job.get('texture'): im = bpy.data.images.load(job['texture'])
else:                                           # the model's own base colour image
    im = None
    for mat in me.materials:
        for node in (mat.node_tree.nodes if mat and mat.use_nodes else []):
            if node.type == 'BSDF_PRINCIPLED' and node.inputs['Base Color'].links:
                src = node.inputs['Base Color'].links[0].from_node
                if src.type == 'TEX_IMAGE': im = src.image
    assert im, "the model has no base colour texture; pass --texture"
w, h = im.size
px = np.array(im.pixels[:], np.float32).reshape(h, w, 4)[::-1] * 255    # Blender's rows are bottom first
color = px.copy(); color[:, :, 3] = float(job.get('color_alpha', 255))
flat = np.zeros((max(1, h // 2), max(1, w // 2), 4), np.float32); flat[:] = (128, 128, 255, float(job.get('normal_alpha', 26)))
color_r, normal_r = raster(color), raster(flat)

# ---- the mod: the creature's records in one package ----
items = creature.baked(cid, g, color_r, normal_r, rt, tid)
dbpf.write(os.path.join(outdir, 'packages', name + '.package'), items)
title = job.get('title', name)
open(os.path.join(outdir, 'mod.luau'), 'w').write('''local mod: RibosomeManifest = {
    id = "local.%s",
    name = %s,
    version = "1.0.0",
    description = %s,
}
return mod
''' % (name, json.dumps(title), json.dumps("An imported model for creature %s: its model, textures and skeleton, in packages/%s.package." % (job['id'], name))))
open(os.path.join(outdir, 'init.luau'), 'w').write('print(%s)\n' % json.dumps("%s: imported model for creature %s" % (name, job['id'])))
if job.get('keep'):                             # the loose files too, for replay.py and a look
    open(os.path.join(outdir, 'model.gmdl'), 'wb').write(g); open(os.path.join(outdir, 'skeleton.rt'), 'wb').write(rt)
print("wrote %s: model %d bytes, textures %dx%d, skeleton %d bytes" % (outdir, len(g), w, h, len(rt)))
