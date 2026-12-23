// combat/throwables.c: pebbles and Molotovs
// ---- throwables: pebbles (lure creatures) and Molotov cocktails (a burst of fire and a burning patch on the ground)
typedef struct { float x, y, z, vx, vy, vz, age; int kind, on; } Thr;
#define THR_MAX 8
static Thr g_thr[THR_MAX];
typedef struct { float x, y, z, t, tick; } FPatch;
#define FPATCH_MAX 6
static FPatch g_fpatch[FPATCH_MAX];
static void thr_burn(float x, float y, float z, float r, float dmg, int direct, int dot) {      // hurts every creature standing within r of the fire (direct: that enemy index takes more)
    for (int i = 0; i < NUM_ENEMIES; i++) {
        Enemy *e = &ENS[i]; if (e->state == E_DEAD || EN_NPC(e->type)) continue;
        float ex = e->p.x - x, ey = e->p.y - y; if (ex * ex + ey * ey > r * r || fabsf(e->p.z - z) > 2.5f) continue;
        if (e->type == 13 && g_spd_have && rl_map() && !dot) { fire_hurt(e, e->hp_max * 40.0f, 0); continue; }      /* a Molotov kills a child of Rom outright, whichever way it faces */
        fire_hurt(e, i == direct ? dmg * 1.6f : dmg, dot);      /* molotov: one hit, no burning afterwards */
    }
    CUR = &HUNT; ECUR = &ENS[0];
}
static void thr_impact(int kind, float x, float y, float z, int he) {
    if (kind == 5) {      // throwing knife: 12 damage to what it strikes (it is spent either way)
        for (int k = 0; k < 3; k++) spark_spawn(x, y, z, 0.06f);
        if (he >= 0 && ENS[he].state != E_DEAD && !EN_NPC(ENS[he].type)) { ECUR = &ENS[he]; enemy_hurt(12.0f); if (EN.state == E_IDLE) EN.state = E_CHASE; CUR = &HUNT; ECUR = &ENS[0]; }
        snd_play_at(S_HIT, x, y, 0.5f); maplog("throwing knife landed%s%s", "", ""); return;
    }
    if (kind == 4) { for (int k = 0; k < 3; k++) spark_spawn(x, y, z, 0.05f); return; }      // a tracer ends in a few sparks
    if (kind == 6) {      /* moonlight_sword: the wave bursts on what it meets (most of a two-handed swing's damage, arcane, and it knocks small creatures back) */
        for (int k = 0; k < 14; k++) spark_spawn(x + (frand() - 0.5f) * 0.8f, y + (frand() - 0.5f) * 0.8f, z + (frand() - 0.5f) * 0.6f, 0.14f); glow_add_c(x, y, z, 2.2f, 1);
        if (he >= 0 && ENS[he].state != E_DEAD && !EN_NPC(ENS[he].type)) {
            ECUR = &ENS[he]; g_blood_gun = 1; enemy_hurt((g_ml_dmg > 1.0f ? g_ml_dmg : 25.0f) * g_amul); g_blood_gun = 0;
            if (EN.state != E_DEAD && (EN.type == 1 || EN.type == 2 || EN.type == 6 || (EN.type >= 12 && EN.type <= 14))) enemy_stagger();
            if (EN.state == E_IDLE) EN.state = E_CHASE;
            CUR = &HUNT; ECUR = &ENS[0];
        }
        snd_play_at_p(S_HIT, x, y, 0.7f, 1.35f); snd_play_at_p(S_W_TONI_ACT, x, y, 0.5f, 1.8f); return;
    }
    if (kind == 3) {      // blacksky eye: arcane damage with no fall-off, staggers small beasts and dogs, makes no noise (only the creature it hits notices)
        for (int k = 0; k < 8; k++) spark_spawn(x, y, z, 0.12f); glow_add_c(x, y, z, 1.4f, 1);
        if (he >= 0 && ENS[he].state != E_DEAD && !EN_NPC(ENS[he].type)) {
            ECUR = &ENS[he]; g_blood_gun = 1; enemy_hurt(30.0f * g_amul); g_blood_gun = 0;
            if (EN.state != E_DEAD && (EN.type == 1 || EN.type == 2 || EN.type == 6 || (EN.type >= 12 && EN.type <= 14))) enemy_stagger();
            if (EN.state == E_IDLE) EN.state = E_CHASE;
            CUR = &HUNT; ECUR = &ENS[0];
        }
        snd_play_at(S_W_TONI_ACT, x, y, 0.4f); maplog("blacksky eye hit%s%s", "", ""); return;
    }
    if (kind == 1) {      // pebble: it clacks and nearby creatures come to look
        g_lure_x = x; g_lure_y = y; g_lure_z = z; g_lure_t = 6.0f; snd_play_at(S_STEP_WOOD, x, y, 1.0f);
        for (int k = 0; k < 4; k++) spark_spawn(x, y, z + 0.05f, 0.05f);
        if (he >= 0 && ENS[he].state == E_IDLE && !EN_NPC(ENS[he].type)) ENS[he].state = E_CHASE;      // a hit startles it
        maplog("pebble landed%s%s", "", "");
    } else {              // molotov: a burst, then a patch of fire for a few seconds
        snd_play_at(S_W_FLAME_START, x, y, 1.0f);
        int s = 0; for (int i = 0; i < FPATCH_MAX; i++) { if (g_fpatch[i].t <= 0.0f) { s = i; break; } if (g_fpatch[i].t < g_fpatch[s].t) s = i; }
        g_fpatch[s].x = x; g_fpatch[s].y = y; g_fpatch[s].z = z; g_fpatch[s].t = 5.0f; g_fpatch[s].tick = 0.0f;
        thr_burn(x, y, z, 1.9f, 38.0f, he, 0); brk_point(x, y, z, 1.6f, x, y);      // a Molotov smashes barrels around it
        for (int k = 0; k < 4; k++) fire_spawn(x + (frand() - 0.5f) * 1.2f, y + (frand() - 0.5f) * 1.2f, z + 0.05f, 0.5f + frand() * 0.4f);
        for (int k = 0; k < 50; k++) ember_spawn(x + (frand() - 0.5f) * 1.8f, y + (frand() - 0.5f) * 1.8f, z + 0.1f + frand() * 0.8f, 0.12f);      // impact_max_embers: a big shower fills the particle pool      // molotov_embers
        glow_add(x, y, z + 0.5f, 1.5f);
        maplog("molotov burst%s%s", "", "");
    }
}
static void thr_launch(int kind, const Player *pl, float face, int lk) {
    int s = -1; for (int i = 0; i < THR_MAX; i++) if (!g_thr[i].on) { s = i; break; } if (s < 0) return;
    Thr *t = &g_thr[s]; float cf = cosf(face), sf = sinf(face);
    t->x = pl->x + cf * 0.35f; t->y = pl->y + sf * 0.35f; t->z = pl->z + 1.5f; t->kind = kind; t->on = 1; t->age = 0.0f;
    float hvx = cf * 10.0f, hvy = sf * 10.0f, vz = 3.2f;
    if (lk >= 0 && lk < NUM_ENEMIES && ENS[lk].state != E_DEAD) {      // locked on: the throw is aimed at that creature
        float ex = ENS[lk].p.x - t->x, ey = ENS[lk].p.y - t->y, d = sqrtf(ex * ex + ey * ey);
        if (d > 0.5f) { float T = d / 12.0f; if (T < 0.25f) T = 0.25f; if (T > 0.9f) T = 0.9f; hvx = ex / T; hvy = ey / T; vz = (ENS[lk].p.z + ENS[lk].cz - t->z + 0.5f * 9.8f * T * T) / T; }
    }
    if (kind == 3 || kind == 4 || kind == 5 || kind == 6) { float sp_ = kind == 4 ? 90.0f : (kind == 5 ? 30.0f : (kind == 6 ? 24.0f : 40.0f)); hvx = cf * sp_; hvy = sf * sp_; vz = 0.0f; t->z = pl->z + (kind == 6 ? 1.1f : 1.3f);      // 3: blacksky bolt; 4: a gun's tracer (looks only)      // blacksky_eye: a straight, fast bolt
        if (lk >= 0 && lk < NUM_ENEMIES && ENS[lk].state != E_DEAD) { float ex = ENS[lk].p.x - t->x, ey = ENS[lk].p.y - t->y, ez = ENS[lk].p.z + ENS[lk].cz - t->z, d = sqrtf(ex * ex + ey * ey); if (d > 0.5f) { hvx = ex / d * sp_; hvy = ey / d * sp_; vz = ez / d * sp_; } } }
    t->vx = hvx; t->vy = hvy; t->vz = vz;
}
static void burn_update(float dt) {      // burning creatures: embers and flames come off them, they glow, and the fire eats at them every half second
    for (int i = 0; i < NUM_ENEMIES; i++) {
        Enemy *e = &ENS[i]; if (e->burn_t <= 0.0f) continue;
        if (e->state == E_DEAD || EN_NPC(e->type)) { e->burn_t = 0.0f; continue; }
        e->burn_t -= dt;
        float bz = e->p.z + e->cz * (0.4f + frand() * 1.3f);
        if (frand() < 5.0f * dt) ember_spawn(e->p.x + (frand() - 0.5f) * 0.6f, e->p.y + (frand() - 0.5f) * 0.6f, bz, 0.1f);
        if (frand() < 2.0f * dt) fire_spawn_short(e->p.x + (frand() - 0.5f) * 0.5f, e->p.y + (frand() - 0.5f) * 0.5f, bz, 0.3f);
        { float fade_ = e->burn_t < 0.6f ? e->burn_t / 0.6f : 1.0f; if (fade_ > 0.0f) glow_add(e->p.x, e->p.y, e->p.z + e->cz, (1.2f + 0.25f * sinf(g_glow_t * 11.0f + (float)i)) * fade_); }      // burn_glow
        e->burn_tick += dt; if (e->burn_tick >= 0.5f) { e->burn_tick -= 0.5f; fire_hurt(e, 5.0f, 1); }      // burn_dot: 10 per second (15 on beasts and animals)
    }
    CUR = &HUNT; ECUR = &ENS[0];
}
static void thr_update(float dt) {
    static char tm_[40]; if (strcmp(tm_, cur_map)) { snprintf(tm_, sizeof tm_, "%s", cur_map); memset(g_thr, 0, sizeof g_thr); memset(g_fpatch, 0, sizeof g_fpatch); g_lure_t = 0.0f; g_thr_pend = 0; for (int i = 0; i < MAX_ENEMIES; i++) ENS[i].burn_t = 0.0f; }
    if (g_thr_cd > 0.0f) g_thr_cd -= dt; if (g_lure_t > 0.0f) g_lure_t -= dt;
    for (int i = 0; i < THR_MAX; i++) {
        Thr *t = &g_thr[i]; if (!t->on) continue;
        t->age += dt; if (t->age > 6.0f) { t->on = 0; continue; }
        float gk_ = t->kind >= 3 ? 0.0f : 9.8f; if ((t->kind == 3 && t->age > 1.2f) || (t->kind == 4 && t->age > 0.16f) || (t->kind == 5 && t->age > 0.8f) || (t->kind == 6 && t->age > 0.75f)) { t->on = 0; continue; }
        float nx = t->x + t->vx * dt, ny = t->y + t->vy * dt, nz = t->z + t->vz * dt - 0.5f * gk_ * dt * dt; t->vz -= gk_ * dt;
        float o[3] = { t->x, t->y, t->z }, d[3] = { nx - t->x, ny - t->y, nz - t->z }, len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), hx = nx, hy = ny, hz = nz; int hit = 0, he = -1;
        if (len > 1e-4f) { d[0] /= len; d[1] /= len; d[2] /= len; float th; if (cw_raycast(&world, o, d, len, &th)) { float b = th > 0.03f ? th - 0.03f : 0.0f; hx = o[0] + d[0] * b; hy = o[1] + d[1] * b; hz = o[2] + d[2] * b; hit = 1; } }
        if (!hit) { float fz; if (t->vz < 0.0f && cw_floor(&world, nx, ny, nz + 0.6f, &fz) && nz <= fz + 0.05f) { hz = fz + 0.05f; hit = 1; } }
        if (!hit) for (int k = 0; k < NUM_ENEMIES; k++) { const Enemy *e = &ENS[k]; if (e->state == E_DEAD || EN_NPC(e->type)) continue; float ex = e->p.x - nx, ey = e->p.y - ny; float hr_ = t->kind == 6 ? 1.1f + e->hrad : 0.0f; if (ex * ex + ey * ey < (t->kind == 6 ? hr_ * hr_ : 0.3f) && nz > e->p.z + 0.1f - (t->kind == 6 ? 0.8f : 0.0f) && nz < e->p.z + e->cz * 2.0f + 0.4f) { he = k; hit = 1; break; } }
        if (t->kind == 6 && !hit) { float sp_ = sqrtf(t->vx * t->vx + t->vy * t->vy), px_ = sp_ > 0.1f ? -t->vy / sp_ : 0.0f, py_ = sp_ > 0.1f ? t->vx / sp_ : 1.0f;      /* moonlight_sword: a crescent of pale light, 2.4 m wide, its ends trailing */
            for (int q_ = -2; q_ <= 2; q_++) { float bk_ = 0.18f * q_ * q_; glow_add_c(nx + px_ * 0.6f * q_ - (sp_ > 0.1f ? t->vx / sp_ : 0.0f) * bk_, ny + py_ * 0.6f * q_ - (sp_ > 0.1f ? t->vy / sp_ : 0.0f) * bk_, nz, q_ == 0 ? 1.2f : 0.9f, 1); }
            for (int q_ = 0; q_ < 2; q_++) spark_spawn(nx + px_ * (frand() - 0.5f) * 2.4f, ny + py_ * (frand() - 0.5f) * 2.4f, nz + (frand() - 0.5f) * 0.3f, 0.06f); }
        else if (t->kind == 4 || t->kind == 5) { glow_add(nx, ny, nz, 0.22f);      // tracers: gun shots and thrown knives leave a tiny glowing streak
             if (frand() < 0.7f) ember_spawn(nx, ny, nz, 0.05f); } else if (t->kind == 3 && !hit) { glow_add_c(nx, ny, nz, 0.9f, 1); if (frand() < 0.5f) spark_spawn(nx, ny, nz, 0.04f); } else if (t->kind == 2 && !hit) { fire_spawn_short(nx, ny, nz, 0.22f); glow_add(nx, ny, nz, 1.1f); if (frand() < 5.0f * dt) ember_spawn(nx + (frand() - 0.5f) * 0.1f, ny + (frand() - 0.5f) * 0.1f, nz, 0.1f); } else if (t->kind == 1 && !hit && frand() < 0.5f) spark_spawn(nx, ny, nz, 0.04f);
        if (!hit) { t->x = nx; t->y = ny; t->z = nz; continue; }
        t->on = 0; thr_impact(t->kind, hx, hy, hz, he);
    }
    for (int i = 0; i < FPATCH_MAX; i++) {      // the burning patches
        FPatch *f = &g_fpatch[i]; if (f->t <= 0.0f) continue;
        f->t -= dt; if (frand() < 7.0f * dt) fire_spawn(f->x + (frand() - 0.5f) * 1.7f, f->y + (frand() - 0.5f) * 1.7f, f->z + 0.05f, 0.45f + frand() * 0.35f);
        if (frand() < 4.0f * dt) ember_spawn(f->x + (frand() - 0.5f) * 1.6f, f->y + (frand() - 0.5f) * 1.6f, f->z + 0.2f, 0.12f);
        { float fade_ = f->t < 1.0f ? f->t : 1.0f; glow_add(f->x, f->y, f->z + 0.45f, (1.2f + 0.17f * sinf(g_glow_t * 9.0f + (float)i)) * fade_); }      // molotov_glow: the burning patch lights up the ground round it
        /* molotov: the patch is only for show now, no tick damage */
    }
    burn_update(dt);
}

