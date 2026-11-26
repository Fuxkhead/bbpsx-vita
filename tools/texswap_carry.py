#!/usr/bin/env python3
"""
texswap_carry.py - keep your texture-editor changes when a map is rebuilt.

The texture editor saves texswap_<map>.txt as "piece number, part, texture number" lines. Rebuilding a map
(make_cw_courtyard.py + convert_level.py) renumbers its pieces and textures, so the old lines would land on the
wrong pieces. This finds each changed piece of the OLD level file in the NEW one (same model, same place, within
0.6 m) and each texture by its name, and writes the lines again with the new numbers.

Usage:
  python3 texswap_carry.py OLD_level.bin NEW_level.bin texswap_old.txt texswap_new.txt

OLD_level.bin must be the level file the changes were made on (the one on the card when you made them).
Standard library only; reads the files, writes only texswap_new.txt.
"""
import struct, sys, math

def read_level(path):
    d = open(path, "rb").read()
    if d[:4] != b"BBL2": raise SystemExit("%s: not a level file (no BBL2)" % path)
    nt, ng, nd, ni, nc = struct.unpack_from("<5I", d, 4); q = 4 + 20 + 12 + nc * 36
    tex = []
    for _ in range(nt):
        L = d[q]; name = d[q + 1:q + 1 + L].decode("utf-8", "replace"); q += 1 + L
        w, h = struct.unpack_from("<HH", d, q); q += 4 + w * h * 4; tex.append(name)
    geo = []                                       # per geometry: vertex count, local bounds
    for _ in range(ng):
        nv, nx = struct.unpack_from("<II", d, q); q += 8
        lo = [1e30] * 3; hi = [-1e30] * 3
        for k in range(nv):
            x, y, z = struct.unpack_from("<3f", d, q + k * 20)
            if x < lo[0]: lo[0] = x
            if x > hi[0]: hi[0] = x
            if y < lo[1]: lo[1] = y
            if y > hi[1]: hi[1] = y
            if z < lo[2]: lo[2] = z
            if z > hi[2]: hi[2] = z
        q += nv * 20 + nx * 2
        geo.append((nv, lo, hi))
    drw = []
    for _ in range(nd):
        n, = struct.unpack_from("<H", d, q); q += 2; parts = []
        for k in range(n):
            g, t = struct.unpack_from("<IH", d, q); q += 6; parts.append((g, t))
        drw.append(parts)
    inst = []
    for _ in range(ni):
        dd, = struct.unpack_from("<I", d, q); m = struct.unpack_from("<12f", d, q + 4); q += 52
        inst.append((dd, m))
    return tex, geo, drw, inst

def centre(geo, parts, m):
    lo = [1e30] * 3; hi = [-1e30] * 3
    for g, _ in parts:
        gl, gh = geo[g][1], geo[g][2]
        for x in (gl[0], gh[0]):
            for y in (gl[1], gh[1]):
                for z in (gl[2], gh[2]):
                    w = (m[0] * x + m[1] * y + m[2] * z + m[3], m[4] * x + m[5] * y + m[6] * z + m[7], m[8] * x + m[9] * y + m[10] * z + m[11])
                    for i in range(3):
                        if w[i] < lo[i]: lo[i] = w[i]
                        if w[i] > hi[i]: hi[i] = w[i]
    return tuple((lo[i] + hi[i]) / 2 for i in range(3)), tuple(hi[i] - lo[i] for i in range(3))

def main():
    if len(sys.argv) < 5: print(__doc__); sys.exit(1)
    old, new = read_level(sys.argv[1]), read_level(sys.argv[2])
    def sig(L, i, names=True):
        tex, geo, drw, inst = L; parts = drw[inst[i][0]]
        return tuple((geo[g][0], tex[t] if (names and t < len(tex)) else "") for g, t in parts)
    # the new level's pieces grouped by model (their parts' vertex counts and textures)
    by_sig, by_shape = {}, {}
    for i in range(len(new[3])):
        by_sig.setdefault(sig(new, i), []).append(i); by_shape.setdefault(sig(new, i, False), []).append(i)
    cache = {}
    def where(L, i):
        k = (id(L), i)
        if k not in cache: cache[k] = centre(L[1], L[2][L[3][i][0]], L[3][i][1])
        return cache[k]
    out, moved, lost = [], 0, []
    for ln in open(sys.argv[3], encoding="utf-8", errors="replace"):
        f = ln.split()
        if len(f) < 3: continue
        try: key, part, tx = int(f[0]), int(f[1]), int(f[2])
        except ValueError: continue
        if key >= len(old[3]): lost.append("%s (no piece %d in the old level: was it made on another version?)" % (ln.strip(), key)); continue
        c0, s0 = where(old, key); best = None
        for pool, tol in ((by_sig.get(sig(old, key), []), 0.6), (by_shape.get(sig(old, key, False), []), 0.3)):      # same model; else same shape with other textures, closer
            for j in pool:
                c1, s1 = where(new, j); dd = math.dist(c0, c1)
                if dd < tol and max(abs(s0[i] - s1[i]) for i in range(3)) < 0.3 and (best is None or dd < best[0]): best = (dd, j)
            if best: break
        if not best: lost.append("%s (piece %d at %.1f %.1f %.1f: no matching piece there now)" % (ln.strip(), key, c0[0], c0[1], c0[2])); continue
        nk = best[1]
        if part >= len(new[2][new[3][nk][0]]): lost.append("%s (part %d missing on the new piece)" % (ln.strip(), part)); continue
        if tx >= 0:                                 # one of the map's own textures: by its name
            if tx >= len(old[0]): lost.append("%s (texture %d not in the old level)" % (ln.strip(), tx)); continue
            nm = old[0][tx]
            if nm not in new[0]: lost.append("%s (texture %s is no longer used anywhere in the new level)" % (ln.strip(), nm)); continue
            rest = [str(new[0].index(nm))]
        else:
            rest = f[2:]                            # -2 (deleted part) or -1 MAP NAME (another map's texture): unchanged
        out.append(" ".join([str(nk), str(part)] + rest)); moved += nk != key
    with open(sys.argv[4], "w") as fo:
        for l in out: fo.write(l + "\n")
    print("carried %d of %d texture changes into %s (%d pieces had a new number)" % (len(out), len(out) + len(lost), sys.argv[4], moved))
    for l in lost: print("  not carried: " + l)

if __name__ == "__main__":
    main()
