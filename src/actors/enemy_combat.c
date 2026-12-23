// actors/enemy_combat.c: corpses, respawn, stagger, drops, damage, sight
// (re)spawn enemy `slot` on open floor 4-11 m from (px,py,pz) with a clear line to it, away from the other enemies
static void corpse_tune(const char *map, float *dz, float *fwd, float *side) {      // corpse_tune: how far a werewolf corpse placed in the level is moved: up, along the way the wolf faces (+ = toward its head), to its left. The basement's wolf lay a body length out of place. ux0:data/bbpsx/corpse_dz.txt: lines of "<map> <up> <forward> <left>" (metres) override it
    *dz = 0.0f; *fwd = !strcasecmp(map, "de_basement") ? -1.2f : 0.0f; *side = 0.0f;
    FILE *f = fopen("ux0:data/bbpsx/corpse_dz.txt", "r"); if (f) { char m_[48]; float a_, b_, c_; while (fscanf(f, "%47s %f %f %f", m_, &a_, &b_, &c_) == 4) if (!strcasecmp(m_, map)) { *dz = a_; *fwd = b_; *side = c_; } fclose(f); }
}
// a dead creature the map put in the level (crow / rabid dog / werewolf corpses): laid down in its death pose, never gets up  (corpse_lay)
static void corpse_lay(int slot) {
    ECUR = &ENS[slot]; Char *sv = CUR; CUR = &ENEMY;
    EN.placed = 1; EN.p.x = EN.hx; EN.p.y = EN.hy; EN.p.z = EN.hz; EN.p.vz = 0.0f; EN.p.grounded = 1; EN.face = EN.hyaw;
    EN.hp = 0.0f; EN.state = E_DEAD; EN.st = 100.0f; EN.dmg_t = 0.0f; EN.dmg_sum = 0; EN.stagger = 0; EN.vx = EN.vy = 0.0f;
    int a = EN.type == 2 ? hunter_anim_has("DeathFrame") : (EN.type == 6 ? hunter_anim_has("DeathFrame") : hunter_anim_pick("Dead", NULL));
    if (a < 0) a = EN.a_death; else EN.a_death = a;      // (the dead-pose clamp keys on a_death)
    if (a < 0) { EN.p.x = EN.p.y = 100000.0f; EN.p.grounded = 1; EN.p.vz = 0.0f; }      // no_corpses: a map corpse with no death pose would stand in a T pose: it is not placed
    if (a >= 0) { float len = en_len(a); EN.a_cur = a; EN.a_prev = -1; EN.t_cur = len > 0.08f ? len - 0.04f : 0.0f; EN.blend = 0.0f; }
    CUR = sv;
}
static void enemy_reset(int slot, float px, float py, float pz) {
    ECUR = &ENS[slot];
    if (EN.type == 4) { boss_reset(); return; }
    if (EN.corpse) { corpse_lay(slot); return; }
    if (!EN_NPC(EN.type) && g_ng > 0) { float o_ = EN.ng_m > 0.0f ? EN.ng_m : 1.0f, m_ = ng_hpm(); if (fabsf(m_ - o_) > 1e-4f) { EN.hp_max *= m_ / o_; EN.ng_m = m_; } }      // ngplus: tougher every cycle
    if (EN.type != 0 || EN.fixed) {                                                // creatures (and map-placed Yharnamites) go back to where the map put them
        float gz; EN.placed = 1;
        EN.p.x = EN.hx; EN.p.y = EN.hy; EN.p.z = (EN.type != 21 && cw_floor(&world, EN.hx, EN.hy, EN.hz + 1.0f, &gz)) ? gz : EN.hz; EN.p.vz = 0.0f; EN.p.grounded = 0;
        EN.face = EN.hyaw; EN.hp = EN.hp_max; if (EN.type == 5 && !strcasecmp(cur_map, "ic_firstfloorsickroom")) EN.hp = EN.hp_max * 0.5f; EN.state = E_IDLE; EN.st = 0; EN.cool = 0.5f + 0.3f * slot; EN.hits = 0; EN.dmg_t = 0; EN.dmg_sum = 0; EN.stagger = 0; EN.visc_used = 0;
        EN.a_cur = EN.a_idle >= 0 ? EN.a_idle : 0; EN.jump_t = 0.0f; EN.a_prev = -1; EN.t_cur = (float)slot * 0.37f; EN.t_prev = EN.blend = 0.0f; EN.blend_len = ANIM_BLEND; EN.vx = EN.vy = 0.0f;
        return;
    }
    static const float rad[4] = { 7.0f, 9.0f, 5.0f, 11.0f };
    { float gz; if (cw_floor(&world, px, py, pz + 1.0f, &gz)) pz = gz; }          // the player may still be falling at spawn
    float x = px + 4.0f, y = py, z = pz; int found = 0;
    for (int r = 0; r < 4 && !found; r++) for (int k = 0; k < 12 && !found; k++) {
        float an = (k * 0.5236f) + slot * 0.9f;                                  // each slot starts at a different bearing
        float cx = px + rad[r] * cosf(an), cy = py + rad[r] * sinf(an), fz;
        float o[3] = { px, py, pz + 1.2f }, d[3] = { cosf(an), sinf(an), 0.0f }, th;
        if (cw_raycast(&world, o, d, rad[r], &th)) continue;                     // wall in the way
        if (!cw_floor(&world, cx, cy, pz + 0.6f, &fz) || fabsf(fz - pz) > 0.5f) continue;
        int clash = 0;
        for (int j = 0; j < NUM_ENEMIES; j++) if (j != slot && ENS[j].placed) { float ex = ENS[j].p.x - cx, ey = ENS[j].p.y - cy; if (ex*ex + ey*ey < 2.5f * 2.5f) clash = 1; }
        if (clash) continue;
        x = cx; y = cy; z = fz; found = 1;
    }
    EN.placed = 1;
    EN.p.x = x; EN.p.y = y; EN.p.z = z; EN.p.vz = 0.0f; EN.p.grounded = 0;
    EN.face = atan2f(py - y, px - x);
    EN.hp = EN.hp_max; EN.state = E_IDLE; EN.st = 0; EN.cool = 1.0f + slot * 0.7f; EN.hits = 0; EN.dmg_t = 0; EN.dmg_sum = 0; EN.stagger = 0; EN.visc_used = 0;
    EN.a_cur = EN.a_idle >= 0 ? EN.a_idle : 0; EN.a_prev = -1; EN.t_cur = EN.t_prev = EN.blend = 0.0f; EN.blend_len = ANIM_BLEND;
    EN.vx = EN.vy = 0.0f;
}