static GLuint g_pebTex;
static void thr_draw(const PS1Shader *sh, const float *pv, float fx, float fy) {      // thrown items in the air: the item's own icon as a small billboard (a plain grey chip for a pebble with no icon)
    int any = 0; for (int i = 0; i < THR_MAX; i++) if (g_thr[i].on) { any = 1; break; } if (!any) return;
    if (!lampVbo) lamp_init();
    if (!g_pebTex) { static uint8_t px_[2 * 2 * 4] = { 118,112,104,255, 92,88,82,255, 104,100,92,255, 80,76,70,255 }; glGenTextures(1, &g_pebTex); tex_upload(g_pebTex, 2, 2, px_); }
    glBindBuffer(GL_ARRAY_BUFFER, lampVbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
    glUniform2f(sh->uvOffset, 0.0f, 0.0f); glUniform1f(sh->affineAmt, 0.0f); glUniform1f(sh->alphaCut, 0.33f);
    for (int i = 0; i < THR_MAX; i++) {
        const Thr *t = &g_thr[i]; if (!t->on || t->kind == 4 || t->kind == 6) continue;
        const UiTex *ic = t->kind == 5 ? ic_by_text("ThrowingKnife", "ThrowingKnife") : t->kind == 3 ? ic_by_text("BlackskyEye", "BlackskyEye") : (t->kind == 2 ? ic_by_text("Molotov", "Molotov") : ic_by_text("Pebble", "Pebble"));
        GLuint tx = ic ? ic->id : g_pebTex; float sz = t->kind == 2 ? 0.34f : (ic ? 0.18f : 0.07f), lm[16], wv[16];
        lamp_matrix(lm, t->x, t->y, t->z, sz, sz, fx, fy); mat_mul(wv, pv, lm);
        glBindTexture(GL_TEXTURE_2D, tx); glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wv); glDrawArrays(GL_TRIANGLES, 0, 6);
    }
}

#ifndef PAD_BYTES
#define PAD_BYTES 8192
#endif
/* vita-elf-create needs ~3.3 KB of free address space between the code segment and the data segment (which starts on a 64 KB boundary).
   When the code ends just short of a boundary the build fails with "Cannot allocate ... segment 1 overlaps"; this padding (kept in the binary
   with `used`) pushes the code past the boundary. If a future build fails the same way, change PAD_BYTES. */
__attribute__((used)) const unsigned char pad_blob[PAD_BYTES + 1] = { 1 };

