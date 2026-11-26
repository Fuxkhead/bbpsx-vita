#!/usr/bin/env python3
"""
make_cw_courtyard.py - writes a new map, Maps/CathedralWard/MP_CW_Courtyard.usda, in the same USD form FModel
exports, built only from Bloodborne PSX's own pieces (houses, stairs, gates, lamps, fountain ...). Then the normal
convert_level.py turns it into level_cw_courtyard.bin like any other map.

  python3 make_cw_courtyard.py ~/bbpsx-vita/assets

The layout is the courtyard outside Oedon Chapel's doors and the long stairs up to the shortcut gate in Cathedral Ward,
measured from banteg's Bloodborne Atlas (the real game's collision) and only used as a guide: nothing of the atlas is
in it. The chapel's outside is sized to the PSX chapel's inside (doors at x -12.08 / side doors at y +-4.83 / exit 11.85).

Frame used below: r = across (east-ish), f = up the stairs (north-ish), h = up, metres; the courtyard floor is h 0.
In the USD: X = r, Y = f, Z = h (centimetres), right-handed like the exports.
A piece's yaw is degrees from +f towards +r for its +X axis; its +Y axis is then on the LEFT of +X.

Only reads the assets; the only file it writes is the new map .usda (and it never overwrites an exported map).
"""
import random, math, os, re, sys

MAP_NAME = "MP_CW_Courtyard"
MAP_REL = "Maps/CathedralWard/" + MAP_NAME + ".usda"

# ------------------------------------------------------------------ where things are
H1, RUN1 = 6.2, 11.5          # flight 1 (real: 6.2 m up over 11.5 m)
LAND = 6.0                    # mid landing
H2, RUN2 = 5.5, 10.5          # flight 2
TOP_F = RUN1 + LAND + RUN2    # 28.0: top step
TOP_H = H1 + H2               # 11.7
W = 6.0                       # stair width
GATE_F, GATE_R = TOP_F + 13.0, -2.6

# Oedon Chapel's outside = the PSX chapel's inside: x -12.08 .. 11.85 (24 m), y -4.83 .. 4.83, plus the walls
CH_R0 = 13.0                  # the front wall (door 1 of the PSX chapel, x -12.08)
CH_X0 = -12.08                # PSX chapel x at the front wall
CH_R1 = CH_R0 + 24.0 + 0.4    # the back wall (behind the PSX exit at x 11.85)
CF = -13.85                   # f of the chapel's middle line (PSX y 0)
CH_F0, CH_F1 = CF - 5.2, CF + 5.2
CH_WALL, CH_RIDGE = 22.0, 30.0
def ch_r(x): return CH_R0 + (x - CH_X0)      # PSX chapel x -> r
def ch_f(y): return CF + y                   # PSX chapel y -> f

# pieces and their bounds (min xyz, max xyz) in metres from pieces_report.txt; "~" = estimate (only used for previews:
# this script measures every mesh it places)
B = {
    "SM_Stairs1": ((0, 0, 0), (2.5, 2.5, 1.0)),
    "SM_StairFence": ((-0.35, -0.24, 0), (0.14, 5.0, 3.32)),
    "SM_Portcullis": ((-3, 0, 0), (3, 0.05, 7.36)),
    "SM_DoorframeSingle": ((0, -0.13, 0), (5, 0, 5)),
    "SM_DoorframeDouble": ((0, -0.26, 0), (3, 0, 4)),
    "SM_house": ((0, -2.81, 0), (7.5, 2.81, 14.91)),
    "SM_HouseSmall": ((-1.5, -2.67, 0), (3.5, 2.34, 11.17)),
    "SM_HouseTower": ((0, -6.12, 0), (14.97, 6.05, 28.94)),
    "SM_LampPost1": ((-1, -0.27, 0), (1, 0.53, 6.3)),
    "SM_Pillar": ((-0.88, -0.88, 0), (0.88, 0.88, 9.49)),
    "SM_CoffinWood": ((-0.68, 0, 0), (0.64, 0.69, 2.26)),
    "SM_Bench": ((-1.3, -0.31, 0), (1.3, 0.46, 1.52)),
    "SM_EnvPlane": ((0, 0, 0), (5, 5, 0)),
    "SM_EnvPlaneWindow": ((0, 0, -0.09), (5, 5, 0.09)),
    "SM_DeadBody1": ((-0.42, -1.08, 0), (0.37, 0.84, 0.27)),
    "SM_WoodenShield": ((-0.3, -0.3, 0), (0.3, 0.3, 0.6)),       # ~
    "SM_largespire": ((-2.32, -2.68, 0), (2.32, 2.68, 8.39)),
    "SM_smallspire": ((-0.73, -0.84, -1.85), (0.73, 0.84, 4.65)),
    "SM_Fountain": ((-3.5, -3.5, 0), (3.5, 3.5, 3.0)),          # ~
    "SM_FountainEdge": ((-4.0, -4.0, 0), (4.0, 4.0, 0.8)),      # ~
    "sm_fountainstatue": ((-0.8, -0.8, 0), (0.8, 0.8, 3.0)),    # ~
    "SM_Barrel": ((-0.45, -0.45, 0), (0.45, 0.45, 1.1)),        # ~
    "SM_CasePile": ((-1.2, -0.8, 0), (1.2, 0.8, 1.6)),          # ~
    "SM_Cart": ((-1.6, -0.9, 0), (1.6, 0.9, 1.6)),              # ~
    "SM_DoorMed": ((-0.75, -0.06, 0), (0.75, 0.06, 3.0)),        # ~
    "SM_BonfireKindling": ((-0.8, -0.8, 0), (0.8, 0.8, 0.6)),   # ~
    "SM_railtrim": ((-2.5, 0, 0), (0, 0, 0.9)),
    "SM_railingcorner_big": ((-0.36, -0.36, 0), (0.36, 0.36, 2.29)),
    "SM_GrassCard": ((-0.5, -0.05, 0), (0.5, 0.05, 0.8)),        # ~
    "SM_TreeCard": ((-1.5, -0.05, 0), (1.5, 0.05, 5.0)),         # ~
    "SM_GravestoneCluster1": ((-1.0, -0.8, 0), (1.0, 0.8, 1.4)), # ~
    "SM_GravestoneSingle1": ((-0.4, -0.2, 0), (0.4, 0.2, 1.2)),  # ~
    "SM_CoffinMetal": ((-0.68, 0, 0), (0.64, 0.69, 2.26)),      # ~
}
WIDTH = {"SM_house": 7.5, "SM_HouseSmall": 5.0, "SM_HouseTower": 14.97}

# materials (relative to the assets folder) for the plain planes
MAT = {
    "court": "Env/Yharnam/Mat/MI_BrickGround.usda",
    "path": "Env/HuntersDream/Mat/MI_BrickPathDark.usda",
    "wall": "Env/Yharnam/Mat/MI_BrickWall.usda",
    "walldark": "Env/Yharnam/Mat/MI_BrickWallDark.usda",
    "stone": "General/Mat/MI_Stone.usda",
    "roof": "Env/Yharnam/Mat/MI_Roof.usda",
    "fence": "Env/Yharnam/Mat/MI_Fence1.usda",               # the Tomb of Oedon's iron fence (on SM_railtrim, as the arena does it)
    "brickdirt": "Env/Yharnam/Mat/MI_BrickDirt.usda",
    "dirt": "General/Mat/MI_DirtDesat.usda",
    "grass": "Env/Yharnam/Mat/MI_Grass1Desat.usda",
    "tree": "Env/General/Mat/MI_Tree2DeadDesat.usda",
    "chapel": "Env/Yharnam/Mat/MI_BrickWall.usda",
    "chapelceil": "Env/Yharnam/Mat/MI_BrickWallDark.usda",     # (replaced by the chapel's own ceiling material when MP_OedonChapel.usda has one)          # (replaced by the chapel's own wall material, read from MP_OedonChapel.usda)
}

# ------------------------------------------------------------------ the layout
class Piece:
    """mesh, position (r, f, h), yaw; mode 'pivot' (mesh origin at the position, scale s on the mesh's axes),
    'fit' (the mesh is turned so it climbs towards +X if asc, then stretched into box = (x0, y0, z0, x1, y1, z1) given in the
    piece's own frame; None keeps that size), 'center' (natural size, centred over the position, standing on h);
    tilt: 'wall' stands a flat plane up (its Y becomes height), ('roof', pitch) tilts it; mat: material key for planes"""
    def __init__(self, mesh, r, f, h, yaw=0.0, s=(1, 1, 1), mode="pivot", box=None, asc=False, tilt=None, mat=None, grp="prop", note=""):
        self.mesh, self.pos, self.yaw, self.s = mesh, (r, f, h), yaw, s
        self.mode, self.box, self.asc, self.tilt, self.mat, self.grp, self.note = mode, box, asc, tilt, mat, grp, note
        self.run_first = self.run_last = False      # houses: the first / last of a row (its start / end side can be seen): see the turn-round in write_map
        self.scope = None; self.prim = "StaticMeshComponent0"
        self.fixed = None                                  # a placement worked out already: (mesh_rel, translate_cm, R, scale)      # pieces sharing a scope are written together (a BP_DoorBig with its SM_DoorL / SM_DoorR)
        self.fountain = False   # stand-ins, replaced by the fountain copied from Fountain Plaza when that map is there

