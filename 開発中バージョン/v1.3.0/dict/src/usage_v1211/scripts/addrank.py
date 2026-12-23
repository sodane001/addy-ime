r"""addrank.py <tables> <weights folder of ranktrain.exe> <out tables> [--unit 0.03125] [--least 0.016] [--only all.w] : writes the weights into the version-6 tables (each set gets the model fitted without it)
a table can also be given as a file: addrank.py <in.bin> <x.w> <out.bin>"""
import os, struct, sys
from array import array
LOAD = 0.75
BITS = None  # --class-bits: which features use the classes (as in the training)


def add(src, wfile, dst, unit, least):
    b = open(src, "rb").read(); head = list(struct.unpack_from("<4s4I3f2IfI", b, 0)); assert head[0] == b"ADUS" and head[1] == 6
    r = list(struct.unpack_from("<4I8f4I", b, 48)); slots, pslots, rslots, uslots = head[3], head[8], head[11], r[0]
    end = 112 + 4 * (slots + pslots + rslots + uslots) + 8 * r[12]; assert end + 4 * r[2] + 32 * r[15] == len(b), (end, r[2], len(b)); r[15] = 0
    w = open(wfile, "rb").read(); nd = 7 if 32 + 12 * struct.unpack_from("<I", w, 28)[0] == len(w) else 13; a = struct.unpack_from(f"<{nd}f", w, 0); at = 4 * nd; n = struct.unpack_from("<I", w, at)[0]; assert at + 4 + 12 * n == len(w); entries = {}
    for h, v in struct.iter_unpack("<Qf", w[at + 4:]):
        if abs(v) < least: continue
        q = max(-127, min(127, round(v / unit)))
        if q: entries[h] = q + 128
    wslots = int(len(entries) / LOAD) + 1024; ent = array("I", bytes(4 * wslots)); lost = 0; longest = 0
    for h, v in entries.items():
        p = ((h & 0xFFFFFFFF) * wslots) >> 32; c = h >> 40 or 1; k = 0
        while ent[p] and ent[p] >> 8 != c: p = p + 1 if p + 1 < wslots else 0; k += 1
        longest = max(longest, k)
        if ent[p]: lost += 1; continue  # (two features with the same place and check)
        ent[p] = c << 8 | v
    s = -500 / a[0]
    r = [uslots, r[1], wslots, len(entries) - lost, unit, a[1] / a[0], a[2] / a[0], a[3] / a[0], s * a[4], max(0.0, -s * a[5]), s, 0.2] + r[12:]
    if BITS is not None: r[14] = BITS
    solo = b""
    if nd == 13:  # one clause on its own: capped, rare, own, marked, word, theta
        q = a[6:12]; z = -500 / q[0]; k = [max(0.0, q[1] / q[0]), max(0.0, q[2] / q[0]), max(0.0, q[3] / q[0]), max(0.0, q[4] / q[0]), max(0.0, -z * q[5]), z]; assert z > 0 and max(k[:4]) <= 100 and k[4] <= 10000 and z <= 100000, k
        solo = struct.pack("<8f", *k, 0.0, 0.0); r[15] = 1
    assert all(0 <= x <= 100 for x in r[5:8]) and 0 <= r[8] <= 10000 and r[9] <= 10000 and r[10] <= 100000, r
    if os.path.exists(dst): os.remove(dst)
    with open(dst, "wb") as f:
        f.write(b[:48]); f.write(struct.pack("<4I8f4I", *r)); f.write(b[112:end]); f.write(ent.tobytes()); f.write(solo)
    return f"{len(entries)} weights, {lost} lost, longest run {longest}, {os.path.getsize(dst)} bytes, factors " + " ".join(f"{x:.3f}" for x in r[5:12]) + (" | alone " + " ".join(f"{x:.3f}" for x in struct.unpack("<6f", solo[:24])) if solo else "")


if __name__ == "__main__":
    a = sys.argv[1:]; opt = {}
    for k in ("--unit", "--least", "--only", "--class-bits"):
        if k in a: i = a.index(k); opt[k] = a[i + 1]; del a[i:i + 2]
    if "--class-bits" in opt: BITS = int(opt["--class-bits"])
    unit, least = float(opt.get("--unit", 1 / 32)), float(opt.get("--least", 1 / 64)); src, wf, dst = a
    if src.endswith(".bin"): print(add(src, wf, dst, unit, least)); sys.exit()
    import mkt
    for s in sorted(os.listdir(src)):
        if not os.path.exists(f"{src}\\{s}\\addy_use.bin"): continue
        m = opt.get("--only") or ("all" if s == "ship" else "f" + s[1:] if s[0] == "k" else s) + ".w"
        os.makedirs(f"{dst}\\{s}", exist_ok=True); mkt.link(f"{dst}\\{s}")
        t = add(f"{src}\\{s}\\addy_use.bin", f"{wf}\\{m}", f"{dst}\\{s}\\addy_use.bin", unit, least)
        if s in ("ship", "k0", "d2"): print(s, t)
