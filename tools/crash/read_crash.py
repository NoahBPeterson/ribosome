#!/usr/bin/env python3
"""read_crash: a readable call stack from a Spore crash minidump.

Spore writes "Exception Report <computer> <date> <time> minidump.mdmp" next to SporeApp.exe when it crashes (its own
reporter, with or without mods), and Ribosome writes crashes\\crash <date> <time>.dmp. The game's report names only
the crashing address: the game's code keeps no frame pointers, so its stack walk stops there. This reads the dump's
stack the other way: every value on the crashing thread's stack that points into code, named from Ribosome's
function table (data/functions.tsv, the decompilation's names), for Spore or Galactic Adventures, wherever Windows
loaded the game.

    python3 tools/crash/read_crash.py DUMP [--exe SporeApp.exe] [--dll NAME=PATH ...] [--all]

--exe: the game's executable (an unencrypted one: GOG's, or an analysis image of Steam's). With it, only values
       right after a call instruction are kept, which drops most leftovers of earlier calls; without it, game
       values must at least fall inside a named function.
--dll: a copy of a DLL from the dump (SporeModAPI.dll=..., matched by file name) to check its values the same way.
--all: also list values in Windows' own DLLs.

The output leaves out user names: paths in a user's folder start with %USERPROFILE%.
"""
import argparse
import bisect
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TABLE = os.path.join(ROOT, "data", "functions.tsv")
LINK_BASE = 0x400000

CODES = {
    0xC0000005: "access violation", 0xC00000FD: "stack overflow", 0xC000001D: "illegal instruction",
    0xC0000094: "integer division by zero", 0xC0000409: "stack buffer overrun", 0xC0000374: "heap corruption",
    0xE06D7363: "C++ exception not caught", 0x80000003: "breakpoint",
}


class Dump:
    def __init__(self, path):
        self.d = open(path, "rb").read()
        if self.d[:4] != b"MDMP":
            sys.exit(f"{path}: not a minidump")
        n, rva = struct.unpack_from("<II", self.d, 8)
        self.streams = {}
        for i in range(n):
            t, size, r = struct.unpack_from("<III", self.d, rva + 12 * i)
            self.streams.setdefault(t, (size, r))
        self.mem = []
        if 5 in self.streams:  # MemoryListStream
            _, r = self.streams[5]
            for i in range(struct.unpack_from("<I", self.d, r)[0]):
                start, size, dr = struct.unpack_from("<QII", self.d, r + 4 + 16 * i)
                self.mem.append((start, size, dr))
        if 9 in self.streams:  # Memory64ListStream (full dumps)
            _, r = self.streams[9]
            count, base = struct.unpack_from("<QQ", self.d, r)
            off = base
            for i in range(count):
                start, size = struct.unpack_from("<QQ", self.d, r + 16 + 16 * i)
                self.mem.append((start, size, off))
                off += size
        self.modules = []
        if 4 in self.streams:  # ModuleListStream
            _, r = self.streams[4]
            for i in range(struct.unpack_from("<I", self.d, r)[0]):
                base, size, _, stamp, name_rva = struct.unpack_from("<QIIII", self.d, r + 4 + 108 * i)
                ln = struct.unpack_from("<I", self.d, name_rva)[0]
                path = self.d[name_rva + 4:name_rva + 4 + ln].decode("utf-16le", "replace")
                self.modules.append((base, size, stamp, path))
        self.modules.sort()

    def read(self, address, n=4):
        for start, size, dr in self.mem:
            if start <= address and address + n <= start + size:
                return self.d[dr + address - start:dr + address - start + n]
        return None

    def module(self, address):
        for base, size, stamp, path in self.modules:
            if base <= address < base + size:
                return base, size, stamp, path
        return None

    def exception(self):
        if 6 not in self.streams:
            sys.exit("the dump has no exception record")
        _, r = self.streams[6]
        thread = struct.unpack_from("<I", self.d, r)[0]
        code, flags, _, address, nparams = struct.unpack_from("<IIQQI", self.d, r + 8)
        info = struct.unpack_from("<15Q", self.d, r + 8 + 32)[:nparams]
        csize, crva = struct.unpack_from("<II", self.d, r + 8 + 152)
        regs = {k: struct.unpack_from("<I", self.d, crva + o)[0] for k, o in
                [("edi", 0x9c), ("esi", 0xa0), ("ebx", 0xa4), ("edx", 0xa8), ("ecx", 0xac), ("eax", 0xb0),
                 ("ebp", 0xb4), ("eip", 0xb8), ("esp", 0xc4)]}
        return thread, code, address, info, regs

    def stack_of(self, thread):
        if 3 not in self.streams:
            return None
        _, r = self.streams[3]
        for i in range(struct.unpack_from("<I", self.d, r)[0]):
            tid, _, _, _, _, start, size, _, _, _ = struct.unpack_from("<IIIIQQIIII", self.d, r + 4 + 48 * i)
            if tid == thread:
                return start, start + size
        return None


class Image:
    """Code bytes of a PE file on disk, by RVA."""

    def __init__(self, path):
        self.d = open(path, "rb").read()
        pe = struct.unpack_from("<I", self.d, 0x3c)[0]
        nsec = struct.unpack_from("<H", self.d, pe + 6)[0]
        opt = struct.unpack_from("<H", self.d, pe + 20)[0]
        self.sections = []
        self.encrypted = False
        for i in range(nsec):
            o = pe + 24 + opt + 40 * i
            name = self.d[o:o + 8].rstrip(b"\0")
            vsize, va, rawsize, raw = struct.unpack_from("<IIII", self.d, o + 8)
            self.sections.append((va, max(vsize, rawsize), raw, rawsize))
            self.encrypted |= name == b".bind"

    def read(self, rva, n):
        for va, vsize, raw, rawsize in self.sections:
            if va <= rva and rva + n <= va + rawsize:
                return self.d[raw + rva - va:raw + rva - va + n]
        return None


