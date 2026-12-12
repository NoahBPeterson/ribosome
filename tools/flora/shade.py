# A flora part's texture in the creature parts' format: Maxis shipped each flora part's paint-region map (0x02424657:
# channels mark the regions, dark lines the veins and edges) but no color texture, and a creature part's texture is gray
# shading the paint multiplies. So: gray from the map's structure (regions light, lines and gaps darker), in the
# A8R8G8B8 container of the part's 0x02424656 raster, with every mip level.
import struct, sys, os
import numpy as np
from PIL import Image, ImageFilter
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'rig'))
import rw4, tex

def shading(regions):
    a = np.asarray(regions.convert('RGB')).astype(float) / 255
    v = a.max(2)                                     # how strongly a region is marked
    v = (v - v.min()) / max(v.max() - v.min(), 1e-6)
    blur = np.asarray(Image.fromarray((v * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(3))).astype(float) / 255
    # in the creature parts' range (their textures average about 65 of 255: the paint's tint needs a dark texture,
    # a bright one washes it out to white outside paint mode): soft body, veins and edges a little darker
    g = 0.16 + 0.16 * blur + 0.12 * (v - blur)
    return np.clip(g * 255, 0, 255).astype(np.uint8)

def texture(container, regions_rw4):
    """container: the part's A8R8G8B8 .rw4 (0x02424656); regions_rw4: its 0x02424657. -> a .rw4 holding our raster."""
    S = rw4.sections(container); r = next(s for s in S if s['tc'] == 0x20003); b = r['body']
    if struct.unpack_from('<I', b, 0)[0] != 0x15: return None
    w, h = struct.unpack_from('<HH', b, 12); mips = b[17]
    g = Image.fromarray(shading(tex.image(regions_rw4))).resize((w, h), Image.LANCZOS)
    data = bytearray()
    for m in range(mips):
        mw, mh = max(1, w >> m), max(1, h >> m); px = np.asarray(g.resize((mw, mh), Image.LANCZOS))
        data += np.dstack([px, px, px, px]).astype(np.uint8).tobytes()        # B, G, R, A all the same gray
    bi = struct.unpack_from('<I', b, 28)[0]
    if len(data) != S[bi]['size']: return None
    out = bytearray(container); start = struct.unpack_from('<I', container, 0x44)[0] + S[bi]['pos']
    out[start:start + len(data)] = data
    return bytes(out)