def layout():
    del FIRES[:]
    P = []
    def add(*a, **k):
        P.append(Piece(*a, **k)); return P[-1]
    def fwd(yaw): y = math.radians(yaw); return (math.sin(y), math.cos(y))
    def left(yaw): y = math.radians(yaw); return (-math.cos(y), math.sin(y))

    def floor(r0, f0, r1, f1, h, mat="court", grp="courtyard", note=None, tile=5.0):
        """ground in tiles of at most 5 m (one plane per tile, like the game's maps: the texture repeats instead of stretching)"""
        nr = max(1, int(math.ceil((r1 - r0) / tile - 1e-6))); nf = max(1, int(math.ceil((f1 - f0) / tile - 1e-6)))
        tr, tf = (r1 - r0) / nr, (f1 - f0) / nf
        for i in range(nr):
            for j in range(nf):
                add("SM_EnvPlane", r0 + (i + 1) * tr, f0 + j * tf, h, 0.0, (tf / 5.0, tr / 5.0, 1), mat=mat, grp=grp,
                    note=(note if note is not None else "floor %gx%g m" % (r1 - r0, f1 - f0)) if i == 0 and j == 0 else "")

    def wall(r0, f0, r1, f1, h0, height, mat="wall", grp="chapel", mesh="SM_EnvPlane"):
        """an upright plane from (r0,f0) to (r1,f1); its face is towards the RIGHT of that direction"""
        L = math.hypot(r1 - r0, f1 - f0); yaw = math.degrees(math.atan2(r1 - r0, f1 - f0))
        nl = max(1, int(math.ceil(L / 5.0 - 1e-6))); nh = max(1, int(math.ceil(height / 5.0 - 1e-6)))      # tiles of at most 5 m
        for i in range(nl):
            for j in range(nh):
                add(mesh, r0 + (r1 - r0) * i / nl, f0 + (f1 - f0) * i / nl, h0 + height * j / nh, yaw, (L / nl / 5.0, height / nh / 5.0, 1), tilt="wall", mat=mat, grp=grp)

    def roof(r0, f0, h0, length, slope, pitch, note=""):
        """a sloped roof sheet along +r, rising (pitch > 0) or falling towards +f, in tiles"""
        nl = max(1, int(math.ceil(length / 5.0 - 1e-6))); ns = max(1, int(math.ceil(slope / 5.0 - 1e-6)))
        c, s_ = math.cos(math.radians(pitch)), math.sin(math.radians(pitch))
        for i in range(nl):
            for j in range(ns):
                d = slope * j / ns
                add("SM_EnvPlane", r0 + length * i / nl, f0 + c * d, h0 + s_ * d, 90.0, (length / nl / 5.0, slope / ns / 5.0, 1), tilt=("roof", pitch), mat="roof", grp="roof", note=note if i == 0 and j == 0 else "")

    # ---- house fronts along a line from (r0,f0) to (r1,f1) with the open space on its LEFT: fronts on the line,
    # bodies to the right; a second row behind, shifted, closes the gaps; gaps = (start, end) metres along the line left open
    occ = []                                           # the ground every house placed so far stands on (r0, f0, r1, f1)
    def hrect(m, px, py, yaw, sx):
        y_ = math.radians(yaw); fw = (math.sin(y_), math.cos(y_)); lf = (-math.cos(y_), math.sin(y_))
        (x0, y0, _), (x1, y1, _) = B[m]
        cs = [(px + fw[0] * x * sx + lf[0] * y, py + fw[1] * x * sx + lf[1] * y) for x in (x0, x1) for y in (y0, y1)]
        return (min(c[0] for c in cs), min(c[1] for c in cs), max(c[0] for c in cs), max(c[1] for c in cs))
    cyc = ["SM_house", "SM_HouseSmall", "SM_house", "SM_HouseSmall", "SM_house"]      # (one model per stretch of row; no towers: the heaviest model, and its ends are mostly open)
    st = {"k": 0}
    def street(r0, f0, r1, f1, h0, gaps=(), back=True, tall=1.0, note="", cycle=None, grp="building", rowd=5.7):
        L = math.hypot(r1 - r0, f1 - f0); ux, uy = (r1 - r0) / L, (f1 - f0) / L
        ox, oy = uy, -ux                                       # outward (right of the line)
        yaw = math.degrees(math.atan2(ux, uy))
        first = True; run = []
        def end_run():
            if run: run[0].run_first = True; run[-1].run_last = True
            del run[:]
        # the stretches between the gaps; each is filled exactly: houses picked in turn until they reach its length, then all
        # stretched (or squeezed) a little to fit, so there is never a hole at a stretch's end
        cuts = [0.0] + [v for g in sorted(gaps) for v in g] + [L]
        # each stretch between gaps: ONE model, ONE height, the houses butted end to end (no overlap): every join is the model's
        # finished end against its own open end, so nothing open shows and no two surfaces fight
        stretches = []
        for (a_, b_) in zip(cuts[0::2], cuts[1::2]):
            # leave out the parts of this stretch where houses already placed stand (a corner taken by another row): the row
            # starts or stops right against them, so nothing overlaps
            D_ = rowd; free = [(a_, b_)]
            for o in occ:
                # this stretch's band: from the line outward D_ metres
                ca = (r0 + ux * a_, f0 + uy * a_); cb = (r0 + ux * b_ + ox * D_, f0 + uy * b_ + oy * D_)
                band = (min(ca[0], cb[0]), min(ca[1], cb[1]), max(ca[0], cb[0]), max(ca[1], cb[1]))
                if min(band[2], o[2]) - max(band[0], o[0]) <= 0.05 or min(band[3], o[3]) - max(band[1], o[1]) <= 0.05: continue
                # the blocked part, as distances along the line
                ts = [((o[0] - r0) * ux + (o[1] - f0) * uy), ((o[2] - r0) * ux + (o[3] - f0) * uy), ((o[0] - r0) * ux + (o[3] - f0) * uy), ((o[2] - r0) * ux + (o[1] - f0) * uy)]
                s0_, s1_ = min(ts), max(ts); nf = []
                for (fa, fb) in free:
                    if s1_ <= fa or s0_ >= fb: nf.append((fa, fb)); continue
                    if s0_ > fa: nf.append((fa, s0_))
                    if s1_ < fb: nf.append((s1_, fb))
                free = nf
            stretches += [f_ for f_ in free if f_[1] - f_[0] >= 2.5]
        # each stretch: ONE model, ONE height, the houses butted end to end (no overlap): every join is the model's finished end
        # against its own open end, so nothing open shows and no two surfaces fight
        for (a_, b_) in stretches:
            Lr = b_ - a_
            cy_ = cycle or cyc; m = cy_[st["k"] % len(cy_)]; st["k"] += 1
            if m == "SM_HouseTower": m = "SM_house"
            n_ = max(1, int(round(Lr / WIDTH[m]))); k_ = Lr / (n_ * WIDTH[m])
            if k_ < 0.8 and n_ > 1: n_ -= 1; k_ = Lr / (n_ * WIDTH[m])
            hz = tall * (1.0 + 0.1 * ((st["k"] * 7) % 3 - 1))          # (one height for the whole stretch)
            s = a_
            for _ in range(n_):
                sx = k_
                minX, maxY = B[m][0][0] * sx, B[m][1][1]
                px = r0 + ux * (s - minX) + ox * maxY; py = f0 + uy * (s - minX) + oy * maxY
                run.append(add(m, px, py, h0, yaw, (sx, 1, hz), grp=grp, note=note if first else "")); first = False
                occ.append(hrect(m, px, py, yaw, sx))
                s += WIDTH[m] * sx
            end_run()
        d0 = 5.65                                               # (right behind the front row: butted, not overlapping)
        for (g0, g1) in gaps:                                  # a gap between two houses: the ground runs on into it, up to the row behind
            a, b = (r0 + ux * g0, f0 + uy * g0), (r0 + ux * g1 + ox * d0, f0 + uy * g1 + oy * d0)
            floor(min(a[0], b[0]), min(a[1], b[1]), max(a[0], b[0]), max(a[1], b[1]), h0, grp="gap", note="gap between houses")
            # clutter down the alley: barrels along one side, a coffin laid on its back along the other (a path left between)
            ka = st.get("a", 0); st["a"] = ka + 1; sd = (g0, g1) if ka % 2 == 0 else (g1, g0); sg = 1.0 if ka % 2 == 0 else -1.0
            def at(s_, d_): return (r0 + ux * s_ + ox * d_, f0 + uy * s_ + oy * d_)
            for (ds_, dd_) in ((0.5, 1.4), (0.55, 2.35), (0.5, 4.7)):
                q_ = at(sd[0] + sg * ds_, dd_); add("SM_Barrel", q_[0], q_[1], h0, 37.0 * (ka + dd_), mode="center", grp="alley")
            if True:                                       # every alley has a fire (broken wood burning) in place of the coffins
                q_ = at(sd[0] + sg * 1.85, 3.0)
                add("SM_BonfireKindling", q_[0], q_[1], h0, 20.0, mode="center", grp="fire", note="broken wood + fire"); FIRES.append((q_[0], q_[1], h0 + 0.15))
                continue
            q_ = at(sd[1] - sg * 0.75, 2.0); add("SM_CoffinWood", q_[0], q_[1], h0, yaw + 180.0 * (ka % 2) + 6.0, mode="center", tilt="lay", grp="alley")
            if g1 - g0 > 3.5 or ka % 3 == 0:
                q_ = at(sd[1] - sg * 0.75, 4.3); add("SM_CoffinWood", q_[0], q_[1], h0, yaw + 180.0 * (ka % 2) - 9.0, mode="center", tilt="lay", grp="alley")
        if back:                                               # one house behind each gap, so the gap ends at a house front
            for (g0, g1) in gaps:
                gw = g1 - g0 + 3.0; sx = gw / WIDTH["SM_house"]; gm = (g0 + g1) / 2.0 - gw / 2.0
                minX, maxY = B["SM_house"][0][0] * sx, B["SM_house"][1][1]
                px = r0 + ux * (gm - minX) + ox * (d0 + maxY); py = f0 + uy * (gm - minX) + oy * (d0 + maxY)
                rr_ = hrect("SM_house", px, py, yaw, sx)
                if any(min(rr_[2], o[2]) - max(rr_[0], o[0]) > 0.05 and min(rr_[3], o[3]) - max(rr_[1], o[1]) > 0.05 for o in occ): continue
                add("SM_house", px, py, h0, yaw, (sx, 1, 1.35 * tall), grp="building2"); occ.append(rr_)

    def fence(pts, h0, height=1.8, panel=5.0):
        """an iron fence along a polyline of (r, f) points"""
        posts = []
        for (A, B_) in zip(pts, pts[1:]):
            L = math.hypot(B_[0] - A[0], B_[1] - A[1])
            if L < 0.05: continue
            n = max(1, int(math.ceil(L / panel - 1e-6))); yaw = math.degrees(math.atan2(B_[0] - A[0], B_[1] - A[1]))
            for k in range(n):
                a_ = (A[0] + (B_[0] - A[0]) * k / n, A[1] + (B_[1] - A[1]) * k / n)
                add("SM_railtrim", a_[0], a_[1], h0, yaw, mode="fit", box=(0, -0.01, 0, L / n, 0.01, height), mat="fence", grp="fence")
                posts.append(a_)
            posts.append(B_)
        seen = []
        for q in posts:
            if any(abs(q[0] - u[0]) < 0.2 and abs(q[1] - u[1]) < 0.2 for u in seen): continue
            seen.append(q); add("SM_railingcorner_big", q[0], q[1], h0, 0.0, mode="center", grp="fence")

    yd = {"k": 0}
    def yard(r0, f0, r1, f1, h0, sides, props=(), tree=False):
        """a front yard in the strip between the fence and a house: dirt, long grass, a grave or a coffin; its sides fenced"""
        floor(r0, f0, r1, f1, h0 + 0.02, mat="brickdirt" if yd["k"] % 2 else "dirt", grp="yard", note="front yard")
        for sd in sides: fence(list(sd), h0)
        k0 = yd["k"] * 5; yd["k"] += 1
        rg = random.Random(1000 + k0)                     # (the same yard every run)
        cr, cf = (r0 + r1) / 2, (f0 + f1) / 2
        taken = []                                        # spots already used: (r, f, radius)
        for j, pm in enumerate(props):
            q_ = (cr + (j - (len(props) - 1) / 2) * 1.6, cf)
            add(pm, q_[0], q_[1], h0, 90.0 * ((k0 + j) % 4) + 8.0, mode="center", grp="yard"); taken.append((q_[0], q_[1], 1.1))
        if tree:
            add("SM_TreeCard", r0 + 0.8, f1 - 0.8, h0, 35.0 + k0 * 11.0, mode="center", mat="tree", grp="yard"); taken.append((r0 + 0.8, f1 - 0.8, 1.6))
        def spot(margin, rad, tries=40):
            for _ in range(tries):
                lo_r, hi_r = r0 + margin, r1 - margin; lo_f, hi_f = f0 + margin, f1 - margin
                if lo_r > hi_r: lo_r = hi_r = cr
                if lo_f > hi_f: lo_f = hi_f = cf
                q_ = (rg.uniform(lo_r, hi_r), rg.uniform(lo_f, hi_f))
                if all(math.hypot(q_[0] - t[0], q_[1] - t[1]) >= rad + t[2] for t in taken): return q_
            return None
        area = (r1 - r0) * (f1 - f0)
        # small trees: one in each yard of 10 m2 or more (a tree card is ~256 triangles), kept off the fence and the props
        for t_ in range(1 if area >= 10.0 else 0):
            q_ = spot(0.9, 1.1)
            if not q_: continue
            sc = rg.uniform(0.45, 0.65)
            add("SM_TreeCard", q_[0], q_[1], h0, rg.uniform(0.0, 360.0), s=(sc, sc, sc * rg.uniform(0.95, 1.15)), mode="center", mat="tree", grp="yard"); taken.append((q_[0], q_[1], 1.1))
        # long grass: about one clump for every 2 m2 (four to fourteen)
        for g in range(max(4, min(14, int(area / 2.0)))):
            q_ = spot(0.4, 0.25)
            if not q_: continue
            u = rg.random()
            add("SM_GrassCard", q_[0], q_[1], h0, rg.uniform(0.0, 360.0), s=(1.8, 1.8, 1.6 + 0.4 * u), mode="center", mat="grass", grp="yard"); taken.append((q_[0], q_[1], 0.25))

    def block(r0, f0, r1, f1, h0, faces):
        """an outer corner: rows of ordinary houses (the small model, the lightest) along its edges that face where you can walk,
        placed by the same rules as every other row (their open ends are then turned, twinned or capped)"""
        small = ["SM_HouseSmall", "SM_HouseSmall", "SM_house", "SM_HouseSmall"]
        for fc in faces:
            if fc == "n": street(r0, f1, r1, f1, h0, back=False, cycle=small, grp="building2")      # fronts facing +f
            if fc == "s": street(r1, f0, r0, f0, h0, back=False, cycle=small, grp="building2")      # fronts facing -f
            if fc == "e": street(r1, f1, r1, f0, h0, back=False, cycle=small, grp="building2")      # fronts facing +r
            if fc == "w": street(r0, f0, r0, f1, h0, back=False, cycle=small, grp="building2")      # fronts facing -r

    def ground(r0, f0, r1, f1, h0):
        """plain ground under the house belts (10 m tiles, a little under the other floors), so any space between houses has a floor"""
        floor(r0, f0, r1, f1, h0 - 0.03, grp="ground", note="", tile=10.0)

    # ================= floors
    floor(-10, -23, CH_R0, 0, 0.0)                                            # the courtyard, west of the chapel's front
    floor(CH_R0, CH_F1, 24, 0, 0.0)                                           # the strip north of the chapel
    floor(CH_R0, -23, CH_R1 + 0.5, CH_F0, 0.0, mat="path", note="lane")       # a lane along the chapel's south side (its side door)
    floor(-W / 2 - 0.3, RUN1, W / 2 + 0.3, RUN1 + LAND, H1, grp="stairs", note="landing")      # (out to the house fronts: no slot to fall down beside it)
    floor(-8, TOP_F, 10, GATE_F, TOP_H, grp="top")
    floor(GATE_R - 3, GATE_F, GATE_R + 3, GATE_F + 6, TOP_H, mat="path", grp="top", note="")          # what you see through the gate
    street(GATE_R + 3, GATE_F + 6, GATE_R - 3, GATE_F + 6, TOP_H, back=False)          # the street behind the gate: a house front across it
    street(GATE_R - 3, GATE_F + 6, GATE_R - 3, GATE_F, TOP_H, back=False)
    street(GATE_R + 3, GATE_F, GATE_R + 3, GATE_F + 6, TOP_H, back=False)

    # ================= the stairs: 6 SM_Stairs1 per flight, each turned to climb up the flight and stretched to fit
    for k in range(6):
        run, rise = RUN1 / 6, H1 / 6
        add("SM_Stairs1", -W / 2, k * run, k * rise, 0.0, mode="fit", box=(0, -W, 0, run, 0, rise), asc=True, grp="stairs", note="flight 1" if k == 0 else "")
    for k in range(6):
        run, rise = RUN2 / 6, H2 / 6
        add("SM_Stairs1", -W / 2, RUN1 + LAND + k * run, H1 + k * rise, 0.0, mode="fit", box=(0, -W, 0, run, 0, rise), asc=True, grp="stairs", note="flight 2" if k == 0 else "")
    for rr in (-W / 2 - 0.2, W / 2 + 0.2):                                    # stair fences (as on the Tomb of Oedon's stairs), sloping with each flight
        for (f0_, h0_, run_, rise_) in ((0.0, 0.0, RUN1, H1), (RUN1 + LAND, H1, RUN2, H2)):
            n_ = int(math.ceil(run_ / 5.0 - 1e-6))
            for k in range(n_):
                add("SM_StairFence", rr, f0_ + run_ * k / n_, h0_ + rise_ * k / n_, 0.0, mode="rail", box=(run_ / n_, rise_ / n_), grp="rail")
        for (f0_, f1_) in ((RUN1, RUN1 + LAND),):                             # along the mid landing
            add("SM_railtrim", rr, f0_, H1, 0.0, mode="fit", box=(0, -0.01, 0, f1_ - f0_, 0.01, 1.0), mat="fence", grp="rail")

    # ================= the shortcut gate at the far end of the top landing
    # the portcullis between two stone pillars (no doorframe wall): its ends run into the pillars, which butt the houses either side
    add("SM_Portcullis", GATE_R, GATE_F, TOP_H, 90.0, (0.7, 1, 0.8), grp="gate", note="shortcut gate")
    for rr in (GATE_R - 2.4, GATE_R + 2.4):
        add("SM_Pillar", rr, GATE_F, TOP_H, 0.0, (0.68, 0.68, 0.75), grp="gate")
    add("SM_DeadBody1", -1.6, GATE_F - 3.2, TOP_H, 30.0, grp="prop", note="body + Wooden Shield")
    add("SM_WoodenShield", -0.9, GATE_F - 2.7, TOP_H, 70.0, mode="center", grp="prop")

    # ================= Oedon Chapel's outside
    # front (west) wall, its face to the courtyard: walked from north to south
    # the doorframe is SM_DoorframeDouble at 1.5x (3 x 4 m with a 2.0 x 2.56 m opening -> 4.5 x 6.0 m with a 3.0 x 3.84 m opening),
    # so the two door leaves (1.5 m each) fill its opening exactly; the wall leaves a hole the frame's outer size
    DF_W, DF_H, DO_W, DO_H = 4.5, 6.0, 3.0, 3.84
    wall(CH_R0, CH_F1, CH_R0, CF + DF_W / 2, 0.0, CH_WALL, mat="chapel")
    wall(CH_R0, CF - DF_W / 2, CH_R0, CH_F0, 0.0, CH_WALL, mat="chapel")
    wall(CH_R0, CF + DF_W / 2, CH_R0, CF - DF_W / 2, DF_H, CH_WALL - DF_H, mat="chapel")
    add("SM_DoorframeDouble", CH_R0 - 0.02, CF - DF_W / 2, 0.0, 0.0, mode="fit", box=(0, -0.39, 0, DF_W, 0, DF_H), grp="chapel", note="chapel doors (to the PSX chapel's door 1)")
    # its doors: a working double door (BP_DoorBig: press X to open it, then walk through the dark panel into the chapel)
    for (nm_, f_) in (("SM_DoorL", CF - DO_W / 2), ("SM_DoorR", CF)):
        d_ = add("SM_DoorMed", CH_R0 + 0.12, f_, 0.0, 0.0, mode="fit", box=(0, -0.06, 0, DO_W / 2, 0.06, DO_H), asc="wide", grp="chapel", note="chapel doors" if nm_ == "SM_DoorL" else "")
        d_.scope = "BP_DoorBig_ChapelDoors"; d_.prim = nm_
    # a small room behind the doors (the chapel's porch), seen through the open doors (the doorway itself is still the way
    # into the chapel); walls in the chapel's inside material, its ceiling the chapel's ceiling stone
    floor(CH_R0, CF - RM_HW, RM_R1, CF + RM_HW, 0.0, mat="path", grp="chapel", note="porch behind the chapel doors")
    wall(RM_R1, CF - RM_HW, CH_R0, CF - RM_HW, 0.0, DF_H, mat="chapel")          # south side (face north, into the room)
    wall(CH_R0, CF + RM_HW, RM_R1, CF + RM_HW, 0.0, DF_H, mat="chapel")          # north side (face south)
    wall(RM_R1, CF + RM_HW, RM_R1, CF - RM_HW, 0.0, DF_H, mat="chapel")          # back wall (face west, towards the doors)
    floor(CH_R0, CF - RM_HW, RM_R1, CF + RM_HW, DF_H, mat="chapelceil", grp="chapel", note="")      # its ceiling, level with the doorframe's top
    # long sides: stone below, window bays above (no side doors: the PSX chapel's side doors lead nowhere)
    wall(CH_R0, CH_F0, CH_R1, CH_F0, 0.0, 8.0, mat="chapel")                   # south: walked east, face south
    wall(CH_R1, CH_F1, CH_R0, CH_F1, 0.0, 8.0, mat="chapel")                   # north: walked west, face north
    wall(CH_R0, CH_F0, CH_R1, CH_F0, 8.0, CH_WALL - 8.0, mat="chapel", mesh="SM_EnvPlaneWindow")
    wall(CH_R1, CH_F1, CH_R0, CH_F1, 8.0, CH_WALL - 8.0, mat="chapel", mesh="SM_EnvPlaneWindow")
    wall(CH_R1, CH_F0, CH_R1, CH_F1, 0.0, CH_WALL, mat="chapel")               # back wall, face east
    for i in range(6):                                                        # buttresses
        rr = CH_R0 + i * (CH_R1 - CH_R0) / 5
        for fz, d in ((CH_F0, -0.3), (CH_F1, 0.3)):      # (half sunk into the wall: they come out of it)
            add("SM_Pillar", rr, fz + d, 0.0, 0.0, (0.8, 0.8, 2.0), grp="chapel")
    half = (CH_F1 - CH_F0) / 2 + 0.6
    pitch = math.degrees(math.atan2(CH_RIDGE - CH_WALL, half)); slope = math.hypot(half, CH_RIDGE - CH_WALL)
    roof(CH_R0 - 0.6, CH_F0 - 0.6, CH_WALL, CH_R1 - CH_R0 + 1.2, slope, pitch, note="chapel roof (ridge 30 m)")
    roof(CH_R0 - 0.6, CF, CH_RIDGE, CH_R1 - CH_R0 + 1.2, slope, -pitch)
    # the gables (both ends): a clean triangle up to the roof line, made from SM_Triangle when the assets have it (see
    # gable_pieces); these four stepped courses are only the stand-in when they do not
    del GABLES[:]
    GABLES.append((CH_R0 - 0.3, CF - half, CF + half, CH_WALL, CH_RIDGE))
    GABLES.append((CH_R1 + 0.3, CF - half, CF + half, CH_WALL, CH_RIDGE))
    for k in range(4):
        hw_ = half * (1.0 - (2 * k + 1) / 8.0)
        wall(CH_R0 - 0.3, CF + hw_, CH_R0 - 0.3, CF - hw_, CH_WALL + 2.0 * k, 2.0, mat="chapel", grp="gablestep")
    add("SM_largespire", CH_R0 + 2.5, CF, CH_RIDGE - 1.0, 0.0, (1, 1, 1.6), grp="chapel")
    for (rr, ff) in ((CH_R0, CH_F0), (CH_R0, CH_F1), (CH_R1, CH_F0), (CH_R1, CH_F1)):
        add("SM_smallspire", rr, ff, CH_WALL + 1.8, 0.0, (1.3, 1.3, 1.3), grp="chapel")

    # ================= house fronts (open space on the left of each line)
    street(-10, 0, -10, -23, 0.0, gaps=[(10.0, 13.0)], note="houses")          # west side, a gap at f -10..-13
    street(-10, -23, CH_R1 + 1.0, -23, 0.0, gaps=[(12.0, 15.0)], note="houses")# south side (and the lane beside the chapel), a gap at r 2..5
    street(CH_R1 + 0.5, -23.0, CH_R1 + 0.5, CH_F0, 0.0, back=False)          # a house closing the lane beside the chapel
    add("SM_Cart", CH_R1 - 1.5, -21.5, 0.0, 10.0, mode="center", grp="prop")
    street(24, CH_F1, 24, 0, 0.0)                                             # east end of the strip north of the chapel
    street(24, 0, W / 2 + 0.3, 0, 0.0, gaps=[(5.0, 8.0)], note="houses")       # north side east of the stairs, a gap at r 16..19
    street(-W / 2 - 0.3, 0, -10, 0, 0.0, back=False)                          # north side west of the stairs
    street(W / 2 + 0.3, 0, W / 2 + 0.3, TOP_F, 0.0, tall=1.3)                 # both sides of the stairs (a street that climbs)
    street(-W / 2 - 0.3, TOP_F, -W / 2 - 0.3, 0, 0.0, tall=1.3)
    street(10, TOP_F, 10, GATE_F, TOP_H, gaps=[(4.5, 7.5)])                # round the top landing; a gap at f 32.5..35.5
    street(-8, GATE_F, -8, TOP_F, TOP_H)
    street(10, GATE_F, GATE_R + 3.0, GATE_F, TOP_H, back=False)
    street(GATE_R - 3.0, GATE_F, -8, GATE_F, TOP_H, back=False)
    street(W / 2 + 0.3, TOP_F, 10, TOP_F, TOP_H, back=False)
    street(-8, TOP_F, -W / 2 - 0.3, TOP_F, TOP_H, back=False)

    # ================= behind the stair-side houses, below the top landing's corners: two rows of tall street-level houses
    # each side (back to back), so from the landing's corners you see roofs, not empty ground with the landing's houses over it
    # (all the small model, 5.01 m deep, so the two rows butt back to back exactly)
    small_ = ["SM_HouseSmall"]; DS_ = B["SM_HouseSmall"][1][1] - B["SM_HouseSmall"][0][1]
    street(9.0, TOP_F, 26.0, TOP_F, 0.0, back=False, tall=1.3, cycle=small_, grp="building2", rowd=DS_ + 0.03)                    # east: fronts facing the landing
    street(26.0, TOP_F - 2 * DS_, 9.0, TOP_F - 2 * DS_, 0.0, back=False, tall=1.3, cycle=small_, grp="building2", rowd=DS_ + 0.03)  # (its back-to-back row)
    street(-26.0, TOP_F, -9.0, TOP_F, 0.0, back=False, tall=1.3, cycle=small_, grp="building2", rowd=DS_ + 0.03)                  # west
    street(-9.0, TOP_F - 2 * DS_, -26.0, TOP_F - 2 * DS_, 0.0, back=False, tall=1.3, cycle=small_, grp="building2", rowd=DS_ + 0.03)

    # ================= the outer corners (filled with tall houses) and ground under all the house belts
    block(-34.0, -45.0, -10.0, -23.0, 0.0, "ne")                              # south-west corner
    block(-30.0, 0.0, -10.0, 12.0, 0.0, "se")                                 # north-west corner
    block(CH_R1 + 1.0, -45.0, CH_R1 + 17.0, -14.0, 0.0, "wn")                 # south-east, past the lane
    block(24.0, 0.0, 40.0, 14.0, 0.0, "ws")                                   # north-east
    block(10.0, GATE_F, 26.0, GATE_F + 14.0, TOP_H, "ws")                      # beyond the top landing's corners
    block(-24.0, GATE_F, -8.0, GATE_F + 14.0, TOP_H, "es")
    ground(-34.0, -45.0, -10.0, 12.0, 0.0)                                    # west belt
    ground(-10.0, -45.0, CH_R1 + 17.0, -23.0, 0.0)                            # south belt
    ground(CH_R1 + 1.0, -23.0, CH_R1 + 17.0, CH_F0, 0.0)                      # past the lane
    ground(22.0, CH_F1, 40.0, 14.0, 0.0)                                      # north-east
    ground(-30.0, 0.0, -3.3, TOP_F, 0.0)                                      # both sides of the stairs
    ground(3.3, 0.0, 30.0, TOP_F, 0.0)
    ground(-24.0, TOP_F, -6.0, GATE_F + 14.0, TOP_H)                          # round the top landing
    ground(8.0, TOP_F, 26.0, GATE_F + 14.0, TOP_H)

    # ================= the courtyard
    fr, ff = 1.5, -11.5
    for (m_, h_, n_) in (("SM_Fountain", 0.0, "fountain"), ("sm_fountainstatue", 0.6, "")):      # (SM_FountainEdge is a plaza's ring wall, not part of the fountain)      # (replaced by Fountain Plaza's own fountain when that map is there)
        add(m_, fr, ff, h_, 0.0, mode="center", grp="fountain", note=n_).fountain = True
    for (rr, ff2) in ((-4.5, -4.3), (4.5, -4.3), (20.6, -4.4), (10.5, -18.6), (-5.4, -18.6)):
        add("SM_LampPost1", rr, ff2, 0.0, 90.0, grp="prop")
    for (rr, ff2, y) in ((-3.0, -17.5, 10), (-1.0, -17.0, 30), (9.0, -5.0, -20)):
        add("SM_CoffinWood", rr, ff2, 0.0, y, grp="prop")
    add("SM_Bench", 15.0, -4.6, 0.0, 0.0, grp="prop")
    for (rr, ff2, hh_) in FIRE_SPOTS:
        add("SM_BonfireKindling", rr, ff2, hh_, 20.0, mode="center", grp="fire", note="broken wood + fire"); FIRES.append((rr, ff2, hh_ + 0.15))

    # ================= the iron fence: the playable ground is fenced off from the strip in front of the houses, as round the
    # Tomb of Oedon (SM_railtrim in MI_Fence1, stretched to 1.8 m tall, at most 5 m a panel, an SM_railingcorner_big post at every joint)
    fence([(-6.5, -3.5), (-6.5, -19.6), (13.0, -19.6)], 0.0)                              # west and south sides
    fence([(-3.5, 0.0), (-3.5, -3.5), (-6.5, -3.5)], 0.0)                                 # north side, west of the stairs
    fence([(3.5, 0.0), (3.5, -3.5), (22.0, -3.5), (22.0, CH_F1)], 0.0)                    # north side east of the stairs, and the end by the chapel
    fence([(-5.4, GATE_F), (-5.4, GATE_F - 2.0), (-6.0, GATE_F - 2.0), (-6.0, TOP_F + 2.0), (-3.3, TOP_F + 2.0), (-3.3, TOP_F)], TOP_H)      # the top landing
    fence([(0.2, GATE_F), (0.2, GATE_F - 2.0), (8.0, GATE_F - 2.0), (8.0, TOP_F + 2.0), (3.3, TOP_F + 2.0), (3.3, TOP_F)], TOP_H)

    # ================= front yards in the strip outside the fence (dirt, long grass, a grave or coffin), fenced at their sides
    yard(-10.0, -19.6, -6.5, -14.6, 0.0, [((-6.5, -14.6), (-10.0, -14.6)), ((-6.5, -19.6), (-10.0, -19.6))], props=("SM_GravestoneCluster1",))
    yard(-10.0, -8.0, -6.5, -3.5, 0.0, [((-6.5, -8.0), (-10.0, -8.0)), ((-6.5, -3.5), (-10.0, -3.5))], props=("SM_CoffinWood", "SM_CoffinWood"), tree=True)
    yard(-4.0, -23.0, 1.5, -19.6, 0.0, [((-4.0, -19.6), (-4.0, -23.0)), ((1.5, -19.6), (1.5, -23.0))], props=("SM_GravestoneSingle1", "SM_GravestoneSingle1"))
    yard(6.0, -23.0, 12.0, -19.6, 0.0, [((6.0, -19.6), (6.0, -23.0)), ((12.0, -19.6), (12.0, -23.0))], props=("SM_CoffinMetal",), tree=True)
    yard(7.0, -3.5, 14.0, 0.0, 0.0, [((7.0, -3.5), (7.0, 0.0)), ((14.0, -3.5), (14.0, 0.0))], props=("SM_GravestoneCluster1",))
    # ...and the rest of the fenced-off strip, so all of it is front yards (no props where a gap between houses opens)
    yard(-10.0, -14.6, -6.5, -8.0, 0.0, [])                                                # west, by the gap
    yard(-10.0, -3.5, -3.5, 0.0, 0.0, [], props=("SM_CoffinWood",))                         # north-west corner
    yard(-10.0, -23.0, -4.0, -19.6, 0.0, [], props=("SM_GravestoneSingle1",))               # south-west corner
    yard(1.5, -23.0, 6.0, -19.6, 0.0, [])                                                  # south, by the gap
    yard(12.0, -23.0, 13.0, -19.6, 0.0, [])
    yard(13.0, -23.0, CH_R1 - 3.5, -21.0, 0.0, [((13.0, -21.0), (CH_R1 - 3.5, -21.0), (CH_R1 - 3.5, -23.0))])      # the lane's house side (the chapel side stays a path)
    yard(3.5, -3.5, 7.0, 0.0, 0.0, [], props=("SM_CoffinWood",))                            # north, east of the stairs
    yard(14.0, -3.5, 20.0, 0.0, 0.0, [((20.0, -3.5), (20.0, 0.0))])                        # (by the gap)
    yard(20.0, -3.5, 24.0, 0.0, 0.0, [], props=("SM_GravestoneSingle1",))
    yard(22.0, CH_F1, 24.0, -3.5, 0.0, [])                                                 # the end by the chapel
    yard(-8.0, TOP_F, -3.3, TOP_F + 2.0, TOP_H, [])                                        # round the top landing
    yard(-8.0, TOP_F + 2.0, -6.0, GATE_F - 2.0, TOP_H, [])
    yard(-8.0, GATE_F - 2.0, -5.4, GATE_F, TOP_H, [])
    yard(3.3, TOP_F, 10.0, TOP_F + 2.0, TOP_H, [])
    yard(8.0, TOP_F + 2.0, 10.0, GATE_F - 2.0, TOP_H, [])
    yard(0.4, GATE_F - 2.0, 10.0, GATE_F, TOP_H, [])
    return P

