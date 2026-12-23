// fx/blood.c: blood drops and splatters
static void blood_clear(void) { memset(g_bl, 0, sizeof g_bl); memset(g_spl, 0, sizeof g_spl); memset(g_smk, 0, sizeof g_smk); g_spl_n = 0; }
static void blood_tex_init(void) {
    uint8_t d[8 * 8 * 4]; memset(d, 0, sizeof d);                       // droplet: a small round cut-out, bright at the middle
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        float dx = x - 3.5f, dy = y - 3.5f, r = sqrtf(dx * dx + dy * dy); uint8_t *p = d + (y * 8 + x) * 4;
        if (r < 3.6f) { p[0] = r < 1.8f ? 98 : 64; p[1] = 2; p[2] = 4; p[3] = 255; }
    }
    glGenTextures(1, &bloodDropTex); glBindTexture(GL_TEXTURE_2D, bloodDropTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, d);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    static uint8_t s[32 * 32 * 4]; memset(s, 0, sizeof s);              // splatter: a ragged pool with a few flicked-off spots, darker towards the rim
    uint32_t sv = rng_state; rng_state = 777u;
    float bx[9], by[9], br[9]; int nb = 0;
    bx[nb] = 16; by[nb] = 16; br[nb++] = 7.5f;
    for (int i = 0; i < 5; i++) { float a = frand() * 6.2832f, rr = 5.0f + frand() * 5.0f; bx[nb] = 16 + cosf(a) * rr; by[nb] = 16 + sinf(a) * rr; br[nb++] = 2.5f + frand() * 3.0f; }
    for (int i = 0; i < 3; i++) { float a = frand() * 6.2832f, rr = 11.0f + frand() * 3.0f; bx[nb] = 16 + cosf(a) * rr; by[nb] = 16 + sinf(a) * rr; br[nb++] = 1.2f + frand(); }
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
        float best = -9.0f;
        for (int i = 0; i < nb; i++) { float dx = x - bx[i], dy = y - by[i]; float v = br[i] - sqrtf(dx * dx + dy * dy); if (v > best) best = v; }
        if (best > 0.0f) { uint8_t *p = s + (y * 32 + x) * 4; float k = best > 2.5f ? 1.0f : best / 2.5f; p[0] = (uint8_t)(44 + 36 * k); p[1] = 1; p[2] = 3; p[3] = 255; }
    }
    rng_state = sv;
    glGenTextures(1, &bloodSplatTex); glBindTexture(GL_TEXTURE_2D, bloodSplatTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 32, 32, 0, GL_RGBA, GL_UNSIGNED_BYTE, s);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}
