// actors/npc_duel.c: Eileen and Henryk; the cutscene werewolf
static int g_hk_scene;      // hk_fight: the talk after the fight has not been played yet
static int g_hk_reward;      // hk_fight: seconds until Eileen hands over the badge after Henryk falls
static int hk_find(int type) { for (int i = 0; i < n_en; i++) if (ENS[i].type == type && ENS[i].state != E_DEAD) return i; return -1; }
static void henryk_hostile(void) {      // hk_fight: ECUR is Henryk; he fights Eileen, and you if you come close
    maplog("henryk: fight begins%s%s", "", "");
    EN.hostile = 1; EN.ally = 0; if (EN.a_fight >= 0) EN.a_idle = EN.a_fight;
    EN.hp_max = 500.0f; EN.hp = EN.hp_max; EN.aggro = 60.0f; EN.reach = 2.4f; EN.dmg = 36.0f; EN.stop = 1.8f; EN.atk_rate = 0.95f; EN.loco_rate = 1.0f; EN.cfg_always_run = 1; EN.bod = 0.5f; EN.hrad = 0.5f; EN.cz = 0.9f; EN.zlo = 0.0f; EN.zhi = 1.9f;
    if (g_hk_hp > 0.0f) { EN.hp = EN.hp_max * g_hk_hp; if (g_hk_pos[0][3] > -100.0f && (g_hk_pos[0][0] != 0.0f || g_hk_pos[0][1] != 0.0f)) { EN.p.x = g_hk_pos[0][0]; EN.p.y = g_hk_pos[0][1]; EN.p.z = g_hk_pos[0][2]; EN.face = g_hk_pos[0][3]; } }
    EN.state = E_CHASE; EN.cool = 1.0f; EN.st = 0.0f; EN.stagger = 0; EN.dl_t = 0.5f; EN.dl_cd = 0.0f; EN.dl_mode = 0; EN.dl_dodge = 0; EN.vx = EN.vy = 0.0f; EN.leave = 0; EN.lv_vis = 1.0f; EN.tgt = 1; EN.tgt_t = 3.0f; ENEMY.show_pistol = 1;
    music_boss(1);
}
static void eileen_ally_init(void) {      // hk_fight: ECUR is Eileen; she fights Henryk beside you
    maplog("eileen: fights beside you%s%s", "", "");
    EN.hostile = 1; EN.ally = 1; if (EN.a_fight >= 0) EN.a_idle = EN.a_fight;
    EN.hp_max = 400.0f; EN.hp = EN.hp_max; EN.aggro = 60.0f; EN.reach = 2.3f; EN.dmg = 34.0f; EN.stop = 1.7f; EN.atk_rate = 1.2f; EN.loco_rate = 1.0f; EN.cfg_always_run = 1; EN.bod = 0.5f; EN.hrad = 0.5f; EN.cz = 0.9f; EN.zlo = 0.0f; EN.zhi = 1.9f;
    if (g_hk_eh > 0.0f) { EN.hp = EN.hp_max * g_hk_eh; if (g_hk_pos[1][0] != 0.0f || g_hk_pos[1][1] != 0.0f) { EN.p.x = g_hk_pos[1][0]; EN.p.y = g_hk_pos[1][1]; EN.p.z = g_hk_pos[1][2]; EN.face = g_hk_pos[1][3]; } }
    EN.state = E_CHASE; EN.cool = 1.4f; EN.st = 0.0f; EN.stagger = 0; EN.dl_t = 0.5f; EN.dl_cd = 0.0f; EN.dl_mode = 0; EN.dl_dodge = 0; EN.vx = EN.vy = 0.0f; EN.down_t = 0.0f; ENEMY.show_pistol = 1;
}
static void eileen_ally_end(void) {      // hk_fight: Henryk is dead - she puts her blades away and stands where she is
    EN.hostile = 0; EN.ally = 0; EN.aggro = 0.0f; EN.cfg_always_run = 0; EN.state = E_IDLE; EN.dl_dodge = 0; EN.dl_mode = 0; EN.vx = EN.vy = 0.0f; EN.down_t = 0.0f; EN.hp = EN.hp_max; ENEMY.show_pistol = 0;
    EN.hx = EN.p.x; EN.hy = EN.p.y; { int ia_ = hunter_anim_pick("IdleArmsCrossed", NULL); if (ia_ >= 0) EN.a_idle = ia_; }
}
static void eileen_ally_hurt(int ei, float dmg) {      // hk_fight: Henryk's blow lands on Eileen; at 0 she goes down for a few seconds and gets up again
    Enemy *sv = ECUR; ECUR = &ENS[ei];
    if (EN.state != E_DEAD && EN.down_t <= 0.0f && !(EN.dl_dodge && EN.state == E_ATTACK && EN.st < EN.sdur * 0.65f)) {
        snd_play_at(S_HIT, EN.p.x, EN.p.y, 1.0f); blood_hit(EN.p.x, EN.p.y, EN.p.z + 1.0f, ENS[hk_find(20) >= 0 ? hk_find(20) : ei].p.x, ENS[hk_find(20) >= 0 ? hk_find(20) : ei].p.y, dmg, 1.0f);
        EN.hp -= dmg;
        if (EN.hp <= 0.0f) { EN.hp = 0.0f; EN.state = E_DEAD; EN.st = 0.0f; EN.sdur = en_len(EN.a_death); EN.dl_dodge = 0; EN.dl_mode = 0; EN.vx = EN.vy = 0.0f; EN.ally = 0; en_play(EN.a_death, 0.08f, 1); snd_play(S_E_DEATH, 1.0f); g_eil_fell = 1; g_eil_dpos[0] = EN.p.x; g_eil_dpos[1] = EN.p.y; g_eil_dpos[2] = EN.p.z; maplog("eileen: killed by Henryk%s%s", "", ""); }
        else if (EN.state != E_ATTACK && EN.stag_cd <= 0.0f && frand() < 0.35f && EN.n_hurt) { EN.stag_cd = 1.6f; EN.state = E_HURT; EN.st = 0.0f; EN.dl_dodge = 0; EN.dl_mode = 0; EN.vx = EN.vy = 0.0f; int a_ = EN.a_hurt[0]; EN.sdur = a_ >= 0 ? en_len(a_) : 0.3f; if (EN.sdur > 0.8f) EN.sdur = 0.8f; if (EN.sdur < 0.3f) EN.sdur = 0.3f; en_play(a_, 0.05f, 1); }
    }
    ECUR = sv;
}
static void badge_drop(float x, float y, float z) {      // hk_fight: the Crow Hunter Badge lies where Eileen fell, as a pickup (a white soul)
    if (nPicks >= MAX_PICKS || badge_have()) return; float gz = z;      // (nothing is left behind if you already carry it) cw_floor(&world, x, y, z + 1.0f, &gz);
    Pickup pk; memset(&pk, 0, sizeof pk); pk.x = x; pk.y = y; pk.z = gz; pk.ni = 1; pk.norefresh = 1; pk.count = 1; pk.it[0].count = 1; pk.it[0].cat = 3; snprintf(pk.it[0].key, sizeof pk.it[0].key, "CrowHunterBadge"); snprintf(pk.it[0].label, sizeof pk.it[0].label, "CROW HUNTER BADGE");
    picks[nPicks++] = pk;
}
static void henryk_dies(void) {      // hk_fight: ECUR is Henryk
    g_hk_hp = g_hk_eh = 0.0f; memset(g_hk_pos, 0, sizeof g_hk_pos);
    if (g_eil_fell) { g_eil_state = 2; g_arena_done = 1; music_boss(0); g_hk_reward = 0; badge_drop(g_eil_dpos[0], g_eil_dpos[1], g_eil_dpos[2]); maplog("henryk: dead - Eileen's badge is on the ground%s%s", "", ""); return; }
    g_eil_state = g_eil_angry ? 1 : 3; g_arena_done = 1; music_boss(0); g_hk_reward = g_eil_angry ? 0 : 4; g_hk_scene = !g_eil_angry; maplog(g_eil_angry ? "henryk: dead - Eileen turns on you%s%s" : "henryk: dead%s%s", "", "");
    { int ei = hk_find(19); if (ei >= 0) { Enemy *sv = ECUR; ECUR = &ENS[ei]; if (g_eil_angry) { g_eil_keep = ENS[ei].hp / ENS[ei].hp_max; if (g_eil_keep < 0.12f) g_eil_keep = 0.12f; } eileen_ally_end(); if (g_eil_angry) EN.hp = EN.hp_max * g_eil_keep; ECUR = sv; } }
}
static void eileen_hostile(void) {      // eileen_boss: ECUR is Eileen; she draws her blade and comes for you
    maplog("eileen: turning hostile (begin)%s%s", "", "");
    EN.hostile = 1; if (EN.a_fight >= 0) EN.a_idle = EN.a_fight;
    EN.hp_max = 420.0f; EN.hp = EN.hp_max; if (g_eil_keep > 0.0f) { EN.hp = EN.hp_max * g_eil_keep; g_eil_keep = 0.0f; } EN.aggro = 60.0f; EN.reach = 2.3f; EN.dmg = 34.0f; EN.stop = 1.7f; EN.atk_rate = 1.2f; EN.loco_rate = 1.0f; EN.cfg_always_run = 1; EN.bod = 0.5f;      // eil_speed: her strikes come a fifth faster EN.hrad = 0.5f;
    EN.state = E_CHASE; EN.cool = 1.2f; EN.st = 0.0f; EN.stagger = 0; EN.dl_t = 1.0f; EN.dl_cd = 0.0f; EN.dl_mode = 0; EN.dl_dodge = 0; EN.vx = EN.vy = 0.0f; ENEMY.show_pistol = 1;
    g_eil_taunt = 6.0f; snd_play(S_E_AGGRO, 1.0f); { int bs_ = 0; for (uint32_t i_ = 0; i_ < ENEMY.nS; i_++) if (ENEMY.sec[i_].flag == 20) bs_++; char t_[96]; snprintf(t_, sizeof t_, "eileen: hostile (blade sections %d, atk anims %d)", bs_, EN.n_atk); maplog("%s%s", t_, ""); } music_boss(1); maplog("eileen: boss music started%s%s", "", ""); g_trace = 3;      // the next 3 frames log every draw stage, so a crash while she is drawn shows where      // eileen_music: the boss theme starts
}
static void eil_dodge(int a, float face_set, float maxlen) {      // eileen_duel: play a step / roll animation, travelling as it travels, facing face_set; she cannot be hurt for most of it
    if (a < 0) return;
    EN.face = face_set;
    EN.sdur = en_len(a); if (EN.sdur < 0.35f) EN.sdur = 0.35f; if (EN.sdur > maxlen) EN.sdur = maxlen;
    float tx = ENEMY.anim[a].tx, ty = ENEMY.anim[a].ty, tl = sqrtf(tx * tx + ty * ty); if (tl > 3.8f) { tx *= 3.8f / tl; ty *= 3.8f / tl; }
    EN.vx = (cosf(EN.face) * tx - sinf(EN.face) * ty) / EN.sdur; EN.vy = (sinf(EN.face) * tx + cosf(EN.face) * ty) / EN.sdur;
    EN.state = E_ATTACK; EN.dl_dodge = 1; EN.st = 0.0f; EN.hits = 0; en_play(a, 0.08f, 1);
}
/* npc_hunter: the original NPC hunter AI (AICon_NPCHunter, S_NPCTactics, S_NPCEventData) for Eileen and Henryk: a blood vial once at half health, a second, fiercer way of fighting below 30 %, combos of two or three blows, and now and then a charged blow. no_npc_tactics.txt switches it all off. */
static int g_du_combo[MAX_ENEMIES], g_du_vial[MAX_ENEMIES], g_du_tac2[MAX_ENEMIES], g_du_pend[MAX_ENEMIES], g_du_ach = -2, g_du_ahl = -2, g_du_off = -1; static float g_du_heal[MAX_ENEMIES], g_du_hlen[MAX_ENEMIES];
static int g_du_chg[MAX_ENEMIES], g_du_gun[MAX_ENEMIES], g_du_form[MAX_ENEMIES], g_du_agun = -2; static float g_du_ft[MAX_ENEMIES], g_du_r0[MAX_ENEMIES], g_du_gcd[MAX_ENEMIES];      /* the blow now is charged / a blunderbuss shot; Henryk's saw cleaver form (1 = unfolded) and how long it stays; his reach in the folded form; time until the next shot */
static int du_on(void) { if (g_du_off < 0) g_du_off = fopen_exists("ux0:data/bbpsx/no_npc_tactics.txt") ? 1 : 0; return !g_du_off; }
static int du_i(void) { int i = (int)(ECUR - ENS); return (i >= 0 && i < MAX_ENEMIES) ? i : 0; }
static const void *g_du_key[MAX_ENEMIES]; static int g_du_cach[MAX_ENEMIES], g_du_cahl[MAX_ENEMIES], g_du_cgun[MAX_ENEMIES];      /* npc_anims: per enemy slot, found in THAT enemy's own model (each NPC hunter model has its own list) */
static void du_anims(void) {
    int s_ = du_i();
    if (g_du_key[s_] != (const void *)ENEMY.anim) {      /* first use for this enemy (or the slot now holds another model): look them up in its own animations */
        Char *sv_ = CUR; CUR = &ENEMY;      /* (the hunter_* lookups work on CUR: during the fight it is the player's Hunter, whose list is different) */
        int ach = -1, ahl = -1, agun;
        for (uint32_t i = 0; i < H.nA && ach < 0; i++) { const char *nm = H.anim[i].name; if (ci_has(nm, "Charge") && ci_has(nm, "BoM") && !ci_has(nm, "Trans") && !ci_has(nm, "Start") && !ci_has(nm, "Loop")) ach = (int)i; }
        for (uint32_t i = 0; i < H.nA && ach < 0; i++) { const char *nm = H.anim[i].name; if (ci_has(nm, "Charge") && (ci_has(nm, "Attack") || ci_has(nm, "Atk")) && !ci_has(nm, "Trans") && !ci_has(nm, "Start") && !ci_has(nm, "Loop")) ach = (int)i; }
        agun = hunter_anim_pick("ShootBlunder", NULL); if (agun < 0) agun = hunter_anim_pick("ShootPistol", NULL); if (agun < 0) agun = hunter_anim_pick("Shoot", NULL);
        { const char *hn[] = { "Heal", "BloodVial", "Vial", "Drink", "UseItem", "Item", "Consume", "Injection" }; for (unsigned k = 0; ahl < 0 && k < sizeof hn / sizeof *hn; k++) ahl = hunter_anim_pick(hn[k], NULL); }
        { char t_[220]; snprintf(t_, sizeof t_, "npc hunter (type %d, %u anims): charged blow %s, blood vial %s, blunderbuss %s", EN.type, (unsigned)H.nA, ach >= 0 ? H.anim[ach].name : "none", ahl >= 0 ? H.anim[ahl].name : "none (stands still)", agun >= 0 ? H.anim[agun].name : "none (no shots)"); maplog("%s%s", t_, ""); }
        CUR = sv_;
        g_du_key[s_] = (const void *)ENEMY.anim; g_du_cach[s_] = ach; g_du_cahl[s_] = ahl; g_du_cgun[s_] = agun;
    }
    g_du_ach = g_du_cach[s_]; g_du_ahl = g_du_cahl[s_]; g_du_agun = g_du_cgun[s_];
    if (g_du_ach >= (int)ENEMY.nA) g_du_ach = -1; if (g_du_ahl >= (int)ENEMY.nA) g_du_ahl = -1; if (g_du_agun >= (int)ENEMY.nA) g_du_agun = -1;      /* (never past the end of its list) */
}
static int du_pick(int a) {      /* npc_hunter: called as a dueller starts a blow: maybe a charged blow instead, and how many more blows follow it */
    if (!du_on()) return a; du_anims(); int i = du_i(), t2 = g_du_tac2[i];
    g_du_gun[i] = 0; g_du_chg[i] = 0;
    if (g_du_ach >= 0 && frand() < (t2 ? 0.22f : 0.10f)) { g_du_combo[i] = 0; g_du_chg[i] = 1; return g_du_ach; }
    g_du_combo[i] = t2 ? 1 + (frand() < 0.5f ? 1 : 0) : (frand() < 0.45f ? 1 : 0); return a;
}
static int du_chain(float dist) {      /* npc_hunter: a blow has finished: the next one of the combo follows straight on while you are still in reach */
    if (!du_on()) return 0; int i = du_i(); if (g_du_combo[i] <= 0 || EN.n_atk <= 0 || dist > EN.reach * 1.3f) { g_du_combo[i] = 0; return 0; }
    g_du_combo[i]--; g_du_chg[i] = 0; g_du_gun[i] = 0; int a = EN.a_atk[(int)(frand() * EN.n_atk) % EN.n_atk];
    EN.sdur = en_len(a) / EN.atk_rate; if (EN.sdur < 0.4f) EN.sdur = 0.4f; if (EN.sdur > 3.0f) EN.sdur = 3.0f;
    float tx = ENEMY.anim[a].tx, ty = ENEMY.anim[a].ty, tl = sqrtf(tx * tx + ty * ty); if (tl > 2.5f) { tx *= 2.5f / tl; ty *= 2.5f / tl; }
    EN.vx = (cosf(EN.face) * tx - sinf(EN.face) * ty) / EN.sdur; EN.vy = (sinf(EN.face) * tx + cosf(EN.face) * ty) / EN.sdur;
    EN.st = 0.0f; EN.hits = 0; EN.dl_dodge = 0; snd_play_at(S_ENEMY_SWING, EN.p.x, EN.p.y, 0.9f); en_play(a, 0.10f, 1); return 1;
}
static int du_events(float dt, float *mx, float *my) {      /* npc_hunter: the health events; returns 1 while she (or he) is busy drinking */
    if (!du_on()) return 0; du_anims(); int i = du_i();
    if (EN.hp >= EN.hp_max * 0.99f) { g_du_vial[i] = 0; g_du_tac2[i] = 0; g_du_pend[i] = 0; g_du_heal[i] = 0.0f; }      /* (back to full: a new fight) */
    if (g_du_heal[i] > 0.0f) {
        float before = g_du_heal[i]; g_du_heal[i] -= dt; *mx = 0.0f; *my = 0.0f; turn_to(&EN.face, atan2f(g_ply - EN.p.y, g_plx - EN.p.x), 3.0f * dt);
        if (before > g_du_hlen[i] * 0.5f && g_du_heal[i] <= g_du_hlen[i] * 0.5f) { EN.hp += EN.hp_max * 0.35f; if (EN.hp > EN.hp_max) EN.hp = EN.hp_max; snd_play_at(S_DRINK, EN.p.x, EN.p.y, 1.0f); maplog("npc hunter: drank a blood vial%s%s", "", ""); }
        en_play(g_du_ahl >= 0 ? g_du_ahl : (EN.a_fight >= 0 ? EN.a_fight : EN.a_idle), ANIM_BLEND, 0); return 1;
    }
    if (g_du_pend[i]) { g_du_pend[i] = 0; g_du_hlen[i] = g_du_ahl >= 0 ? en_len(g_du_ahl) : 1.4f; if (g_du_hlen[i] < 0.8f) g_du_hlen[i] = 0.8f; if (g_du_hlen[i] > 2.5f) g_du_hlen[i] = 2.5f; g_du_heal[i] = g_du_hlen[i]; return 1; }
    if (!g_du_vial[i] && EN.hp > 0.0f && EN.hp < EN.hp_max * 0.5f) { g_du_vial[i] = 1; g_du_pend[i] = 1; eil_dodge(EN.a_stepB >= 0 ? EN.a_stepB : EN.a_roll, EN.face, 1.0f); return 1; }      /* UseBloodVial at half health: a step back first, then the drink */
    if (!g_du_tac2[i] && EN.hp > 0.0f && EN.hp < EN.hp_max * 0.3f) { g_du_tac2[i] = 1; maplog("npc hunter: second tactics (fiercer)%s%s", "", ""); }      /* SwitchToSecondaryTactics */
    return 0;
}
static int du_shoot(float want) {      /* npc_hunter: a blunderbuss shot from range (the NPC hunter's left hand): it stops, aims, fires; a spread of shot that staggers you if it catches you mid-swing */
    int i = du_i(); if (!du_on()) return 0; du_anims(); if (g_du_agun < 0 || g_du_gcd[i] > 0.0f) return 0;
    g_du_gun[i] = 1; g_du_chg[i] = 0; g_du_combo[i] = 0; g_du_gcd[i] = g_du_tac2[i] ? 3.0f : 5.0f; EN.face = want;
    EN.sdur = en_len(g_du_agun); if (EN.sdur < 0.6f) EN.sdur = 0.6f; if (EN.sdur > 1.6f) EN.sdur = 1.6f;
    EN.vx = EN.vy = 0.0f; EN.state = E_ATTACK; EN.st = 0.0f; EN.hits = 0; EN.dl_dodge = 0; en_play(g_du_agun, 0.1f, 1); return 1;
}
static void du_form(float dt, float dist) {      /* npc_hunter: Henryk's saw cleaver: unfolded (longer reach, heavier blows, a little slower) or folded (quick); he keeps a form for a while, unfolds from range and when fiercer, folds up close */
    int i = du_i(); if (EN.type != 20 || !du_on()) return; if (g_du_r0[i] <= 0.0f) g_du_r0[i] = EN.reach;
    if (g_du_ft[i] > 0.0f) g_du_ft[i] -= dt;
    if (g_du_ft[i] <= 0.0f) { int nf = g_du_tac2[i] ? (frand() < 0.75f) : (dist > 3.2f ? frand() < 0.6f : frand() < 0.25f); if (nf != g_du_form[i]) { g_du_form[i] = nf; maplog(nf ? "npc hunter: saw cleaver unfolded%s%s" : "npc hunter: saw cleaver folded%s%s", "", ""); } g_du_ft[i] = 4.0f + frand() * 3.0f; }
    EN.reach = g_du_r0[i] * (g_du_form[i] ? 1.35f : 1.0f);
}
static void eileen_duel(float dt, float dist, float want, float *mx, float *my) {      // eileen_duel: she keeps her distance, circles you with sidesteps, rolls from your swings, and darts in to strike
    float side = (frand() < 0.5f) ? 1.0f : -1.0f, half = 1.5708f;
    turn_to(&EN.face, want, 9.0f * dt);
    if (EN.dl_t > 0.0f) EN.dl_t -= dt;
    if (EN.dl_cd > 0.0f) EN.dl_cd -= dt;
    if (du_events(dt, mx, my)) return;      /* npc_hunter */
    du_form(dt, dist); if (g_du_gcd[du_i()] > 0.0f) g_du_gcd[du_i()] -= dt;
    if (g_pl_windup && !EN.ally && dist < 5.0f && EN.dl_cd <= 0.0f && frand() < 5.0f * dt) {      // you swing: she rolls out of it, mostly sideways (eil_move: quicker to react, rolls again sooner)
        EN.dl_cd = 0.9f; EN.dl_mode = 0;
        if (frand() < 0.7f) eil_dodge(EN.a_roll, want + side * half, 1.1f); else eil_dodge(EN.a_roll, want + 3.14159f, 1.1f);
        if (EN.state == E_ATTACK) return;
    }
    if (dist > 7.5f) { EN.dl_mode = 0; *mx = cosf(EN.face) * EN.run_v; *my = sinf(EN.face) * EN.run_v; en_play(EN.a_run >= 0 ? EN.a_run : EN.a_idle, ANIM_BLEND, 0); return; }      // too far: run back to the ring
    if (EN.dl_mode == 1) {      // closing in to strike
        EN.dl_mt -= dt;
        if (dist > EN.reach * 0.85f && EN.dl_mt > 0.0f) { *mx = cosf(EN.face) * EN.run_v; *my = sinf(EN.face) * EN.run_v; en_play(EN.a_run >= 0 ? EN.a_run : EN.a_idle, ANIM_BLEND, 0); return; }
        EN.dl_mode = 0; EN.dl_t = 0.3f; return;      // (in reach: the strike below starts by itself)
    }
    if (EN.dl_t <= 0.0f) {      // decide what to do next
        float r = frand(); EN.dl_t = 0.3f + frand() * 0.6f;
        if (EN.type == 20 && !EN.ally && dist > 3.5f && dist < 9.0f && EN.cool <= 0.0f && frand() < (g_du_tac2[du_i()] ? 0.30f : 0.18f) && du_shoot(want)) return;      /* npc_hunter: the blunderbuss from range (Henryk only: Eileen never shoots) */
        if (dist < 2.8f) {
            if (EN.cool > 0.0f || r < 0.45f) { if (r < 0.2f) eil_dodge(EN.a_roll, want + 3.14159f, 1.1f); else eil_dodge(EN.a_stepB >= 0 ? EN.a_stepB : EN.a_roll, EN.face, 1.0f); }
        } else if (r < 0.22f) eil_dodge(EN.a_roll, want + side * half, 1.1f);      // eil_move: a roll round you, not only a step
        else if (r < 0.5f) eil_dodge(side > 0.0f ? EN.a_stepL : EN.a_stepR, EN.face, 1.0f);      // circle you
        else if (r < (g_du_tac2[du_i()] ? 0.97f : 0.85f) && EN.cool > -1.0f && EN.cool <= 0.0f) { EN.dl_mode = 1; EN.dl_mt = 2.4f; }      // dart in (more often in the second tactics)
        if (EN.state == E_ATTACK) return;
    }
    if (dist > 5.8f) { *mx = cosf(EN.face) * EN.walk_v; *my = sinf(EN.face) * EN.walk_v; en_play(EN.a_walk >= 0 ? EN.a_walk : EN.a_idle, ANIM_BLEND, 0); }      // drift back toward the ring
    else {      // eil_move: she keeps moving round you like a player would, switching direction now and then, and backing off when you are close
        EN.strafe_t -= dt; if (EN.strafe_t <= 0.0f || EN.strafe == 0.0f) { EN.strafe = (frand() < 0.5f) ? 1.0f : -1.0f; EN.strafe_t = 0.8f + frand() * 1.4f; }
        float sa = EN.face + EN.strafe * half, v = EN.walk_v * 0.75f, bx = 0.0f, by = 0.0f;
        if (dist < 3.4f) { bx = -cosf(EN.face) * EN.walk_v * 0.6f; by = -sinf(EN.face) * EN.walk_v * 0.6f; }
        *mx = cosf(sa) * v + bx; *my = sinf(sa) * v + by; en_play(EN.a_walk >= 0 ? EN.a_walk : EN.a_idle, ANIM_BLEND, 0);
    }
}
static void gi_were(void) {      // gas_intro: the werewolf of the sequence (a hidden corpse-type creature: under the floor until the intro, then WereAnim_GasCutscene at the rig)
    int on = g_cut_t >= 0.0f && g_cut_gas, a = -1;
    EN.state = E_DEAD; EN.hp = 0.0f;
    if (on) for (uint32_t k_ = 0; k_ < ENEMY.nA; k_++) if (!strcmp(ENEMY.anim[k_].name, "WereAnim_GasCutscene")) { a = (int)k_; break; }
    { static int lg_ = -1; if (on && lg_ < 0) { lg_ = 1; GILOG("gi: werewolf anim idx %d of %d", a, (int)ENEMY.nA); } if (!on) lg_ = -1; }
    if (a < 0) { EN.p.x = GI_X; EN.p.y = GI_Y; EN.p.z = -300.0f; return; }
    EN.p.x = GI_X + g_gio[3]; EN.p.y = GI_Y + g_gio[4]; EN.p.z = g_gi_z + g_gio[5]; EN.face = gi_face(g_cut_t);
    {   // gi_blood: the axe lands on the wolf (times follow the sequence's blood and slice cues); sprays away from Gascoigne
        static const float bt_[6] = { 1.5f, 7.1f, 12.45f, 18.5f, 21.0f, 33.0f }; static const int bn_[6] = { 40, 50, 120, 130, 60, 90 };
        static float last_ = -1.0f; float t_ = g_cut_t; if (t_ < last_) last_ = -1.0f;
        for (int k_ = 0; k_ < 6; k_++) if (bt_[k_] > last_ && bt_[k_] <= t_) {
            float wx_ = EN.p.x, wy_ = EN.p.y, wz_ = EN.p.z + 1.1f, gx_ = GI_X + g_gio[0], gy_ = GI_Y + g_gio[1];
            blood_explode(wx_, wy_, wz_, gx_, gy_, bn_[k_], 4.2f, 0.6f);
            for (int q_ = 0; q_ < 4; q_++) { float a_ = frand() * 6.2832f, r_ = 0.2f + frand() * 0.9f; blood_splat(wx_ + cosf(a_) * r_, wy_ + sinf(a_) * r_, EN.p.z, 0.4f + frand() * 0.5f); }
            GILOG("gi: blood at %.2f", t_);
        }
        last_ = t_;
    }
    EN.a_prev = -1; EN.a_cur = a; EN.t_cur = g_cut_t; EN.blend = 0.0f;
    Char *sv_ = CUR; CUR = &ENEMY; hunter_pose(EN.a_cur, EN.t_cur, EN.a_prev, EN.t_prev, EN.blend); hunter_skin(); CUR = sv_;
}
