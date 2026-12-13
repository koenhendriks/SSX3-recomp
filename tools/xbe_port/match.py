"""Find a PAL function in another build by content, and map the addresses it uses.

    python match.py PAL_XBE OTHER_XBE PAL_FUNCTIONS_JSON ADDR [ADDR...] [--data 0x...]

For each PAL function start ADDR: its instructions with every address-like
operand masked (immediates and displacements that point into the image,
relative call/jump targets outside the function) are searched in the other
build's code. Exactly one hit = the function. The masked operands of the pair
then give address pairs for free (globals, callees, vtables): --data lists the
PAL addresses wanted from those, each printed with how many uses agree.

Needs capstone (the toolkit's .venv has it). docs/PORTS.md, "Porting".
"""
import argparse
import collections
import json
import struct

import capstone
from capstone import x86 as cx


def sections(d):
    base = struct.unpack_from("<I", d, 0x104)[0]
    n, at = struct.unpack_from("<II", d, 0x11C)
    out = []
    for i in range(n):
        flags, va, vs, raw, rs, name_at = struct.unpack_from("<IIIIII", d, at - base + i * 56)
        name = d[name_at - base:name_at - base + 8].split(b"\0")[0].decode("latin1")
        out.append((name, va, vs, raw, rs))
    return out


def image_range(secs):
    return 0x10000, max(va + vs for _, va, vs, _, _ in secs)


def read(d, secs, va, size):
    for _, sva, _, raw, rs in secs:
        if sva <= va < sva + rs:
            n = min(size, sva + rs - va)
            return d[raw + va - sva: raw + va - sva + n]
    return b""


def masked(md, code, start, lo, hi):
    """(bytes, mask, operands): mask 0 over address-like fields; operands = (offset, size, kind, value)."""
    mask = bytearray(b"\xff" * len(code))
    ops = []
    end = start + len(code)
    for ins in md.disasm(code, start):
        o = ins.address - start
        if ins.disp_size == 4 and ins.disp_offset:
            v = ins.disp & 0xFFFFFFFF
            if lo <= v < hi:
                mask[o + ins.disp_offset:o + ins.disp_offset + 4] = b"\0\0\0\0"
                ops.append((o + ins.disp_offset, "abs", v))
        if ins.imm_size == 4 and ins.imm_offset:
            rel = ins.group(cx.X86_GRP_JUMP) or ins.group(cx.X86_GRP_CALL) or ins.group(cx.X86_GRP_BRANCH_RELATIVE)
            raw = struct.unpack_from("<I", code, o + ins.imm_offset)[0]
            if rel:
                tgt = (ins.address + ins.size + struct.unpack_from("<i", code, o + ins.imm_offset)[0]) & 0xFFFFFFFF
                if not (start <= tgt < end):        # leaves the function
                    mask[o + ins.imm_offset:o + ins.imm_offset + 4] = b"\0\0\0\0"
                    ops.append((o + ins.imm_offset, "rel", tgt))
            elif lo <= raw < hi:
                mask[o + ins.imm_offset:o + ins.imm_offset + 4] = b"\0\0\0\0"
                ops.append((o + ins.imm_offset, "abs", raw))
    return bytes(code), bytes(mask), ops


def find_all(hay, hay_va, code, mask):
    """Every VA in hay where code matches under mask."""
    n = len(code)
    # anchor: the longest unmasked run
    best, cur, at = (0, 0), 0, 0
    for i in range(n + 1):
        if i < n and mask[i]:
            if not cur:
                at = i
            cur += 1
        else:
            if cur > best[0]:
                best = (cur, at)
            cur = 0
    alen, aoff = best
    if alen < 4:
        return None
    anchor = code[aoff:aoff + alen]
    hits, pos = [], hay.find(anchor)
    idx = [i for i in range(n) if mask[i]]
    while pos >= 0:
        s = pos - aoff
        if s >= 0 and s + n <= len(hay) and all(hay[s + i] == code[i] for i in idx):
            hits.append(hay_va + s)
        pos = hay.find(anchor, pos + 1)
    return hits


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("pal")
    ap.add_argument("other")
    ap.add_argument("functions")
    ap.add_argument("addr", nargs="*", type=lambda s: int(s, 16))
    ap.add_argument("--data", nargs="*", default=[], type=lambda s: int(s, 16))
    ap.add_argument("--callers-of", nargs="*", default=[], type=lambda s: int(s, 16),
                    help="also match every PAL function that uses these addresses (to map them)")
    a = ap.parse_args()
    pd, od = open(a.pal, "rb").read(), open(a.other, "rb").read()
    ps, os_ = sections(pd), sections(od)
    lo, hi = image_range(ps)
    funcs = {int(f["start"], 16): int(f["end"], 16) for f in json.load(open(a.functions))}
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    code_secs = [s for s in os_ if s[0] in (".text", "D3D", "D3DX", "XGRPH", "DSOUND", "XPP")]
    hays = [(od[raw:raw + rs], va) for _, va, _, raw, rs in code_secs]
    want = list(a.addr)
    if a.callers_of or a.data:
        need = set(a.callers_of) | set(a.data)
        pat = [struct.pack("<I", v) for v in need]
        for s, e in sorted(funcs.items()):
            c = read(pd, ps, s, e - s)
            if any(p in c for p in pat) and s not in want:
                want.append(s)
    pairs = collections.defaultdict(collections.Counter)
    for s in want:
        if s not in funcs:
            print(f"0x{s:08X}: not a detected PAL function start")
            continue
        code, mask, ops = masked(md, read(pd, ps, s, funcs[s] - s), s, lo, hi)
        hits = []
        for hay, va in hays:
            h = find_all(hay, va, code, mask)
            if h is None:
                hits = None
                break
            hits += h
        if hits is None:
            print(f"0x{s:08X}: too short to match ({len(code)} bytes)")
            continue
        if s in a.addr or len(hits) != 1:
            print(f"0x{s:08X} ({len(code)} bytes, {sum(mask) // 255} fixed): "
                  + (", ".join(f"0x{h:08X} (drift {h - s:+#x})" for h in hits[:6]) or "NO MATCH")
                  + ("" if len(hits) == 1 else f"   <- {len(hits)} hits"))
        if len(hits) != 1:
            continue
        t = hits[0]
        ocode = read(od, os_, t, len(code))
        for off, kind, v in ops:
            if kind == "abs":
                ov = struct.unpack_from("<I", ocode, off)[0]
            else:
                ov = (t + off + 4 + struct.unpack_from("<i", ocode, off)[0]) & 0xFFFFFFFF
            pairs[v][ov] += 1
            pairs[v]["_f"] += 0
    for v in list(a.data) + list(a.callers_of):
        c = pairs.get(v)
        if not c:
            print(f"data 0x{v:08X}: no use in a matched function")
            continue
        tot = sum(n for k, n in c.items() if k != "_f")
        print(f"data 0x{v:08X}: " + ", ".join(f"0x{k:08X} x{n}" for k, n in c.most_common() if k != "_f")
              + f"   ({tot} uses)")


if __name__ == "__main__":
    main()