// a parried / staggered enemy is held open for STAGGER_TIME
static void enemy_stagger(void) {
    if (!en_ok || EN.state == E_DEAD) return;
    if (EN.type == 4) { boss_stagger(); return; }
    EN.visc_used = 0;
    EN.state = E_HURT; EN.stagger = 1; EN.st = 0.0f; EN.sdur = STAGGER_TIME; EN.vx = EN.vy = 0.0f; EN.hits = 0;
    en_play(EN.type == 5 && g_were_counter >= 0 ? g_were_counter : (EN.a_stag >= 0 ? EN.a_stag : (EN.n_hurt ? EN.a_hurt[0] : -1)), 0.06f, 1);
}
// the player's cleaver connected
#define NIGHT2_HP 1.6f      /* night_two: after Gascoigne the ordinary enemies take 60% more to kill... */
#define NIGHT2_DMG 1.4f     /* ...hit 40% harder... */
#define NIGHT2_ECHO 2.5f    /* ...and drop 2.5x the blood echoes */
static int night2_on(void) { return gas_night() && EN.type != 4 && !EN_NPC(EN.type); }
/* hard_tier: the blood moon (Rom dead) is tier 1; once Gehrman has fallen in a blood moon it is tier 2 (the last hour). Every new game plus starts at tier 1 and keeps it, and each cycle makes the same tiers bite harder (cycle factor, 8 cycles at most) */
static int hard_tier(void) { if (g_rush) return 0; int t = ((g_story & 4) || g_ng > 0) ? 1 : 0; if (t && (g_story & 4) && g_gh_dead && !g_gh_redo) t = 2; return t; }
static float hard_cyc(void) { return 1.0f + 0.25f * (float)(g_ng > 8 ? 8 : g_ng); }
static int hard_on(void) { return hard_tier() > 0 && EN.type != 4 && !EN_NPC(EN.type); }
static float tier_hp(void) { return 1.0f + 0.12f * (float)hard_tier() * hard_cyc(); }
static float tier_dm(void) { return 1.0f + 0.08f * (float)hard_tier() * hard_cyc(); }
static float tier_echo(void) { return 1.0f + 0.30f * (float)hard_tier() * hard_cyc(); }
static void henryk_dies(void);
static void badge_drop(float x, float y, float z);
static float g_hk_hp, g_hk_eh, g_hk_pos[2][4];      /* (g_hk_pos: where each stood, x y z facing; [0] Henryk, [1] Eileen) */
static float g_hk_hp_dummy_;      /* henryk_memory: how much health Henryk and Eileen have left in their fight (0 = untouched), kept when you leave the arena and in the save */
static int g_eil_fell; static float g_eil_dpos[3];      // hk_fight: Eileen was killed by Henryk (and where): the badge is then left on the ground
static float g_eil_keep;      // hk_fight: the fraction of health she had when she turns on you (0 = full)
static int g_eil_angry;      // hk_fight: you struck Eileen while she fought beside you: she turns on you once Henryk is dead
static int badge_have(void) { for (int i = 0; i < MAX_INV; i++) if (g_inv[i].n > 0 && !strcmp(g_inv[i].key, "CrowHunterBadge")) return 1; return 0; }
static float night_dmg(void) { return (night2_on() ? NIGHT2_DMG : 1.0f) * (hard_on() ? tier_dm() : 1.0f); }
static int drop_pick(float x, float y, float z, int bul, int vial, const char *key, const char *label, int kcnt, int kcat) {      // enemy_drops: what a creature drops lies on the floor where it fell, to be picked up with X (0 = no free slot: the caller gives it straight to you instead)
    int slot = -1; if (nPicks < MAX_PICKS) slot = nPicks++; else for (int i = 0; i < nPicks; i++) if (picks[i].dyn && picks[i].taken) { slot = i; break; }
    if (slot < 0) return 0;
    float gz = z; if (!cw_floor(&world, x, y, z + 1.0f, &gz) || fabsf(gz - z) > 2.5f) gz = z;
    Pickup pk; memset(&pk, 0, sizeof pk); pk.x = x; pk.y = y; pk.z = gz; pk.dyn = 1; pk.norefresh = 0;
    if (bul > 0) { PItem *it = &pk.it[pk.ni++]; it->cat = 1; it->count = bul; snprintf(it->key, sizeof it->key, "QuicksilverBullets"); snprintf(it->label, sizeof it->label, "QUICKSILVER BULLET"); }
    if (vial > 0) { PItem *it = &pk.it[pk.ni++]; it->cat = 0; it->count = vial; snprintf(it->key, sizeof it->key, "BloodVial"); snprintf(it->label, sizeof it->label, "BLOOD VIAL"); }
    if (key && pk.ni < 2) { PItem *it = &pk.it[pk.ni++]; it->cat = kcat; it->count = kcnt; snprintf(it->key, sizeof it->key, "%s", key); snprintf(it->label, sizeof it->label, "%s", label); }
    pk.count = 1; picks[slot] = pk; return 1;
}
static void enemy_hurt(float dmg) {
    if (en_ok && EN.type == 19 && !EN.hostile && EN.state != E_DEAD && g_eil_dd == 0 && !g_dlg_open && !strcasecmp(cur_map, "drydock")) {      // eil_drunk: strike her at the Drydock and she answers, then the fight begins there
        g_eil_dd = 1; g_dlg_n = 0; g_dlg_i = 0; g_dlg_who = -1; g_dlg_name = "Eileen the Crow"; memset(g_dlg_spk, 0, sizeof g_dlg_spk);
        g_dlg[g_dlg_n++] = "You sorry drunk..."; g_dlg_snd[0] = S_E_AGGRO; g_dlg_open = 1; snd_play(S_E_AGGRO, 1.0f); maplog("eileen: struck at the Drydock%s%s", "", ""); return;
    }
    if (en_ok && EN.ally && EN.state != E_DEAD) { if (!g_eil_angry) { g_eil_angry = 1; snd_play(S_E_AGGRO, 1.0f); maplog("eileen: you struck her - she will turn on you%s%s", "", ""); } return; }      // hk_fight
    if (!en_ok || EN.state == E_DEAD || EN.ally || (EN_NPC(EN.type) && !EN.hostile)) return;
    if (night2_on()) dmg /= NIGHT2_HP;
    if (hard_on()) dmg /= tier_hp();      /* hard_tier */
    if (EN.type == 13 && g_spd_have && rl_map() && !g_fire_dot) { float a_ = atan2f(g_ply - EN.p.y, g_plx - EN.p.x) - EN.face; while (a_ > 3.14159265f) a_ -= 6.28318531f; while (a_ < -3.14159265f) a_ += 6.28318531f; if (fabsf(a_) < 0.7f && EN.dl_mode != 9) { dmg *= 0.2f; for (int k_ = 0; k_ < 4; k_++) spark_spawn(EN.p.x + cosf(EN.face) * 0.8f, EN.p.y + sinf(EN.face) * 0.8f, EN.p.z + 0.6f, 0.1f); snd_play_at_p(S_PARRY, EN.p.x, EN.p.y, 0.5f, 1.6f); } }      /* rom_fight: a child of Rom's head is hard crystal: struck from the front it takes a fifth of the blow. Go for the sides and the back */
    if (EN_DUEL(EN) && EN.dl_dodge && EN.state == E_ATTACK && EN.st < EN.sdur * 0.65f) return;      // eileen_duel: nothing touches her while she rolls      // (19: Eileen cannot be hurt)
    if (g_fire_dot && EN.type != 4 && EN.hp - dmg > 0.0f) { EN.hp -= dmg; EN.dmg_sum += (int)(dmg + 0.5f); EN.dmg_t = 3.0f; return; }      // burn_quiet: the fire eating at a creature does not make it flinch
    if (!g_blood_gun) snd_play_at(S_HIT, EN.p.x, EN.p.y, 1.0f);
    if (!g_fire_dot && EN.hp - dmg > 0.0f && frand() < (EN.type == 4 ? 0.35f : 0.6f)) snd_play_at(EN.type == 4 ? (cb_map() ? S_CB_HURT : S_BOSS_HURT) : ((EN.type == 1 || EN.type == 6) ? S_RAT_HURT : ((EN.type == 0 || (EN.type >= 8 && EN.type <= 11) || EN.type == 17) ? S_ENEMY_HURT : (EN_BEAST(EN.type) ? S_CB_HURT : S_COUNT))), EN.p.x, EN.p.y, EN_BEAST(EN.type) ? 0.7f : 1.0f);
    if (!g_blood_gun) stain_add(5 + (dmg > 60.0f ? 3 : 0) + (EN.hp - dmg <= 0.0f ? 3 : 0), 0.35f, 1.45f);
    if (!g_fire_dot) blood_hit(EN.p.x, EN.p.y, EN.p.z + (EN.zlo + EN.zhi) * 0.5f, g_plx, g_ply, dmg, EN.type == 1 || EN.type == 2 ? 0.5f : (EN.type == 4 ? 1.4f : 1.0f));
    if (EN.type == 4) { boss_hurt(dmg); return; }
    if ((EN.type == 9 || (EN.type == 8 && g_sab_board) || (EN.type == 0 && g_yh0_board)) && EN.n_imp > 0 && !EN.stagger && EN.state != E_ATTACK && !g_visc_kill && !g_fire_dot && !g_blood_gun) {      /* (the sabre men block too once they carry the board) */      /* (only yh_shield.bin, the man with the broken wooden board: yh_board.bin is in fact the sabre man, who does not block) */      /* guard_break: the board and shield men block what comes at their front; charged, heavy and transform attacks knock the board aside (a stagger with GuardBreak); from the side or behind nothing is blocked */
        float ba_ = atan2f(g_ply - EN.p.y, g_plx - EN.p.x) - EN.face; while (ba_ > 3.14159265f) ba_ -= 6.28318531f; while (ba_ < -3.14159265f) ba_ += 6.28318531f;
        if (fabsf(ba_) < 1.1f) {
            static float gacc_[MAX_ENEMIES], gtl_[MAX_ENEMIES]; int gi_ = (int)(ECUR - ENS); if (gi_ < 0 || gi_ >= MAX_ENEMIES) gi_ = 0;      /* guard_buildup: every blocked blow wears the guard down by its own damage (heavier weapons sooner); it recovers if you stop for 4 s */
            if (g_glow_t - gtl_[gi_] > 4.0f || g_glow_t < gtl_[gi_]) gacc_[gi_] = 0.0f; gtl_[gi_] = g_glow_t; gacc_[gi_] += dmg;
            if (g_hit_break || gacc_[gi_] >= EN.hp_max * 0.6f) { gacc_[gi_] = 0.0f; enemy_stagger(); maplog(g_hit_break ? "guard break%s%s" : "guard break (worn down)%s%s", "", ""); }
            else if (EN.hp - dmg * 0.1f > 0.0f) { EN.hp -= dmg * 0.1f; EN.dmg_sum += (int)(dmg * 0.1f + 0.5f); EN.dmg_t = 3.0f; EN.vx = EN.vy = 0.0f; EN.state = E_HURT; EN.st = 0.0f; EN.sdur = 0.4f; en_play(EN.a_imp[EN.next_hurt++ % EN.n_imp], 0.05f, 1); return; }
            else dmg *= 0.1f;      /* the chip that finishes him: he falls like from any other blow (before, chip damage stopped at 1 health, so a guarding man could not be killed) */
        }
    }
    if (EN.stagger && EN.hp - dmg > 0.0f) { EN.hp -= dmg; EN.dmg_sum += (int)(dmg + 0.5f); EN.dmg_t = 3.0f; return; }   // staggered: hits don't break the opening
    if (EN.hp - dmg > 0.0f) {          // no_stunlock: nobody can be interrupted again for a moment after being staggered (the giant pig is never interrupted mid-attack and recovers slower)
        if (EN.stag_cd > 0.0f || (EN.type == 15 && EN.state == E_ATTACK)) { EN.hp -= dmg; EN.dmg_sum += (int)(dmg + 0.5f); EN.dmg_t = 3.0f; return; }
        EN.stag_cd = EN.type == 15 ? 4.0f : 1.6f;
    }
    EN.hp -= dmg; EN.dmg_sum += (int)(dmg + 0.5f); EN.dmg_t = 3.0f;
    EN.vx = EN.vy = 0.0f; EN.hits = 0;
    if (EN.hp <= 0.0f) {
        if (EN.n_dalt > 0) EN.a_death = (g_visc_kill && EN.a_vdeath >= 0) ? EN.a_vdeath : EN.a_dalt[(int)(frand() * EN.n_dalt) % EN.n_dalt];      /* yh_anims: a visceral kill falls the visceral way, anything else one of the other falls */
        EN.state = E_DEAD; EN.st = 0.0f; EN.sdur = en_len(EN.a_death); snd_play_at((EN.type == 1 || EN.type == 6) ? S_RAT_DEATH : (EN.type == 2 ? S_CROW_DEATH : (EN_BEAST(EN.type) ? S_CB_HOWL : S_ENEMY_DEATH)), EN.p.x, EN.p.y, EN_BEAST(EN.type) ? 0.9f : 1.0f);
        { int v = echo_value(EN.type); if (night2_on()) v = (int)(v * NIGHT2_ECHO); if (hard_on()) v = (int)(v * tier_echo()); if (g_ng > 0) v = (int)(v * ng_hpm()); g_echoes += v; if (g_echo_gain_t <= 0.0f) g_echo_gain = 0; g_echo_gain += v; g_echo_gain_t = 2.5f; }     // blood echoes
        int d_bul = 0, d_vial = 0; const char *d_key = NULL, *d_lab = NULL;      // enemy_drops: collected here, then laid on the floor below
        if (EN.type == 11) d_bul += 3; else if (EN.type == 17) d_bul += 4; else if ((EN.type == 0 || EN.type == 9) && frand() < 0.45f) d_vial += 2;      // sure_drop: a rifleman always drops 3 quicksilver bullets, a wheelchair gunman always 4
        if (EN.type == 5 || EN.type == 7) {      // blood_stones: werewolves and trolls drop blood stones, each tier rarer; every point of insight makes them likelier
            float im_ = 1.0f + 0.1f * g_insight; float c0_ = 0.15f * im_, c1_ = 0.06f * im_, c2_ = 0.03f * im_; if (c0_ > 0.5f) c0_ = 0.5f; if (c1_ > 0.3f) c1_ = 0.3f; if (c2_ > 0.15f) c2_ = 0.15f;
            int got_ = 1;
            if (frand() < c2_) { d_key = "BloodstoneChunk"; d_lab = "BLOODSTONE CHUNK"; }
            else if (frand() < c1_) { d_key = "TwinBloodStoneShards"; d_lab = "TWIN BLOOD STONE SHARDS"; }
            else if (frand() < c0_) { d_key = "BloodStoneShard"; d_lab = "BLOOD STONE SHARD"; } else got_ = 0;
            if (!got_ && EN.type == 5) d_vial += 4; }
        int d_cnt = 1, d_cat = 5; if (EN.type == 2 && frand() < 0.35f) { d_key = "Pebble"; d_lab = "PEBBLE"; d_cnt = 1 + (int)(frand() * 3.0f); d_cat = 2; }      // crow_pebbles: a crow has a 35% chance to drop 1-3 pebbles
        if (d_bul || d_vial || d_key) {
            if (!drop_pick(EN.p.x, EN.p.y, EN.p.z, d_bul, d_vial, d_key, d_lab, d_cnt, d_cat)) { g_drop_bul += d_bul; g_drop_vial += d_vial; if (d_key) { inv_add(d_key, d_lab, d_cat, d_cnt); char t_[72]; snprintf(t_, sizeof t_, "OBTAINED %s", d_lab); say(t_); snd_play(S_PICKUP, 1.0f); } }      // (no free slot: straight into your pockets as before)
            else { char t_[96]; snprintf(t_, sizeof t_, "drop: type %d left %d bullets %d vials %s on the floor", EN.type, d_bul, d_vial, d_key ? d_key : "-"); maplog("%s%s", t_, ""); } }      // werewolf_vials: a werewolf that drops no blood stone drops 4 blood vials instead
        // starter_kit: gunmen drop bullets (70%), sabre / shield Yharnamites drop vials (45%)
        if (EN.type == 20) henryk_dies();      // hk_fight
        if (EN.type == 19) { g_eil_state = 2; snd_play(S_E_DEATH, 1.0f); music_boss(0); if (!badge_have()) { g_eileen_met = 1; inv_add("CrowHunterBadge", "CROW HUNTER BADGE", 3, 1); say("Received the Crow Hunter Badge"); snd_play(S_PICKUP, 1.0f); } }      // eileen_drop: you never talked to her at the Drydock, so she drops what she would have given you      // eileen_boss: she is gone for good
        en_play(EN.a_death, 0.08f, 1);
    } else {
        EN.state = E_HURT; EN.st = 0.0f; EN.dl_dodge = 0; EN.dl_mode = 0;
        int a = EN.n_hurt ? EN.a_hurt[EN.next_hurt++ % EN.n_hurt] : -1;
        EN.sdur = a >= 0 ? en_len(a) : 0.3f; if (EN.sdur > 0.9f) EN.sdur = 0.9f; if (EN.sdur < 0.3f) EN.sdur = 0.3f;
        en_play(a, 0.05f, 1);
    }
}

