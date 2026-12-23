// editors/texture_editor.c: static chunk types, texture editor
// ---- static batching: every instance that never moves is baked (once per level) into world-space chunks, one per 10 m cell and texture.
//      A frame then costs one draw per visible chunk instead of one per instance part, and the matrix uniform is just projection*view.
typedef struct { GLuint vbo, ibo; uint32_t nidx; int tex; float bc[3], br; uint8_t clamp; } Chunk;      // clamp: wrap_fix: the pieces in this chunk show their texture once, so it is drawn clamped to its edge
static Chunk *chunks; static int nChunks; static uint8_t *instDyn; static int batched;
// ---- texture_editor: free cam, aim and press TRIANGLE to pick a piece of the level, D-pad left / right flicks through the textures this map uses; kept per map in ux0:data/bbpsx/texswap_<map>.txt
typedef struct { int key, part, tex; } TexSwap;      // key >= 0: that one instance; key < 0: every instance of drawable (-key - 1)
#define TS_MAX 400
static TexSwap g_tsw[TS_MAX]; static int g_ntsw;
static int g_te_clip = -1, g_te_scope, g_te_inst = -1, g_te_part = -1, g_te_dirty; static float g_te_t; static int g_te_list[1800], g_te_nl;
static int ts_find(int key, int part) { for (int k = 0; k < g_ntsw; k++) if (g_tsw[k].key == key && g_tsw[k].part == part) return k; return -1; }
static int part_tex(uint32_t inst, uint16_t part, const Part *pt) {
    if (!g_ntsw) return (int)pt->tex;
    int k = ts_find((int)inst, (int)part); if (k >= 0) return g_tsw[k].tex;
    k = ts_find(-(int)insts[inst].draw - 1, (int)part); if (k >= 0) return g_tsw[k].tex;
    return (int)pt->tex;
}
static void ts_del(int key, int part) { int k = ts_find(key, part); if (k >= 0) { g_tsw[k] = g_tsw[--g_ntsw]; } }
static void ts_set(int key, int part, int tex) { int k = ts_find(key, part); if (k < 0) { if (g_ntsw >= TS_MAX) return; k = g_ntsw++; g_tsw[k].key = key; g_tsw[k].part = part; } g_tsw[k].tex = tex; }
// borrowed textures: in the Hunter's Dream the list goes on after the map's own textures with every other map's textures; those are only read from their level file when you flick to them
typedef struct { char map[40]; char name[56]; long off; uint16_t w, h; int tex; } CatTex;
#define CAT_MAX 1500
static CatTex *g_cat; static int g_ncat, g_cat_done; static uint32_t g_own_n;
static void cat_free(void) { free(g_cat); g_cat = NULL; g_ncat = 0; g_cat_done = 0; }
static FILE *lvl_open(const char *map) { char p[160]; snprintf(p, sizeof p, "ux0:data/bbpsx/level_%s.bin", map); FILE *f = fopen(p, "rb"); if (!f) { snprintf(p, sizeof p, "app0:level_%s.bin", map); f = fopen(p, "rb"); } return f; }
static int cat_known(const char *nm) { for (uint32_t k = 0; k < g_own_n && k < nTex; k++) if (texNm && !strcmp(texNm[k], nm)) return 1; for (int k = 0; k < g_ncat; k++) if (!strcmp(g_cat[k].name, nm)) return 1; return 0; }
static void cat_build(void) {      // a list of every other map's textures (name + where the pixels are in the file), reading only the small headers
    if (g_cat_done) return; g_cat_done = 1; g_cat = (CatTex *)calloc(CAT_MAX, sizeof(CatTex)); g_ncat = 0; if (!g_cat) return;
    for (int mi = 0; mi < nMaps && g_ncat < CAT_MAX; mi++) {
        if (!strcasecmp(maps_[mi], cur_map)) continue;
        FILE *f = lvl_open(maps_[mi]); if (!f) continue;
        uint8_t hd[36]; if (fread(hd, 1, 36, f) != 36 || memcmp(hd, "BBL2", 4)) { fclose(f); continue; }
        uint32_t nt, nc; memcpy(&nt, hd + 4, 4); memcpy(&nc, hd + 20, 4); if (nt > 4000 || nc > 20000000u) { fclose(f); continue; }
        fseek(f, 36 + (long)nc * (long)sizeof(ColTri), SEEK_SET);
        for (uint32_t i = 0; i < nt && g_ncat < CAT_MAX; i++) {
            uint8_t nl; char nm[256]; uint16_t wh[2];
            if (fread(&nl, 1, 1, f) != 1 || fread(nm, 1, nl, f) != nl || fread(wh, 2, 2, f) != 2) break;
            long off = ftell(f); char low[56]; size_t n = nl < 55 ? nl : 55; for (size_t k = 0; k < n; k++) low[k] = (nm[k] >= 'A' && nm[k] <= 'Z') ? (char)(nm[k] + 32) : nm[k]; low[n] = 0;
            if (wh[0] > 0 && wh[1] > 0 && wh[0] <= 512 && wh[1] <= 512 && !cat_known(low)) { CatTex *C = &g_cat[g_ncat++]; snprintf(C->map, sizeof C->map, "%s", maps_[mi]); memcpy(C->name, low, n + 1); C->off = off; C->w = wh[0]; C->h = wh[1]; C->tex = -1; }
            if (fseek(f, (long)wh[0] * wh[1] * 4, SEEK_CUR)) break;
        }
        fclose(f);
    }
}
static int cat_load(int c) {      // read one borrowed texture into the map's texture list (reusing a slot a dropped one left) and return its index
    if (c < 0 || c >= g_ncat) return -1; CatTex *C = &g_cat[c]; if (C->tex >= 0) return C->tex;
    FILE *f = lvl_open(C->map); if (!f) return -1; size_t n = (size_t)C->w * C->h * 4; uint8_t *px = (uint8_t *)malloc(n);
    if (!px || fseek(f, C->off, SEEK_SET) || fread(px, 1, n, f) != n) { free(px); fclose(f); return -1; } fclose(f);
    int slot = -1; for (uint32_t k = g_own_n; k < nTex; k++) if (!texs[k]) { slot = (int)k; break; }
    if (slot < 0) { uint32_t nn = nTex + 1; texs = (GLuint *)realloc(texs, nn * sizeof(GLuint)); texPan = (uint8_t *)realloc(texPan, nn); texAff = (float *)realloc(texAff, nn * sizeof(float)); texHasA = (uint8_t *)realloc(texHasA, nn); texNm = (char (*)[56])realloc(texNm, (size_t)nn * 56); slot = (int)nTex; nTex = nn; }
    glGenTextures(1, &texs[slot]); tex_upload(texs[slot], C->w, C->h, px);
    texPan[slot] = strstr(C->name, "watertransp") != NULL ? 1 : (strstr(C->name, "t_rain") != NULL ? 2 : 0); texAff[slot] = strstr(C->name, "ladder_metal") != NULL ? LADDER_AFFINE : 0.0f; texHasA[slot] = 0;
    for (size_t k = 3; k < n; k += 4) if (px[k] < 250) { texHasA[slot] = 1; break; }
    snprintf(texNm[slot], 56, "%s", C->name); free(px); C->tex = slot; return slot;
}
static int cat_of_tex(int tex) { for (int c = 0; c < g_ncat; c++) if (g_cat[c].tex == tex) return c; return -1; }
static void del_part_collision(const float *m, const Geom *g) {      // map_delete: the collision triangles that sit exactly where this piece's triangles are go (moved far below the map)
    for (uint32_t tt_ = 0; tt_ + 2 < g->nidx; tt_ += 3) {
        float P_[9]; for (int k = 0; k < 3; k++) { const float *q_ = g->cv + (size_t)g->ci[tt_ + k] * 5; P_[k*3] = m[0]*q_[0] + m[4]*q_[1] + m[8]*q_[2] + m[12]; P_[k*3+1] = m[1]*q_[0] + m[5]*q_[1] + m[9]*q_[2] + m[13]; P_[k*3+2] = m[2]*q_[0] + m[6]*q_[1] + m[10]*q_[2] + m[14]; }
        for (int w2_ = 0; w2_ < world.ntris; w2_++) { float *v_ = world.tris[w2_].v; float d_ = 0; for (int k = 0; k < 9; k++) d_ += fabsf(P_[k] - v_[k]); if (d_ > 0.03f) continue;
            v_[0] = 0; v_[1] = 0; v_[2] = -9999; v_[3] = 0.01f; v_[4] = 0; v_[5] = -9999; v_[6] = 0; v_[7] = 0.01f; v_[8] = -9999; }
    }
}
static void ts_gc(void) {      // drop the borrowed textures no swap uses (called right after the level is baked again, so nothing still draws them)
    for (int c = 0; c < g_ncat; c++) { int t = g_cat[c].tex; if (t < 0) continue; int used = 0; for (int k = 0; k < g_ntsw; k++) if (g_tsw[k].tex == t) used = 1; if (t == g_te_clip) used = 1; for (int k = 0; k < g_npan; k++) if (g_pan[k].tex == t) used = 1; if (!used) { glDeleteTextures(1, &texs[t]); texs[t] = 0; g_cat[c].tex = -1; } }
}
static int pan_tex_resolve(const char *map, const char *name) { cat_build(); for (int c = 0; c < g_ncat; c++) if (!strcmp(g_cat[c].map, map) && !strcmp(g_cat[c].name, name)) return cat_load(c); return -1; }
static int pan_tex_ident(int tex, char *map, size_t mn, char *name, size_t nn) { if (tex < (int)g_own_n) return 0; int c = cat_of_tex(tex); if (c < 0) return 0; snprintf(map, mn, "%s", g_cat[c].map); snprintf(name, nn, "%s", g_cat[c].name); return 1; }
static void pan_flick(int dir) {      // panel_texture: black (see-through) -> each texture the map uses (the Dream: every map's) -> back to black
    if (!g_npan || g_te_nl < 1) return; Panel *P = &g_pan[g_pan_sel]; int pos = 0;
    if (P->tex >= 0) for (int k = 0; k < g_te_nl; k++) { int e = g_te_list[k]; if ((e >= 0 && e == P->tex) || (e < 0 && g_cat && g_cat[-e - 1].tex == P->tex)) pos = k + 1; }
    int np = (pos + dir + g_te_nl + 1) % (g_te_nl + 1);
    if (np == 0) P->tex = -1; else { int e = g_te_list[np - 1], t = e >= 0 ? e : cat_load(-e - 1); if (t < 0) return; P->tex = t; }
    pan_save(cur_map); ts_gc();
}
static void ts_path(char *o, size_t n, const char *map) { snprintf(o, n, "ux0:data/bbpsx/texswap_%s.txt", map); }
static void ts_save(const char *map) {
    char p[160]; ts_path(p, sizeof p, map); if (!g_ntsw) { remove(p); return; } FILE *f = fopen(p, "w"); if (!f) return;
    for (int k = 0; k < g_ntsw; k++) { if (g_tsw[k].tex == DEL_TEX) { fprintf(f, "%d %d -2\n", g_tsw[k].key, g_tsw[k].part); continue; } int c = g_tsw[k].tex >= (int)g_own_n ? cat_of_tex(g_tsw[k].tex) : -1; if (c >= 0) fprintf(f, "%d %d -1 %s %s\n", g_tsw[k].key, g_tsw[k].part, g_cat[c].map, g_cat[c].name); else if (g_tsw[k].tex < (int)g_own_n) fprintf(f, "%d %d %d\n", g_tsw[k].key, g_tsw[k].part, g_tsw[k].tex); }
    fclose(f);
}
static void ts_parse(const char *ln) {
    if (g_ntsw >= TS_MAX) return; TexSwap q; char mp[48], nm[64]; int c = sscanf(ln, "%d %d %d %47s %63s", &q.key, &q.part, &q.tex, mp, nm);
    if (c < 3) return;
    if (q.tex == -2) { q.tex = DEL_TEX; g_tsw[g_ntsw++] = q; return; }      // map_delete
    if (q.tex < 0) { if (c < 5) return; cat_build(); int ok = 0; for (int k = 0; k < g_ncat; k++) if (!strcmp(g_cat[k].map, mp) && !strcmp(g_cat[k].name, nm)) { int t = cat_load(k); if (t >= 0) { q.tex = t; ok = 1; } break; } if (!ok) return; }
    if (q.tex >= 0 && q.tex < (int)nTex) g_tsw[g_ntsw++] = q;
}
static void ts_load(const char *map) {
    g_ntsw = 0; g_te_inst = g_te_part = -1; g_te_clip = -1; g_own_n = nTex; char p[160]; ts_path(p, sizeof p, map); FILE *f = fopen(p, "r");
    if (f) { char ln[200]; while (fgets(ln, sizeof ln, f)) ts_parse(ln); fclose(f); return; }
    const char *d = def_text(TSW_DEF, map); if (!d) return;      // no file on the card: the texture swaps baked into the game
    while (*d) { char ln[200]; size_t n = 0; while (*d && *d != '\n' && n < sizeof ln - 1) ln[n++] = *d++; ln[n] = 0; if (*d == '\n') d++; ts_parse(ln); }
}
static void ts_list_build(void) {      // the map's own textures (file order), then - in the Hunter's Dream - every other map's
    g_te_nl = 0; static uint8_t seen[4096]; memset(seen, 0, sizeof seen);
    for (uint32_t i = 0; i < nInst; i++) { const Drawable *d = &draws[insts[i].draw]; for (uint16_t p = 0; p < d->nparts; p++) { int t = d->parts[p].tex; if (t != NO_TEX && t < 4096 && !seen[t]) seen[t] = 1; } }
    for (int t = 0; t < 4096 && t < (int)g_own_n && g_te_nl < 256; t++) if (seen[t]) g_te_list[g_te_nl++] = t;
    if (!strcasecmp(cur_map, "huntersdream")) { cat_build(); for (int c = 0; c < g_ncat && g_te_nl < 1800; c++) g_te_list[g_te_nl++] = -(c + 1); }
}
static int ts_pick(float ox, float oy, float oz, float dx, float dy, float dz, int *oi, int *op) {      // the first piece of the level the ray hits (CPU: every instance whose bounding sphere the ray crosses)
    float dl = sqrtf(dx * dx + dy * dy + dz * dz); if (dl < 1e-4f) return 0; dx /= dl; dy /= dl; dz /= dl;
    float best = 400.0f; int bi = -1, bp = -1;
    for (uint32_t i = 0; i < nInst; i++) {
        if (instDyn && instDyn[i] == 2) continue;
        const float *m = insts[i].m; const Drawable *d = &draws[insts[i].draw];
        float s0 = m[0]*m[0] + m[1]*m[1] + m[2]*m[2], s1 = m[4]*m[4] + m[5]*m[5] + m[6]*m[6], s2 = m[8]*m[8] + m[9]*m[9] + m[10]*m[10];
        float sc = sqrtf(s0 > s1 ? (s0 > s2 ? s0 : s2) : (s1 > s2 ? s1 : s2)), r = d->br * sc + 0.1f;
        float cx = m[0]*d->bc[0] + m[4]*d->bc[1] + m[8]*d->bc[2] + m[12] - ox, cy = m[1]*d->bc[0] + m[5]*d->bc[1] + m[9]*d->bc[2] + m[13] - oy, cz = m[2]*d->bc[0] + m[6]*d->bc[1] + m[10]*d->bc[2] + m[14] - oz;
        float tc = cx * dx + cy * dy + cz * dz; if (tc < -r || tc - r > best) continue; if (cx * cx + cy * cy + cz * cz - tc * tc > r * r) continue;
        for (uint16_t p = 0; p < d->nparts; p++) {
            const Geom *g = &geoms[d->parts[p].geom]; if (!g->cv || !g->ci) continue;
            for (uint32_t t = 0; t + 2 < g->nidx; t += 3) {
                float V[3][3];
                for (int k = 0; k < 3; k++) { const float *q = g->cv + (size_t)g->ci[t + k] * 5; V[k][0] = m[0]*q[0] + m[4]*q[1] + m[8]*q[2] + m[12]; V[k][1] = m[1]*q[0] + m[5]*q[1] + m[9]*q[2] + m[13]; V[k][2] = m[2]*q[0] + m[6]*q[1] + m[10]*q[2] + m[14]; }
                float e1[3] = { V[1][0] - V[0][0], V[1][1] - V[0][1], V[1][2] - V[0][2] }, e2[3] = { V[2][0] - V[0][0], V[2][1] - V[0][1], V[2][2] - V[0][2] };
                float pv_[3] = { dy * e2[2] - dz * e2[1], dz * e2[0] - dx * e2[2], dx * e2[1] - dy * e2[0] }; float det = e1[0] * pv_[0] + e1[1] * pv_[1] + e1[2] * pv_[2];
                if (fabsf(det) < 1e-9f) continue; float id = 1.0f / det, tv[3] = { ox - V[0][0], oy - V[0][1], oz - V[0][2] };
                float u = (tv[0] * pv_[0] + tv[1] * pv_[1] + tv[2] * pv_[2]) * id; if (u < 0.0f || u > 1.0f) continue;
                float qv[3] = { tv[1] * e1[2] - tv[2] * e1[1], tv[2] * e1[0] - tv[0] * e1[2], tv[0] * e1[1] - tv[1] * e1[0] };
                float v = (dx * qv[0] + dy * qv[1] + dz * qv[2]) * id; if (v < 0.0f || u + v > 1.0f) continue;
                float tt = (e2[0] * qv[0] + e2[1] * qv[1] + e2[2] * qv[2]) * id; if (tt > 0.05f && tt < best) { best = tt; bi = (int)i; bp = (int)p; }
            }
        }
    }
    if (bi < 0) return 0; *oi = bi; *op = bp; return 1;
}
static void ts_flick(int dir) {
    if (g_te_inst < 0 || g_te_inst >= (int)nInst || g_te_nl < 1) return;
    const Drawable *d = &draws[insts[g_te_inst].draw]; if (g_te_part < 0 || g_te_part >= d->nparts) return;
    int cur = part_tex((uint32_t)g_te_inst, (uint16_t)g_te_part, &d->parts[g_te_part]), at = -1;
    for (int k = 0; k < g_te_nl; k++) { int e = g_te_list[k]; if ((e >= 0 && e == cur) || (e < 0 && g_cat && g_cat[-e - 1].tex == cur && cur >= 0)) at = k; }
    int nx = at < 0 ? 0 : (at + dir + g_te_nl) % g_te_nl, e = g_te_list[nx], tex = e >= 0 ? e : cat_load(-e - 1);
    if (tex < 0) return;
    ts_set(g_te_scope ? -(int)insts[g_te_inst].draw - 1 : g_te_inst, g_te_part, tex);
    if (g_te_scope) ts_del(g_te_inst, g_te_part);      // an old single-piece swap would hide this one
    g_te_dirty = 1; g_te_t = 0.45f;
}
static void ts_copy(void) {      // the picked piece's texture goes on the clipboard
    if (g_te_inst < 0 || g_te_inst >= (int)nInst) return; const Drawable *d = &draws[insts[g_te_inst].draw]; if (g_te_part < 0 || g_te_part >= d->nparts) return;
    int t = part_tex((uint32_t)g_te_inst, (uint16_t)g_te_part, &d->parts[g_te_part]); if (t == NO_TEX || t == DEL_TEX) { say("NO TEXTURE TO COPY"); return; } g_te_clip = t; say("TEXTURE COPIED");
}
static void ts_paste(void) {      // the clipboard texture goes on the picked piece (or every piece of its model, in that scope)
    if (g_te_clip < 0 || g_te_clip >= (int)nTex || !texs[g_te_clip]) { say("NOTHING COPIED"); return; }
    if (g_te_inst < 0 || g_te_inst >= (int)nInst) return; const Drawable *d = &draws[insts[g_te_inst].draw]; if (g_te_part < 0 || g_te_part >= d->nparts) return;
    ts_set(g_te_scope ? -(int)insts[g_te_inst].draw - 1 : g_te_inst, g_te_part, g_te_clip); if (g_te_scope) ts_del(g_te_inst, g_te_part);
    g_te_dirty = 1; g_te_t = 0.45f; say("TEXTURE PASTED");
}
static void ts_reset(void) {
    if (g_te_inst < 0 || g_te_inst >= (int)nInst) return;
    ts_del(g_te_inst, g_te_part); ts_del(-(int)insts[g_te_inst].draw - 1, g_te_part); g_te_dirty = 1; g_te_t = 0.2f;
}