// a spray of n droplets from (x,y,z), thrown along (dx,dy) with speed spd
static void blood_burst(float x, float y, float z, float dx, float dy, int n, float spd) {
    float l = sqrtf(dx * dx + dy * dy); if (l > 1e-4f) { dx /= l; dy /= l; } else { dx = 0.0f; dy = 0.0f; }
    for (int k = 0; k < n; k++) {
        int i = -1; for (int j = 0; j < BL_MAX; j++) if (g_bl[j].life <= 0.0f) { i = j; break; }
        if (i < 0) return;
        BDrop *b = &g_bl[i]; float s = spd * (0.35f + frand() * 0.85f);
        b->x = x + (frand() - 0.5f) * 0.1f; b->y = y + (frand() - 0.5f) * 0.1f; b->z = z + (frand() - 0.5f) * 0.15f;
        b->vx = dx * s + (frand() - 0.5f) * spd * 0.7f; b->vy = dy * s + (frand() - 0.5f) * spd * 0.7f; b->vz = 0.6f + frand() * spd * 0.7f;
        b->life = 0.9f + frand() * 0.7f; b->size = 0.035f + frand() * 0.06f;
    }
}
static void blood_splat(float x, float y, float z, float size) {
    BSplat *s = &g_spl[g_spl_n++ % SPL_MAX]; s->x = x; s->y = y; s->z = z + 0.02f; s->size = size; s->rot = frand() * 6.2832f; s->age = 0.0f; s->maxage = 40.0f;
}
static void blood_splat_long(float x, float y, float z, float size) { blood_splat(x, y, z, size); g_spl[(g_spl_n - 1) % SPL_MAX].maxage = 900.0f; }      // a puddle that stays (a boss's)
static void smoke_puff(float x, float y, float z, float size) {
    for (int i = 0; i < SMK_MAX; i++) if (g_smk[i].life <= 0.0f) { BSmoke *q = &g_smk[i]; q->x = x; q->y = y; q->z = z; q->vx = (frand() - 0.5f) * 0.5f; q->vy = (frand() - 0.5f) * 0.5f; q->vz = 0.5f + frand() * 0.9f; q->life = 1.2f + frand() * 1.0f; q->size = size * (0.7f + frand() * 0.6f); return; }
}
static void blood_update(float dt) {
    for (int i = 0; i < STAIN_MAX; i++) if (g_stain[i].life > 0.0f) { g_stain[i].age += dt; if (g_stain[i].age >= g_stain[i].life) g_stain[i].life = 0.0f; }
    for (int i = 0; i < BL_MAX; i++) {
        BDrop *b = &g_bl[i]; if (b->life <= 0.0f) continue;
        b->life -= dt; b->vz -= 9.0f * dt; float dr = 1.0f - 0.8f * dt; b->vx *= dr; b->vy *= dr;
        b->x += b->vx * dt; b->y += b->vy * dt; b->z += b->vz * dt;
        float fz;
        if (b->vz < 0.0f && cw_floor(&world, b->x, b->y, b->z + 0.25f, &fz) && b->z <= fz + 0.02f) {
            if (frand() < 0.55f) blood_splat(b->x, b->y, fz, 0.10f + b->size * 3.2f + frand() * 0.1f);
            b->life = 0.0f;
        }
    }
    for (int i = 0; i < SPL_MAX; i++) if (g_spl[i].size > 0.0f) { g_spl[i].age += dt; if (g_spl[i].age > g_spl[i].maxage) g_spl[i].size = 0.0f; }
    for (int i = 0; i < SMK_MAX; i++) { BSmoke *q = &g_smk[i]; if (q->life <= 0.0f) continue; q->life -= dt; q->x += q->vx * dt; q->y += q->vy * dt; q->z += q->vz * dt; q->vz *= 1.0f - 0.5f * dt; q->size += 0.5f * dt; }
}
// an explosion of droplets in every direction (bias = how much of it goes away from the attacker, 0..1)
static void blood_explode(float x, float y, float z, float fromx, float fromy, int n, float spd, float bias) {
    float dx = x - fromx, dy = y - fromy, l = sqrtf(dx * dx + dy * dy); if (l > 1e-4f) { dx /= l; dy /= l; } else { dx = dy = 0.0f; bias = 0.0f; }
    for (int k = 0; k < n; k++) {
        int i = -1; for (int j = 0; j < BL_MAX; j++) if (g_bl[j].life <= 0.0f) { i = j; break; }
        if (i < 0) return;
        BDrop *b = &g_bl[i]; float a = frand() * 6.2832f, up = frand() * 1.6f - 0.35f, hz = sqrtf(1.0f - (up > 1.0f ? 1.0f : up * up) * 0.55f), s = spd * (0.25f + frand() * 0.95f);
        b->x = x + (frand() - 0.5f) * 0.12f; b->y = y + (frand() - 0.5f) * 0.12f; b->z = z + (frand() - 0.5f) * 0.2f;
        b->vx = (cosf(a) * hz + dx * bias) * s; b->vy = (sinf(a) * hz + dy * bias) * s; b->vz = 1.0f + up * spd * 0.55f;
        b->life = 0.8f + frand() * 0.9f; b->size = 0.04f + frand() * 0.085f;
    }
}
// hit effects. from = who dealt it. A pistol shot sprays forward; everything else bursts open in all directions
static void blood_hit(float x, float y, float z, float fromx, float fromy, float dmg, float scale) {
    if (g_blood_gun) { int n = (int)((6.0f + dmg * 0.22f) * scale); if (n > 40) n = 40; blood_burst(x, y, z, x - fromx, y - fromy, n, 2.6f + dmg * 0.02f); return; }
    int n = (int)((16.0f + dmg * 0.45f) * scale); if (n > 90) n = 90;
    blood_explode(x, y, z, fromx, fromy, n, 3.4f + dmg * 0.025f, 0.45f);
    if (dmg >= 40.0f) blood_explode(x, y, z, fromx, fromy, (int)(14 * scale), 2.0f, 0.0f);
}
// the visceral: a burst of blood, big pools around him and a fountain for a second or so
static void blood_visc(const Enemy *e, float fromx, float fromy) {
    stain_add(32, 0.3f, 1.45f);      // a visceral soaks him: a lot more blood on his clothes
    float cz = e->p.z + (e->zlo + e->zhi) * 0.5f;
    blood_explode(e->p.x, e->p.y, cz, fromx, fromy, 110, 5.2f, 0.5f);
    for (int k = 0; k < 8; k++) { float a = frand() * 6.2832f, r = 0.2f + frand() * 1.1f; blood_splat(e->p.x + cosf(a) * r, e->p.y + sinf(a) * r, e->p.z, 0.45f + frand() * 0.55f); }
    snd_play_at(S_VISC, e->p.x, e->p.y, 1.0f);
    g_gush_idx = (int)(e - ENS); g_gush_t = 1.3f; g_shake = 1.0f; g_vshake = 1;
}
/* amyg_blood: the Amygdala's own visceral blood: patches stuck to triangles of his model (they move with his animation), growing at random through the fight; cleared when the fight is reset (you die) */
typedef struct { uint16_t v[3]; float b0, b1, size, rot, age; } AStain;
#define AST_MAX 90
static AStain g_ast[AST_MAX]; static int g_ast_n, g_ast_want, g_ast_nv; static float g_ast_h; static GLuint astTex;
#define AMG_BLOOD 0      /* amyg_blood: 1 = the added blood on the Amygdala (patches, back sprays, stump drips); 0 = off (asked for: it looked out of place) */
static void ast_reset(void) { g_ast_n = 0; g_ast_want = 0; g_ast_nv = 0; }
static void ast_place(AStain *q) {      /* ECUR is the boss, CUR its model */
    for (int tries = 0; tries < 80; tries++) {
        uint32_t si = (uint32_t)(frand() * H.nS); if (si >= H.nS) si = H.nS - 1;
        if (H.sec[si].flag != 0 || H.sec[si].count < 3) continue;
        uint32_t nt = H.sec[si].count / 3, ti = (uint32_t)(frand() * nt); if (ti >= nt) ti = nt - 1;
        const uint16_t *ix = H.idx + H.sec[si].start + ti * 3;
        q->v[0] = ix[0]; q->v[1] = ix[1]; q->v[2] = ix[2]; q->b0 = frand() * 0.7f; q->b1 = frand() * (1.0f - q->b0);
        q->size = g_ast_h * (0.035f + frand() * 0.06f); q->rot = frand() * 6.2832f; q->age = 0.0f; return;
    }
    q->v[0] = q->v[1] = q->v[2] = 0; q->size = 0.0f;
}
static void ast_draw(const PS1Shader *sh, const float *pv, float x, float y, float z, float face, float cut) {
    if (!H.skinned || !H.nS) return;
    if (g_ast_nv != (int)H.nV) {      /* a new model (the arms came off): measure it and put the same number of patches on it again */
        float zlo_ = 1e9f, zhi_ = -1e9f; for (uint32_t i = 0; i < H.nV; i++) { float zz = H.skinned[i * 5 + 2]; if (zz < zlo_) zlo_ = zz; if (zz > zhi_) zhi_ = zz; }
        g_ast_h = zhi_ - zlo_; if (g_ast_h < 0.5f || g_ast_h > 40.0f) g_ast_h = 3.0f; g_ast_nv = (int)H.nV; for (int i = 0; i < g_ast_n; i++) ast_place(&g_ast[i]);
    }
    while (g_ast_want > 0) { g_ast_want--; if (g_ast_n < AST_MAX) ast_place(&g_ast[g_ast_n++]); else ast_place(&g_ast[(int)(frand() * AST_MAX) % AST_MAX]); }
    if (!g_ast_n) return;
    if (!astTex) { uint8_t d[16 * 16 * 4]; memset(d, 0, sizeof d); uint32_t sv_ = rng_state; rng_state = 4711u;
        for (int yy = 0; yy < 16; yy++) for (int xx = 0; xx < 16; xx++) { float dx = xx - 7.5f, dy = yy - 7.5f, r = sqrtf(dx * dx + dy * dy); if (r < 6.5f + (frand() - 0.5f) * 3.0f) { uint8_t *p = d + (yy * 16 + xx) * 4; p[0] = 92; p[1] = 2; p[2] = 4; p[3] = 255; } }
        rng_state = sv_; glGenTextures(1, &astTex); tex_upload(astTex, 16, 16, d); }
    static float vb[AST_MAX * 6 * 5]; int nv = 0;
    for (int i = 0; i < g_ast_n; i++) {
        AStain *q = &g_ast[i]; if (q->size <= 0.0f) continue; q->age += 0.016f;
        const float *P0 = H.skinned + q->v[0] * 5, *P1 = H.skinned + q->v[1] * 5, *P2 = H.skinned + q->v[2] * 5;
        float b2 = 1.0f - q->b0 - q->b1, px = P0[0] * q->b0 + P1[0] * q->b1 + P2[0] * b2, py = P0[1] * q->b0 + P1[1] * q->b1 + P2[1] * b2, pz = P0[2] * q->b0 + P1[2] * q->b1 + P2[2] * b2;
        float ux = P1[0] - P0[0], uy = P1[1] - P0[1], uz = P1[2] - P0[2], vx = P2[0] - P0[0], vy = P2[1] - P0[1], vz = P2[2] - P0[2];
        float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx, nl = sqrtf(nx * nx + ny * ny + nz * nz), ul = sqrtf(ux * ux + uy * uy + uz * uz);
        if (nl < 1e-9f || ul < 1e-9f) continue;
        nx /= nl; ny /= nl; nz /= nl; ux /= ul; uy /= ul; uz /= ul;
        if (px * nx + py * ny < 0.0f) { nx = -nx; ny = -ny; nz = -nz; }
        float off = g_ast_h * 0.004f; px += nx * off; py += ny * off; pz += nz * off;
        float wx = ny * uz - nz * uy, wy = nz * ux - nx * uz, wz = nx * uy - ny * ux, c_ = cosf(q->rot), s_ = sinf(q->rot);
        float ax = ux * c_ + wx * s_, ay = uy * c_ + wy * s_, az = uz * c_ + wz * s_, bx = -ux * s_ + wx * c_, by = -uy * s_ + wy * c_, bz = -uz * s_ + wz * c_;
        float sz = q->size * (q->age < 0.4f ? 0.4f + q->age * 1.5f : 1.0f);
        float C[4][5] = { { px - ax * sz - bx * sz, py - ay * sz - by * sz, pz - az * sz - bz * sz, 0, 0 }, { px + ax * sz - bx * sz, py + ay * sz - by * sz, pz + az * sz - bz * sz, 1, 0 },
                          { px + ax * sz + bx * sz, py + ay * sz + by * sz, pz + az * sz + bz * sz, 1, 1 }, { px - ax * sz + bx * sz, py - ay * sz + by * sz, pz - az * sz + bz * sz, 0, 1 } };
        static const int T[6] = { 0, 1, 2, 0, 2, 3 };
        for (int t = 0; t < 6; t++) memcpy(vb + (nv++) * 5, C[T[t]], 5 * sizeof(float));
    }
    if (!nv) return;
    float c = cosf(face), sn = sinf(face), model[16] = { c, sn, 0, 0, -sn, c, 0, 0, 0, 0, 1, 0, x, y, z, 1 }, wvp[16];
    mat_mul(wvp, pv, model); glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wvp); glUniform2f(sh->uvOffset, 0.0f, 0.0f); glUniform1f(sh->affineAmt, 0.0f); glUniform1f(sh->alphaCut, 0.33f);
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, vb); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (const char *)vb + 12);
    glBindTexture(GL_TEXTURE_2D, astTex);
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(0.0f, -6.0f);
    glDrawArrays(GL_TRIANGLES, 0, nv);
    glDisable(GL_POLYGON_OFFSET_FILL); glUniform1f(sh->alphaCut, cut);
}
static void blood_gush_update(float dt) {
    if (g_vshake) {                                                  // the screen keeps shaking until all of the visceral's blood has landed
        int n = 0; for (int i = 0; i < BL_MAX; i++) if (g_bl[i].life > 0.0f) n++;
        if (g_gush_t <= 0.0f && n == 0) g_vshake = 0;
        else { float f = (g_gush_t > 0.0f ? g_gush_t / 1.3f : 0.0f) + n / 150.0f; if (f > 1.0f) f = 1.0f; float v = 0.3f + 0.7f * f; if (g_shake < v) g_shake = v; }
    }
    if (g_gush_t <= 0.0f || g_gush_idx < 0) return;
    g_gush_t -= dt; const Enemy *e = &ENS[g_gush_idx]; float k = g_gush_t / 1.3f; int n = (int)(1 + 6 * k + frand());
    blood_explode(e->p.x, e->p.y, e->p.z + (e->zlo + e->zhi) * 0.55f, e->p.x, e->p.y, n, 2.2f + 2.5f * k, 0.0f);
}
static void blood_draw(const PS1Shader *sh, const float *pv, float fx, float fy) {
    if (!bloodDropTex) blood_tex_init();
    if (!lampVbo) lamp_init();
    float wvp[16], m[16];
    glUniform2f(sh->uvOffset, 0.0f, 0.0f); glUniform1f(sh->affineAmt, 0.0f);
    glBindBuffer(GL_ARRAY_BUFFER, lampVbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
    glBindTexture(GL_TEXTURE_2D, bloodSplatTex);
    for (int i = 0; i < SPL_MAX; i++) {                                 // flat on the floor: the quad's width along (cos,sin), its height along (-sin,cos)
        const BSplat *s = &g_spl[i]; if (s->size <= 0.0f) continue;
        float k = s->age > s->maxage - 6.0f ? (s->maxage - s->age) / 6.0f : 1.0f, sz = s->size * (s->age < 0.25f ? 0.4f + s->age * 2.4f : 1.0f) * k, c = cosf(s->rot), sn = sinf(s->rot);
        memset(m, 0, sizeof m); m[0] = c * sz; m[1] = sn * sz; m[5] = 1.0f; m[8] = -sn * sz; m[9] = c * sz; m[12] = s->x; m[13] = s->y; m[14] = s->z; m[15] = 1.0f;
        mat_mul(wvp, pv, m); glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6);
    }
    glBindTexture(GL_TEXTURE_2D, bloodDropTex);
    for (int i = 0; i < BL_MAX; i++) {
        const BDrop *b = &g_bl[i]; if (b->life <= 0.0f) continue;
        lamp_matrix(m, b->x, b->y, b->z, b->size, b->size, fx, fy); mat_mul(wvp, pv, m);
        glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6);
    }
    if (!smokeTex) {                                                     // smoke: a dithered grey cut-out (the PS1 way of doing a soft cloud)
        static uint8_t px[16 * 16 * 4]; memset(px, 0, sizeof px); uint32_t r = 424242u;
        for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
            float dx = x - 7.5f, dy = y - 7.5f, d = sqrtf(dx * dx + dy * dy) / 7.5f; r = r * 1664525u + 1013904223u; uint8_t *p = px + (y * 16 + x) * 4;
            if (d < 1.0f && (int)(r >> 24) < (int)((1.0f - d) * 420.0f)) { p[0] = 120; p[1] = 116; p[2] = 128; p[3] = 255; }
        }
        glGenTextures(1, &smokeTex); glBindTexture(GL_TEXTURE_2D, smokeTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 16, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    glBindTexture(GL_TEXTURE_2D, smokeTex);
    for (int i = 0; i < SMK_MAX; i++) {
        const BSmoke *q = &g_smk[i]; if (q->life <= 0.0f) continue;
        lamp_matrix(m, q->x, q->y, q->z, q->size, q->size, fx, fy); mat_mul(wvp, pv, m);
        glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6);
    }
}

