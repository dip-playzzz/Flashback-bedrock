#!/usr/bin/env python3
"""Check flashback-bedrock's byte signatures against a libminecraftpe.so (aarch64).

Mirrors src/runtime/Scanner.cpp: a pattern must match EXACTLY ONCE across the
executable PT_LOAD segments, at a 4-byte-aligned address, or the mod refuses to load.

usage: verify_signatures.py libminecraftpe.so [src/runtime/SignaturePatterns.hpp]
exit status: 0 = every pattern unique, 1 = at least one failing
"""
import mmap, re, struct, sys

def exec_segments(f):
    h = f.read(64)
    phoff, phentsize, phnum = struct.unpack_from("<QHH", h, 0x20)[0], *struct.unpack_from("<HH", h, 0x36)
    segs = []
    for i in range(phnum):
        f.seek(phoff + i * phentsize)
        p_type, p_flags, p_off, _va, _pa, p_filesz, _msz, _al = struct.unpack("<IIQQQQQQ", f.read(56))
        if p_type == 1 and p_flags & 1 and p_flags & 4 and p_filesz:  # PT_LOAD, R+X
            segs.append((p_off, p_off + p_filesz))
    return segs

def main():
    so = sys.argv[1]
    hpp = sys.argv[2] if len(sys.argv) > 2 else "src/runtime/SignaturePatterns.hpp"
    pats = re.findall(r'\{SignatureId::(\w+), (true|false), "([^"]+)"\}', open(hpp).read())
    with open(so, "rb") as f:
        segs = exec_segments(f)
        f.seek(0)
        mm = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
        bad = 0
        for name, req, text in pats:
            toks = text.split()
            best = (0, 0); i = 0
            while i < len(toks):
                if toks[i] != "?":
                    j = i
                    while j < len(toks) and toks[j] != "?": j += 1
                    if j - i > best[1] - best[0]: best = (i, j)
                    i = j
                else: i += 1
            s, e = best
            lit = bytes(int(t, 16) for t in toks[s:e])
            rx = re.compile(b"".join(b"." if t == "?" else re.escape(bytes([int(t, 16)])) for t in toks), re.S)
            hits = []
            for lo, hi in segs:
                pos = lo
                while len(hits) < 6:
                    k = mm.find(lit, pos, hi)
                    if k < 0: break
                    st = k - s
                    if st >= lo and st % 4 == 0 and rx.match(mm[st:st + len(toks)]): hits.append(st)
                    pos = k + 1
            if len(hits) != 1:
                bad += 1
                print(f"FAIL {'required' if req == 'true' else 'optional'} {name}: {len(hits)} matches {[hex(h) for h in hits]}")
        print(f"{len(pats) - bad}/{len(pats)} signatures unique")
    sys.exit(1 if bad else 0)

main()
