// combat/breakables.c: barrels
// ---- breakables: the barrels the game's destructible blueprints place (BPC_Dest_Barrel / BPC_Dest_BarrelStack). convert_level.py writes breakables_<map>.txt (instance, collision triangles, box); a swing, a roll, a shot or a fire breaks them
static uint8_t *instDyn;      /* (declared again with the chunks below) */
typedef struct { int inst; uint32_t cs, cc; float cx, cy, z0, hx, hy, h; int broken; float *bk; int gid; int kind; } Brk;      // gid: pieces of one destructible blueprint (a barrel stack) share it and break together; -1 = on its own
#define BRK_MAX 256
static Brk g_brk[BRK_MAX]; static int g_nbrk;
typedef struct { float x, y, z, vx, vy, vz, life; } Deb;
#define DEB_MAX 72
static Deb g_deb[DEB_MAX]; static GLuint g_debTex;
static void brk_load(const char *name) {
    for (int i = 0; i < g_nbrk; i++) { free(g_brk[i].bk); g_brk[i].bk = NULL; }
    g_nbrk = 0; memset(g_deb, 0, sizeof g_deb);
    char p1[160], p2[160]; snprintf(p1, sizeof p1, "ux0:data/bbpsx/breakables_%s.txt", name); snprintf(p2, sizeof p2, "app0:breakables_%s.txt", name);
    FILE *f = fopen(p1, "r"); if (!f) f = fopen(p2, "r"); if (!f) return;
    char ln[200];
    while (g_nbrk < BRK_MAX && fgets(ln, sizeof ln, f)) {
        Brk b; memset(&b, 0, sizeof b); unsigned cs = 0, cc = 0;
        b.gid = -1; b.kind = 0; if (sscanf(ln, "%d %u %u %f %f %f %f %f %f %d %d", &b.inst, &cs, &cc, &b.cx, &b.cy, &b.z0, &b.hx, &b.hy, &b.h, &b.gid, &b.kind) < 9) continue;
        if (b.inst < 0 || b.inst >= (int)nInst) continue;
        b.cs = cs; b.cc = cc; if (b.hx < 0.2f) b.hx = 0.2f; if (b.hy < 0.2f) b.hy = 0.2f; if (b.h < 0.4f) b.h = 0.4f;
        g_brk[g_nbrk++] = b;
    }
    fclose(f); { char t_[64]; snprintf(t_, sizeof t_, "breakables %s: %d", name, g_nbrk); maplog("%s%s", t_, ""); }
}
static void brk_restore(void) {      // resting at a lantern or dying puts every broken barrel back (leaving and coming back reloads the map, which does the same)
    for (int i = 0; i < g_nbrk; i++) {
        Brk *b = &g_brk[i]; if (!b->broken) continue;
        if (b->bk) for (uint32_t t = 0; t < b->cc && b->cs + t < (uint32_t)world.ntris; t++) memcpy(world.tris[b->cs + t].v, b->bk + t * 9, 9 * sizeof(float));
        free(b->bk); b->bk = NULL; b->broken = 0; if (instDyn && b->inst < (int)nInst) instDyn[b->inst] = 3;
    }
}
static void brk_break(int i, float fx, float fy) {      // fx, fy: where the blow came from (the chips fly away from it)
    Brk *b = &g_brk[i]; if (b->broken) return; b->broken = 1;
    if (b->gid >= 0 && b->kind == 0) for (int j = 0; j < g_nbrk; j++) if (j != i && g_brk[j].gid == b->gid && g_brk[j].kind == b->kind && !g_brk[j].broken) brk_break(j, fx, fy);      // the rest of the stack goes with it
    if (instDyn && b->inst < (int)nInst) instDyn[b->inst] = 2;
    if (b->cc > 0) {      // its collision goes too: the triangles are moved far below the level (kept so they can be put back)
        b->bk = malloc((size_t)b->cc * 9 * sizeof(float));
        for (uint32_t t = 0; t < b->cc && b->cs + t < (uint32_t)world.ntris; t++) { float *v = world.tris[b->cs + t].v; if (b->bk) memcpy(b->bk + t * 9, v, 9 * sizeof(float)); v[0] = 0; v[1] = 0; v[2] = -9999; v[3] = 0.01f; v[4] = 0; v[5] = -9999; v[6] = 0; v[7] = 0.01f; v[8] = -9999; }
    }
    float dx = b->cx - fx, dy = b->cy - fy, dl = sqrtf(dx * dx + dy * dy); if (dl < 0.01f) { dx = 1.0f; dy = 0.0f; dl = 1.0f; } dx /= dl; dy /= dl;
    int made = 0; for (int i2 = 0; i2 < DEB_MAX && made < 28; i2++) if (g_deb[i2].life <= 0.0f) {
        Deb *d = &g_deb[i2]; d->x = b->cx + (frand() - 0.5f) * b->hx * 1.6f; d->y = b->cy + (frand() - 0.5f) * b->hy * 1.6f; d->z = b->z0 + frand() * b->h;
        float sp = 1.2f + frand() * 3.0f, a = (frand() - 0.5f) * 2.4f, c_ = cosf(a), s_ = sinf(a); d->vx = (dx * c_ - dy * s_) * sp; d->vy = (dx * s_ + dy * c_) * sp; d->vz = 1.0f + frand() * 3.2f; d->life = 0.8f + frand() * 0.9f; made++;
    }
    snd_play_at_p(S_STEP_WOOD, b->cx, b->cy, 1.6f, 0.55f); snd_play_at_p(S_STEP_WOOD, b->cx, b->cy, 1.2f, 0.85f);
    { char t_[96]; snprintf(t_, sizeof t_, "barrel broken at %.1f %.1f", b->cx, b->cy); maplog("%s%s", t_, ""); }
}
static int brk_in(const Brk *b, float x, float y, float z, float r) { return fabsf(x - b->cx) < b->hx + r && fabsf(y - b->cy) < b->hy + r && z > b->z0 - r && z < b->z0 + b->h + r; }
static void brk_point(float x, float y, float z, float r, float fx, float fy) { for (int i = 0; i < g_nbrk; i++) if (!g_brk[i].broken && g_brk[i].kind == 0 && brk_in(&g_brk[i], x, y, z, r)) brk_break(i, fx, fy); }
static int brk_block_ahead(float x, float y, float z, float face, float fx, float fy, int smash) {      // is a whole breakable within reach in front of this spot? smash = break it (and the rest of its stack)
    int hit = 0;
    for (int k = 0; k < 2; k++) {
        float d = 0.7f + 0.45f * (float)k, px = x + cosf(face) * d, py = y + sinf(face) * d;
        for (int i = 0; i < g_nbrk; i++) if (!g_brk[i].broken && g_brk[i].kind == 0 && brk_in(&g_brk[i], px, py, z + 0.5f, 0.3f)) { hit = 1; if (smash) brk_break(i, fx, fy); }
    }
    return hit;
}
static int brk_boss(float x, float y, float z, float r, float fx, float fy) { int best = -1; float bd = 1e9f; for (int i = 0; i < g_nbrk; i++) if (!g_brk[i].broken && (g_brk[i].kind == 1 || cb_map()) && brk_in(&g_brk[i], x, y, z, r)) { float d_ = (g_brk[i].cx - fx) * (g_brk[i].cx - fx) + (g_brk[i].cy - fy) * (g_brk[i].cy - fy); if (d_ < bd) { bd = d_; best = i; } } if (best < 0) return 0; brk_break(best, fx, fy); return 1; }      // only the nearest one      // tombstones: only the beast Gascoigne smashes them
static void brk_swing(const float *A, const float *B, float fx, float fy) { for (int k = 0; k <= 8; k++) { float t = (float)k / 8.0f; brk_point(A[0] + (B[0] - A[0]) * t, A[1] + (B[1] - A[1]) * t, A[2] + (B[2] - A[2]) * t, 0.18f, fx, fy); } }
static void brk_ray(float ox, float oy, float oz, float dx, float dy, float dz, float maxd) {      // a shot that hit no enemy breaks the first barrel in its way (a wall stops it)
    float o[3] = { ox, oy, oz }, d[3] = { dx, dy, dz }, th = maxd; if (cw_raycast(&world, o, d, maxd, &th)) maxd = th;
    for (float t = 0.3f; t < maxd; t += 0.25f) for (int i = 0; i < g_nbrk; i++) if (!g_brk[i].broken && g_brk[i].kind == 0 && brk_in(&g_brk[i], ox + dx * t, oy + dy * t, oz + dz * t, 0.05f)) { brk_break(i, ox, oy); return; }
}
static void brk_update(float dt) { for (int i = 0; i < DEB_MAX; i++) { Deb *d = &g_deb[i]; if (d->life <= 0.0f) continue; d->life -= dt; d->vz -= 9.8f * dt; d->x += d->vx * dt; d->y += d->vy * dt; d->z += d->vz * dt; } }
static void brk_draw(const PS1Shader *sh, const float *pv, float fx, float fy) {      // wood chips: small brown billboards
    int any = 0; for (int i = 0; i < DEB_MAX; i++) if (g_deb[i].life > 0.0f) { any = 1; break; } if (!any) return;
    if (!lampVbo) lamp_init();
    if (!g_debTex) { static uint8_t px_[2 * 2 * 4] = { 124, 86, 52, 255, 96, 64, 38, 255, 108, 74, 44, 255, 72, 50, 30, 255 }; glGenTextures(1, &g_debTex); tex_upload(g_debTex, 2, 2, px_); }
    glBindBuffer(GL_ARRAY_BUFFER, lampVbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
    glUniform2f(sh->uvOffset, 0.0f, 0.0f); glUniform1f(sh->affineAmt, 0.0f); glUniform1f(sh->alphaCut, 0.33f); glBindTexture(GL_TEXTURE_2D, g_debTex);
    for (int i = 0; i < DEB_MAX; i++) { const Deb *d = &g_deb[i]; if (d->life <= 0.0f) continue; float sz = 0.05f + 0.04f * (float)((i * 7) % 5) / 4.0f, lm[16], wv[16]; lamp_matrix(lm, d->x, d->y, d->z, sz, sz * 0.6f, fx, fy); mat_mul(wv, pv, lm); glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wv); glDrawArrays(GL_TRIANGLES, 0, 6); }
}
