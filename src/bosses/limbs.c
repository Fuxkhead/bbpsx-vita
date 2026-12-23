// bosses/limbs.c: breakable limbs, boss damage, impact effects
/* ---- limb_break: the Cleric Beast, the Amygdala and the Moon Presence have limbs that break. Each limb has its own health; your blows go to the limb your blade is at
   (shots and other hits: the limb you stand nearest, at half strength). A broken limb staggers him, hangs limp, takes more damage from then on and weakens what he does with it. */
static float g_lb_thp[40]; static int g_lb_tail = -1;      /* each tail has its own health, but only ONE tail can ever be broken in a fight: g_lb_tail = which */
static const char *g_lb_name[5] = { "RIGHT ARM", "LEFT ARM", "HEAD", "LEGS", "TAIL" };
static int limb_on(void) { return en_ok && EN.type == 4 && cb_map() && !gb_map(); }
static float limb_max(int k) { static const float f_[5] = { 0.11f, 0.11f, 0.10f, 0.13f, 0.11f }; return EN.hp_max * f_[k]; }
static void limb_reset(void) { for (int k = 0; k < 40; k++) g_lb_thp[k] = -1.0f; g_lb_tail = -1; for (int k = 0; k < 5; k++) g_lb_hp[k] = -1.0f; g_lb_broke = 0; g_lb_req = 0; g_lb_pt_ok = 0; if (ECUR && ENEMY.limp) { free(ENEMY.limp); ENEMY.limp = NULL; } }
static float limb_atk_k(void) { if (!limb_on()) return 1.0f; return 1.0f - 0.15f * ((g_lb_broke & 1) + ((g_lb_broke >> 1) & 1)); }      /* each broken arm: his blows hit 15% softer */
/* cb_bones: the Cleric Beast has the game's real skeleton, and his model file carries where his hand_r, hand_l, head and spine_2 bones are in every frame. So on him a limb is the real limb: your blade has to be at that arm (anywhere from the shoulder to the claws) or at the head; low hits go to the legs, and the rest is his body, which breaks nothing */
static int cb_real(void) { return en_ok && EN.type == 4 && cb_map() && !rom_map() && ENEMY.pose && ENEMY.nAt >= 4; }
static void cb_att_m(int k, float *o) { const float *m = ENEMY.pose + (size_t)(ENEMY.nB + k) * 12; float sc_ = ENEMY.scale > 0.0f ? ENEMY.scale : 1.0f; o[0] = m[3] * sc_; o[1] = m[7] * sc_; o[2] = m[11] * sc_; }      /* model space (x forward, z up) */
static void cb_att_w(int k, float *o) { float q[3]; cb_att_m(k, q); float cs = cosf(EN.face), sn = sinf(EN.face); o[0] = EN.p.x + cs * q[0] - sn * q[1]; o[1] = EN.p.y + sn * q[0] + cs * q[1]; o[2] = EN.p.z + q[2]; }
static float cb_seg_d(const float *p, const float *a, const float *b, float *t_out) {      /* distance from p to the line a-b, and how far along it (0 = a, 1 = b; may run to 1.3: the claws reach past the hand bone) */
    float d[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, w[3] = { p[0] - a[0], p[1] - a[1], p[2] - a[2] }, l2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
    float t = l2 > 1e-6f ? (w[0] * d[0] + w[1] * d[1] + w[2] * d[2]) / l2 : 0.0f; if (t < 0.0f) t = 0.0f; if (t > 1.3f) t = 1.3f;
    float ex = w[0] - d[0] * t, ey = w[1] - d[1] * t, ez = w[2] - d[2] * t; if (t_out) *t_out = t; return sqrtf(ex * ex + ey * ey + ez * ez);
}
/* lmb_real: the Amygdala and the Moon Presence have bones my scripts made, and their files now say which limb each bone belongs to. So their limbs are the real limbs too: a blow counts for the limb whose skin your blade is actually at */
static int lmb_real(void) { return en_ok && EN.type == 4 && cb_map() && ENEMY.lmb && ENEMY.lmf && ENEMY.vb && ENEMY.skinned && ENEMY.pose && ENEMY.nAt >= 4; }
static void lmb_local(float wx, float wy, float wz, float *l) { float cs = cosf(EN.face), sn = sinf(EN.face), dx = wx - EN.p.x, dy = wy - EN.p.y; l[0] = dx * cs + dy * sn; l[1] = -dx * sn + dy * cs; l[2] = wz - EN.p.z; }
static int lmb_near(const float *l, float r) {      /* the limb whose skin is nearest this point (model space), 0 = none within r */
    float best = r * r; int code = 0;
    for (uint32_t v = 0; v < ENEMY.nV; v++) {
        int c_ = ENEMY.lmb[ENEMY.vb[v * 4]]; if (!c_) continue;
        const float *q = &ENEMY.skinned[v * 5]; float dx = q[0] - l[0], dy = q[1] - l[1], dz = q[2] - l[2]; if (fabsf(dx) > r || fabsf(dy) > r || fabsf(dz) > r) continue;
        float d2 = dx * dx + dy * dy + dz * dz; if (d2 < best) { best = d2; code = c_; }
    }
    return code;
}
static float limb_sm(float t) { if (t <= 0.0f) return 0.0f; if (t >= 1.0f) return 1.0f; return t * t * (3.0f - 2.0f * t); }
static void limb_sag(int k) {      /* which vertices hang, and how much: worked out from where the limb is at the moment it breaks (no bone names needed, so it works on all three models). The weights change smoothly across the model, so the skin never tears */
    Char *c = &ENEMY; if (!c->skinned || !c->nV || (k != 0 && k != 1 && k != 4)) return;
    if (!c->limp) { c->limp = calloc(c->nV, 1); if (!c->limp) return; }
    if (lmb_real() && (k < 2 || g_lb_tail >= 0)) {      /* lmb_real: exactly the bones of that limb hang, more toward its tip (for the tail: only the one tail that broke) */
        int code_ = k == 0 ? 1 : (k == 1 ? 2 : 4 + g_lb_tail); float zm = 0.1f;
        for (uint32_t v = 0; v < c->nV; v++) if (c->skinned[v * 5 + 2] > zm) zm = c->skinned[v * 5 + 2];
        c->limp_d = zm * 0.2f;
        for (uint32_t v = 0; v < c->nV; v++) { int b0 = c->vb[v * 4], b1 = c->vb[v * 4 + 1]; float w0 = c->vb[v * 4 + 2] * (1.0f / 255.0f); float w_ = w0 * (c->lmb[b0] == code_ ? c->lmf[b0] * (1.0f / 255.0f) : 0.0f) + (1.0f - w0) * (c->lmb[b1] == code_ ? c->lmf[b1] * (1.0f / 255.0f) : 0.0f); int b_ = (int)(w_ * 255.0f); if (b_ > c->limp[v]) c->limp[v] = (uint8_t)b_; }
        return;
    }
    if (cb_real() && k < 2) {      /* cb_bones: the Cleric Beast's arm is what lies along the line from his chest to that hand: more droop toward the claws, none at the shoulder */
        float sp[3], hd[3], zm = 0.1f; cb_att_m(3, sp); cb_att_m(k, hd);
        for (uint32_t v = 0; v < c->nV; v++) if (c->skinned[v * 5 + 2] > zm) zm = c->skinned[v * 5 + 2];
        c->limp_d = zm * 0.22f;
        for (uint32_t v = 0; v < c->nV; v++) { float t_; float d_ = cb_seg_d(&c->skinned[v * 5], sp, hd, &t_); float w_ = limb_sm((t_ - 0.2f) / 0.5f) * (1.0f - limb_sm((d_ - 0.45f) / 0.6f)); int b_ = (int)(w_ * 255.0f); if (b_ > c->limp[v]) c->limp[v] = (uint8_t)b_; }
        return;
    }
    float zmax = 0.1f, rmax = 0.1f, xmin = -0.1f, side = k == 0 ? 1.0f : -1.0f;
    for (uint32_t v = 0; v < c->nV; v++) { const float *q = &c->skinned[v * 5]; if (q[2] > zmax) zmax = q[2]; if (q[0] < xmin) xmin = q[0]; if (q[0] > 0.0f && q[1] * side > 0.0f) { float r_ = sqrtf(q[0] * q[0] + q[1] * q[1]); if (r_ > rmax) rmax = r_; } }
    c->limp_d = zmax * 0.2f;
    for (uint32_t v = 0; v < c->nV; v++) {
        const float *q = &c->skinned[v * 5]; float w_ = 0.0f;
        if (k == 4) { if (q[0] < 0.0f) w_ = limb_sm((-q[0] + 0.35f * xmin) / (-0.65f * xmin)); }
        else if (q[0] > 0.0f && q[1] * side > 0.0f) { float r_ = sqrtf(q[0] * q[0] + q[1] * q[1]), ys_ = q[1] * side / (0.25f * rmax); w_ = limb_sm((r_ - 0.4f * rmax) / (0.6f * rmax)) * (ys_ > 1.0f ? 1.0f : ys_); }
        int b_ = (int)(w_ * 255.0f); if (b_ > c->limp[v]) c->limp[v] = (uint8_t)b_;
    }
}
static float limb_hit(float dmg) {      /* a blow has landed on the boss: which limb took it? Returns what the blow is multiplied by (a limb that is already broken takes more) */
    int melee = g_lb_pt_ok; g_lb_pt_ok = 0;
    if (!limb_on() || g_fire_dot || dmg <= 0.0f) return 1.0f;
    float px = melee ? g_lb_pt[0] : g_plx, py = melee ? g_lb_pt[1] : g_ply, pz = melee ? g_lb_pt[2] : EN.p.z + 1.2f;
    float cs = cosf(EN.face), sn = sinf(EN.face), dx = px - EN.p.x, dy = py - EN.p.y, lx = dx * cs + dy * sn, ly = -dx * sn + dy * cs, lz = pz - EN.p.z, R = EN.bod > 0.3f ? EN.bod : 0.3f;
    int k = -1, tc_ = -1;
    if (melee && cb_real()) {
        float p_[3] = { px, py, pz }, hr[3], hl[3], hh[3], sp[3], tr_, tl_; cb_att_w(0, hr); cb_att_w(1, hl); cb_att_w(2, hh); cb_att_w(3, sp);
        float dr_ = cb_seg_d(p_, sp, hr, &tr_), dl_ = cb_seg_d(p_, sp, hl, &tl_), dh_ = sqrtf((px - hh[0]) * (px - hh[0]) + (py - hh[1]) * (py - hh[1]) + (pz - hh[2]) * (pz - hh[2]));
        if (dh_ < 1.1f) k = 2;
        else if (tr_ > 0.3f && dr_ < 1.0f && dr_ <= dl_) k = 0;
        else if (tl_ > 0.3f && dl_ < 1.0f) k = 1;
        else if (lz < 0.4f * EN.zhi) k = 3;
        else return 1.0f;      /* his body */
    }
    else if (melee && lmb_real()) {
        float l_[3], hh_[3], sc_ = ENEMY.scale > 0.0f ? ENEMY.scale : 1.0f; lmb_local(px, py, pz, l_); cb_att_m(2, hh_);
        float dh_ = sqrtf((l_[0] - hh_[0]) * (l_[0] - hh_[0]) + (l_[1] - hh_[1]) * (l_[1] - hh_[1]) + (l_[2] - hh_[2]) * (l_[2] - hh_[2])); int cd_ = lmb_near(l_, 0.6f + 0.15f * sc_);
        if (dh_ < 0.97f + 0.33f * sc_) k = 2;
        else if (cd_ == 1) k = 0; else if (cd_ == 2) k = 1; else if (cd_ == 3) k = 3;
        else if (cd_ >= 4) { k = 4; tc_ = cd_ - 4; if (tc_ > 39) tc_ = 39; }
        else return 1.0f;      /* his body */
    }
    else if (moon_map() && g_moon_have && lx < -0.35f * R) k = 4;                                              /* behind the Moon Presence: his tails */
    else if (melee ? (lx > 0.0f && lz > 0.6f * EN.zhi) : (lx > 0.5f * R && fabsf(ly) < 0.6f * lx)) k = 2;      /* a blade high at his front, or a shot from straight ahead: the head */
    else if (lx > 0.25f * R) k = ly > 0.0f ? 0 : 1;                                                       /* in front, to one side: that arm */
    else k = 3;                                                                                           /* beside or behind him: the legs */
    if (k == 4 && tc_ >= 0) {      /* a tail, by its own bones: each tail has its own health, and once one has broken no other tail can */
        if (g_lb_broke & 16) return tc_ == g_lb_tail ? 1.3f : 1.0f;
        if (g_lb_thp[tc_] < 0.0f) g_lb_thp[tc_] = limb_max(4);
        float ld_ = dmg, cp_ = limb_max(4) * 0.45f; if (ld_ > cp_) ld_ = cp_;
        g_lb_thp[tc_] -= ld_; if (g_lb_thp[tc_] <= 0.0f) { g_lb_thp[tc_] = 0.0f; g_lb_tail = tc_; g_lb_req = 5; }
        return 1.0f;
    }
    if (g_lb_broke & (1 << k)) return k == 2 ? 1.5f : 1.3f;
    if (g_lb_hp[k] < 0.0f) g_lb_hp[k] = limb_max(k);
    float ld = melee ? dmg : dmg * 0.5f, cap_ = limb_max(k) * 0.45f; if (ld > cap_) ld = cap_;      /* (no single blow, not even a visceral, breaks a fresh limb) */
    g_lb_hp[k] -= ld; if (g_lb_hp[k] <= 0.0f) { g_lb_hp[k] = 0.0f; g_lb_req = k + 1; }
    return 1.0f;
}
static void limb_break(int k) {
    g_lb_broke |= 1 << k; limb_sag(k); boss_stats();
    float cs = cosf(EN.face), sn = sinf(EN.face), fx = k == 4 ? -1.2f : (k == 3 ? 0.0f : 1.0f), fy = k == 0 ? 0.8f : (k == 1 ? -0.8f : 0.0f), fz = k == 2 ? EN.zhi * 0.8f : (k == 3 ? EN.zhi * 0.2f : EN.zhi * 0.45f);
    float bx = EN.p.x + (cs * fx - sn * fy) * EN.bod, by = EN.p.y + (sn * fx + cs * fy) * EN.bod, bz = EN.p.z + fz;
    blood_burst(bx, by, bz, bx - EN.p.x, by - EN.p.y, 26, 5.0f); blood_burst(bx, by, bz, 0.0f, 0.0f, 14, 3.0f);
    snd_play(S_PARRY, 1.0f); g_nx_dly = (int)(SND_RATE * 0.07f); snd_play_lr(S_PARRY, 0.8f, 0.8f, 0.58f); snd_play_at(S_CB_HOWL, EN.p.x, EN.p.y, 1.3f);      /* the same sounds as a shot that staggers him (the crack, then his howl), with a second, deeper crack a moment after: the bone going */
    if (g_shake < 0.6f) g_shake = 0.6f; if (g_flash < 0.35f) g_flash = 0.35f;
    { char t_[48]; snprintf(t_, sizeof t_, "%s BROKEN", g_lb_name[k]); /* limb_quiet: no pop up any more, the log line stays */ maplog("limb_break: %s%s", t_, ""); }
    { float x_ = EN.hp_max * 0.04f; if (EN.hp - x_ < 1.0f) x_ = EN.hp - 1.0f; if (x_ > 0.0f) { EN.hp -= x_; EN.dmg_sum += (int)(x_ + 0.5f); } }      /* the break itself costs him 4% of his health (it never kills) */
    if (BS.pend || BS.sub == SUB_TRANS || BS.sub == SUB_DEAD || EN.state == E_DEAD || g_cb_intro) return;      /* about to change form: no stagger, the limb is broken all the same */
    if (BS.sub == SUB_STAG && EN.stagger) return;      /* already open for a visceral: leave that alone */
    const BPhase *P = &BPH[BS.phase]; int a = P->counter >= 0 ? P->counter : (P->nhurt > 0 ? P->hurt[0] : -1); if (a < 0) return;
    g_pvisc_abort = 1; BS.poise = 0.0f; BS.armor = 2.5f;
    BS.sub = SUB_STAG; EN.state = E_HURT; EN.st = 0.0f; EN.vx = EN.vy = 0.0f; EN.hits = 0;
    EN.stagger = 1; EN.visc_used = 0; BS.nostag = 0; EN.sdur = STAGGER_TIME; (void)k;      /* any broken limb leaves him open for a visceral attack for the full stagger time */
    en_play(a, 0.06f, 1);
}
static int g_gb_hit;      // gilbert_bounce: set when a blow lands on him, so the bed rocks and slides
static void boss_hurt(float dmg) {
    if (!en_ok || EN.state == E_DEAD) return;
    if (g_ng > 0) dmg /= ng_hpm();      // ngplus: bosses take less from every hit
    if (BS.sub == SUB_TRANS) return;                             // while he changes nothing touches him
    if (rl_map() && g_rom_have && g_rm_fade) return;      /* rom_fight: nothing touches her while she vanishes */
    if (gb_map() && BS.phase == 4) g_gb_hit = 1;
    if (!BS.fight) { BS.fight = 1; music_boss(1); if (BS.sub == SUB_WAIT) { BS.sub = SUB_CHASE; EN.state = E_CHASE; EN.cool = 0.8f; } }
    dmg *= limb_hit(dmg);      /* limb_break */
    EN.hp -= dmg; EN.dmg_sum += (int)(dmg + 0.5f); EN.dmg_t = 3.0f;
    if (BS.phase < 2) { float th = BS.phase == 0 ? (gh_map() ? GH_HP * 0.75f : BOSS_P1_HP) : BOSS_P2_HP; if (EN.hp <= th && !(gh_map() && BS.phase == 1)) { EN.hp = th; BS.pend = 1; } }      // gehrman_boss: axe unfolds at 75% and stays two-handed, no beast
    if (gh_map() && BS.phase == 1 && !g_gh_torch && EN.hp <= GH_HP * 0.5f) { g_gh_torch = 1; snd_play_at_p(S_BOSS_YELL, EN.p.x, EN.p.y, 2.0f, 0.8f); g_shake = 0.25f; }      // gh_torch: at 50% he takes up a torch as well
    else if (BS.phase == 4) { float th = GB_HP * 0.55f; if (EN.hp <= th) { EN.hp = th; if (!BS.pend) maplog("gilbert: break-free pending, sub %s%s", BS.sub == SUB_CHASE ? "chase" : (BS.sub == SUB_ATTACK ? "attack" : (BS.sub == SUB_STAG ? "stagger" : "other")), ""); BS.pend = 1; } }
    else if (BS.phase == 3 && moon_map() && !g_moon_form && BPH[3].trans >= 0) { float th = EN.hp_max * 0.5f; if (EN.hp <= th) { EN.hp = th; BS.pend = 1; } }      /* moon_arena: at half health he roars and changes form */
    else if (BS.phase == 5 && gb_map() && !g_gb_healed && BPH[5].trans >= 0) { float th = GB_HP * 0.4f; if (EN.hp <= th) { EN.hp = th; g_gb_healed = 1; BS.pend = 1; } }      // gilbert_mech: at 40% he heals once      // gilbert_boss: at 55% he tears free of the table
    if (BS.phase == 3 && rl_map() && g_rom_have && EN.hp > 0.0f && !g_rm_tp) { float th_ = g_rm_stage == 0 ? 0.75f : (g_rm_stage == 1 ? 0.5f : -1.0f); if (th_ > 0.0f && EN.hp <= EN.hp_max * th_) { EN.hp = EN.hp_max * th_; g_rm_tp = 1; } }      /* rom_fight: at 75% and at 50% she vanishes */
    if (BS.phase == 3 && rom_map() && !moon_map() && !rl_map() && g_amyg_on && !g_amg_arms && EN.hp <= EN.hp_max * 0.3f) {      /* real_feel / arm_tear: at 30% the Amygdala tears his own arms off to swing as clubs */
        if (BPH[3].trans >= 0) { EN.hp = EN.hp_max * 0.3f; BS.pend = 1; }      /* (he has the ArmTear animation: it plays first, nothing hurts him meanwhile) */
        else if (EN.hp > 0.0f) { g_amg_arms = g_amg_arms_m = 1; cb_init(); snd_play_at(S_CB_ROAR, EN.p.x, EN.p.y, 1.8f); cb_roar_shake(1.0f); maplog("amygdala: arms torn off (no animation in this amyg.bin)%s%s", "", ""); } }
    if (EN.hp <= 0.0f) {
        cine_slow(1.7f, 0.28f); g_flash = 0.9f; if (g_shake < 1.0f) g_shake = 1.0f;      /* boss_cine: the killing blow lands in slow motion, with a white flash */
        g_gh_dying = gh_map();
        if (gh_map()) { snd_play_at_p(S_BOSS_YELL, EN.p.x, EN.p.y, 2.0f, 0.74f); snd_play_at_p(S_BOSS_YELL, EN.p.x, EN.p.y, 1.6f, 0.88f); } else snd_play_at(cb_map() ? S_CB_DEATH : S_BOSS_DEATH, EN.p.x, EN.p.y, 1.3f); g_pvisc_abort = 1; music_boss(0);      // gehrman_boss: he dies with Gascoigne's human cry, not the beast's
        EN.hp = 0.0f; EN.state = E_DEAD; BS.sub = SUB_DEAD; EN.st = 0.0f; EN.stagger = 0; EN.vx = EN.vy = 0.0f; ENEMY.show_pistol = 0;
        { int v = gh_map() ? 9000 : gb_map() ? 6000 : (rl_map() ? 7500 : (rom_map() && !moon_map() ? 8500 : (cb_map() ? 4000 : echo_value(EN.type))));      /* boss_echo: later bosses pay more: Cleric Beast 4000, Gascoigne 4500, Gilbert 6000, Rom 7500, the Amygdala 8500, Gehrman 9000 */ if (g_ng > 0) v = (int)(v * ng_hpm()); g_echoes += v; if (g_echo_gain_t <= 0.0f) g_echo_gain = 0; g_echo_gain += v; g_echo_gain_t = 2.5f; }
        g_insight += 3; if (g_insight > 99) g_insight = 99; if (rl_map() && g_rom_have && !g_rush && !(g_story & 4)) { g_story |= 4; story_save(); maplog("story: Rom is dead - the sky turns to the blood moon%s%s", "", ""); } if (gh_map()) { g_gh_dead = 1; if (!g_rush) g_gh_beaten = 1; g_gh_redo = 0; if (!g_rush) { inv_add("BloodstoneChunk", "BLOODSTONE CHUNK", 5, 1); say("OBTAINED BLOODSTONE CHUNK"); snd_play(S_PICKUP, 1.0f); } } else if (gb_map())      /* gehrman_chunk: he drops one */ { g_gb_dead = 1; g_gb_redo = 0; } else if (cb_map()) { if (!rom_map()) { g_cb_redo = 0; g_cb_dead = 1; g_cb_open = 1; save_write(0); } else if (!g_rush && !moon_map() && !rl_map()) amg_dead_set(1); }      /* the Amygdala: gone from the Dream's roof until his grave offering (not in a boss rush) */ else if (g_gas_redo) { g_gas_redo = 0; g_arena_hold = 1; } else { g_gas_dead = 1; g_arena_hold = 1; if (!g_rush) { g_arena_wait = 0.0f; g_night_pend = 1; g_banner_shown = 0; } }      // (boss rush: no night, no story cutscene)
        EN.sdur = g_gh_dying ? gh_dlen(BPH[BS.phase].death) : en_len(BPH[BS.phase].death); en_play(BPH[BS.phase].death, 0.1f, 1);
        return;
    }
    if (g_lb_req) { int k_ = g_lb_req - 1; g_lb_req = 0; limb_break(k_); return; }      /* limb_break: this blow broke a limb */
    const BPhase *P = &BPH[BS.phase];
    if (!g_fire_dot && !EN.stagger && !BS.pend && BS.armor <= 0.0f && P->nhurt > 0 && BS.sub != SUB_STAG) {      // burn ticks never build poise
        BS.poise += dmg;
        if (BS.poise >= BOSS_POISE) {                            // he flinches out of whatever he was doing
            BS.poise = 0.0f; BS.armor = 2.5f;
            int a = P->hurt[BS.last_mv >= 0 ? (BS.last_mv + BS.mv) % P->nhurt : 0];
            BS.sub = SUB_STAG; EN.state = E_HURT; EN.stagger = 0; EN.st = 0.0f; EN.sdur = en_len(a); if (EN.sdur > 0.7f) EN.sdur = 0.7f; EN.vx = EN.vy = 0.0f; EN.hits = 0; ENEMY.show_pistol = 0;
            en_play(a, 0.05f, 1);
        }
    }
}
static int boss_pick_visc(float dist) {                         // the heaviest plain melee blow that reaches a staggered player
    const BPhase *P = &BPH[BS.phase]; int best = -1; float bd = 0.0f;
    for (int i = 0; i < P->n; i++) { const BMove *m = &P->m[i]; if (m->fl & (BF_SHOOT | BF_GAP | BF_BEHIND | BF_RETREAT | BF_BODY)) continue; if (dist < m->dmin || dist > m->dmax + 0.4f) continue; if (m->dmg > bd) { bd = m->dmg; best = i; } }
    return best;
}
static float boss_rate(const BMove *m) { if (gh_map()) { float r_ = BS.phase == 1 ? (g_gh_torch ? (EN.hp < GH_HP * 0.3f ? 1.55f : 1.45f) : 1.32f) : 1.3f; if (m) { if (m->fl & BF_CHARGE) r_ *= 0.78f; if (m->fl & BF_AIM) r_ *= 0.7f; if (m->fl & BF_PULL) r_ *= 0.9f; if (m->fl & BF_QUICK) r_ = 0.85f; if (m->fl & BF_ARC) r_ = 1.0f; } return r_ * 1.08f; } if (gb_map()) return BS.phase == 4 ? 1.1f : 1.2f; return cb_map() ? (((m->fl & BF_GAP) ? 1.0f : 1.4f) * g_cb_rate_x * (moon_map() ? (g_moon_form ? 1.28f : 1.15f) : 1.0f)) : (BS.phase >= 2 ? BOSS_RATE_B : BOSS_RATE); }      // the Cleric Beast's attacks are quicker, except his jump
static void cb_roar_shake(float amt) {      /* the Cleric Beast's roar shakes the camera: hard when you stand close, a rumble from far away */
    float d_ = hypotf(g_plx - EN.p.x, g_ply - EN.p.y), k_ = 1.15f - d_ / 20.0f; if (k_ < 0.12f) k_ = 0.12f; if (k_ > 1.0f) k_ = 1.0f; if (g_shake < amt * k_) g_shake = amt * k_;
}
static float g_bt_p[3]; static int g_bt_have, g_bimp;      /* boss_fx: where the striking limb was last frame (for the swipe trail), and whether this move's impact has gone off */
static void boss_fx_tip(const Char *c, float x, float y, float z, float face, float *o) {      /* the farthest point of the body from its centre = the hand / claw / weapon head that is swinging */
    float cs = cosf(face), sn = sinf(face), best = -1.0f, bx = 0.0f, by = 0.0f, bz = 0.0f;
    for (uint32_t v = 0; v < c->nV; v += 3) { const float *m = &c->skinned[v * 5]; float d = m[0] * m[0] + m[1] * m[1]; if (d > best) { best = d; bx = m[0]; by = m[1]; bz = m[2]; } }
    o[0] = x + cs * bx - sn * by; o[1] = y + sn * bx + cs * by; o[2] = z + bz;
}
static void streak_spawn(float x, float y, float z, float size) {      /* a pale glowing speck that hangs in the air for a moment: a run of them is the swipe trail */
    for (int i = 0; i < FP_MAX; i++) if (g_fp[i].life <= 0.0f) { FPart *q = &g_fp[i]; q->x = x; q->y = y; q->z = z; q->vx = q->vy = q->vz = 0.0f; q->max = q->life = 0.26f + frand() * 0.1f; q->size = size; q->k = 3; q->ph = frand() * 6.2832f; return; }
}
static int boss_fx_tips(const Char *c, float x, float y, float z, float face, int want, float out[3][3]) {      /* up to `want` separate far points (the claw tips); a weapon head is one */
    float cs = cosf(face), sn = sinf(face), bd[6] = { -1, -1, -1, -1, -1, -1 }, bp[6][3] = { { 0 } };
    uint32_t st_ = c->nV / 400 + 1;      /* a sparse sample of the body (about 400 points): scanning every vertex every frame cost ~12 ms on the Gascoigne fight */
    for (uint32_t v = 0; v < c->nV; v += st_) { const float *m = &c->skinned[v * 5]; float d = m[0] * m[0] + m[1] * m[1]; int sl = -1;
        for (int j = 0; j < 6; j++) if (bd[j] > 0.0f) { float ex = m[0] - bp[j][0], ey = m[1] - bp[j][1], ez = m[2] - bp[j][2]; if (ex * ex + ey * ey + ez * ez < 0.25f) { sl = j; break; } }
        if (sl >= 0) { if (d > bd[sl]) { bd[sl] = d; bp[sl][0] = m[0]; bp[sl][1] = m[1]; bp[sl][2] = m[2]; } continue; }
        int mn = 0; for (int j = 1; j < 6; j++) if (bd[j] < bd[mn]) mn = j;
        if (d > bd[mn]) { bd[mn] = d; bp[mn][0] = m[0]; bp[mn][1] = m[1]; bp[mn][2] = m[2]; } }
    int n = 0; for (int j = 0; j < 6 && n < want; j++) { int b = -1; for (int q = 0; q < 6; q++) if (bd[q] > 0.0f && (b < 0 || bd[q] > bd[b])) b = q; if (b < 0) break;
        out[n][0] = x + cs * bp[b][0] - sn * bp[b][1]; out[n][1] = y + sn * bp[b][0] + cs * bp[b][1]; out[n][2] = z + bp[b][2]; bd[b] = -1.0f; n++; }
    return n;
}
static void ground_impact(float x, float y, float z, float power) {      /* boss_fx: a heavy blow on the ground: a ring of dust, a spray of sparks, a flash and a shake */
    for (int q = 0; q < 8; q++) { float a_ = q * 0.7854f + frand() * 0.5f, r_ = 0.6f + frand() * 1.0f * power; smoke_puff(x + cosf(a_) * r_, y + sinf(a_) * r_, z + 0.1f, 0.9f * power); }
    for (int q = 0; q < 12; q++) spark_spawn(x + (frand() - 0.5f) * 0.8f, y + (frand() - 0.5f) * 0.8f, z + 0.15f, 0.13f);
    glow_add_c(x, y, z + 0.3f, 2.0f * power, 2); if (g_shake < 0.3f * power) g_shake = 0.3f * power;
}
static float cb_land_f(const BMove *m) {      /* cb_intro: the fraction of the leap animation where his hands hit the ground = the end of the fast downswing (the hit window's end); ux0:data/bbpsx/cb_land.txt overrides it */
    static float ov_ = -2.0f; if (ov_ < -1.0f) { ov_ = -1.0f; FILE *kf_ = fopen("ux0:data/bbpsx/cb_land.txt", "r"); if (kf_) { float v_; if (fscanf(kf_, "%f", &v_) == 1 && v_ > 0.2f && v_ < 1.0f) ov_ = v_; fclose(kf_); } }
    if (ov_ > 0.0f) return ov_;
    float f_ = (m->nwin > 0) ? m->win[0][1] - 0.03f : 0.7f; if (f_ < 0.4f) f_ = 0.4f; if (f_ > 0.97f) f_ = 0.97f; return f_;
}