# fires (a pile of broken wood burning): one down every alley; and floor lamps (the Dream's / the notes' lanterns, no travel) each side of the
# chapel doors. The fires go into the map as P_FireFlameMed scopes; the floor lamps into floorlamps_cw_courtyard.txt
RM_R1, RM_HW = CH_R0 + 6.5, 2.5          # the porch behind the chapel doors: 6.5 m deep, 5 m wide
FIRE_SPOTS = []                      # (fires in the open: none; every alley has one)
FIRES = []
FLOOR_LAMPS = [(CH_R0 - 0.6, CF - 2.8, 0.0), (CH_R0 - 0.6, CF + 2.8, 0.0)]

# spawn and the way back into the chapel (a door-type level loader; the Vita links it to the chapel's door 1)
SPAWN = (CH_R0 - 3.5, CF, 0.0)
LOADER = ("BP_LevelLoader_Chapel", (CH_R0, CF, 0.0), (CH_R0 - 3.6, CF, 0.0))     # name, doorway (floor), arrival spot: the doorway
# itself takes you into the chapel, as before (the porch behind the open doors is only there to be seen through them)

# ------------------------------------------------------------------ mesh files
SEARCH = ["BP/General/Doors", "Env/Yharnam/Mesh", "Env/General/Mesh", "General/Mesh", "Char/Enemies/Yharnamites/Mesh", "Env/HuntersDream/Mesh", "Env/Clinic/Mesh"]