static void stain_draw_model(const PS1Shader *sh, const float *pv, float x, float y, float z, float face, float cut) {      // the blood on the Hunter, drawn on his own skinned triangles
    if (stain_off()) return;
    int any_ = 0; for (int i = 0; i < STAIN_MAX; i++) if (g_stain[i].life > 0.0f) { any_ = 1; break; }
    if (!any_ || !HUNT.ok || !HUNT.skinned) return;
    if (!stainTex) {
        uint8_t d[8 * 8 * 4]; memset(d, 0, sizeof d); uint32_t sv_ = rng_state; rng_state = 31337u;
        for (int yy = 0; yy < 8; yy++) for (int xx = 0; xx < 8; xx++) { float dx = xx - 3.5f, dy = yy - 3.5f, r = sqrtf(dx * dx + dy * dy); if (r < 3.0f + (frand() - 0.5f) * 1.6f) { uint8_t *p = d + (yy * 8 + xx) * 4; p[0] = 64; p[1] = 1; p[2] = 3; p[3] = 255; } }
        rng_state = sv_; glGenTextures(1, &stainTex); tex_upload(stainTex, 8, 8, d);
    }
    static float vb[STAIN_MAX * 6 * 5]; int nv = 0;
    for (int i = 0; i < STAIN_MAX; i++) {
        const Stain *q = &g_stain[i]; if (q->life <= 0.0f) continue;
        const float *P0 = HUNT.skinned + q->v[0] * 5, *P1 = HUNT.skinned + q->v[1] * 5, *P2 = HUNT.skinned + q->v[2] * 5;
        float px = P0[0] * q->b0 + P1[0] * q->b1 + P2[0] * (1.0f - q->b0 - q->b1), py = P0[1] * q->b0 + P1[1] * q->b1 + P2[1] * (1.0f - q->b0 - q->b1), pz = P0[2] * q->b0 + P1[2] * q->b1 + P2[2] * (1.0f - q->b0 - q->b1);
        float ux = P1[0] - P0[0], uy = P1[1] - P0[1], uz = P1[2] - P0[2], vx = P2[0] - P0[0], vy = P2[1] - P0[1], vz = P2[2] - P0[2];
        float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx, nl = sqrtf(nx * nx + ny * ny + nz * nz), ul = sqrtf(ux * ux + uy * uy + uz * uz);
        if (nl < 1e-9f || ul < 1e-9f) continue;
        nx /= nl; ny /= nl; nz /= nl; ux /= ul; uy /= ul; uz /= ul;
        if (px * nx + py * ny < 0.0f) { nx = -nx; ny = -ny; nz = -nz; }      // outward from the body's middle
        if ((g_att[1] == 3 || g_att[1] == 7) && px < -0.16f && pz > 0.3f && pz < 1.05f) continue;      // foreign_tail: also hides spots already placed there
        px += nx * 0.012f; py += ny * 0.012f; pz += nz * 0.012f;      // a hair above the cloth so it is never inside it
        float wx = ny * uz - nz * uy, wy = nz * ux - nx * uz, wz = nx * uy - ny * ux, c_ = cosf(q->rot), s_ = sinf(q->rot);
        float ax = ux * c_ + wx * s_, ay = uy * c_ + wy * s_, az = uz * c_ + wz * s_, bx = -ux * s_ + wx * c_, by = -uy * s_ + wy * c_, bz = -uz * s_ + wz * c_;
        float k = q->age > q->life - 4.0f ? (q->life - q->age) / 4.0f : 1.0f, sz = q->size * (k < 1.0f ? 0.4f + 0.6f * k : 1.0f) * (q->age < 0.3f ? 0.5f + q->age * 1.7f : 1.0f);
        float C[4][5] = { { px - ax * sz - bx * sz, py - ay * sz - by * sz, pz - az * sz - bz * sz, 0, 0 }, { px + ax * sz - bx * sz, py + ay * sz - by * sz, pz + az * sz - bz * sz, 1, 0 },
                          { px + ax * sz + bx * sz, py + ay * sz + by * sz, pz + az * sz + bz * sz, 1, 1 }, { px - ax * sz + bx * sz, py - ay * sz + by * sz, pz - az * sz + bz * sz, 0, 1 } };
        static const int T[6] = { 0, 1, 2, 0, 2, 3 };
        for (int t = 0; t < 6; t++) memcpy(vb + (nv++) * 5, C[T[t]], 5 * sizeof(float));
    }
    if (!nv) return;
    float c = cosf(face), sn = sinf(face), my_ = g_lefty ? -1.0f : 1.0f, model[16] = { c, sn, 0, 0, -sn * my_, c * my_, 0, 0, 0, 0, 1, 0, x, y, z, 1 }, wvp[16];
    mat_mul(wvp, pv, model); glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wvp); glUniform2f(sh->uvOffset, 0.0f, 0.0f); glUniform1f(sh->affineAmt, 0.0f); glUniform1f(sh->alphaCut, 0.33f);
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, vb); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (const char *)vb + 12);
    glBindTexture(GL_TEXTURE_2D, stainTex);
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(0.0f, -6.0f);
    glDrawArrays(GL_TRIANGLES, 0, nv);
    glDisable(GL_POLYGON_OFFSET_FILL); glUniform1f(sh->alphaCut, cut);
}

