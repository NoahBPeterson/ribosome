# Decode the raster of a .rw4 (DXT1/3/5 or A8R8G8B8) to a PIL image, via a DDS header.
import struct, io, sys
from PIL import Image
sys.path.insert(0, __import__('os').path.join(__import__('os').path.dirname(__file__), '..', 'rig'))
import rw4
def image(d):
    S = rw4.sections(d); r = next(s for s in S if s['tc'] == 0x20003); b = r['body']
    fmt = bytes(b[:4]); w, h = struct.unpack_from('<HH', b, 12); data = bytes(S[struct.unpack_from('<I', b, 28)[0]]['body'])
    if fmt in (b'DXT1', b'DXT3', b'DXT5'):
        bs = 8 if fmt == b'DXT1' else 16; size = max(1, w // 4) * max(1, h // 4) * bs
        hdr = struct.pack('<4sIIIIIII44xII4s20xI16x', b'DDS ', 124, 0x81007, h, w, size, 0, 1, 32, 4, fmt, 0x1000)
        return Image.open(io.BytesIO(hdr + data[:size])).convert('RGBA')
    return Image.frombuffer('RGBA', (w, h), data[:w * h * 4], 'raw', 'BGRA', 0, 1)
