#!/usr/bin/env python3
# Import a glTF model as a Spore creature's look: writes a Ribosome mod folder whose package replaces the creature's
# baked model, textures and stored skeleton. The game animates it with its own creature animations.
#
#   python3 tools/import/import_model.py MODEL.glb --id 0x294157de --base-skeleton creature.rt --base-model bake.gmdl \
#           --joints joints.json --out mods/cat [--name cat] [--yaw -90] [--smooth 10] [--merge 0:2,1:2]
#
#   --id             the creature's instance id (its records' key in EditorSaves.package).
#   --base-skeleton  the creature's stored skeleton (type 0x0f43029a), or PACKAGE:ID to read it from a package.
#   --base-model     any baked creature model (.gmdl, from Ribosome's exports folder): its vertex format and materials.
#   --joints         where the model's joints are: {"spine": [[x,y,z] per spine block, head first],
#                    "limbs": {"block": [x,y,z]}, "parts": {"block": [x,y,z]},
#                    "placement": {"yaw": degrees, "min": [x,y,z], "max": [x,y,z]}}. Without it the skeleton is kept.
#   --keep           also leave model.gmdl and skeleton.rt in the folder (for tools/rig/replay.py).
# Needs Blender (BLENDER=path, or /Applications/Blender.app).
import argparse, json, os, shutil, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'rig'))
import dbpf

def blender():
    for c in (os.environ.get('BLENDER'), shutil.which('blender'), '/Applications/Blender.app/Contents/MacOS/Blender'):
        if c and os.path.exists(c): return c
    sys.exit("Blender not found: set BLENDER to its executable")

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('model'); ap.add_argument('--id', required=True); ap.add_argument('--out', required=True)
    ap.add_argument('--base-skeleton', required=True); ap.add_argument('--base-model', required=True)
    ap.add_argument('--joints'); ap.add_argument('--name'); ap.add_argument('--title'); ap.add_argument('--texture')
    ap.add_argument('--texture-id', default='0xca7f0001'); ap.add_argument('--yaw', type=float)
    ap.add_argument('--smooth', type=int, default=0); ap.add_argument('--merge', default=''); ap.add_argument('--spine-smooth', type=int, default=30)
    ap.add_argument('--color-alpha', type=float, default=255); ap.add_argument('--normal-alpha', type=float, default=26)
    ap.add_argument('--keep', action='store_true')
    a = ap.parse_args()
    tmp = tempfile.mkdtemp(prefix='ribosome-import-')
    try:
        skel = a.base_skeleton
        if not os.path.exists(skel) and ':' in skel:                # PACKAGE:ID
            pkg, cid = skel.rsplit(':', 1); cid = int(cid, 16)
            hit = [e for e in dbpf.index(pkg) if e[0] == 0x0f43029a and e[2] == cid]
            if not hit: sys.exit("no stored skeleton for 0x%08x in %s" % (cid, pkg))
            skel = os.path.join(tmp, 'base.rt'); open(skel, 'wb').write(dbpf.read(open(pkg, 'rb'), hit[0]))
        job = dict(model=os.path.abspath(a.model), id=a.id, out=os.path.abspath(a.out), base_skeleton=os.path.abspath(skel),
                   base_model=os.path.abspath(a.base_model), joints=os.path.abspath(a.joints) if a.joints else None,
                   name=a.name or os.path.basename(os.path.normpath(a.out)), texture_id=a.texture_id, smooth=a.smooth, spine_smooth=a.spine_smooth,
                   merge=dict(p.split(':') for p in a.merge.split(',') if p), color_alpha=a.color_alpha,
                   normal_alpha=a.normal_alpha, keep=a.keep)
        if a.title: job['title'] = a.title
        if a.texture: job['texture'] = os.path.abspath(a.texture)
        if a.yaw is not None: job['yaw'] = a.yaw
        jp = os.path.join(tmp, 'job.json'); json.dump(job, open(jp, 'w'))
        r = subprocess.run([blender(), '-b', '--factory-startup', '-P', os.path.join(HERE, 'build.py'), '--', jp],
                           capture_output=True, text=True)
        keep = ('base model', 'skeleton:', 'tip of', 'weighting', 'model:', 'placed', 'welded', 'jaw:', 'heat weights', 'left zero', 'limb ', 'wrote ')
        for line in r.stdout.splitlines():
            if line.startswith(keep): print(line)
        if r.returncode or 'wrote ' not in r.stdout:
            sys.stderr.write(r.stdout[-3000:] + r.stderr[-3000:]); sys.exit("import failed")
    finally:
        shutil.rmtree(tmp, ignore_errors=True)

if __name__ == '__main__':
    main()
