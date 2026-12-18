#!/usr/bin/env python3
"""Generate data/functions.tsv, Ribosome's table of game functions, from a spore-decomp checkout.

Every row is one function of the 2024 executables: its name, its address in Spore (SporeBin) and in Galactic
Adventures (SporebinEP1), its size, and a fingerprint Ribosome checks in memory before it hooks the function
(the SHA-256 of its bytes with the address-holding bytes zeroed, as the decompilation's byte-match check computes
it). Only facts go in: names, addresses, sizes and hashes; no code.

Sources, in spore-decomp:
  tools/ci/fingerprints.jsonl   size, mask and masked SHA-256 of every function (base Spore)
  **/manifest.txt, equivalent.txt   functions rebuilt byte-exact or proven equivalent: address and symbol
  symbols/pdb_names.json        names from the developers' debug database, placed on retail addresses
  symbols/slices/*.txt          more of those names: the rows a slice's migration named "from the dev publics"
                                (a callee of a function rebuilt byte-exact, whose call the debug database names)
And, from this repository, tools/names.tsv: names Ribosome places on functions spore-decomp has no name for yet,
or a wrong one, each with its evidence (source "ribosome").
  work/ga_map.json              base Spore -> Galactic Adventures address map (the maintainer's local file)

Names: the developers' name when the debug database places one on the address, otherwise the readable form of
the decompilation's symbol (placeholders such as FUN_00abcdef are skipped). Where two functions share a name
(overloads), each row also carries the signature, and Ribosome asks for it.

Usage: tools/gen_addresses.py --decomp ~/Documents/Projects/spore-decomp [--ga-map FILE] [--out data/functions.tsv]
"""
import argparse
import gzip
import json
import os
import re
import shutil
import subprocess
import sys

HEX8 = re.compile(r"^[0-9a-fA-F]{8}$")


def read_jsonl(path):
    opener = gzip.open if path.endswith(".gz") else open
    with opener(path, "rt") as f:
        for line in f:
            if line.strip():
                yield json.loads(line)


def matched_symbols(decomp):
    """va -> (symbol, status) from every manifest.txt and equivalent.txt under match/ and src/game/"""
    out = {}
    for top in ("match", os.path.join("src", "game")):
        for root, _, files in os.walk(os.path.join(decomp, top)):
            for name, status in (("manifest.txt", "exact"), ("equivalent.txt", "equivalent")):
                if name not in files:
                    continue
                for line in open(os.path.join(root, name), encoding="utf-8", errors="replace"):
                    parts = line.split()
                    if len(parts) < 3 or line.startswith("#") or not HEX8.match(parts[2]):
                        continue
                    va = parts[2].lower()
                    if va not in out or status == "exact":
                        out[va] = (parts[1], status)
    return out


def undecorate(symbols):
    """mangled -> readable declaration, through llvm-undname"""
    tool = shutil.which("llvm-undname") or "/opt/homebrew/opt/llvm/bin/llvm-undname"
    mangled = sorted({s for s in symbols if s.startswith("?")})
    if not mangled or not os.path.exists(tool):
        if mangled:
            print("llvm-undname not found: decorated names are kept as they are", file=sys.stderr)
        return {}
    res = subprocess.run([tool], input="\n".join(mangled) + "\n", capture_output=True, text=True)
    lines = [l for l in res.stdout.splitlines() if l.strip()]
    out = {}
    for i in range(0, len(lines) - 1, 2):
        if lines[i].startswith("?") and not lines[i + 1].startswith("?"):
            out[lines[i]] = lines[i + 1]
    return out


CALLCONV = re.compile(r"\b(__thiscall|__cdecl|__stdcall|__fastcall)\s+")


def split_decl(decl):
    """'public: virtual void __thiscall SP::cCombatant::TakeHit(float, ...)' -> ('SP::cCombatant::TakeHit', decl)"""
    m = CALLCONV.search(decl)
    rest = decl[m.end():] if m else decl
    depth, cut = 0, len(rest)
    for i, c in enumerate(rest):  # the name ends at the first '(' outside template arguments
        if c == "<":
            depth += 1
        elif c == ">":
            depth -= 1
        elif c == "(" and depth == 0:
            cut = i
            break
    return rest[:cut].strip(), decl


