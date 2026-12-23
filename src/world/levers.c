// world/levers.c: levers, gates, volumes, poison areas
// Device switches (BP_Switch placed in a map): each opens the nearest "locked by device" door, if it is within 12 m. Positions are from the map data.
static const struct { const char *map; float x, y, z; } DEVSW_OLD[] = { { "streets1", 8.6f, -20.09f, -21.16f }, { "gilbert", -13.85f, 51.15f, 6.5f } };      // used when a map has no levers_<map>.txt
typedef struct { float x, y, z, yaw; } Lever; static Lever g_lev[16]; static int g_nlev;      // lever_mesh: levers_<map>.txt (x y z yaw|name) = every BP_Switch placed in the map; also the device switches
static void lad_pose(int i) {      // lever_slide: put ladder i's segments at their raised z minus how far it has dropped; the climbable range follows
    if (i < 0 || i >= nLads || !lad_nmv[i]) return;
    static float trim = -1.15f; static int got;      // lad_trim_default: every drop-down ladder came out about one ladder segment (1.5 m) too low, so it drops 0.9 m less unless lad_trim.txt says otherwise      // lad_trim: ux0:data/bbpsx/lad_trim.txt = metres to add (+ drops it further, - less) to every ladder's drop
    if (!got) { got = 1; FILE *f = fopen("ux0:data/bbpsx/lad_trim.txt", "r"); if (f) { float t; if (fscanf(f, "%f", &t) == 1) trim = t; fclose(f); } }
    float full_ = lad_dz[i] + trim, fz_;      /* lad_floor: the lowered ladder's foot goes exactly onto the floor under it (found from the world), instead of a fixed guess that left the Hunter sunk into the ground */
    { float px_ = lads[i].px, py_ = lads[i].py, pl_ = sqrtf(px_ * px_ + py_ * py_); if (pl_ > 0.1f) { px_ /= pl_; py_ /= pl_; } else { px_ = 0.0f; py_ = 0.0f; }
      float fx_ = lads[i].cx - px_ * LAD_OFF, fy_ = lads[i].cy - py_ * LAD_OFF;
      if (cw_floor(&world, fx_, fy_, lad_z0o[i] - 0.1f, &fz_) && lad_z0o[i] - fz_ > 0.5f && lad_z0o[i] - fz_ < lad_dz[i] + 3.0f) { full_ = lad_z0o[i] - fz_; static int lg_; if (lg_ < 6) { lg_++; char t_[120]; snprintf(t_, sizeof t_, "ladder %d: foot on the floor at %.2f, drop %.2f", i, fz_, full_); maplog("%s%s", t_, ""); } } }
    float drop = full_ * (1.0f - lad_up[i]);
    for (int k = 0; k < lad_nmv[i]; k++) insts[lad_mv[i][k]].m[14] = lad_bz[i][k] - drop;
    lads[i].z0 = lad_z0o[i] - drop;
    static float tt = 0.0f; static int got2; if (!got2) { got2 = 1; FILE *f = fopen("ux0:data/bbpsx/lad_top_trim.txt", "r"); if (f) { float t; if (fscanf(f, "%f", &t) == 1) tt = t; fclose(f); } }      // lad_top: the whole ladder slides, so the top rung drops with it (the Hunter climbed to where the top used to be). lad_top_trim.txt = extra metres to take off the climbable top (negative = allow higher)
    lads[i].z1 = lad_z1o[i] - 0.5f * (full_ + lad_dz[i] + trim) * (1.0f - lad_up[i]) - tt;      /* the top you step off at: halfway between the floor-measured drop (left you too low) and the old fixed drop (left you too high) */
}
static void lad_slide_update(float dt) {
    for (int i = 0; i < nLads; i++) {
        if (!lad_nmv[i] || !lad_gate[i]) continue;
        float tgt = lad_lock[i] ? 1.0f : 0.0f;
        if (lad_up[i] == tgt) continue;
        float st = dt / 3.0f; if (lad_up[i] < tgt) lad_up[i] = fminf(tgt, lad_up[i] + st); else lad_up[i] = fmaxf(tgt, lad_up[i] - st);
        lad_pose(i);
    }
}
static int file_exists_(const char *p); static void poison_load(const char *name); static void vol_load(const char *name);
static void ptc_load_state(void);
static void maplog(const char *fmt, const char *a, const char *b);
static int g_trace = 0;      /* trace: the first two frames after a map load log each stage, to find a crash */
#define TR(s) do { if (g_trace > 0) maplog("trace: %s%s", s, ""); } while (0)
static int g_bake_oom = 0;      /* heap_log: the bake ran out of memory */
static void heap_log(const char *tag) { struct mallinfo mi = mallinfo(); char t[96]; snprintf(t, sizeof t, "heap %s: %d KB in use, %d KB free inside the heap", tag, (int)(mi.uordblks / 1024), (int)(mi.fordblks / 1024)); maplog("%s%s", t, ""); }
static void vol_load(const char *name) {
    g_nvol = g_nvolA = g_nvolD = g_nvolF = g_nvolT = 0; g_vt_last[0] = 0; g_vt_arrive = 1; g_vol_off = file_exists_("ux0:data/bbpsx/volumes_off.txt");
    char p1[120], p2[120]; snprintf(p1, sizeof p1, "ux0:data/bbpsx/volumes_%s.txt", name); snprintf(p2, sizeof p2, "app0:volumes_%s.txt", name);
    FILE *f = fopen(p1, "r"); if (!f) f = fopen(p2, "r");
    if (f) { char ln[200];
        while (g_nvol < 48 && fgets(ln, sizeof ln, f)) {
            char k = ln[0]; if (k != 'F' && k != 'T' && k != 'A' && k != 'D') continue;
            Vol v; memset(&v, 0, sizeof v); float yaw; int n, w = 0, off = 0;
            if (sscanf(ln + 1, "%f %f %f %f %f %f %f%n", &v.cx, &v.cy, &v.cz, &v.hx, &v.hy, &v.hz, &yaw, &off) < 7) continue;
            v.k = k; v.c = cosf(yaw * 0.0174533f); v.s = sinf(yaw * 0.0174533f);
            if (k == 'F') { if (sscanf(ln + 1 + off, "%d", &w) == 1) v.w = (char)w; }
            else if (k == 'D') { char kind[24] = ""; if ((n = sscanf(ln + 1 + off, "%f %f %23s", &v.a, &v.b, kind)) < 2) continue; if (!strncmp(kind, "poison", 6)) continue; if (v.b < 0.1f) v.b = 0.75f; }      // poison water is the older poison_<map>.txt system
            else if (k == 'T') { const char *bar = strchr(ln + 1 + off, '|'); if (!bar) continue; bar++; while (*bar == ' ') bar++; snprintf(v.txt, sizeof v.txt, "%s", bar); size_t L = strlen(v.txt); while (L && (v.txt[L - 1] == '\n' || v.txt[L - 1] == '\r' || v.txt[L - 1] == ' ')) v.txt[--L] = 0; if (!L) continue; }
            g_vol[g_nvol++] = v; if (k == 'A') g_nvolA++; else if (k == 'D') g_nvolD++; else if (k == 'F') g_nvolF++; else g_nvolT++;
        }
        fclose(f);
    }
    { char t[120]; snprintf(t, sizeof t, "volumes %s: %d fall, %d title, %d lose-hunter, %d damage%s", name, g_nvolF, g_nvolT, g_nvolA, g_nvolD, f ? (g_vol_off ? " (OFF: volumes_off.txt)" : "") : " (no file)"); maplog("%s%s", t, ""); }
}
static void poison_load(const char *name) {
    static int cfg_; if (!cfg_) { cfg_ = 1; FILE *c = fopen("ux0:data/bbpsx/poison_cfg.txt", "r"); if (c) { float v[6]; v[5] = g_pcfg[5]; if (fscanf(c, "%f %f %f %f %f %f", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) >= 5) memcpy(g_pcfg, v, sizeof v); fclose(c); } g_pcfg[5] = 0.0f; }      /* feet margin is always 0 now, whatever poison_cfg.txt says */
    g_npbox = 0; char path[96]; snprintf(path, sizeof path, "ux0:data/bbpsx/poison_%s.txt", name); FILE *f = fopen(path, "r");
    if (f) { char ln[160]; while (g_npbox < 8 && fgets(ln, sizeof ln, f)) { PBox b; if (sscanf(ln, "%f %f %f %f %f %f %f", &b.cx, &b.cy, &b.cz, &b.hx, &b.hy, &b.hz, &b.dps) == 7) g_pbox[g_npbox++] = b; } fclose(f); }
    { char t[100]; snprintf(t, sizeof t, "poison %s: %d zone(s)%s", name, g_npbox, f ? "" : " (no file)"); if (g_npbox || f) maplog("%s%s", t, ""); }
}
static void levers_load(const char *name) {
    poison_load(name); vol_load(name);
    { static int loaded_; if (!loaded_) { loaded_ = 1; char lp_[96]; slot_file(lp_, sizeof lp_, "ladders", "txt", g_slot); FILE *f = fopen(lp_, "r"); if (f) { char ln[48]; while (g_lad_ndone < 24 && fgets(ln, sizeof ln, f)) { ln[strcspn(ln, "\r\n")] = 0; if (ln[0]) snprintf(g_lad_done[g_lad_ndone++], 40, "%s", ln); } fclose(f); } } }
    g_nlev = 0; memset(lad_lock, 0, sizeof lad_lock); memset(lad_gate, 0, sizeof lad_gate);
    { static const struct { const char *map; float x, y; } LADLOCK[] = { { "gilbert", -40.3f, 52.05f }, { "streets1", 16.5f, 88.5f }, { "backstreets", -1.3f, 25.95f }, { "ge_parta", -0.87f, 19.92f } };      // lever_ladder: BP_Ladder with IsClimbable = false
      int done = 0; for (int q = 0; q < g_lad_ndone; q++) if (!strcasecmp(g_lad_done[q], name)) done = 1;
      for (unsigned q = 0; q < sizeof LADLOCK / sizeof *LADLOCK; q++) if (!strcasecmp(LADLOCK[q].map, name)) for (int i = 0; i < nLads; i++) if (pt_dist(lads[i].cx, lads[i].cy, LADLOCK[q].x, LADLOCK[q].y) < 3.5f) { lad_gate[i] = 1; lad_lock[i] = !done; } }
    char p1[160], p2[160]; snprintf(p1, sizeof p1, "ux0:data/bbpsx/levers_%s.txt", name); snprintf(p2, sizeof p2, "app0:levers_%s.txt", name);
    FILE *f = fopen(p1, "r"); if (!f) f = fopen(p2, "r");
    if (f) { char ln[160]; while (g_nlev < 16 && fgets(ln, sizeof ln, f)) { Lever *L = &g_lev[g_nlev]; float yw; if (sscanf(ln, "%f %f %f %f", &L->x, &L->y, &L->z, &yw) == 4) { L->yaw = yw * 0.0174533f; g_nlev++; } } fclose(f); }
    else for (unsigned k = 0; k < sizeof DEVSW_OLD / sizeof *DEVSW_OLD; k++) if (!strcasecmp(DEVSW_OLD[k].map, name) && g_nlev < 16) { g_lev[g_nlev].x = DEVSW_OLD[k].x; g_lev[g_nlev].y = DEVSW_OLD[k].y; g_lev[g_nlev].z = DEVSW_OLD[k].z; g_lev[g_nlev].yaw = 0.0f; g_nlev++; }
    { int nl_ = 0, nk_ = 0; for (int i = 0; i < nLads; i++) { nl_ += lad_gate[i]; nk_ += lad_lock[i]; }
      if (g_nlev || nl_ || !strcasecmp(name, "gilbert")) { char t_[200]; snprintf(t_, sizeof t_, "levers %s: %d lever(s) %s, %d ladders (%d gated, %d locked)", name, g_nlev, f ? "from file" : "FILE MISSING", nLads, nl_, nk_); maplog("%s%s", t_, "");
        if (!strcasecmp(name, "gilbert")) for (int i = 0; i < nLads; i++) { char u_[160]; snprintf(u_, sizeof u_, "  ladder %d at %.1f %.1f z %.1f..%.1f gate %d lock %d slide %.1f m (%d segs)", i, lads[i].cx, lads[i].cy, lads[i].z0, lads[i].z1, lad_gate[i], lad_lock[i], lad_dz[i], lad_nmv[i]); maplog("%s%s", u_, ""); } } }
    for (int i = 0; i < nLads; i++) if (lad_lock[i]) { int has = 0; for (int k = 0; k < g_nlev; k++) if (pt_dist(lads[i].cx, lads[i].cy, g_lev[k].x, g_lev[k].y) < 6.0f) has = 1; if (!has) lad_lock[i] = 0; }      // lever_ladder: no lever for it: leave it down
    for (int i = 0; i < nLads; i++) if (lad_nmv[i] && lad_gate[i]) { lad_up[i] = lad_lock[i] ? 1.0f : 0.0f; lad_pose(i); }      // lever_slide: start raised, or already down for good
    ptc_load_state();      // ptc_lift
}
static int lev_ladder(int k) {      // lever_ladder: the ladder this lever lowers (a ladder that starts raised, within 6 m), or -1
    int best = -1; float bd = 6.0f;
    for (int i = 0; i < nLads; i++) if (lad_gate[i]) { float d = pt_dist(lads[i].cx, lads[i].cy, g_lev[k].x, g_lev[k].y); if (d < bd) { bd = d; best = i; } }
    return best;
}
static void ladder_done(void) {      // lowered ladders stay lowered for good: the map names are kept in ux0:data/bbpsx/ladders.txt
    for (int q = 0; q < g_lad_ndone; q++) if (!strcasecmp(g_lad_done[q], cur_map)) return;
    if (g_lad_ndone < 24) snprintf(g_lad_done[g_lad_ndone++], 40, "%s", cur_map);
    char lp_[96]; slot_file(lp_, sizeof lp_, "ladders", "txt", g_slot); FILE *f = fopen(lp_, "w"); if (f) { for (int q = 0; q < g_lad_ndone; q++) fprintf(f, "%s\n", g_lad_done[q]); fclose(f); }
}
static int ladder_door(void) {      // lever_laddoor: the level script of these maps also opens a gate when the ladder lever is pulled (Gilbert: BP_DoorBig4 up by the lamp)
    static const struct { const char *map; float x, y; } LD[] = { { "gilbert", -32.97f, 61.92f } };
    for (unsigned q = 0; q < sizeof LD / sizeof *LD; q++) if (!strcasecmp(LD[q].map, cur_map)) {
        int best = -1; float bd = 3.0f;
        for (int i = 0; i < nDoors; i++) { if (doors_[i].st != 5) continue; float d = pt_dist(doors_[i].cx, doors_[i].cy, LD[q].x, LD[q].y); if (d < bd) { bd = d; best = i; } }
        return best;
    }
    return -1;
}
static const struct { const char *a; float ax, ay; const char *b; float bx, by; } GATEPAIR[] = {      // lever_pair: the two ends of one gate (SaveOpenedToFile): opening one side opens the other map's side too
    { "streets1", 4.33f, -18.9f, "gilbert", -17.82f, 51.63f } };
