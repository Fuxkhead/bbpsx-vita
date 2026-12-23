// bosses/setup.c: boss models, phases, reset, stagger
// fill in a move from its animation: length, travel, the hit windows (frames where the hand is fastest) and the moment of the shot
static void bm_fill(BMove *m, const Char *c, int a, int fl) {
    const HAnim *an = &c->anim[a]; int nf = (int)an->nf; size_t per = (size_t)(c->nB + c->nAt) * 12;
    m->a = a; m->len = nf / an->fps; m->tx = an->tx; m->ty = an->ty; m->nwin = 0; m->shot_f = 2.0f;
    if (nf < 6) return;
    float *sr = calloc((size_t)nf, sizeof(float)), *sl = calloc((size_t)nf, sizeof(float)), *sp = calloc((size_t)nf, sizeof(float));
    for (int i = 0; i < nf - 1; i++) for (int k = 0; k < 2; k++) {
        const float *p = an->m + (size_t)i * per + (size_t)(c->nB + k) * 12, *q = an->m + (size_t)(i + 1) * per + (size_t)(c->nB + k) * 12;
        float d = sqrtf((q[3] - p[3]) * (q[3] - p[3]) + (q[7] - p[7]) * (q[7] - p[7]) + (q[11] - p[11]) * (q[11] - p[11])) * an->fps;
        if (k == 0) sr[i] = d; else sl[i] = d;
    }
    sr[nf - 1] = sr[nf - 2]; sl[nf - 1] = sl[nf - 2];
    int human = c->hand >= 0;
    float mx = 0.0f;
    for (int i = 0; i < nf; i++) {
        float a0 = human ? sr[i] : (sr[i] > sl[i] ? sr[i] : sl[i]), a1 = i > 0 ? (human ? sr[i - 1] : (sr[i - 1] > sl[i - 1] ? sr[i - 1] : sl[i - 1])) : a0, a2 = i < nf - 1 ? (human ? sr[i + 1] : (sr[i + 1] > sl[i + 1] ? sr[i + 1] : sl[i + 1])) : a0;
        sp[i] = (a0 + a1 + a2) / 3.0f; if (sp[i] > mx) mx = sp[i];
    }
    if (!(fl & BF_PURE)) {
        float thr = mx * 0.5f; if (thr < 2.0f) thr = 2.0f;
        float W[8][2]; int nw = 0, run = -1;
        for (int i = 0; i <= nf; i++) {
            int act = i < nf && sp[i] > thr;
            if (act && run < 0) run = i;
            if (!act && run >= 0) {
                int e = i - 1;
                if (nw > 0 && run - (int)W[nw - 1][1] <= 3) W[nw - 1][1] = (float)e;
                else if (nw < 8) { W[nw][0] = (float)run; W[nw][1] = (float)e; nw++; }
                run = -1;
            }
        }
        for (int i = 0; i < nw && m->nwin < 4; i++) {
            if (W[i][1] - W[i][0] < 1.0f && nw > 1) continue;
            m->win[m->nwin][0] = W[i][0] / nf - 0.01f; m->win[m->nwin][1] = (W[i][1] + 1.0f) / nf + 0.03f; m->nwin++;
        }
        if (m->nwin == 0) { m->win[0][0] = 0.35f; m->win[0][1] = 0.65f; m->nwin = 1; }
    }
    if (fl & BF_SHOOT) {                                                    // the shot goes off when the left arm is stretched furthest forward (just before the recoil)
        float lo = (fl & BF_PURE) ? 0.1f : 0.2f, best = -1e9f; int bi = (int)(nf * 0.4f);
        for (int i = (int)(lo * nf); i < (int)(nf * 0.8f); i++) { float xf = an->m[(size_t)i * per + (size_t)(c->nB + 1) * 12 + 3]; if (xf > best) { best = xf; bi = i; } }
        m->shot_f = (bi + 0.5f) / nf;
    }
    free(sr); free(sl); free(sp);
}
static void bphase_build(BPhase *P, const BDef *D) {
    P->n = 0;
    for (int i = 0; D[i].name && P->n < 16; i++) {
        int a = cpick(P->c, D[i].name); if (a < 0) continue;
        BMove *m = &P->m[P->n]; memset(m, 0, sizeof *m);
        m->fl = D[i].fl; m->dmin = D[i].dmin; m->dmax = D[i].dmax; m->w = D[i].w; m->dmg = D[i].dmg;
        m->dmg *= (m->dmg < 30.0f ? 1.05f : 1.025f) * BOSS_DMG_UP;                      // small attacks +5%, bigger ones +2.5%
        bm_fill(m, P->c, a, D[i].fl);
        m->wa = P->c->nWA ? cwpick(P->c, D[i].name) : -1;                  // the axe's own animation for this move (e.g. AnimAxeGas_2HSlam)
        P->n++;
    }
}
// foot-strike times of a run cycle: the two feet are the two bones that carry the lowest vertices; each strike is when that foot is lowest
static void bphase_strikes(BPhase *P) {
    P->nstr = 0; P->runlen = 0.0f;
    const Char *c = P->c; if (P->run < 0 || !c->nV) return;
    const HAnim *an = &c->anim[P->run]; if (an->nf < 4) return;
    float zmin = 1e9f; for (uint32_t v = 0; v < c->nV; v++) if (c->rest[v * 5 + 2] < zmin) zmin = c->rest[v * 5 + 2];
    int cnt[256]; memset(cnt, 0, sizeof cnt);
    for (uint32_t v = 0; v < c->nV; v++) if (c->rest[v * 5 + 2] < zmin + 0.10f) cnt[c->vb[v * 4] & 255]++;
    int b1 = -1, b2 = -1; for (int i = 0; i < 256; i++) if (cnt[i] > 0 && (b1 < 0 || cnt[i] > cnt[b1])) b1 = i;
    for (int i = 0; i < 256; i++) if (cnt[i] > 0 && i != b1 && (b2 < 0 || cnt[i] > cnt[b2])) b2 = i;
    if (b1 < 0 || b2 < 0) return;
    size_t per = (size_t)(c->nB + c->nAt) * 12; float len = an->nf / an->fps; P->runlen = len;
    int bs[2] = { b1, b2 };
    for (int g = 0; g < 2; g++) {
        float best = 1e9f; int bf = 0;
        for (uint32_t f = 0; f < an->nf; f++) {
            float sum = 0.0f; int n = 0;
            for (uint32_t v = 0; v < c->nV; v++) {
                if ((c->vb[v * 4] & 255) != bs[g] || c->rest[v * 5 + 2] >= zmin + 0.10f) continue;
                const float *m0 = an->m + f * per + (size_t)c->vb[v * 4] * 12, *r = &c->rest[v * 5];
                sum += m0[8] * r[0] + m0[9] * r[1] + m0[10] * r[2] + m0[11]; n++;
            }
            if (n && sum / n < best) { best = sum / n; bf = (int)f; }
        }
        P->str[P->nstr++] = (bf + 0.5f) / an->fps;
    }
}
// call after PROTO[3].ch (gas.bin) and GASB (gasbeast.bin) are loaded
static void boss_init(void) {
    Char *Hm = &PROTO[3].ch, *Bm = &GASB;
    Hm->scale = 1.1f; Bm->scale = 1.1f;
    memset(BPH, 0, sizeof BPH);
    for (int p = 0; p < 3; p++) {
        BPhase *P = &BPH[p]; P->c = p == 2 ? Bm : Hm;
        P->idle = cpick(P->c, p == 0 ? "Idle1H" : (p == 1 ? "Idle2H" : "Idle")); P->run = cpick(P->c, p == 0 ? "Run1H" : (p == 1 ? "Run2H" : "Run"));
        static const char *hn[5] = { "HurtF1", "HurtF2", "HurtL", "HurtR", "HurtB" };
        if (p < 2) for (int k = 0; k < 5; k++) { int a = cpick(P->c, hn[k]); if (a >= 0) P->hurt[P->nhurt++] = a; }
        P->counter = cpick(P->c, "Countered"); P->mbox = cpick(P->c, p == 2 ? "MusicBoxStagger" : "1HMusicBoxStagger"); P->visc = cpick(P->c, p == 2 ? "Visceraled" : "1HVisceraled");
        P->trans = p == 0 ? cpick(P->c, "2HTransform") : (p == 1 ? cpick(P->c, "Transform") : -1);
        P->trans2 = p == 1 ? cpick(Bm, "Transform") : -1;
        P->death = p == 2 ? cpick(P->c, "Death") : -1;
        P->w_closed = cwpick(P->c, "IdleUnTrans"); P->w_open = cwpick(P->c, "IdleTrans"); P->w_unfold = cwpick(P->c, "2HTransForm");
        P->runv = (P->run >= 0 ? anim_speed(P->c, P->run, p == 2 ? 6.0f : 4.5f) : 4.5f) * 1.12f;
        if (p == 2) { P->bod = 1.1f; P->hrad = 0.8f; P->zlo = 0.0f; P->zhi = 2.3f; P->cz = 1.4f; } else { P->bod = 0.9f; P->hrad = 0.55f; P->zlo = 0.0f; P->zhi = 2.0f; P->cz = 1.3f; }
        bphase_build(P, p == 0 ? BD0 : (p == 1 ? BD1 : BD2)); bphase_strikes(P);
    }
    boss_ok = BPH[0].idle >= 0 && BPH[0].run >= 0 && BPH[0].n > 0 && BPH[1].n > 0 && BPH[2].idle >= 0 && BPH[2].n > 0;
    { char t[120]; snprintf(t, sizeof t, "boss moves %d/%d/%d, ok=%d", BPH[0].n, BPH[1].n, BPH[2].n, boss_ok); maplog("%s%s", t, ""); }
    Enemy *E = &PROTO[3]; E->type = 4; E->hp_max = BOSS_HP; E->aggro = BOSS_TRIGGER; E->reach = 2.5f; E->dmg = 0.0f; E->stop = 1.6f; E->atk_rate = 1.0f; E->loco_rate = 1.0f; E->yaw_off = 0.0f; E->cfg_always_run = 1;
    E->cz = 1.3f; E->bod = 0.9f; E->hrad = 0.55f; E->zlo = 0.0f; E->zhi = 2.0f;
}
static int g_amyg_on;      // (defined again further down: one tentative definition)
static float moon_scale(void) { static float v_ = -1.0f; if (v_ < 0.0f) { v_ = 1.65f; FILE *f_ = fopen("ux0:data/bbpsx/moon_scale.txt", "r"); if (f_) { float t_; if (fscanf(f_, "%f", &t_) == 1 && t_ >= 0.5f && t_ <= 4.0f) v_ = t_; fclose(f_); } } return v_; }      /* moon_scale: how big the Moon Presence is next to you, as in the guide video (moon_scale.txt = one number overrides, 1.0 is the size the model file has) */
static void cb_init(void) {
    Char *C = cb_char(); C->scale = moon_map() && g_moon_have ? moon_scale() : 1.0f;
    Enemy *E = &PROTO[3];
    if (E->type != 4) { E->type = 4; E->hp_max = CB_HP; E->aggro = BOSS_TRIGGER; E->reach = 2.5f; E->dmg = 0.0f; E->stop = 1.6f; E->atk_rate = 1.0f; E->loco_rate = 1.0f; E->yaw_off = 0.0f; E->cfg_always_run = 1; E->cz = 1.8f; E->bod = 1.4f; E->hrad = 1.0f; E->zlo = 0.0f; E->zhi = 3.2f; }
    BPhase *P = &BPH[3]; memset(P, 0, sizeof *P); P->c = C;
    P->idle = cpick(C, "Idle"); P->run = cpick(C, "WalkFast");
    static const char *hn[5] = { "ArmLDmg1", "ArmRDmg1", "HeadDmg1", "LegDmgL", "LegDmgR" };
    for (int k = 0; k < 5; k++) { int a = cpick(C, hn[k]); if (a >= 0) P->hurt[P->nhurt++] = a; }
    P->counter = cpick(C, "CounteredStart"); P->visc = cpick(C, "Visceral"); P->death = cpick(C, "Death");
    P->trans = P->trans2 = -1; P->w_closed = P->w_open = P->w_unfold = -1;
    P->runv = (P->run >= 0 ? anim_speed(C, P->run, 5.0f) : 5.0f) * (moon_map() ? 1.3f : 1.1f);
    P->bod = 1.4f; P->hrad = 1.0f; P->zlo = 0.0f; P->zhi = 3.2f; P->cz = 1.8f;
    if (g_amyg_on) { P->bod = 2.0f; P->hrad = 1.5f; P->zhi = 3.8f; if (moon_map()) { P->bod = 2.2f; P->hrad = 1.5f; P->zhi = 4.8f; P->cz = 2.2f; }      /* he is turned to lie forward over the water now: long and low, with the tails trailing behind */ }      // amyg_body: the Amygdala's body is about 4 m across (the Cleric Beast's boxes were far too small for it)
    if (rl_map() && g_rom_have) { P->bod = 3.2f; P->hrad = 2.8f; P->zhi = 5.4f; P->cz = 2.4f; P->runv = 0.9f; }      /* rom_fight: she is 10 m long and barely crawls */
    bphase_build(P, (rl_map() && g_rom_have) ? BDR : (moon_map() && g_moon_have ? BDM : (cpick(C, "RearUpSlam") >= 0 ? BDA : BD3))); bphase_strikes(P); if (rom_map() && !moon_map() && !rl_map() && g_amyg_on) { if (!g_amg_arms) P->trans = cpick(C, "ArmTear"); else for (int k_ = 0; k_ < P->n; k_++) if (!(P->m[k_].fl & (BF_BEAM | BF_RETREAT | BF_SHOOT))) { P->m[k_].dmax *= 1.3f; P->m[k_].dmg *= 1.2f; } }      /* arm_tear: the animation that tears them off; afterwards his blows reach further and hit harder */
    if (moon_map() && g_moon_have) { float ms_ = moon_scale(); P->trans = cpick(C, "Scream1"); P->bod *= ms_; P->hrad *= ms_; P->zhi *= ms_; P->cz *= ms_; for (int k_ = 0; k_ < P->n; k_++) { P->m[k_].dmax *= ms_; if (!(P->m[k_].fl & BF_GAP)) P->m[k_].dmin *= ms_; } }      /* moon_arena: the roar that changes his form */
    {   // lock-on points: the head (the bone carrying the highest vertices) and the two legs (the bones carrying the lowest)
        float zmin = 1e9f, zmax = -1e9f; for (uint32_t v = 0; v < C->nV; v++) { float z = C->rest[v * 5 + 2]; if (z < zmin) zmin = z; if (z > zmax) zmax = z; }
        int cnt[256], cl[256]; memset(cnt, 0, sizeof cnt); memset(cl, 0, sizeof cl);
        float hs[3] = { 0, 0, 0 }; int hb = -1;
        for (uint32_t v = 0; v < C->nV; v++) if (C->rest[v * 5 + 2] > zmax - 0.2f * (zmax - zmin)) cnt[C->vb[v * 4] & 255]++;
        for (int i = 0; i < 256; i++) if (cnt[i] > 0 && (hb < 0 || cnt[i] > cnt[hb])) hb = i;
        memset(cnt, 0, sizeof cnt);
        for (uint32_t v = 0; v < C->nV; v++) if (C->rest[v * 5 + 2] < zmin + 0.12f) cnt[C->vb[v * 4] & 255]++;
        int b1 = -1, b2 = -1; for (int i = 0; i < 256; i++) if (cnt[i] > 0 && (b1 < 0 || cnt[i] > cnt[b1])) b1 = i;
        for (int i = 0; i < 256; i++) if (cnt[i] > 0 && i != b1 && (b2 < 0 || cnt[i] > cnt[b2])) b2 = i;
        int bs[3] = { hb, b1, b2 };
        for (int g = 0; g < 3; g++) {
            g_cb_lpb[g] = -1; if (bs[g] < 0) continue;
            double sx = 0, sy = 0, sz = 0; int n = 0;
            for (uint32_t v = 0; v < C->nV; v++) {
                if ((C->vb[v * 4] & 255) != bs[g]) continue;
                float z = C->rest[v * 5 + 2]; if (g == 0 ? z < zmax - 0.2f * (zmax - zmin) : z > zmin + 0.5f) continue;      // the head's top vertices / the foot's lowest
                sx += C->rest[v * 5]; sy += C->rest[v * 5 + 1]; sz += z; n++;
            }
            if (n) { g_cb_lpb[g] = bs[g]; g_cb_lpr[g][0] = (float)(sx / n); g_cb_lpr[g][1] = (float)(sy / n); g_cb_lpr[g][2] = (float)(sz / n) + (g ? 0.7f : 0.0f); }      // the leg points sit a little above the foot
        }
        if (g_cb_lpb[1] >= 0 && g_cb_lpb[2] >= 0 && g_cb_lpr[1][1] > g_cb_lpr[2][1]) { int tb = g_cb_lpb[1]; g_cb_lpb[1] = g_cb_lpb[2]; g_cb_lpb[2] = tb; for (int k = 0; k < 3; k++) { float t = g_cb_lpr[1][k]; g_cb_lpr[1][k] = g_cb_lpr[2][k]; g_cb_lpr[2][k] = t; } }      // [1] = the left leg (-y), [2] = the right
    }
    { char t[160]; snprintf(t, sizeof t, "cleric lock points: head bone %d, legs %d / %d", g_cb_lpb[0], g_cb_lpb[1], g_cb_lpb[2]); maplog("%s%s", t, ""); }
    cb_ok = P->idle >= 0 && P->run >= 0 && P->n > 0;
    { char t[140]; snprintf(t, sizeof t, "cleric beast: %d moves, idle %d walk %d death %d visc %d, ok=%d", P->n, P->idle, P->run, P->death, P->visc, cb_ok); maplog("%s%s", t, ""); }
}
static void gb_init(void) {      // gilbert_boss: phases 4 (table) and 5 (free) from gilb.bin
    Char *C = &GILC; C->scale = 1.2f;      // the map scales his mesh 1.2
    Enemy *E = &PROTO[3];
    if (E->type != 4) { E->type = 4; E->hp_max = GB_HP; E->aggro = BOSS_TRIGGER; E->reach = 2.5f; E->dmg = 0.0f; E->stop = 1.6f; E->atk_rate = 1.0f; E->loco_rate = 1.0f; E->yaw_off = 0.0f; E->cfg_always_run = 1; E->cz = 1.3f; E->bod = 1.0f; E->hrad = 0.7f; E->zlo = 0.0f; E->zhi = 2.2f; }
    for (int ph = 4; ph <= 5; ph++) {
        BPhase *P = &BPH[ph]; memset(P, 0, sizeof *P); P->c = C;
        P->idle = cpick(C, ph == 4 ? "TableIdle1" : "FreeIdle"); P->run = ph == 4 ? P->idle : cpick(C, "FreeWalk");
        static const char *th[4] = { "Table1HurtF1", "Table1HurtF2", "Table1HurtL1", "Table1HurtR1" }, *fh[4] = { "FreeHurt1", "FreeHurt2", "FreeHurtB1", "FreeHurtB2" };
        for (int k = 0; k < 4; k++) { int a = cpick(C, ph == 4 ? th[k] : fh[k]); if (a >= 0) P->hurt[P->nhurt++] = a; }
        P->counter = cpick(C, "Countered"); P->visc = cpick(C, "Visceraled"); P->death = cpick(C, "Death"); P->mbox = -1;
        P->trans = ph == 4 ? (cpick(C, "TableBreakFree") >= 0 ? cpick(C, "TableBreakFree") : cpick(C, "TableBreakFree2")) : -1; P->trans2 = -1; P->w_closed = P->w_open = P->w_unfold = -1;
        P->runv = ph == 4 ? 0.0f : (P->run >= 0 ? anim_speed(C, P->run, 3.2f) : 3.2f) * 1.15f;
        P->bod = 1.0f; P->hrad = 0.7f; P->zlo = 0.0f; P->zhi = 2.2f; P->cz = 1.3f;
        bphase_build(P, ph == 4 ? BD4 : BD5); if (ph == 5) bphase_strikes(P);
    }
    BPH[5].trans = cpick(C, "FreeDmgThreshHeal"); g_gb_gfail = cpick(C, "GrabHunterFail"); g_gb_bfa[0] = cpick(C, "TableBreakFreeAtkL"); g_gb_bfa[1] = cpick(C, "TableBreakFreeAtkR");      // gilbert_mech
    { char t[300] = "gilbert anims:"; for (uint32_t i = 0; i < C->nA; i++) { const char *n = C->anim[i].name, *u = strrchr(n, '_'); if (u) n = u + 1; size_t l = strlen(t); if (l + strlen(n) + 8 > sizeof t) { maplog("%s%s", t, ""); strcpy(t, "gilbert anims:"); l = strlen(t); } snprintf(t + l, sizeof t - l, " %u=%s", (unsigned)i, n); } maplog("%s%s", t, ""); }      // gb_names: every animation, so the step ones can be wired
    gb_ok = BPH[4].idle >= 0 && BPH[4].n > 0 && BPH[5].idle >= 0 && BPH[5].run >= 0 && BPH[5].n > 0;
    { char t[200]; snprintf(t, sizeof t, "gilbert: table moves %d (idle %d), free moves %d (idle %d walk %d), break-free %d, death %d, ok=%d", BPH[4].n, BPH[4].idle, BPH[5].n, BPH[5].idle, BPH[5].run, BPH[4].trans, BPH[5].death, gb_ok); maplog("%s%s", t, ""); }
}
static int g_sab_board = 0, g_yh0_board = 0, g_yh8_torch = -1;      /* sabre_board: the yh_board.bin sabre men carry the board man's broken board in their empty left hand; the black-coated sabre men (enemy.bin) carry his torch there instead (g_yh0_torch: the torch's section, for its flame) */
static int yh_add_part(int kind) {      /* H is the model being loaded. kind 0: the board (T_WoodBroken, held in yh_shield.bin's right hand: mirrored across y = 0 into the left); kind 1: the torch (yh_shield.bin's left-hand torch parts, already on that side). Returns the first added section (-1: nothing added) */
    FILE *f = fopen("ux0:data/bbpsx/yh_shield.bin", "rb"); if (!f) f = fopen("app0:yh_shield.bin", "rb"); if (!f) return -1;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET); uint8_t *d = malloc(sz > 0 ? sz : 1); if (!d || fread(d, 1, sz, f) != (size_t)sz) { fclose(f); free(d); return -1; } fclose(f);
    if (sz < 32 || memcmp(d, "BBH", 3)) { free(d); return -1; }
    uint32_t nV, nI, nS, nT; memcpy(&nV, d + 4, 4); memcpy(&nI, d + 8, 4); memcpy(&nS, d + 24, 4); memcpy(&nT, d + 28, 4);
    size_t p = 32; int want[32]; size_t tpx[32]; uint16_t tw[32], th[32]; int ntw = 0;
    for (uint32_t i = 0; i < nT && p < (size_t)sz; i++) { uint8_t l = d[p++]; char nm[64]; size_t ln = l < 63 ? l : 63; memcpy(nm, d + p, ln); nm[ln] = 0; p += l; uint16_t w, h; memcpy(&w, d + p, 2); memcpy(&h, d + p + 2, 2); p += 4;
        if (i < 32) { want[i] = kind == 0 ? ci_has(nm, "woodbroken") : ci_has(nm, "torch"); tpx[i] = p; tw[i] = w; th[i] = h; if (want[i]) ntw++; } p += (size_t)w * h * 4; }
    if (!ntw || nT > 32 || p + 12 * (size_t)nS + 24 * (size_t)nV + 2 * (size_t)nI > (size_t)sz) { free(d); maplog("yh part: nothing to take from yh_shield.bin%s%s", "", ""); return -1; }
    size_t sp = p, vp = sp + 12 * (size_t)nS, ip = vp + 24 * (size_t)nV;
    int32_t *map = malloc((size_t)nV * sizeof(int32_t)); if (!map) { free(d); return -1; } for (uint32_t v = 0; v < nV; v++) map[v] = -1;
    uint32_t nn = 0, ni = 0; int nsel = 0;
    for (uint32_t i = 0; i < nS; i++) { uint32_t a_, b_; uint16_t t_, fl_; memcpy(&a_, d + sp + i * 12, 4); memcpy(&b_, d + sp + i * 12 + 4, 4); memcpy(&t_, d + sp + i * 12 + 8, 2); memcpy(&fl_, d + sp + i * 12 + 10, 2);
        if (t_ >= nT || !want[t_] || (kind == 1 && fl_ != 2) || (kind == 0 && fl_ != 0)) continue; nsel++; ni += b_ - b_ % 3;
        for (uint32_t k = 0; k < b_; k++) { uint16_t x; memcpy(&x, d + ip + (size_t)(a_ + k) * 2, 2); if (x < nV && map[x] < 0) map[x] = (int32_t)nn++; } }
    if (!nsel || H.nV + nn > 65000) { free(map); free(d); return -1; }
    int lb_ = -1; { int cnt_[256]; memset(cnt_, 0, sizeof cnt_); for (uint32_t v = 0; v < H.nV; v++) { const float *q = H.rest + (size_t)v * 5; float dx = q[0] + 0.045f, dy = q[1] + 0.426f, dz = q[2] - 0.961f; if (dx * dx + dy * dy + dz * dz < 0.15f * 0.15f) cnt_[H.vb[v * 4]]++; } int bc_ = 0; for (int b = 0; b < 256; b++) if (cnt_[b] > bc_) { bc_ = cnt_[b]; lb_ = b; } }      /* the left hand: the bone most of the model's vertices around the Yharnamites' left hand hang on (bone 5 in the yh_ models) */
    if (lb_ < 0) { free(map); free(d); maplog("yh part: no left hand found where the Yharnamites' is%s%s", "", ""); return -1; }
    uint32_t v0 = H.nV, i0 = H.nI, s0 = H.nS; int tmap[32]; for (int i = 0; i < 32; i++) tmap[i] = -1;
    for (uint32_t i = 0; i < nT && i < 32; i++) if (want[i]) { tmap[i] = (int)H.nT; H.tex = realloc(H.tex, (size_t)(H.nT + 1) * sizeof(GLuint)); glGenTextures(1, H.tex + H.nT); tex_upload(H.tex[H.nT], tw[i], th[i], d + tpx[i]); H.nT++; }
    H.rest = realloc(H.rest, (size_t)(v0 + nn) * 5 * sizeof(float)); H.vb = realloc(H.vb, (size_t)(v0 + nn) * 4);
    for (uint32_t v = 0; v < nV; v++) if (map[v] >= 0) { float q[5]; memcpy(q, d + vp + (size_t)v * 24, 20); if (kind == 0) q[1] = -q[1]; uint32_t o = v0 + (uint32_t)map[v]; memcpy(H.rest + (size_t)o * 5, q, 20); H.vb[o * 4] = (uint8_t)lb_; H.vb[o * 4 + 1] = (uint8_t)lb_; H.vb[o * 4 + 2] = 255; H.vb[o * 4 + 3] = 0; }      /* (the board is mirrored to the left: y turned round) */
    H.idx = realloc(H.idx, (size_t)(i0 + ni) * 2); H.sec = realloc(H.sec, (size_t)(H.nS + nsel) * sizeof(HSection));
    uint32_t w_ = i0; int big = -1; uint32_t bigc = 0;
    for (uint32_t i = 0; i < nS; i++) { uint32_t a_, b_; uint16_t t_, fl_; memcpy(&a_, d + sp + i * 12, 4); memcpy(&b_, d + sp + i * 12 + 4, 4); memcpy(&t_, d + sp + i * 12 + 8, 2); memcpy(&fl_, d + sp + i * 12 + 10, 2);
        if (t_ >= nT || !want[t_] || (kind == 1 && fl_ != 2) || (kind == 0 && fl_ != 0)) continue;
        uint32_t st = w_;
        for (uint32_t k = 0; k + 2 < b_; k += 3) { uint16_t x0, x1, x2; memcpy(&x0, d + ip + (size_t)(a_ + k) * 2, 2); memcpy(&x1, d + ip + (size_t)(a_ + k + 1) * 2, 2); memcpy(&x2, d + ip + (size_t)(a_ + k + 2) * 2, 2);
            H.idx[w_++] = (uint16_t)(v0 + map[x0]); if (kind == 0) { H.idx[w_++] = (uint16_t)(v0 + map[x2]); H.idx[w_++] = (uint16_t)(v0 + map[x1]); } else { H.idx[w_++] = (uint16_t)(v0 + map[x1]); H.idx[w_++] = (uint16_t)(v0 + map[x2]); } }      /* (a mirror turns triangles inside out: two corners swapped back) */
        H.sec[H.nS].start = st; H.sec[H.nS].count = w_ - st; H.sec[H.nS].tex = (uint16_t)tmap[t_]; H.sec[H.nS].flag = 0;      /* (flag 0: always drawn, not only while "firing" like a pistol) */
        if (w_ - st > bigc) { bigc = w_ - st; big = (int)H.nS; } H.nS++; }
    H.nV += nn; H.nI = w_;
    free(H.skinned); H.skinned = malloc((size_t)H.nV * 5 * sizeof(float)); if (H.skinned) memcpy(H.skinned, H.rest, (size_t)H.nV * 5 * sizeof(float));
    free(map); free(d);
    { char t_[140]; snprintf(t_, sizeof t_, "yh part: %s, %u vertices, %d parts in the left hand (bone %d)", kind == 0 ? "board" : "torch", (unsigned)nn, nsel, lb_); maplog("%s%s", t_, ""); }
    return kind == 1 ? big : (int)s0;
}
static void gh_cane_hide(void) {      /* gh_cane: gehr.bin is the old Gehrman's own model, cane and all: a section that hangs almost entirely on one hand bone (and is not his weapon or pistol) is his cane, and is taken off for the fight. gh_hide.txt: section numbers to hide instead (one per line); gh_keepcane.txt: hide nothing */
    Char *C = &GEHC; if (!C->ok || !C->vb || fopen_exists("ux0:data/bbpsx/gh_keepcane.txt")) return;
    int hl = -1; for (uint32_t i = 0; i < C->nS; i++) if (C->sec[i].flag == 2 && C->sec[i].count) { hl = C->vb[C->idx[C->sec[i].start] * 4]; break; }
    int hr = C->wbone >= 0 ? C->wbone : C->hand, hid = 0;
    for (uint32_t i = 0; i < C->nS; i++) { const HSection *S = &C->sec[i]; int nh = 0, nt = 0, b0 = S->count ? C->vb[C->idx[S->start] * 4] : -1;
        for (uint32_t k = 0; k < S->count; k++) { int b = C->vb[C->idx[S->start + k] * 4]; nt++; if (b == hl || b == hr) nh++; }
        char t_[140]; snprintf(t_, sizeof t_, "gehr section %u: flag %u, %u indices, tex %u, first bone %d, %d%% on a hand bone", (unsigned)i, (unsigned)S->flag, (unsigned)S->count, (unsigned)S->tex, b0, nt ? nh * 100 / nt : 0); maplog("%s%s", t_, ""); }
    FILE *f = fopen("ux0:data/bbpsx/gh_hide.txt", "r");
    if (f) { int v; while (fscanf(f, "%d", &v) == 1) if (v >= 0 && v < (int)C->nS) { C->sec[v].flag = 99; hid++; } fclose(f); maplog("gehrman: sections hidden from gh_hide.txt%s%s", "", ""); return; }
    for (uint32_t i = 0; i < C->nS; i++) { HSection *S = &C->sec[i]; if (S->flag != 0 || S->count < 24) continue; int nh = 0, wp_ = 0; for (uint32_t k = 0; k < S->count; k++) { uint32_t vv_ = C->idx[S->start + k]; int b = C->vb[vv_ * 4]; if (C->vb[vv_ * 4 + 3] != 0) wp_ = 1; if (b == hl || b == hr) nh++; } if (wp_) continue;      /* (his Burial Blade is marked per vertex, not per part: those parts are skipped) */
        float mn_[3] = { 1e9f, 1e9f, 1e9f }, mx_[3] = { -1e9f, -1e9f, -1e9f }; if (C->rest) for (uint32_t k = 0; k < S->count; k++) { const float *q = C->rest + (size_t)C->idx[S->start + k] * 5; for (int a = 0; a < 3; a++) { if (q[a] < mn_[a]) mn_[a] = q[a]; if (q[a] > mx_[a]) mx_[a] = q[a]; } }
        float ext_ = fmaxf(mx_[0] - mn_[0], fmaxf(mx_[1] - mn_[1], mx_[2] - mn_[2])) * (C->scale > 0.0f ? C->scale : 1.0f);      /* (a cane is long; a glove or a hand is not) */
        if (nh * 100 >= (int)S->count * 85 && ext_ > 0.45f) { S->flag = 99; hid++; char t_[80]; snprintf(t_, sizeof t_, "gehrman: cane section %u taken off", (unsigned)i); maplog("%s%s", t_, ""); } }
    if (hid) return;
    /* gh_cane_mesh: no separate part: the cane is part of his body mesh. Pose him once (first frame of his first animation) and take off the triangles whose corners all hang on a hand bone and lie more than 25 cm from it (a hand reaches about 20 cm; a cane about 90) */
    if (!C->skinned || !C->pose || C->nA == 0) { maplog("gehrman: no cane section found, and no pose to look for it in the mesh%s%s", "", ""); return; }
    Char *sv_ = CUR; CUR = C; hunter_pose(0, 0.0f, -1, 0.0f, 0.0f); hunter_skin(); CUR = sv_;
    uint8_t *cane_ = calloc(C->nV ? C->nV : 1, 1); if (!cane_) return; int ncv_ = 0;
    for (uint32_t v = 0; v < C->nV; v++) { int b = C->vb[v * 4]; if (C->vb[v * 4 + 3] != 0 || C->vb[v * 4 + 2] < 200 || (b != hl && b != hr) || b < 0 || b >= (int)C->nB) continue;
        const float *m = C->pose + (size_t)b * 12, *q = C->skinned + (size_t)v * 5; float dx = q[0] - m[3], dy = q[1] - m[7], dz = q[2] - m[11];
        if (dx * dx + dy * dy + dz * dz > 0.25f * 0.25f) { cane_[v] = 1; ncv_++; } }
    int ntri_ = 0;
    if (ncv_ >= 8) for (uint32_t i = 0; i < C->nS; i++) { HSection *S = &C->sec[i]; if (S->flag == 1 || S->flag == 2) continue;
        for (uint32_t k = 0; k + 2 < S->count; k += 3) { uint16_t *t = C->idx + S->start + k; if (cane_[t[0]] && cane_[t[1]] && cane_[t[2]]) { t[1] = t[0]; t[2] = t[0]; ntri_++; } } }      /* (a triangle with three equal corners draws nothing) */
    free(cane_);
    { char t_[140]; snprintf(t_, sizeof t_, "gehrman: cane in the mesh: %d vertices far out on a hand bone (hands %d / %d), %d triangles taken off", ncv_, hl, hr, ntri_); maplog("%s%s", t_, ""); }
}
static void gh_init(void) {      // gehrman_boss: his model must carry the same animations in the same order as Gascoigne's hunter (phases 0 / 1 of the table are reused)
    Char *C = &GEHC; C->scale = 1.1f;
    int same = boss_ok && cpick(C, "Idle1H") == BPH[0].idle && cpick(C, "Run1H") == BPH[0].run && cpick(C, "Idle2H") == BPH[1].idle && cpick(C, "Run2H") == BPH[1].run && cpick(C, "2HTransform") == BPH[0].trans && cpick(C, "Countered") == BPH[0].counter
        && ((cwpick(C, "IdleUnTrans") == BPH[0].w_closed && cwpick(C, "IdleTrans") == BPH[0].w_open && cwpick(C, "2HTransForm") == BPH[0].w_unfold) || (cwpick(C, "open") >= 0 && cwpick(C, "IdleUnTrans") < 0));      // gh_spear: or he carries the blood spear (its own animation names)
    g_gh_spear = same && cwpick(C, "open") >= 0 && cwpick(C, "IdleUnTrans") < 0;
    if (g_gh_spear) { int o_ = cwpick(C, "open"); const WAnim *w_ = &C->wanim[o_]; uint32_t fr_[3] = { 0, w_->nf / 2, w_->nf - 1 }; for (int q_ = 0; q_ < 3; q_++) { const float *m_ = w_->m + (size_t)fr_[q_] * 18; char t_[220]; snprintf(t_, sizeof t_, "spear open f%u/%u fps %.1f: %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f", (unsigned)fr_[q_], (unsigned)w_->nf, w_->fps, m_[0], m_[1], m_[2], m_[3], m_[4], m_[5], m_[6], m_[7], m_[8], m_[9], m_[10], m_[11]); maplog("%s%s", t_, ""); } }      // spear_log: the blade matrix at the start / middle / end of the open animation
    if (g_gh_spear) { int o2_ = cwpick(C, "open"); if (o2_ >= 0 && strstr(C->wanim[o2_].name, "Burial")) g_gh_half = 1.0f; }      // the Burial Blade (make_scythe.py) opens all the way into the scythe
    { FILE *f_ = fopen("ux0:data/bbpsx/gh_grip.txt", "r"); if (f_) { float a_, b_, c_; int n_ = fscanf(f_, "%f %f %f", &a_, &b_, &c_); if (n_ >= 1) g_gh_grip = a_; if (n_ >= 2) g_tip_off = b_; if (n_ >= 3) g_sw_pitch = c_; fclose(f_); } }      /* gh_grip.txt: "grip_cm tip_turn_deg" (cm the hand sits up the haft toward the blade in sword mode; extra turn of the blade in a swing) */
    { FILE *f_ = fopen("ux0:data/bbpsx/gh_half.txt", "r"); if (f_) { float v_; if (fscanf(f_, "%f", &v_) == 1 && v_ >= 0.0f && v_ <= 1.0f) { g_gh_half = v_; if (fscanf(f_, "%f %f %f", &g_gh_boff[0], &g_gh_boff[1], &g_gh_boff[2]) == 3) fscanf(f_, "%f %f %f %f %f %f", &g_wadj[0], &g_wadj[1], &g_wadj[2], &g_wadj[3], &g_wadj[4], &g_wadj[5]); } fclose(f_); if (!file_exists_("ux0:data/bbpsx/gh_keepadj.txt")) { for (int i_ = 0; i_ < 3; i_++) g_gh_boff[i_] = 0.0f; for (int i_ = 0; i_ < 6; i_++) g_wadj[i_] = 0.0f; maplog("gh_half.txt: its old spear offsets are ignored (the scythe is placed by the grip fix); gh_keepadj.txt brings them back%s%s", "", ""); } } }      // gh_half.txt: how far the spear unfolds, 0..1
    if (same && BPH[1].death < 0 && BPH[1].visc >= 0) BPH[1].death = BPH[1].visc;      // he has no death of his own: he goes down like a visceraled man
    gh_ok = same;
    maplog("build: gehrman sword diagnostics v2%s%s", "", "");
    maplog("build: 2026-11-27p the courtyard's texture swaps and creatures are built in, the EDITORS page is hidden again; 2026-11-27o the EDITORS page is back (to redo the courtyard's texture swaps); 2026-11-27n the chapel's door to the courtyard stands open; the EDITORS page is hidden again; 2026-11-27m OBJECT EDITOR and ENEMY PLACER on the EDITORS page (objedit_<map>.txt / enemies_<map>.txt, bakeable); 2026-11-27l the courtyard's 4 panels (with the one over the chapel doorway) and the chapel's are built in; 2026-11-27j the courtyard's chapel doors stand open; 2026-11-27i the Dream's floor lanterns can stand in the courtyard too (floorlamps_<map>.txt); 2026-11-27h the System menu has an EDITORS page again (map / texture editor, panel editor, door tints); 2026-11-27g fixes the crash when Henryk and Eileen fight (their charged blow, blood vial and blunderbuss moves were looked up in the Hunter\'s animations instead of their own); 2026-11-27f the Oedon Chapel door opposite the stairs opens onto a Cathedral Ward courtyard (level_cw_courtyard.bin from make_cw_courtyard.py); 2026-11-27e the Hunter's Dream intro camera no longer dips through the ground; 2026-11-27d the blood moon sky: indigo clouds with blue-lavender highlights, magenta low down (a colour map of the sky picture); 2026-11-27c the blood moon sky keeps its blues and highlights (the purple tint mostly on the dark parts); 2026-11-27b the torch description no longer mentions the L1 swing; 2026-11-27a L1 with the torch: a slow torch swing (HunterTrch_Atk1) that burns and drives beasts back; 2026-11-26z the torch's description tells that beasts fear it (no line about bosses); 2026-11-26x your lit torch keeps beasts at bay (they back off and rarely lunge; not bosses); 2026-11-26w the torch goes to the yh_board.bin sabre men (no board, no blocking); the black-coated sabre men hold nothing extra; 2026-11-26v the capitals font draws commas, full stops, colons, apostrophes and dashes; 2026-11-26u a dying boss keeps his own name on the bar (no Father Gascoigne / Cleric Beast flash); 2026-11-26t boss names in mixed case in the dialogue font (Father Gascoigne, Eileen the Crow ...); 2026-11-26s a Hunter's Mark used in the Dream or the Workshop takes you back to the Dream's waking spot (free); 2026-11-26r the 45 fps option is gone (60, 30, 24; a saved 45 becomes 30); 2026-11-26q the black-coated sabre men hold a burning torch (from yh_shield.bin) in their raised hand instead of the board; 2026-11-26p the common sabre Yharnamites (enemy.bin) carry the board too; the left hand is found on each model; 2026-11-26o the sabre men carry the broken board (from yh_shield.bin) in their left hand, and block with it; 2026-11-26n the sabre Yharnamite (yh_board.bin) no longer blocks: only the board man (yh_shield.bin) does; 2026-11-26m shield and board men: blocked blows wear the guard down until it breaks, and chip damage can finish them; 2026-11-26l Gehrman's cane (the T_Wood part in his left hand, from gehr.bin) is taken off, his blade kept; 2026-11-26k Gehrman's cane is taken off his boss model (a separate part, or the triangles of his mesh far out on a hand bone); 2026-11-26i Gascoigne and Gehrman: the smooth model lock-on again, on their body only (no weapon or limbs); 2026-11-26h Gascoigne and Gehrman back on the old lock-on point; 2026-11-26g only Henryk shoots, Eileen never; 2026-11-26f the chapel table stands further to the left of the north door, out of the doorway; 2026-11-26e Henryk holds the Hunter's blunderbuss mesh in his left hand; 2026-11-26d NPC hunters: charged blows hit 1.8x, Henryk's cleaver keeps a chosen form (unfolded: longer reach, heavier), a blunderbuss shot from range that staggers a swinging player; 2026-11-26c NPC hunter tactics for Eileen and Henryk (blood vial at half health, fiercer below 30 %, combos, charged blows); 2026-11-26b the chapel table spot accepts the lower floor by the doors; 2026-11-26a the chapel table goes left of the north door (behind-left of the lantern, facing the exit), only where there is floor; 2026-11-25z the starting sickroom gives its table too (the other sickroom is its mirror); 2026-11-25y the chapel table is the sickroom table (saved to cache_table.bin on the Vita when a sickroom loads; the plain table until then); 2026-11-25x the chapel and sickroom notes and their lanterns stay after reading; the chapel note's table stands left of the north door (L1 + R1 + O moves it); 2026-11-25w floor lanterns get an octagonal handle; the other sickroom's note and the chapel note glow from lanterns; the chapel note lies on a new table; 2026-11-25v the Doll's little ones boxes split where her two clips split; 2026-11-25u the floor lanterns' base and lid are octagons; 2026-11-25t the Doll's little ones talk is two boxes, one per voice clip; 2026-11-25s the lock-on glow is fainter and nearly white, with a fainter, sparser trail; 2026-11-25r a dark grey base and lid on each floor lantern; 2026-11-25q the floor lanterns are two crossed panels fixed in the world; 2026-11-25p floor lanterns: deeper floor search, built-in sprite when the map has none, lanterns on the Doll and Gehrman glow markers, both NPCs step aside; 2026-11-25o CRT STYLE row (off / basic / full) and an Advanced display settings page; 2026-11-25n floor lanterns use the glow light positions (a lantern on the floor, or the table, under each glow, tied to it); 2026-11-25m the floor lantern and its glow share one fixed point (the camera no longer shifts the light); 2026-11-25l a lantern on the floor under each glow in the Dream and the Workshop; 2026-11-25k light beams on lit lanterns (lightbeams.txt adds more) and the echo-eye glow on the lock-on; 2026-11-25j clocks logged at start; 2026-11-25i Gascoigne and Gehrman keep the model lock-on; 2026-11-25h bosses keep the old lock-on point; 2026-11-25g dock_safe.txt: normal clocks for the VitaDock; 2026-11-25f 45 fps counted in screen refreshes; 2026-11-25e vertex snapping removed, texture dither change undone; 2026-11-25d vertex snap row back in the System menu, remembered; 2026-11-25c texture dither back (in the dithered shaders), 45 fps option; 2026-11-25b object blur removed from the menu and switched off; 2026-11-25a board and shield men block frontal hits, heavy / charged / transform attacks break the guard; 2026-11-24z guard break stagger for the board and shield Yharnamites; 2026-11-24y Yharnamite impact flinches; 2026-11-24x no broken limb pop ups; 2026-11-24w Yharnamites: more flinches, a stagger pose, visceral and ordinary death falls; 2026-11-24v lock-on follows the drawn model; 2026-11-24u transforming mid-swing adds 20 percent damage to that swing; 2026-11-24t transform in the middle of an attack; 2026-11-24s story file gets a backup copy; 2026-11-24r music box pose (if the hunter animations have one); 2026-11-24q story file repair for the blood moon sky; 2026-11-24o Workshop note light back at its old spot; 2026-11-24n fire crackle without the low roar; 2026-11-24m the Tomb of Oedon lamp is dead while Henryk and Eileen fight; 2026-11-24l fire crackle in the burning Dream and Workshop (made in code, plays through the loading screen); 2026-11-24k Dream and Workshop music plays through the loading screen between them; 2026-11-24j Workshop second note returns each new game plus cycle after Rom; 2026-11-24i Workshop note moved to 21.686 -18.582, second note after Rom; 2026-11-24h Rom 7500 and the Amygdala 8500 blood echoes; 2026-11-24g the little girl asks you to help or refuse; 2026-11-24f inventory category name moved under the tabs; 2026-11-24e object blur safer (stray alpha ignored, oblur_debug.txt shows the velocity picture); 2026-11-24d credits in the dialogue font (lower case, brackets); 2026-11-24c object blur (velocity shader, System menu row); 2026-11-24b Rabid Dog Alley: one extra enemy; 2026-11-24a Moonside Lake drop: no get-up animation; 2026-11-20aa boss rush: Gehrman and the burning Dream only come at the sixth fight, and ending the rush clears the fire; 2026-11-20z auto resolution: floor at default, climbs back, on/off row; 2026-11-20y Workshop note; 2026-11-20x fps cap measured in time (30 and 24 now read right on a counter); 2026-11-20w Amygdala added blood switched off; 2026-11-20v crater listed in new game plus only when earned this run; 2026-11-20u new game plus hides Forbidden Woods Crater and Moonlit Water on the travel list; 2026-11-20t sick room panels baked (first floor now has two); 2026-11-20s purple-eyed poison rats in the blood moon; 2026-11-20r motion blur row, one fog distance (60), blood moon tiers and extras; 2026-11-20q The Doll's voice slots (doll_1..13), Hunter's Dream soundtrack (mus_hd3.wav then mus_hd.wav; once the house burns only mus_gehrman.wav, in his fight), Rom's lake has the Amygdala arena's mist, Moon Presence (never in a boss rush) hangs in the blood moon (moonpres.bin flip-book, only after Gehrman and the Amygdala), chapel note shortened, new game starts clean (no old story, no moon arena), Rom fight: children skin less often, rom prof line, chapel gate shut in a rush, left hand lets go to heal, reaches the hilt, moon sword glow on blade, swipe both ways, no arena lanterns in a boss rush, chapel gate v4, Gehrman Oedon line, Byrgenwerth travel, left-hand IK fix, moon attack list%s%s", "", "");      /* (a marker, so a log shows which build it came from) */
    { char t[160]; snprintf(t, sizeof t, "gehrman: idle %d run %d trans %d, animations %s Gascoigne's, ok=%d", cpick(C, "Idle1H"), cpick(C, "Run1H"), cpick(C, "2HTransform"), same ? "match" : "DO NOT match", gh_ok); maplog("%s%s", t, ""); }
}
static void boss_stats(void) {                                   // body numbers and animation slots of the current phase
    const BPhase *P = &BPH[BS.phase];
    EN.bod = P->bod; EN.hrad = P->hrad; EN.zlo = P->zlo; EN.zhi = P->zhi; EN.cz = P->cz; EN.run_v = EN.walk_v = P->runv * ((g_lb_broke & 8) ? 0.72f : 1.0f); EN.a_idle = P->idle;      /* limb_break: broken legs slow him */ EN.a_run = EN.a_walk = P->run;
}
static void boss_swap_char(const Char *src) {                    // give the boss another model; its pose buffers are its own
    Char *c = &EN.ch;
    free(c->skinned); free(c->pose); free(c->tmp); free(c->limp);
    *c = *src; c->limp = NULL; limb_reset(); c->wset = 0; c->show_alt = 0; c->show_pistol = 0; c->hide_w = 0; c->tipR = c->tipL = 0;
    size_t per = (size_t)(c->nB + c->nAt) * 12;
    c->skinned = malloc((size_t)c->nV * 5 * sizeof(float)); memcpy(c->skinned, c->rest, (size_t)c->nV * 5 * sizeof(float));
    c->pose = malloc(per * sizeof(float)); c->tmp = malloc(per * sizeof(float));
    EN.a_prev = -1; EN.blend = 0.0f;
}
static void lamps_gate(void) {                                  // the arena's lantern doesn't exist until Gascoigne is dead
    int hide = (boss_ok && GAS_ALIVE && !strcasecmp(cur_map, "gascoignearena")) || (cb_ok && CB_ALIVE && cb_map() && !rom_map()) || (gb_ok && GB_ALIVE && gb_map()) || (rl_map() && !(g_story & 4)) || (g_rush && strcasecmp(cur_map, "huntersdream") != 0);      /* rom_lake: no lantern in her lake until she is dead; boss_rush: no lantern in any arena at all */
    if (hide && nLamps) { lamp_hidden = nLamps; nLamps = 0; }
    else if (!hide && lamp_hidden && !nLamps) { nLamps = lamp_hidden; lamp_hidden = 0; }
}
static void boss_reset(void) {                                   // ECUR = the boss: back to his spot, full health, human form, waiting
    music_boss(-1);
    if (moon_map() && g_moon_have && g_moon_form != g_moon_start) { g_moon_form = g_moon_start; cb_init(); }      /* moon_arena: a new attempt starts in the form you chose */
    ast_reset(); moon_fx_reset(); rom_reset(); g_mp_drain = g_mp_drain_req = 0; g_mp_drain_cd = 0.0f; g_mp_open_t = 0.0f; if (g_amg_arms) { g_amg_arms = g_amg_arms_m = 0; if (cb_map()) cb_init(); }      /* real_feel: a new attempt starts clean */
    int cl = cb_map(), gbm = gb_map(), ghm = gh_map();
    if (ghm ? !GH_ALIVE : (gbm ? !GB_ALIVE : (cl ? !CB_ALIVE : !GAS_ALIVE))) return;                    // dead for good
    BS.idx = (int)(ECUR - ENS);
    { const Char *wc = ghm ? &GEHC : (gbm ? &GILC : (cl ? cb_char() : &PROTO[3].ch)); if (EN.ch.nB != wc->nB || EN.ch.rest != wc->rest) boss_swap_char(wc); EN.ch.scale = wc->scale; }      /* moon_scale: a boss that already wears this model still takes the size cb_init has just set */
    { static int tb_ = 0; int want_ = (ghm && gh_ok) ? 1 : 0; if (want_ != tb_ && boss_ok) { tb_ = want_; bphase_build(&BPH[0], want_ ? GH0 : BD0); bphase_build(&BPH[1], want_ ? GH1 : BD1); { char t_[80]; snprintf(t_, sizeof t_, "boss moves swapped: %d/%d (%s)", BPH[0].n, BPH[1].n, want_ ? "gehrman" : "gascoigne"); maplog("%s%s", t_, ""); } } }      // gh_redo: his own move tables (Gascoigne's stay as they were)
    gh_fx_reset(); limb_reset();
    g_gh_dying = 0; g_gh_torch = 0; g_gb_healed = 0; g_gbt_done = 0; g_mbox_used = 0; BS.phase = gbm ? 4 : (cl ? 3 : 0); BS.sub = SUB_WAIT; BS.fight = 0; BS.stage = 0; BS.pend = 0; BS.poise = 0.0f; BS.armor = 0.0f; BS.dead_done = 0; BS.gone = 0; BS.nostag = 0; BS.vis = 1.0f; BS.mv = 0; BS.last_mv = -1; BS.shot_done = 0;
    float gz; EN.placed = 1;
    EN.p.x = EN.hx; EN.p.y = EN.hy; EN.p.z = gbm ? GB_Z_SIT : (cw_floor(&world, EN.hx, EN.hy, EN.hz + 1.0f, &gz) ? gz : EN.hz - 1.05f); EN.p.vz = 0.0f; EN.p.grounded = 0;
    g_cb_hide = 0; g_cb_intro = 0; if (cl && g_cb_hide_ok) { float hz_ = 0.0f; if (!cw_floor(&world, CB_HOME_X, CB_HOME_Y, EN.hz + 1.0f, &hz_)) hz_ = EN.hz - 1.05f; g_cb_z0 = hz_; EN.p.z = hz_; EN.p.grounded = 1; g_cb_hide = 1; }      // cb_intro: out of sight behind the wall until you walk in
    EN.face = EN.hyaw; EN.hp = EN.hp_max; EN.state = E_IDLE; EN.st = 0; EN.sdur = 1.0f; EN.cool = 1.0f; EN.hits = 0; EN.dmg_t = 0; EN.dmg_sum = 0; EN.stagger = 0; EN.visc_used = 0; EN.vx = EN.vy = 0.0f;
    boss_stats();
    EN.a_cur = BPH[BS.phase].idle; EN.a_prev = -1; EN.t_cur = EN.t_prev = EN.blend = 0.0f; EN.blend_len = ANIM_BLEND;
    ENEMY.show_pistol = 0;
}
static int boss_parryable(void) {
    const BPhase *P = &BPH[BS.phase];
    return !BS.nostag && BS.sub == SUB_ATTACK && !(P->m[BS.mv].fl & BF_SHOOT) && P->m[BS.mv].dmg > 0.0f && EN.st < EN.sdur * 0.15f;
}
static void boss_stagger(void) {                                 // a well-timed shot into a swing
    if (!en_ok || EN.state == E_DEAD || BS.sub == SUB_TRANS || BS.sub == SUB_DEAD || BS.nostag) return;      // after a visceral he can't be staggered again until he has made an attack
    EN.visc_used = 0; cine_slow(0.28f, 0.3f);      /* boss_cine: the parry freezes the moment */
    g_pvisc_abort = 1; snd_play_at(cb_map() ? S_CB_HOWL : S_BOSS_GROWL, EN.p.x, EN.p.y, 1.2f);       // staggered: he growls
    BS.sub = SUB_STAG; EN.state = E_HURT; EN.stagger = 1; EN.st = 0.0f; EN.sdur = gh_map() ? STAGGER_TIME * 0.65f : STAGGER_TIME; EN.vx = EN.vy = 0.0f; EN.hits = 0; ENEMY.show_pistol = 0;      /* gh_hard: a shorter opening for Gehrman */
    en_play(BPH[BS.phase].counter, 0.06f, 1);
}
static int boss_musicbox(void) {      // music_box: playing the music box at the beast Gascoigne stops him in his tracks for a while (the same stagger a shot into a swing gives, only much longer)
    if (g_mbox_used || !en_ok || BS.idx < 0 || bb_map() || !BS.fight || BS.phase < 2 || EN.state == E_DEAD || BS.sub == SUB_TRANS || BS.sub == SUB_DEAD) return 0;
    EN.visc_used = 0; BS.nostag = 0; g_pvisc_abort = 1;
    BS.sub = SUB_STAG; EN.state = E_HURT; EN.stagger = 1; EN.st = 0.0f; EN.sdur = 10.0f; EN.vx = EN.vy = 0.0f; EN.hits = 0; ENEMY.show_pistol = 0;
    g_mbox_used = 1; en_play(BPH[BS.phase].mbox >= 0 ? BPH[BS.phase].mbox : BPH[BS.phase].counter, 0.06f, 1);
    return 1;
}
static void boss_visc(void) {                                    // the visceral attack landed: he's on the ground for its length
    const BPhase *P = &BPH[BS.phase];
    if (EN.state == E_DEAD || P->visc < 0) return;
    cine_slow(0.5f, 0.32f); if (g_shake < 0.7f) g_shake = 0.7f;      /* boss_cine: the visceral tears through in slow motion */
    if (BS.phase >= 2) snd_play_at(cb_map() ? S_CB_HURT : S_BOSS_BEAST, EN.p.x, EN.p.y, 1.2f);
    else { snd_play_at_p(S_BOSS_YELL, EN.p.x, EN.p.y, 2.0f, 0.74f); snd_play_at_p(S_BOSS_YELL, EN.p.x, EN.p.y, 1.6f, 0.88f); }       // two pained cries, pitched down and layered: deeper and longer       // he screams as the blade goes in
    BS.nostag = 1;
    float len = en_len(P->visc); if (len > 3.5f) len = 3.5f;       // synced: the second half of the animation is left
    BS.sub = SUB_STAG; EN.state = E_HURT; EN.stagger = 1; EN.st = 0.0f; EN.sdur = len; EN.vx = EN.vy = 0.0f;
    en_play(P->visc, 0.08f, 1);
}

