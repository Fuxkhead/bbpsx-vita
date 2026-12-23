// bosses/dream_amygdala.c: the Amygdala on the Dream's roof
// ---- dream_amyg: from 16 insight an Amygdala crouches on the Hunter's Dream's roof. Stand too long on the spot he watches and he reaches down, lifts you up and the screen fades to black on the way to the Byrgenwerth arena.
//      ux0:data/bbpsx/dream_amyg.txt = "px py pz yaw sx sy radius" (where he sits, the way he faces, the spot he watches and its radius) overrides the automatic placement; the choice is written to the maplog
static float g_roofz = -1.0e9f, g_roofx, g_roofy, g_roofg[26][20];      // g_roofg: the highest drawn point in each 1 m cell of the house box, so the main roof (the height with the most area) can be told from a chimney
static int g_roofg_ok;      // dream_amyg: the highest drawn vertex over the Dream's house (x 10..30, y -34..-8), found while the level is baked
static int g_amg_dead = -1, g_amg_rez;      // the Amygdala has been killed (kept in amyg_dead.txt on the card); rez: a bloodstone chunk was offered at the grave, he is back after you leave the Dream and return
static int amg_dead_get(void) { if (g_amg_dead < 0) g_amg_dead = file_exists_("ux0:data/bbpsx/amyg_dead.txt"); return g_amg_dead; }
static void amg_dead_set(int v) { g_amg_dead = v; if (v) { FILE *f = fopen("ux0:data/bbpsx/amyg_dead.txt", "w"); if (f) { fputs("1\n", f); fclose(f); } } else remove("ux0:data/bbpsx/amyg_dead.txt"); }
static float g_da_o[3];      // how far he has slid from his place to put his hand on your head
static int g_da_state, g_da_hold, g_da_warn, g_da_cut, g_da_scr;      /* cut: the fade to the arena is a hard cut; scr: the scream has started */
static int da_anim(void) { int a = cpick(&AMGC, "ArcaneBeam"); if (a < 0) a = cpick(&AMGC, "RearUpSlam"); if (a < 0) a = cpick(&AMGC, "Scream1"); return a; }      // state: 0 not set up, 1 perched, 2 lifting you, 3 fading out, 5 no roof found / switched off
static float g_da_x, g_da_y, g_da_z, g_da_face, g_da_sx, g_da_sy, g_da_sz, g_da_sr = 2.4f, g_da_dw, g_da_t, g_da_gt, g_da_p0[3];
static int g_da_test_c = -1, g_da_rom_c = -1; static float g_da_chk_t;      /* the card is only asked about these two files every 2 s, not every frame (a failed fopen on ux0 is slow) */
static void da_chk(float dt) { g_da_chk_t -= dt; if (g_da_test_c < 0 || g_da_chk_t <= 0.0f) { g_da_chk_t = 2.0f; g_da_test_c = file_exists_("ux0:data/bbpsx/dream_amyg_test.txt"); g_da_rom_c = file_exists_("ux0:data/bbpsx/level_romarena.bin"); } }
static int da_ok(void) { if (g_da_test_c < 0) da_chk(0.0f); return !strcasecmp(cur_map, "huntersdream") && g_amg_have && !amg_dead_get() && (g_insight >= 15 || g_da_test_c) && g_da_rom_c; }      // (dream_amyg_test.txt, any contents: skips the insight needed, for testing)
static void da_setup(const Player *pl, float pface) {
    int got = 0; FILE *f = fopen("ux0:data/bbpsx/dream_amyg_front.txt", "r");      // dream_amyg_front.txt ("3.5" = how far, default 3.5 m): he stands that far in front of where you were standing and facing when the Dream loaded (on the other side of the gate), the spot you stood on is the pick-up zone
    if (f) { float D = 3.5f; if (fscanf(f, "%f", &D) != 1 || D < 1.0f || D > 15.0f) D = 3.5f; fclose(f); g_da_x = pl->x + cosf(pface) * D; g_da_y = pl->y + sinf(pface) * D; g_da_z = pl->z; g_da_face = pface + 3.14159265f; g_da_sx = pl->x; g_da_sy = pl->y; g_da_sz = pl->z; g_da_sr = 2.4f; got = 2; }
    if (!got) f = fopen("ux0:data/bbpsx/dream_amyg.txt", "r");
    if (!got && f) { float v[7]; if (fscanf(f, "%f %f %f %f %f %f %f", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6]) == 7) { g_da_x = v[0]; g_da_y = v[1]; g_da_z = v[2]; g_da_face = v[3]; g_da_sx = v[4]; g_da_sy = v[5]; g_da_sr = v[6]; got = 1; float gz_ = v[2]; if (!cw_floor(&world, v[4], v[5], v[2] + 1.0f, &gz_)) gz_ = v[2]; if (fabsf(gz_ - v[2]) > 3.0f) gz_ = v[2]; g_da_sz = gz_; /* the floor under the spot, searched from just above his own height (not below it: that found the ground floor under a balcony) */ } fclose(f); }
    if (!got) {      // the roof: the highest point over the house (a column at least 3 m taller than the ground under it); he sits on its top
        float bx = 0.0f, by = 0.0f, bz = -1.0e9f;
        if (g_roofg_ok) {      // the main roof: the height (0.5 m bins, above the 6.5 m balconies) most cells top out at; he sits on the cell of that band nearest its middle, so a chimney (the highest point, but a cell or two) is ignored
            int hist[80] = { 0 }; for (int i = 0; i < 26; i++) for (int j = 0; j < 20; j++) { float z = g_roofg[i][j]; if (z > 7.0f && z < 47.0f) hist[(int)((z - 7.0f) * 2.0f)]++; }
            int bi = -1, bn = 0, mx_ = 0; for (int k = 0; k < 80; k++) { int n = hist[k] + (k > 0 ? hist[k - 1] : 0) + (k < 79 ? hist[k + 1] : 0); if (n > mx_) mx_ = n; }
            { int need_ = mx_ * 2 / 5 > 6 ? mx_ * 2 / 5 : 6; for (int k = 79; k >= 0; k--) { int n = hist[k] + (k > 0 ? hist[k - 1] : 0) + (k < 79 ? hist[k + 1] : 0); if (n >= need_) { bn = n; bi = k; break; } } }      // the HIGHEST height that still covers a good share of the house (the balconies below it have more cells, a chimney far fewer)
            { char t_[200]; int p_ = 0; p_ += snprintf(t_ + p_, sizeof t_ - p_, "dream_amyg: roof heights (cells per 0.5 m from 7 m):"); for (int k = 0; k < 80 && p_ < 170; k++) if (hist[k]) p_ += snprintf(t_ + p_, sizeof t_ - p_, " %.1f=%d", 7.0f + 0.5f * k, hist[k]); maplog("%s%s", t_, ""); }
            if (bi >= 0 && bn >= 6) { float lo = 7.0f + 0.5f * (bi - 1), hi = 7.0f + 0.5f * (bi + 2), cx = 0.0f, cy = 0.0f; int cn = 0;
                for (int i = 0; i < 26; i++) for (int j = 0; j < 20; j++) { float z = g_roofg[i][j]; if (z >= lo && z < hi) { cx += 10.5f + j; cy += -33.5f + i; cn++; } }
                cx /= cn; cy /= cn; float bd = 1.0e9f; for (int i = 0; i < 26; i++) for (int j = 0; j < 20; j++) { float z = g_roofg[i][j]; if (z >= lo && z < hi) { float d = hypotf(10.5f + j - cx, -33.5f + i - cy); if (d < bd) { bd = d; bx = 10.5f + j; by = -33.5f + i; bz = z; } } }
                char t_[120]; snprintf(t_, sizeof t_, "dream_amyg: main roof %d cells at z %.1f-%.1f (highest point %.1f is a chimney or the like)", cn, lo, hi, g_roofz); maplog("%s%s", t_, ""); } }
        if (bz < -1.0e8f && g_roofz > 2.0f) { bx = g_roofx; by = g_roofy; bz = g_roofz; { char t_[100]; snprintf(t_, sizeof t_, "dream_amyg: roof top of the drawn level at %.1f %.1f %.1f", bx, by, bz); maplog("%s%s", t_, ""); } }
        if (bz < -1.0e8f) for (float x = 10.0f; x <= 30.0f; x += 1.0f) for (float y = -32.0f; y <= -14.0f; y += 1.0f) {
            float top, low; if (!cw_floor(&world, x, y, 60.0f, &top)) continue; if (!cw_floor(&world, x, y, 1.5f, &low)) low = top;
            if (top - low < 3.0f) continue; if (top > bz) { bz = top; bx = x; by = y; } }
        if (bz < -1.0e8f) for (float x = -60.0f; x <= 60.0f; x += 2.0f) for (float y = -60.0f; y <= 60.0f; y += 2.0f) {      // not over the guessed house: the tallest building column anywhere in the Dream
            float top, low; if (!cw_floor(&world, x, y, 60.0f, &top)) continue; if (!cw_floor(&world, x, y, 1.5f, &low)) low = top;
            if (top - low < 3.0f || top - low > 25.0f) continue; if (top > bz) { bz = top; bx = x; by = y; } }
        if (bz < -1.0e8f) { g_da_state = 5; maplog("dream_amyg: no roof found (put dream_amyg.txt in ux0:data/bbpsx/)%s%s", "", ""); return; }
        float dx = DREAM_STONES[1][0] - bx, dy = DREAM_STONES[1][1] - by, l = hypotf(dx, dy); if (l < 0.1f) { dx = 1.0f; dy = 0.0f; l = 1.0f; } dx /= l; dy /= l;
        g_da_x = bx; g_da_y = by; g_da_z = bz - 0.15f; g_da_face = atan2f(dy, dx);
        int ok_ = 0; for (float d = 5.0f; d <= 14.0f && !ok_; d += 1.0f) { float sx = bx + dx * d, sy = by + dy * d, gz; if (cw_floor(&world, sx, sy, bz - 1.0f, &gz) && gz < bz - 1.5f && cw_floor(&world, sx, sy, gz + 1.5f, &gz)) { g_da_sx = sx; g_da_sy = sy; g_da_sz = gz; ok_ = 1; } }
        if (!ok_) { g_da_sx = bx + dx * 6.0f; g_da_sy = by + dy * 6.0f; float gz = 0.0f; if (!cw_floor(&world, g_da_sx, g_da_sy, bz + 0.5f, &gz) && !cw_floor(&world, g_da_sx, g_da_sy, 60.0f, &gz)) gz = 0.0f; g_da_sz = gz; }      // (no clear ground at 5..14 m: the floor right under the 6 m mark, wherever it is)
        g_da_sr = 2.4f;
    }
    g_da_state = 1; g_da_dw = 0.0f; g_da_t = 0.0f; g_da_warn = 0; g_da_o[0] = g_da_o[1] = g_da_o[2] = 0.0f;
    { char t_[160]; snprintf(t_, sizeof t_, "dream_amyg: perch %.1f %.1f %.1f, watches %.1f %.1f r%.1f%s", g_da_x, g_da_y, g_da_z, g_da_sx, g_da_sy, g_da_sr, got == 2 ? " (in front of you)" : got ? " (file)" : ""); maplog("%s%s", t_, ""); }
}
static void da_hand(float *x, float *y, float *z) {      // where his two hands are (the mean of the posed hand_r / hand_l attachments)
    const Char *c = &AMGC; if (!c->pose || c->nAt < 2) { *x = g_da_x + g_da_o[0]; *y = g_da_y + g_da_o[1]; *z = g_da_z + g_da_o[2]; return; }
    const float *a = c->pose + (size_t)c->nB * 12; float lx = a[3], ly = a[7], lz = a[11];      // hand_r
    float cs = cosf(g_da_face), sn = sinf(g_da_face); *x = g_da_x + g_da_o[0] + cs * lx - sn * ly; *y = g_da_y + g_da_o[1] + sn * lx + cs * ly; *z = g_da_z + g_da_o[2] + lz;
}
static int da_update(float dt, Player *pl, int busy, float pface) {      // returns 1 on the frame the fade to the arena should start
    if (strcasecmp(cur_map, "huntersdream")) { g_da_state = 0; g_da_hold = 0; g_da_dw = 0.0f; g_da_cut = 0; g_da_scr = 0; if (g_amg_rez) { amg_dead_set(0); g_amg_rez = 0; } return 0; }      // (left the Dream after the chunk: he is back when you return)
    if (g_da_state == 0) {
        da_chk(dt); static int why_ = -1; int w_ = !g_amg_have ? 1 : amg_dead_get() ? 4 : (g_insight < 15 && !g_da_test_c) ? 2 : !g_da_rom_c ? 3 : 0;
        if (w_ != why_) { why_ = w_; char t_[120]; snprintf(t_, sizeof t_, "dream_amyg: waiting (%s) insight=%d", w_ == 1 ? "amyg.bin not loaded" : w_ == 2 ? "needs 15 insight" : w_ == 3 ? "level_romarena.bin missing" : w_ == 4 ? "the Amygdala was killed: offer a bloodstone chunk at the grave, then leave and return" : "ready", g_insight); maplog("%s%s", t_, ""); }
        if (!da_ok() || g_rush || g_hd_wait || g_cut_t >= 0.0f) return 0; da_setup(pl, pface); return 0; }
    if (g_da_state == 5) return 0;
    g_da_t += dt;
    if (g_da_state == 1) {
        float want = atan2f(pl->y - g_da_y, pl->x - g_da_x); turn_to(&g_da_face, want, 0.9f * dt);
        int in_ = !busy && hypotf(pl->x - g_da_sx, pl->y - g_da_sy) < g_da_sr && fabsf(pl->z - g_da_sz) < 3.0f;
        g_da_dw = in_ ? g_da_dw + dt : fmaxf(0.0f, g_da_dw - 2.0f * dt);
        if (g_da_dw > 2.0f) g_da_warn = 1;
        if (g_da_dw < 0.5f) g_da_warn = 0;
        if (g_da_dw >= 5.0f) { g_da_state = 2; g_da_gt = 0.0f; g_da_t = 0.0f; g_da_hold = 1; g_da_scr = 0; g_da_cut = 0; g_da_o[0] = g_da_o[1] = g_da_o[2] = 0.0f; g_da_p0[0] = pl->x; g_da_p0[1] = pl->y; g_da_p0[2] = pl->z; g_da_face = atan2f(pl->y - g_da_y, pl->x - g_da_x); }
    } else if (g_da_state == 2 || g_da_state == 3) {      /* he rears up like for the arcane beam, screams and shakes the screen, then the picture cuts to black for Byrgenwerth (you stay where you stand) */
        g_da_gt += dt; { int ai_ = da_anim(); float T_ = 2.4f; if (ai_ >= 0) { const HAnim *a_ = &AMGC.anim[ai_]; T_ = a_->nf / (a_->fps > 1.0f ? a_->fps : 30.0f); } if (T_ < 1.5f) T_ = 1.5f; if (T_ > 4.0f) T_ = 4.0f;
            if (g_da_state == 2 && g_da_gt >= 0.3f * T_ && !g_da_scr) { g_da_scr = 1; snd_play_at(S_CB_HOWL, g_da_x, g_da_y, 2.2f); snd_play_at_p(S_BOSS_YELL, g_da_x, g_da_y, 2.0f, 0.6f); }
            if (g_da_state == 2 && g_da_gt >= 0.3f * T_ && g_da_gt < 0.85f * T_) { g_vshake = 0; float r_ = (g_da_gt - 0.3f * T_) / (0.15f * T_); r_ = r_ > 1.0f ? 1.0f : r_; float v_ = (0.45f + 0.55f * r_) * (0.8f + 0.2f * sinf(g_da_gt * 38.0f)); if (g_shake < v_) g_shake = v_; }
            if (g_da_state == 2 && g_da_gt >= 0.85f * T_) { g_da_state = 3; g_da_cut = 1; } }
        if (g_da_state == 3) return 1;      /* (asks every frame until the cut has really started) */
    }
    return 0;
}
static void da_draw(const PS1Shader *sh, const float *pv, float px, float py) {
    if (g_da_state < 1 || g_da_state == 5 || !g_amg_have) return;
    if (fabsf(g_da_x - px) + fabsf(g_da_y - py) > FOG_END + 12.0f) return;
    Char *sv = CUR; CUR = &AMGC; int ai = g_da_state >= 2 ? da_anim() : cpick(&AMGC, "Idle"); if (ai < 0) ai = 0;
    const HAnim *an = &AMGC.anim[ai]; float dur = an->nf / (an->fps > 1.0f ? an->fps : 30.0f), t = g_da_state >= 2 ? (g_da_t < dur ? g_da_t : dur) : fmodf(g_da_t, dur);
    hunter_pose(ai, t, -1, 0.0f, 0.0f); hunter_skin(); draw_hunter_ps1(sh, pv, g_da_x + g_da_o[0], g_da_y + g_da_o[1], g_da_z + g_da_o[2], g_da_face); CUR = sv;
}