def nums(s):
    return [float(x) for x in re.findall(r'[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?', s)]

GABLES = []          # (r of the gable's plane, f where its base starts, f where it ends, base height, apex height): apex over the middle

def gable_pieces(root):
    """the chapel's gables from SM_Triangle (Env/General/Mesh): its points are read to find which way it stands and
    whether its tip is over the middle (one piece per gable) or over one end (a right triangle: two, one mirrored)
    -> (pieces, note); no pieces when the mesh is missing or is not a flat triangle"""
    tried = []
    for tm_ in ("SM_Triangle", "SM_EnvPlane45", "SM_TriangleGlass"):      # the first flat triangle the assets have
        rel = find_mesh(root, tm_)
        if not rel: tried.append(tm_ + " missing"); continue
        pts = sorted(set((round(v[0], 4), round(v[1], 4), round(v[2], 4)) for v in mesh_points(root, rel)))
        if len(pts) < 3: tried.append(tm_ + " has no points"); continue
        lo = [min(v[i] for v in pts) for i in range(3)]; hi = [max(v[i] for v in pts) for i in range(3)]
        ext = [hi[i] - lo[i] for i in range(3)]; fl = ext.index(min(ext)); ax = [i for i in range(3) if i != fl]
        def hull_(P_):                             # its outline (a triangle may be cut into many small ones inside)
            P_ = sorted(set(P_))
            def cr(o, a_, b_): return (a_[0] - o[0]) * (b_[1] - o[1]) - (a_[1] - o[1]) * (b_[0] - o[0])
            lo_, up_ = [], []
            for p_ in P_:
                while len(lo_) >= 2 and cr(lo_[-2], lo_[-1], p_) <= 1e-6: lo_.pop()
                lo_.append(p_)
            for p_ in reversed(P_):
                while len(up_) >= 2 and cr(up_[-2], up_[-1], p_) <= 1e-6: up_.pop()
                up_.append(p_)
            return lo_[:-1] + up_[:-1]
        corners_ = hull_([(round(v[ax[0]], 3), round(v[ax[1]], 3)) for v in pts])
        if ext[fl] > 0.05 * max(ext) or len(corners_) != 3: tried.append(tm_ + " is not a flat triangle"); continue
        break
    else:
        return [], "no triangle piece for the chapel's gables (%s): they keep their stepped stand-in" % "; ".join(tried)
    tri_name = tm_
    found = None
    for u in ax:                                  # the up axis: the one with a single tip at one extreme
        hh = ax[0] if u == ax[1] else ax[1]
        for sgn in (1, -1):
            ex = hi[u] if sgn > 0 else lo[u]
            tip = [v for v in pts if abs(v[u] - ex) < 0.02 * ext[u] + 1e-4]
            base = lo[u] if sgn > 0 else hi[u]
            bs_ = [v[hh] for v in pts if abs(v[u] - base) < 0.02 * ext[u] + 1e-4]      # the base: an edge across the full width
            if len(set(round(v[hh], 3) for v in tip)) == 1 and bs_ and min(bs_) < lo[hh] + 0.02 * ext[hh] + 1e-4 and max(bs_) > hi[hh] - 0.02 * ext[hh] - 1e-4:
                tpos = (tip[0][hh] - lo[hh]) / (ext[hh] or 1.0)
                found = (u, hh, ex, base, tip[0][hh], tpos); break
        if found: break
    if not found or ext[ax[0]] < 1e-3 or ext[ax[1]] < 1e-3:
        return [], "SM_Triangle is not a plain flat triangle: the gables keep their stepped stand-in"
    u, hh, ex, base, tip_h, tpos = found; mid_fl = (lo[fl] + hi[fl]) / 2.0
    out = []
    def piece(r_, h_src, h_dst, h0w, h1w):
        """mesh h = h_src[0] -> f = h_dst[0], h_src[1] -> h_dst[1]; mesh u = base -> h0w, tip -> h1w; flat axis along r"""
        sh = (h_dst[1] - h_dst[0]) / (h_src[1] - h_src[0]); su = (h1w - h0w) / (ex - base)
        M = [[0.0] * 3 for _ in range(3)]
        M[1][hh] = sh; M[2][u] = su; M[0][fl] = 1.0          # columns: mesh axis -> world (X = r, Y = f, Z = h)
        p0 = [0.0, 0.0, 0.0]; p0[hh] = h_src[0]; p0[u] = base; p0[fl] = mid_fl
        w0 = [sum(M[i][k] * p0[k] for k in range(3)) for i in range(3)]
        T = [(r_ - w0[0]) * 100.0, (h_dst[0] - w0[1]) * 100.0, (h0w - w0[2]) * 100.0]
        R, S = decompose(M)
        q = Piece(tri_name, r_, (h_dst[0] + h_dst[1]) / 2.0, h0w, 0.0, mat="chapel", grp="chapel")
        q.fixed = (rel, T, R, S); out.append(q)
    for (r_, fa, fb, h0w, h1w) in GABLES:
        if 0.4 < tpos < 0.6:                      # tip over the middle: one triangle across the whole end
            piece(r_, (lo[hh], hi[hh]), (fa, fb), h0w, h1w)
        else:                                     # a right triangle: its upright side at the middle, two of them back to back
            far = hi[hh] if tpos < 0.5 else lo[hh]
            fm = (fa + fb) / 2.0
            piece(r_, (tip_h, far), (fm, fa), h0w, h1w); piece(r_, (tip_h, far), (fm, fb), h0w, h1w)
    return out, "the chapel's gables are " + tri_name + " (%s, %d pieces), up to the roof line at both ends" % ("one per end" if 0.4 < tpos < 0.6 else "two halves per end", len(out))

def find_mesh(root, name):
    for d in SEARCH:
        p = os.path.join(root, d)
        try:
            for n in os.listdir(p):
                if n.lower() == (name + ".usda").lower():
                    return os.path.join(d, n)
        except OSError:
            pass
    return None