PLACEHOLDER = re.compile(r"(^|::)(FUN|sub|thunk|LAB|DAT)_[0-9a-fA-F]{6,8}$|_[0-9a-fA-F]{8}$")


DEV_ROW = re.compile(r"^([0-9a-fA-F]{8})\s+\S+\s+#\s+([A-Za-z_][\w:~<>,* ]*?)\s+\(.*named from the dev publics")


def dev_slice_names(decomp):
    """va -> name from symbols/slices/*.txt rows named from the developers' debug database"""
    out = {}
    d = os.path.join(decomp, "symbols", "slices")
    if not os.path.isdir(d):
        return out
    for f in sorted(os.listdir(d)):
        if not f.endswith(".txt"):
            continue
        for line in open(os.path.join(d, f), encoding="utf-8", errors="replace"):
            m = DEV_ROW.match(line)
            if m and not PLACEHOLDER.search(m.group(2)):
                out.setdefault(m.group(1).lower(), m.group(2))
    return out


def own_names():
    """va -> name from tools/names.tsv"""
    out = {}
    for line in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "names.tsv"), encoding="utf-8"):
        f = line.rstrip("\n").split("\t")
        if line.startswith("#") or len(f) < 3 or not HEX8.match(f[0]):
            continue
        out[f[0].lower()] = f[1]
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--decomp", required=True)
    ap.add_argument("--ga-map")
    ap.add_argument("--out", default=os.path.join(os.path.dirname(__file__), "..", "data", "functions.tsv"))
    a = ap.parse_args()
    decomp = os.path.expanduser(a.decomp)
    ga_path = a.ga_map or os.path.join(decomp, "work", "ga_map.json")

    fps = {}
    for name in ("fingerprints.jsonl", "fingerprints.jsonl.gz"):
        p = os.path.join(decomp, "tools", "ci", name)
        if os.path.exists(p):
            fps = {fp["va"]: fp for fp in read_jsonl(p)}
            break
    if not fps:
        sys.exit("no tools/ci/fingerprints.jsonl in " + decomp)
    pdb = json.load(open(os.path.join(decomp, "symbols", "pdb_names.json")))
    dev = dev_slice_names(decomp)
    own = own_names()
    matched = matched_symbols(decomp)
    ga = json.load(open(ga_path)) if os.path.exists(ga_path) else None
    pairs = ga["pairs"] if ga else {}
    readable = undecorate(s for s, _ in matched.values())

    rows = []
    for va, fp in fps.items():
        sym, status = matched.get(va, (None, None))
        decl = readable.get(sym, "") if sym else ""
        name, source = None, None
        if va in own:  # first: also where the debug database's name is wrong (identical code folded together)
            name, source = own[va], "ribosome"
        elif va in pdb:
            name, source = pdb[va]["name"], "pdb"
        elif va in dev:
            name, source = dev[va], "pdb"
        if sym:
            n = split_decl(decl)[0] if decl else sym
            if not name and not PLACEHOLDER.search(n) and not n.startswith("?"):
                name, source = n, status
            elif name:
                source = source + "+" + status
            if decl and name and split_decl(decl)[0] != name:
                decl = ""  # the decompilation's symbol names something else: don't mix signatures
        if not name:
            continue
        g = pairs.get(va)
        ga_va = g[0] if g and g[1] != "similar" else "-"
        mask = ",".join("%d+%d" % (s, n) for s, n in fp["mask"])
        rows.append((name, va, ga_va, fp["size"], fp["sha256"][:16], mask or "-", source, decl or "-"))

    rows.sort()
    out = os.path.abspath(a.out)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write("# Ribosome function table, generated by tools/gen_addresses.py from spore-decomp. Do not edit.\n")
        f.write("# name\tspore\tga\tsize\tsha256_16\tmask\tsource\tdeclaration\n")
        for r in rows:
            f.write("\t".join(str(x) for x in r) + "\n")
    names = {}
    for r in rows:
        names[r[0]] = names.get(r[0], 0) + 1
    print("%d functions, %d names (%d shared by overloads); %d with a Galactic Adventures address -> %s" % (
        len(rows), len(names), sum(1 for n in names.values() if n > 1), sum(1 for r in rows if r[2] != "-"), out))


if __name__ == "__main__":
    main()
