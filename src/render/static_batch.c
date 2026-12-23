// render/static_batch.c: bakes the static level into chunks
typedef struct { int cx, cy, cz, tex, clamp; float *v; uint32_t nv, cap; uint16_t *ix; uint32_t ni, icap; } Bld;
static int g_bld_clamp, g_nowrap_fix = -1;      // wrap_fix: g_bld_clamp = the part being baked wants a clamped texture; nowrapfix.txt in the data folder turns the fix off
static Bld *blds; static int nBld, capBld; static int bhash[8192];
#define BAKE_CELL 10.0f
static Bld *bld_get(int cx, int cy, int cz, int tex, uint32_t need) {
    uint32_t h = ((uint32_t)cx * 73856093u) ^ ((uint32_t)cy * 19349663u) ^ ((uint32_t)cz * 83492791u) ^ ((uint32_t)(tex + 2) * 2654435761u) ^ ((uint32_t)g_bld_clamp * 40503u);
    h &= 8191;
    for (;;) {
        int b = bhash[h];
        if (b == 0) break;
        Bld *B = &blds[b - 1];
        if (B->cx == cx && B->cy == cy && B->cz == cz && B->tex == tex && B->clamp == g_bld_clamp) {
            if (B->nv + need <= 65000) return B;
            break;                                                    // full: start a fresh one in this slot
        }
        h = (h + 1) & 8191;
    }
    if (g_bake_oom) { static Bld dummy_; return &dummy_; }
    if (nBld == capBld) { int nc = capBld ? capBld * 2 : 256; Bld *nb = realloc(blds, nc * sizeof(Bld)); if (!nb) { g_bake_oom = 1; static Bld dummy2_; return &dummy2_; } blds = nb; capBld = nc; }
    Bld *B = &blds[nBld]; memset(B, 0, sizeof *B); B->cx = cx; B->cy = cy; B->cz = cz; B->tex = tex; B->clamp = g_bld_clamp;
    bhash[h] = ++nBld;
    return B;
}
static void bld_vert(Bld *B, const float *m, const float *p) {
    if (g_bake_oom) return;
    if (B->nv == B->cap) { uint32_t nc = B->cap ? B->cap * 2 : 512; float *nvp = realloc(B->v, (size_t)nc * 20); if (!nvp) { g_bake_oom = 1; return; } B->v = nvp; B->cap = nc; }
    float *o = B->v + (size_t)B->nv * 5;
    o[0] = m[0]*p[0] + m[4]*p[1] + m[8]*p[2]  + m[12];
    o[1] = m[1]*p[0] + m[5]*p[1] + m[9]*p[2]  + m[13];
    o[2] = m[2]*p[0] + m[6]*p[1] + m[10]*p[2] + m[14];
    { static int snap_ = -1; if (snap_ < 0) snap_ = file_exists_("ux0:data/bbpsx/snap.txt") ? 1 : 0;      // crack_snap: the PS1 snapped vertices to whole pixels so shared edges always met; round to 1/128 m so they meet here too (nosnap.txt turns it off)
      if (snap_) { o[0] = floorf(o[0] * 128.0f + 0.5f) * (1.0f / 128.0f); o[1] = floorf(o[1] * 128.0f + 0.5f) * (1.0f / 128.0f); o[2] = floorf(o[2] * 128.0f + 0.5f) * (1.0f / 128.0f); } }
    o[3] = p[3]; o[4] = p[4]; B->nv++;
}
static void bld_idx(Bld *B, uint32_t i);
static float g_nudge = 0.0f;      // face_nudge: metres, nudge.txt = millimetres (negative flips the direction; 0 = off)
static float g_grow = -1.0f;      // crack_grow: every baked triangle is pushed outward by this many metres (grow.txt = millimetres, 0 = off; default 5) so neighbours overlap and T-junction hairlines are covered
static void bld_tri_w(Bld *B, const float *m, const float *a, const float *b, const float *c) {      // three model-space vertices (x y z u v): into world space, snapped, then grown from the centroid; emitted unshared
    if (g_bake_oom) return;
    float w[3][5];
    const float *pp[3] = { a, b, c };
    for (int k = 0; k < 3; k++) {
        const float *q = pp[k];
        w[k][0] = m[0]*q[0] + m[4]*q[1] + m[8]*q[2]  + m[12];
        w[k][1] = m[1]*q[0] + m[5]*q[1] + m[9]*q[2]  + m[13];
        w[k][2] = m[2]*q[0] + m[6]*q[1] + m[10]*q[2] + m[14];
        w[k][3] = q[3]; w[k][4] = q[4];
    }
    { static int snap_ = -1; if (snap_ < 0) snap_ = file_exists_("ux0:data/bbpsx/snap.txt") ? 1 : 0;
      if (snap_) for (int k = 0; k < 3; k++) for (int j = 0; j < 3; j++) w[k][j] = floorf(w[k][j] * 128.0f + 0.5f) * (1.0f / 128.0f); }
    if (g_nudge != 0.0f) { float e1[3] = { w[1][0]-w[0][0], w[1][1]-w[0][1], w[1][2]-w[0][2] }, e2[3] = { w[2][0]-w[0][0], w[2][1]-w[0][1], w[2][2]-w[0][2] };      // face_nudge: every triangle steps a hair toward the side it faces, so two back-to-back surfaces (a ceiling and the floor above it) stop fighting
      float n_[3] = { e1[1]*e2[2]-e1[2]*e2[1], e1[2]*e2[0]-e1[0]*e2[2], e1[0]*e2[1]-e1[1]*e2[0] }, nl_ = sqrtf(n_[0]*n_[0] + n_[1]*n_[1] + n_[2]*n_[2]);
      if (nl_ > 1e-9f) for (int k = 0; k < 3; k++) for (int j = 0; j < 3; j++) w[k][j] += n_[j] / nl_ * g_nudge; }
    float cx = (w[0][0] + w[1][0] + w[2][0]) * (1.0f / 3.0f), cy = (w[0][1] + w[1][1] + w[2][1]) * (1.0f / 3.0f), cz = (w[0][2] + w[1][2] + w[2][2]) * (1.0f / 3.0f);
    if (g_grow > 0.0f) for (int k = 0; k < 3; k++) {
        float dx = w[k][0] - cx, dy = w[k][1] - cy, dz = w[k][2] - cz, l = sqrtf(dx*dx + dy*dy + dz*dz);
        if (l > 1e-5f) { float f = g_grow / l; if (f > 0.5f) f = 0.5f; w[k][0] += dx * f; w[k][1] += dy * f; w[k][2] += dz * f; }      // (a sliver never grows past half its own size)
    }
    if (B->nv + 3 > B->cap) { uint32_t nc = B->cap ? B->cap * 2 : 512; float *nvp = realloc(B->v, (size_t)nc * 20); if (!nvp) { g_bake_oom = 1; return; } B->v = nvp; B->cap = nc; }
    memcpy(B->v + (size_t)B->nv * 5, w, 3 * 5 * sizeof(float));
    uint32_t base = B->nv; B->nv += 3;
    bld_idx(B, base); bld_idx(B, base + 1); bld_idx(B, base + 2);
}
static void bld_idx(Bld *B, uint32_t i) {
    if (g_bake_oom) return;
    if (B->ni == B->icap) { uint32_t nc = B->icap ? B->icap * 2 : 1024; uint16_t *nip = realloc(B->ix, (size_t)nc * 2); if (!nip) { g_bake_oom = 1; return; } B->ix = nip; B->icap = nc; }
    B->ix[B->ni++] = (uint16_t)i;
}
static int chunk_slow(const Chunk *c) { return c->tex >= 0 && ((texHasA && texHasA[c->tex]) || texAff[c->tex] > 0.0f); }      // opaque_fast: needs the full shader
static int chunk_cmp(const void *a, const void *b) { int sa = chunk_slow((const Chunk *)a), sb = chunk_slow((const Chunk *)b); if (sa != sb) return sa - sb; if (((const Chunk *)a)->tex != ((const Chunk *)b)->tex) return ((const Chunk *)a)->tex - ((const Chunk *)b)->tex; return (int)((const Chunk *)a)->clamp - (int)((const Chunk *)b)->clamp; }
static void bake_static(void) {
    g_roofz = -1.0e9f; g_roofg_ok = 0; for (int i_ = 0; i_ < 26; i_++) for (int j_ = 0; j_ < 20; j_++) g_roofg[i_][j_] = -1.0e9f; batched = 1; g_bake_oom = 0; heap_log("bake start");
    { g_nudge = 0.0f; { FILE *nf2_ = fopen("ux0:data/bbpsx/nudge.txt", "r"); if (nf2_) { float mm_ = 0.0f; if (fscanf(nf2_, "%f", &mm_) == 1 && fabsf(mm_) <= 20.0f) g_nudge = mm_ * 0.001f; fclose(nf2_); } } g_grow = 0.005f; FILE *gf_ = fopen("ux0:data/bbpsx/grow.txt", "r"); if (gf_) { float mm_ = 5.0f; if (fscanf(gf_, "%f", &mm_) == 1) g_grow = mm_ * 0.001f; fclose(gf_); } if (g_grow < 0.0f) g_grow = 0.0f; if (g_grow > 0.05f) g_grow = 0.05f; }      // crack_grow
    free(instDyn); instDyn = calloc(nInst ? nInst : 1, 1);
    if (!instDyn) return;
    for (int i = 0; i < nDoors; i++) for (int l = 0; l < doors_[i].nl && l < 4; l++) if (doors_[i].lf[l].inst < nInst) instDyn[doors_[i].lf[l].inst] = 1;
    for (int i = 0; i < nElv; i++) for (int k = 0; k < elvs[i].np && k < 4; k++) if (elvs[i].p[k].inst < nInst) instDyn[elvs[i].p[k].inst] = 1;
    for (int i = 0; i < g_nwch; i++) if (g_wch[i] >= 0 && g_wch[i] < nInst) instDyn[g_wch[i]] = 1;
    for (int i = 0; i < nLads; i++) for (int k = 0; k < lad_nmv[i]; k++) if (lad_mv[i][k] < (int)nInst) instDyn[lad_mv[i][k]] = 1;      // lever_slide
    for (int i = 0; i < nPtc; i++) for (int k = 0; k < ptcs[i].np; k++) if (ptcs[i].inst[k] < nInst) instDyn[ptcs[i].inst[k]] = 1;      // ptc_lift
    for (int i = 0; i < g_nbrk; i++) if (g_brk[i].inst < (int)nInst) instDyn[g_brk[i].inst] = g_brk[i].broken ? 2 : 3;      // breakables: drawn one by one so a broken one can disappear
    for (int k = 0; k < g_noe; k++) if ((g_oe[k].k == 'D' || g_oe[k].k == 'X') && g_oe[k].inst < (int)nInst) instDyn[g_oe[k].inst] = 2;      // obj_editor: deleted
    if (g_oe_on && g_oe_sel >= 0 && g_oe_sel < (int)nInst && !instDyn[g_oe_sel]) instDyn[g_oe_sel] = 1;      // obj_editor: the picked object is drawn on its own while you move it
    nBld = 0; memset(bhash, 0, sizeof bhash); g_nlpan = 0;
    uint32_t nstat = 0;
    {      // nocol_inst: pieces you can see but walk through. Built in: the two basement pieces 97 and 98 (picked with the map editor at -7.1 16.8 / -4.8 16.6); more: ux0:data/bbpsx/nocol_<map>.txt, one piece number per line (the number the map editor logs as "tex pick: piece N")
        static const struct { const char *map; int inst; } NC_[] = { { "de_basement", 97 }, { "de_basement", 98 } };
        int list_[64], nl_ = 0; for (unsigned q = 0; q < sizeof NC_ / sizeof *NC_; q++) if (!strcasecmp(NC_[q].map, cur_map) && nl_ < 64) list_[nl_++] = NC_[q].inst;
        { char fp_[120]; snprintf(fp_, sizeof fp_, "ux0:data/bbpsx/nocol_%s.txt", cur_map); FILE *nf_ = fopen(fp_, "r"); if (nf_) { int v_; while (nl_ < 64 && fscanf(nf_, "%d", &v_) == 1) list_[nl_++] = v_; fclose(nf_); } }
        for (int q = 0; q < nl_; q++) if (list_[q] >= 0 && list_[q] < (int)nInst) { const Drawable *dd_ = &draws[insts[list_[q]].draw]; for (uint16_t p_ = 0; p_ < dd_->nparts; p_++) { const Geom *gg_ = &geoms[dd_->parts[p_].geom]; if (gg_->cv && gg_->ci) del_part_collision(insts[list_[q]].m, gg_); } }
    }
    for (uint32_t i = 0; i < nInst; i++) {
        if (instDyn[i]) continue;
        const float *m = insts[i].m; const Drawable *d = &draws[insts[i].draw];
        float s0 = m[0]*m[0] + m[1]*m[1] + m[2]*m[2], s1 = m[4]*m[4] + m[5]*m[5] + m[6]*m[6], s2 = m[8]*m[8] + m[9]*m[9] + m[10]*m[10];
        float sc = sqrtf(s0 > s1 ? (s0 > s2 ? s0 : s2) : (s1 > s2 ? s1 : s2));
        float cx = m[0]*d->bc[0] + m[4]*d->bc[1] + m[8]*d->bc[2] + m[12], cy = m[1]*d->bc[0] + m[5]*d->bc[1] + m[9]*d->bc[2] + m[13], cz = m[2]*d->bc[0] + m[6]*d->bc[1] + m[10]*d->bc[2] + m[14];
        int big = d->br * sc > 3.0f;
        nstat++;
        for (uint16_t p = 0; p < d->nparts; p++) {
            const Part *pt = &d->parts[p]; const Geom *g = &geoms[pt->geom];
            if (!g->cv || !g->ci) continue;
            if (pt->tex == NO_TEX) {      // lamp_panel: an untextured thin quad draws plain white. Upright = a lamp / window glow plane -> soft orange glow; lying down = ground fog sheet -> just hidden
                float ex[3] = { g->mx[0] - g->mn[0], g->mx[1] - g->mn[1], g->mx[2] - g->mn[2] }; int a = -1;
                for (int k = 0; k < 3; k++) if (ex[k] < 0.05f && ex[(k + 1) % 3] > 1.5f + ex[k] && ex[(k + 2) % 3] > 1.5f) a = k;
                if (a >= 0) {
                    float nz = m[a * 4 + 2], nl = sqrtf(m[a * 4] * m[a * 4] + m[a * 4 + 1] * m[a * 4 + 1] + nz * nz); if (nl > 1e-6f) nz /= nl;
                    if (fabsf(nz) < 0.7f && sc >= 0.5f) {      // a full-size upright panel = a trigger volume (a window's talk zone): never drawn, no glow, and the player must not bump into it
                        for (uint32_t tt_ = 0; tt_ + 2 < g->nidx; tt_ += 3) {
                            float P_[9]; for (int k = 0; k < 3; k++) { const float *q_ = g->cv + (size_t)g->ci[tt_ + k] * 5; P_[k*3] = m[0]*q_[0] + m[4]*q_[1] + m[8]*q_[2] + m[12]; P_[k*3+1] = m[1]*q_[0] + m[5]*q_[1] + m[9]*q_[2] + m[13]; P_[k*3+2] = m[2]*q_[0] + m[6]*q_[1] + m[10]*q_[2] + m[14]; }
                            for (int w2_ = 0; w2_ < world.ntris; w2_++) { float *v_ = world.tris[w2_].v; if (fabsf(P_[0] - v_[0]) > 0.01f || fabsf(P_[1] - v_[1]) > 0.01f || fabsf(P_[2] - v_[2]) > 0.01f) continue; float d_ = 0; for (int k = 3; k < 9; k++) d_ += fabsf(P_[k] - v_[k]); if (d_ > 0.03f) continue;
                                v_[0] = 0; v_[1] = 0; v_[2] = -9999; v_[3] = 0.01f; v_[4] = 0; v_[5] = -9999; v_[6] = 0; v_[7] = 0.01f; v_[8] = -9999; }      // trig_nocol: that panel's own collision triangles go
                        }
                    }
                    if (fabsf(nz) < 0.7f && g_nlpan < LPAN_MAX) {
                        float w = 0.5f * (ex[(a + 1) % 3] * sqrtf(m[((a + 1) % 3) * 4] * m[((a + 1) % 3) * 4] + m[((a + 1) % 3) * 4 + 1] * m[((a + 1) % 3) * 4 + 1] + m[((a + 1) % 3) * 4 + 2] * m[((a + 1) % 3) * 4 + 2]));
                        float r = w * 0.7f; if (r < 1.8f) r = 1.8f; if (r > 4.0f) r = 4.0f; if (sc >= 0.5f) { r = w * 0.65f; if (r < 1.9f) r = 1.9f; if (r > 3.6f) r = 3.6f; }      // window panels (full size) get the bigger, brighter halo; the small lamp spots keep the first one
                        int dup = 0; for (int q2 = 0; q2 < g_nlpan; q2++) if (fabsf(g_lpan[q2][0] - cx) + fabsf(g_lpan[q2][1] - cy) + fabsf(g_lpan[q2][2] - cz) < 0.9f) dup = 1;
                        if (!dup) { g_lpan[g_nlpan][0] = cx; g_lpan[g_nlpan][1] = cy; g_lpan[g_nlpan][2] = cz; g_lpan[g_nlpan][3] = r; g_lpan[g_nlpan][4] = sc >= 0.5f ? 1.0f : 0.0f; { float nx_ = m[a * 4], ny_ = m[a * 4 + 1], nl2_ = sqrtf(nx_ * nx_ + ny_ * ny_); if (nl2_ > 1e-4f) { nx_ /= nl2_; ny_ /= nl2_; } else { nx_ = 1.0f; ny_ = 0.0f; } g_lpan[g_nlpan][5] = nx_; g_lpan[g_nlpan][6] = ny_; } g_nlpan++; }
                    }
                    continue;
                }
            }
            int ptx_ = part_tex(i, p, pt); if (ptx_ == DEL_TEX) { del_part_collision(m, g); continue; }      // map_delete
            int tex = ptx_ == NO_TEX ? -1 : ptx_;
            if (g_nowrap_fix < 0) { g_nowrap_fix = file_exists_("ux0:data/bbpsx/nowrapfix.txt") ? 0 : 1; maplog("wrap_fix: %s%s", g_nowrap_fix ? "on" : "off (nowrapfix.txt)", ""); }
            g_bld_clamp = 0;
            if (g_nowrap_fix && tex >= 0 && !texPan[tex] && texAff[tex] <= 0.0f) {      // wrap_fix: a piece whose texture coordinates stay inside 0..1 shows the texture once: clamp it
                Geom *gm_ = (Geom *)g;
                if (!gm_->uvu) { int in_ = gm_->nv > 0 ? 1 : 0; for (uint32_t v_ = 0; v_ < gm_->nv && in_; v_++) { float u_ = gm_->cv[(size_t)v_ * 5 + 3], w_ = gm_->cv[(size_t)v_ * 5 + 4]; if (u_ < -0.002f || u_ > 1.002f || w_ < -0.002f || w_ > 1.002f) in_ = 0; } gm_->uvu = in_ ? 2 : 1; }
                g_bld_clamp = gm_->uvu == 2;
            }
            if (!big && g->nv < 20000 && !(g_grow > 0.0f && g->nidx > 30000)) {
                if (g_grow > 0.0f) {      // crack_grow: unshared, slightly grown triangles
                    Bld *B = bld_get((int)floorf(cx / BAKE_CELL), (int)floorf(cy / BAKE_CELL), (int)floorf(cz / BAKE_CELL), tex, g->nidx);
                    for (uint32_t t = 0; t + 2 < g->nidx; t += 3) bld_tri_w(B, m, g->cv + (size_t)g->ci[t] * 5, g->cv + (size_t)g->ci[t + 1] * 5, g->cv + (size_t)g->ci[t + 2] * 5);
                } else {
                Bld *B = bld_get((int)floorf(cx / BAKE_CELL), (int)floorf(cy / BAKE_CELL), (int)floorf(cz / BAKE_CELL), tex, g->nv);
                uint32_t base = B->nv;
                for (uint32_t v = 0; v < g->nv; v++) bld_vert(B, m, g->cv + (size_t)v * 5);
                for (uint32_t k = 0; k < g->nidx; k++) bld_idx(B, base + g->ci[k]);
                }
            } else {
                for (uint32_t t = 0; t + 2 < g->nidx; t += 3) {
                    float q[3][5]; float tx = 0, ty = 0, tz = 0;
                    for (int k = 0; k < 3; k++) {
                        const float *p5 = g->cv + (size_t)g->ci[t + k] * 5;
                        memcpy(q[k], p5, 20);
                        tx += m[0]*p5[0] + m[4]*p5[1] + m[8]*p5[2]  + m[12];
                        ty += m[1]*p5[0] + m[5]*p5[1] + m[9]*p5[2]  + m[13];
                        tz += m[2]*p5[0] + m[6]*p5[1] + m[10]*p5[2] + m[14];
                    }
                    Bld *B = bld_get((int)floorf(tx / 3.0f / BAKE_CELL), (int)floorf(ty / 3.0f / BAKE_CELL), (int)floorf(tz / 3.0f / BAKE_CELL), tex, 3);
                    if (g_grow > 0.0f) bld_tri_w(B, m, q[0], q[1], q[2]); else {
                    uint32_t base = B->nv;
                    for (int k = 0; k < 3; k++) bld_vert(B, m, q[k]);
                    bld_idx(B, base); bld_idx(B, base + 1); bld_idx(B, base + 2); }
                }
            }
        }
    }
    g_bld_clamp = 0;
    heap_log("bake merged"); if (g_bake_oom) maplog("bake: OUT OF MEMORY, the world is incomplete%s%s", "", "");
    TR("bake: instances merged"); chunks = calloc(nBld ? nBld : 1, sizeof(Chunk)); nChunks = 0;
    uint64_t bk_t0_ = sceKernelGetProcessTimeWide(); size_t bk_vb_ = 0, bk_ib_ = 0;
    for (int b = 0; b < nBld; b++) {
        Bld *B = &blds[b];
        if (B->ni && chunks) {
            Chunk *C = &chunks[nChunks++]; C->tex = B->tex; C->clamp = (uint8_t)B->clamp; C->nidx = B->ni;
            float mn[3] = { 1e30f, 1e30f, 1e30f }, mx[3] = { -1e30f, -1e30f, -1e30f };
            for (uint32_t v = 0; v < B->nv; v++) for (int k = 0; k < 3; k++) { float f = B->v[v * 5 + k]; if (f < mn[k]) mn[k] = f; if (f > mx[k]) mx[k] = f; }
            if (!strcasecmp(cur_map, "huntersdream")) for (uint32_t v = 0; v < B->nv; v++) { const float *p_ = B->v + v * 5; if (p_[0] > 10.0f && p_[0] < 30.0f && p_[1] > -34.0f && p_[1] < -8.0f && p_[2] < 40.0f) { int gx_ = (int)(p_[0] - 10.0f), gy_ = (int)(p_[1] + 34.0f); if (gx_ >= 0 && gx_ < 20 && gy_ >= 0 && gy_ < 26) { g_roofg_ok = 1; if (p_[2] > g_roofg[gy_][gx_]) g_roofg[gy_][gx_] = p_[2]; } if (p_[2] > g_roofz) { g_roofz = p_[2]; g_roofx = p_[0]; g_roofy = p_[1]; } } }
            for (int k = 0; k < 3; k++) C->bc[k] = 0.5f * (mn[k] + mx[k]);
            float dx = mx[0] - mn[0], dy = mx[1] - mn[1], dz = mx[2] - mn[2]; C->br = 0.5f * sqrtf(dx*dx + dy*dy + dz*dz) + 0.05f;
            glGenBuffers(1, &C->vbo); glBindBuffer(GL_ARRAY_BUFFER, C->vbo); glBufferData(GL_ARRAY_BUFFER, (size_t)B->nv * 20, B->v, GL_STATIC_DRAW); bk_vb_ += (size_t)B->nv * 20; bk_ib_ += (size_t)B->ni * 2;
            glGenBuffers(1, &C->ibo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, C->ibo); glBufferData(GL_ELEMENT_ARRAY_BUFFER, (size_t)B->ni * 2, B->ix, GL_STATIC_DRAW);
        }
        free(B->v); free(B->ix);
    }
    free(blds); blds = NULL; nBld = capBld = 0; TR("bake: buffers made");
    uint64_t bk_t1_ = sceKernelGetProcessTimeWide();
    if (nChunks > 1) qsort(chunks, nChunks, sizeof(Chunk), chunk_cmp);
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    { char bt_[160]; snprintf(bt_, sizeof bt_, "bake timing: %d chunks, buffers %u ms (%u KB vertices, %u KB indices), sort %u ms", nChunks, (unsigned)((bk_t1_ - bk_t0_) / 1000ull), (unsigned)(bk_vb_ / 1024), (unsigned)(bk_ib_ / 1024), (unsigned)((sceKernelGetProcessTimeWide() - bk_t1_) / 1000ull)); maplog("batch: %s%s", bt_, ""); }
    char cb[96]; snprintf(cb, sizeof cb, "baked %u static instances into %d chunks", nstat, nChunks); maplog("batch: %s%s", cb, "");
}
static void batch_free(void) {
    for (int i = 0; i < nChunks; i++) { glDeleteBuffers(1, &chunks[i].vbo); glDeleteBuffers(1, &chunks[i].ibo); }
    free(chunks); chunks = NULL; nChunks = 0; free(instDyn); instDyn = NULL; batched = 0;
}