_pts = {}
def mesh_points(root, rel):
    if rel not in _pts:
        t = open(os.path.join(root, rel), encoding="utf-8", errors="replace").read()
        m = re.search(r'point3f\[\]\s+points\s*=\s*\[(.*?)\]', t, re.S)
        v = nums(m.group(1)) if m else []
        _pts[rel] = [(v[i] / 100.0, v[i + 1] / 100.0, v[i + 2] / 100.0) for i in range(0, len(v) - 2, 3)]
        mm = re.findall(r'GeomSubset\s+"(\w+)"', t)
        _pts[rel + "#sec"] = mm or ["Section_0"]
        mc = re.search(r'int\[\]\s+faceVertexCounts\s*=\s*\[(.*?)\]', t, re.S); mi = re.search(r'int\[\]\s+faceVertexIndices\s*=\s*\[(.*?)\]', t, re.S)
        tris = []
        if mc and mi:
            cnt = [int(c) for c in nums(mc.group(1))]; idx = [int(c) for c in nums(mi.group(1))]; k = 0
            for c in cnt:
                for j in range(1, c - 1):
                    if k + j + 1 < len(idx): tris.append((idx[k], idx[k + j], idx[k + j + 1]))
                k += c
        _pts[rel + "#tri"] = tris
    return _pts[rel]

def end_areas(root, rel):
    """how much wall a house model has at each end (x min, x max): the area of its faces lying across that end, m2"""
    pts = mesh_points(root, rel); tris = _pts.get(rel + "#tri", [])
    (x0, y0, z0), (x1, y1, z1) = bounds(pts); a0 = a1 = 0.0; tol = max(0.4, 0.06 * (x1 - x0))
    for (i, j, k) in tris:
        if max(i, j, k) >= len(pts): continue
        A, B_, C = pts[i], pts[j], pts[k]
        u = [B_[n] - A[n] for n in range(3)]; v = [C[n] - A[n] for n in range(3)]
        n_ = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]); ar = 0.5 * math.sqrt(sum(c * c for c in n_))
        if ar < 1e-6 or abs(n_[0]) / (2 * ar) < 0.7: continue
        cx = (A[0] + B_[0] + C[0]) / 3
        if abs(cx - x0) < tol: a0 += ar
        elif abs(cx - x1) < tol: a1 += ar
    return a0, a1, (y1 - y0) * (z1 - z0)

def bounds(pts):
    xs, ys, zs = zip(*pts)
    return (min(xs), min(ys), min(zs)), (max(xs), max(ys), max(zs))

# ------------------------------------------------------------------ maths (3x3 lists)
def mm(A, B_): return [[sum(A[i][k] * B_[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
def mv(A, v): return [sum(A[i][k] * v[k] for k in range(3)) for i in range(3)]
def rz(deg):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg)); return [[c, -s, 0], [s, c, 0], [0, 0, 1]]
def rx(deg):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg)); return [[1, 0, 0], [0, c, -s], [0, s, c]]
def quat(R):
    t = R[0][0] + R[1][1] + R[2][2]
    if t > 0:
        s = math.sqrt(t + 1.0) * 2; w = 0.25 * s; x = (R[2][1] - R[1][2]) / s; y = (R[0][2] - R[2][0]) / s; z = (R[1][0] - R[0][1]) / s
    elif R[0][0] > R[1][1] and R[0][0] > R[2][2]:
        s = math.sqrt(1.0 + R[0][0] - R[1][1] - R[2][2]) * 2; w = (R[2][1] - R[1][2]) / s; x = 0.25 * s; y = (R[0][1] + R[1][0]) / s; z = (R[0][2] + R[2][0]) / s
    elif R[1][1] > R[2][2]:
        s = math.sqrt(1.0 + R[1][1] - R[0][0] - R[2][2]) * 2; w = (R[0][2] - R[2][0]) / s; x = (R[0][1] + R[1][0]) / s; y = 0.25 * s; z = (R[1][2] + R[2][1]) / s
    else:
        s = math.sqrt(1.0 + R[2][2] - R[0][0] - R[1][1]) * 2; w = (R[1][0] - R[0][1]) / s; x = (R[0][2] + R[2][0]) / s; y = (R[1][2] + R[2][1]) / s; z = 0.25 * s
    return (w, x, y, z)

def climb_turn(pts):
    """the quarter turn (degrees about Z) that makes the mesh climb towards +X: compares the top heights at the two ends of each axis"""
    (x0, y0, _), (x1, y1, _) = bounds(pts)
    def ends(ax, lo, hi):
        span = hi - lo
        if span < 1e-3: return 0.0
        a = [p[2] for p in pts if p[ax] <= lo + 0.2 * span]; b = [p[2] for p in pts if p[ax] >= hi - 0.2 * span]
        return (max(b) if b else 0) - (max(a) if a else 0)
    dx, dy = ends(0, x0, x1), ends(1, y0, y1)
    if abs(dx) >= abs(dy): return 0.0 if dx >= 0 else 180.0
    return -90.0 if dy > 0 else 90.0          # climbing +Y: turn -90 so +Y becomes +X

def place(root, p, pts_fn=None):
    """-> (mesh_rel, translate_cm, R (3x3), scale) for one piece, or None; pts_fn(mesh) stands in for the mesh files (previews)"""
    if p.fixed and not pts_fn:
        return p.fixed, None
    if pts_fn:
        rel, pts = p.mesh, pts_fn(p.mesh)
    else:
        rel = find_mesh(root, p.mesh)
        if not rel:
            return None, "mesh %s not found" % p.mesh
        pts = mesh_points(root, rel)
    if not pts:
        return None, "mesh %s has no points" % p.mesh
    Ryaw = rz(90.0 - p.yaw)                      # the piece's +X (yaw from +f towards +r) in X = r, Y = f
    if p.tilt == "wall":
        Rl = rx(90.0)
    elif p.tilt == "lay":                        # a standing prop laid down on its back (a coffin): its height runs along -Y
        Rl = rx(-90.0)
    elif isinstance(p.tilt, tuple):
        Rl = rx(p.tilt[1])
    else:
        Rl = [[1, 0, 0], [0, 1, 0], [0, 0, 1]]
    pos = list(p.pos)
    if p.mode == "pivot":
        R = mm(Ryaw, Rl); S = list(p.s); T = pos
    elif p.mode == "center":
        S = list(p.s)
        (a0, b0, c0), (a1, b1, c1) = bounds([mv(Rl, [v[i] * S[i] for i in range(3)]) for v in pts])      # (measured after its scale and tilt)
        off = [-(a0 + a1) / 2, -(b0 + b1) / 2, -c0]
        R = mm(Ryaw, Rl); w = mv(Ryaw, off)
        T = [pos[i] + w[i] for i in range(3)]
    elif p.mode == "rail":                        # a stair fence: turned to climb towards +X, then sized so its bottom edge runs up one stretch of the flight
        # the fence's long axis, and which way it climbs: from its BOTTOM edge (its posts' tips can make the top misleading)
        (a0, b0, c0), (a1, b1, c1) = bounds(pts)
        def bottom_rise(tp_):
            (p0, _, _), (p1, _, _) = bounds(tp_); sp = max(p1 - p0, 1e-3)
            lo_ = [v[2] for v in tp_ if v[0] <= p0 + 0.15 * sp]; hi_ = [v[2] for v in tp_ if v[0] >= p1 - 0.15 * sp]
            return (min(hi_) if hi_ else 0.0) - (min(lo_) if lo_ else 0.0)
        best = None
        for q_try in ((0.0, -90.0, 180.0, 90.0) if (a1 - a0) >= (b1 - b0) else (-90.0, 90.0, 0.0, 180.0))[:4]:
            tp_ = [mv(rz(q_try), v) for v in pts]; (p0, _, _), (p1, _, _) = bounds(tp_)
            if p1 - p0 < 0.6 * max(a1 - a0, b1 - b0): continue     # (only along the long axis)
            r_ = bottom_rise(tp_)
            if best is None or r_ > best[1]: best = (q_try, r_)
        q = best[0] if best else climb_turn(pts)
        if best and abs(best[1]) < 0.2:                           # a flat bottom: go by the top edge instead
            q = climb_turn(pts)
        Q = rz(q); tp = [mv(Q, v) for v in pts]
        (a0, b0, c0), (a1, b1, c1) = bounds(tp); span = max(a1 - a0, 1e-3)
        lo_e = [v[2] for v in tp if v[0] <= a0 + 0.15 * span]; hi_e = [v[2] for v in tp if v[0] >= a1 - 0.15 * span]
        z_lo = min(lo_e) if lo_e else c0; rise0 = (min(hi_e) if hi_e else c0) - z_lo
        run_, rise_ = p.box
        S_l = [run_ / span, 1.0, rise_ / rise0 if rise0 > 0.2 else 1.0]
        off = [-a0 * S_l[0], -(b0 + b1) / 2, -z_lo * S_l[2]]
        perm = [0, 1, 2] if abs(q) % 180 < 1 else [1, 0, 2]
        S = [0, 0, 0]
        for i in range(3): S[perm[i]] = S_l[i]
        R = mm(Ryaw, Q); w = mv(Ryaw, off); T = [pos[i] + w[i] for i in range(3)]
    else:                                         # fit
        if p.asc == "wide":                       # (a door leaf: its width along X)
            (a0, b0, _), (a1, b1, _) = bounds(pts); q = 0.0 if a1 - a0 >= b1 - b0 else -90.0
        else:
            q = climb_turn(pts) if p.asc else 0.0
        Q = rz(q)
        tp = [mv(Q, v) for v in pts]
        (a0, b0, c0), (a1, b1, c1) = bounds(tp)
        bx = p.box; lo, hi = [a0, b0, c0], [a1, b1, c1]
        S_l, off = [1, 1, 1], [0, 0, 0]
        for i in range(3):
            t0, t1 = bx[i], bx[i + 3]
            size = hi[i] - lo[i]
            if t0 is not None and t1 is not None and size > 1e-4:
                S_l[i] = (t1 - t0) / size; off[i] = t0 - lo[i] * S_l[i]          # stretched to fill the box
            elif t0 is not None and t1 is not None:
                off[i] = (t0 + t1) / 2 - (lo[i] + hi[i]) / 2                     # flat on this axis: centred in it
            elif t0 is not None:
                off[i] = t0 - lo[i]                                               # natural size, from t0
            else:
                off[i] = -lo[i]
        # the stretch is along the turned axes; for a quarter turn it is the mesh's own axes, swapped
        perm = [0, 1, 2] if abs(q) % 180 < 1 else [1, 0, 2]
        S = [0, 0, 0]
        for i in range(3): S[perm[i]] = S_l[i]
        R = mm(Ryaw, Q)
        w = mv(Ryaw, off)
        T = [pos[i] + w[i] for i in range(3)]
    return (rel, [v * 100.0 for v in T], R, S), None

# ------------------------------------------------------------------ USD writing
def fmt(v): return "%.5g" % v

# the playable ground (r0, f0, r1, f1): no house may stand on it (they would poke into the stairs or through the fences)
BUDGET = 85000      # triangles: the last courtyard that loaded fine had about this many (memory is tight on the Vita)
KEEP_OUT = [(-6.5, -19.6, 13.0, -3.5), (-3.3, -3.5, 3.3, TOP_F), (13.0, CH_F1, 22.0, -3.5), (-6.0, TOP_F, 8.0, GATE_F)]

def turn_round(root, p):
    """a house whose open end would face the street (the first or last of a row) is turned round, standing on the same spot,
    so the end the model does have faces out (the game's houses are made to stand in rows)"""
    if not (p.run_first or p.run_last): return False
    rel = find_mesh(root, p.mesh)
    if not rel: return False
    a0, a1, full = end_areas(root, rel)
    f0, f1 = a0 > 0.2 * full, a1 > 0.2 * full
    need0, need1 = p.run_first, p.run_last
    bad = (need0 and not f0) + (need1 and not f1); bad_t = (need0 and not f1) + (need1 and not f0)
    if bad_t >= bad: return False
    (x0, y0, _), (x1, y1, _) = bounds(mesh_points(root, rel))
    y_ = math.radians(p.yaw); fw = (math.sin(y_), math.cos(y_)); lf = (-math.cos(y_), math.sin(y_)); sx, sy, _ = p.s
    p.pos = (p.pos[0] + fw[0] * (x0 + x1) * sx + lf[0] * (y0 + y1) * sy, p.pos[1] + fw[1] * (x0 + x1) * sx + lf[1] * (y0 + y1) * sy, p.pos[2])
    p.yaw += 180.0
    return True

def footprint(root, p, res):
    rel, T, R, S = res
    (x0, y0, z0), (x1, y1, z1) = bounds(mesh_points(root, rel))
    cs = [[T[n] / 100.0 + sum(R[n][k] * (c[k] * S[k]) for k in range(3)) for n in range(3)] for c in ((x0, y0, 0), (x1, y0, 0), (x1, y1, 0), (x0, y1, 0))]
    return min(c[0] for c in cs), min(c[1] for c in cs), max(c[0] for c in cs), max(c[1] for c in cs)

def decompose(A):
    """a 3x3 (rotation x scale, maybe mirrored) -> (R, S)"""
    S = [math.sqrt(sum(A[r][c] ** 2 for r in range(3))) or 1.0 for c in range(3)]
    R = [[A[r][c] / S[c] for c in range(3)] for r in range(3)]
    det = (R[0][0] * (R[1][1] * R[2][2] - R[1][2] * R[2][1]) - R[0][1] * (R[1][0] * R[2][2] - R[1][2] * R[2][0]) + R[0][2] * (R[1][0] * R[2][1] - R[1][1] * R[2][0]))
    if det < 0:
        S[0] = -S[0]
        for r in range(3): R[r][0] = -R[r][0]
    return R, S

