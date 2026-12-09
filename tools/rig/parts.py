# A creature's part list (type 0x1a99b06b, magic 0x48657ed3; Spore 0x004bf9f0 reads it, 0x004bfb20 writes it): what the
# editor saves. Header (magic, version 5, part count, 0), a run-length coded 0x80-byte head, then the parts, 0x1d8 bytes
# each, run-length coded as one piece. parse(bytes) -> (head, [part bytearrays]); build(head, parts) -> bytes.
import struct, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import runtime
SIZE = 0x1d8

def parse(d):
    magic, version, n, _ = struct.unpack_from('<4I', d, 0)
    assert magic == 0x48657ed3 and version == 5, (hex(magic), version)
    head, o = runtime.rle(d, 16, 0x80)
    body, o = runtime.rle(d, o, n * SIZE)
    assert o == len(d), (o, len(d))
    return bytearray(head), [bytearray(body[i * SIZE:(i + 1) * SIZE]) for i in range(n)]

def pack(data):
    """The run-length coding runtime.rle reads: 0xfe n repeats the previous byte n times, 0xfe 0 is a plain 0xfe."""
    out = bytearray(); i = 0; chunks = bytearray()
    while i < len(data):
        b = data[i]; out += b'\xfe\x00' if b == 0xfe else bytes([b]); i += 1
        run = 0
        while i + run < len(data) and data[i + run] == b and run < 0xff: run += 1
        if run > 2 or (b == 0xfe and run): out += bytes([0xfe, run]); i += run
    return struct.pack('<H', len(out)) + bytes(out) if len(out) < 0x10000 else None

def build(head, parts):
    return struct.pack('<4I', 0x48657ed3, 5, len(parts), 0) + pack(head) + pack(b''.join(bytes(p) for p in parts))
