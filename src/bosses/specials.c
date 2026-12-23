// bosses/specials.c: Amygdala, Moon Presence and Rom attacks; boss movement
// ---- amyg_beam: the Amygdala's arcane beam. He rears up and charges blue light at his head, the beam locks onto where you stand, then a series of explosions marches along the ground line
#define BEAM_DMG 34.0f
static int g_bm_ph, g_bm_i, g_bm_n, g_bm_hit; static float g_bm_t, g_bm_tx, g_bm_ty, g_bm_tz, g_bm_dx, g_bm_dy;
static void beam_head(float *x, float *y, float *z) {                  // the head attachment (index nB + 2), posed, in the world
    *x = EN.p.x + cosf(EN.face) * 1.2f; *y = EN.p.y + sinf(EN.face) * 1.2f; *z = EN.p.z + 3.0f;
    if (EN.ch.pose && EN.ch.nAt >= 3) {
        const float *m = EN.ch.pose + (size_t)(EN.ch.nB + 2) * 12; float cs = cosf(EN.face + EN.yaw_off), sn = sinf(EN.face + EN.yaw_off);
        float wx = EN.p.x + cs * m[3] - sn * m[7], wy = EN.p.y + sn * m[3] + cs * m[7], wz = EN.p.z + m[11];
        if (hypotf(wx - EN.p.x, wy - EN.p.y) < 6.0f && wz > EN.p.z && wz < EN.p.z + 9.0f) { *x = wx; *y = wy; *z = wz; }
    }
}
static float beam_step(const Player *pl, float f, float dt, int invuln) {      // returns the damage you take this frame; f = how far through the move (0..1)
    float dmg = 0.0f, hx, hy, hz; beam_head(&hx, &hy, &hz);
    if (f >= 0.18f && f < 0.40f) {                                       // charging: blue light gathers at his head
        float k = (f - 0.18f) / 0.22f; glow_add_c(hx, hy, hz, 0.5f + 1.5f * k, 1);
        if (frand() < 25.0f * dt * k) spark_spawn(hx + (frand() - 0.5f) * 0.6f, hy + (frand() - 0.5f) * 0.6f, hz + (frand() - 0.5f) * 0.6f, 0.1f);
    }
    if (g_bm_ph == 0 && f >= 0.40f) {                                    // the beam locks onto where you stand now: a quick step sideways beats it
        float dx = pl->x - EN.p.x, dy = pl->y - EN.p.y, d = sqrtf(dx * dx + dy * dy); if (d < 0.1f) { dx = cosf(EN.face); dy = sinf(EN.face); d = 1.0f; }
        g_bm_tx = pl->x; g_bm_ty = pl->y; g_bm_tz = pl->z; g_bm_dx = dx / d; g_bm_dy = dy / d;
        g_bm_n = (int)((d - 1.8f) / 1.25f) + 4; if (g_bm_n < 4) g_bm_n = 4; if (g_bm_n > 18) g_bm_n = 18;
        g_bm_ph = 1; g_bm_t = 0.0f; g_bm_hit = 0; snd_play_at(S_CB_ROAR, EN.p.x, EN.p.y, 1.5f);
    }
    if (g_bm_ph == 1) {                                                  // the beam stands for a moment: a bright line from his head to the ground
        g_bm_t += dt;
        for (int k = 0; k <= 10; k++) { float u = k / 10.0f; glow_add_c(hx + (g_bm_tx - hx) * u, hy + (g_bm_ty - hy) * u, hz + (g_bm_tz + 0.4f - hz) * u, 0.55f + 0.35f * sinf(g_bm_t * 40.0f + k), 1); }
        if (frand() < 30.0f * dt) { float u = frand(); spark_spawn(hx + (g_bm_tx - hx) * u, hy + (g_bm_ty - hy) * u, hz + (g_bm_tz + 0.4f - hz) * u, 0.12f); }
        if (g_bm_t >= 0.55f) { g_bm_ph = 2; g_bm_i = 0; g_bm_t = 0.0f; }
    } else if (g_bm_ph == 2) {                                           // then the line blows up, one blast after another, running away from him
        g_bm_t += dt;
        while (g_bm_i < g_bm_n && g_bm_t >= g_bm_i * 0.07f) {
            float d = 1.8f + g_bm_i * 1.25f, x = EN.p.x + g_bm_dx * d, y = EN.p.y + g_bm_dy * d, z = g_bm_tz;
            ground_impact(x, y, z, 0.9f); glow_add_c(x, y, z + 0.6f, 2.2f, 1);
            for (int q = 0; q < 5; q++) spark_spawn(x + (frand() - 0.5f) * 1.2f, y + (frand() - 0.5f) * 1.2f, z + 0.3f + frand() * 1.2f, 0.2f);
            if (g_bm_i % 3 == 0) snd_play_at(S_CB_IMPACT, x, y, 1.3f);
            if (g_bm_i == 0) cb_roar_shake(0.5f);
            if (!invuln && !g_bm_hit && hypotf(pl->x - x, pl->y - y) < 1.8f && fabsf(pl->z - z) < 2.4f) { dmg += BEAM_DMG; g_bm_hit = 1; }
            g_bm_i++;
        }
        if (g_bm_i >= g_bm_n) g_bm_ph = 3;
    }
    return dmg;
}
// ---- amyg_unstick: how much room there is in a direction (ray from his chest, up to `len` m), a clearance check for his backward hop, and a way out when he is wedged in a corner
static int g_amyg_on;
static float boss_free(float ang, float len) {
    float o[3] = { EN.p.x, EN.p.y, EN.p.z + 1.0f }, v[3] = { cosf(ang), sinf(ang), 0.0f }, th = len;
    return cw_raycast(&world, o, v, len, &th) ? th : len;
}
static float boss_back_free(void) {      // the room behind him (the narrowest of three rays)
    float a = EN.face + 3.14159265f, r = boss_free(a, 6.0f), r1 = boss_free(a + 0.35f, 6.0f), r2 = boss_free(a - 0.35f, 6.0f);
    if (r1 < r) r = r1; if (r2 < r) r = r2; return r;
}
static float g_us_t, g_us_run, g_us_x, g_us_y, g_us_dx, g_us_dy;
static float g_ar_beam_cd, g_ar_hop_cd; static int g_ar_rng;      // amyg_variety: cooldowns on the beam and the backward hop, and never two of those in a row, so he cannot be looped into them
// ---- moon_unique: what only the Moon Presence does (the Amygdala has his beam, his hops and his torn-off arms).
//      Blood orbs: in place of the beam he spits a volley of dark red orbs (3, or 5 in his second form) that curve after you for a second and a half; a roll goes through them.
//      Water spouts (second form only): after one of his slams the lake erupts under you three times, half a second apart; each one glows where it will come up for most of a second first.
typedef struct { float x, y, z, vx, vy, vz, t; int on; } MpOrb; typedef struct { float x, y, z, fuse; int on; } MpSpout;
static MpOrb g_mporb[6]; static MpSpout g_mpsp[4]; static int g_mp_spq; static float g_mp_spt;
static void moon_fx_reset(void) { memset(g_mporb, 0, sizeof g_mporb); memset(g_mpsp, 0, sizeof g_mpsp); g_mp_spq = 0; g_mp_spt = 0.0f; }
static void moon_orb(const Player *pl, int k) {
    for (int i = 0; i < 6; i++) if (!g_mporb[i].on) { MpOrb *o = &g_mporb[i]; float cs = cosf(EN.face), sn = sinf(EN.face), sc = ENEMY.scale > 0.0f ? ENEMY.scale : 1.0f, sd = (k % 2 ? 1.0f : -1.0f) * 0.5f * ((k + 1) / 2);
        o->x = EN.p.x + cs * 2.0f * sc - sn * sd; o->y = EN.p.y + sn * 2.0f * sc + cs * sd; o->z = EN.p.z + 1.5f * sc;
        float dx = pl->x - o->x, dy = pl->y - o->y, dz = pl->z + 1.0f - o->z, d = sqrtf(dx * dx + dy * dy + dz * dz); if (d < 0.1f) d = 0.1f;
        o->vx = dx / d * 9.0f - sn * sd * 3.0f; o->vy = dy / d * 9.0f + cs * sd * 3.0f; o->vz = dz / d * 9.0f + 2.0f; o->t = 0.0f; o->on = 1; snd_play_at_p(g_snd_nv[S_W_TONI_ACT] ? S_W_TONI_ACT : S_CB_SWING, o->x, o->y, 0.9f, 0.6f + 0.08f * k); return; }      /* own_sounds: each orb of the volley a step higher than the last */
}
static float moon_fx_tick(float dt, const Player *pl, int invuln) {
    if (!g_moon_seen && moon_map()) { g_moon_seen = 1; save_write(0); maplog("moonlight: the Moon Presence has been seen - the messengers now sell the Holy Moonlight Sword%s%s", "", ""); }      /* moonlight_sword */
    float dmg = 0.0f;
    for (int i = 0; i < 6; i++) { MpOrb *o = &g_mporb[i]; if (!o->on) continue;
        o->t += dt; if (o->t > 3.2f) { o->on = 0; continue; }
        float dx = pl->x - o->x, dy = pl->y - o->y, dz = pl->z + 1.0f - o->z, d = sqrtf(dx * dx + dy * dy + dz * dz);
        if (o->t < 1.5f && d > 0.2f) { float k = 2.2f * dt; o->vx += (dx / d * 9.0f - o->vx) * k; o->vy += (dy / d * 9.0f - o->vy) * k; o->vz += (dz / d * 9.0f - o->vz) * k; }
        o->x += o->vx * dt; o->y += o->vy * dt; o->z += o->vz * dt;
        glow_add_c(o->x, o->y, o->z, 0.75f, 0); if (frand() < 0.5f) blood_burst(o->x, o->y, o->z, -o->vx, -o->vy, 1, 0.8f);
        if (o->z < pl->z - 0.3f && o->t > 0.3f) { blood_burst(o->x, o->y, o->z + 0.2f, 0.0f, 0.0f, 6, 2.0f); o->on = 0; continue; }
        if (!invuln && d < 0.85f) { dmg += 16.0f; blood_burst(o->x, o->y, o->z, o->vx, o->vy, 10, 2.6f); snd_play_at_p(S_HIT, o->x, o->y, 0.9f, 0.68f); o->on = 0; } }
    if (g_mp_spq > 0) { g_mp_spt -= dt; if (g_mp_spt <= 0.0f) { g_mp_spq--; g_mp_spt = 0.55f; for (int i = 0; i < 4; i++) if (!g_mpsp[i].on) { g_mpsp[i].on = 1; g_mpsp[i].x = pl->x; g_mpsp[i].y = pl->y; g_mpsp[i].z = pl->z; g_mpsp[i].fuse = 0.85f; snd_play_at_p(S_CB_STEP, pl->x, pl->y, 0.9f, 0.62f); break; } } }      /* own_sounds: a low rumble under your feet as the water gathers */
    for (int i = 0; i < 4; i++) { MpSpout *q = &g_mpsp[i]; if (!q->on) continue;
        q->fuse -= dt;
        if (q->fuse > 0.0f) { glow_add_c(q->x, q->y, q->z + 0.25f, 0.9f + 1.2f * (0.85f - q->fuse), 1); for (int k = 0; k < 2; k++) { float a_ = frand() * 6.2832f; spark_spawn(q->x + cosf(a_) * 1.6f, q->y + sinf(a_) * 1.6f, q->z + 0.1f + frand() * 0.2f, 0.1f); } continue; }
        q->on = 0; ground_impact(q->x, q->y, q->z, 1.0f); snd_play_at(S_CB_IMPACT, q->x, q->y, 1.2f);
        for (int k = 0; k < 14; k++) spark_spawn(q->x + (frand() - 0.5f) * 1.2f, q->y + (frand() - 0.5f) * 1.2f, q->z + frand() * 3.0f, 0.14f);
        for (int k = 0; k < 3; k++) smoke_puff(q->x + (frand() - 0.5f) * 0.8f, q->y + (frand() - 0.5f) * 0.8f, q->z + 0.4f + k * 0.7f, 1.2f);
        if (!invuln && hypotf(pl->x - q->x, pl->y - q->y) < 1.7f && fabsf(pl->z - q->z) < 2.5f) dmg += 22.0f; }
    return dmg;
}
/* ---- rom_fight: Rom, the Vacuous Spider. She does not attack at first: her children guard her. At 75% and again at 50% of her health she vanishes, appears far across the lake and calls her dead children back; from the first vanishing on she fights with arcane crystals (see BDR). */
typedef struct { float x, y, z, t; int on; } RmMet; static RmMet g_rmm[10]; static float g_rm_ft; static int g_rm_cleared;
static void rom_reset(void) { memset(g_rmm, 0, sizeof g_rmm); g_rm_stage = 0; g_rm_tp = 0; g_rm_fade = 0; g_rm_vis = 1.0f; g_rm_ft = 0.0f; g_rm_cleared = 0; }
static void rom_meteors(const Player *pl) {      /* the crystal rain: one straight at you, the rest scattered round you, each a moment after the last; a pale mark on the water shows where each will land */
    int n = g_rm_stage >= 2 ? 9 : 7;
    for (int k = 0; k < n && k < 10; k++) { RmMet *q = &g_rmm[k]; float a_ = frand() * 6.2832f, r_ = k == 0 ? 0.0f : 1.4f + frand() * 5.5f; q->x = pl->x + cosf(a_) * r_; q->y = pl->y + sinf(a_) * r_; q->z = pl->z; q->t = -0.14f * k; q->on = 1; }
    snd_play_at_p(S_W_TONI_ACT, EN.p.x, EN.p.y, 1.0f, 0.5f);
}
static void rom_wave(const Player *pl) {      /* her dead children rise again in a ring round her */
    Enemy *sv_ = ECUR; Char *sc_ = CUR; float bx_ = sv_->p.x, by_ = sv_->p.y, bz_ = sv_->p.z; int n_ = 0;
    for (int k = 0; k < g_rm_nsp; k++) { int i = g_rm_sp[k]; if (i < 0 || i >= n_en || ENS[i].type != 13 || ENS[i].state != E_DEAD) continue;
        float a_ = frand() * 6.2832f, r_ = 5.5f + frand() * 3.5f; ENS[i].hx = bx_ + cosf(a_) * r_; ENS[i].hy = by_ + sinf(a_) * r_; ENS[i].hz = bz_ + 0.3f; ENS[i].hyaw = a_;
        enemy_reset(i, pl->x, pl->y, pl->z); glow_add_c(ENS[i].hx, ENS[i].hy, bz_ + 0.6f, 1.6f, 1); n_++; }
    ECUR = sv_; CUR = sc_; { char t_[64]; snprintf(t_, sizeof t_, "rom: %d children called back", n_); maplog("%s%s", t_, ""); }
}
static float rom_tick(float dt, const Player *pl, int invuln) {
    float dmg = 0.0f;
    if (EN.state == E_DEAD || BS.sub == SUB_DEAD) {      /* she is dead: her children die with her */
        if (!g_rm_cleared) { g_rm_cleared = 1; Enemy *sv_ = ECUR; Char *sc_ = CUR; for (int k = 0; k < g_rm_nsp; k++) { int i = g_rm_sp[k]; if (i >= 0 && i < n_en && ENS[i].type == 13 && ENS[i].state != E_DEAD) { ECUR = &ENS[i]; CUR = &ENEMY; enemy_hurt(99999.0f); } } ECUR = sv_; CUR = sc_; }
        g_rm_vis = 1.0f; g_rm_fade = 0; memset(g_rmm, 0, sizeof g_rmm); return 0.0f;
    }
    { static int psub_ = -1; if (psub_ == SUB_ATTACK && BS.sub != SUB_ATTACK && BS.sub != SUB_DEAD && !g_rm_fade) { float qc_ = 2.8f + frand() * 1.4f; if (EN.cool < qc_) EN.cool = qc_; }      /* attacks queue: a breather after each swing, never two back to back */
      psub_ = BS.sub; }
    if (g_rm_stage == 0 && !g_rm_fade && BS.sub == SUB_ATTACK) { BS.sub = SUB_CHASE; EN.state = E_CHASE; EN.vx = EN.vy = 0.0f; EN.hits = 0; if (EN.a_idle >= 0) en_play(EN.a_idle, 0.15f, 0); }      /* phase one: whatever started an attack, she stands still */
    if (g_rm_stage == 0 || g_rm_fade) { if (EN.cool < 0.5f) EN.cool = 0.5f; }      /* she does not attack before her first vanishing, nor while she is vanishing */
    if (g_rm_tp && !g_rm_fade && BS.sub == SUB_CHASE) { g_rm_fade = 1; g_rm_ft = 0.0f; EN.vx = EN.vy = 0.0f; snd_play_at_p(S_W_TONI_ACT, EN.p.x, EN.p.y, 1.0f, 0.42f); maplog("rom: vanishing%s%s", "", ""); }
    if (g_rm_fade == 1) {
        g_rm_ft += dt; g_rm_vis = 1.0f - g_rm_ft / 0.9f; if (g_rm_vis < 0.0f) g_rm_vis = 0.0f;
        for (int k = 0; k < 3; k++) spark_spawn(EN.p.x + (frand() - 0.5f) * 7.0f, EN.p.y + (frand() - 0.5f) * 7.0f, EN.p.z + frand() * 5.0f, 0.14f); glow_add_c(EN.p.x, EN.p.y, EN.p.z + 2.5f, 5.0f * (1.0f - g_rm_vis), 1);
        if (g_rm_ft >= 0.9f) {      /* gone: she comes back on the far side of the lake from you */
            float a_ = atan2f(-pl->y, -pl->x) + (frand() - 0.5f) * 1.2f, nx_ = cosf(a_) * 25.0f, ny_ = sinf(a_) * 25.0f, gz_;
            if (hypotf(nx_ - pl->x, ny_ - pl->y) < 18.0f) { nx_ = -nx_; ny_ = -ny_; }
            if (hypotf(nx_ + 26.0f, ny_) < 8.0f) { nx_ = 20.0f; ny_ = (pl->y > 0.0f ? -16.0f : 16.0f); }      /* (not on top of the lantern's islet) */
            EN.p.x = nx_; EN.p.y = ny_; if (cw_floor(&world, nx_, ny_, EN.p.z + 3.0f, &gz_)) EN.p.z = gz_; EN.face = atan2f(pl->y - ny_, pl->x - nx_); EN.vx = EN.vy = 0.0f;
            g_rm_stage++; g_rm_tp = 0; rom_wave(pl); g_rm_fade = 2; g_rm_ft = 0.0f; g_rm_vis = 0.0f; { char t_[64]; snprintf(t_, sizeof t_, "rom: reappeared at %.0f %.0f, stage %d", nx_, ny_, g_rm_stage); maplog("%s%s", t_, ""); }
        }
    } else if (g_rm_fade == 2) {
        g_rm_ft += dt; g_rm_vis = g_rm_ft / 0.9f; glow_add_c(EN.p.x, EN.p.y, EN.p.z + 2.5f, 5.0f * (1.0f - (g_rm_vis > 1.0f ? 1.0f : g_rm_vis)), 1);
        if (g_rm_ft >= 0.9f) { g_rm_fade = 0; g_rm_vis = 1.0f; EN.cool = 1.5f; }
    }
    for (int k = 0; k < 10; k++) { RmMet *q = &g_rmm[k]; if (!q->on) continue;
        q->t += dt; if (q->t < 0.0f) continue;
        float h_ = 15.0f * (1.0f - q->t); if (h_ < 0.0f) h_ = 0.0f;
        glow_add_c(q->x, q->y, q->z + h_ + 0.3f, 1.0f, 1); glow_add_c(q->x, q->y, q->z + 0.15f, 0.5f + 0.9f * q->t, 1); if (frand() < 0.6f) spark_spawn(q->x + (frand() - 0.5f) * 0.3f, q->y + (frand() - 0.5f) * 0.3f, q->z + h_ + 0.6f, 0.08f);
        if (q->t >= 1.0f) { q->on = 0; ground_impact(q->x, q->y, q->z, 0.8f); snd_play_at(S_CB_IMPACT, q->x, q->y, 0.9f); for (int j = 0; j < 10; j++) spark_spawn(q->x + (frand() - 0.5f) * 1.4f, q->y + (frand() - 0.5f) * 1.4f, q->z + frand() * 1.6f, 0.13f);
            if (!invuln && hypotf(pl->x - q->x, pl->y - q->y) < 1.8f && fabsf(pl->z - q->z) < 2.5f) dmg += 28.0f; }
    }
    return dmg;
}
static void boss_start_move(int k, float dist) {
    BS.pvisc = 0; g_bm_ph = 0; g_bm_t = 0.0f; g_bm_hit = 0;
    if (g_amyg_on) { const BMove *mm_ = &BPH[BS.phase].m[k]; g_ar_rng = (mm_->fl & (BF_BEAM | BF_RETREAT)) ? 1 : 0; if (mm_->fl & BF_BEAM) g_ar_beam_cd = (!moon_map() && EN.hp < EN.hp_max * 0.7f) ? 6.0f : 10.0f;      /* real_feel: from 70% the Amygdala fires his beam more often */ if (mm_->fl & BF_RETREAT) g_ar_hop_cd = 7.0f; } g_bt_have = 0; g_bimp = 0;
    const BPhase *P = &BPH[BS.phase]; const BMove *m = &P->m[k];
    if (BS.phase >= 2 && (m->fl & BF_GAP)) { snd_play_at(cb_map() ? S_CB_ROAR : S_BOSS_DASH, EN.p.x, EN.p.y, 1.3f); if (cb_map()) cb_roar_shake(0.6f); }       // the beast cries out as he launches
    if (gb_map() && m->dmg <= 0.0f) { snd_play_at_p(S_BOSS_YELL, EN.p.x, EN.p.y, 2.2f, 0.7f); cb_roar_shake(0.9f); }      // gilbert_mech: a roar, no blow
    snd_play_at(cb_map() ? S_CB_SWING : (BS.phase >= 2 ? S_BOSS_SWING_B : S_BOSS_SWING), EN.p.x, EN.p.y, 1.0f);
    BS.mv = k; BS.last_mv = k; BS.sub = SUB_ATTACK; EN.state = E_ATTACK; EN.st = 0.0f; EN.sdur = m->len / boss_rate(m); EN.hits = 0; BS.shot_done = 0;
    float tx = m->tx, ty = m->ty, tl = sqrtf(tx * tx + ty * ty), sc = 1.0f;
    if (tl > 0.3f) {
        if (tx > 0.5f && (m->fl & BF_GAP)) { sc = (dist - 1.3f) / tl; if (sc > 1.6f) sc = 1.6f; if (sc < 0.35f) sc = 0.35f; }     // lunges stop in front of you
        else if (tl > 4.0f) sc = 4.0f / tl;
    }
    if (g_amyg_on && (m->fl & BF_RETREAT) && tl > 0.3f) { float fr_ = boss_back_free(); if (fr_ < 4.5f) { float cap_ = (fr_ - 0.9f) / tl; sc = cap_ < sc ? (cap_ > 0.0f ? cap_ : 0.0f) : sc; } }      // amyg_unstick: the backward hop stops short of the wall
    EN.vx = (cosf(EN.face) * tx - sinf(EN.face) * ty) * sc / EN.sdur;
    EN.vy = (sinf(EN.face) * tx + cosf(EN.face) * ty) * sc / EN.sdur;
    en_play(m->a, 0.10f, 1);
    if (gh_map()) {      // gh_redo
        g_gh_shit = 0;
        if (m->fl & BF_PULL) { g_gh_pull_cd = 8.0f; snd_play_at(S_BOSS_DASH, EN.p.x, EN.p.y, 1.2f); }
        if (m->fl & BF_QUICK) { EN.vx = EN.vy = 0.0f; }
        if (m->fl & BF_ARC) { g_gh_arc_cd = 24.0f; EN.sdur = 7.15f; EN.vx = EN.vy = 0.0f; en_play(m->a, 0.2f, 0); snd_play_at_p(S_BOSS_YELL, EN.p.x, EN.p.y, 2.0f, 0.6f); maplog("gehrman: arcane blast charging%s%s", "", ""); }
    }
}
static void boss_begin_trans(void) {                             // phase 0 -> 1: unfold the axe; 1 -> 2: turn into the beast
    const BPhase *P = &BPH[BS.phase];
    snd_play(BS.phase == 0 ? S_BOSS_AXE : S_BOSS_BEAST, 1.0f); if (BS.phase == 1) music_boss(2);      // (gilbert: the table breaks)
    cine_slow(0.55f, 0.45f); if (g_flash < 0.45f) g_flash = 0.45f; if (g_shake < 0.6f) g_shake = 0.6f;      /* boss_cine: a phase change opens with a beat of slow motion */
    BS.pend = 0; BS.sub = SUB_TRANS; EN.state = E_CHASE; BS.stage = 0; EN.stagger = 0; EN.vx = EN.vy = 0.0f; EN.hits = 0; ENEMY.show_pistol = 0;
    int ta_ = P->trans; if (gb_map() && BS.phase == 4) { int k_ = frand() < 0.5f ? 0 : 1; if (g_gb_bfa[k_] >= 0 && hypotf(g_plx - EN.p.x, g_ply - EN.p.y) < 4.5f) ta_ = g_gb_bfa[k_]; }      // gilbert_mech: tearing free, he lashes out at you if you stand close
    EN.st = 0.0f; EN.sdur = ta_ >= 0 ? en_len(ta_) : 1.0f; en_play(ta_, 0.15f, 1);
    if (gb_map()) { char t_[120]; snprintf(t_, sizeof t_, "gilbert: transition begins, anim %d %s len %.2f, phase %d", ta_, (ta_ >= 0 && ta_ < (int)ENEMY.nA) ? ENEMY.anim[ta_].name : "NONE", EN.sdur, BS.phase); maplog("%s%s", t_, ""); }
}
static void moon_swap_form(int f);
static void boss_trans_next(void) {
    if (rom_map() && !moon_map() && !rl_map() && BS.phase == 3 && g_amyg_on && !g_amg_arms) {      /* arm_tear: the tearing is over: from here he wears the model that holds the arms (amyg2.bin, if it is on the card) */
        g_amg_arms = g_amg_arms_m = 1; cb_init(); if (g_amg2_have) boss_swap_char(cb_char()); boss_stats(); BS.sub = SUB_CHASE; EN.state = E_CHASE; EN.cool = 0.5f; BS.pend = 0; en_play(BPH[3].idle, 0.2f, 0);
        maplog("amygdala: arms torn off%s%s", g_amg2_have ? " (amyg2.bin)" : " (amyg2.bin missing: same model)", ""); return; }
    if (moon_map() && BS.phase == 3) { moon_swap_form(1); BS.sub = SUB_CHASE; EN.state = E_CHASE; EN.cool = 0.6f; BS.pend = 0; en_play(BPH[3].idle, 0.2f, 0); return; }      /* moon_arena: the second form */
    if (gb_map() && BS.phase == 5) { EN.hp += GB_HP * 0.15f; if (EN.hp > GB_HP * 0.55f) EN.hp = GB_HP * 0.55f; BS.sub = SUB_CHASE; EN.state = E_CHASE; EN.cool = 0.5f; en_play(BPH[5].idle, 0.2f, 0); return; }      // gilbert_mech: healed
    if (gb_map() && BS.phase == 4) maplog("gilbert: break-free finished, now free%s%s", "", "");
    if (BS.phase == 4) { BS.phase = 5; boss_stats(); BS.sub = SUB_CHASE; EN.state = E_CHASE; EN.cool = 0.4f; en_play(BPH[5].idle, 0.2f, 0); return; }      // gilbert_boss: free of the table
    if (BS.phase == 0) {
        BS.phase = 1; boss_stats(); BS.sub = SUB_CHASE; EN.state = E_CHASE; EN.cool = 0.7f; en_play(BPH[1].idle, 0.2f, 0);
    } else if (BS.stage == 0) {                                  // the hunter has finished doubling over: swap to the beast, who straightens up
        boss_swap_char(&GASB); BS.phase = 2; BS.stage = 1; boss_stats();
        EN.a_cur = BPH[1].trans2 >= 0 ? BPH[1].trans2 : BPH[2].idle; EN.t_cur = 0.0f; EN.st = 0.0f; EN.sdur = en_len(EN.a_cur);
    } else {
        BS.stage = 0; BS.sub = SUB_CHASE; EN.state = E_CHASE; EN.cool = 0.6f; en_play(BPH[2].idle, 0.2f, 0);
    }
}
static void moon_swap_form(int f) {      /* moon_arena: switch the Moon Presence between his two forms (the animations match index for index, so whatever he is doing carries on) */
    if (!moon_map() || !g_moon_have || BS.idx < 0 || BS.idx >= n_en) return;
    Enemy *sv_ = ECUR; ECUR = &ENS[BS.idx]; g_moon_form = f ? 1 : 0; cb_init(); boss_swap_char(&MOONC[g_moon_form]); ECUR = sv_;
}
// amyg_walls: the Amygdala's body is about 4 m across but the world pushes him out of walls like a 0.6 m player. Rays all round him find any wall closer than his body and he is pushed back from it, so his body no longer sinks into pillars and cliffs.
static void amyg_wall_push(void) {
    if (!g_amyg_on || !cb_map()) return;
    const float R = 2.1f;
    for (int it = 0; it < 3; it++) {
        float px = 0.0f, py = 0.0f;
        for (int k = 0; k < 12; k++) {
            float a = (float)k * 0.5236f, d[3] = { cosf(a), sinf(a), 0.0f }, o[3] = { EN.p.x, EN.p.y, EN.p.z + 0.9f }, th = R;
            if (cw_raycast(&world, o, d, R, &th) && th < R) { px -= d[0] * (R - th); py -= d[1] * (R - th); }
        }
        if (px == 0.0f && py == 0.0f) break;
        EN.p.x += px * 0.4f; EN.p.y += py * 0.4f;
    }
}
// amyg_los: his blows never reach through scenery: a wall, pillar or tree between his body and the player stops the hit
static int boss_los(const Player *pl) {
    float o[3] = { EN.p.x, EN.p.y, EN.p.z + 1.4f }, v[3] = { pl->x - o[0], pl->y - o[1], (pl->z + 1.1f) - o[2] }, th, l3 = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l3 < 1.0f) return 1;
    v[0] /= l3; v[1] /= l3; v[2] /= l3;
    return !cw_raycast(&world, o, v, l3 - 0.5f, &th);
}
// does one of his blows reach the player right now?
static int boss_connects(const Player *pl, const BMove *m, float dist) {
    if (bb_map()) {                                                // the Cleric Beast / Gilbert: reach in front of his body (his bones are matched by name, so don't trust the hand points)
        float a_ = atan2f(pl->y - EN.p.y, pl->x - EN.p.x) - EN.face; while (a_ > 3.14159265f) a_ -= 6.28318531f; while (a_ < -3.14159265f) a_ += 6.28318531f;
        int r_ = dist < EN.bod + ((gb_map() && BS.phase == 4) ? 1.9f : (g_amyg_on ? (g_amg_arms ? 3.3f : 2.4f) : 3.0f)) && fabsf(a_) < ((m->fl & BF_BODY) ? 2.4f : 1.5f) && fabsf(pl->z - EN.p.z) < ((gb_map() && BS.phase == 4) ? 3.5f : 2.8f);
        if (cb_real() && !(m->fl & BF_BODY)) {      /* cb_arm: the Cleric Beast's whole arm is the hit box while it swings, from the shoulder to past the claws (his hand, head and spine bones are real). Whatever part of the moving arm sweeps through you hits, wherever you stand round him: rolling under the claws alone no longer saves you. His jaws count the same way. Standing in front of him is no longer enough by itself */
            static float pv_[3][3], pst_ = -1.0f; static const Enemy *pe_ = NULL; float cur_[3][3], sp_[3]; int hit_ = 0;
            for (int k_ = 0; k_ < 3; k_++) cb_att_w(k_, cur_[k_]);
            cb_att_w(3, sp_);
            int fresh_ = (pe_ == ECUR && EN.st >= pst_ && EN.st - pst_ < 0.12f);      /* (were we here last frame? then we know how fast each hand is moving) */
            for (int k_ = 0; k_ < 3 && !hit_; k_++) {
                float mv_ = fresh_ ? sqrtf((cur_[k_][0] - pv_[k_][0]) * (cur_[k_][0] - pv_[k_][0]) + (cur_[k_][1] - pv_[k_][1]) * (cur_[k_][1] - pv_[k_][1]) + (cur_[k_][2] - pv_[k_][2]) * (cur_[k_][2] - pv_[k_][2])) : 0.0f;
                if (mv_ < 0.035f) continue;      /* only the arm (or head) that is actually swinging: about 2 m a second or more */
                for (int h_ = 0; h_ < 3 && !hit_; h_++) {      /* your body: shins, chest, head */
                    float p_[3] = { pl->x, pl->y, pl->z + 0.35f + 0.6f * h_ }, t_, d_;
                    if (k_ == 2) { d_ = sqrtf((p_[0] - cur_[2][0]) * (p_[0] - cur_[2][0]) + (p_[1] - cur_[2][1]) * (p_[1] - cur_[2][1]) + (p_[2] - cur_[2][2]) * (p_[2] - cur_[2][2])); if (d_ < 1.25f) hit_ = 1; }
                    else { d_ = cb_seg_d(p_, sp_, cur_[k_], &t_); if (t_ > 0.15f && d_ < 1.05f) hit_ = 1; }
                }
            }
            memcpy(pv_, cur_, sizeof pv_); pst_ = EN.st; pe_ = ECUR;
            r_ = hit_;
        }
        else if (lmb_real() && !(m->fl & BF_BODY)) {      /* lmb_arm: the same for the Amygdala and the Moon Presence: the whole of the arm that is swinging is the hit box (every bit of its skin, where it really is this frame), and the head when it lunges. If neither hand nor the head is moving (a stomp, say) the old reach rule above still decides */
            static float pv_[3][3], pst_ = -1.0f; static const Enemy *pe_ = NULL; float cur_[3][3], l_[3], sc_ = ENEMY.scale > 0.0f ? ENEMY.scale : 1.0f; int hit_ = 0, any_ = 0;
            for (int k_ = 0; k_ < 3; k_++) cb_att_w(k_, cur_[k_]);
            int fresh_ = (pe_ == ECUR && EN.st >= pst_ && EN.st - pst_ < 0.12f); lmb_local(pl->x, pl->y, pl->z, l_);
            for (int k_ = 0; k_ < 3; k_++) {
                float mv_ = fresh_ ? sqrtf((cur_[k_][0] - pv_[k_][0]) * (cur_[k_][0] - pv_[k_][0]) + (cur_[k_][1] - pv_[k_][1]) * (cur_[k_][1] - pv_[k_][1]) + (cur_[k_][2] - pv_[k_][2]) * (cur_[k_][2] - pv_[k_][2])) : 0.0f;
                if (mv_ < 0.035f * sc_) continue;
                any_ = 1; if (hit_) continue;
                if (k_ == 2) { float hr_ = 0.3f + 0.9f * sc_; for (int h_ = 0; h_ < 3; h_++) { float dx = pl->x - cur_[2][0], dy = pl->y - cur_[2][1], dz = pl->z + 0.35f + 0.6f * h_ - cur_[2][2]; if (dx * dx + dy * dy + dz * dz < hr_ * hr_) hit_ = 1; } }
                else { int code_ = k_ + 1; float rr_ = 0.6f;
                    for (uint32_t v = 0; v < ENEMY.nV; v += 2) {
                        if (ENEMY.lmb[ENEMY.vb[v * 4]] != code_) continue;
                        const float *q = &ENEMY.skinned[v * 5]; float dz = q[2] - l_[2]; if (dz < -0.2f || dz > 1.9f) continue;
                        float dx = q[0] - l_[0], dy = q[1] - l_[1]; if (dx * dx + dy * dy < rr_ * rr_) { hit_ = 1; break; }
                    } }
            }
            memcpy(pv_, cur_, sizeof pv_); pst_ = EN.st; pe_ = ECUR;
            if (any_) r_ = hit_;
        }
        return r_;      // gilbert_boss: on the table his reach is short; the bed hangs above him so the height band is wider      // generous reach: his swings are wide
    }
    const Char *c = &ENEMY; float cs = cosf(EN.face), sn = sinf(EN.face);
    if (c->hand >= 0 && c->wbone >= 0) { float A[3], B[3]; char_blade(c, EN.p.x, EN.p.y, EN.p.z, EN.face, A, B); if (blade_hits_h(A, B, pl->x, pl->y, pl->z, 0.62f, 0.1f, 1.7f)) return 1; }
    for (int k = 0; k < (c->hand >= 0 ? 1 : 2); k++) {          // the hand(s): within reach of the player's body
        const float *q = c->pose + (size_t)(c->nB + k) * 12;
        float wx = EN.p.x + cs * q[3] - sn * q[7], wy = EN.p.y + sn * q[3] + cs * q[7], wz = EN.p.z + q[11];
        float ddx = wx - pl->x, ddy = wy - pl->y;
        if (ddx * ddx + ddy * ddy < (c->hand >= 0 ? 1.0f : 1.3f) * (c->hand >= 0 ? 1.0f : 1.3f) && wz > pl->z - 0.4f && wz < pl->z + 1.9f) return 1;
    }
    if ((m->fl & BF_BODY) && dist < EN.bod + 1.0f && fabsf(pl->z - EN.p.z) < 1.7f) return 1;
    return 0;
}
// the pistol: a hit-scan along where he faces
static int boss_shot(const Player *pl) {
    float dx = pl->x - EN.p.x, dy = pl->y - EN.p.y, d = sqrtf(dx * dx + dy * dy);
    if (d > BOSS_GUN_RANGE || d < 0.5f) return 0;
    float ang = atan2f(dy, dx) - EN.face; while (ang > 3.14159265f) ang -= 6.28318531f; while (ang < -3.14159265f) ang += 6.28318531f;
    if (fabsf(ang) > (g_pl_windup ? 0.5f : 0.28f)) return 0;
    float o[3] = { EN.p.x, EN.p.y, EN.p.z + 1.4f }, v[3] = { dx, dy, (pl->z + 1.2f) - o[2] }, th, l3 = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    v[0] /= l3; v[1] /= l3; v[2] /= l3;
    return !cw_raycast(&world, o, v, l3 - 0.3f, &th);
}
static int g_gbt_ok; static float g_gbt_p0[2], g_gbt_f0; static const float g_gbb[3] = { -1.37f, 0.15f, 90.0f };      // gilbert_bed: where his bed sits relative to where the map put it (up, forward, turn in degrees) - tuned in game
static float g_gb_pu[2], g_gb_amp, g_gb_t, g_gb_kick;      // gilbert_bounce: how far he has been shoved off his spot, bob strength, clock, hit dip
static void gb_bounce(float dt, const Player *pl_) {      // gilbert_bounce: the bed bobs as he thrashes, and you can shove it by running into it or hitting him
    if (!(gb_map() && BS.phase == 4 && BS.sub != SUB_DEAD)) { g_gb_pu[0] = g_gb_pu[1] = 0.0f; g_gb_amp = 0.0f; g_gb_kick = 0.0f; g_gb_hit = 0; return; }
    g_gb_t += dt;
    float wantA = (BS.sub == SUB_ATTACK) ? 0.11f : (BS.sub == SUB_CHASE ? 0.07f : 0.035f), wantF = (BS.sub == SUB_ATTACK) ? 7.5f : (BS.sub == SUB_CHASE ? 5.0f : 2.2f);
    g_gb_amp += (wantA - g_gb_amp) * fminf(1.0f, 4.0f * dt);
    float cx = EN.hx + g_gb_pu[0], cy = EN.hy + g_gb_pu[1], dx = cx - pl_->x, dy = cy - pl_->y, d = hypotf(dx, dy);
    if (d < 0.01f) { dx = 1.0f; dy = 0.0f; d = 1.0f; }
    float nx = dx / d, ny = dy / d, push = 0.0f;
    if (g_gb_hit) { g_gb_hit = 0; push = 0.22f; g_gb_kick = 0.12f; }      // a blow shoves and rocks him
    if (d < 1.5f && fabsf(pl_->z - EN.p.z) < 2.5f) { float pen = 1.5f - d; if (pen > push) push = pen * 0.5f; }      // running into him
    g_gb_pu[0] += nx * push; g_gb_pu[1] += ny * push;
    float r = hypotf(g_gb_pu[0], g_gb_pu[1]); if (r > 0.9f) { g_gb_pu[0] *= 0.9f / r; g_gb_pu[1] *= 0.9f / r; r = 0.9f; }
    if (push <= 0.0f) { float k = fmaxf(0.0f, 1.0f - 1.2f * dt); g_gb_pu[0] *= k; g_gb_pu[1] *= k; }      // and the bed slides slowly back
    g_gb_kick *= fmaxf(0.0f, 1.0f - 6.0f * dt);
    EN.p.x = EN.hx + g_gb_pu[0]; EN.p.y = EN.hy + g_gb_pu[1];
    EN.p.z = GB_Z_SIT + g_gb_amp * sinf(g_gb_t * wantF) + 0.35f * g_gb_amp * sinf(g_gb_t * wantF * 2.3f) - g_gb_kick;
}
static float g_gbt_last[4]; static int g_gbt_fx;
static void gb_table_follow(void) {      // gilbert_table: the bed he is strapped to rides with him like a wheelchair does; when he tears free it drops and tips over (gilbert_mech) and stays there
    int ph = BS.phase;
    if (ph != 4 && ph != 5) return;
    if (ph == 5 && (g_gbt_done || !g_gbt_ok)) return;
    if (ph == 4 && BS.sub == SUB_DEAD) return;
    if (!g_gbt_ok) { g_gbt_ok = 1; g_gbt_p0[0] = EN.hx; g_gbt_p0[1] = EN.hy; g_gbt_f0 = EN.hyaw; for (int k = 0; k < g_nwch; k++) if (g_wch[k] >= 0 && g_wch[k] < (int)nInst && !g_wch_have[k]) { memcpy(g_wch_orig[k], insts[g_wch[k]].m, sizeof g_wch_orig[k]); g_wch_have[k] = 1; } { char t_[200]; snprintf(t_, sizeof t_, "gilbert table: %d bed meshes, first at (%.2f %.2f %.2f), Gilbert at (%.2f %.2f %.2f) offset %.2f %.2f", g_nwch, g_nwch ? g_wch_orig[0][12] : 0.0f, g_nwch ? g_wch_orig[0][13] : 0.0f, g_nwch ? g_wch_orig[0][14] : 0.0f, EN.p.x, EN.p.y, EN.p.z, g_gbb[0], g_gbb[1]); maplog("%s%s", t_, g_nwch ? "" : "  <- none: copy the re-converted level_ge_bossarena.bin"); } }
    float px, py, pz, pf, fall;
    if (ph == 4) { g_gbt_done = 0; px = EN.p.x; py = EN.p.y; pz = EN.p.z; pf = EN.face; g_gbt_last[0] = px; g_gbt_last[1] = py; g_gbt_last[2] = pz; g_gbt_last[3] = pf; fall = BS.sub == SUB_TRANS ? (EN.st / (EN.sdur > 0.1f ? EN.sdur : 1.0f) - 0.35f) / 0.4f : 0.0f; if (fall < 0.0f) fall = 0.0f; if (fall > 1.0f) fall = 1.0f; }
    else { px = g_gbt_last[0]; py = g_gbt_last[1]; pz = g_gbt_last[2]; pf = g_gbt_last[3]; fall = 1.0f; g_gbt_done = 1; }
    float e = fall * fall * (3.0f - 2.0f * fall), ca = cosf(0.35f * e), sa = sinf(0.35f * e);
    if (e <= 0.0f) g_gbt_fx = 0; else if (!g_gbt_fx) { g_gbt_fx = 1; snd_play_at(S_CB_IMPACT, px, py, 1.5f); g_shake = 0.5f; for (int q = 0; q < 8; q++) { float a_ = frand() * 6.2832f, r_ = frand() * 1.6f; smoke_puff(px + cosf(a_) * r_, py + sinf(a_) * r_, pz - 0.5f, 1.0f); } }      // the bed crashes down
    float th = pf - g_gbt_f0 + g_gbb[2] * 0.0174533f, c = cosf(th), sn = sinf(th);      // g_gbb[2] = the bed's extra turn in degrees
    for (int k = 0; k < g_nwch; k++) {
        if (g_wch[k] < 0 || g_wch[k] >= (int)nInst || !g_wch_have[k]) continue;
        float *m = insts[g_wch[k]].m; const float *o = g_wch_orig[k];
        for (int col = 0; col < 3; col++) { float x = o[col * 4], y = o[col * 4 + 1], z = o[col * 4 + 2]; float rx = c * x - sn * y, ry = sn * x + c * y; m[col * 4] = rx; m[col * 4 + 1] = ry * ca - z * sa; m[col * 4 + 2] = ry * sa + z * ca; }
        float tx = o[12] - g_gbt_p0[0], ty = o[13] - g_gbt_p0[1];
        m[12] = px + c * tx - sn * ty + g_gbb[1] * cosf(pf); m[13] = py + sn * tx + c * ty + g_gbb[1] * sinf(pf); m[14] = o[14] + g_gbb[0] + (pz - GB_Z_SIT) - 0.9f * e;
    }
}
static void gb_leap_step(void) {      // gb_ai: Gilbert's leap to the other floor: he is thrown along an arc from where he took off to where he lands, while the jump animation plays
    float f = EN.st / (EN.sdur > 0.1f ? EN.sdur : 1.0f), s = (f - 0.18f) / 0.44f; if (s <= 0.0f) return; if (s > 1.0f) s = 1.0f; float e = s * s * (3.0f - 2.0f * s);
    EN.p.x = g_gb_l0[0] + (g_gb_l1[0] - g_gb_l0[0]) * e; EN.p.y = g_gb_l0[1] + (g_gb_l1[1] - g_gb_l0[1]) * e;
    EN.p.z = s >= 1.0f ? g_gb_l1[2] : g_gb_l0[2] + (g_gb_l1[2] - g_gb_l0[2]) * e + 4.0f * s * (1.0f - s) * 2.4f; EN.p.vz = 0.0f; EN.p.grounded = s >= 1.0f;
}
static int cb_hard_on(void) { static int easy_ = -1; if (easy_ < 0) easy_ = fopen_exists("ux0:data/bbpsx/cb_easy.txt"); return !easy_ && cb_map() && BS.phase == 3 && BS.fight && EN.state != E_DEAD; }      // cb_hard: the harder Cleric Beast (an empty ux0:data/bbpsx/cb_easy.txt turns it off)
