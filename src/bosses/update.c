// bosses/update.c: the boss update
static float boss_update(float dt, const Player *pl, int invuln) {
    float dmg = 0.0f, mx = 0.0f, my = 0.0f;
    if (g_nbrk && ((BS.phase >= 2 && !strcasecmp(cur_map, "gascoignearena")) || (cb_map() && BS.phase == 3)) && EN.state != E_DEAD && (BS.sub == SUB_CHASE || BS.sub == SUB_ATTACK)) { static float tcd_ = 0.0f; tcd_ -= dt; if (tcd_ <= 0.0f) for (int k = 1; k <= (cb_map() ? 3 : 2); k++) { float d_ = 1.3f * (float)k; if (brk_boss(EN.p.x + cosf(EN.face) * d_, EN.p.y + sinf(EN.face) * d_, EN.p.z + 0.9f, cb_map() ? 1.2f : 0.8f, EN.p.x, EN.p.y)) { tcd_ = 0.7f; break; } } }      // brk_tomb: beast Gascoigne charges through the tombstones in his way
    {   // footfalls: a thud each time a foot of the run cycle lands
        static float lph_ = -1.0f; const BPhase *Q = &BPH[BS.phase];
        if (Q->nstr && Q->runlen > 0.0f && EN.state != E_DEAD && EN.a_cur == Q->run && EN.blend < 0.5f && (BS.sub == SUB_CHASE || BS.sub == SUB_ATTACK)) {
            float ph = fmodf(EN.t_cur, Q->runlen); if (ph < 0.0f) ph += Q->runlen;
            if (lph_ >= 0.0f) for (int k = 0; k < Q->nstr; k++) {
                float sk = Q->str[k]; int hit = ph >= lph_ ? (sk > lph_ && sk <= ph) : (sk > lph_ || sk <= ph);
                if (hit) snd_play_at(cb_map() ? S_CB_STEP : (BS.phase >= 2 ? S_BEAST_STEP : S_BOSS_STEP), EN.p.x, EN.p.y, cb_map() ? 1.6f : (BS.phase >= 2 ? 1.2f : 0.8f));
            }
            lph_ = ph;
        } else lph_ = -1.0f;
    }
    float dx = pl->x - EN.p.x, dy = pl->y - EN.p.y, dist = sqrtf(dx * dx + dy * dy), want = atan2f(dy, dx);
    float ad = want - EN.face; while (ad > 3.14159265f) ad -= 6.28318531f; while (ad < -3.14159265f) ad += 6.28318531f;
    int cbh = cb_hard_on(), cbp2 = cbh && EN.hp < EN.hp_max * 0.5f;
    static int ghe_ = -1; if (ghe_ < 0) ghe_ = fopen_exists("ux0:data/bbpsx/gh_easy.txt");
    int ghh = !ghe_ && gh_map() && BS.fight && EN.state != E_DEAD, ghp2 = ghh && g_gh_torch;      /* gh_hard (gh_easy.txt turns it off) */
    static int gbe_ = -1; if (gbe_ < 0) gbe_ = fopen_exists("ux0:data/bbpsx/gb_easy.txt");      /* gb_ai: the harder, faster Gilbert (an empty gb_easy.txt turns it off) */
    int gbf = !gbe_ && gb_map() && BS.phase == 5 && BS.fight && EN.state != E_DEAD, gbp2 = gbf && EN.hp < GB_HP * 0.5f, gbl = gbf ? boss_los(pl) : 1;
    if (!gbf) { g_gb_leap = 0; g_gb_chain = 0; g_gb_lcd = 2.0f; } else if (g_gb_leap && BS.sub != SUB_ATTACK) g_gb_leap = 0;
    if (!ghh && !gbf) { g_gh_chain = 0; g_gh_punish = 0.0f; g_gh_atkn = 0; g_pl_heal_go = g_pl_shot_go = g_pl_atk_go = 0; for (int q_ = 0; q_ < 4; q_++) g_ghf[q_].t = 0.0f; }
    else if (ghh) {
        if (g_gh_pcd > 0.0f) g_gh_pcd -= dt;
        if (g_gh_atkwin > 0.0f) { g_gh_atkwin -= dt; if (g_gh_atkwin <= 0.0f) g_gh_atkn = 0; }
        if (g_pl_atk_go) { g_gh_atkn += g_pl_atk_go; g_pl_atk_go = 0; g_gh_atkwin = 3.0f; }
        int ev_ = 0; float dl_ = 0.3f;
        if (g_pl_roll_go) { g_pl_roll_go = 0; if (frand() < (ghp2 ? 0.7f : 0.5f)) { ev_ = 1; dl_ = 0.25f + frand() * 0.2f; } }      /* you rolled: he strikes where you land */
        if (g_pl_heal_go) { g_pl_heal_go = 0; if (frand() < 0.8f) { ev_ = 1; dl_ = 0.15f; } }      /* you drank: he punishes it */
        if (g_pl_shot_go) { g_pl_shot_go = 0; if (frand() < 0.4f) { ev_ = 1; dl_ = 0.2f; } }      /* you fired: he lunges at you */
        if (ev_ && BS.sub == SUB_CHASE && g_gh_punish <= 0.0f && g_gh_pcd <= 0.0f) { g_gh_punish = dl_; g_gh_pcd = ghp2 ? 1.4f : 2.2f; }
        for (int q_ = 0; q_ < 4; q_++) { GhFire *f_ = &g_ghf[q_]; if (f_->t <= 0.0f) continue; f_->t -= dt;      /* the burning ground */
            if (frand() < 7.0f * dt) fire_spawn(f_->x + (frand() - 0.5f) * 1.7f, f_->y + (frand() - 0.5f) * 1.7f, f_->z + 0.05f, 0.45f + frand() * 0.35f);
            if (frand() < 4.0f * dt) ember_spawn(f_->x + (frand() - 0.5f) * 1.6f, f_->y + (frand() - 0.5f) * 1.6f, f_->z + 0.2f, 0.12f);
            { float fd_ = f_->t < 1.0f ? f_->t : 1.0f; glow_add(f_->x, f_->y, f_->z + 0.45f, 1.3f * fd_); }
            f_->tick -= dt; if (f_->tick <= 0.0f && !invuln && hypotf(pl->x - f_->x, pl->y - f_->y) < 1.1f && fabsf(pl->z - f_->z) < 1.6f) { f_->tick = 0.6f; g_burn_dmg += 7.0f; }
        }
    }
    if (gh_map() && BS.sub != SUB_DEAD) dmg += gh_fx_tick(dt, pl, invuln);
    if (rl_map() && g_rom_have) { dmg += rom_tick(dt, pl, invuln); if (BS.sub != SUB_DEAD) dmg += moon_fx_tick(dt, pl, invuln); }      /* rom_fight (the bursts from the ground are the Moon Presence's water spouts) */
    if (moon_map() && g_moon_have && BS.sub != SUB_DEAD) dmg += moon_fx_tick(dt, pl, invuln);      /* moon_unique */      // gh_redo
    if (gbf) {      // gb_ai: phase 2: the fire he leaves behind burns on the library floor
        if (g_gb_lcd > 0.0f) g_gb_lcd -= dt;
        for (int q_ = 0; q_ < 4; q_++) { GhFire *f_ = &g_ghf[q_]; if (f_->t <= 0.0f) continue; f_->t -= dt;
            if (frand() < 7.0f * dt) fire_spawn(f_->x + (frand() - 0.5f) * 1.7f, f_->y + (frand() - 0.5f) * 1.7f, f_->z + 0.05f, 0.45f + frand() * 0.35f);
            if (frand() < 4.0f * dt) ember_spawn(f_->x + (frand() - 0.5f) * 1.6f, f_->y + (frand() - 0.5f) * 1.6f, f_->z + 0.2f, 0.12f);
            { float fd_ = f_->t < 1.0f ? f_->t : 1.0f; glow_add(f_->x, f_->y, f_->z + 0.45f, 1.3f * fd_); }
            f_->tick -= dt; if (f_->tick <= 0.0f && !invuln && hypotf(pl->x - f_->x, pl->y - f_->y) < 1.1f && fabsf(pl->z - f_->z) < 1.6f) { f_->tick = 0.6f; g_burn_dmg += 7.0f; } }
    }
    if (cbh && cbp2 && !g_cb_p2) { g_cb_p2 = 1; snd_play_at(S_CB_ROAR, EN.p.x, EN.p.y, 1.8f); cb_roar_shake(1.0f); EN.cool = 0.0f; maplog("cleric: second phase (longer combos, more lunges)%s%s", "", ""); }
    if (!cbh) { g_pl_roll_go = 0; if (!cb_map() || BS.sub == SUB_WAIT) { g_cb_intro = 0; g_cb_chain = 0; g_cb_p2 = 0; g_cb_punish = 0.0f; g_cb_rate_x = 1.0f; } }
    if (cbh) { if (g_cb_pcd > 0.0f) g_cb_pcd -= dt; if (g_pl_roll_go) { g_pl_roll_go = 0; if (BS.sub == SUB_CHASE && g_cb_punish <= 0.0f && g_cb_pcd <= 0.0f && frand() < (cbp2 ? 0.6f : 0.35f)) { g_cb_punish = 0.3f + frand() * 0.25f; g_cb_pcd = cbp2 ? 3.0f : 4.5f; } } }
    if (g_ar_beam_cd > 0.0f) g_ar_beam_cd -= dt; if (g_ar_hop_cd > 0.0f) g_ar_hop_cd -= dt;
    if (g_mp_drain_cd > 0.0f) g_mp_drain_cd -= dt; if (g_mp_open_t > 0.0f) g_mp_open_t -= dt;
    if (g_mp_drain && BS.sub != SUB_ATTACK) { if (g_mp_drain == 2) { EN.cool = 4.5f; g_mp_open_t = 4.5f; g_cb_chain = 0; } g_mp_drain = 0; }      /* real_feel: after the drain he stands open for a few seconds: that is when you win the blood back */
    if (EN.cool > 0.0f) EN.cool -= dt;
    if (EN.dmg_t > 0.0f) { EN.dmg_t -= dt; if (EN.dmg_t <= 0.0f) EN.dmg_sum = 0; }
    if (BS.armor > 0.0f) BS.armor -= dt;
    if (BS.poise > 0.0f) { BS.poise -= 25.0f * dt; if (BS.poise < 0.0f) BS.poise = 0.0f; }
    { float tg = (BS.sub != SUB_DEAD && !bb_map() && !gh_map()) ? 1.0f : 0.0f; BS.fog += (tg > BS.fog ? 1.0f : -1.0f) * 1.2f * dt; if (BS.fog > 1.0f) BS.fog = 1.0f; if (BS.fog < 0.0f) BS.fog = 0.0f; if (fabsf(tg - BS.fog) < 0.02f) BS.fog = tg; }
    int wa = -1; float wt = 0.0f;
    const BPhase *P = &BPH[BS.phase];
    switch (BS.sub) {
    case SUB_WAIT:
        en_play(P->idle, ANIM_BLEND, 0);
        if (g_cut_t >= 0.0f && g_cut_gas) {      // gas_intro: his own two scene animations, in step with the sequence
            float t_ = g_cut_t; int a_ = -1; const char *nm_ = t_ < 36.27f ? "AnimGas_SceneP1" : "AnimGas_SceneExhale";
            for (uint32_t k_ = 0; k_ < ENEMY.nA; k_++) if (!strcmp(ENEMY.anim[k_].name, nm_)) { a_ = (int)k_; break; }
            { static int lg_ = -1; if (lg_ != (t_ < 36.27f)) { lg_ = (t_ < 36.27f); GILOG("gi: gas anim %s idx %d of %d, t %.1f", nm_, a_, (int)ENEMY.nA, t_); } }
            if (a_ >= 0 && a_ < (int)ENEMY.nA) { EN.a_prev = -1; EN.a_cur = a_; EN.t_cur = t_ < 36.27f ? t_ : t_ - 36.27f; EN.blend = 0.0f; }
            EN.p.x = GI_X + g_gio[0]; EN.p.y = GI_Y + g_gio[1]; EN.p.z = g_gi_z + g_gio[2]; EN.face = gi_face(t_); break; }      // gas_intro: he stands where the sequence has him
        if (g_gi_req || (!g_gi_done && !cb_map() && GAS_ALIVE && !strcasecmp(cur_map, "gascoignearena") && dist < BOSS_TRIGGER && fabsf(pl->z - EN.p.z) < 4.0f)) { g_gi_req = 0; g_gi_done = 1; g_cut_t = 0.0f; g_cut_gas = 1; gi_snd_load(); music_boss(4); g_gi_z = EN.p.z; gi_cfg(); { float f1_ = -99, f2_ = -99, f3_ = -99, f4_ = -99; int o1_ = cw_floor(&world, GI_X, GI_Y, g_gi_z + 1.0f, &f1_), o2_ = cw_floor(&world, GI_X, GI_Y, g_gi_z - 0.5f, &f2_), o3_ = cw_floor(&world, GI_X, GI_Y, g_gi_z - 2.0f, &f3_), o4_ = cw_floor(&world, GI_X, GI_Y, 20.0f, &f4_); GILOG("gi: floor at rig: home z %.2f | below+1: %d %.2f | below-0.5: %d %.2f | below-2: %d %.2f | top: %d %.2f", g_gi_z, o1_, f1_, o2_, f2_, o3_, f3_, o4_, f4_); GILOG("gi: offsets %.2f %.2f %.2f | %.2f %.2f %.2f", g_gio[0], g_gio[1], g_gio[2], g_gio[3], g_gio[4], g_gio[5]); } EN.p.x = GI_X + g_gio[0]; EN.p.y = GI_Y + g_gio[1]; EN.face = gi_face(0.0f); maplog("cutscene: gas intro%s%s", "", ""); break; }
        if (dist < 28.0f) turn_to(&EN.face, want, 0.8f * dt);
        if (!gh_map() && (g_cb_hide ? hypotf(pl->x - CB_HOME_X, pl->y - CB_HOME_Y) : dist) < BOSS_TRIGGER && (g_cb_hide || fabsf(pl->z - EN.p.z) < 4.0f)) { BS.fight = 1; music_boss(1); BS.sub = SUB_CHASE; EN.state = E_CHASE; EN.cool = 1.2f; snd_play(S_FOG, 1.0f); if (cb_map()) snd_play_at(S_CB_HOWL, EN.p.x, EN.p.y, 1.6f);
            if (cb_map() && !rom_map() && BS.phase == 3 && !fopen_exists("ux0:data/bbpsx/cb_nointro.txt")) {      // cb_intro: he leaps in from where he stood and lands in front of you, then roars
                int kj_ = -1; for (int i = 0; i < P->n; i++) if (P->m[i].fl & BF_GAP) { kj_ = i; break; }
                if (g_cb_hide && kj_ < 0) { g_cb_hide = 0; EN.p.x = CB_HOME_X; EN.p.y = CB_HOME_Y; }
                if (kj_ >= 0) { g_cb_hide = 0; EN.face = want; g_cb_intro = 1; g_cb_landed = 0; { float ln_ = P->m[kj_].len > 0.3f ? P->m[kj_].len : 1.0f, sd_ = dist / 14.0f; if (sd_ < ln_) sd_ = ln_; g_cb_rate_x = ln_ / sd_; } boss_start_move(kj_, dist); { char t_[100]; snprintf(t_, sizeof t_, "cleric: intro leap from %.1f m", dist); maplog("%s%s", t_, ""); } }
            } }
        break;
    case SUB_CHASE: {
        EN.state = E_CHASE;
        if (rl_map() && g_rom_have && g_rm_stage == 0 && !g_rm_fade) { float ta_ = want - EN.face; while (ta_ > 3.14159265f) ta_ -= 6.28318531f; while (ta_ < -3.14159265f) ta_ += 6.28318531f; turn_to(&EN.face, want, 0.7f * dt); EN.vx = EN.vy = 0.0f; if (fabsf(ta_) > 0.1f && P->run >= 0) en_play(P->run, ANIM_BLEND, 0); else if (EN.a_idle >= 0) en_play(EN.a_idle, ANIM_BLEND, 0); break; }      /* (turning: she walks her legs round as she turns, and idles once she faces you) */      /* rom_fight: phase one she stays where she is and lets her children come; she wakes when she is hurt enough to vanish */
        turn_to(&EN.face, want, ((rl_map() && g_rom_have) ? 0.7f : (cbh ? (cbp2 ? 10.0f : 8.5f) : (gbf ? (gbp2 ? 10.0f : 8.5f) : (BS.phase >= 2 ? 7.5f : 5.5f)))) * dt);      /* rom_fight: she walks round slowly */
        if (BS.pend) { boss_begin_trans(); break; }
        int started = 0;
        if (ghh && g_gh_torch && !g_gh_qdone && BS.phase == 1) { g_gh_qdone = 1; for (int i = 0; i < P->n; i++) if (P->m[i].fl & BF_QUICK) { boss_start_move(i, dist); started = 1; maplog("gehrman: the Quickening%s%s", "", ""); break; } }      // gh_redo: at half health he screams and the blue aura comes on
        if (!started && ghh && g_pl_windup && dist < 4.5f && fabsf(ad) < 1.3f && g_gh_step_cd <= 0.0f && frand() < 7.0f * dt) {      // gh_redo: you wind up a swing: he quicksteps out of it
            int ks_[8], nk_ = 0; for (int i = 0; i < P->n && nk_ < 8; i++) { const BMove *m = &P->m[i]; if ((m->fl & BF_STEP) && dist >= m->dmin && dist <= m->dmax) ks_[nk_++] = i; }
            g_gh_step_cd = ghp2 ? 1.4f : 2.2f; if (nk_ > 0) { boss_start_move(ks_[(int)(frand() * nk_) % nk_], dist); started = 1; maplog("gehrman: quickstep%s%s", "", ""); }
        }
        if (0 && g_pl_stagged && g_pvisc_n < 1 && dist <= 3.4f) { int kv = boss_pick_visc(dist); if (kv >= 0) { boss_start_move(kv, dist); BS.pvisc = 1; g_pvisc_go = 1; g_pvisc_n++; started = 1; } }      // the player is reeling: go for him
        if (!started && ghh && g_gh_punish > 0.0f) {      // gh_hard: you rolled / drank / fired - a beat later he strikes where you are
            g_gh_punish -= dt;
            if (g_gh_punish <= 0.0f && fabsf(ad) < 1.0f && !g_pl_stagged) {
                int kk_ = -1, ng_ = 0, ok_[16];
                for (int i = 0; i < P->n && i < 16; i++) { const BMove *m = &P->m[i]; if (m->fl & (BF_SHOOT | BF_BEHIND | BF_RETREAT | BF_GRAB | BF_ARC | BF_QUICK | BF_PULL | BF_CHARGE)) continue; if (m->fl & BF_GAP) { if (dist >= 3.2f && dist <= 11.0f) kk_ = i; continue; } if (dist >= m->dmin && dist <= m->dmax) ok_[ng_++] = i; }
                if (kk_ >= 0 && dist > 4.0f) { boss_start_move(kk_, dist); started = 1; }
                else if (ng_ > 0) { boss_start_move(ok_[(int)(frand() * ng_) % ng_], dist); started = 1; }
                else if (kk_ >= 0) { boss_start_move(kk_, dist); started = 1; }
                if (started) maplog("gehrman: punishes you%s%s", "", "");
            }
        }
        if (!started && ghh && g_gh_atkn >= 4 && dist < 3.4f && fabsf(ad) < 1.2f && !g_pl_stagged) {      // gh_hard: you have been swinging at him a while - he backs off out of reach
            int rk_ = -1; for (int i = 0; i < P->n; i++) { const BMove *m = &P->m[i]; if ((m->fl & BF_RETREAT) && dist >= m->dmin && dist <= m->dmax) { rk_ = i; if (frand() < 0.5f) break; } }
            g_gh_atkn = 0; if (rk_ >= 0) { boss_start_move(rk_, dist); started = 1; maplog("gehrman: backs off%s%s", "", ""); }
        }
        if (!started && cbh && g_cb_punish > 0.0f) {      // cb_hard: you rolled - a beat later he strikes where you landed
            g_cb_punish -= dt;
            if (g_cb_punish <= 0.0f && fabsf(ad) < 0.9f && !g_pl_stagged) {
                int kk_ = -1, ng_ = 0, ok_[16];
                for (int i = 0; i < P->n && i < 16; i++) { const BMove *m = &P->m[i]; if (m->fl & (BF_SHOOT | BF_BEHIND | BF_RETREAT | BF_GRAB)) continue; if (m->fl & BF_GAP) { if (dist >= 3.2f && dist <= 11.0f) kk_ = i; continue; } if (dist >= m->dmin && dist <= m->dmax) ok_[ng_++] = i; }
                if (ng_ > 0) { boss_start_move(ok_[(int)(frand() * ng_) % ng_], dist); started = 1; }
                else if (kk_ >= 0) { g_cb_rate_x = 1.3f; boss_start_move(kk_, dist); started = 1; }
                if (started) maplog("cleric: punishes the roll%s%s", "", "");
            }
        }
        if (!started && gbf && g_gb_lcd <= 0.0f && EN.cool <= 0.0f && !g_pl_stagged && fabsf(pl->z - EN.p.z) > 2.2f && fabsf(pl->z - EN.p.z) < 9.0f && dist < 22.0f) {      // gb_leap: you are on the other floor: he jumps to where you are (up the balcony or down to the ground), landing beside you
            int kj_ = -1; for (int i = 0; i < P->n; i++) if ((P->m[i].fl & BF_GAP) && (unsigned)P->m[i].a < ENEMY.nA && strstr(ENEMY.anim[P->m[i].a].name, "Jump")) { kj_ = i; break; }
            float bx_ = 0.0f, by_ = 0.0f, bz_ = 0.0f, bd_ = 1.0e9f; int ok_ = 0;
            for (int k_ = 0; kj_ >= 0 && k_ < 12; k_++) { float a_ = k_ * 0.5236f, tx_ = pl->x + cosf(a_) * 2.3f, ty_ = pl->y + sinf(a_) * 2.3f, fz_; if (!cw_floor(&world, tx_, ty_, pl->z + 1.5f, &fz_) || fabsf(fz_ - pl->z) > 0.6f) continue;
                float o_[3] = { pl->x, pl->y, pl->z + 1.0f }, v_[3] = { cosf(a_), sinf(a_), 0.0f }, th_; if (cw_raycast(&world, o_, v_, 2.3f, &th_)) continue;
                float d_ = hypotf(tx_ - EN.p.x, ty_ - EN.p.y); if (d_ < bd_) { bd_ = d_; bx_ = tx_; by_ = ty_; bz_ = fz_; ok_ = 1; } }
            if (ok_) { g_gb_leap = 1; g_gb_l0[0] = EN.p.x; g_gb_l0[1] = EN.p.y; g_gb_l0[2] = EN.p.z; g_gb_l1[0] = bx_; g_gb_l1[1] = by_; g_gb_l1[2] = bz_; g_gb_lcd = gbp2 ? 4.0f : 6.0f; EN.face = atan2f(by_ - EN.p.y, bx_ - EN.p.x); boss_start_move(kj_, dist); started = 1; { char t_[100]; snprintf(t_, sizeof t_, "gilbert: leaps %s, %.1f m", bz_ > EN.p.z ? "up" : "down", bd_); maplog("%s%s", t_, ""); } }
            else g_gb_lcd = 1.5f;
        }
        if (!started && EN.cool <= 0.0f && moon_map() && g_moon_have && BS.phase == 3 && g_mp_drain_cd <= 0.0f && !g_cb_intro && EN.hp < EN.hp_max * 0.7f && dist < 16.0f && !g_pl_stagged) {      /* real_feel: the Moon Presence's blood drain: a roar that takes you down to 1 health, all of it winnable back by hitting him */
            int rk_ = -1, ra_ = cpick(cb_char(), "Scream1"); for (int i = 0; i < P->n; i++) if (P->m[i].a == ra_ && ra_ >= 0) rk_ = i;
            g_mp_drain_cd = 45.0f;
            if (rk_ >= 0) { g_mp_drain = 1; g_cb_rate_x = 0.8f; boss_start_move(rk_, dist); snd_play_at(S_CB_ROAR, EN.p.x, EN.p.y, 1.8f); started = 1; maplog("moon presence: blood drain%s%s", "", ""); }
        }
        if (!started && EN.cool <= 0.0f) {
            float tot = 0.0f, wts[16];
            for (int i = 0; i < P->n; i++) {
                const BMove *m = &P->m[i]; float w = m->w;
                if (dist < m->dmin || dist > m->dmax) w = 0.0f;
                if (m->fl & BF_BEHIND) { if (fabsf(ad) < 1.9f) w = 0.0f; } else if (fabsf(ad) > 0.9f && !(m->fl & BF_RETREAT)) w = 0.0f;
                if (i == BS.last_mv) w *= 0.25f;
                if (gh_map() && !ghh && (m->fl & (BF_ARC | BF_QUICK))) w = 0.0f;
                if (ghh && (m->fl & BF_WAVE) && dist > 3.3f) { if (!g_gh_torch) w = 0.0f; else w *= 0.7f; }      /* gh_wave: from a distance only once the swings throw light */
                if (ghh) { if (m->fl & BF_QUICK) w = 0.0f; if ((m->fl & BF_PULL) && (g_gh_pull_cd > 0.0f || !boss_los(pl))) w = 0.0f; if (m->fl & BF_ARC) w = (ghp2 && BS.phase == 1 && g_gh_arc_cd <= 0.0f) ? 2.5f : 0.0f; }      // gh_redo
                if (g_amyg_on && ((m->fl & BF_BEAM) && (g_ar_beam_cd > 0.0f || g_ar_rng))) w = 0.0f;      // amyg_variety
                if (g_amyg_on && ((m->fl & BF_RETREAT) && (g_ar_hop_cd > 0.0f || g_ar_rng))) w = 0.0f;
                if (g_amyg_on && (m->fl & BF_RETREAT) && boss_back_free() < 2.6f) w = 0.0f;      // amyg_unstick: never hop backwards into a wall or corner
                if (gbf && (m->fl & BF_GAP)) { if (dist > 6.0f) w *= gbp2 ? 3.0f : 2.0f; if (!gbl) w = 0.0f; }      // gb_ai: he closes the gap fast, and never leaps at a wall
                if (cbh && (m->fl & BF_GAP) && dist > 7.0f) w *= cbp2 ? 3.5f : 2.2f; if (moon_map() && (m->fl & BF_GAP) && !(m->fl & BF_RETREAT) && dist > 3.5f) w *= 2.0f;      /* moon_moves: he dives in from a short way off too */      // cb_hard: he closes a gap far more often
                if (bb_map() && BS.nostag && (m->fl & BF_GAP)) w = 0.0f;      // never the jump straight after a visceral
                if (g_pl_windup && (m->fl & BF_SHOOT) && (m->fl & BF_PURE) && !(m->fl & BF_RETREAT)) w *= 4.0f;      // he reads your swing and shoots into it
                wts[i] = w; tot += w;
            }
            if (tot > 0.0f) {
                float r = frand() * tot; int k = 0;
                for (int i = 0; i < P->n; i++) { if (wts[i] <= 0.0f) continue; k = i; if (r < wts[i]) break; r -= wts[i]; }
                boss_start_move(k, dist); started = 1;
            }
        }
        if (!started) {
            static int close_ = 0; if (dist < 1.45f || g_mp_open_t > 0.0f) close_ = 1; else if (dist > 1.9f) close_ = 0;      // boss_near: run / idle with a dead band, so the animation does not flip every frame at the edge
            if (!close_) { float sp_ = g_pl_stagged ? 2.6f : (ghh ? 1.15f : moon_map() && !g_moon_form ? 1.1f : moon_map() ? 1.25f : gbf ? (gbp2 ? 1.3f : 1.15f) : 1.0f); mx = cosf(EN.face) * P->runv * sp_; my = sinf(EN.face) * P->runv * sp_; en_play(P->run, ANIM_BLEND, 0);
                if (g_amyg_on || gbf) {      // amyg_unstick (gilbert too: he also goes round a pillar or a stair when he cannot see you): he runs but does not get anywhere (a corner, a fence): after 0.7 s he side-steps along the freest direction for a moment
                    g_us_run += dt;
                    if (g_us_t > 0.0f) { g_us_t -= dt; mx = g_us_dx * P->runv; my = g_us_dy * P->runv; }
                    else if (g_us_run >= 0.7f) {
                        float mv_ = hypotf(EN.p.x - g_us_x, EN.p.y - g_us_y); g_us_x = EN.p.x; g_us_y = EN.p.y; g_us_run = 0.0f;
                        if ((mv_ < 0.3f || (gbf && !gbl)) && dist > 2.5f) {
                            float best_ = -1.0f, ba_ = EN.face; for (int k_ = 0; k_ < 8; k_++) { float a_ = EN.face + k_ * 0.785398f, fr_ = boss_free(a_, 6.0f); float tw_ = cosf(a_ - want); fr_ += 0.4f * tw_; if (fr_ > best_ && boss_free(a_, 6.0f) > 1.5f) { best_ = fr_; ba_ = a_; } }
                            g_us_dx = cosf(ba_); g_us_dy = sinf(ba_); g_us_t = 0.9f; maplog("amyg: stuck, steps out%s%s", "", "");
                        }
                    }
                }
            } else { en_play(P->idle, ANIM_BLEND, 0); g_us_run = 0.0f; g_us_x = EN.p.x; g_us_y = EN.p.y; g_us_t = 0.0f; }
        }
        break; }
    case SUB_ATTACK: {
        if (BS.pend && gb_map() && BS.phase == 4) { boss_begin_trans(); break; }      // gb_breakfree: tearing free cuts off whatever he was doing
        const BMove *m = &P->m[BS.mv]; { float wp_ = 1.0f; if (ghh && BS.phase == 1 && m->nwin > 0 && !(m->fl & (BF_SHOOT | BF_GAP | BF_QUICK | BF_ARC | BF_STEP))) { float f0_ = EN.st / EN.sdur; if (f0_ < m->win[0][0] * 0.8f) wp_ = 0.72f; else if (f0_ < m->win[m->nwin - 1][1]) wp_ = 1.45f; } EN.st += dt * wp_; g_gh_warp = wp_; }      /* gh_delay: the scythe is held back, then comes round much faster than it was raised (the real fight's delayed swings) */
        float f = EN.st / EN.sdur;
        float trk = (m->fl & BF_PURE) ? (m->shot_f < 1.0f ? m->shot_f : 0.5f) : 0.3f; if (cbh && !(m->fl & BF_GAP)) trk = cbp2 ? 0.5f : 0.42f;      // cb_hard: he keeps turning with you through the wind-up (the last part of the swing stays fixed)
        if (f < trk && !(m->fl & BF_RETREAT)) turn_to(&EN.face, want, ((rl_map() && g_rom_have) ? 0.7f : (cbh ? (cbp2 ? 9.0f : 7.5f) : (BS.phase >= 2 ? 6.0f : 5.0f))) * dt);      /* rom_fight: Rom turns slowly, even while winding up */
        if (g_cb_intro == 1) { float fh_ = cb_land_f(m), rem_ = EN.sdur * fh_ - EN.st; turn_to(&EN.face, want, 8.0f * dt); if (rem_ > 0.15f && dist > 0.1f) { float tr_ = dist - 3.0f; if (tr_ < 0.0f) tr_ = 0.0f; EN.vx = dx / dist * tr_ / rem_; EN.vy = dy / dist * tr_ / rem_; } else EN.vx = EN.vy = 0.0f; }      // cb_intro: he steers the leap to land a few metres in front of you
        mx = EN.vx; my = EN.vy;
        if (dist < ((moon_map() && g_moon_have) ? EN.bod * 0.45f : EN.bod + 0.4f) && (mx * dx + my * dy) > 0.0f) mx = my = 0.0f;      /* moon_shape: he comes right up to you (you can stand under him now) */
        if (g_gb_leap) mx = my = 0.0f;      // (gb_leap: the arc moves him, not the animation's own travel)
        if (g_amyg_on && (m->fl & BF_RETREAT) && boss_back_free() < 1.0f) mx = my = 0.0f;
        int aoe_ = !(m->fl & (BF_GRAB | BF_SHOOT | BF_RETREAT)) && !(gb_map() && BS.phase == 4) && (((m->fl & BF_GAP) && dist < 3.8f && fabsf(pl->z - EN.p.z) < 2.2f) || ((m->dmg >= 45.0f || (m->fl & BF_BODY)) && dist < 3.0f && fabsf(pl->z - EN.p.z) < 2.0f));      /* boss_aoe: jump landings and heavy swings hurt everything close round him, not only what the blade touches */
        int los_ = !(g_amyg_on || gbf) || boss_los(pl);      // amyg_los (and Gilbert: a pillar blocks his blows)
        for (int w = 0; w < m->nwin; w++)
            if (!g_cb_intro && los_ && f >= m->win[w][0] && f <= m->win[w][1] && !(EN.hits & (1 << w)) && (aoe_ || boss_connects(pl, m, dist) || (BS.pvisc && g_pl_stagged && dist < EN.bod + 2.6f))) { EN.hits |= 1 << w; if (aoe_) ground_impact(EN.p.x + cosf(EN.face) * 1.2f, EN.p.y + sinf(EN.face) * 1.2f, EN.p.z, 0.6f); if (!invuln) { int pv_ = BS.pvisc && g_pl_stagged; dmg += m->dmg * (pv_ ? BOSS_PVISC_MULT : 1.0f) * (gh_map() && g_gh_torch ? 1.35f : 1.0f) * (cbp2 ? 1.15f : 1.0f) * limb_atk_k(); if (pv_) g_pl_visc_hit = 1; } }
        if (gbf && (m->fl & BF_GAP) && !(EN.hits & 0x80) && f > 0.1f && f < 0.7f && gbl && dist < EN.bod + 0.9f && fabsf(pl->z - EN.p.z) < 1.6f && !invuln && !g_pl_stagged) { EN.hits |= 0x80; dmg += 7.0f; }      // gb_ai: even the dash itself nicks you if it runs into you
        if (gbp2 && (m->fl & BF_GAP) && f > 0.15f && f < 0.8f) { g_gb_ft -= dt; if (g_gb_ft <= 0.0f) { g_gb_ft = 0.28f; int sl_ = 0; for (int q_ = 0; q_ < 4; q_++) { if (g_ghf[q_].t <= 0.0f) { sl_ = q_; break; } if (g_ghf[q_].t < g_ghf[sl_].t) sl_ = q_; } g_ghf[sl_].x = EN.p.x; g_ghf[sl_].y = EN.p.y; g_ghf[sl_].z = EN.p.z; g_ghf[sl_].t = 5.0f; g_ghf[sl_].tick = 0.4f; } }      // gb_ai: phase 2: his dashes leave a trail of fire
        if (m->fl & BF_BEAM) dmg += beam_step(pl, f, dt, invuln);
        if (g_mp_drain == 1 && f >= 0.5f) { g_mp_drain = 2; g_mp_drain_req = 1; cb_roar_shake(1.0f); }
        if ((m->fl & BF_METEOR) && f >= 0.56f && !(EN.hits & 0x400)) { EN.hits |= 0x400; rom_meteors(pl); cb_roar_shake(0.5f); ground_impact(EN.p.x + cosf(EN.face) * 3.0f, EN.p.y + sinf(EN.face) * 3.0f, EN.p.z, 1.2f); }      /* rom_fight: her body comes down, the crystals start to fall */
        if ((m->fl & BF_ICE) && f >= 0.35f && !(EN.hits & 0x400)) { EN.hits |= 0x400; g_mp_spq = g_rm_stage >= 2 ? 6 : 4; g_mp_spt = 0.1f; }      /* on her back: crystals burst from the ground under you, one after another */
        if ((m->fl & BF_BLAST) && f >= 0.56f && !(EN.hits & 0x400)) {      /* the burst as she lands: everything within about 8 m of her */
            EN.hits |= 0x400; glow_add_c(EN.p.x, EN.p.y, EN.p.z + 1.5f, 8.0f, 1); ground_impact(EN.p.x, EN.p.y, EN.p.z, 1.6f); cb_roar_shake(1.0f); if (g_flash < 0.5f) g_flash = 0.5f; snd_play_at(S_CB_IMPACT, EN.p.x, EN.p.y, 1.7f);
            for (int j = 0; j < 44; j++) { float a_ = frand() * 6.2832f, r_ = 2.0f + frand() * 6.5f; spark_spawn(EN.p.x + cosf(a_) * r_, EN.p.y + sinf(a_) * r_, EN.p.z + frand() * 2.5f, 0.16f); }
            if (!invuln && dist < EN.bod + 5.0f && fabsf(pl->z - EN.p.z) < 3.0f) dmg += 42.0f;
        }
        if ((m->fl & BF_ORB) && moon_map()) { int n_ = g_moon_form ? 5 : 3; for (int k_ = 0; k_ < n_; k_++) if (f >= 0.36f + 0.07f * k_ && !(EN.hits & (0x400 << k_))) { EN.hits |= 0x400 << k_; moon_orb(pl, k_); } }      /* moon_unique: the volley of blood orbs */
        if (moon_map() && g_moon_have && g_moon_form && m->nwin > 0 && f >= m->win[0][0] && !(EN.hits & 0x10000) && (m->a == cpick(cb_char(), "PalmSlam") || m->a == cpick(cb_char(), "RearUpSlam") || m->a == cpick(cb_char(), "JumpSlam"))) { EN.hits |= 0x10000; g_mp_spq = 3; g_mp_spt = 0.35f; }      /* moon_unique: second form, a slam brings the water up under you */
        if (moon_map() && g_moon_have && !invuln && !(EN.hits & 0x200) && ENEMY.skinned && ENEMY.rest && (m->a == cpick(cb_char(), "SpinSweep") || m->a == cpick(cb_char(), "WhipLash"))) {      /* tail_hit: the whole length of his tails hurts while he spins or whips them, not just the reach in front of his body. Every 5th vertex of the tails (the part of the model behind his hips) is tested against you where it really is this frame */
            float f0_ = m->nwin > 0 ? m->win[0][0] - 0.06f : 0.2f, f1_ = m->nwin > 0 ? m->win[m->nwin - 1][1] + 0.1f : 0.8f;
            if (f >= f0_ && f <= f1_) {
                float cs_ = cosf(EN.face), sn_ = sinf(EN.face), sc_ = ENEMY.scale > 0.0f ? ENEMY.scale : 1.0f, rr_ = 0.45f + 0.15f * sc_;
                for (uint32_t v_ = 0; v_ < ENEMY.nV; v_ += 5) {
                    if (ENEMY.rest[v_ * 5] > -1.2f) continue;
                    const float *q_ = &ENEMY.skinned[v_ * 5]; float wx_ = EN.p.x + cs_ * q_[0] - sn_ * q_[1], wy_ = EN.p.y + sn_ * q_[0] + cs_ * q_[1], wz_ = EN.p.z + q_[2];
                    if (fabsf(wx_ - pl->x) < rr_ && fabsf(wy_ - pl->y) < rr_ && wz_ > pl->z - 0.4f && wz_ < pl->z + 2.1f && (wx_ - pl->x) * (wx_ - pl->x) + (wy_ - pl->y) * (wy_ - pl->y) < rr_ * rr_) {
                        EN.hits |= 0x200; dmg += (m->dmg > 0.0f ? m->dmg : 28.0f) * ((g_lb_broke & 16) ? 0.4f : 0.85f); maplog("moon presence: tail hit%s%s", "", ""); break; }
                }
            }
        }
        if (ghh && gh_map()) dmg += gh_move_fx(m, f, dt, pl, invuln, dist);      // gh_redo
        if ((m->fl & BF_SHOOT) && !(m->fl & BF_BEAM) && !BS.shot_done && f >= m->shot_f) { BS.shot_done = 1; if (boss_shot(pl) && !invuln) { if (ghh && (m->fl & BF_AIM)) { if (g_pstag_cd <= 0.0f && !g_pl_stagged) g_pl_stag_req = 1; dmg += BOSS_SHOT_DMG * 0.9f; g_gh_shit = 1; } else if (g_pl_windup && g_pstag_cd <= 0.0f && !g_pl_stagged) { g_pl_stag_req = 1; dmg += BOSS_SHOT_DMG * 0.4f; } else dmg += BOSS_SHOT_DMG * 1.05f; } }
        ENEMY.show_pistol = (m->fl & BF_SHOOT) && !(m->fl & BF_BEAM) && f > 0.1f && f < 0.92f;
        wa = m->wa; wt = EN.st * boss_rate(m);      /* (EN.st already carries gh_delay's pace, so the blade stays with the body) */ if (gh_map() && (m->fl & BF_ARC)) wa = -1;
        if (EN.st >= EN.sdur && cb_map() && (m->fl & BF_BODY)) { snd_play_at(S_CB_IMPACT, EN.p.x, EN.p.y, 1.5f); for (int q_ = 0; q_ < 3 && g_nbrk; q_++) if (!brk_boss(EN.p.x, EN.p.y, EN.p.z + 0.9f, 3.2f, EN.p.x, EN.p.y)) break; }      // cb_brk: the slam lands on whatever stands there
        if (EN.st >= EN.sdur && gb_map() && (m->fl & BF_GRAB)) {      // gilbert_mech: a grab that lands leaves you reeling; one that misses leaves him open
            if (EN.hits) { if (g_pstag_cd <= 0.0f && !g_pl_stagged) g_pl_stag_req = 1; }
            else if (g_gb_gfail >= 0) { BS.pvisc = 0; BS.nostag = 0; BS.sub = SUB_STAG; EN.state = E_HURT; EN.stagger = 1; EN.st = 0.0f; EN.sdur = fminf(en_len(g_gb_gfail), 1.8f); EN.vx = EN.vy = 0.0f; EN.hits = 0; en_play(g_gb_gfail, 0.1f, 1); break; }
        }
        if (EN.st >= EN.sdur) { BS.pvisc = 0; BS.nostag = 0; BS.sub = SUB_CHASE; EN.state = E_CHASE; EN.cool = BS.phase >= 2 ? 0.05f + frand() * 0.3f : 0.12f + frand() * 0.4f; ENEMY.show_pistol = 0;
            g_cb_rate_x = 1.0f; if (g_cb_intro == 1) { int rk_ = -1, ra_ = cpick(cb_char(), "Scream1"); for (int i = 0; i < P->n; i++) if (P->m[i].a == ra_ && ra_ >= 0) rk_ = i; if (rk_ >= 0) { g_cb_intro = 2; g_cb_rate_x = 0.72f; boss_start_move(rk_, dist); snd_play_at(S_CB_ROAR, EN.p.x, EN.p.y, 1.8f); cb_roar_shake(1.0f); EN.vx = EN.vy = 0.0f; } else { g_cb_intro = 0; snd_play_at(S_CB_ROAR, EN.p.x, EN.p.y, 1.8f); cb_roar_shake(1.0f); EN.cool = 0.8f; } }      // cb_intro: he has landed - the roar
            else if (g_cb_intro == 2) { g_cb_intro = 0; EN.cool = 0.7f; }
            else if (cbh && moon_map()) { if (g_cb_chain > 0) { g_cb_chain--; EN.cool = 0.0f; } else if (frand() < (g_moon_form ? 0.8f : 0.65f)) { g_cb_chain = frand() < 0.5f ? 2 : 1; EN.cool = 0.0f; } else EN.cool = 0.02f + frand() * 0.1f; }      /* moon_moves: hardly any recovery, and a run of up to three blows */
            else if (cbh) { if (g_cb_chain > 0) { g_cb_chain--; EN.cool = 0.0f; } else if (cbp2 && !(m->fl & BF_GAP) && frand() < 0.6f) { g_cb_chain = frand() < 0.4f ? 1 : 0; EN.cool = 0.0f; } else if (cbp2) EN.cool *= 0.4f; }
            else if (gbf) {      /* gb_ai: he does not wait: plain close moves can run into another one (more in phase 2), and phase 2 swings leave fire where they land */
                if (g_gb_chain > 0) { g_gb_chain--; EN.cool = 0.0f; }
                else if (!(m->fl & (BF_GAP | BF_SHOOT | BF_RETREAT | BF_GRAB)) && dist < 4.5f && fabsf(ad) < 1.3f && !g_pl_stagged && frand() < (gbp2 ? 0.6f : 0.4f)) { g_gb_chain = frand() < 0.4f ? 1 : 0; EN.cool = 0.0f; }
                else EN.cool *= gbp2 ? 0.4f : 0.7f;
                if (gbp2 && !(m->fl & (BF_SHOOT | BF_RETREAT | BF_GAP)) && frand() < 0.4f) { int sl_ = 0; for (int q_ = 0; q_ < 4; q_++) { if (g_ghf[q_].t <= 0.0f) { sl_ = q_; break; } if (g_ghf[q_].t < g_ghf[sl_].t) sl_ = q_; } g_ghf[sl_].x = EN.p.x + cosf(EN.face) * 2.2f; g_ghf[sl_].y = EN.p.y + sinf(EN.face) * 2.2f; g_ghf[sl_].z = EN.p.z; g_ghf[sl_].t = 5.0f; g_ghf[sl_].tick = 0.4f; }
            }
            else if (ghh) {      /* gh_redo: a stagger shot that landed is followed by a gap-closer; close, plain moves run on into the next (long flurries in sword mode) */
                int kg_ = -1;
                if (g_gh_shit && (m->fl & BF_SHOOT) && dist < 13.0f) { for (int i = 0; i < P->n; i++) if ((P->m[i].fl & BF_GAP) && !(P->m[i].fl & BF_BODY)) { kg_ = i; if (frand() < 0.5f) break; } }
                g_gh_shit = 0;
                if (kg_ >= 0) { EN.cool = 0.0f; boss_start_move(kg_, dist); maplog("gehrman: stagger shot, then the gap-closer%s%s", "", ""); }
                else if (g_gh_chain > 0) { g_gh_chain--; EN.cool = 0.0f; }
                else if (!(m->fl & (BF_GAP | BF_SHOOT | BF_RETREAT | BF_ARC | BF_QUICK)) && dist < 4.5f && fabsf(ad) < 1.3f && !g_pl_stagged && frand() < (ghp2 ? 0.88f : (BS.phase == 0 ? 0.8f : 0.68f))) { g_gh_chain = BS.phase == 0 ? (frand() < 0.7f ? (frand() < 0.5f ? 3 : 2) : 1) : (frand() < (ghp2 ? 0.75f : 0.55f) ? (frand() < 0.45f ? 3 : 2) : 1); EN.cool = 0.0f; }      /* gh_video: longer runs of blows, as in the guide video */
                else EN.cool *= ghp2 ? 0.2f : 0.4f;
            } }
        break; }
    case SUB_TRANS:
        EN.st += dt; turn_to(&EN.face, want, ((rl_map() && g_rom_have) ? 0.7f : 1.5f) * dt);
        if (gb_map() && BS.phase == 4 && (EN.a_cur == g_gb_bfa[0] || EN.a_cur == g_gb_bfa[1])) { float f_ = EN.st / (EN.sdur > 0.1f ? EN.sdur : 1.0f); if (f_ > 0.35f && f_ < 0.7f && !(EN.hits & 1) && dist < 3.6f && fabsf(pl->z - EN.p.z) < 3.5f) { EN.hits |= 1; if (!invuln) dmg += 40.0f; } }      // gilbert_mech: the break-free blow
        if (BS.phase == 0) { wa = P->w_unfold; wt = EN.st; }
        if (EN.st >= EN.sdur) boss_trans_next();
        break;
    case SUB_STAG:
        EN.st += dt;
        if (EN.st >= EN.sdur) { EN.stagger = 0; BS.sub = SUB_CHASE; EN.state = E_CHASE; EN.cool = 0.5f; g_cb_chain = 0; g_cb_punish = 0.0f; g_cb_rate_x = 1.0f; }
        break;
    case SUB_DEAD:
        EN.st += dt;
        { float t0 = EN.sdur > 0.5f ? EN.sdur : 2.0f, te = EN.st - t0;       // the death animation plays out first; then the body crumbles away into smoke (BS.vis = how much of it is left)...
          BS.vis = te <= 0.0f ? 1.0f : (te >= 2.0f ? 0.0f : 1.0f - te / 2.0f);
          float rate = 14.0f * EN.bod * EN.zhi * 0.5f;                       // clouds per second grow with the size of the body
          if (te > -0.2f && te < 2.2f) { float nn = rate * dt; int cnt = (int)nn; if (frand() < nn - cnt) cnt++; for (int k = 0; k < cnt; k++) { float a = frand() * 6.2832f, r = frand() * EN.bod * 0.9f; smoke_puff(EN.p.x + cosf(a) * r, EN.p.y + sinf(a) * r, EN.p.z + 0.1f + frand() * (EN.zhi * 0.85f), 0.45f + EN.bod * 0.3f); } }
          if (!BS.gone && te > 2.0f) { BS.gone = 1; blood_splat_long(EN.p.x, EN.p.y, EN.p.z, 2.8f); for (int k = 0; k < 4; k++) { float a = frand() * 6.2832f, r = 0.5f + frand() * 1.0f; blood_splat_long(EN.p.x + cosf(a) * r, EN.p.y + sinf(a) * r, EN.p.z, 0.9f + frand() * 0.9f); } } }      // ...and only a blood puddle is left
        if (!BS.dead_done && EN.st > 2.5f) { BS.dead_done = 1; lamps_gate(); g_banner_which = !strcasecmp(cur_map, "huntersdream") ? 2 : 0; g_banner_t = 4.0f; g_banner_shown = 1; }       // the lantern appears and the hunt is over
        break;
    }
    if (g_cb_hide && cb_map() && BS.sub == SUB_WAIT) { EN.p.x = EN.hx; EN.p.y = EN.hy; EN.p.z = g_cb_z0; EN.p.vz = 0.0f; EN.p.grounded = 1; }      // cb_intro: waiting behind the wall
    else if (g_cb_intro == 1 && BS.sub == SUB_ATTACK) { EN.p.x += mx * dt; EN.p.y += my * dt; { const BMove *mm_ = &P->m[BS.mv]; float fh_ = cb_land_f(mm_), air_ = EN.sdur * fh_, u_ = air_ > 0.05f ? EN.st / air_ : 1.0f; if (u_ >= 1.0f) { u_ = 1.0f; if (!g_cb_landed) { g_cb_landed = 1; snd_play_at(S_CB_IMPACT, EN.p.x, EN.p.y, 1.6f); g_shake = 0.6f; ground_impact(EN.p.x, EN.p.y, g_cb_z0, 1.6f); for (int q_ = 0; q_ < 3 && g_nbrk; q_++) if (!brk_boss(EN.p.x, EN.p.y, EN.p.z + 0.9f, 3.2f, EN.p.x, EN.p.y)) break; } } EN.p.z = g_cb_z0 + 10.0f * 4.0f * u_ * (1.0f - u_); } EN.p.vz = 0.0f; EN.p.grounded = 0; }      // cb_intro: the leap clears the wall (no collision on the way)
    else { pl_update(&world, &EN.p, mx * dt, my * dt, dt); amyg_wall_push(); if (g_gb_leap && BS.sub == SUB_ATTACK) gb_leap_step(); }
    if (gh_map()) { float cx_ = EN.p.x - GH_X, cy_ = EN.p.y - GH_Y, r_ = hypotf(cx_, cy_); if (r_ > 14.0f) { EN.p.x = GH_X + cx_ * 14.0f / r_; EN.p.y = GH_Y + cy_ * 14.0f / r_; } }      // gehrman_boss: he stays in the garden
    if (gb_map() && BS.phase == 4 && BS.sub != SUB_DEAD) { EN.p.x = EN.hx; EN.p.y = EN.hy; EN.p.z = GB_Z_SIT; EN.p.vz = 0.0f; EN.p.grounded = 1; }      // gilbert_boss: he is bound to the table
    if (g_cut_t >= 0.0f && g_cut_gas) { EN.p.x = GI_X + g_gio[0]; EN.p.y = GI_Y + g_gio[1]; EN.p.z = g_gi_z + g_gio[2]; EN.p.vz = 0.0f; }      // gas_intro: back to the fixed spot and height after the floor snap (the werewolf mesh there made him jump between heights)
    if (gb_map() && BS.sub == SUB_ATTACK && BS.mv >= 0 && BS.mv < P->n && P->m[BS.mv].dmg <= 0.0f) { float fr_ = EN.st / (EN.sdur > 0.01f ? EN.sdur : 1.0f); if (fr_ > 0.1f && fr_ < 0.85f) cb_roar_shake(0.55f * (0.75f + 0.25f * sinf(EN.st * 38.0f))); }      /* gilbert's roars shake the screen too */
    if (cb_map() && BS.sub == SUB_ATTACK && BS.mv >= 0 && BS.mv < P->n && P->m[BS.mv].a >= 0 && P->m[BS.mv].a == cpick(cb_char(), "Scream1")) { float fr_ = EN.st / (EN.sdur > 0.01f ? EN.sdur : 1.0f); if (fr_ > 0.1f && fr_ < 0.85f) cb_roar_shake(0.6f * (0.75f + 0.25f * sinf(EN.st * 38.0f))); }      /* the roar itself: the whole scream shakes the screen */
    if (rom_map() && !moon_map() && !rl_map() && g_amyg_on && EN.state != E_DEAD) {      /* amyg_blood: he gets covered in his own blood as the fight goes on; the arms come off in a spray from his back */
        static float acc_ = 0.0f; static int tear_ = 0;
        if (AMG_BLOOD && BS.fight && !g_amg_arms) { acc_ += dt; if (acc_ > 2.4f) { acc_ = 0.0f; g_ast_want += 1 + (frand() < 0.4f ? 1 : 0); } }
        int tearing_ = BS.phase == 3 && BS.sub == SUB_TRANS && !g_amg_arms && EN.hp <= EN.hp_max * 0.31f;
        float h_ = EN.zhi - EN.zlo; if (h_ < 1.0f) h_ = 3.0f; float ff_ = EN.face + EN.yaw_off, fx_ = cosf(ff_), fy_ = sinf(ff_);
        int beam_ = g_amg_arms && BS.sub == SUB_ATTACK && BS.mv >= 0 && BS.mv < P->n && P->m[BS.mv].a >= 0 && P->m[BS.mv].a == cpick(cb_char(), "ArcaneBeam");      /* rearing up to scream for the laser: another spray from his back */
        float bf_ = EN.sdur > 0.01f ? EN.st / EN.sdur : 0.0f; static int bsp_ = 0; int bspray_ = beam_ && bf_ > 0.08f && bf_ < 0.5f; if (!beam_) bsp_ = 0;
        if (tearing_ || bspray_) {
            if (tearing_ && !tear_) { tear_ = 1; if (AMG_BLOOD) { g_ast_want += 24; snd_play_at(S_VISC, EN.p.x, EN.p.y, 1.0f); } g_shake = 1.0f; g_vshake = 1; }
            if (bspray_ && !bsp_) { bsp_ = 1; if (AMG_BLOOD) snd_play_at(S_VISC, EN.p.x, EN.p.y, 0.8f); }
            if (AMG_BLOOD) for (int sd_ = -1; sd_ <= 1; sd_ += 2) {
                float px_ = EN.p.x - fx_ * 0.12f * h_ - fy_ * sd_ * 0.2f * h_, py_ = EN.p.y - fy_ * 0.12f * h_ + fx_ * sd_ * 0.2f * h_, pz_ = EN.p.z + EN.zlo + h_ * 0.7f;
                blood_explode(px_, py_, pz_, px_ + fx_ * 3.0f, py_ + fy_ * 3.0f, 3, 5.2f, 0.75f);
                if (frand() < 0.12f) { float r_ = 1.0f + frand() * 2.5f; blood_splat(px_ - fx_ * r_, py_ - fy_ * r_, EN.p.z, 0.5f + frand() * 0.6f); }
            }
        } else if (AMG_BLOOD && g_amg_arms && frand() < 0.4f) {      /* stump_drip: blood runs off the stumps and falls to the floor for the rest of the fight */
            float sd_ = frand() < 0.5f ? -1.0f : 1.0f, px_ = EN.p.x - fx_ * 0.12f * h_ - fy_ * sd_ * 0.2f * h_, py_ = EN.p.y - fy_ * 0.12f * h_ + fx_ * sd_ * 0.2f * h_, pz_ = EN.p.z + EN.zlo + h_ * 0.62f;
            for (int j = 0; j < BL_MAX; j++) if (g_bl[j].life <= 0.0f) { BDrop *b = &g_bl[j]; b->x = px_ + (frand() - 0.5f) * 0.15f; b->y = py_ + (frand() - 0.5f) * 0.15f; b->z = pz_; b->vx = -fx_ * 0.15f; b->vy = -fy_ * 0.15f; b->vz = 0.0f; b->life = 1.6f; b->size = 0.05f + frand() * 0.05f; break; }
            if (frand() < 0.12f) blood_splat(px_ - fx_ * 0.3f, py_ - fy_ * 0.3f, EN.p.z, 0.25f + frand() * 0.3f);
        }
        if (!tearing_) tear_ = 0;
    }
    if (BS.sub == SUB_ATTACK && BS.mv >= 0 && BS.mv < P->n && !g_cb_intro && dist < 40.0f) {      /* boss_fx: swipe trail while the blow is travelling, an impact when a heavy one hits the ground */
        const BMove *mm_ = &P->m[BS.mv]; float f_ = EN.st / (EN.sdur > 0.01f ? EN.sdur : 1.0f), tp_[3] = { 0, 0, 0 }; int in_ = 0, htp_ = 0;
        for (int w_ = 0; w_ < mm_->nwin; w_++) if (f_ >= mm_->win[w_][0] - 0.04f && f_ <= mm_->win[w_][1]) in_ = 1;
        if (cb_map() && mm_->dmg > 0.0f && f_ > 0.1f && f_ < 0.97f) in_ = 1;      /* the Cleric Beast: his claws trail ribbons through the whole swing, wind-up included */
        if (gb_map() && f_ > 0.08f && f_ < 0.97f) in_ = 1;      /* gilbert: his arms trail ribbons through the whole move, roars and flailing included */
        if (in_ && (mm_->dmg > 0.0f || gb_map())) {      /* the swipe ribbons: each tip carries on the trail whose head it is nearest to */
            float tps_[6][3]; int nt_ = boss_fx_tips(&ENEMY, EN.p.x, EN.p.y, EN.p.z, EN.face, ENEMY.hand >= 0 ? 1 : (gb_map() ? 6 : (cb_map() ? 5 : 3)), tps_), used_ = 0;
            if (nt_ > 0) { tp_[0] = tps_[0][0]; tp_[1] = tps_[0][1]; tp_[2] = tps_[0][2]; htp_ = 1; }
            for (int q_ = 0; q_ < nt_; q_++) { int bk_ = -1; float bdist_ = 2.25f;
                for (int k_ = 0; k_ < TR_N; k_++) if (!(used_ & (1 << k_)) && g_tr[k_].n > 0 && g_tr[k_].age[g_tr[k_].n - 1] < 0.1f) { const Trail *t_ = &g_tr[k_]; float ex_ = tps_[q_][0] - t_->x[t_->n - 1], ey_ = tps_[q_][1] - t_->y[t_->n - 1], ez_ = tps_[q_][2] - t_->z[t_->n - 1], d2_ = ex_ * ex_ + ey_ * ey_ + ez_ * ez_; if (d2_ < bdist_) { bdist_ = d2_; bk_ = k_; } }
                if (bk_ < 0) for (int k_ = 0; k_ < TR_N; k_++) if (!(used_ & (1 << k_)) && (g_tr[k_].n == 0 || g_tr[k_].age[g_tr[k_].n - 1] >= 0.1f)) { bk_ = k_; g_tr[k_].n = 0; break; }
                if (bk_ >= 0) { used_ |= 1 << bk_; trail_push(bk_, tps_[q_][0], tps_[q_][1], tps_[q_][2]); } }
        }
        if (!g_bimp && mm_->nwin > 0 && f_ >= mm_->win[mm_->nwin - 1][1] - 0.03f && mm_->dmg > 0.0f) {
            const char *an_ = (unsigned)mm_->a < ENEMY.nA ? ENEMY.anim[mm_->a].name : ""; int hv_ = (mm_->fl & BF_BODY) || strstr(an_, "Slam") || strstr(an_, "Slap") || strstr(an_, "Punch") || strstr(an_, "Smash") || strstr(an_, "Pound") || strstr(an_, "Stomp") || (gb_map() && BS.phase >= 4 && strstr(an_, "Atk"));
            g_bimp = 1;
            if (hv_ && !htp_) { float t1_[6][3]; if (boss_fx_tips(&ENEMY, EN.p.x, EN.p.y, EN.p.z, EN.face, 1, t1_) > 0) { tp_[0] = t1_[0][0]; tp_[1] = t1_[0][1]; tp_[2] = t1_[0][2]; } else { tp_[0] = EN.p.x; tp_[1] = EN.p.y; tp_[2] = EN.p.z; } }
            if (hv_) { float ix_ = tp_[0], iy_ = tp_[1], gz_ = EN.p.z; if (tp_[2] > EN.p.z + 1.6f || (mm_->fl & BF_BODY)) { ix_ = EN.p.x + cosf(EN.face) * ((mm_->fl & BF_BODY) ? 0.8f : 2.4f); iy_ = EN.p.y + sinf(EN.face) * ((mm_->fl & BF_BODY) ? 0.8f : 2.4f); } if (gb_map() && BS.phase == 4) { float fz_; if (cw_floor(&world, ix_, iy_, EN.p.z + 0.5f, &fz_)) gz_ = fz_; else gz_ = EN.p.z - 0.9f; } ground_impact(ix_, iy_, gz_, (mm_->fl & BF_BODY) ? 1.5f : (BS.phase == 4 ? 0.8f : 1.0f)); }
        }
    } else g_bt_have = 0;
    { float r = (BS.sub == SUB_CHASE && (mx != 0.0f || my != 0.0f)) ? EN.loco_rate : (BS.sub == SUB_ATTACK ? boss_rate(&P->m[BS.mv]) * g_gh_warp : 1.0f); EN.t_cur += dt * r; EN.t_prev += dt; }
    if (g_cb_intro == 1 && BS.sub == SUB_ATTACK && BS.mv >= 0 && BS.mv < P->n) { float ln_ = en_len(P->m[BS.mv].a); if (EN.a_cur == P->m[BS.mv].a && EN.t_cur > ln_ - 0.04f) EN.t_cur = ln_ - 0.04f; }      // cb_intro: after the animation he holds its last pose while he glides down
    if (BS.sub == SUB_DEAD) { const BPhase *Q = &BPH[BS.phase]; if (Q->death >= 0 && EN.a_cur == Q->death) { float len = (gh_map() || g_gh_dying) ? gh_dlen(Q->death) : en_len(Q->death); if (EN.t_cur > len - 0.04f) EN.t_cur = len > 0.08f ? len - 0.04f : 0.0f; } }
    if (EN.blend > 0.0f) { EN.blend -= dt / EN.blend_len; if (EN.blend < 0.0f) EN.blend = 0.0f; }
    if (gb_map()) { static int la_ = -2, ls_ = -1, cnt_ = 0; if ((EN.a_cur != la_ || BS.sub != ls_) && cnt_ < 500) { cnt_++; la_ = EN.a_cur; ls_ = BS.sub; char t_[160]; snprintf(t_, sizeof t_, "gilbert: phase %d sub %d anim %d %s hp %.0f dist %.1f", BS.phase, (int)BS.sub, la_, (la_ >= 0 && la_ < (int)ENEMY.nA) ? ENEMY.anim[la_].name : "?", EN.hp, dist); maplog("%s%s", t_, ""); } }      // gb_trace: every animation change in the fight, for maplog.txt
    if (dist < FOG_END + 8.0f || (g_cut_t >= 0.0f && g_cut_gas)) {
        CUR = &ENEMY;
        const BPhase *Q = &BPH[BS.phase];
        if (ENEMY.hand >= 0 && ENEMY.nWA) {                          // the axe: its own animation for the move, otherwise folded (phase 0) / open (phase 1)
            if (g_gh_spear && (gh_map() || g_gh_dying)) {      // gh_spear: closed spear -> half way open (phase 1) over the unfolding
                int o_ = cwpick(&GEHC, "open"); float L_ = weapon_len(o_), hf_ = L_ * g_gh_half;
                (void)L_; (void)hf_;
                if (BS.phase == 0 && BS.sub == SUB_TRANS) { float k_ = EN.sdur > 0.1f ? EN.st / EN.sdur : 1.0f; gh_blade_pose(o_, (k_ > 1.0f ? 1.0f : k_) * g_gh_half); }
                else if (BS.phase == 0) gh_blade_pose(o_, 0.0f);
                else gh_blade_pose(o_, g_gh_half);
            }
            else if (wa >= 0) weapon_sample(wa, wt);
            else if (BS.phase == 0) weapon_sample(Q->w_closed, 0.0f);
            else weapon_sample(Q->w_open, 0.0f);
            if (BS.phase < 2) axe_boff_apply(BS.phase == 1);      // axe_boff: folded (phase 0) / unfolded (phase 1): axe_boff.txt = 3 numbers folded, then 3 for unfolded
        } else ENEMY.wset = 0;
        hunter_pose(EN.a_cur, EN.t_cur, EN.a_prev, EN.t_prev, EN.blend);
        if (g_gh_spear && (gh_map() || g_gh_dying)) {      // scythe: the hand slides up the haft toward the blade while it is a sword; the blade leads the swing while it is a scythe
            float of_ = BS.phase >= 1 ? 1.0f : (BS.sub == SUB_TRANS ? (EN.sdur > 0.1f ? fminf(1.0f, EN.st / EN.sdur) : 1.0f) : 0.0f);
            g_wgrip = g_gh_grip * (1.0f - of_);
            float tg_ = (BS.phase >= 1 && BS.sub == SUB_ATTACK && EN.state != E_DEAD) ? 1.0f : 0.0f; g_wfwd += (tg_ - g_wfwd) * fminf(1.0f, dt * 9.0f);
            { float sw_ = (BS.phase == 0 && BS.sub != SUB_ATTACK && BS.sub != SUB_TRANS && BS.sub != SUB_STAG && BS.sub != SUB_DEAD) ? 1.0f : 0.0f; g_wsw += (sw_ - g_wsw) * fminf(1.0f, dt * 8.0f); }
        } else { g_wgrip = 0.0f; g_wfwd = 0.0f; g_wsw = 0.0f; }
        g_wadj_on = g_gh_spear && (gh_map() || g_gh_dying); hunter_skin(); g_wadj_on = 0;
        CUR = &HUNT;
    }
    GIF("boss_done");
    return dmg;
}
static int g_bs_elem = 0; static float g_bs_acc = 0.0f;      // new game plus: the Cleric Beast, Gascoigne's beast and Beast Gilbert each fight with a random power - 1 embers (fire), 2 sparks (lightning)
