// bosses/gehrman.c: Gehrman's own moves
// ---- gh_redo: what makes Gehrman fight like Gehrman and not like Gascoigne. The Burial Blade's two forms, a pistol that staggers, quicksteps, and from half health the Quickening (blue aura, ghost trails, speed) with an arcane blast that goes off on the seventh second.
static void gh_fx_reset(void) { memset(g_gwv, 0, sizeof g_gwv); memset(g_gring, 0, sizeof g_gring); memset(g_gbl, 0, sizeof g_gbl); g_gh_arc_cd = 14.0f; g_gh_pull_cd = 4.0f; g_gh_step_cd = 0.0f; g_gh_seq = 0; g_gh_seq_t = 0.0f; g_gh_qdone = 0; g_gh_shit = 0; for (int i = 0; i < 6; i++) g_gh_tr[i][3] = 99.0f; g_pl_pull[0] = g_pl_pull[1] = 0.0f; }
static void gh_ring_add(float x, float y, float z, float sp, float dm) { for (int i = 0; i < 4; i++) if (!g_gring[i].a) { GhRing *r = &g_gring[i]; r->x = x; r->y = y; r->z = z; r->r = 0.6f; r->sp = sp; r->dm = dm; r->t = 0.0f; r->a = 1; r->hit = 0; return; } }
static void gh_blast_add(float x, float y, float z, float fuse) { for (int i = 0; i < 4; i++) if (!g_gbl[i].on) { g_gbl[i].x = x; g_gbl[i].y = y; g_gbl[i].z = z; g_gbl[i].fuse = fuse; g_gbl[i].on = 1; return; } }
static float gh_fx_tick(float dt, const Player *pl, int invuln) {      // every frame of the fight: cooldowns, gusts, ground blasts, the Quickening's aura and ghost trails
    float dmg = 0.0f;
    for (int i = 0; i < 3; i++) { GhWave *w = &g_gwv[i]; if (!w->on) continue;      /* gh_wave: a crescent of pale light, 3.4 m wide, flying 16 m a second for 1.3 s; it hits once, and a roll goes through it */
        w->t += dt; w->x += w->dx * 16.0f * dt; w->y += w->dy * 16.0f * dt; if (w->t > 1.3f) { w->on = 0; continue; }
        for (int q = -3; q <= 3; q++) { float s_ = q * 0.55f, b_ = 0.22f * s_ * s_; float px_ = w->x - w->dy * s_ - w->dx * b_, py_ = w->y + w->dx * s_ - w->dy * b_; glow_add_c(px_, py_, w->z + 1.05f, 0.55f - 0.05f * (q < 0 ? -q : q), 1); if (frand() < 0.5f) spark_spawn(px_ + (frand() - 0.5f) * 0.3f, py_ + (frand() - 0.5f) * 0.3f, w->z + 0.7f + frand() * 0.8f, 0.1f); }
        if (!w->hit && !invuln) { float rx_ = pl->x - w->x, ry_ = pl->y - w->y, al_ = rx_ * w->dx + ry_ * w->dy, la_ = -rx_ * w->dy + ry_ * w->dx; if (fabsf(al_) < 0.9f && fabsf(la_) < 1.8f && fabsf(pl->z - w->z) < 2.0f) { w->hit = 1; dmg += 22.0f; } } }
    if (g_gh_arc_cd > 0.0f) g_gh_arc_cd -= dt; if (g_gh_pull_cd > 0.0f) g_gh_pull_cd -= dt; if (g_gh_step_cd > 0.0f) g_gh_step_cd -= dt;
    for (int i = 0; i < 4; i++) { GhRing *r = &g_gring[i]; if (!r->a) continue; r->t += dt; r->r += r->sp * dt; if (r->t > 1.3f) { r->a = 0; continue; }
        int ns = 5 + (int)(r->r * 0.9f); for (int q = 0; q < ns; q++) { float a_ = frand() * 6.2832f; spark_spawn(r->x + cosf(a_) * r->r, r->y + sinf(a_) * r->r, r->z + 0.15f + frand() * 0.35f, 0.12f); }
        if (frand() < 0.5f) { float a_ = frand() * 6.2832f; smoke_puff(r->x + cosf(a_) * r->r, r->y + sinf(a_) * r->r, r->z + 0.1f, 0.7f); }
        float d_ = hypotf(pl->x - r->x, pl->y - r->y);
        if (!r->hit && !invuln && r->dm > 0.0f && fabsf(d_ - r->r) < 0.8f && fabsf(pl->z - r->z) < 1.1f) { r->hit = 1; dmg += r->dm; if (d_ > 0.1f) { g_pl_pull[0] += (pl->x - r->x) / d_ * 1.1f; g_pl_pull[1] += (pl->y - r->y) / d_ * 1.1f; } }
    }
    for (int i = 0; i < 4; i++) { GhBlast *b = &g_gbl[i]; if (!b->on) continue; b->fuse -= dt;
        for (int q = 0; q < 5; q++) { float a_ = frand() * 6.2832f; spark_spawn(b->x + cosf(a_) * 2.0f, b->y + sinf(a_) * 2.0f, b->z + 0.15f, 0.1f); }
        glow_add_c(b->x, b->y, b->z + 0.3f, 0.5f + 1.3f * (1.0f - (b->fuse > 0.0f ? b->fuse : 0.0f)), 1);
        if (b->fuse <= 0.0f) { b->on = 0; ground_impact(b->x, b->y, b->z, 0.8f); for (int q = 0; q < 14; q++) spark_spawn(b->x + (frand() - 0.5f) * 3.0f, b->y + (frand() - 0.5f) * 3.0f, b->z + 0.3f + frand() * 1.6f, 0.15f); snd_play_at(S_CB_IMPACT, b->x, b->y, 1.2f);
            if (!invuln && hypotf(pl->x - b->x, pl->y - b->y) < 2.1f && fabsf(pl->z - b->z) < 1.6f) dmg += 24.0f; }
    }
    if (g_gh_seq > 0) { g_gh_seq_t -= dt; if (g_gh_seq_t <= 0.0f) { gh_blast_add(pl->x, pl->y, pl->z, 0.95f); g_gh_seq--; g_gh_seq_t = 0.7f; } }
    if (g_gh_torch && BS.fight && EN.state != E_DEAD) {      // the Quickening: a blue aura, and the places he has just been glow behind him
        glow_add_c(EN.p.x, EN.p.y, EN.p.z + 1.1f, 1.5f + 0.25f * sinf(g_glow_t * 9.0f), 1);
        if (frand() < 14.0f * dt) spark_spawn(EN.p.x + (frand() - 0.5f) * 0.9f, EN.p.y + (frand() - 0.5f) * 0.9f, EN.p.z + 0.2f + frand() * 1.7f, 0.1f);
        if (hypotf(EN.p.x - g_gh_lx, EN.p.y - g_gh_ly) > 0.7f) { for (int i = 5; i > 0; i--) memcpy(g_gh_tr[i], g_gh_tr[i - 1], sizeof g_gh_tr[i]); g_gh_tr[0][0] = EN.p.x; g_gh_tr[0][1] = EN.p.y; g_gh_tr[0][2] = EN.p.z; g_gh_tr[0][3] = 0.0f; g_gh_lx = EN.p.x; g_gh_ly = EN.p.y; }
        for (int i = 0; i < 6; i++) { g_gh_tr[i][3] += dt; if (g_gh_tr[i][3] < 0.4f) glow_add_c(g_gh_tr[i][0], g_gh_tr[i][1], g_gh_tr[i][2] + 1.0f, 0.95f * (1.0f - g_gh_tr[i][3] / 0.4f), 1); }
    }
    return dmg;
}
static float gh_arms_t(int a) {      /* gh_arms: the moment of an animation where his two hands are furthest apart (arms out), found once */
    static int ca_ = -2; static const void *ck_ = NULL; static float ct_ = 0.0f;
    if (a < 0) return 0.0f;
    if (ca_ != a || ck_ != (const void *)ENEMY.anim) {
        ca_ = a; ck_ = (const void *)ENEMY.anim; ct_ = 0.0f; const HAnim *A = &ENEMY.anim[a];
        if (A->m && A->nf >= 4 && ENEMY.nAt >= 2) { size_t per = (size_t)(ENEMY.nB + ENEMY.nAt) * 12; float best = -1.0f; for (uint32_t f = 0; f < A->nf; f++) { const float *p = A->m + f * per + (size_t)ENEMY.nB * 12, *q = p + 12; float d = (p[3]-q[3])*(p[3]-q[3]) + (p[7]-q[7])*(p[7]-q[7]) + (p[11]-q[11])*(p[11]-q[11]); if (d > best) { best = d; ct_ = (float)f / A->fps; } } }
        { char t_[100]; snprintf(t_, sizeof t_, "gehrman: arms out at %.2f s of anim %d", ct_, a); maplog("%s%s", t_, ""); }
    }
    return ct_;
}
static float gh_move_fx(const BMove *m, float f, float dt, const Player *pl, int invuln, float dist) {      // the move being played: what its flags add
    float dmg = 0.0f, cs = cosf(EN.face), sn = sinf(EN.face); int imp = m->nwin > 0 ? (f >= m->win[0][0]) : (f >= 0.6f);
    if (m->fl & BF_PULL) {      // the scythe pull: a chain of light from the blade drags you in while he winds up
        if (f > 0.10f && f < 0.45f) {
            float hd[3]; boss_fx_tip(&ENEMY, EN.p.x, EN.p.y, EN.p.z, EN.face, hd);
            for (int q = 0; q < 5; q++) { float k_ = (q + frand()) / 5.0f; spark_spawn(hd[0] + (pl->x - hd[0]) * k_, hd[1] + (pl->y - hd[1]) * k_, hd[2] + (pl->z + 1.1f - hd[2]) * k_, 0.1f); }
            if (!invuln && dist > 2.1f && boss_los(pl)) { float st_ = dist - 2.0f; if (st_ > 13.0f * dt) st_ = 13.0f * dt; g_pl_pull[0] -= (pl->x - EN.p.x) / dist * st_; g_pl_pull[1] -= (pl->y - EN.p.y) / dist * st_; }
        }
    }
    if ((m->fl & BF_WAVE) && g_gh_torch && imp && !(EN.hits & 0x10)) {      /* gh_wave: below half health the wide swings throw a crescent of light along the way he faces */
        EN.hits |= 0x10; for (int i = 0; i < 3; i++) if (!g_gwv[i].on) { GhWave *w = &g_gwv[i]; w->on = 1; w->hit = 0; w->t = 0.0f; w->dx = cs; w->dy = sn; w->x = EN.p.x + cs * 1.2f; w->y = EN.p.y + sn * 1.2f; w->z = EN.p.z; snd_play_at(S_BOSS_SWING, EN.p.x, EN.p.y, 1.4f); break; } }
    if (m->fl & BF_CHARGE) {      // the charged slam: light gathers in the blade, then a shockwave rolls out from where it lands
        if (f < 0.5f) { float hd[3]; boss_fx_tip(&ENEMY, EN.p.x, EN.p.y, EN.p.z, EN.face, hd); glow_add_c(hd[0], hd[1], hd[2], 0.3f + 1.2f * f * 2.0f, 1); if (frand() < 0.6f) spark_spawn(hd[0] + (frand() - 0.5f) * 0.4f, hd[1] + (frand() - 0.5f) * 0.4f, hd[2] + (frand() - 0.5f) * 0.4f, 0.1f); }
        if (imp && !(EN.hits & 0x20)) { EN.hits |= 0x20; gh_ring_add(EN.p.x + cs * 1.4f, EN.p.y + sn * 1.4f, EN.p.z, 8.0f, 18.0f); g_shake = g_shake > 0.5f ? g_shake : 0.5f; }
    }
    if (m->fl & BF_GUST) {      // the leap: it lands and the wind rolls out in two rings (below a quarter health the ground then blasts where you stand, three times)
        if (imp && !(EN.hits & 0x20)) { EN.hits |= 0x20; gh_ring_add(EN.p.x, EN.p.y, EN.p.z, 6.5f, 13.0f); gh_ring_add(EN.p.x, EN.p.y, EN.p.z, 9.5f, 13.0f); snd_play_at(S_CB_IMPACT, EN.p.x, EN.p.y, 1.3f); g_shake = g_shake > 0.6f ? g_shake : 0.6f; if (g_gh_torch && EN.hp < GH_HP * 0.25f) { g_gh_seq = 3; g_gh_seq_t = 0.35f; } }
    }
    if (m->fl & BF_AIM) {      // the aimed shot: the pistol hand glows for the second he takes to line it up
        float sf_ = m->shot_f < 1.0f ? m->shot_f : 0.5f; if (f < sf_) { glow_add_c(EN.p.x + cs * 0.5f, EN.p.y + sn * 0.5f, EN.p.z + 1.3f, 0.2f + 0.9f * f / sf_, 1); if (frand() < 0.5f) spark_spawn(EN.p.x + cs * 0.6f + (frand() - 0.5f) * 0.3f, EN.p.y + sn * 0.6f + (frand() - 0.5f) * 0.3f, EN.p.z + 1.3f + (frand() - 0.5f) * 0.3f, 0.09f); }
    }
    if (m->fl & BF_QUICK) {      // the power-up: he screams, the shock throws you back
        glow_add_c(EN.p.x, EN.p.y, EN.p.z + 1.2f, 0.8f + 2.0f * f, 1); if (frand() < 0.8f) spark_spawn(EN.p.x + (frand() - 0.5f) * 1.2f, EN.p.y + (frand() - 0.5f) * 1.2f, EN.p.z + 0.2f + frand() * 1.8f, 0.12f);
        if (f > 0.4f && !(EN.hits & 0x40)) { EN.hits |= 0x40; gh_ring_add(EN.p.x, EN.p.y, EN.p.z, 11.0f, 8.0f); snd_play_at_p(S_BOSS_YELL, EN.p.x, EN.p.y, 2.4f, 0.7f); g_shake = 0.9f; for (int q = 0; q < 16; q++) spark_spawn(EN.p.x + (frand() - 0.5f) * 1.4f, EN.p.y + (frand() - 0.5f) * 1.4f, EN.p.z + 0.2f + frand() * 1.8f, 0.14f); }
        if (f > 0.4f && f < 0.65f && dist < 6.0f && dist > 0.1f) { g_pl_pull[0] += (pl->x - EN.p.x) / dist * 8.0f * dt; g_pl_pull[1] += (pl->y - EN.p.y) / dist * 8.0f * dt; }
    }
    if (m->fl & BF_ARC) {      // the arcane blast: he stands with his power gathering for six seconds, the ring on the ground shows how far it reaches, and it goes off on the seventh
        const float R_ = 7.5f; float t_ = EN.st, k_ = t_ / 7.0f; if (k_ > 1.0f) k_ = 1.0f;
        { float L_ = en_len(m->a) - 0.04f; if (L_ > 0.1f && EN.t_cur > L_) EN.t_cur = L_; }      /* the arcane blast plays the same animation as his Quickening (the Transform): it plays through once and the last pose is held while the power gathers */
        glow_add_c(EN.p.x, EN.p.y, EN.p.z + 1.3f, 0.8f + 2.8f * k_, 1);
        for (int q = 0; q < 2; q++) { float a_ = frand() * 6.2832f, r_ = 3.5f * (1.0f - k_) + 0.6f; spark_spawn(EN.p.x + cosf(a_) * r_, EN.p.y + sinf(a_) * r_, EN.p.z + 0.3f + frand() * 1.8f, 0.1f); }
        for (int q = 0; q < 6; q++) { float a_ = frand() * 6.2832f; spark_spawn(EN.p.x + cosf(a_) * R_, EN.p.y + sinf(a_) * R_, EN.p.z + 0.15f, 0.1f); }
        if (t_ >= 7.0f && !(EN.hits & 0x100)) { EN.hits |= 0x100; ground_impact(EN.p.x, EN.p.y, EN.p.z, 1.6f); gh_ring_add(EN.p.x, EN.p.y, EN.p.z, 14.0f, 0.0f); g_shake = 1.0f; snd_play_at(S_CB_IMPACT, EN.p.x, EN.p.y, 2.0f);
            for (int q = 0; q < 30; q++) { float a_ = frand() * 6.2832f, r_ = frand() * R_; spark_spawn(EN.p.x + cosf(a_) * r_, EN.p.y + sinf(a_) * r_, EN.p.z + 0.3f + frand() * 2.0f, 0.16f); }
            if (!invuln && dist < R_ && fabsf(pl->z - EN.p.z) < 3.0f) dmg += 52.0f; }
    }
    return dmg;
}
