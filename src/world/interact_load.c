// world/interact_load.c: spawns, pickups, elevators; loads interact_<map>.bin
#define MAX_SPAWNS 96
static Spawn spawns[MAX_SPAWNS]; static int nSpawns;
static Pickup picks[MAX_PICKS]; static int nPicks;
typedef struct { float x, y, z, yaw; } BoulderSp;                   // BoulderSpawner*: where a rolling boulder starts and which way it rolls
typedef struct { int on; float x, y, z, vz, dx, dy, ang, run, snd; } Boulder;
#define MAX_BSP 4
#define MAX_BOUL 6
#define BOULDER_SPEED  12.5f   /* m/s: BP_RollingBoulder RollingSpeed 1250 */
#define BOULDER_R      1.25f   /* visual radius: SM_Sphere (r = 0.5 m) at the BP's 2.5x scale */
#define BOULDER_HITR   2.0f    /* the BP's overlap sphere is 2.5 m; a little tighter feels fairer */
#define BOULDER_PERIOD 6.5f    /* seconds between boulders (alternating sides) */
#define BOULDER_RANGE  150.0f  /* a boulder disappears after rolling this far */
typedef struct { uint32_t inst, cs, cc; float base[16]; } ElvPart;
typedef struct { float cx, cy, hx, hy, zb, zt, sx, sy, cur; int dir, np; ElvPart p[4]; } Elevator;      // a lift car: its floor height rides between zb and zt
#define MAX_ELV 2
#define ELV_SPEED 2.5f         /* m/s */
static Elevator elvs[MAX_ELV]; static int nElv;
static BoulderSp bsp[MAX_BSP]; static int nBsp;
typedef struct { float x, y, z, size; int kind; } FEmit;      // a placed fire (map)
#define FE_MAX 64
static FEmit g_fe[FE_MAX]; static int nFe;
static Boulder boul[MAX_BOUL]; static float boul_t = 3.0f; static int boul_next;
typedef struct { char name[32]; uint32_t type; float box[3], ent[3], yaw, org[3]; } Loader;     // BP_LevelLoader: trigger centre, arrival point, facing; type 1 = door, 2 = ladder
#define MAX_LDRS 24
static Loader ldrs[MAX_LDRS]; static int nLdrs;
static int load_interact(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(sz);
    if (!d || fread(d, 1, sz, f) != (size_t)sz) { fclose(f); free(d); return 0; }
    fclose(f);
    if (sz < 12 || memcmp(d, "BBI1", 4) != 0) { free(d); return 0; }
    size_t q = 4; uint32_t n; memcpy(&n, d + q, 4); q += 4;
    for (uint32_t i = 0; i < n; i++) {
        float h[5]; uint32_t dbl, nl;
        memcpy(h, d + q, 20); q += 20; memcpy(&dbl, d + q, 4); memcpy(&nl, d + q + 4, 4); q += 8;
        Door tmp; memset(&tmp, 0, sizeof tmp);
        tmp.cx = h[0]; tmp.cy = h[1]; tmp.zc = h[2]; tmp.fx = h[3]; tmp.fy = h[4]; tmp.dbl = (int)dbl;
        tmp.st = 255; tmp.fidx = (int)i; tmp.afx = tmp.fx; tmp.afy = tmp.fy;
        for (uint32_t k = 0; k < nl; k++) {
            DoorLeaf lf; memset(&lf, 0, sizeof lf); float v[4];
            memcpy(&lf.inst, d + q, 4); memcpy(v, d + q + 4, 16); memcpy(&lf.cs, d + q + 20, 4); memcpy(&lf.cc, d + q + 24, 4); q += 28;
            lf.hx = v[0]; lf.hy = v[1]; lf.ux = v[2]; lf.uy = v[3];
            if (lf.inst >= nInst) continue;
            memcpy(lf.base, insts[lf.inst].m, sizeof lf.base);
            if (tmp.nl < 4) tmp.lf[tmp.nl++] = lf;
        }
        if (nDoors < MAX_DOORS && tmp.nl > 0) doors_[nDoors++] = tmp;
    }
    memcpy(&n, d + q, 4); q += 4;
    for (uint32_t i = 0; i < n; i++) {
        Ladder L; memcpy(&L, d + q, sizeof L); q += sizeof L;
        if (nLads < MAX_LADS) lads[nLads++] = L;
    }
    if (q + 8 <= (size_t)sz && memcmp(d + q, "ITM1", 4) == 0) {                     // item pickups
        memcpy(&n, d + q + 4, 4); q += 8;
        for (uint32_t i = 0; i < n && q + 20 <= (size_t)sz; i++, q += 20) {
            Pickup pk; memset(&pk, 0, sizeof pk); uint32_t k, c;
            memcpy(&pk.x, d + q, 4); memcpy(&pk.y, d + q + 4, 4); memcpy(&pk.z, d + q + 8, 4); memcpy(&k, d + q + 12, 4); memcpy(&c, d + q + 16, 4);
            pk.kind = (int)k; pk.count = (int)c;
            if (nPicks < MAX_PICKS) picks[nPicks++] = pk;
        }
    }
    if (q + 8 <= (size_t)sz && memcmp(d + q, "SPN1", 4) == 0) {                     // creature placements
        memcpy(&n, d + q + 4, 4); q += 8;
        for (uint32_t i = 0; i < n && q + 20 <= (size_t)sz; i++, q += 20) {
            Spawn sp; uint32_t t; memcpy(&sp.x, d + q, 4); memcpy(&sp.y, d + q + 4, 4); memcpy(&sp.z, d + q + 8, 4); memcpy(&sp.yaw, d + q + 12, 4); memcpy(&t, d + q + 16, 4);
            sp.type = (int)t; if (nSpawns < MAX_SPAWNS) spawns[nSpawns++] = sp;
        }
    }
    if (q + 8 <= (size_t)sz && memcmp(d + q, "LDR1", 4) == 0) {                     // level loaders (links to other maps)
        memcpy(&n, d + q + 4, 4); q += 8;
        for (uint32_t i = 0; i < n && q + sizeof(Loader) <= (size_t)sz; i++, q += sizeof(Loader)) {
            if (nLdrs < MAX_LDRS) { memcpy(&ldrs[nLdrs], d + q, sizeof(Loader)); ldrs[nLdrs].name[31] = 0; nLdrs++; }
        }
    }
    if (q + 8 <= (size_t)sz && memcmp(d + q, "BLD1", 4) == 0) {                     // rolling boulder spawners
        memcpy(&n, d + q + 4, 4); q += 8;
        for (uint32_t i = 0; i < n && q + 16 <= (size_t)sz; i++, q += 16) {
            BoulderSp b; memcpy(&b, d + q, 16); if (nBsp < MAX_BSP) bsp[nBsp++] = b;
        }
    }
    if (q + 8 <= (size_t)sz && memcmp(d + q, "ELV1", 4) == 0) {                     // elevators
        memcpy(&n, d + q + 4, 4); q += 8;
        for (uint32_t i = 0; i < n && q + 36 <= (size_t)sz; i++) {
            Elevator E; memset(&E, 0, sizeof E); uint32_t np;
            memcpy(&E.cx, d + q, 4); memcpy(&E.cy, d + q + 4, 4); memcpy(&E.hx, d + q + 8, 4); memcpy(&E.hy, d + q + 12, 4);
            memcpy(&E.zb, d + q + 16, 4); memcpy(&E.zt, d + q + 20, 4); memcpy(&E.sx, d + q + 24, 4); memcpy(&E.sy, d + q + 28, 4); memcpy(&np, d + q + 32, 4); q += 36;
            E.cur = E.zb;
            for (uint32_t k = 0; k < np && q + 12 <= (size_t)sz; k++, q += 12) {
                ElvPart P; memset(&P, 0, sizeof P); memcpy(&P.inst, d + q, 4); memcpy(&P.cs, d + q + 4, 4); memcpy(&P.cc, d + q + 8, 4);
                if (P.inst < nInst && E.np < 4) { memcpy(P.base, insts[P.inst].m, sizeof P.base); E.p[E.np++] = P; }
            }
            if (E.np > 0) { float z_ = insts[E.p[0].inst].m[14]; if (z_ >= E.zb - 0.1f && z_ <= E.zt + 0.1f) E.cur = z_; }      // lift_down: the car starts where the map put it (the top, for a lift that rides down)
            if (nElv < MAX_ELV && E.np > 0) elvs[nElv++] = E;
        }
    }
    if (q + 8 <= (size_t)sz && memcmp(d + q, "DST1", 4) == 0) {                     // what each door is (the game Blueprint's LockedState / KeyToOpen / facing)
        memcpy(&n, d + q + 4, 4); q += 8;
        for (uint32_t i = 0; i < n && q + 64 <= (size_t)sz; i++, q += 64) {
            Door *D = NULL; for (int k = 0; k < nDoors; k++) if (doors_[k].fidx == (int)i) { D = &doors_[k]; break; }
            if (!D) continue;
            D->st = d[q]; D->which = d[q + 1]; D->autoexit = d[q + 2]; memcpy(&D->afx, d + q + 4, 4); memcpy(&D->afy, d + q + 8, 4);
            memcpy(D->key, d + q + 12, 24); D->key[23] = 0; memcpy(D->keyname, d + q + 36, 28); D->keyname[27] = 0;
        }
    }
    if (q + 8 <= (size_t)sz && memcmp(d + q, "ITM2", 4) == 0) {                     // what each pickup really gives (same order as ITM1)
        memcpy(&n, d + q + 4, 4); q += 8;
        for (uint32_t i = 0; i < n && q + 136 <= (size_t)sz; i++, q += 136) {
            if (i >= (uint32_t)nPicks) continue;
            Pickup *pk = &picks[i]; pk->ni = d[q + 12] > 2 ? 2 : d[q + 12]; pk->norefresh = d[q + 13];
            for (int k = 0; k < pk->ni; k++) {
                const uint8_t *e = d + q + 16 + k * 60; int32_t c; memcpy(&c, e, 4);
                pk->it[k].count = c; pk->it[k].cat = e[4] & 7; memcpy(pk->it[k].key, e + 8, 24); pk->it[k].key[23] = 0; memcpy(pk->it[k].label, e + 32, 28); pk->it[k].label[27] = 0;
            }
        }
    }
    if (q + 8 <= (size_t)sz && memcmp(d + q, "FIR1", 4) == 0) {                     // placed fires (bonfires, pyres): x y z scale kind
        memcpy(&n, d + q + 4, 4); q += 8;
        for (uint32_t i = 0; i < n && q + 20 <= (size_t)sz; i++, q += 20) {
            float v[4]; uint32_t kd; memcpy(v, d + q, 16); memcpy(&kd, d + q + 16, 4);
            if (nFe < FE_MAX) { g_fe[nFe].x = v[0]; g_fe[nFe].y = v[1]; g_fe[nFe].z = v[2]; g_fe[nFe].size = v[3]; g_fe[nFe].kind = (int)kd; nFe++; }
        }
    }
    if (q + 8 <= (size_t)sz && memcmp(d + q, "WCH1", 4) == 0) {                     // wheelchair meshes (wch_follow): instance numbers
        memcpy(&n, d + q + 4, 4); q += 8;
        for (uint32_t i = 0; i < n && q + 4 <= (size_t)sz; i++, q += 4) { uint32_t v; memcpy(&v, d + q, 4); if (g_nwch < 32) g_wch[g_nwch++] = (int)v; }
    }
    if (q + 8 <= (size_t)sz && memcmp(d + q, "LSL1", 4) == 0) {                     // lever_slide: per ladder drop distance + the segment instances that slide
        memcpy(&n, d + q + 4, 4); q += 8;
        for (uint32_t i = 0; i < n && q + 8 <= (size_t)sz; i++) {
            float dz; uint32_t nm; memcpy(&dz, d + q, 4); memcpy(&nm, d + q + 4, 4); q += 8;
            int ok = (int)i < MAX_LADS && (int)i < nLads && nm > 0 && nm < 64 && dz > 1.0f;
            int *mv = ok ? malloc(nm * sizeof(int)) : NULL; float *bz = ok ? malloc(nm * sizeof(float)) : NULL; int k2 = 0;
            for (uint32_t k = 0; k < nm && q + 4 <= (size_t)sz; k++, q += 4) { uint32_t v; memcpy(&v, d + q, 4); if (ok && v < nInst) { mv[k2] = (int)v; bz[k2++] = insts[v].m[14]; } }
            if (ok && k2 > 0) { free(lad_mv[i]); free(lad_bz[i]); lad_mv[i] = mv; lad_bz[i] = bz; lad_nmv[i] = k2; lad_dz[i] = dz; lad_z0o[i] = lads[i].z0; lad_z1o[i] = lads[i].z1; lad_up[i] = 1.0f; } else { free(mv); free(bz); }
        }
    }
    if (q + 8 <= (size_t)sz && memcmp(d + q, "PTC1", 4) == 0) {                     // ptc_lift: portcullises (centre, height, instances + collision)
        memcpy(&n, d + q + 4, 4); q += 8;
        for (uint32_t i = 0; i < n && q + 16 <= (size_t)sz; i++) {
            Ptc P; memset(&P, 0, sizeof P); uint32_t np; memcpy(&P.cx, d + q, 4); memcpy(&P.cy, d + q + 4, 4); memcpy(&P.h, d + q + 8, 4); memcpy(&P.zmin, d + q + 12, 4); memcpy(&P.ux, d + q + 16, 4); memcpy(&P.uy, d + q + 20, 4); memcpy(&P.nx, d + q + 24, 4); memcpy(&P.ny, d + q + 28, 4); memcpy(&P.thick, d + q + 32, 4); memcpy(&np, d + q + 36, 4); q += 40;
            for (uint32_t k = 0; k < np && q + 12 <= (size_t)sz; k++, q += 12) if (P.np < 4) { memcpy(&P.inst[P.np], d + q, 4); memcpy(&P.cs[P.np], d + q + 4, 4); memcpy(&P.cc[P.np], d + q + 8, 4); if (P.inst[P.np] < nInst) { memcpy(P.m0[P.np], insts[P.inst[P.np]].m, sizeof P.m0[0]); P.np++; } }
            P.thmax = 1.5707963f; if (P.thick < 0.0f) { P.thmax = -P.thick; P.fix = 1; }      // ptc_beam: swing by thmax toward (nx, ny), no flipping
            if (P.np > 0 && P.h > 0.0f) { uint32_t nt = 0; for (int k = 0; k < P.np; k++) nt += P.cc[k]; P.t0 = malloc((nt ? nt : 1) * 9 * sizeof(float)); uint32_t o = 0;
                for (int k = 0; k < P.np; k++) for (uint32_t t = P.cs[k]; t < P.cs[k] + P.cc[k]; t++, o++) { if (t < (uint32_t)world.ntris) memcpy(P.t0 + o * 9, world.tris[t].v, 9 * sizeof(float)); else memset(P.t0 + o * 9, 0, 9 * sizeof(float)); } }
            else P.h = 0.0f;
            P.lev = -1; P.sgn = 1.0f; if (P.np > 0 && nPtc < MAX_PTC) ptcs[nPtc++] = P; else free(P.t0);
        }
    }
    if (q + 8 <= (size_t)sz && memcmp(d + q, "LMP1", 4) == 0) {                     // save-point lanterns (+ their sprite textures)
        memcpy(&n, d + q + 4, 4); q += 8;
        for (uint32_t i = 0; i < n && q + 12 <= (size_t)sz; i++, q += 12) {
            Lamp L; memcpy(&L, d + q, 12); float gz;
            if (cw_floor(&world, L.x, L.y, L.z + 1.0f, &gz) && fabsf(gz - L.z) < 2.0f) L.z = gz;
            if (nLamps < MAX_LAMPS) lamps_[nLamps++] = L;
        }
        uint32_t nt = 0; if (q + 4 <= (size_t)sz) { memcpy(&nt, d + q, 4); q += 4; }
        if (nLamps) {      // lamp_cache: the lantern sprites; a level whose own sprite is a blank white panel (huntersdream) borrows the saved set, or a built-in lantern
            struct { uint16_t w, h; const uint8_t *p; } T3[3]; memset(T3, 0, sizeof T3);
            for (int k = 0; k < (int)nt && k < 3 && q + 4 <= (size_t)sz; k++) {
                uint16_t w, h; memcpy(&w, d + q, 2); memcpy(&h, d + q + 2, 2); q += 4;
                if (q + (size_t)w * h * 4 > (size_t)sz) break;
                T3[k].w = w; T3[k].h = h; T3[k].p = d + q; q += (size_t)w * h * 4;
            }
            int bad0 = 0;
            for (int k = 0; k < 3; k++) if (T3[k].p && lamp_blank(T3[k].w, T3[k].h, T3[k].p)) { if (k == 0) bad0 = 1; T3[k].p = NULL; }
            if (!T3[0].p) bad0 = 1;
            uint8_t *cb = NULL; static uint8_t fall_[16 * 32 * 4]; int saved_ok = 0;
            if (bad0) {
                FILE *cf = fopen("ux0:data/bbpsx/lamp_tex.bin", "rb");
                if (cf) { fseek(cf, 0, SEEK_END); long cs = ftell(cf); fseek(cf, 0, SEEK_SET); if (cs > 12 && (cb = malloc((size_t)cs))) { if (fread(cb, 1, (size_t)cs, cf) == (size_t)cs) { size_t o = 0; for (int k = 0; k < 3 && o + 4 <= (size_t)cs; k++) { uint16_t w, h; memcpy(&w, cb + o, 2); memcpy(&h, cb + o + 2, 2); o += 4; if (!w || o + (size_t)w * h * 4 > (size_t)cs) { T3[k].p = NULL; continue; } T3[k].w = w; T3[k].h = h; T3[k].p = cb + o; o += (size_t)w * h * 4; } } else { free(cb); cb = NULL; } } fclose(cf); }
                if (!cb || !T3[0].p) { lamp_fallback_tex(fall_); T3[0].w = 16; T3[0].h = 32; T3[0].p = fall_; T3[1].p = NULL; T3[2].p = NULL; }      // no saved set: a built-in lantern, a plain dark post, the halo does the glowing
                maplog("lantern sprite was blank / missing here: %s", cb ? "using the saved set" : "using the built-in lantern", "");
            } else {
                FILE *cf = fopen("ux0:data/bbpsx/lamp_tex.bin", "rb");
                if (cf) fclose(cf); else { cf = fopen("ux0:data/bbpsx/lamp_tex.bin", "wb"); if (cf) { for (int k = 0; k < 3; k++) { uint16_t w = T3[k].p ? T3[k].w : 0, h = T3[k].p ? T3[k].h : 0; fwrite(&w, 2, 1, cf); fwrite(&h, 2, 1, cf); if (w) fwrite(T3[k].p, 4, (size_t)w * h, cf); } fclose(cf); saved_ok = 1; } }
                if (saved_ok) maplog("lantern sprites saved to lamp_tex.bin%s%s", "", "");
            }
            GLuint *dst[3] = { &lampTex, &gleamTex, &beamTex };
            for (int k = 0; k < 3; k++) if (T3[k].p && T3[k].w) { glGenTextures(1, dst[k]); tex_upload(*dst[k], T3[k].w, T3[k].h, T3[k].p); }
            free(cb);
        }
    }
    if (q + 8 <= (size_t)sz && memcmp(d + q, "ICR1", 4) == 0) {                     // obj_editor: each instance's collision triangles (first, count)
        memcpy(&n, d + q + 4, 4); q += 8;
        if (n && q + (size_t)n * 8 <= (size_t)sz) { free(g_icr); g_icr = malloc((size_t)n * 8); if (g_icr) { memcpy(g_icr, d + q, (size_t)n * 8); g_nicr = n; } }
        q += (size_t)n * 8;
    }
    free(d);
    return 1;
}