static void gate_mark(const char *key) {
    for (int q = 0; q < g_lad_ndone; q++) if (!strcasecmp(g_lad_done[q], key)) return;
    if (g_lad_ndone < 24) snprintf(g_lad_done[g_lad_ndone++], 40, "%s", key);
    char lp_[96]; slot_file(lp_, sizeof lp_, "ladders", "txt", g_slot); FILE *f = fopen(lp_, "w"); if (f) { for (int q = 0; q < g_lad_ndone; q++) fprintf(f, "%s\n", g_lad_done[q]); fclose(f); }
}
static void gate_pair_opened(const Door *D) {      // a lever just opened D: remember that the other end of the same gate is open
    for (unsigned q = 0; q < sizeof GATEPAIR / sizeof *GATEPAIR; q++) {
        char k[40];
        if (!strcasecmp(GATEPAIR[q].a, cur_map) && pt_dist(D->cx, D->cy, GATEPAIR[q].ax, GATEPAIR[q].ay) < 1.5f) { snprintf(k, sizeof k, "gate:%s", GATEPAIR[q].b); gate_mark(k); }
        if (!strcasecmp(GATEPAIR[q].b, cur_map) && pt_dist(D->cx, D->cy, GATEPAIR[q].bx, GATEPAIR[q].by) < 1.5f) { snprintf(k, sizeof k, "gate:%s", GATEPAIR[q].a); gate_mark(k); }
    }
}
static int devsw_door(int k) {
    int best = -1; float bd = 12.0f;
    for (int i = 0; i < nDoors; i++) {
        if (doors_[i].st != 5) continue;
        float d = sqrtf((doors_[i].cx - g_lev[k].x) * (doors_[i].cx - g_lev[k].x) + (doors_[i].cy - g_lev[k].y) * (doors_[i].cy - g_lev[k].y) + (doors_[i].zc - g_lev[k].z) * (doors_[i].zc - g_lev[k].z));
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}
static float lever_flip_rad(void) {      // lever_flip: degrees added to every lever's facing (default 180); ux0:data/bbpsx/lever_yaw.txt overrides it, e.g. 0, 90, -90
    static float v; static int got;
    if (!got) { got = 1; v = 180.0f; FILE *f = fopen("ux0:data/bbpsx/lever_yaw.txt", "r"); if (f) { float t; if (fscanf(f, "%f", &t) == 1) v = t; fclose(f); } }
    return v * 0.0174533f;
}
static void ptc_rot(const Ptc *P, float th, float *x, float *y, float *z, int point) {      // swing a point (or a direction) about the bottom edge, toward the side the lever is not on
    float hx = point ? P->cx : 0.0f, hy = point ? P->cy : 0.0f, hz = point ? P->zmin : 0.0f;
    float rx = *x - hx, ry = *y - hy, rz = *z - hz, nx = P->nx * P->sgn, ny = P->ny * P->sgn;
    float a = rx * nx + ry * ny, b = rz, c = cosf(th), s_ = sinf(th), a2 = a * c + b * s_, b2 = -a * s_ + b * c;
    *x = hx + rx + (a2 - a) * nx; *y = hy + ry + (a2 - a) * ny; *z = hz + b2;
}
static void ptc_pose(Ptc *P) {      // ptc_lift: place the drawbridge's instances and collision at swing f (0 raised .. 1 flat)
    float th = P->f * P->thmax; uint32_t o = 0;
    for (int k = 0; k < P->np; k++) {
        float *m = insts[P->inst[k]].m; const float *m0 = P->m0[k];
        for (int j = 0; j < 3; j++) { float x = m0[j*4], y = m0[j*4+1], z = m0[j*4+2]; ptc_rot(P, th, &x, &y, &z, 0); m[j*4] = x; m[j*4+1] = y; m[j*4+2] = z; }
        { float x = m0[12], y = m0[13], z = m0[14]; ptc_rot(P, th, &x, &y, &z, 1); m[12] = x; m[13] = y; m[14] = z; }
        for (uint32_t t = P->cs[k]; t < P->cs[k] + P->cc[k]; t++, o++) if (t < (uint32_t)world.ntris) for (int v = 0; v < 3; v++) { float x = P->t0[o*9+v*3], y = P->t0[o*9+v*3+1], z = P->t0[o*9+v*3+2]; ptc_rot(P, th, &x, &y, &z, 1); world.tris[t].v[v*3] = x; world.tris[t].v[v*3+1] = y; world.tris[t].v[v*3+2] = z; }
    }
    P->dirty = 1;
}
static void ptc_rebuild(void) {      // the collision grid is keyed by x/y: rebuild it once a swing has finished
    ColTri *t = world.tris; int n = world.ntris; free(world.cellStart); free(world.items); cw_build(&world, t, n);
}
static int lev_ptc(int k) {      // the portcullis lever k raises: nearest within 6 m, when the lever has no ladder
    if (lev_ladder(k) >= 0) return -1;
    static const struct { const char *map; float lx, ly, px, py; } PP[] = { { "deepsewers", 20.8f, -32.1f, 12.5f, -34.9f } };      // ptc_pair: the main room lever lowers the wooden drawbridge SM_WoodBeam7 (LowerBridge)
    for (unsigned q = 0; q < sizeof PP / sizeof *PP; q++) if (!strcasecmp(PP[q].map, cur_map) && pt_dist(g_lev[k].x, g_lev[k].y, PP[q].lx, PP[q].ly) < 1.5f)
        for (int i = 0; i < nPtc; i++) if (ptcs[i].h > 0.0f && pt_dist(ptcs[i].cx, ptcs[i].cy, PP[q].px, PP[q].py) < 3.0f) return i;
    int best = -1; float bd = 6.0f;
    for (int i = 0; i < nPtc; i++) { if (ptcs[i].h <= 0.0f) continue; float d = pt_dist(ptcs[i].cx, ptcs[i].cy, g_lev[k].x, g_lev[k].y); if (d < bd) { bd = d; best = i; } }
    return best;
}
static int ptc_key(int i, char *out, int n) { snprintf(out, n, "ptc:%s:%d", cur_map, i); return 0; }
static void ptc_done(int i) { char k[40]; ptc_key(i, k, sizeof k); gate_mark(k); }
static void ptc_load_state(void) {      // after the levers are loaded: which way each bridge falls (away from its lever), and down for good where it was done before
    int any = 0;
    for (int i = 0; i < nPtc; i++) {
        Ptc *P = &ptcs[i]; if (P->h <= 0.0f) continue;
        if (!P->fix) for (int k = 0; k < g_nlev; k++) if (lev_ptc(k) == i) { float dx = P->cx - g_lev[k].x, dy = P->cy - g_lev[k].y; P->sgn = (dx * P->nx + dy * P->ny) >= 0.0f ? 1.0f : -1.0f; }
        char key[40]; ptc_key(i, key, sizeof key); P->tgt = 0; P->f = 0.0f;
        for (int q = 0; q < g_lad_ndone; q++) if (!strcasecmp(g_lad_done[q], key)) { P->tgt = 1; P->f = 1.0f; ptc_pose(P); any = 1; }
    }
    if (any) ptc_rebuild();
    for (int i = 0; i < nPtc; i++) { char t[200]; int lv = -1; for (int k = 0; k < g_nlev; k++) if (lev_ptc(k) == i) lv = k;      // ptc_log
        snprintf(t, sizeof t, "portcullis %d at %.1f %.1f z %.1f h %.1f (%s) lever %d done %d", i, ptcs[i].cx, ptcs[i].cy, ptcs[i].zmin, ptcs[i].h, ptcs[i].h > 0.0f ? "drawbridge" : "flat, ignored", lv, ptcs[i].tgt); if (g_nlev) maplog("%s%s", t, ""); }
}
static void ptc_update(float dt) {
    for (int i = 0; i < nPtc; i++) {
        Ptc *P = &ptcs[i]; if (P->h <= 0.0f) continue;
        float tz = P->tgt ? 1.0f : 0.0f;
        if (P->f != tz) { float st = dt / 3.0f; P->f = P->f < tz ? fminf(tz, P->f + st) : fmaxf(tz, P->f - st); ptc_pose(P); }
        else if (P->dirty) { P->dirty = 0; ptc_rebuild(); }
    }
}
static int lever_done(int k) { int ld = lev_ladder(k); if (ld >= 0) return !lad_lock[ld]; { int pt = lev_ptc(k); if (pt >= 0) return ptcs[pt].tgt; } int d = devsw_door(k); return d >= 0 && doors_[d].open; }      // lever_forever: its ladder is down / its door is open
static int near_devsw(float x, float y, float z) {                  // the switch in reach whose door is still shut, or -1
    for (int k = 0; k < g_nlev; k++) {
        if (hypotf(x - g_lev[k].x, y - g_lev[k].y) > 1.7f || fabsf(z - g_lev[k].z) > 1.4f) continue;
        if (!strcasecmp(cur_map, "fountainplaza") && pt_dist(g_lev[k].x, g_lev[k].y, 11.914f, 94.524f) < 1.0f) continue;      // dead_lever: this switch opens a gate that leads nowhere: it does nothing
        { int ld = lev_ladder(k); if (ld >= 0) { if (lad_lock[ld]) return k; continue; } }      // lever_ladder
        { int pt = lev_ptc((int)k); if (pt >= 0) { if (!ptcs[pt].tgt) return (int)k; continue; } }      // ptc_lift
        int d = devsw_door((int)k); if (d >= 0 && !doors_[d].open) return (int)k;
    }
    return -1;
}
