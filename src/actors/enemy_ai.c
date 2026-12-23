// actors/enemy_ai.c: path checks and the enemy update
// ---- ai_path: ground and wall checks so enemies steer round obstacles and never walk off a ledge
static int en_ground_ok(float x, float y, float z) { float fz; return cw_floor(&world, x, y, z + 0.9f, &fz) && z - fz <= 1.2f; }      // a floor under the spot, and no more than 1.2 m lower than where the enemy stands
static float g_hop_pz = -1000.0f;      // ledge_hop: the player's feet height, set while a creature is chasing
static int en_hop_ok(const Enemy *e, float ang) {      // a beast chasing someone well below it may leave the edge: there must be a floor to land on, not too far down and not far below the player
    if (!EN_BEAST(e->type) || e->fixed || g_hop_pz < -999.0f || g_hop_pz > e->p.z - 0.8f) return 0;
    float fz, lx = e->p.x + cosf(ang) * 2.0f, ly = e->p.y + sinf(ang) * 2.0f;
    if (!cw_floor(&world, lx, ly, e->p.z + 0.5f, &fz)) return 0;
    return e->p.z - fz <= 5.0f && fz >= g_hop_pz - 1.5f;
}
static int en_dir_clear(const Enemy *e, float ang) {      // can the enemy keep going this way: no wall within about a metre (chest height, so stairs do not count), and ground ahead
    float c = cosf(ang), s = sinf(ang), o[3] = { e->p.x, e->p.y, e->p.z + 1.1f }, d[3] = { c, s, 0.0f }, th;
    if (cw_raycast(&world, o, d, 0.9f + e->bod, &th)) return 0;
    return en_ground_ok(e->p.x + c * 0.9f, e->p.y + s * 0.9f, e->p.z) || en_hop_ok(e, ang);
}
static int brk_boss(float x, float y, float z, float r, float fx, float fy);
static int g_nbrk;      // (tentative: defined with the breakables below)
static int brk_block_ahead(float x, float y, float z, float face, float fx, float fy, int smash);      // breakables: defined further down
static float en_steer(Enemy *e, float want, float dt) {      // the way to head: straight at the target if that is clear, otherwise round the obstacle (the side it picked is kept for a moment so it does not dither)
    if (e->steer_t > 0.0f) e->steer_t -= dt;
    if (e->steer_t > 0.0f && en_dir_clear(e, want + e->steer_a)) return want + e->steer_a;
    if (en_dir_clear(e, want)) { e->steer_a = 0.0f; return want; }
    static const float OFF[4] = { 0.61f, 1.22f, 1.83f, 2.44f };      // 35, 70, 105, 140 degrees
    float sg = e->steer_a < 0.0f ? -1.0f : 1.0f;
    for (int k = 0; k < 4; k++) for (int j = 0; j < 2; j++) { float a = (j ? -sg : sg) * OFF[k]; if (en_dir_clear(e, want + a)) { e->steer_a = a; e->steer_t = 0.7f; return want + a; } }
    return want;
}
static float enemy_update_core(float dt, const Player *pl, int invuln) {
    if (!en_ok) return 0.0f;
    if (EN.corpse == 2) { gi_were(); return 0.0f; }
    if (EN.type != 4 && !EN_NPC(EN.type) && EN.state != E_DEAD && EN.hp > 0.0f && EN.p.z < world.minz - 30.0f) { maplog("enemy fell out of the map: died%s%s", "", ""); enemy_hurt(EN.hp + 1.0f); }      // void_death: an enemy that falls out of the bottom of the map dies
    if (g_nvol && !g_vol_off && EN.type != 4 && !EN_NPC(EN.type) && EN.state != E_DEAD && EN.hp > 0.0f) {      // map_volumes: a fall-to-death volume kills a creature; in a lose-hunter volume it forgets you
        if (g_nvolF && vol_in('F', EN.p.x, EN.p.y, EN.p.z + 0.5f)) { maplog("enemy entered a fall-to-death volume: died%s%s", "", ""); enemy_hurt(EN.hp + 1.0f); return 0.0f; }
        if (g_nvolA && EN.state == E_CHASE && vol_in('A', EN.p.x, EN.p.y, EN.p.z + 0.5f)) { EN.state = E_IDLE; EN.st = 0.0f; EN.vx = EN.vy = 0.0f; }
    }
    if (EN.type == 4) return boss_update(dt, pl, invuln);
    if (EN.type == 25) { g_wlx = EN.p.x; g_wly = EN.p.y; g_wlf = EN.face; }
    if (EN.type == 25 && EN.state != E_DEAD) {      // wl_beam: its gaze fills your frenzy meter while it can see you (closer = faster)
        float wdx_ = pl->x - EN.p.x, wdy_ = pl->y - EN.p.y, wd_ = hypotf(wdx_, wdy_);
        if (wd_ < WL_BEAM_RANGE && fabsf(pl->z - EN.p.z) < 6.0f && en_sees(pl, wd_, wdx_, wdy_)) { frenzy_add(WL_BEAM_RATE * (1.3f - wd_ / WL_BEAM_RANGE) * dt); g_wl_beam = 0.3f; }
    }
    if (EN.type == 24 && EN.lv_t < 1.0f) { EN.lv_t += dt; if (EN.lv_t >= 0.5f) { EN.lv_t = 2.0f; if (lever_done(EN.dl_mode - 100) && EN.a_atk[0] >= 0) { EN.a_idle = EN.a_walk = EN.a_run = EN.a_atk[0]; en_play(EN.a_atk[0], 0.0f, 1); EN.t_cur = en_len(EN.a_atk[0]) - 0.02f; } } }      // lever_forever: a lever whose ladder is down / door open starts pulled
    if (EN.type == 19 && g_eil_state == 1 && !EN.hostile && !strcasecmp(cur_map, "gascoignearena")) eileen_hostile();
    if (g_eil_state == 0 && !EN.hostile && !strcasecmp(cur_map, "gascoignearena") && g_gas_dead) {      // hk_fight: Henryk and Eileen are already fighting when you walk in
        if (EN.type == 20) henryk_hostile();
        else if (EN.type == 19) { if (hk_find(20) >= 0) eileen_ally_init(); else g_eil_state = 3; }
    }
    if (EN.type == 19 && g_eil_state == 3 && g_hk_reward > 0 && !strcasecmp(cur_map, "gascoignearena")) { static float rw_ = 0.0f; rw_ += dt; if (rw_ >= 3.5f) { if (!g_dlg_open) { rw_ = 0.0f; g_hk_reward = 0; npc_talk((int)(ECUR - ENS)); } } }      // hk_fight: she hands over the badge a moment after Henryk falls
    if (EN.type == 19 && g_eil_dd == 2 && !EN.hostile && !strcasecmp(cur_map, "drydock")) eileen_hostile();      // eil_drunk      // eileen_boss
    if (EN.type == 23) {      // messenger_pop: they pop into the world when you come near and pop out again when you leave (leave: 0 hidden, 1 appearing, 2 here, 3 hiding)
        float md_ = hypotf(pl->x - EN.p.x, pl->y - EN.p.y); int nr_ = md_ < 3.7f && fabsf(pl->z - EN.p.z) < 4.0f; int gm_ = (EN.dl_mode == 1 || EN.dl_mode == 2) && g_gift_taken[EN.dl_mode - 1] && !strcasecmp(cur_map, "huntersdream") && hypotf(EN.hx - g_shop_x, EN.hy - g_shop_y) >= 1.0f && !g_shop_ui; if (gm_) nr_ = 0;      // gift_gone: once its gift is given the messenger pops down and stays hidden for good
        int self_ = (int)(ECUR - ENS), rd_ = g_note_who == self_ && EN.dl_mode == 0; if (rd_) EN.dl_dodge = 1; else if (EN.dl_dodge) { EN.dl_dodge = 0; EN.dl_cd = 0.0f; if (EN.a_atk[2] >= 0 && EN.leave == 2) { EN.dl_cd = en_len(EN.a_atk[2]); en_play(EN.a_atk[2], 0.05f, 1); } }      // note_close: the message was put away: it plays its closing animation
        if (EN.dl_cd > 0.0f) EN.dl_cd -= dt;
        ENEMY.mw_show = (EN.dl_mode == 1 && EN.leave >= 1) ? 3 : ((EN.dl_mode == 2 && EN.leave >= 1) ? 12 : 0); ENEMY.show_alt = (rd_ || EN.dl_cd > 0.0f) && EN.leave == 2; if (hypotf(EN.hx - g_shop_x, EN.hy - g_shop_y) < 1.0f || hypotf(EN.hx - g_ishop_x, EN.hy - g_ishop_y) < 1.0f) { ENEMY.show_alt = 0; rd_ = 0; }      // shop messengers hold no note      // note_open: the open note only while its message is up (and while it closes)
        int hold_ = EN.dl_mode == 1 ? EN.a_atk[0] : (EN.dl_mode == 2 ? EN.a_atk[1] : (rd_ ? EN.a_walk : (EN.dl_cd > 0.0f ? EN.a_atk[2] : EN.a_run))); if (hold_ < 0) hold_ = EN.a_walk;
        { static int lg_[MAX_ENEMIES]; int sl_ = (int)(ECUR - ENS); if (sl_ >= 0 && sl_ < MAX_ENEMIES && lg_[sl_] != EN.leave + 1) { lg_[sl_] = EN.leave + 1; { char t_[120]; snprintf(t_, sizeof t_, "messenger_log %d: leave=%d d=%.1f appear=%d hide=%d idle=%d", sl_, EN.leave, md_, EN.a_stepL, EN.a_stepR, EN.a_idle); maplog("%s%s", t_, ""); } } }      // messenger_log
        if (EN.leave == 0) { if (!nr_) return 0.0f; EN.leave = 1; EN.lv_t = 0.0f; if (EN.a_stepL >= 0) { EN.a_idle = EN.a_stepL; en_play(EN.a_stepL, 0.05f, 1); } else { EN.leave = 2; EN.a_idle = hold_; } }
        else if (EN.leave == 1) { EN.lv_t += dt; if (EN.a_stepL < 0 || EN.lv_t >= en_len(EN.a_stepL)) { EN.leave = 2; EN.a_idle = hold_; } }
        else if (EN.leave == 2) { EN.a_idle = hold_; if (md_ > 5.0f || gm_) { if (EN.a_stepR >= 0) { EN.leave = 3; EN.lv_t = 0.0f; EN.a_idle = EN.a_stepR; en_play(EN.a_stepR, 0.05f, 1); } else EN.leave = 0; } }
        else if (EN.leave == 3) { EN.lv_t += dt; if (EN.a_stepR < 0 || EN.lv_t >= (EN.hide_end > 0.0f ? EN.hide_end : en_len(EN.a_stepR)) - 0.12f) { EN.leave = 0; return 0.0f; } }
        { float I_ = 0.0f; if (EN.leave == 1) { float L_ = EN.a_stepL >= 0 ? en_len(EN.a_stepL) : 0.5f; I_ = fminf(1.0f, EN.lv_t / fmaxf(L_, 0.1f)); } else if (EN.leave == 2) I_ = 1.0f; else if (EN.leave == 3) { float L_ = EN.a_stepR >= 0 ? (EN.hide_end > 0.0f ? EN.hide_end : en_len(EN.a_stepR)) : 0.5f; I_ = 1.0f - fminf(1.0f, EN.lv_t / fmaxf(L_, 0.1f)); }
          if (I_ > 0.03f) glow_add_c(EN.p.x, EN.p.y, EN.p.z + 0.4f, 0.9f * I_, 2); }      // msg_glow: a small white glow grows as a messenger pops out of the ground, stays while it stands, and shrinks away as it goes back in
        if (EN.leave >= 1) turn_to(&EN.face, atan2f(pl->y - EN.p.y, pl->x - EN.p.x), 4.0f * dt);      // they watch you move
    }
    if (EN.type == 21) EN.a_idle = (g_doll_ui == 2 && EN.a_fight >= 0) ? EN.a_fight : EN.a_walk;      // doll_level: she kneels while she channels
    if (EN.type == 20 && EN.state != E_DEAD && !EN.hostile) {      // henryk_leave: when the fight starts he walks to the lantern and dissolves in smoke (not while he fights, and not once he is dead)
        if (EN.leave == 0 && g_eil_state >= 1 && !strcasecmp(cur_map, "gascoignearena")) { EN.leave = nLamps > 0 ? 1 : 2; EN.lv_t = 0.0f; { int wk_ = -1; for (uint32_t q_ = 0; q_ < ENEMY.nA && wk_ < 0; q_++) { const char *n_ = ENEMY.anim[q_].name, *u_ = strrchr(n_, '_'); if (u_) n_ = u_ + 1; if (!strcasecmp(n_, "Walk") || !strcasecmp(n_, "WalkF")) wk_ = (int)q_; } if (wk_ >= 0) EN.a_walk = wk_; } if (EN.a_walk != EN.a_idle) EN.a_idle = EN.a_walk; maplog("henryk: leaves%s%s", "", ""); }
        if (EN.leave == 3) return 0.0f;
        if (EN.leave == 1) {
            float lx_ = lamps_[0].x - EN.hx, ly_ = lamps_[0].y - EN.hy, ld_ = sqrtf(lx_ * lx_ + ly_ * ly_);
            if (ld_ < 1.1f) { EN.leave = 2; EN.lv_t = 0.0f; }
            else {      // henryk_walk: he turns to the lantern first, then walks at the speed his walk animation travels at, so his feet keep up with the ground
                float tl_ = 0.0f; if (EN.a_walk >= 0) { float ax_ = ENEMY.anim[EN.a_walk].tx, ay_ = ENEMY.anim[EN.a_walk].ty, al_ = en_len(EN.a_walk); if (al_ > 0.2f) tl_ = sqrtf(ax_ * ax_ + ay_ * ay_) / al_; }
                float sp_ = (tl_ > 0.5f && tl_ < 3.5f) ? tl_ : 1.3f, ta_ = atan2f(ly_, lx_), da_ = ta_ - EN.face; while (da_ > 3.14159265f) da_ -= 6.28318531f; while (da_ < -3.14159265f) da_ += 6.28318531f;
                EN.face_t = ta_; turn_to(&EN.face, ta_, 7.0f * dt); float st_ = (fabsf(da_) < 0.7f) ? sp_ * dt : 0.0f;
                EN.hx += lx_ / ld_ * st_; EN.hy += ly_ / ld_ * st_; float gz_; if (cw_floor(&world, EN.hx, EN.hy, EN.p.z + 1.0f, &gz_)) EN.p.z = gz_; }
        }
        if (EN.leave == 2) {
            EN.lv_t += dt; EN.lv_vis = 1.0f - EN.lv_t / 1.6f; if (EN.lv_vis < 0.0f) EN.lv_vis = 0.0f;
            { float nn = 40.0f * dt; int cnt = (int)nn; if (frand() < nn - cnt) cnt++; for (int k = 0; k < cnt; k++) { float a = frand() * 6.2832f, r = frand() * 0.5f; smoke_puff(EN.p.x + cosf(a) * r, EN.p.y + sinf(a) * r, EN.p.z + 0.1f + frand() * 1.6f, 0.5f); } }
            if (EN.lv_t >= 1.6f) { EN.leave = 3; EN.lv_vis = 0.0f; return 0.0f; }
        }
    }
    if (EN.type == 19 && EN.hostile && !EN.ally && EN.state != E_DEAD && EN.hp > 0.0f && EN.hp < EN.hp_max * 0.5f && EN.atk_rate < 1.45f) {      // eileen_phase2: below half health she gets faster and hits harder
        EN.atk_rate = 1.55f; EN.loco_rate = 1.15f; EN.dmg = 42.0f; EN.cool = 0.3f; snd_play(S_E_AGGRO, 1.2f); g_shake = 0.6f; maplog("eileen: phase 2%s%s", "", "");
    }
    if (EN.type == 19 && EN.hostile && !EN.ally && EN.state != E_DEAD) { g_eil_taunt -= dt; if (g_eil_taunt <= 0.0f) { snd_play(S_E_TAUNT, 1.0f); g_eil_taunt = 9.0f + frand() * 8.0f; } }
    if (EN.stag_cd > 0.0f) EN.stag_cd -= dt;
    if (EN.see_t > 0.0f) EN.see_t -= dt;
    float dmg = 0.0f, mx = 0.0f, my = 0.0f;
    float dx = pl->x - EN.p.x, dy = pl->y - EN.p.y, dist = sqrtf(dx * dx + dy * dy), want = atan2f(dy, dx);
    if (EN.state == E_IDLE && EN.type != 0 && dist > 70.0f) return 0.0f;          // far-away creatures sleep (no animation / skinning cost)
    if (EN.state == E_IDLE && EN.p.grounded && dist > EN.aggro + 15.0f && dist > 45.0f) return 0.0f;      // idle and well out of range (sabres too): nothing to do until you come near
    if (EN.cool > 0.0f) EN.cool -= dt;
    if (EN.dmg_t > 0.0f) { EN.dmg_t -= dt; if (EN.dmg_t <= 0.0f) EN.dmg_sum = 0; }
    if (EN.type == 1) {                                          // rat: tiny paw steps as it scurries
        if (hard_tier() > 0 && EN.state != E_DEAD && dist < 30.0f) glow_add_c(EN.p.x + cosf(EN.face) * 0.28f, EN.p.y + sinf(EN.face) * 0.28f, EN.p.z + 0.4f, 0.3f, 3);      /* rat_glow: in the blood moon a faint purple light shines in the rats' heads */
        float mx_ = EN.p.x - EN.fs_x, my_ = EN.p.y - EN.fs_y, m_ = sqrtf(mx_ * mx_ + my_ * my_); EN.fs_x = EN.p.x; EN.fs_y = EN.p.y;
        if (m_ < 0.6f && (EN.state == E_CHASE || EN.state == E_ATTACK)) { EN.fs_acc += m_; if (EN.fs_acc > 0.55f) { EN.fs_acc = 0.0f; snd_play_at(S_RAT_STEP, EN.p.x, EN.p.y, 0.6f); } } else EN.fs_acc = 0.0f;
    }
    switch (EN.state) {
    case E_IDLE:
        en_play(EN.a_idle, ANIM_BLEND, 0);
        if (EN.type == 25 && g_nwlp > 1) {      // wl_patrol: walks from point to point, pausing at each
            int ti_ = EN.dl_mode % g_nwlp; float tx_ = g_wlp[ti_][0] - EN.p.x, ty_ = g_wlp[ti_][1] - EN.p.y, td_ = sqrtf(tx_ * tx_ + ty_ * ty_);
            if (EN.dl_cd > 0.0f) EN.dl_cd -= dt;
            else if (td_ < 1.2f) { EN.dl_mode = (ti_ + 1) % g_nwlp; EN.dl_cd = 2.0f + frand() * 2.0f; }
            else { turn_to(&EN.face, atan2f(ty_, tx_), 3.5f * dt); mx = cosf(EN.face) * EN.walk_v; my = sinf(EN.face) * EN.walk_v; en_play(EN.a_walk >= 0 ? EN.a_walk : EN.a_idle, ANIM_BLEND, 0); }
        }
        if (g_lure_t > 0.0f && EN.type < 19 && EN.type != 2 && EN.type != 4 && !EN.fixed && EN.p.grounded) {      // pebble_lure: idle creatures go to look at where a pebble landed
            float lx_ = g_lure_x - EN.p.x, ly_ = g_lure_y - EN.p.y, ld_ = sqrtf(lx_ * lx_ + ly_ * ly_);
            if (ld_ < 18.0f && ld_ > 1.6f && fabsf(g_lure_z - EN.p.z) < 3.0f) { turn_to(&EN.face, atan2f(ly_, lx_), 4.0f * dt); mx = cosf(EN.face) * EN.walk_v; my = sinf(EN.face) * EN.walk_v; en_play(EN.a_walk >= 0 ? EN.a_walk : EN.a_idle, ANIM_BLEND, 0); }
        }
        if (EN_NPC(EN.type) && !EN.hostile) { EN.p.x = EN.hx; EN.p.y = EN.hy; EN.vx = EN.vy = 0.0f; if (EN.type == 21) { EN.p.z = EN.hz; EN.p.vz = 0.0f; EN.p.grounded = 1; } }      // doll_pin: the Doll stays exactly at the height she was given      // eileen_npc: she stays exactly where she was placed (nothing pushes her)
        if (EN_NPC(EN.type) && !EN.hostile && EN.type != 23 && EN.type != 24 && !EN.leave && ((dist < 8.0f && strcasecmp(cur_map, "huntersdream")) || (g_dlg_open && g_dlg_who >= 0 && &ENS[g_dlg_who] == ECUR) || (g_doll_ui && g_doll_who >= 0 && &ENS[g_doll_who] == ECUR))) turn_to(&EN.face, want, 3.0f * dt);      // eileen_npc: she turns to face you whenever you are near
        if (g_nvolA && !g_vol_off && EN.type != 4 && !EN_NPC(EN.type) && vol_in('A', EN.p.x, EN.p.y, EN.p.z + 0.5f)) break;      // map_volumes: inside a lose-hunter volume it cannot notice you
        if (!EN_NPC(EN.type) && EN.aggro > 0.0f && g_noise > 0.0f && dist < g_noise * hear_scale() && fabsf(pl->z - EN.p.z) < 4.0f) { EN.state = E_CHASE; if (EN.type == 0 && g_aggro_cd <= 0.0f) { snd_play_at(S_AGGRO, EN.p.x, EN.p.y, 1.0f); g_aggro_cd = 3.0f; } break; }      /* enemy_hearing: he heard you, whichever way he faces */
        if (dist < EN.aggro * (g_sneak ? 0.8f : 1.3f) && (EN.type != 1 || fabsf(pl->z - EN.p.z) < 3.0f) && en_sees(pl, dist, dx, dy)) { EN.state = E_CHASE; if (EN.type == 0 && g_aggro_cd <= 0.0f) { snd_play_at(S_AGGRO, EN.p.x, EN.p.y, 1.0f); g_aggro_cd = 3.0f; } }     /* crows notice you from their shelf */
        break;
    case E_CHASE: {
        g_hop_pz = pl->z;
        { float tg_ = want; if (EN.type != 2 && EN.type != 4 && !EN.fixed && dist > 2.0f && dist < 25.0f && EN.p.grounded && !EN_DUEL(EN)) tg_ = en_steer(&EN, want, dt); else EN.steer_a = 0.0f;      // ai_path
          if (!EN_DUEL(EN)) turn_to(&EN.face, tg_, (EN.type == 13 && g_spd_have && rl_map() ? 1.0f : 7.0f) * dt); }      /* rom_fight: her children turn slowly, so you can get round to their soft sides */
        float ad = want - EN.face; while (ad > 3.14159265f) ad -= 6.28318531f; while (ad < -3.14159265f) ad += 6.28318531f;
        if EN_DUEL(EN) { eileen_duel(dt, dist, want, &mx, &my); if (EN.state == E_ATTACK) break; }      // eileen_duel
        else if (dist > EN.stop + (EN.ch_hold ? 0.5f : 0.0f)) {      // chase_hold: once they have stopped they only set off again after a margin, so they don't flicker between running and idle at the edge
            EN.ch_hold = 0;
            int run = (EN.cfg_always_run || dist > 4.5f) && EN.a_run >= 0;
            float v = run ? EN.run_v : EN.walk_v;
            if (EN.type == 2) {                                           // crow on a shelf: hop off the edge toward a player who is below
                if (EN.p.grounded) {
                    float fx = EN.p.x + cosf(EN.face) * 0.9f, fy = EN.p.y + sinf(EN.face) * 0.9f, fz;
                    int ledge = !cw_floor(&world, fx, fy, EN.p.z + 0.3f, &fz) || EN.p.z - fz > 0.6f;
                    if (ledge && pl->z < EN.p.z - 0.8f && fabsf(ad) < 0.5f) { EN.p.vz = 3.2f; EN.p.grounded = 0; EN.jump_t = 0.9f; }
                }
                if (!EN.p.grounded || EN.jump_t > 0.0f) { v = CROW_JUMP_SPEED; EN.jump_t -= dt; }
            }
            if (EN_BEAST(EN.type) && EN.p.grounded && fabsf(ad) < 0.6f && !en_ground_ok(EN.p.x + cosf(EN.face) * 0.9f, EN.p.y + sinf(EN.face) * 0.9f, EN.p.z) && en_hop_ok(&EN, EN.face)) { EN.p.vz = 3.0f; EN.p.grounded = 0; EN.jump_t = 0.9f; v = EN.run_v; run = 1; }      // ledge_hop: dogs and beasts jump down off boxes and ledges after the player
            mx = cosf(EN.face) * v; my = sinf(EN.face) * v;
            if (g_nbrk && EN.p.grounded && !EN.fixed && !EN_NPC(EN.type) && EN.type != 2 && fabsf(ad) < 0.9f) {      // brk_enemy: a barrel or crate in the way for a moment and the enemy smashes it to get to you
                if (brk_block_ahead(EN.p.x, EN.p.y, EN.p.z, EN.face, EN.p.x, EN.p.y, 0)) { EN.bk_t += dt; if (EN.bk_t > 0.5f) { brk_block_ahead(EN.p.x, EN.p.y, EN.p.z, EN.face, EN.p.x, EN.p.y, 1); EN.bk_t = 0.0f; } } else EN.bk_t = 0.0f;
            }
            en_play(run ? EN.a_run : (EN.a_walk >= 0 ? EN.a_walk : EN.a_idle), ANIM_BLEND, 0);
        } else { EN.ch_hold = 1; en_play((EN.type == 13 && g_spd_have && rl_map() && fabsf(ad) > 0.15f && EN.a_walk >= 0) ? EN.a_walk : EN.a_idle, ANIM_BLEND, 0); }      /* (a child turning on the spot walks its legs round) */
        int tfear_ = g_pl_torch && EN_BEAST(EN.type) && EN.type != 4 && !EN_DUEL(EN) && !EN.fixed && dist < 3.4f && fabsf(pl->z - EN.p.z) < 2.0f && !torch_fear_off();      /* torch_fear: a beast near your torch backs off to about 3.4 m, facing you, and only now and then dares to lunge (about once in two seconds when in reach) */
        if (tfear_ && dist < 3.0f) { float aw_ = want + 3.14159265f; mx = cosf(aw_) * EN.walk_v * 0.75f; my = sinf(aw_) * EN.walk_v * 0.75f; en_play(EN.a_walk >= 0 ? EN.a_walk : EN.a_idle, ANIM_BLEND, 0); }
        else if (tfear_) { mx = my = 0.0f; en_play(EN.a_idle, ANIM_BLEND, 0); }
        if (!(tfear_ && frand() > 0.5f * dt) && dist < ((EN.type == 13 && g_spd_have && rl_map()) ? 4.4f : EN.reach) && EN.cool <= 0.0f && fabsf(ad) < (EN_SHOOTER(EN.type) ? 0.25f : ((EN.type == 13 && g_spd_have && rl_map()) ? 0.9f : 0.6f)) && EN.n_atk > 0 && (!EN_SHOOTER(EN.type) || en_clear_shot(pl))) {
            int a = EN.a_atk[(int)(frand() * EN.n_atk) % EN.n_atk]; if (EN_DUEL(EN)) a = du_pick(a);      /* npc_hunter */
            EN.sdur = en_len(a) / EN.atk_rate; if (EN.sdur < 0.4f) EN.sdur = 0.4f; if (EN.sdur > 3.0f) EN.sdur = 3.0f;
            float tx = ENEMY.anim[a].tx, ty = ENEMY.anim[a].ty, tl = sqrtf(tx * tx + ty * ty);
            if (tl > 2.5f) { tx *= 2.5f / tl; ty *= 2.5f / tl; }
            EN.vx = (cosf(EN.face) * tx - sinf(EN.face) * ty) / EN.sdur;
            EN.vy = (sinf(EN.face) * tx + cosf(EN.face) * ty) / EN.sdur;
            EN.state = E_ATTACK; EN.st = 0.0f; EN.hits = 0; EN.dl_dodge = 0; snd_play_at((EN.type == 1 || EN.type == 6) ? S_RAT_ATK : (EN.type == 2 ? S_CROW_ATK : (EN_BEAST(EN.type) ? S_CB_SWING : S_ENEMY_SWING)), EN.p.x, EN.p.y, 0.9f);
            en_play(a, 0.12f, 1);
        }
        if (dist > EN.aggro * 2.0f) EN.state = E_IDLE;
        break; }
    case E_ATTACK: {
        if (EN.dl_dodge) {      // eileen_duel: a sidestep / roll: it only moves her
            EN.st += dt; mx = EN.vx; my = EN.vy;
            if (EN.st >= EN.sdur) { EN.dl_dodge = 0; EN.state = E_CHASE; EN.dl_t = 0.2f + frand() * 0.4f; }
            break;
        }
        EN.st += dt; float f = EN.st / EN.sdur;
        if (f < 0.35f) turn_to(&EN.face, want, (EN.type == 13 && g_spd_have && rl_map() ? 0.4f : 3.5f) * dt);              // tracks you during the wind-up, then commits
        mx = EN.vx; my = EN.vy;
        if (dist < (EN.type ? EN.bod + 0.2f : 1.0f)) mx = my = 0.0f;
        if (EN.type == 13 && g_spd_have && rl_map()) {      /* rom_fight: a child crouches, leaps at where you were, lands, and is then open for a moment */
            if (f < 0.35f) { mx = my = 0.0f; EN.hits &= ~4; }
            else if (f < 0.62f) {
                if (!(EN.hits & 4)) { EN.hits |= 4; float sp_ = (dist - 0.7f) / (0.27f * EN.sdur); if (sp_ < 3.0f) sp_ = 3.0f; if (sp_ > 14.0f) sp_ = 14.0f; EN.vx = cosf(EN.face) * sp_; EN.vy = sinf(EN.face) * sp_; EN.p.vz = 3.4f; EN.p.grounded = 0; snd_play_at(S_RAT_ATK, EN.p.x, EN.p.y, 0.9f); }
                mx = EN.vx; my = EN.vy;
            } else mx = my = 0.0f;
        }
        int win = f >= 0.5f;                                            // 2-hit combos can connect once per half
        if (EN_DUEL(EN) && g_du_gun[du_i()]) {      /* npc_hunter: the blunderbuss goes off mid-animation: a wide spread (0.5 rad), up to 10 m, less damage than a blow, and it staggers you if it catches you swinging */
            if (f > 0.45f && !(EN.hits & 1)) { EN.hits |= 1; snd_play_at(S_GUN, EN.p.x, EN.p.y, 1.0f); { float cf_ = cosf(EN.face), sf_ = sinf(EN.face); glow_add(EN.p.x + cf_ * 0.7f, EN.p.y + sf_ * 0.7f, EN.p.z + 1.3f, 1.6f); for (int k = 0; k < 3; k++) smoke_puff(EN.p.x + cf_ * 0.8f, EN.p.y + sf_ * 0.8f, EN.p.z + 1.3f, 0.3f); }
                float a2 = want - EN.face; while (a2 > 3.14159265f) a2 -= 6.28318531f; while (a2 < -3.14159265f) a2 += 6.28318531f;
                if (!invuln && fabsf(a2) < 0.5f && dist < 10.0f && en_clear_shot(pl)) { dmg = EN.dmg * 0.6f * (dist < 4.0f ? 1.3f : 1.0f) * night_dmg(); if (g_pl_windup && g_pstag_cd <= 0.0f) g_pl_stag_req = 1; } }
        } else if (EN_SHOOTER(EN.type)) {                                            // rifleman / wheelchair: one shot mid-animation, if the line is still clear
            if (f > 0.5f && !(EN.hits & 1)) { EN.hits |= 1; snd_play_at(S_GUN, EN.p.x, EN.p.y, 0.9f); { float cf_ = cosf(EN.face), sf_ = sinf(EN.face); glow_add(EN.p.x + cf_ * 0.7f, EN.p.y + sf_ * 0.7f, EN.p.z + 1.3f, 1.3f); for (int k = 0; k < 2; k++) smoke_puff(EN.p.x + cf_ * 0.8f, EN.p.y + sf_ * 0.8f, EN.p.z + 1.3f, 0.25f); } float a2 = want - EN.face; while (a2 > 3.14159265f) a2 -= 6.28318531f; while (a2 < -3.14159265f) a2 += 6.28318531f; if (!invuln && fabsf(a2) < 0.35f && en_clear_shot(pl)) dmg = EN.dmg * night_dmg(); }
        } else if (EN.type != 0) {                                      // creatures bite / peck: one contact hit per attack, mid-animation
            if (f > (EN.type == 13 && g_spd_have && rl_map() ? 0.4f : 0.25f) && f < (EN.type == 13 && g_spd_have && rl_map() ? 0.75f : 0.8f) && !(EN.hits & 1) && dist < EN.reach + (EN.type == 13 && g_spd_have && rl_map() ? 0.8f : 0.4f) && fabsf(pl->z - EN.p.z) < 1.6f) { EN.hits |= 1; if (!invuln) { dmg = EN.dmg * night_dmg(); if (EN.type == 25) g_wl_grab_req = 1; } }
        } else if (f > 0.2f && f < 0.85f && !(EN.hits & (1 << win))) {
            float A[3], B[3];
            char_blade(&ENEMY, EN.p.x, EN.p.y, EN.p.z, EN.face, A, B);
            if (blade_hits(A, B, pl->x, pl->y, pl->z, 0.35f)) { EN.hits |= 1 << win; if (!invuln) { dmg = EN.dmg * night_dmg(); if (EN.type == 1 && hard_tier() > 0 && g_pois_t <= 0.0f) { g_pois_build += 15.0f; if (g_pois_build > g_pcfg[0]) { g_pois_build = g_pcfg[0]; g_pois_t = g_pcfg[3]; snd_play(S_PLAYER_HURT, 0.7f); maplog("poisoned (rat bite)%s%s", "", ""); } } } }      /* rat_poison: each bite that lands adds 15 poison build-up in the blood moon */
        }
        if (EN_DUEL(EN) && dmg > 0.0f && du_on() && !g_du_gun[du_i()]) dmg *= (g_du_chg[du_i()] ? 1.8f : 1.0f) * ((EN.type == 20 && g_du_form[du_i()]) ? 1.25f : 1.0f);      /* npc_hunter: a charged blow hits 1.8 times as hard; Henryk's unfolded cleaver 1.25 times */
        if (EN.st >= EN.sdur && EN.type == 13 && g_spd_have && rl_map()) { EN.state = E_HURT; EN.stagger = 0; EN.dl_mode = 9; EN.st = 0.0f; EN.sdur = 1.5f; EN.vx = EN.vy = 0.0f; EN.hits = 0; en_play(EN.n_hurt ? EN.a_hurt[0] : EN.a_idle, 0.08f, 1); break; }      /* rom_fight: the landing leaves it open (dl_mode 9: no hard head for this moment) */
        if (EN.st >= EN.sdur && EN_DUEL(EN) && !EN.dl_dodge && !g_du_gun[du_i()] && du_chain(dist)) { }      /* npc_hunter: the combo goes on */
        else if (EN.st >= EN.sdur && EN_DUEL(EN) && g_du_gun[du_i()]) { g_du_gun[du_i()] = 0; EN.state = E_CHASE; EN.dl_t = 0.0f; EN.cool = 0.3f + frand() * 0.4f; }      /* after a shot: straight back to the dance */
        else if (EN.st >= EN.sdur) { EN.state = E_CHASE; EN.dl_t = 0.0f; EN.cool = EN_DUEL(EN) ? (g_du_tac2[du_i()] ? 0.25f + frand() * 0.4f : 0.5f + frand() * 0.7f) : EN.type == 7 ? 2.0f + frand() * 1.4f : (EN.type == 15 ? 1.8f + frand() * 1.2f : EN.type >= 5 ? 1.2f + frand() * 1.0f : 0.8f + frand() * 0.8f); }      // werewolf / troll walk in again between blows
        break; }
    case E_HURT:
        EN.st += dt;
        if (EN.st >= EN.sdur) { EN.state = E_CHASE; EN.cool = (EN.type == 13 && g_spd_have && rl_map()) ? 1.3f + frand() * 1.0f : 0.4f; EN.stagger = 0; if (EN.dl_mode == 9) EN.dl_mode = 0; }
        break;
    case E_DEAD:
        EN.st += dt;
        if (EN.type == 13 && rl_map() && EN.st > 0.9f && EN.st < 2.3f && frand() < dt * 22.0f) smoke_puff(EN.p.x + (frand() - 0.5f) * 1.2f, EN.p.y + (frand() - 0.5f) * 1.2f, EN.p.z + 0.2f + frand() * 0.5f, 0.7f);      /* her children fade away in smoke */
        break;
    }
    if (EN.state >= 0 && EN.state < 5) g_en_st[EN.state]++;
    if ((mx != 0.0f || my != 0.0f) && EN.p.grounded && EN.type != 2 && EN.type != 4 && EN.state != E_DEAD && EN.state != E_HURT) { float sp_ = sqrtf(mx * mx + my * my); if (!en_ground_ok(EN.p.x + mx / sp_ * 0.7f, EN.p.y + my / sp_ * 0.7f, EN.p.z)) { mx = my = 0.0f; if (EN.state == E_CHASE) en_play(EN.a_idle, ANIM_BLEND, 0); } }      // no_ledge_jump: never walk off a drop
    if (!((EN.state == E_IDLE || EN.state == E_DEAD) && mx == 0.0f && my == 0.0f && EN.p.grounded && EN.p.vz == 0.0f)) {      // standing still on the ground (or lying dead): the collision step would change nothing
        uint64_t pp0_ = sceKernelGetProcessTimeWide();
        int pk_ = 1; if (!EN_DUEL(EN) && dist > 9.0f) pk_ = dist > 20.0f ? 3 : 2;      // enemy_lod: far chasers collide every 2nd / 3rd frame (the Drydock's 12 hunters cost ~25 ms a frame in the log)
        if (pk_ == 1 || ((g_frame_ctr + (unsigned)(ECUR - ENS)) % (unsigned)pk_) == 0) pl_update(&world, &EN.p, mx * dt * pk_, my * dt * pk_, dt * pk_);
        g_prof_e[0] += (double)(sceKernelGetProcessTimeWide() - pp0_);
    }
    { float r = (EN.state == E_CHASE && (mx != 0.0f || my != 0.0f)) ? EN.loco_rate : (EN.state == E_ATTACK ? EN.atk_rate : 1.0f); if (EN.type == 21 && EN.a_fight >= 0 && (EN.a_cur == EN.a_fight || EN.a_prev == EN.a_fight)) { r = 0.22f; if (EN.blend_len < 0.9f) EN.blend_len = 0.9f; } EN.t_cur += dt * r; EN.t_prev += dt * (EN.type == 21 && EN.a_prev == EN.a_fight ? 0.22f : 1.0f); }      // doll_slow: kneeling down and rising again at 22 % speed, with a slow 0.9 s crossfade each way
    if (EN.state == E_DEAD && EN.a_death >= 0 && EN.a_cur == EN.a_death) { float len = en_len(EN.a_death); if (EN.t_cur > len - 0.04f) EN.t_cur = len > 0.08f ? len - 0.04f : 0.0f; }     // stay on the ground once the fall has played
    if (EN.blend > 0.0f) { EN.blend -= dt / EN.blend_len; if (EN.blend < 0.0f) EN.blend = 0.0f; }
    int skin_it = dist < FOG_END + 4.0f;                                          // out of fog range nobody sees it: skip the pose and the skinning
    if (skin_it && g_fpl_ok && dist > 5.0f) {                                     // ...and so does anything outside last frame's view
        for (int k = 0; k < 6; k++) if (g_fpl_prev[k][0] * EN.p.x + g_fpl_prev[k][1] * EN.p.y + g_fpl_prev[k][2] * (EN.p.z + 1.0f) + g_fpl_prev[k][3] < -3.5f) { skin_it = 0; break; }
        if (skin_it && dist > 16.0f && ((g_frame_ctr + (unsigned)(ECUR - ENS)) & 1u)) skin_it = 0;      // far ones animate every other frame
        if (skin_it && EN.type == 13 && rl_map() && dist > 7.0f && ((g_frame_ctr + (unsigned)(ECUR - ENS)) & 1u)) skin_it = 0;      /* rom_lod: her seven children, 7 m or more away, are posed and skinned every other frame (the fight costs about 10 ms a frame more than the other arenas) */
    }
    {   // a body that has finished falling never changes: pose and skin it once, then leave it alone
        static unsigned char dead_done[MAX_ENEMIES]; int di_ = (int)(ECUR - ENS);
        if (di_ >= 0 && di_ < MAX_ENEMIES) {
            if (EN.state != E_DEAD) dead_done[di_] = 0;
            else if (dead_done[di_] == 2) skin_it = 0;
            else if (skin_it && EN.a_death >= 0 && EN.a_cur == EN.a_death && EN.t_cur > en_len(EN.a_death) - 0.06f) dead_done[di_] = (dead_done[di_] == 1) ? 2 : 1;      // skinned at the final pose (once more, to be safe)
        }
    }
    if (skin_it) {
        uint64_t ps0_ = sceKernelGetProcessTimeWide();
        CUR = &ENEMY;
        if (EN.type == 20 && ENEMY.hand >= 0 && ENEMY.nWA) {      /* henryk_xform: the saw cleaver unfolds when he swings and folds again afterwards, like the player's */
            int o_ = cwpick(&ENEMY, "open"), c_ = cwpick(&ENEMY, "closeidle"); if (c_ < 0) c_ = cwpick(&ENEMY, "closedidle");
            float dt_ = g_glow_t - EN.xf_t; if (dt_ < 0.0f || dt_ > 0.1f) dt_ = 0.033f; EN.xf_t = g_glow_t;
            int want_ = du_on() && EN.hostile ? g_du_form[du_i()] : ((EN.hostile && EN.state == E_ATTACK) ? 1 : 0);      /* npc_hunter: the cleaver keeps the form he has chosen */
            if (want_ != EN.xf_dir) { EN.xf_dir = want_; if (g_snd_nv[S_W_CLEAV_XFORM]) snd_play_at(S_W_CLEAV_XFORM, EN.p.x, EN.p.y, 0.7f); }
            EN.xf += (want_ ? 1.0f : -1.0f) * dt_ / 0.3f; if (EN.xf < 0.0f) EN.xf = 0.0f; if (EN.xf > 1.0f) EN.xf = 1.0f;
            if (o_ >= 0 && EN.xf > 0.0f) weapon_sample(o_, weapon_len(o_) * EN.xf); else if (c_ >= 0) weapon_sample(c_, 0.0f); else ENEMY.wset = 0;
        }
        hunter_pose(EN.a_cur, EN.t_cur, EN.a_prev, EN.t_prev, EN.blend);
        hunter_skin();
        CUR = &HUNT;
        g_prof_e[1] += (double)(sceKernelGetProcessTimeWide() - ps0_);
    }
    return dmg;
}
static float enemy_update(float dt, const Player *pl, int invuln) {      // hk_fight: Henryk and Eileen pick their targets; everyone else goes straight to the normal update
    if (g_eil_state == 0 && EN.hostile && EN.state != E_DEAD && EN.hp_max > 1.0f) { if (EN.type == 20) { g_hk_hp = EN.hp / EN.hp_max; if (g_hk_hp < 0.02f) g_hk_hp = 0.02f; g_hk_pos[0][0] = EN.p.x; g_hk_pos[0][1] = EN.p.y; g_hk_pos[0][2] = EN.p.z; g_hk_pos[0][3] = EN.face; } else if (EN.type == 19 && EN.ally) { g_hk_eh = EN.down_t > 0.0f ? 0.5f : EN.hp / EN.hp_max; if (g_hk_eh < 0.02f) g_hk_eh = 0.02f; g_hk_pos[1][0] = EN.p.x; g_hk_pos[1][1] = EN.p.y; g_hk_pos[1][2] = EN.p.z; g_hk_pos[1][3] = EN.face; } }      /* henryk_memory */
    if (EN.state != E_DEAD && EN.hostile && EN.type == 20) {      // Henryk: Eileen while you are away, you once you come close (or now and then)
        int ei = hk_find(19); int ok = ei >= 0 && ENS[ei].ally && ENS[ei].down_t <= 0.0f;
        EN.tgt_t -= dt; if (EN.tgt_t <= 0.0f) { float dp = hypotf(pl->x - EN.p.x, pl->y - EN.p.y); EN.tgt = (ok && (dp > 5.5f || frand() < 0.3f)) ? 1 : 0; EN.tgt_t = 2.0f + frand() * 2.5f; }
        if (EN.tgt == 1 && ok) {
            Player fk = *pl; fk.x = ENS[ei].p.x; fk.y = ENS[ei].p.y; fk.z = ENS[ei].p.z;
            float d = enemy_update_core(dt, &fk, 0); if (d > 0.0f) eileen_ally_hurt(ei, d * 0.55f); return 0.0f;
        }
        if (EN.tgt == 1) EN.tgt = 0;
    }
    if (EN.state != E_DEAD && EN.ally && EN.type == 19) {      // Eileen: always Henryk
        int hi = hk_find(20);
        if (hi < 0) { eileen_ally_end(); return 0.0f; }
        if (!ENS[hi].hostile) return 0.0f;      // (he has not been set up yet this frame)
        if (EN.down_t > 0.0f) { EN.down_t -= dt; if (EN.down_t <= 0.0f) { EN.down_t = 0.0f; EN.hp = EN.hp_max * 0.5f; } }
        Player fk = *pl; fk.x = ENS[hi].p.x; fk.y = ENS[hi].p.y; fk.z = ENS[hi].p.z;
        float d = enemy_update_core(dt, &fk, 0);
        if (d > 0.0f && EN.down_t <= 0.0f) { Enemy *sv = ECUR; ECUR = &ENS[hi]; enemy_hurt(d * 0.55f); ECUR = sv; }
        return 0.0f;
    }
    return enemy_update_core(dt, pl, invuln);
}

