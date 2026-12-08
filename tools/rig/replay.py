# Blender: skin a baked model (gmdl) with bone palettes captured in game (bones.bin) and render a strip of poses,
# so a rig can be judged offline exactly as the game deforms it.
#   blender -b -P replay.py -- model.gmdl bones.bin out.png [root_bone] [count] [texture.png]
import bpy, os, sys, struct, math, mathutils, numpy as np
argv = sys.argv[sys.argv.index("--") + 1:]
gpath, bpath, out = argv[:3]
root = int(argv[3]) if len(argv) > 3 else 17
count = int(argv[4]) if len(argv) > 4 else 8
tex = argv[5] if len(argv) > 5 else None
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from gmdl import parse
gd = open(gpath, 'rb').read(); ibs, vbs, ms = parse(gd)
# the skinned mesh: biggest vertex buffer with blend indices
mi = max(range(len(ms)), key=lambda m: vbs[ms[m][1]][1] if any(us == 2 for _, _, us, _ in vbs[ms[m][1]][0]) else -1)
f, cnt, st, vd = vbs[ms[mi][1]]; el = {us: off for off, t, us, ix in f if ix == 0}
V = np.frombuffer(vd, np.uint8).reshape(cnt, st)
pos = np.frombuffer(V[:, 0:12].tobytes(), np.float32).reshape(cnt, 3).astype(np.float64)
uv = np.frombuffer(V[:, el[5]:el[5] + 8].tobytes(), np.float32).reshape(cnt, 2)
bi = V[:, el[2]:el[2] + 4].astype(int); bw = V[:, el[1]:el[1] + 4] / 255.0
tris = np.array(ibs[ms[mi][0]]).reshape(-1, 3)
d = np.fromfile(bpath, np.uint8); rec = 8 + 4096; n = len(d) // rec
C = d[:n * rec].reshape(n, rec)[:, 8:].copy().view(np.float32).reshape(n, 256, 4).astype(np.float64)
nb = int(bi.max()) // 3 + 1
ok = [r for r in range(n) if np.abs(C[r, 1:1 + 3 * nb, :3]).max() < 4]
C = C[ok]
_, keep = np.unique(np.round(C[:, 1:1 + 3 * nb].reshape(len(C), -1), 3), axis=0, return_index=True)
C = C[np.sort(keep)]
picks = [-1] + list(np.linspace(0, len(C) - 1, count - 1).astype(int))
import os
if os.environ.get("STRESS"):
    a, b = (int(x) for x in os.environ["STRESS"].split(","))
    def ang(r):
        Ra = C[r, 1 + 3 * a:4 + 3 * a, :3]; Rb = C[r, 1 + 3 * b:4 + 3 * b, :3]
        R = Ra @ np.linalg.inv(Rb); return np.arccos(np.clip((np.trace(R) - 1) / 2, -1, 1))
    order = sorted(range(len(C)), key=ang)[::-1]
    picks = [-1] + order[0:(count - 1) * 25:25]
    print("stress angles", [round(float(np.degrees(ang(r))), 1) for r in picks[1:]])
print("poses", len(C), "picked", list(picks))
bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene
sc.render.engine = 'BLENDER_EEVEE_NEXT' if 'BLENDER_EEVEE_NEXT' in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items] else 'BLENDER_EEVEE'
w = bpy.data.worlds.new("w"); w.color = (0.45, 0.45, 0.5); sc.world = w
mat = bpy.data.materials.new("m"); mat.use_nodes = True
if tex:
    t = mat.node_tree.nodes.new('ShaderNodeTexImage'); t.image = bpy.data.images.load(tex)
    mat.node_tree.links.new(t.outputs[0], mat.node_tree.nodes['Principled BSDF'].inputs[0])
size = np.linalg.norm(pos.max(0) - pos.min(0))
for k, r in enumerate(picks):
    M = C[r, 1:1 + 3 * nb].reshape(nb, 3, 4) if r >= 0 else np.tile(np.eye(3, 4), (nb, 1, 1))
    P = np.zeros_like(pos)
    for j in range(4):
        m = M[bi[:, j] // 3]
        P += bw[:, j:j + 1] * (np.einsum('nij,nj->ni', m[:, :, :3], pos) + m[:, :, 3])
    R = M[root, :, :3]; Rn = R / np.cbrt(np.linalg.det(R))
    P = (P - P.mean(0)) @ Rn if r >= 0 else P - P.mean(0)          # undo the root bone's rotation (rows: R^T applied as P @ R)
    P[:, 1] += k * size * 1.0
    me = bpy.data.meshes.new("p%d" % k); me.from_pydata(P.tolist(), [], tris.tolist())
    uvl = me.uv_layers.new(); uvl.data.foreach_set('uv', np.column_stack([uv[:, 0], 1 - uv[:, 1]])[tris.ravel()].ravel())
    me.materials.append(mat)
    ob = bpy.data.objects.new("p%d" % k, me); sc.collection.objects.link(ob)
    for p in me.polygons: p.use_smooth = True
l = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN")); l.rotation_euler = (0.7, 0.2, 0.9); l.data.energy = 3; sc.collection.objects.link(l)
for name, off, rows in (("side", (0, 0, 0), 1), ("q", None, 1)):
    pass
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera = cam
cam.data.type = 'ORTHO'; width = count * size * 1.0; cam.data.ortho_scale = width
ctr = mathutils.Vector((0, (count - 1) * size / 2, 0))
sc.render.resolution_x = 360 * count; sc.render.resolution_y = 420
for view, dv in (("side", (1, 0, 0.12)), ("other", (-1, 0, 0.12)), ("front", (0.6, -1, 0.3))):
    dv = mathutils.Vector(dv).normalized(); cam.location = ctr + dv * width
    cam.rotation_euler = (ctr - cam.location).to_track_quat('-Z', 'Y').to_euler()
    sc.render.filepath = out.replace('.png', '-%s.png' % view); bpy.ops.render.render(write_still=True)