def after_call(b):
    """Whether the 8 bytes before a return address end with a call instruction."""
    if b is None or len(b) < 8:
        return False
    call = lambda m: (m >> 3) & 7 == 2
    return (b[3] == 0xE8 or
            (b[6] == 0xFF and call(b[7]) and (b[7] >> 6) in (0, 3)) or
            (b[5] == 0xFF and call(b[6]) and (b[6] >> 6) in (0, 1)) or
            (b[4] == 0xFF and call(b[5]) and (b[5] >> 6) == 1) or
            (b[2] == 0xFF and call(b[3]) and ((b[3] >> 6) == 2 or b[3] == 0x15)) or
            (b[1] == 0xFF and call(b[2]) and (b[2] >> 6) in (0, 2) and (b[2] & 7) == 4))


def load_table(column):
    rows = []
    for line in open(TABLE, encoding="utf-8"):
        if line.startswith("#"):
            continue
        f = line.rstrip("\n").split("\t")
        if len(f) > 3 and f[column] != "-":
            rows.append((int(f[column], 16), int(f[3]), f[0]))
    rows.sort()
    return rows, [r[0] for r in rows]


def shorten(path):
    return re.sub(r"(?i)^([a-z]:\\users\\)[^\\]+", r"%USERPROFILE%", path)


def system(path):
    return re.match(r"(?i)^[a-z]:\\windows\\", path) is not None


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("dump")
    ap.add_argument("--exe")
    ap.add_argument("--dll", action="append", default=[])
    ap.add_argument("--all", action="store_true")
    a = ap.parse_args()

    dump = Dump(a.dump)
    exe_mod = next((m for m in dump.modules if m[3].lower().endswith("sporeapp.exe")), None)
    if not exe_mod:
        sys.exit("no SporeApp.exe in the dump's module list")
    exe_base = exe_mod[0]
    ga = "sporebinep1" in exe_mod[3].lower()
    rows, starts = load_table(2 if ga else 1)
    image = Image(a.exe) if a.exe else None
    if image and image.encrypted:
        print("note: that executable is Steam's encrypted one; its code can't be read, so it isn't used\n")
        image = None
    dlls = {}
    for spec in a.dll:
        name, _, path = spec.partition("=")
        dlls[name.lower()] = Image(path)

    def game_name(link):
        i = bisect.bisect_right(starts, link) - 1
        if i >= 0 and link < rows[i][0] + rows[i][1]:
            return rows[i][2], link - rows[i][0]
        return None, 0

    def describe(v):
        m = dump.module(v)
        if not m:
            return f"0x{v:08x} (no module)", None
        base, _, _, path = m
        if base == exe_base:
            link = v - base + LINK_BASE
            name, off = game_name(link)
            text = f"{name}+0x{off:x}  (game {link:08x})" if name else f"game {link:08x} (no name in the table)"
            return text, "game"
        return f"{os.path.basename(path.replace(chr(92), '/'))}+0x{v - base:x}", path

    thread, code, address, info, regs = dump.exception()
    print(f"Game: {'Galactic Adventures' if ga else 'Spore'}, {shorten(exe_mod[3])}")
    if exe_base != LINK_BASE:
        print(f"Loaded at 0x{exe_base:08x}, not 0x00400000: game addresses below are moved back to the usual ones")
    what = CODES.get(code, "exception")
    where, _ = describe(address)
    print(f"\nCrash: {what} (0x{code:08x}) at {where}")
    if code == 0xC0000005 and len(info) >= 2:
        verb = {0: "reading", 1: "writing", 8: "running code at"}.get(info[0], "touching")
        print(f"It was {verb} address 0x{info[1]:08x}")
    if address < 0x10000:
        print("The code jumped to a null address: the caller is the first entry below")
    print("Registers: " + "  ".join(f"{k} {v:08x}" for k, v in regs.items()))

    stack = dump.stack_of(thread)
    top = stack[1] if stack else regs["esp"] + 0x10000
    print(f"\nCall stack (thread {thread}; return addresses found on its stack, innermost first)")
    shown = 0
    for at in range(regs["esp"], top, 4):
        b = dump.read(at)
        if not b:
            break
        v = struct.unpack("<I", b)[0]
        m = dump.module(v)
        if not m:
            continue
        base, _, _, path = m
        if not a.all and system(path):
            continue
        text, kind = describe(v)
        mark = ""
        if kind == "game":
            if image:
                if not after_call(image.read(v - base - 8, 8)):
                    continue
            else:
                name, off = game_name(v - base + LINK_BASE)
                if not name or off == 0:
                    continue
                mark = "  (unverified)"
        else:
            dll = dlls.get(os.path.basename(path.replace("\\", "/")).lower())
            if dll:
                if not after_call(dll.read(v - base - 8, 8)):
                    continue
            else:
                mark = "  (unverified)"
        print(f"  {at:08x}  {text}{mark}")
        shown += 1
        if shown >= 60:
            print("  ... (more)")
            break
    print("Entries far down the list may be left over from earlier calls; the first few are the surest.")

    print("\nOther DLLs in the game (not part of Windows):")
    for base, size, stamp, path in dump.modules:
        if base != exe_base and not system(path):
            print(f"  0x{base:08x}  {shorten(path)}")


if __name__ == "__main__":
    main()