// one frame of AI + animation. Returns damage dealt to the player this frame.
static int en_clear_shot(const Player *pl) {      // nothing solid between the rifle and the player
    float dx = pl->x - EN.p.x, dy = pl->y - EN.p.y, d = sqrtf(dx * dx + dy * dy); if (d < 0.5f) return 1;
    float o[3] = { EN.p.x, EN.p.y, EN.p.z + 1.4f }, v[3] = { dx, dy, (pl->z + 1.2f) - o[2] }, th, l3 = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    v[0] /= l3; v[1] /= l3; v[2] /= l3;
    return !cw_raycast(&world, o, v, l3 - 0.3f, &th);
}
// wheelchair enemy: his chair (a level mesh) rides with him: follows his position and turns when he pivots to aim.  ux0:data/bbpsx/wheelchair.txt "forward left yaw_degrees" nudges it  (wch_follow)
static float g_wc_t[3]; static int g_wc_loaded;
static void wch_follow(void) {
    if (EN.wch <= 0 || EN.wch - 1 >= nInst) return;
    if (!g_wc_loaded) { g_wc_loaded = 1; FILE *f = fopen("ux0:data/bbpsx/wheelchair.txt", "r"); if (f) { if (fscanf(f, "%f %f %f", &g_wc_t[0], &g_wc_t[1], &g_wc_t[2]) < 3) g_wc_t[0] = g_wc_t[1] = g_wc_t[2] = 0.0f; fclose(f); } }
    float *m = insts[EN.wch - 1].m;
    if (!EN.wch_ok) {
        EN.wch_ok = 1; EN.wch_p0[0] = EN.hx; EN.wch_p0[1] = EN.hy; EN.wch_p0[2] = EN.hz; EN.wch_f0 = EN.hyaw;      // measured from where the map put him, not from wherever he is on the first frame
        float gz; EN.wch_zo = 0.0f; if (cw_floor(&world, EN.wch_m0[12], EN.wch_m0[13], EN.wch_m0[14] + 1.0f, &gz)) { EN.wch_zo = EN.wch_m0[14] - gz; if (EN.wch_zo < 0.0f) EN.wch_zo = 0.0f; if (EN.wch_zo > 0.3f) EN.wch_zo = 0.0f; }      // mesh origin height above the floor (0 when it stands on its base); anything bigger is a floating placement: put it on the floor
    }
    if (EN.wch_ok == 1) { EN.wch_ok = 2; char t[200]; snprintf(t, sizeof t, "wheelchair first frame: enemy (%.2f %.2f %.2f) face %.2f hyaw %.2f | chair (%.2f %.2f %.2f) yaw %.2f zo %.2f", EN.p.x, EN.p.y, EN.p.z, EN.face, EN.hyaw, EN.wch_m0[12], EN.wch_m0[13], EN.wch_m0[14], atan2f(EN.wch_m0[1], EN.wch_m0[0]), EN.wch_zo); maplog("%s%s", t, ""); }
    float th = EN.face - EN.wch_f0 + g_wc_t[2] * 0.0174533f, c = cosf(th), sn = sinf(th);
    for (int col = 0; col < 3; col++) { float x = EN.wch_m0[col*4], y = EN.wch_m0[col*4+1]; m[col*4] = c * x - sn * y; m[col*4+1] = sn * x + c * y; m[col*4+2] = EN.wch_m0[col*4+2]; }
    float tx = EN.wch_m0[12] - EN.wch_p0[0], ty = EN.wch_m0[13] - EN.wch_p0[1];
    float ox = g_wc_t[0] * cosf(EN.face) - g_wc_t[1] * sinf(EN.face), oy = g_wc_t[0] * sinf(EN.face) + g_wc_t[1] * cosf(EN.face);
    m[12] = EN.p.x + c * tx - sn * ty + ox; m[13] = EN.p.y + sn * tx + c * ty + oy; m[14] = EN.p.z + EN.wch_zo;
}
// enemies only notice you when you are inside their view cone with a clear line (or bump right into them)  (en_sees)
static int en_sees(const Player *pl, float dist, float dx, float dy) {
    if (dist < 1.8f) return 1;
    float a = atan2f(dy, dx) - EN.face; while (a > 3.14159265f) a -= 6.28318531f; while (a < -3.14159265f) a += 6.28318531f;
    if (fabsf(a) > 1.25f) return 0;                                                      // outside ~70 degrees either side of where he faces
    if (EN.see_t > 0.0f) return EN.see_v;
    float o[3] = { EN.p.x, EN.p.y, EN.p.z + (EN.cz > 0.5f ? EN.cz : 0.8f) }, v[3] = { dx, dy, (pl->z + 1.2f) - o[2] }, th, l3 = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    int vis = 1; if (l3 > 0.5f) { v[0] /= l3; v[1] /= l3; v[2] /= l3; vis = !cw_raycast(&world, o, v, l3 - 0.3f, &th); }
    EN.see_v = vis; EN.see_t = 0.2f; return vis;
}
static void npc_talk(int i);