_FNEAR = []
FOUNTAIN_D = 7.0      # metres across: the largest the courtyard fountain may be (a bigger one is scaled down)
def fountain_copy(root, at):
    """the fountain as Fountain Plaza has it: SM_Fountain and whatever fountain pieces (statue, water) stand with it, with that map's
    own materials, moved to `at` (r, f, h) and standing on the floor. Not SM_FountainEdge: that is the ring of wall round the
    plaza's lower courtyard. [] when that map or its fountain is not there."""
    try:
        pl = map_placements(root, "MP_CY_FountainPlaza.usda")
    except Exception as e:
        return [], "Fountain Plaza could not be read (%s): the stand-in fountain is used" % e
    if not pl: return [], "MP_CY_FountainPlaza.usda not found: the stand-in fountain is used"
    base = lambda ref: os.path.basename(ref).lower()
    anc = next((q for q in pl if base(q[0]) == "sm_fountain.usda"), None) or next((q for q in pl if base(q[0]) == "sm_fountainstatue.usda"), None)
    if not anc: return [], "no SM_Fountain in Fountain Plaza (%s): the stand-in fountain is used" % ", ".join(sorted(set(os.path.splitext(os.path.basename(q[0]))[0] for q in pl if "ountain" in base(q[0])))) or "no fountain pieces at all"
    ax, ay, az = anc[1][1]
    out = []; near = []
    for ref, (A, t), ov in pl:
        dx, dy, dz = (t[0] - ax) / 100.0, (t[1] - ay) / 100.0, (t[2] - az) / 100.0
        b = base(ref); d = math.hypot(dx, dy); mats = " ".join(ov.values()).lower()
        if d < 8.0 and abs(dz) < 8.0: near.append("%s %.1f m%s" % (os.path.splitext(os.path.basename(ref))[0], d, (" (" + ", ".join(sorted(set(os.path.splitext(os.path.basename(v))[0] for v in ov.values()))) + ")") if ov else ""))
        keep = ("fountain" in b and "fountainedge" not in b and d < 6.0 and abs(dz) < 6.0) or \
               (b.startswith("sm_envplane") and "water" in mats and d < 5.0 and abs(dz) < 3.0)
        if not keep: continue
        R, S = decompose(A)
        out.append((ref, [at[0] * 100.0 + dx * 100.0, at[1] * 100.0 + dy * 100.0, at[2] * 100.0 + dz * 100.0], R, S, ov))
    _FNEAR[:] = near
    try:                                         # standing on our floor: the fountain's lowest point at the floor; too big: scaled down
        fr_m = find_mesh(root, "SM_Fountain")
        f_ = next((o for o in out if base(o[0]) == "sm_fountain.usda"), None)
        if fr_m and f_:
            R_, S_ = f_[2], f_[3]; P_ = mesh_points(root, fr_m)
            zs = [sum(R_[2][k] * (v[k] * S_[k]) for k in range(3)) for v in P_]
            dia = 2 * max(max(abs(v[0] * S_[0]), abs(v[1] * S_[1])) for v in P_)
            if dia > FOUNTAIN_D * 1.3:
                sc = FOUNTAIN_D / dia; cx_, cy_, cz_ = f_[1]
                out = [(o[0], [cx_ + (o[1][0] - cx_) * sc, cy_ + (o[1][1] - cy_) * sc, cz_ + (o[1][2] - cz_) * sc], o[2], [v * sc for v in o[3]], o[4]) for o in out]
                zs = [z * sc for z in zs]; dia *= sc
            f_ = next((o for o in out if base(o[0]) == "sm_fountain.usda"), None)
            lift = at[2] * 100.0 - (f_[1][2] + min(zs) * 100.0)
            out = [(o[0], [o[1][0], o[1][1], o[1][2] + lift], o[2], o[3], o[4]) for o in out]
            _FNEAR.insert(0, "fountain %.1f m across, %.1f m tall, set on the floor" % (dia, max(zs) - min(zs)))
    except Exception:
        pass
    return out, "fountain copied from Fountain Plaza: %d pieces (%s); round it there: %s" % (len(out), ", ".join(sorted(set(os.path.splitext(os.path.basename(o[0]))[0] for o in out))), "; ".join(_FNEAR[:12]))

def map_placements(root, name):
    """every mesh placement in an exported map: (mesh ref, (A, t) in cm, {section: material ref}); refs relative to the map's folder"""
    mp = None
    for dp, dn, fn in os.walk(os.path.join(root, "Maps")):
        for f in fn:
            if f.lower() == name.lower(): mp = os.path.join(dp, f)
    if not mp: return None
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import convert_level as C
    tree = C.parse_tree(mp); pl = []
    def walk(p, xf):
        if p.kind in ("Xform", "Mesh", "Scope"):
            local = ([[1, 0, 0], [0, 1, 0], [0, 0, 1]], [0, 0, 0]) if (p.kind == "Scope" and not p.refs) else C.local_xf(p)
            xf = C.compose(xf, local) if p.kind != "Scope" else xf
        if p.kind == "Mesh" and p.refs:
            over_mats, over = {}, {}
            def col(q):
                if q.kind == "Material" and q.refs: over_mats[q.name] = q.refs[0]
                if q.kind == "GeomSubset" and q.binding: over[q.name] = q.binding.rstrip("/").split("/")[-1]
                for c in q.children: col(c)
            col(p)
            pl.append((p.refs[0], xf, {sec: over_mats[mn] for sec, mn in over.items() if mn in over_mats}))
        for c in p.children: walk(c, xf)
    walk(tree, ([[1, 0, 0], [0, 1, 0], [0, 0, 1]], [0, 0, 0]))
    return pl

