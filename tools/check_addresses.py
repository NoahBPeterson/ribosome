#!/usr/bin/env python3
"""Check data/functions.tsv against the Spore decompilation's retail fingerprints.

Every function Ribosome can look up by name carries the fingerprint Ribosome checks in memory before hooking it:
size, masked bytes and the SHA-256 of the rest. They are copied from spore-decomp's tools/ci/fingerprints.jsonl
(the shipped game's functions, measured from the game itself) by tools/gen_addresses.py. This check compares
each row's Spore address, size, mask and hash with that file again, so a table that went stale (or was edited by
hand) fails in CI instead of in the game. Galactic Adventures' addresses come from a map of the two executables
that isn't public; those are checked in the game, where Ribosome verifies every fingerprint before it hooks.

Usage: tools/check_addresses.py [--fingerprints FILE_OR_URL] [--table data/functions.tsv]
  default fingerprints: spore-decomp's main branch on GitHub
"""
import argparse
import gzip
import json
import os
import sys
import urllib.request

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
URL = "https://raw.githubusercontent.com/NoahBPeterson/spore-decomp/main/tools/ci/fingerprints.jsonl"


def fingerprints(source):
    if source.startswith("https://"):
        with urllib.request.urlopen(source, timeout=120) as r:
            data = r.read()
    else:
        with open(source, "rb") as f:
            data = f.read()
    if data[:2] == b"\x1f\x8b":
        data = gzip.decompress(data)
    out = {}
    for line in data.decode("utf-8").splitlines():
        if line.strip():
            fp = json.loads(line)
            out[fp["va"].lower()] = fp
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--fingerprints", default=URL)
    ap.add_argument("--table", default=os.path.join(ROOT, "data", "functions.tsv"))
    a = ap.parse_args()
    fps = fingerprints(a.fingerprints)
    rows = bad = 0
    for n, line in enumerate(open(a.table, encoding="utf-8"), 1):
        if line.startswith("#") or not line.strip():
            continue
        name, spore, ga, size, sha, mask = line.rstrip("\n").split("\t")[:6]
        rows += 1
        fp = fps.get(spore.lower())
        why = None
        if fp is None:
            why = "no retail function starts at this address"
        elif int(size) != fp["size"]:
            why = f"size {size}, retail's is {fp['size']}"
        elif sha != fp["sha256"][:16]:
            why = f"hash {sha}, retail's is {fp['sha256'][:16]}"
        elif (mask if mask != "-" else "") != ",".join("%d+%d" % (s, k) for s, k in fp["mask"]):
            why = "the masked bytes differ from retail's"
        if why:
            bad += 1
            if bad <= 50:
                print(f"{os.path.relpath(a.table, ROOT)}:{n}: {name} at {spore}: {why}")
    print(f"{rows} functions checked against {len(fps)} retail fingerprints: {bad} differ")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
