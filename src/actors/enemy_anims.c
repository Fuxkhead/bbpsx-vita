// actors/enemy_anims.c: picks each enemy type's animations
static float anim_speed(const Char *c, int a, float dflt) {   // ground speed baked into an animation's travel (m/s)
    if (a < 0) return dflt;
    float d = sqrtf(c->anim[a].tx * c->anim[a].tx + c->anim[a].ty * c->anim[a].ty), len = c->anim[a].nf / c->anim[a].fps;
    float v = len > 0.05f ? d / len : 0.0f;
    return (v > 0.6f && v < 8.0f) ? v : dflt;
}
static void en_play(int a, float bl, int restart) {
    if (a < 0 || (a == EN.a_cur && !restart)) return;
    EN.a_prev = EN.a_cur; EN.t_prev = EN.t_cur; EN.a_cur = a; EN.t_cur = 0.0f; EN.blend = 1.0f; EN.blend_len = bl;
}
static float en_len(int a) { return a >= 0 ? ENEMY.anim[a].nf / ENEMY.anim[a].fps : 0.5f; }

static float msg_hide_end(int a) {      // messenger_sink: the Hide animation sinks a messenger and then pops it back up a little before it ends: it is cut at its lowest frame (the mean height of all the bones)
    if (a < 0) return 0.0f; const HAnim *A = &ENEMY.anim[a]; if (!A->m || A->nf < 3 || ENEMY.nB == 0) return 0.0f;
    size_t per = (size_t)ENEMY.nB + ENEMY.nAt; int best = (int)A->nf - 1; float bz = 1e9f;
    for (uint32_t f = 0; f < A->nf; f++) { float z = 0.0f; for (uint32_t b = 0; b < ENEMY.nB; b++) z += A->m[(f * per + b) * 12 + 11]; z /= (float)ENEMY.nB; if (z < bz - 1e-4f) { bz = z; best = (int)f; } }
    float t = (float)(best + 1) / A->fps; float L = (float)A->nf / A->fps; { char t_[80]; snprintf(t_, sizeof t_, "frame %d of %d, %.2f s", best, (int)A->nf, t); maplog("messenger_sink: lowest at %s%s", t_, ""); }
    return t < L ? t : 0.0f;
}
static int g_sab_board, g_yh0_board;      /* (defined with yh_add_part) */
static int torch_fear_off(void) { static int v_ = -1; if (v_ < 0) v_ = fopen_exists("ux0:data/bbpsx/no_torchfear.txt") ? 1 : 0; return v_; }      /* (no_torchfear.txt: beasts ignore the torch) */
static int g_trch_anim = -1;      /* torch_swing: HunterTrch_Atk1 (hunter_anims.bin), the slow torch swing on L1 */
static void torch_hit_fx(void) {      /* torch_swing: the flame bursts on what it hits; a beast is driven back */
    for (int k = 0; k < 4; k++) ember_spawn(EN.p.x + (frand() - 0.5f) * 0.4f, EN.p.y + (frand() - 0.5f) * 0.4f, EN.p.z + 0.8f + frand() * 0.6f, 0.3f);
    glow_add(EN.p.x, EN.p.y, EN.p.z + 1.0f, 1.4f);
    if (EN_BEAST(EN.type) && EN.type != 4 && EN.state != E_DEAD && EN.hp > 0.0f) { float ex = EN.p.x - g_plx, ey = EN.p.y - g_ply, dd = sqrtf(ex * ex + ey * ey); if (dd > 0.01f) { EN.vx = ex / dd * 4.5f; EN.vy = ey / dd * 4.5f; } EN.state = E_HURT; EN.st = 0.0f; EN.sdur = 0.6f; }
}
static int g_pl_torch;      /* torch_fear: the Hunter holds a lit torch (set each frame): beasts keep their distance and hardly dare to strike; bosses do not care */
static int g_visc_kill = 0, g_hit_break = 0;      /* guard_break: g_hit_break = this frame's swing is a heavy / charged / transform attack */      /* yh_anims: 1 while a visceral attack is landing (the visceral fall plays instead of an ordinary death) */
static void yh_extra_anims(void) {      /* yh_anims: the Yharnamites played one flinch, one stagger and one fall for everything. Every Yhnmt animation that looks like a flinch (up to 6), a stagger or a death fall is picked up too; all the names are written to the maplog once */
    EN.a_vdeath = EN.a_death; int gbk_ = -1;
    for (uint32_t i = 0; i < H.nA; i++) { const char *n = H.anim[i].name; if (!ci_has(n, "yhnmt")) continue;
        if (ci_has(n, "visc")) continue;
        if (ci_has(n, "guardbreak")) { if (gbk_ < 0) gbk_ = (int)i; continue; }
        if (ci_has(n, "impact") && EN.n_imp < 2) { EN.a_imp[EN.n_imp++] = (int)i; continue; }      /* (the blocked-hit flinches are kept apart from the ordinary ones) */
        if ((ci_has(n, "hurt") || ci_has(n, "damage") || ci_has(n, "hitreact") || ci_has(n, "impact")) && !ci_has(n, "death") && !ci_has(n, "burn") && EN.n_hurt < 6) { int dup = 0; for (int k = 0; k < EN.n_hurt; k++) if (EN.a_hurt[k] == (int)i) dup = 1; if (!dup) EN.a_hurt[EN.n_hurt++] = (int)i; }
        else if (EN.a_stag < 0 && (ci_has(n, "stagger") || ci_has(n, "stun") || ci_has(n, "counter") || ci_has(n, "stumble") || ci_has(n, "recoil") || ci_has(n, "knock") || ci_has(n, "daze"))) EN.a_stag = (int)i;
        else if (ci_has(n, "death") && !ci_has(n, "burn") && EN.n_dalt < 6) EN.a_dalt[EN.n_dalt++] = (int)i; }
    if (gbk_ >= 0 && (EN.type == 9 || (EN.type == 8 && g_sab_board) || (EN.type == 0 && g_yh0_board))) EN.a_stag = gbk_;      /* guard_break: the board and shield men have their guard broken when they are staggered (a parry or a shot) */
    { static int lg_ = 0; if (!lg_) { lg_ = 1; char nm[400] = ""; for (uint32_t i = 0; i < H.nA && strlen(nm) < 360; i++) if (ci_has(H.anim[i].name, "yhnmt")) { strcat(nm, H.anim[i].name + (ci_has(H.anim[i].name, "yhnmt_") ? 6 : 0)); strcat(nm, " "); } { char t_[460]; snprintf(t_, sizeof t_, "yharnamite anims: %s", nm); maplog("%s%s", t_, ""); }
        char t2_[160]; snprintf(t2_, sizeof t2_, "yharnamite picks: %d flinches, stagger %d, %d death falls, visceral fall %d", EN.n_hurt, EN.a_stag, EN.n_dalt, EN.a_vdeath); maplog("%s%s", t2_, ""); } }
}
static void enemy_init_anims(int type) {                  // call with CUR == &ENEMY
    EN.type = type;
    EN.n_atk = 0; EN.n_hurt = 0; EN.a_stag = -1; EN.a_vdeath = -1; EN.n_dalt = 0; EN.n_imp = 0;
    EN.hp_max = ENEMY_HP; EN.aggro = ENEMY_AGGRO; EN.reach = ENEMY_REACH; EN.dmg = ENEMY_DMG; EN.cz = 1.2f; EN.bod = BODY_RADIUS; EN.hrad = 0.45f; EN.zlo = 0.25f; EN.zhi = 1.45f;
    EN.stop = 1.5f; EN.atk_rate = 1.0f; EN.loco_rate = 1.0f; EN.yaw_off = 0.0f; EN.cfg_always_run = 0;
    if (EN_NPC(type)) {      // eileen_npc / arena_scene: arms crossed (Eileen) or idling (Henryk), never aggressive
        EN.a_idle = hunter_anim_pick("IdleArmsCrossed", NULL); if (EN.a_idle < 0) EN.a_idle = hunter_anim_has("Idle"); if (EN.a_idle < 0) EN.a_idle = 0;
        EN.a_walk = EN.a_run = EN.a_idle; EN.aggro = 0.0f; EN.leave = 0; EN.lv_vis = 1.0f;
        if (type == 20) { int wk_ = hunter_anim_pick("Walk", NULL); if (wk_ >= 0) EN.a_walk = wk_; }      // henryk_leave EN.hp_max = 99999.0f; EN.cz = 0.9f; EN.zlo = 0.0f; EN.zhi = 1.8f; EN.bod = 0.4f;
        if (type == 23) { EN.a_stepL = hunter_anim_pick("Appear", NULL); EN.a_stepR = hunter_anim_pick("Hide", NULL); EN.a_atk[0] = hunter_anim_pick("HoldCleaver", NULL); EN.a_atk[1] = hunter_anim_pick("HoldPistol", NULL); EN.a_atk[2] = hunter_anim_pick("CloseMessage", NULL); ENEMY.show_pistol = 1; EN.hide_end = msg_hide_end(EN.a_stepR); }      // messenger_pop: appear / hide
        if (type == 23) { int ml_ = hunter_anim_pick("HoldMessage", NULL); if (ml_ < 0) ml_ = hunter_anim_pick("HideIdle", NULL); if (ml_ < 0) ml_ = hunter_anim_pick("Dance", NULL); if (ml_ >= 0) EN.a_idle = EN.a_walk = EN.a_run = ml_; { static const char *ID_[5] = { "Prey1", "Reach1", "Reach2", "Cry", "Dance" }; for (int q_ = 0; q_ < 5; q_++) { int w_ = hunter_anim_pick(ID_[q_], NULL); if (w_ >= 0) { EN.a_run = EN.a_idle = w_; break; } } } }      // messenger_npc: a_walk = holding the open message up, a_run = the closed-note idle
        if (type == 22) { int gl_ = hunter_anim_pick("Idle", NULL); if (gl_ >= 0) EN.a_idle = EN.a_walk = EN.a_run = gl_; }      // gehrman_npc
        if (type == 24) { int ll_ = hunter_anim_pick("Idle", NULL); if (ll_ >= 0) EN.a_idle = EN.a_walk = EN.a_run = ll_; EN.a_atk[0] = hunter_anim_pick("SwitchPull", NULL); }      // lever_mesh: Switch_Idle / Switch_SwitchPull
        if (type == 21) { int dl_ = hunter_anim_pick("Idle", NULL); if (dl_ >= 0) EN.a_idle = EN.a_walk = EN.a_run = dl_; EN.a_fight = hunter_anim_find("Doll_LevelUpIdle"); if (EN.a_fight < 0) EN.a_fight = hunter_anim_find("Doll_KneelIdle"); }      // doll_npc: Doll_Idle
        if (type == 19 || type == 20) {      // eileen_boss / hk_fight: the Hunter's own moves for when she (or Henryk) fights (eileen.bin carries them)
            EN.a_fight = hunter_anim_pick("Idle", NULL);
            int rn = hunter_anim_pick("Run", NULL), wk = hunter_anim_pick("Walk", NULL); if (wk < 0) wk = rn; if (rn < 0) rn = wk;
            if (rn >= 0) { EN.a_run = rn; EN.a_walk = wk; EN.walk_v = anim_speed(&ENEMY, wk, 1.8f); EN.run_v = anim_speed(&ENEMY, rn, 4.2f); }
            for (uint32_t i = 0; i < H.nA && EN.n_atk < 4; i++) { const char *nm = H.anim[i].name; if (ci_has(nm, "BoM") && (ci_has(nm, "R-L") || ci_has(nm, "L-R")) && !ci_has(nm, "Trans") && !ci_has(nm, "Charge")) EN.a_atk[EN.n_atk++] = (int)i; }      // eil_bom: her blades swing right then left
            for (uint32_t i = 0; i < H.nA && EN.n_atk < 4; i++) { const char *nm = H.anim[i].name; if (EN.n_atk == 0 && ci_has(nm, "Attack") && ci_has(nm, "Cleav") && !ci_has(nm, "Charge") && !ci_has(nm, "Trans")) EN.a_atk[EN.n_atk++] = (int)i; }
            for (uint32_t i = 0; i < H.nA && EN.n_atk < 2; i++) { const char *nm = H.anim[i].name; if ((ci_has(nm, "Attack") || ci_has(nm, "Atk")) && !ci_has(nm, "Charge") && !ci_has(nm, "Trans") && !ci_has(nm, "Eileen")) EN.a_atk[EN.n_atk++] = (int)i; }
            { int h = hunter_anim_pick("Small", "HurtSmall"); if (h >= 0) EN.a_hurt[EN.n_hurt++] = h; }
            EN.a_death = hunter_anim_find("HunterDeath_Fall1"); if (EN.a_death < 0) EN.a_death = hunter_anim_pick("Fall1", "Death");
            EN.a_stepL = hunter_anim_pick("QuickstepLeft", NULL); EN.a_stepR = hunter_anim_pick("QuickstepRight", NULL); EN.a_stepB = hunter_anim_pick("QuickstepBack", NULL);
            EN.a_roll = hunter_anim_find("HunterDodge_RollFront"); if (EN.a_roll < 0) EN.a_roll = hunter_anim_pick("RollFront", NULL);
            { char t[200]; snprintf(t, sizeof t, "eileen duel: step left %d right %d back %d roll %d", EN.a_stepL, EN.a_stepR, EN.a_stepB, EN.a_roll); maplog("%s%s", t, ""); }
            { char t[200]; snprintf(t, sizeof t, "eileen fight: idle %d run %d walk %d, %d attacks, hurt %d, death %d", EN.a_fight, EN.a_run, EN.a_walk, EN.n_atk, EN.n_hurt ? EN.a_hurt[0] : -1, EN.a_death); maplog("%s%s", t, ""); }
        }
    } else if (type == 25) {      // wl_boss: the frenzy-beam WL (wl.bin): walks at you, grabs, and its gaze fills the frenzy meter (see wl_beam)
        EN.a_idle = hunter_anim_pick("Idle", NULL); EN.a_walk = hunter_anim_pick("Walk", NULL); if (EN.a_walk < 0) EN.a_walk = EN.a_idle; EN.a_run = EN.a_walk;
        { int g_ = hunter_anim_pick("GrabStart", NULL); if (g_ >= 0) EN.a_atk[EN.n_atk++] = g_; g_ = hunter_anim_pick("GrabMiss", NULL); if (g_ >= 0 && EN.n_atk == 0) EN.a_atk[EN.n_atk++] = g_; }
        EN.a_death = hunter_anim_pick("Death", NULL);
        EN.walk_v = anim_speed(&ENEMY, EN.a_walk, 1.3f); EN.run_v = EN.walk_v;
        EN.hp_max = 300.0f; EN.aggro = 20.0f; EN.reach = 3.0f; EN.dmg = 38.0f; EN.cz = 1.6f; EN.bod = 0.9f; EN.hrad = 0.8f; EN.zlo = 0.0f; EN.zhi = 3.0f; EN.stop = 2.0f; EN.atk_rate = 1.0f; EN.cfg_always_run = 1;
        { float zm = 0.0f; for (uint32_t v = 0; v < ENEMY.nV; v++) if (ENEMY.rest[v * 5 + 2] > zm) zm = ENEMY.rest[v * 5 + 2]; zm *= (ENEMY.scale > 0.0f ? ENEMY.scale : 1.0f); if (zm > 0.5f && zm < 6.0f) { EN.cz = zm * 0.5f; EN.zhi = zm; } }
        { char t[160]; snprintf(t, sizeof t, "wl: idle %d walk %d, %d attacks, death %d", EN.a_idle, EN.a_walk, EN.n_atk, EN.a_death); maplog("%s%s", t, ""); }
    } else if (type == 0) {
        EN.a_idle = hunter_anim_pick("Idle", NULL);
        EN.a_walk = hunter_anim_pick("Walk", NULL);
        EN.a_run  = hunter_anim_pick("Run", NULL);
        int c[3] = { hunter_anim_pick("Stab", NULL), hunter_anim_pick("2HitCombo", NULL), hunter_anim_pick("Atk01", NULL) };
        for (int i = 0; i < 3; i++) if (c[i] >= 0) EN.a_atk[EN.n_atk++] = c[i];
        int h[2] = { hunter_anim_pick("HitReactF1", NULL), hunter_anim_pick("HitReactF2", NULL) };
        for (int i = 0; i < 2; i++) if (h[i] >= 0) EN.a_hurt[EN.n_hurt++] = h[i];
        EN.a_death = hunter_anim_pick("VisceraledDeath", NULL); if (EN.a_death < 0) EN.a_death = hunter_anim_pick("Visceraled", NULL);     // the real death fall first ("Visceraled" alone is the stagger that ends back on his feet)
        EN.walk_v = anim_speed(&ENEMY, EN.a_walk, 1.4f);
        EN.run_v  = anim_speed(&ENEMY, EN.a_run, 3.4f);
    } else if (type == 1) {                                  // rat: scurries at you and bites / lunges
        EN.a_idle = hunter_anim_pick("Idle", NULL); EN.a_walk = EN.a_run = hunter_anim_pick("Run", NULL);
        int c[4] = { hunter_anim_pick("Bite", NULL), hunter_anim_pick("Thrust", NULL), hunter_anim_pick("SwipeL", NULL), hunter_anim_pick("JumpAttack", NULL) };
        for (int i = 0; i < 4; i++) if (c[i] >= 0) EN.a_atk[EN.n_atk++] = c[i];
        int h[2] = { hunter_anim_pick("HitReactF1", NULL), hunter_anim_pick("HitReactF2", NULL) };
        for (int i = 0; i < 2; i++) if (h[i] >= 0) EN.a_hurt[EN.n_hurt++] = h[i];
        EN.a_death = hunter_anim_pick("Death", NULL);
        EN.walk_v = EN.run_v = RAT_SPEED; EN.hp_max = 55.0f;     /* 3 cleaver hits */ EN.aggro = 10.0f; EN.reach = 1.5f; EN.dmg = 12.0f; EN.cz = 0.4f; EN.bod = 0.6f; EN.hrad = 0.45f; EN.zlo = 0.0f; EN.zhi = 0.75f; ENEMY.scale = RAT_SCALE;
        EN.stop = 0.8f; EN.atk_rate = 1.5f; EN.yaw_off = RAT_YAW; EN.cfg_always_run = 1;
    } else if (type >= 5 && type <= 7) {                     // werewolf / rabid dog / troll: creatures that run (or walk) at you and strike once per attack
        static const char *at[3][4] = { { "AtkBite1", "AtkSwipe1", "AtkSwipe2", "AtkSwipeBig1" }, { "Bite1", "2HitCombo", "JumpAttack", NULL }, { "Swing1", "Slam1", "3HitCombo", "JabFlurry" } };
        static const char *ht[3][2] = { { "HitReact1", "HitReact2" }, { "HitReactF", "HitReactB" }, { "Front1", "Front2" } };
        int k = type - 5;
        if (type == 7) ENEMY.show_pistol = 0;      // no_troll_prop: no statue in his hand (it was never placed right). troll_statue: the statue baked into troll.bin is always in his left hand
        EN.a_idle = hunter_anim_pick(k == 1 ? "Idle1" : "Idle", NULL);
        EN.a_run = hunter_anim_pick("Run", NULL); EN.a_walk = hunter_anim_pick("Walk", NULL); if (EN.a_walk < 0) EN.a_walk = EN.a_run; if (EN.a_run < 0) EN.a_run = EN.a_walk;
        for (int i = 0; i < 4; i++) if (at[k][i]) { int a = hunter_anim_pick(at[k][i], NULL); if (a >= 0) EN.a_atk[EN.n_atk++] = a; }
        for (int i = 0; i < 2; i++) { int a = hunter_anim_pick(ht[k][i], NULL); if (a >= 0) EN.a_hurt[EN.n_hurt++] = a; }
        EN.a_death = k == 0 ? hunter_anim_pick("HitReactBlowbackDeath", "Dead") : hunter_anim_pick("Death", NULL);
        if (k == 0) { g_were_counter = hunter_anim_pick("Countered", NULL); g_were_vdeath = hunter_anim_pick("VisceraledDeath", NULL); g_were_vsurv = hunter_anim_pick("VisceraledSurvive", NULL); }
        EN.walk_v = anim_speed(&ENEMY, EN.a_walk, k == 2 ? 1.8f : 2.0f); EN.run_v = anim_speed(&ENEMY, EN.a_run, k == 1 ? 6.0f : (k == 0 ? 5.5f : 2.4f));
        if (k == 0)      { EN.hp_max = 190.0f; EN.aggro = 16.0f; EN.reach = 2.6f; EN.dmg = 32.0f; EN.cz = 1.5f; EN.bod = 1.0f; EN.hrad = 0.8f; EN.zlo = 0.0f; EN.zhi = 2.8f; EN.stop = 2.3f; EN.atk_rate = 1.2f; EN.cfg_always_run = 1; }
        else if (k == 1) { EN.hp_max = 70.0f;  EN.aggro = 14.0f; EN.reach = 1.8f; EN.dmg = 14.0f; EN.cz = 0.7f; EN.bod = 0.7f; EN.hrad = 0.5f; EN.zlo = 0.0f; EN.zhi = 1.3f; EN.stop = 1.0f; EN.atk_rate = 1.4f; EN.cfg_always_run = 1; }
        else             { EN.hp_max = 320.0f; EN.aggro = 16.0f; EN.reach = 2.6f; EN.dmg = 42.0f; EN.cz = 1.8f; EN.bod = 1.4f; EN.hrad = 1.1f; EN.zlo = 0.0f; EN.zhi = 3.2f; EN.stop = 2.2f; EN.atk_rate = 1.0f; EN.cfg_always_run = 1; }
        {   // lock-on / hit height from the model itself (its tallest vertex in the rest pose)
            float zm = 0.0f; for (uint32_t v = 0; v < ENEMY.nV; v++) if (ENEMY.rest[v * 5 + 2] > zm) zm = ENEMY.rest[v * 5 + 2];
            zm *= (ENEMY.scale > 0.0f ? ENEMY.scale : 1.0f);
            if (zm > 0.5f && zm < 6.0f) { EN.cz = zm * (type == 5 ? 0.36f : 0.5f); EN.zhi = zm; }
            char t2[80]; snprintf(t2, sizeof t2, "creature %d height %.2f m", type, zm); maplog("%s%s", t2, "");
        }
        { char t[160]; snprintf(t, sizeof t, "creature %d: idle %d run %d walk %d, %d attacks, %d hurt, death %d", type, EN.a_idle, EN.a_run, EN.a_walk, EN.n_atk, EN.n_hurt, EN.a_death); maplog("%s%s", t, ""); }
    } else if (type >= 12 && type <= 17) {                   // chimera dogs (12 dog-rat, 13 dog-crow, 14 crow-dog), giant pig 15, were-pig 16, wheelchair 17  (chimera_init)
        static const char *at[6][4] = { { "2HitCombo", "JumpAttack", "Bite1", NULL }, { "2HitCombo", "Bite1", "JumpAttack", "AttackFlurry" }, { "2HitCombo", "Bite1", "JumpAttack", "AttackFlurry" }, { "HeadSwing", "HeadSlam", "LongSlam", NULL }, { "AtkBite1", "AtkSwipe1", "AtkSwipe2", "AtkSwipeBig1" }, { "ShootPistol", NULL, NULL, NULL } };
        static const char *ht[6][2] = { { "HitReactF", "HitReactB" }, { "HitReactF", "HitReactB" }, { "HitReactF", "HitReactB" }, { "Countered", NULL }, { "HitReact1", "HitReact2" }, { "Damage1", "Damage2" } };
        int k = type - 12;
        EN.a_idle = hunter_anim_pick(k <= 2 ? "Idle1" : "Idle", NULL); if (EN.a_idle < 0) EN.a_idle = hunter_anim_pick("Idle", NULL);
        if (k == 3)      { EN.a_walk = hunter_anim_pick("Walk", NULL); EN.a_run = hunter_anim_pick("Charge", NULL); }
        else if (k == 5) { EN.a_walk = EN.a_run = hunter_anim_pick("MoveF", NULL); }
        else             { EN.a_run = hunter_anim_pick("Run", NULL); EN.a_walk = hunter_anim_pick("Walk", NULL); }
        if (EN.a_walk < 0) EN.a_walk = EN.a_run; if (EN.a_run < 0) EN.a_run = EN.a_walk; if (EN.a_walk < 0) EN.a_walk = EN.a_run = EN.a_idle;
        for (int i = 0; i < 4; i++) if (at[k][i]) { int a = hunter_anim_pick(at[k][i], NULL); if (a >= 0) EN.a_atk[EN.n_atk++] = a; }
        for (int i = 0; i < 2; i++) if (ht[k][i]) { int a = hunter_anim_pick(ht[k][i], NULL); if (a >= 0) EN.a_hurt[EN.n_hurt++] = a; }
        EN.a_death = k == 4 ? hunter_anim_pick("Dead", NULL) : hunter_anim_pick("Death", NULL); if (EN.a_death < 0) EN.a_death = hunter_anim_has("dead"); if (EN.a_death < 0) EN.a_death = hunter_anim_has("death");
        EN.walk_v = anim_speed(&ENEMY, EN.a_walk, k == 3 ? 1.6f : 2.0f); EN.run_v = anim_speed(&ENEMY, EN.a_run, k <= 2 ? 6.0f : (k == 3 ? 6.5f : (k == 4 ? 5.5f : 1.8f)));
        if (k <= 2)      { EN.hp_max = (k == 1 && g_spd_have && rl_map()) ? 55.0f : 95.0f;  /* a child of Rom: fewer hits to the side or back */ EN.aggro = 14.0f; EN.reach = 1.9f; EN.dmg = 18.0f; EN.cz = 0.7f; EN.bod = 0.7f; EN.hrad = 0.5f; EN.zlo = 0.0f; EN.zhi = 1.3f; EN.stop = 1.0f; EN.atk_rate = 1.4f; EN.cfg_always_run = 1; }
        else if (k == 3) { EN.hp_max = 420.0f; EN.aggro = 16.0f; EN.reach = 3.0f; EN.dmg = 44.0f; EN.cz = 1.4f; EN.bod = 1.3f; EN.hrad = 1.1f; EN.zlo = 0.0f; EN.zhi = 2.6f; EN.stop = 2.4f; EN.atk_rate = 1.0f; EN.cfg_always_run = 1; }
        else if (k == 4) { EN.hp_max = 260.0f; EN.aggro = 16.0f; EN.reach = 2.6f; EN.dmg = 36.0f; EN.cz = 1.4f; EN.bod = 1.0f; EN.hrad = 0.8f; EN.zlo = 0.0f; EN.zhi = 2.6f; EN.stop = 1.8f; EN.atk_rate = 1.2f; EN.cfg_always_run = 1; }
        else             { EN.hp_max = 70.0f;  EN.aggro = 20.0f; EN.reach = 16.0f; EN.dmg = 20.0f; EN.cz = 0.8f; EN.bod = 0.7f; EN.hrad = 0.5f; EN.zlo = 0.0f; EN.zhi = 1.5f; EN.stop = 7.0f; EN.atk_rate = 0.8f; EN.cfg_always_run = 0; }
        if (k == 5) ENEMY.show_pistol = 1;      // wheelchair_gun: the pistol model (if wheelchair.bin has one) is drawn in his hand
        if (k != 5) {   // lock-on / hit height from the model itself
            float zm = 0.0f; for (uint32_t v = 0; v < ENEMY.nV; v++) if (ENEMY.rest[v * 5 + 2] > zm) zm = ENEMY.rest[v * 5 + 2];
            zm *= (ENEMY.scale > 0.0f ? ENEMY.scale : 1.0f);
            if (zm > 0.4f && zm < 6.0f) { EN.cz = zm * 0.5f; EN.zhi = zm; }
            { char t2[80]; snprintf(t2, sizeof t2, "creature %d height %.2f m", type, zm); maplog("%s%s", t2, ""); }
        }
        { char t[200]; snprintf(t, sizeof t, "creature %d: idle %d run %d walk %d, %d attacks, %d hurt, death %d", type, EN.a_idle, EN.a_run, EN.a_walk, EN.n_atk, EN.n_hurt, EN.a_death); maplog("%s%s", t, ""); }
    } else if (type >= 8 && type <= 11) {                    // the other Yharnamites: board / shield, torch + axe, rifle
        EN.a_idle = hunter_anim_pick("Idle", NULL);
        EN.a_walk = hunter_anim_pick(type == 11 ? "Idle" : (type == 10 ? "Walk" : "WalkF"), NULL); EN.a_run = type == 10 ? hunter_anim_pick("Run", NULL) : EN.a_walk; if (EN.a_run < 0) EN.a_run = EN.a_walk;
        static const char *at[4][3] = { { "AttackBoard", "AttackTorch", NULL }, { "AttackBoard", "AttackTorch", NULL }, { "2HitComboTrch", "AxeSlam", NULL }, { "Shoot", NULL, NULL } };
        for (int i = 0; i < 3; i++) if (at[type - 8][i]) { int a = hunter_anim_pick(at[type - 8][i], NULL); if (a >= 0) EN.a_atk[EN.n_atk++] = a; }
        const char *h1 = type <= 9 ? "DamageF" : "HitReactF1", *h2 = type <= 9 ? "DamageB" : "Countered";
        { int a = hunter_anim_pick(h1, NULL); if (a >= 0) EN.a_hurt[EN.n_hurt++] = a; a = hunter_anim_pick(h2, NULL); if (a >= 0) EN.a_hurt[EN.n_hurt++] = a; if (!EN.n_hurt) { a = hunter_anim_pick("Countered", NULL); if (a >= 0) EN.a_hurt[EN.n_hurt++] = a; } }
        EN.a_death = hunter_anim_pick("VisceraledDeath", NULL);                      // the real fall first: "Visceraled" alone is the stagger that ends back on his feet (he would get up and stand there dead)
        if (EN.a_death < 0) EN.a_death = hunter_anim_pick("Death", NULL);
        if (EN.a_death < 0) EN.a_death = hunter_anim_has("death");
        if (EN.a_death < 0) EN.a_death = hunter_anim_has("dead");
        if (EN.a_death < 0) EN.a_death = hunter_anim_has("fall");
        if (EN.a_death < 0) EN.a_death = hunter_anim_pick("Visceraled", NULL);
        {   // for the log: every animation that could be a death / fall / stagger, so a wrong pick can be fixed by name
            char nm[200] = ""; for (uint32_t i = 0; i < H.nA && strlen(nm) < 150; i++) if (ci_has(H.anim[i].name, "death") || ci_has(H.anim[i].name, "dead") || ci_has(H.anim[i].name, "fall") || ci_has(H.anim[i].name, "visc") || ci_has(H.anim[i].name, "down")) { strcat(nm, H.anim[i].name); strcat(nm, " "); }
            { char t_[260]; snprintf(t_, sizeof t_, "yharnamite %d death candidates: %s", type, nm); maplog("%s%s", t_, ""); }
        }
        EN.walk_v = anim_speed(&ENEMY, EN.a_walk, 1.4f); EN.run_v = anim_speed(&ENEMY, EN.a_run, type == 10 ? 3.4f : 1.8f);
        EN.zhi = 1.9f; EN.cz = 1.2f;
        if (type == 8)       { EN.hp_max = 80.0f;  EN.aggro = 14.0f; EN.reach = 1.9f; EN.dmg = 16.0f; EN.stop = 1.5f; }
        else if (type == 9)  { EN.hp_max = 110.0f; EN.aggro = 14.0f; EN.reach = 1.9f; EN.dmg = 16.0f; EN.stop = 1.5f; ENEMY.show_pistol = 1; }
        else if (type == 10) { EN.hp_max = 120.0f; EN.aggro = 15.0f; EN.reach = 2.2f; EN.dmg = 26.0f; EN.stop = 1.7f; EN.cfg_always_run = 0; ENEMY.show_pistol = 1; }
        else                 { EN.hp_max = 45.0f;  EN.aggro = 20.0f; EN.reach = 18.0f; EN.dmg = 24.0f; EN.stop = 99.0f; EN.atk_rate = 0.8f; }      // rifleman: stands and shoots
        { char t[160]; snprintf(t, sizeof t, "yharnamite %d: idle %d walk %d, %d attacks, %d hurt, death %d", type, EN.a_idle, EN.a_walk, EN.n_atk, EN.n_hurt, EN.a_death); maplog("%s%s", t, ""); }
    } else {                                                 // carrion crow: crawls and pecks
        EN.a_idle = hunter_anim_pick("idle", NULL); EN.a_walk = EN.a_run = hunter_anim_pick("crawl", NULL);
        int c[3] = { hunter_anim_pick("AttackPeck1", NULL), hunter_anim_pick("AttackPeck2", NULL), hunter_anim_pick("AttackFlurry2", NULL) };
        for (int i = 0; i < 3; i++) if (c[i] >= 0) EN.a_atk[EN.n_atk++] = c[i];
        int h[2] = { hunter_anim_pick("HitReact1", NULL), hunter_anim_pick("HitReact2", NULL) };
        for (int i = 0; i < 2; i++) if (h[i] >= 0) EN.a_hurt[EN.n_hurt++] = h[i];
        EN.a_death = hunter_anim_pick("Death", NULL);
        EN.walk_v = EN.run_v = CROW_SPEED; EN.hp_max = 42.75f; EN.aggro = 11.0f; EN.reach = 1.7f; EN.dmg = 14.0f; EN.cz = 0.7f; EN.bod = 0.6f; EN.hrad = 0.45f; EN.zlo = 0.1f; EN.zhi = 1.1f;
        EN.stop = 1.0f; EN.atk_rate = 1.3f; EN.yaw_off = CROW_YAW; EN.cfg_always_run = 1;
        if (EN.a_run >= 0) {                                 // play the crawl faster so the feet keep up with the ground speed
            const HAnim *an = &ENEMY.anim[EN.a_run]; float real = sqrtf(an->tx * an->tx + an->ty * an->ty) / (an->nf / an->fps);
            if (real > 0.05f) { EN.loco_rate = CROW_SPEED / real; if (EN.loco_rate > 3.0f) EN.loco_rate = 3.0f; if (EN.loco_rate < 1.0f) EN.loco_rate = 1.0f; }
        }
    }
    if (EN.type == 0 || (EN.type >= 8 && EN.type <= 11)) yh_extra_anims();
}