_CHAP_TILE = [5.0, 5.0]
_CHAP_CEIL = [None]
def chapel_wall_material(root):
    """the material the PSX chapel's own walls are made of inside (its upright planes' most used one), so the outside matches"""
    try:
        pl = map_placements(root, "MP_OedonChapel.usda")
    except Exception as e:
        return None, "MP_OedonChapel.usda could not be read (%s): the chapel keeps MI_BrickWall" % e
    if not pl: return None, "MP_OedonChapel.usda not found: the chapel keeps MI_BrickWall"
    cnt, sizes = {}, {}
    for ref, (A, t), ov in pl:
        if not os.path.basename(ref).lower().startswith("sm_envplane") or not ov: continue
        nz = A[2][2] / (math.sqrt(A[0][2] ** 2 + A[1][2] ** 2 + A[2][2] ** 2) or 1.0)      # the plane's normal: its +Z turned
        if abs(nz) > 0.3: continue                                                      # floors and ceilings: not walls
        cols = [math.sqrt(sum(A[r][c] ** 2 for r in range(3))) for c in range(3)]
        hz_ = [abs(A[2][c]) / (cols[c] or 1.0) for c in range(2)]                        # which of the plane's two axes stands upright
        up_, al_ = (1, 0) if hz_[1] > hz_[0] else (0, 1)
        sz_ = (cols[al_] * 5.0, cols[up_] * 5.0)                                         # (width along the wall, height), metres (the plane is 5 m)
        for m in set(ov.values()): cnt[m] = cnt.get(m, 0) + 1; sizes.setdefault(m, []).append(sz_)
    if not cnt: return None, "no wall planes found in MP_OedonChapel.usda: the chapel keeps MI_BrickWall"
    med = lambda m, k: sorted(v[k] for v in sizes[m])[len(sizes[m]) // 2]
    ce_ = [m for m in cnt if "ceiling" in os.path.basename(m).lower()]
    if ce_: _CHAP_CEIL[0] = max(ce_, key=cnt.get)
    # the most used wall material whose panels are at least 2 m wide (narrow arch strips would need hundreds of planes outside)
    wide = [m for m in cnt if med(m, 0) >= 2.0 and "ceiling" not in os.path.basename(m).lower()]
    best = max(wide, key=cnt.get) if wide else max(cnt, key=cnt.get)
    ws = sorted(v[0] for v in sizes[best]); hs = sorted(v[1] for v in sizes[best])
    _CHAP_TILE[:] = [min(5.0, max(2.0, ws[len(ws) // 2])), min(5.0, max(2.0, hs[len(hs) // 2]))]      # its usual panel size inside
    return best, "the chapel's walls are tiled %.2f x %.2f m like its inside; " % tuple(_CHAP_TILE) + "the chapel's outside walls use its inside wall material %s (%d of its wall planes; others: %s)" % (os.path.basename(best), cnt[best], ", ".join("%s %d" % (os.path.basename(k), v) for k, v in sorted(cnt.items(), key=lambda kv: -kv[1])[1:4]) or "none")

def emit_mesh(lines, scope, prim, ref, T, R, S, mats, sections, ind="        "):
    """one mesh placement; ref is relative to the map file; mats: {section: material ref}"""
    w, x, y, z = quat(R)
    lines += [ind + 'def Mesh "%s" (' % prim, ind + '    prepend references = @%s@' % ref, ind + ')', ind + '{',
              ind + '    uniform token[] xformOpOrder = ["xformOp:translate", "xformOp:orient", "xformOp:scale"]',
              ind + '    float3 xformOp:translate = (%s, %s, %s)' % tuple(fmt(v) for v in T),
              ind + '    quatf xformOp:orient = (%s, %s, %s, %s)' % (fmt(w), fmt(x), fmt(y), fmt(z)),
              ind + '    float3 xformOp:scale = (%s, %s, %s)' % tuple(fmt(v) for v in S)]
    if mats:
        names = {}
        for sec, mref in mats.items():
            nm = os.path.splitext(os.path.basename(mref))[0]; names[sec] = nm
        lines += ['', ind + '    def Scope "OverrideMaterials"', ind + '    {']
        for nm, mref in sorted(set((names[sec], mats[sec]) for sec in mats)):
            lines += [ind + '        def Material "%s" (' % nm, ind + '            prepend references = @%s@' % mref, ind + '        )', ind + '        {', ind + '        }']
        lines += [ind + '    }']
        for sec in sections:
            if sec not in names: continue
            lines += ['', ind + '    over GeomSubset "%s" (' % sec, ind + '        prepend apiSchemas = ["MaterialBindingAPI"]', ind + '    )', ind + '    {',
                      ind + '        rel material:binding = </%s/%s/%s/OverrideMaterials/%s>' % (MAP_NAME, scope, prim, names[sec]), ind + '    }']
    lines += [ind + '}']

_TRI = [0]; _TRIM = {}
def resolve_overlaps(root, P):
    """no two houses may overlap (their faces would fight): in order (the rows facing the streets first), a house that runs into
    one already placed is shortened at that end so it butts up against it, or left out when the overlap is not at an end"""
    acc = []; trimmed = dropped = 0
    def lb(p):
        rel = find_mesh(root, p.mesh)
        return bounds(mesh_points(root, rel)) if rel else None
    order = [p for p in P if p.grp == "building"] + [p for p in P if p.grp == "building2"]
    for p in order:
        bb = lb(p)
        if not bb: continue
        (x0, y0, _), (x1, y1, _) = bb
        y_ = math.radians(p.yaw); fw = (math.sin(y_), math.cos(y_)); lf = (-math.cos(y_), math.sin(y_))
        def rect_of(p_):
            cs = [(p_.pos[0] + fw[0] * x * p_.s[0] + lf[0] * y * p_.s[1], p_.pos[1] + fw[1] * x * p_.s[0] + lf[1] * y * p_.s[1]) for x in (x0, x1) for y in (y0, y1)]
            return (min(c[0] for c in cs), min(c[1] for c in cs), max(c[0] for c in cs), max(c[1] for c in cs))
        gone = False
        for _ in range(4):
            r = rect_of(p); hit = None
            for a in acc:
                if min(r[2], a[2]) - max(r[0], a[0]) > 0.05 and min(r[3], a[3]) - max(r[1], a[1]) > 0.05: hit = a; break
            if not hit: break
            ax_ = 0 if abs(fw[0]) > 0.5 else 1                       # the row runs along r (0) or f (1)
            sgn = fw[ax_] if abs(fw[ax_]) > 0.5 else 1.0
            lo_, hi_ = r[ax_], r[ax_ + 2]; o0, o1 = max(lo_, hit[ax_]), min(hi_, hit[ax_ + 2])
            if o0 <= lo_ + 0.05: lo_ = o1
            elif o1 >= hi_ - 0.05: hi_ = o0
            else: gone = True; break
            if hi_ - lo_ < 2.5: gone = True; break
            # the new extent along the row: the model's x0..x1 stretched onto it (sx stays positive)
            sx_n = (hi_ - lo_) / (x1 - x0)
            start = lo_ if sgn > 0 else hi_                           # where the model's x0 end goes
            piv_along = start - sgn * x0 * sx_n
            other = p.pos[1 - ax_]
            pos = [0.0, 0.0]; pos[ax_] = piv_along; pos[1 - ax_] = other
            p.pos = (pos[0], pos[1], p.pos[2]); p.s = (sx_n, p.s[1], p.s[2]); trimmed += 1
        if gone:
            p.gone = True; dropped += 1; continue
        acc.append(rect_of(p))
    return trimmed, dropped

# spots you can stand on (r, f): a grid over the courtyard, the strip by the chapel, the stairs and the top landing
VIEW_PTS = [(r, f) for r in (-5.0, -2.0, 1.0, 4.0, 7.0, 10.0, 12.5) for f in (-18.5, -15.5, -12.5, -9.5, -6.5, -4.5)] + \
           [(r, f) for r in (14.0, 17.0, 20.5) for f in (-7.5, -4.5)] + [(0.0, f) for f in (-2.0, 2.0, 6.0, 10.0, 14.0, 18.0, 22.0, 26.0)] + \
           [(r, f) for r in (-4.5, -1.5, 1.5, 4.5, 7.0) for f in (30.0, 33.5, 37.0)]

def house_ends(root, P):
    """every house end you could see that the model leaves open is dealt with: the house is turned round when that puts its
    finished end there instead, otherwise the end gets a cap (the same model mirrored and squeezed to a thin slice, its own end wall
    and roof outline, so it fits exactly and never sticks out above the roof). Returns (turned, capped, the caps as pieces)."""
    H = []
    for p in P:
        if p.grp not in ("building", "building2"): continue
        rel = find_mesh(root, p.mesh)
        if not rel: continue
        a0, a1, full = end_areas(root, rel)
        (x0, y0, _), (x1, y1, _) = bounds(mesh_points(root, rel))
        H.append([p, rel, (a0 > 0.2 * full, a1 > 0.2 * full), (x0, y0, x1, y1)])
    def frame(p):
        y_ = math.radians(p.yaw); return (math.sin(y_), math.cos(y_)), (-math.cos(y_), math.sin(y_))
    def W(p, x, y):
        fw, lf = frame(p); return (p.pos[0] + fw[0] * x * p.s[0] + lf[0] * y * p.s[1], p.pos[1] + fw[1] * x * p.s[0] + lf[1] * y * p.s[1])
    def rect(h):
        p, rel, fin, (x0, y0, x1, y1) = h; cs = [W(p, x, y) for x in (x0, x1) for y in (y0, y1)]
        return (min(c[0] for c in cs), min(c[1] for c in cs), max(c[0] for c in cs), max(c[1] for c in cs))
    rects = [rect(h) for h in H]
    tops = []
    for h in H:
        p_, rel_, fin_, bb_ = h; tops.append(p_.pos[2] + bounds(mesh_points(root, rel_))[1][2] * p_.s[2])
    chapel = (CH_R0, CH_F0, CH_R1, CH_F1)
    def inside(q, skip, top=None):
        if chapel[0] <= q[0] <= chapel[2] and chapel[1] <= q[1] <= chapel[3]: return top is None or CH_WALL >= top - 0.5
        return any(k != skip and r[0] - 0.05 <= q[0] <= r[2] + 0.05 and r[1] - 0.05 <= q[1] <= r[3] + 0.05 and (top is None or k >= len(tops) or tops[k] >= top - 0.5) for k, r in enumerate(rects))
    def side_seen(hi, side):            # side 0: the world side where the model's x min was laid down, 1: its x max
        p, rel, fin, (x0, y0, x1, y1) = H[hi]; fw, lf = frame(p)
        xe = x0 if side == 0 else x1; n = (-fw[0], -fw[1]) if side == 0 else fw
        c = W(p, xe, (y0 + y1) / 2)
        samples = [W(p, xe, y0 + (y1 - y0) * t) for t in (0.1, 0.3, 0.5, 0.7, 0.9)]
        if sum(inside((q[0] + n[0] * 0.4, q[1] + n[1] * 0.4), hi, tops[hi]) for q in samples) >= 4: return False      # another house at least as tall (or the chapel) stands against it
        for (vx, vy) in VIEW_PTS:
            dx, dy = vx - c[0], vy - c[1]; L = math.hypot(dx, dy)
            if L > 60.0 or dx * n[0] + dy * n[1] < 0.3: continue
            blocked = False; k_ = 1.0
            while k_ < L - 0.5:
                q = (c[0] + dx * k_ / L, c[1] + dy * k_ / L)
                if inside(q, hi, tops[hi] - 1.0): blocked = True; break      # (a lower house in the way still lets its top show)
                k_ += 0.5
            if not blocked: return True
        return False
    turned = capped = paired = 0; caps = []
    gaps_ = []                                  # the gaps between houses must stay open
    for g in P:
        if g.grp == "gap" and g.mesh == "SM_EnvPlane":
            gaps_.append((g.pos[0] - g.s[1] * 5.0, g.pos[1], g.pos[0], g.pos[1] + g.s[0] * 5.0))
    def ov(a, b):
        return max(0.0, min(a[2], b[2]) - max(a[0], b[0])) * max(0.0, min(a[3], b[3]) - max(a[1], b[1]))
    for hi, (p, rel, fin, bb) in enumerate(H):
        seen = [side_seen(hi, 0), side_seen(hi, 1)]
        bad_now = [sd for sd in (0, 1) if seen[sd] and not fin[sd]]
        if not bad_now: continue
        bad_turned = [sd for sd in (0, 1) if seen[sd] and not fin[1 - sd]]
        x0, y0, x1, y1 = bb
        if len(bad_turned) < len(bad_now):
            fw, lf = frame(p); sx, sy, _ = p.s
            p.pos = (p.pos[0] + fw[0] * (x0 + x1) * sx + lf[0] * (y0 + y1) * sy, p.pos[1] + fw[1] * (x0 + x1) * sx + lf[1] * (y0 + y1) * sy, p.pos[2])
            p.yaw += 180.0; turned += 1; bad = bad_turned
            # (turned in place: world side 0 now holds the model's x max end)
            ends_world = {0: 1, 1: 0}
        else:
            bad = bad_now; ends_world = {0: 0, 1: 1}
        for sd in bad:
            me = ends_world[sd]          # the model's end that faces this world side now
            xo = x0 if me == 0 else x1; xf = x1 if me == 0 else x0; d_out = 1.0 if me == 1 else -1.0
            sx, sy, sz = p.s; fw, lf = frame(p)
            # first choice: the same house mirrored, open end against open end: one building twice as wide, finished at both ends
            a_M = 2.0 * sx * xo
            M = Piece(p.mesh, p.pos[0] + fw[0] * a_M, p.pos[1] + fw[1] * a_M, p.pos[2], p.yaw, (-sx, sy, sz), grp="pair")
            cs = [W(M, x, y) for x in (x0, x1) for y in (y0, y1)]
            mr = (min(c[0] for c in cs), min(c[1] for c in cs), max(c[0] for c in cs), max(c[1] for c in cs)); area = (mr[2] - mr[0]) * (mr[3] - mr[1])
            shrink = (mr[0] + 0.3, mr[1] + 0.3, mr[2] - 0.3, mr[3] - 0.3)
            fits = not any(ov(shrink, k_) > 0.0 for k_ in KEEP_OUT + gaps_ + [chapel]) and \
                   sum(ov(mr, r_) for k_, r_ in enumerate(rects) if k_ != hi) < 0.02 * area      # (no overlapping)
            if fits:
                caps.append(M); rects.append(mr); paired += 1; continue
            k = 0.12                     # no room: a cap (the same model squeezed to a thin slice)
            a_B = sx * xo + 0.01 * d_out + k * xf; yc = (y0 + y1) / 2; l_B = 0.02 * sy * yc
            q = Piece(p.mesh, p.pos[0] + fw[0] * a_B + lf[0] * l_B, p.pos[1] + fw[1] * a_B + lf[1] * l_B, p.pos[2], p.yaw, (-k, 0.98 * sy, 0.99 * sz), grp="cap")
            caps.append(q); capped += 1
    return turned, capped, paired, caps

HOUSE_MESHES = ("SM_house", "SM_HouseSmall", "SM_HouseTower")
def support_ground(root, P):
    """ground under every house (and 3 m round the street-level ones) at the height it stands on, where no floor is yet;
    then round every raised ground (the top landing's level) a brick skirt down below the street, so no house floats and
    no floor just stops in the air. Kept off the playable ground. -> (new pieces, note)"""
    CELL = 1.0
    floors = []; bucket = {}
    for p in P:
        if p.mesh == "SM_EnvPlane" and p.tilt is None:
            res, err = place(root, p)
            if err: continue
            a, b, c, d = footprint(root, p, res); floors.append((a, b, c, d, p.pos[2]))
    def index(k):
        a, b, c, d, _ = floors[k]
        for i in range(int(math.floor(a / 10.0)), int(math.floor(c / 10.0)) + 1):
            for j in range(int(math.floor(b / 10.0)), int(math.floor(d / 10.0)) + 1):
                bucket.setdefault((i, j), []).append(k)
    for k in range(len(floors)): index(k)
    def covered(r, f, h):
        for k in bucket.get((int(math.floor(r / 10.0)), int(math.floor(f / 10.0))), ()):
            a, b, c, d, hh = floors[k]
            if a - 1e-3 <= r <= c + 1e-3 and b - 1e-3 <= f <= d + 1e-3 and abs(h - hh) < 0.5: return True
        return False
    def playable(r, f): return any(k[0] - 0.3 < r < k[2] + 0.3 and k[1] - 0.3 < f < k[3] + 0.3 for k in KEEP_OUT)
    need = {}
    for p in P:
        if p.mesh not in HOUSE_MESHES: continue
        res, err = place(root, p)
        if err: continue
        a, b, c, d = footprint(root, p, res); h = round(p.pos[2], 2); m = 3.0 if h < 0.5 else 0.0
        for i in range(int(math.floor(a - m)), int(math.ceil(c + m))):
            for j in range(int(math.floor(b - m)), int(math.ceil(d + m))):
                r, f = i + 0.5, j + 0.5
                if not playable(r, f) and not covered(r, f, h): need.setdefault(h, set()).add((i, j))
    out = []; area = 0
    def rects(cells):
        """cells -> rectangles (i0, j0, i1, j1), rows first, then equal rows stacked"""
        rows = {}
        for (i, j) in sorted(cells, key=lambda c: (c[1], c[0])):
            rr = rows.setdefault(j, [])
            if rr and rr[-1][1] == i: rr[-1][1] = i + 1
            else: rr.append([i, i + 1])
        open_ = {}; res = []
        for j in sorted(rows):
            nxt = {}
            for (i0, i1) in rows[j]:
                if (i0, i1) in open_ and open_[(i0, i1)][3] == j: o = open_.pop((i0, i1)); o[3] = j + 1; nxt[(i0, i1)] = o
                else: nxt[(i0, i1)] = [i0, j, i1, j + 1]
            res += list(open_.values()); open_ = nxt
        return res + list(open_.values())
    for h, cells in need.items():
        area += len(cells)
        for (i0, j0, i1, j1) in rects(cells):
            r0, f0, r1, f1 = i0 * CELL, j0 * CELL, i1 * CELL, j1 * CELL
            nr = max(1, int(math.ceil((r1 - r0) / 5.0 - 1e-6))); nf = max(1, int(math.ceil((f1 - f0) / 5.0 - 1e-6)))
            tr, tf = (r1 - r0) / nr, (f1 - f0) / nf
            for i in range(nr):
                for j in range(nf):
                    out.append(Piece("SM_EnvPlane", r0 + (i + 1) * tr, f0 + j * tf, h - 0.06, 0.0, (tf / 5.0, tr / 5.0, 1), mat="court", grp="ground"))
                    floors.append((r0 + i * tr, f0 + j * tf, r0 + (i + 1) * tr, f0 + (j + 1) * tf, h)); index(len(floors) - 1)
    # the skirt round each raised level
    skirt = 0.0
    def wall_(r0, f0, r1, f1, h0, height):
        L = math.hypot(r1 - r0, f1 - f0); yaw = math.degrees(math.atan2(r1 - r0, f1 - f0))
        nl = max(1, int(math.ceil(L / 5.0 - 1e-6))); nh = max(1, int(math.ceil(height / 5.0 - 1e-6)))
        for i in range(nl):
            for j in range(nh):
                out.append(Piece("SM_EnvPlane", r0 + (r1 - r0) * i / nl, f0 + (f1 - f0) * i / nl, h0 + height * j / nh, yaw, (L / nl / 5.0, height / nh / 5.0, 1), tilt="wall", mat="walldark", grp="skirt"))
    for h in sorted({round(x[4], 1) for x in floors if x[4] > 0.5}):
        fl = [x for x in floors if abs(x[4] - h) < 0.5]
        i_lo = int(math.floor(min(x[0] for x in fl))) - 1; i_hi = int(math.ceil(max(x[2] for x in fl))) + 1
        j_lo = int(math.floor(min(x[1] for x in fl))) - 1; j_hi = int(math.ceil(max(x[3] for x in fl))) + 1
        up = {(i, j) for i in range(i_lo, i_hi) for j in range(j_lo, j_hi) if covered(i + 0.5, j + 0.5, h)}
        segs = {"s": [], "n": [], "e": [], "w": []}
        for (i, j) in up:
            for (di, dj, side) in ((0, -1, "s"), (0, 1, "n"), (1, 0, "e"), (-1, 0, "w")):
                if (i + di, j + dj) in up or playable(i + di + 0.5, j + dj + 0.5): continue
                segs[side].append((i, j))
        lo = -1.0
        for side, cs in segs.items():
            if side in ("s", "n"):          # runs along r
                by = {}
                for (i, j) in cs: by.setdefault(j, []).append(i)
                for j, is_ in by.items():
                    is_.sort(); a_ = is_[0]; prev = a_
                    for i in is_[1:] + [None]:
                        if i is not None and i == prev + 1: prev = i; continue
                        f_ = j if side == "s" else j + 1
                        if side == "s": wall_(a_, f_, prev + 1, f_, lo, h - lo)
                        else: wall_(prev + 1, f_, a_, f_, lo, h - lo)
                        skirt += prev + 1 - a_
                        if i is not None: a_ = prev = i
            else:                           # runs along f
                by = {}
                for (i, j) in cs: by.setdefault(i, []).append(j)
                for i, js in by.items():
                    js.sort(); a_ = js[0]; prev = a_
                    for j in js[1:] + [None]:
                        if j is not None and j == prev + 1: prev = j; continue
                        r_ = i + 1 if side == "e" else i
                        if side == "e": wall_(r_, a_, r_, prev + 1, lo, h - lo)
                        else: wall_(r_, prev + 1, r_, a_, lo, h - lo)
                        skirt += prev + 1 - a_
                        if j is not None: a_ = prev = j
    return out, ("ground added where a house had none under or round it: %d m2; a brick skirt %d m long round the raised ground, "
                 "down below the street, so nothing floats" % (area, skirt))

def write_map(root, out_path):
    P = layout()
    lines = ['#usda 1.0', '(', '    defaultPrim = "%s"' % MAP_NAME, '    metersPerUnit = 0.01', '    upAxis = "Z"', ')', '',
             'def Xform "%s"' % MAP_NAME, '{']
    problems, count, notes = [], {}, []
    n_ok = 0; turned = 0; dropped = 0
    chap_mat, cmsg = chapel_wall_material(root); notes.append(cmsg)
    if chap_mat:                                         # the chapel's walls cut into panels the size of the inside's (its texture is drawn the same size)
        tw, th = _CHAP_TILE; P2 = []
        for p in P:
            if p.mat == "chapel" and p.tilt == "wall" and p.mode == "pivot" and p.mesh == "SM_EnvPlane":      # (the window planes keep their size: one window each)
                L, Hh = p.s[0] * 5.0, p.s[1] * 5.0; nl = max(1, int(round(L / tw))); nh = max(1, int(round(Hh / th)))
                y_ = math.radians(p.yaw); fw = (math.sin(y_), math.cos(y_))
                for i in range(nl):
                    for j in range(nh):
                        q = Piece(p.mesh, p.pos[0] + fw[0] * L * i / nl, p.pos[1] + fw[1] * L * i / nl, p.pos[2] + Hh * j / nh, p.yaw, (L / nl / 5.0, Hh / nh / 5.0, 1), tilt="wall", mat="chapel", grp=p.grp)
                        P2.append(q)
            else:
                P2.append(p)
        P = P2
    gp_, gmsg_ = gable_pieces(root); notes.append(gmsg_)
    if gp_: P = [p for p in P if p.grp != "gablestep"] + gp_
    fr_ = next((p for p in P if p.fountain), None)
    fcopy, fmsg = fountain_copy(root, fr_.pos) if fr_ else ([], "")
    if fmsg: notes.append(fmsg)
    groups = {}
    # houses on the playable ground are left out first (so they neither cover nor need anything)
    keep = []
    for p in P:
        if p.grp in ("building", "building2"):
            res, err = place(root, p)
            if not err:
                a, b, c, d = footprint(root, p, res)
                if any(a < k[2] - 0.3 and c > k[0] + 0.3 and b < k[3] - 0.3 and d > k[1] + 0.3 for k in KEEP_OUT):      # (standing up against it is fine)
                    dropped += 1; continue
        keep.append(p)
    P = keep
    # size budget: estimate the triangles; while over, the plain house (three times the small one's) becomes the small one,
    # out-of-the-way rows first, the rows facing the courtyard last (each end check below then runs on the final models)
    def tri_of(m):
        rel_ = find_mesh(root, m)
        if not rel_: return 0
        mesh_points(root, rel_); return len(_pts.get(rel_ + "#tri", []))
    def estimate(Ps):
        return sum(tri_of(q.mesh) for q in Ps if not (q.fountain and fcopy))
    est = estimate(P); swapped = 0
    for pass_grp in ("building2", "building"):
        for q in P:
            if est * 1.12 <= BUDGET: break                # (12% kept for the twins and caps)
            if q.grp == pass_grp and q.mesh == "SM_house":
                dt_ = tri_of("SM_HouseSmall") - tri_of("SM_house")
                minX_o = B["SM_house"][0][0] * q.s[0]; sx_n = q.s[0] * WIDTH["SM_house"] / WIDTH["SM_HouseSmall"]
                y_ = math.radians(q.yaw); fw_ = (math.sin(y_), math.cos(y_)); lf_ = (-math.cos(y_), math.sin(y_))
                # keep the same width along the row and the same front line
                shift_x = minX_o - B["SM_HouseSmall"][0][0] * sx_n; shift_y = B["SM_house"][1][1] - B["SM_HouseSmall"][1][1]
                q.pos = (q.pos[0] + fw_[0] * shift_x + lf_[0] * shift_y, q.pos[1] + fw_[1] * shift_x + lf_[1] * shift_y, q.pos[2])
                q.mesh = "SM_HouseSmall"; q.s = (sx_n, q.s[1], q.s[2]); est += dt_; swapped += 1
    trimmed, dropped2 = resolve_overlaps(root, P); P = [p for p in P if not getattr(p, "gone", False)]
    notes.append("%d houses shortened and %d left out so no two houses overlap" % (trimmed, dropped2))
    turned, capped, paired, caps = house_ends(root, P); P = P + caps
    extra_, gmsg = support_ground(root, P); P = P + extra_; notes.append(gmsg)
    for i, p in enumerate(P):
        if p.fountain and fcopy: continue
        res, err = place(root, p)
        if err:
            problems.append(err); continue
        rel, T, R, S = res
        mats = {}
        if p.mat == "chapel" and chap_mat:
            mats = {sec: chap_mat for sec in _pts.get(rel + "#sec", ["Section_0"])}
        elif p.mat == "chapelceil" and (_CHAP_CEIL[0] or chap_mat):
            mats = {sec: _CHAP_CEIL[0] or chap_mat for sec in _pts.get(rel + "#sec", ["Section_0"])}
        elif p.mat:
            mrel = MAT[p.mat]
            if not os.path.exists(os.path.join(root, mrel)): problems.append("material %s missing: %s keeps its own" % (mrel, p.mesh))
            else: mats = {sec: "../../" + mrel for sec in _pts.get(rel + "#sec", ["Section_0"])}
        count[p.mesh] = count.get(p.mesh, 0) + 1; n_ok += 1; nt_ = len(_pts.get(rel + "#tri", [])); _TRI[0] += nt_; _TRIM[p.mesh] = _TRIM.get(p.mesh, 0) + nt_
        ref = "../../" + rel.replace(os.sep, "/")
        if p.scope:
            groups.setdefault(p.scope, []).append((p.prim, ref, T, R, S, mats, _pts.get(rel + "#sec", ["Section_0"]))); continue
        scope = "CW_%s_%d" % (p.mesh, i)
        lines += ['    def Scope "%s"' % scope, '    {']
        emit_mesh(lines, scope, "StaticMeshComponent0", ref, T, R, S, mats, _pts.get(rel + "#sec", ["Section_0"]))
        lines += ['    }', '']
    for k, (ref, T, R, S, ov) in enumerate(fcopy):
        scope = "CW_Fountain_%d" % k; secs = sorted(ov.keys()) or ["Section_0"]
        lines += ['    def Scope "%s"' % scope, '    {']
        emit_mesh(lines, scope, "StaticMeshComponent0", ref, T, R, S, ov, secs)
        lines += ['    }', '']
        nm = os.path.splitext(os.path.basename(ref))[0]; count[nm] = count.get(nm, 0) + 1; n_ok += 1
    for scope, items in groups.items():                  # pieces that belong together (the chapel's double door)
        lines += ['    def Scope "%s"' % scope, '    {']
        for (prim, ref, T, R, S, mats, secs) in items:
            emit_mesh(lines, scope, prim, ref, T, R, S, mats, secs)
        lines += ['    }', '']
    notes.append("%d plain houses swapped for the small model to stay inside the size budget (%d triangles)" % (swapped, BUDGET))
    notes.append("about %d triangles in all (keep it under about 85000, where the last one that loaded fine was); most: %s" % (_TRI[0], ", ".join("%s %d" % kv for kv in sorted(_TRIM.items(), key=lambda kv: -kv[1])[:6])))
    notes.append("open ends you could see: %d houses turned round, %d given a mirrored twin (one double house), %d capped where a twin had no room; %d houses left out (they stood on the playable ground)" % (turned, paired, capped, dropped))
    for m in ("SM_house", "SM_HouseSmall", "SM_HouseTower"):
        rel = find_mesh(root, m)
        if rel:
            a0, a1, full = end_areas(root, rel)
            notes.append("%s: walls at its ends %.0f%% / %.0f%% (an end under 20%% counts as open)" % (m, 100 * a0 / max(full, 1e-6), 100 * a1 / max(full, 1e-6)))
    # spawn
    sx, sy, sz = SPAWN
    lines += ['    def Scope "PlayerStart"', '    {', '        def Xform "CollisionCapsule"', '        {',
              '            float3 xformOp:translate = (%s, %s, %s)' % (fmt(sx * 100), fmt(sy * 100), fmt(sz * 100 + 90)),
              '        }', '    }', '']
    # the way back into the chapel: a door-type level loader (its Box sits 195 cm up, like the game's doors)
    nm, (lr, lf, lh), (ar, af, ah) = LOADER
    lines += ['    def Scope "%s"' % nm, '    {', '        def Xform "DefaultSceneRoot"', '        {',
              '            uniform token[] xformOpOrder = ["xformOp:translate", "xformOp:orient", "xformOp:scale"]',
              '            float3 xformOp:translate = (%s, %s, %s)' % (fmt(lr * 100), fmt(lf * 100), fmt(lh * 100)),
              '            quatf xformOp:orient = (1, 0, 0, 0)',
              '            float3 xformOp:scale = (1, 1, 1)',
              '',
              '            def Xform "Box"', '            {',
              '                float3 xformOp:translate = (0, 0, 195)',
              '                quatf xformOp:orient = (1, 0, 0, 0)',
              '            }',
              '',
              '            def Xform "EntranceVector"', '            {',
              '                float3 xformOp:translate = (%s, %s, %s)' % (fmt((ar - lr) * 100), fmt((af - lf) * 100), fmt((ah - lh) * 100)),
              '                quatf xformOp:orient = (1, 0, 0, 0)',
              '            }',
              '        }', '    }', '']
    for k, (fr_r, fr_f, fr_h) in enumerate(FIRES):
        lines += ['    def Scope "P_FireFlameMed_CW_%d"' % k, '    {', '        def Xform "ParticleSystemComponent0"', '        {',
                  '            uniform token[] xformOpOrder = ["xformOp:translate"]',
                  '            float3 xformOp:translate = (%s, %s, %s)' % (fmt(fr_r * 100), fmt(fr_f * 100), fmt(fr_h * 100)),
                  '        }', '    }', '']
    notes.append("%d fires (broken wood burning) put in" % len(FIRES))
    lines += ['}', '']
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    with open(out_path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))
    return n_ok, len(P), problems + notes, count

def main():
    if len(sys.argv) < 2:
        print(__doc__); sys.exit(1)
    root = os.path.expanduser(sys.argv[1])
    if not os.path.isdir(os.path.join(root, "Env")):
        print("not an assets folder (no Env/ inside): %s" % root); sys.exit(1)
    out = os.path.join(root, MAP_REL)
    n_ok, n_all, problems, count = write_map(root, out)
    print("wrote %s: %d of %d pieces" % (out, n_ok, n_all))
    for k in sorted(count): print("  %-22s x%d" % (k, count[k]))
    if problems:
        print("\nnotes:")
        for p in sorted(set(problems)): print("  " + p)
    # the floor lamps: lines of "map x y z" (metres, the map's own axes), read by the Vita from ux0:data/bbpsx/floorlamps_<map>.txt
    fl_out = os.path.join(os.path.dirname(os.path.abspath(root.rstrip("/"))), "floorlamps_cw_courtyard.txt")
    with open(fl_out, "w") as f:
        for (x_, y_, z_) in FLOOR_LAMPS: f.write("cw_courtyard %.2f %.2f %.2f\n" % (x_, y_, z_))
    print("wrote %s: %d floor lamps (copy it to ux0:data/bbpsx/)" % (fl_out, len(FLOOR_LAMPS)))
    print("\nnext: python3 %s/tools/convert_level.py --assets %s --map %s --out ~/bbpsx-vita/level_cw_courtyard.bin" % (root, root, MAP_REL))

if __name__ == "__main__":
    main()
