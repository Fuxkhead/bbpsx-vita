// ui/hud.c: in-game HUD
static void draw_hud(float hpf, float stf, float dt, int vials, int bullets, int echoes, float ehpf, int edmg, float lsx, float lsy) {
    static float ghost = 1.0f, ghost_wait = 0.0f, last_hpf = 1.0f;
    ghost = g_rallyf > hpf ? g_rallyf : hpf; (void)ghost_wait; (void)last_hpf;          // the orange part is the health he can still win back by hitting

    hud_k = (RES_H / 1080.0f) * 1.25f;                       // 1.25 = a little larger than 1:1 so it's readable at low res
    glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrthof(0, RES_W, RES_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glEnableClientState(GL_VERTEX_ARRAY);
    if (g_flash > 0.0f) { glDisable(GL_TEXTURE_2D); hud_rect(-100, -100, 5000, 3000, 1.0f, 0.9f, 0.65f, g_flash * 0.35f); }
    if (g_cut_t >= 0.0f || g_hd_wait) {      // night_cut: no HUD during the cutscene, only the fade to / from black and the sky going dark (the sequence's Fade track and DeathTint)
        float t = g_cut_t, a = t < 1.0f ? 1.0f - t : (t > 12.767f ? (t - 12.767f) / 1.933f : 0.0f);
        float b = t < 6.2f ? 1.0f : (t > 11.0f ? 0.2f : 1.0f - 0.8f * (t - 6.2f) / 4.8f);
        if (1.0f - b > a) a = 1.0f - b; if (a > 1.0f) a = 1.0f;
        if (g_cut_hd) { a = t < 4.233f ? 1.0f - t / 4.233f : (t > 27.967f ? (t - 27.967f) / 0.9f : 0.0f); if (a > 1.0f) a = 1.0f; }      // hd_intro: the sequence's Fade track
        if (g_cut_gas) { a = t < 1.1f ? 1.0f - t / 1.1f : (t > 45.133f ? t - 45.133f : 0.0f); if (a > 1.0f) a = 1.0f; }      // gas_intro: the sequence's Fade track
        if (g_hd_wait && g_cut_t < 0.0f) a = 1.0f;      // hd_wait: black until the intro itself starts
        glDisable(GL_TEXTURE_2D); hud_rect(-100, -100, 5000, 3000, 0, 0, 0, a);
        glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
        glColor4f(1, 1, 1, 1);
        glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D); glEnable(GL_DEPTH_TEST); glEnable(GL_FOG); glEnable(GL_ALPHA_TEST);
        return;
    }
    { static float nf_; if (!gas_night()) nf_ = 0.0f; else if (nf_ < 1.0f && g_cut_t < 0.0f && !g_night_pend && g_night_t <= 0.0f) { nf_ += dt / 14.0f; if (nf_ > 1.0f) nf_ = 1.0f; }      // night_fade: the cold dark blue comes in slowly (14 s) once the cutscene and the 'night grows deep' text are over
    if (gas_night() && nf_ > 0.0f && strcasecmp(cur_map, "huntersdream") && strcasecmp(cur_map, "huntersworkshop")) { glDisable(GL_TEXTURE_2D); hud_rect(-100, -100, 5000, 3000, 0.03f, 0.04f, 0.16f, 0.24f * nf_ * nf_ * (3.0f - 2.0f * nf_)); } }      // night_sys: Deep Night after Father Gascoigne: the world sinks into a cold dark blue

    if (g_store_ui) store_draw();
    if (g_lamp_ui) {      // lamp_menu: the lantern's menu
        float W = RES_W / hud_k, Hh = RES_H / hud_k; float px = W * 0.10f, py = Hh * 0.13f, gw = W * 0.80f;
        mn_frame(px, py, gw, W, Hh, "LANTERN");
        const char *R_[4] = { "REST", g_lamp_dream ? "RETURN TO THE LANTERN YOU CAME FROM" : "TRAVEL TO THE HUNTER'S DREAM", "LEAVE", "" };
        if (g_lamp_ws && !g_lamp_light) { R_[2] = "ITEM STORAGE"; R_[3] = "LEAVE"; }
        if (g_lamp_light) { R_[0] = "LIGHT THE LANTERN"; R_[1] = "LEAVE IT UNLIT"; }
        for (int i = 0; i < (g_lamp_light ? 2 : (g_lamp_ws ? 4 : 3)); i++) { float y = py + 70.0f + i * 40.0f; int sel = i == g_lamp_sel; char t_[96]; mn_tc(R_[i], t_, sizeof t_);
            float tw_ = fb_run(t_, 0, 0, 17.0f, 0, 0, 0, 0, 0), cx_ = W * 0.5f - tw_ * 0.5f;
            if (sel) mn_bar((W * 0.5f - (tw_ + 70.0f) * 0.5f) * hud_k, (y - 6.0f) * hud_k, (tw_ + 70.0f) * hud_k, 29.0f * hud_k);
            glEnable(GL_TEXTURE_2D); fb_run(t_, cx_ + 1.0f, y + 1.0f, 17.0f, 0, 0, 0, 0.7f, 1);
            if (sel) fb_run(t_, cx_, y, 17.0f, 1.0f, 0.97f, 0.86f, 1.0f, 1); else fb_run(t_, cx_, y, 17.0f, 0.72f, 0.7f, 0.66f, 0.9f, 1); }
        mn_footer(px, Hh, "{D-PAD UP}{D-PAD DOWN}  MOVE      X  SELECT      O  BACK");
    }
    if (g_shop_ui) {      // shop_ui: the messengers' shop
        float W = RES_W / hud_k, Hh = RES_H / hud_k; float px = W * 0.10f, py = Hh * 0.13f, gw = W * 0.80f; char b_[80];
        mn_frame(px, py, gw, W, Hh, g_ins ? "THE MESSENGERS  -  INSIGHT" : (g_gift ? "A GIFT  -  CHOOSE ONE" : "THE MESSENGERS"));
        if (g_ins) snprintf(b_, sizeof b_, "INSIGHT  %d", g_insight); else snprintf(b_, sizeof b_, "BLOOD ECHOES  %d", echoes); mn_fa(b_, px + 8, py + 62.0f, 22.0f, 0.97f, 0.92f, 0.78f, 1.0f, 1);
        int ids_[48]; int n_ = shop_items(ids_); const int vis_ = 6; int top_ = g_shop_sel - vis_ / 2; if (top_ > n_ - vis_) top_ = n_ - vis_; if (top_ < 0) top_ = 0;
        for (int k = 0; k < vis_ && top_ + k < n_; k++) { int i = top_ + k, id_ = ids_[i]; float y = py + 100.0f + k * 44.0f; int sel = i == g_shop_sel;
            int own_ = id_ >= 300 ? (g_att_own[1][id_ - 300] || g_astore[1][id_ - 300]) : (id_ >= 200 ? (g_att_own[0][id_ - 200] || g_astore[0][id_ - 200]) : (id_ >= 100 ? (g_wown[id_ - 100] || g_wstore[id_ - 100]) : 0));
            int cost_ = id_ >= 0 && id_ < 10 ? SHOP_COST[id_] : (id_ == 1 ? SHOP_COST[1] : (id_ >= 300 ? ATT_PRICE[1][id_ - 300] : (id_ >= 200 ? ATT_PRICE[0][id_ - 200] : (id_ >= 100 ? WPN_PRICE[id_ - 100] : 0))));
            if (sel) { glDisable(GL_TEXTURE_2D); mn_bar((px - 14) * hud_k, (y - 10) * hud_k, (gw + 28) * hud_k, 40.0f * hud_k); }
            float cr = sel ? 1.0f : 0.68f, cg = sel ? 0.95f : 0.66f, cb = sel ? 0.8f : 0.58f;
            if (id_ >= 400 || (g_ins && id_ < 0)) { if (id_ < 0) mn_fa("LEAVE", px + 8, y, 22.0f, cr, cg, cb, 1.0f, 1); else { const InsItem *ii_ = &INS_ITEMS[id_ - 400]; int can_ = g_insight >= ii_->cost && (!ins_own(id_ - 400) || ii_->kind == 4); mn_fa(ii_->label, px + 8, y, 20.0f, cr, cg, cb, 1.0f, 1); if (ii_->kind == 4) { if (ii_->a == g_mhat) snprintf(b_, sizeof b_, "WORN"); else if (ii_->a == 0 || ins_own(id_ - 400)) snprintf(b_, sizeof b_, "WEAR"); else snprintf(b_, sizeof b_, "%d", ii_->cost); } else if (ins_own(id_ - 400)) snprintf(b_, sizeof b_, "OWNED"); else snprintf(b_, sizeof b_, "%d", ii_->cost); float vw = mn_fa(b_, 0, 0, 20.0f, 0, 0, 0, 0, 0); mn_fa(b_, px + gw - vw, y + 2, 20.0f, can_ ? cr : 0.9f, can_ ? cg : 0.4f, can_ ? cb : 0.35f, 1.0f, 1); } continue; }
            mn_fa(id_ == 0 ? "BLOOD VIAL" : (id_ == 1 ? "QUICKSILVER BULLET" : (id_ == 2 ? "ANTIDOTE" : (id_ == 3 ? "SEDATIVE" : (id_ == 4 ? "PEBBLES X5" : (id_ == 5 ? "MOLOTOV COCKTAIL" : (id_ == 6 ? "FIRE PAPER" : (id_ == 7 ? "BOLT PAPER" : (id_ == 8 ? "THROWING KNIFE" : (id_ == 9 ? "HUNTERS MARK" : (id_ < 0 ? "LEAVE" : (id_ >= 300 ? ATT_BODY_N[id_ - 300] : (id_ >= 200 ? ATT_HAT_N[id_ - 200] : WPN[id_ - 100].name)))))))))))), px + (id_ >= 0 ? 50 : 8), y, 22.0f, cr, cg, cb, 1.0f, 1);
            if (id_ >= 0) ic_shop(id_, px + 6, y - 7, 36);      // shop_icons
            if (id_ >= 0) { if (id_ < 10) snprintf(b_, sizeof b_, "HELD %d   %d", g_shop_held[id_], cost_); else if (own_) snprintf(b_, sizeof b_, "OWNED"); else if (g_gift || (id_ >= 100 && id_ < 200 && cost_ == 0)) snprintf(b_, sizeof b_, "FREE"); else snprintf(b_, sizeof b_, "%d", cost_); float vw = mn_fa(b_, 0, 0, 20.0f, 0, 0, 0, 0, 0); int can_ = id_ >= 100 ? (!own_ && (g_gift || echoes >= cost_)) : echoes >= cost_; mn_fa(b_, px + gw - vw, y + 2, 20.0f, can_ ? cr : 0.9f, can_ ? cg : 0.4f, can_ ? cb : 0.35f, 1.0f, 1); } }
        if (g_shop_sel < n_ && ids_[g_shop_sel] >= 100 && ids_[g_shop_sel] < 200) { const char *d_ = WPN[ids_[g_shop_sel] - 100].desc; mn_lines(d_, px + 8, py + 100.0f + vis_ * 44.0f + 6.0f, 14.0f, 17.0f, gw - 16.0f); }
        mn_footer(px, Hh, "{D-PAD UP}{D-PAD DOWN}  MOVE      X  BUY      O  LEAVE");
    }
    if (g_up_ui) {      // up_ui: Gehrman's menu / the weapon upgrade list
        float W = RES_W / hud_k, Hh = RES_H / hud_k; float px = W * 0.10f, py = Hh * 0.13f, gw = W * 0.80f; char b_[96];
        mn_frame(px, py, gw, W, Hh, g_up_ui == 1 ? "GEHRMAN" : "WORKBENCH");
        if (g_up_ui == 1) {
            static const char *R_[3] = { "TALK", "UPGRADE WEAPONS", "LEAVE" };
            for (int i = 0; i < 3; i++) { float y = py + 70.0f + i * 54.0f; int sel = i == g_up_sel;
                if (sel) { glDisable(GL_TEXTURE_2D); mn_bar((px - 14) * hud_k, (y - 12) * hud_k, (gw + 28) * hud_k, 46.0f * hud_k); }
                mn_fa(R_[i], px + 8, y, 24.0f, sel ? 1.0f : 0.68f, sel ? 0.95f : 0.66f, sel ? 0.8f : 0.58f, 1.0f, 1); }
            mn_footer(px, Hh, "{D-PAD UP}{D-PAD DOWN}  MOVE      X  SELECT      O  BACK");
        } else {
            int ow_[13]; int on_ = up_owned(ow_); if (!on_) mn_fa("YOU HAVE NO WEAPON TO UPGRADE", px + 8, py + 70.0f, 22.0f, 0.78f, 0.72f, 0.58f, 1.0f, 1);
            for (int i = 0; i < on_; i++) { float y = py + 62.0f + i * 40.0f; int sel = i == g_up_sel, w = ow_[i], lv = g_wlv[w];
                if (sel) { glDisable(GL_TEXTURE_2D); mn_bar((px - 14) * hud_k, (y - 8) * hud_k, (gw + 28) * hud_k, 36.0f * hud_k); }
                float cr = sel ? 1.0f : 0.68f, cg = sel ? 0.95f : 0.66f, cb = sel ? 0.8f : 0.58f;
                snprintf(b_, sizeof b_, "%s  +%d", WPN[w].name, lv); mn_fa(b_, px + 48, y, 20.0f, cr, cg, cb, 1.0f, 1); ic_shop(100 + w, px + 6, y - 6, 34);      // shop_icons
                if (lv >= 10) snprintf(b_, sizeof b_, "MAX"); else { int t_, c_; up_need(lv, &t_, &c_); int mi = up_mat_idx(t_); int have = mi >= 0 ? g_inv[mi].n : 0; snprintf(b_, sizeof b_, "%s X%d  HELD %d", UP_MAT[t_], c_, have); }
                float vw = mn_fa(b_, 0, 0, 16.0f, 0, 0, 0, 0, 0); mn_fa(b_, px + gw - vw, y + 3, 16.0f, cr, cg, cb, 1.0f, 1);
                if (lv < 10) { int t2_, c2_; up_need(lv, &t2_, &c2_); const UiTex *mt_ = ic_by_text(UP_MAT[t2_], UP_MAT[t2_]); if (mt_) ic_quad(mt_, px + gw - vw - 34, y - 3, 30, 30); } }
            mn_footer(px, Hh, "{D-PAD UP}{D-PAD DOWN}  MOVE      X  UPGRADE      O  BACK");
        }
    }
    if (g_gh_ui == 1 || g_gh_ui == 3) {      // gehrman_boss: the offer; gh_newgame: after accepting, new game or new game plus
        float W = RES_W / hud_k, Hh = RES_H / hud_k; float px = W * 0.10f, py = Hh * 0.13f, gw = W * 0.80f;
        mn_frame(px, py, gw, W, Hh, "GEHRMAN");
        static const char *R_[2] = { "ACCEPT  END THE NIGHTMARE", "REFUSE  TAKE UP THE HUNT" };
        static const char *N_[2] = { "NEW GAME  WAKE IN THE SICKROOM", "NEW GAME PLUS" };
        mn_fa(g_gh_ui == 3 ? "THE NIGHTMARE ENDS. HOW WILL YOU WAKE?" : "WILL YOU BE RELEASED FROM THIS NIGHTMARE?", px + 8, py + 58.0f, 20.0f, 0.97f, 0.92f, 0.78f, 1.0f, 1);
        for (int i = 0; i < 2; i++) { float y = py + 112.0f + i * 54.0f; int sel = i == (g_gh_ui == 3 ? g_gh_end : g_gh_sel); const char *R2_ = g_gh_ui == 3 ? N_[i] : R_[i];
            if (sel) { glDisable(GL_TEXTURE_2D); mn_bar((px - 14) * hud_k, (y - 12) * hud_k, (gw + 28) * hud_k, 46.0f * hud_k); }
            mn_fa(R2_, px + 8, y, 24.0f, sel ? 1.0f : 0.68f, sel ? 0.95f : 0.66f, sel ? 0.8f : 0.58f, 1.0f, 1); }
        mn_footer(px, Hh, g_gh_ui == 3 ? "{D-PAD UP}{D-PAD DOWN}  MOVE      X  SELECT      O  BACK" : "{D-PAD UP}{D-PAD DOWN}  MOVE      X  SELECT");
    }
    if (g_doll_ui) {      // doll_level: her menu / channel echoes
        float W = RES_W / hud_k, Hh = RES_H / hud_k; float px = W * 0.10f, py = Hh * 0.13f, gw = W * 0.80f;
        mn_frame(px, py, gw, W, Hh, g_doll_ui == 1 ? "THE DOLL" : "CHANNEL ECHOES");
        if (g_doll_ui == 1) {
            static const char *R_[3] = { "TALK", "CHANNEL ECHOES", "LEAVE" };
            for (int i = 0; i < 3; i++) { float y = py + 70.0f + i * 54.0f; int sel = i == g_doll_sel;
                if (sel) { glDisable(GL_TEXTURE_2D); mn_bar((px - 14) * hud_k, (y - 12) * hud_k, (gw + 28) * hud_k, 46.0f * hud_k); }
                mn_fa(R_[i], px + 8, y, 24.0f, sel ? 1.0f : 0.68f, sel ? 0.95f : 0.66f, sel ? 0.8f : 0.58f, 1.0f, 1); }
            mn_footer(px, Hh, "{D-PAD UP}{D-PAD DOWN}  MOVE      X  SELECT      O  BACK");
        } else {
            int np_ = 0, cost_ = 0; for (int i = 0; i < 6; i++) np_ += g_doll_pend[i]; { int L_ = stat_level(); for (int k = 0; k < np_; k++) cost_ += lvl_cost(L_ + k); }
            char b_[64]; snprintf(b_, sizeof b_, "LEVEL  %d  >  %d", stat_level(), stat_level() + np_); mn_fa(b_, px + 8, py + 62.0f, 24.0f, 0.97f, 0.92f, 0.78f, 1.0f, 1);
            { int w_ = wpn_r(); int sw_ = (w_ >= 0 && w_ < NWPN) ? w_ : 3; snprintf(b_, sizeof b_, "%s  STR %d%%  SKL %d%%", w_ >= 0 ? WPN[w_].abbr : "FIST", (int)(WSCAL[sw_][0] * 100.0f + 0.5f), (int)(WSCAL[sw_][1] * 100.0f + 0.5f)); float vw_ = mn_fa(b_, 0, 0, 18.0f, 0, 0, 0, 0, 0); mn_fa(b_, px + gw - vw_, py + 66.0f, 18.0f, 0.78f, 0.72f, 0.58f, 1.0f, 1); }
            snprintf(b_, sizeof b_, "BLOOD ECHOES  %d", g_echoes); mn_fa(b_, px + 8, py + 98.0f, 20.0f, 0.78f, 0.72f, 0.58f, 1.0f, 1);
            snprintf(b_, sizeof b_, "COST  %d", np_ ? cost_ : lvl_cost(stat_level())); mn_fa(b_, px + 8, py + 128.0f, 20.0f, np_ && g_echoes < cost_ ? 0.9f : 0.78f, np_ && g_echoes < cost_ ? 0.4f : 0.72f, np_ && g_echoes < cost_ ? 0.35f : 0.58f, 1.0f, 1);
            static const char *SN_[6] = { "VITALITY", "ENDURANCE", "STRENGTH", "SKILL", "BLOODTINGE", "ARCANE" };
            for (int i = 0; i < 7; i++) { float y = py + 172.0f + i * 44.0f; int sel = i == g_doll_sel;
                if (sel) { glDisable(GL_TEXTURE_2D); mn_bar((px - 14) * hud_k, (y - 10) * hud_k, (gw + 28) * hud_k, 38.0f * hud_k); }
                float cr = sel ? 1.0f : 0.68f, cg = sel ? 0.95f : 0.66f, cb = sel ? 0.8f : 0.58f;
                if (i < 6) { mn_fa(SN_[i], px + 8, y, 22.0f, cr, cg, cb, 1.0f, 1); if (g_doll_pend[i]) snprintf(b_, sizeof b_, "%d  >  %d", g_stat[i], g_stat[i] + g_doll_pend[i]); else snprintf(b_, sizeof b_, "%d", g_stat[i]);
                    float vw = mn_fa(b_, 0, 0, 22.0f, 0, 0, 0, 0, 0); mn_fa(b_, px + gw - vw, y, 22.0f, cr, cg, cb, 1.0f, 1); }
                else mn_fa(np_ ? "CONFIRM" : "CONFIRM  (CHOOSE A STAT)", px + 8, y, 22.0f, cr, cg, cb, 1.0f, 1); }
            mn_footer(px, Hh, "{D-PAD UP}{D-PAD DOWN}  MOVE      {D-PAD LEFT}{D-PAD RIGHT}  CHANGE      X  ADD / CONFIRM      O  BACK");
        }
    }
    if (g_dlg_open && g_dlg_n > 0) {      // eileen_npc: dialogue box
        glDisable(GL_TEXTURE_2D);
        float sw_ = RES_W / hud_k, sh_ = RES_H / hud_k, pw = sw_ - 100.0f, ph = 136.0f, px = 50.0f, py = sh_ - ph - 34.0f;
        hud_rect(px * hud_k, py * hud_k, pw * hud_k, ph * hud_k, 0, 0, 0, 0.82f);
        fa_run(g_dlg_spk[g_dlg_i] ? g_dlg_spk[g_dlg_i] : g_dlg_name, px + 22.0f, py + 12.0f, 20.0f, 0.9f, 0.8f, 0.55f, 1.0f, 1);
        const char *p_ = g_dlg[g_dlg_i]; char ln[200]; float ly = py + 46.0f; int guard = 0;
        while (*p_ && guard++ < 6) {
            int len = 0, pos = 0;
            for (;;) {      // the longest run of whole words that still fits the box
                const char *q = p_ + pos; while (*q && *q != ' ') q++;
                int end = (int)(q - p_); if (end > 190) end = 190;
                char t_[200]; memcpy(t_, p_, end); t_[end] = 0;
                if (len > 0 && fb_run(t_, 0, 0, 21.0f, 1, 1, 1, 1, 0) > pw - 50.0f) break;
                len = end; if (!*q) break; pos = end + 1;
            }
            memcpy(ln, p_, len); ln[len] = 0;
            fb_run(ln, px + 22.0f, ly, 21.0f, 0.95f, 0.92f, 0.82f, 1.0f, 1); ly += 32.0f;
            p_ += len; while (*p_ == ' ') p_++;
        }
        if (GL_ASK) fb_run("{X}  Help her        {O}  Refuse", px + 22.0f, py + ph - 38.0f, 18.0f, 0.95f, 0.85f, 0.6f, 1.0f, 1);
        else { float pu = 0.6f + 0.4f * sinf(tsec_hud * 6.0f); fb_run(g_dlg_i + 1 < g_dlg_n ? ">" : "{X}", px + pw - 40.0f, py + ph - 38.0f, 18.0f, pu, pu, pu * 0.8f, 1.0f, 1); }
        glDisable(GL_TEXTURE_2D);
    }
    if (g_wm_open) {      // tombstone menu, laid out like the title menu: the title picture dimmed behind it, a plain serif list, a faint light bar that slides to the picked entry
        float sw_ = RES_W / hud_k, sh_ = RES_H / hud_k; const int vis = 9; const float rowh = 30.0f, cap = 17.0f;
        int top = g_wm_sel - vis / 2; if (top > g_wm_n - vis) top = g_wm_n - vis; if (top < 0) top = 0;
        glEnable(GL_TEXTURE_2D); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
glDisable(GL_TEXTURE_2D); hud_rect(0, 0, (float)RES_W, (float)RES_H, 0.0f, 0.0f, 0.0f, 0.72f); glEnable(GL_TEXTURE_2D);
        { float hw_ = fb_run(g_wm_mode ? "Modes" : "Lanterns", 0, 0, 24.0f, 0, 0, 0, 0, 0); fb_run(g_wm_mode ? "Modes" : "Lanterns", sw_ * 0.5f - hw_ * 0.5f, sh_ * 0.14f, 24.0f, 0.95f, 0.88f, 0.7f, 1.0f, 1); }
        glDisable(GL_TEXTURE_2D); hud_rect((sw_ * 0.5f - 150.0f) * hud_k, (sh_ * 0.14f + 38.0f) * hud_k, 300.0f * hud_k, 1.0f * hud_k, 0.75f, 0.66f, 0.45f, 0.7f); glEnable(GL_TEXTURE_2D);
        float y0 = sh_ * 0.30f;
        for (int r = 0; r < vis && top + r < g_wm_n; r++) {
            int i = top + r; char t[96]; const char *nm_ = wm_nice(g_wm[i].map); int cn_ = 0; for (int q_ = 0; q_ < g_wm_n; q_++) if (!strcasecmp(g_wm[q_].map, g_wm[i].map) && g_wm[q_].n > 0) cn_++;      /* lamp_names: player-facing map names; the number only when a map has several lanterns */
            if (g_wm_mode) snprintf(t, sizeof t, "%s", g_md_txt[i & 1]); else if (g_wm[i].n > 0) { if (nm_ && cn_ <= 1) snprintf(t, sizeof t, "%s", nm_); else snprintf(t, sizeof t, "%s %d", nm_ ? nm_ : g_wm[i].map, g_wm[i].n); } else snprintf(t, sizeof t, "%s spawn", nm_ ? nm_ : g_wm[i].map);
            float ry = y0 + r * rowh, tw_ = fb_run(t, 0, 0, cap, 0, 0, 0, 0, 0); int on = i == g_wm_sel;
            if (on) { static float sel_w = 0.0f, sel_y = 0.0f; float bw_ = tw_ + 70.0f;
                if (sel_w <= 0.0f || fabsf(sel_y - ry) > 300.0f) { sel_w = bw_; sel_y = ry; } else { sel_w += (bw_ - sel_w) * 0.35f; sel_y += (ry - sel_y) * 0.35f; }
                glDisable(GL_TEXTURE_2D);
                hud_rect((sw_ * 0.5f - sel_w * 0.5f) * hud_k, (sel_y - 6.0f) * hud_k, sel_w * hud_k, (cap + 12.0f) * hud_k, 0.85f, 0.78f, 0.6f, 0.13f);
                hud_rect((sw_ * 0.5f - sel_w * 0.5f) * hud_k, (sel_y - 6.0f) * hud_k, sel_w * hud_k, 1.0f * hud_k, 0.9f, 0.84f, 0.66f, 0.35f); hud_rect((sw_ * 0.5f - sel_w * 0.5f) * hud_k, (sel_y + cap + 5.0f) * hud_k, sel_w * hud_k, 1.0f * hud_k, 0.9f, 0.84f, 0.66f, 0.35f);
                glEnable(GL_TEXTURE_2D); }
            fb_run(t, sw_ * 0.5f - tw_ * 0.5f + 1.0f, ry + 1.0f, cap, 0.0f, 0.0f, 0.0f, 0.7f, 1);
            if (on) fb_run(t, sw_ * 0.5f - tw_ * 0.5f, ry, cap, 1.0f, 0.97f, 0.86f, 1.0f, 1); else fb_run(t, sw_ * 0.5f - tw_ * 0.5f, ry, cap, 0.72f, 0.7f, 0.66f, 0.9f, 1);
        }
        if (g_lampoff_t > 0.0f) { const char *m_ = "the lamp isn't functional for now"; float mw_ = fb_run(m_, 0, 0, 20.0f, 0, 0, 0, 0, 0), al_ = g_lampoff_t < 0.5f ? g_lampoff_t / 0.5f : 1.0f; fb_run(m_, sw_ * 0.5f - mw_ * 0.5f + 1.0f, sh_ - 112.0f, 20.0f, 0.0f, 0.0f, 0.0f, 0.8f * al_, 1); fb_run(m_, sw_ * 0.5f - mw_ * 0.5f, sh_ - 113.0f, 20.0f, 0.96f, 0.82f, 0.5f, al_, 1); }
        { const char *h_ = g_wm_mode ? "{D-PAD UP}{D-PAD DOWN}  Move      {X}  Select      {O}  Back" : "{D-PAD UP}{D-PAD DOWN}  Move      {X}  Travel      {O}  Back"; float hw_ = fb_run(h_, 0, 0, 12.0f, 0, 0, 0, 0, 0); fb_run(h_, sw_ * 0.5f - hw_ * 0.5f, sh_ - 40.0f, 12.0f, 0.75f, 0.75f, 0.78f, 0.6f, 1); }
        glDisable(GL_TEXTURE_2D);
    }
    if ((g_prompt_x || g_prompt) && !g_wm_open && !g_inv_open && !g_dlg_open && !g_doll_ui && !g_gh_ui && !g_shop_ui && !g_up_ui && !g_lamp_ui && !g_store_ui && ui_ok && ui_get("T_FaceButtonCross")) {      // pick-up hint: the original Cross button art
        glEnable(GL_TEXTURE_2D); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        float sz = 64.0f, pulse = 0.75f + 0.25f * sinf(tsec_hud * 6.0f), cxp = RES_W / hud_k * 0.5f;
        ui_quad("T_FaceButtonCross", cxp - sz * 0.5f, RES_H / hud_k * 0.76f, sz, sz, 1.0f, pulse, pulse, pulse, 1.0f);
    }
    const UiTex *pbt = NULL;           // (the interact hint is the Cross button now)
    if (pbt) {                                         // interact hint: the original D-pad-down button art
        glEnable(GL_TEXTURE_2D); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        float sz = 64.0f, pulse = 0.75f + 0.25f * sinf(tsec_hud * 6.0f);
        ui_quad("T_D-padDown", RES_W / hud_k * 0.5f - sz * 0.5f - (g_prompt_x ? 40.0f : 0.0f), RES_H / hud_k * 0.76f, sz, sz, 1.0f, pulse, pulse, pulse, 1.0f);
    } else if (g_prompt && !(ui_ok && ui_get("T_FaceButtonCross"))) {                             // no button art: a D-pad glyph with the down arm lit
        glDisable(GL_TEXTURE_2D);
        float a = 9.0f * hud_k, cx = RES_W * 0.5f, cy = RES_H * 0.80f, pulse = 0.65f + 0.35f * sinf(tsec_hud * 6.0f);
        hud_rect(cx - 1.5f*a - 2, cy - 0.5f*a - 2, 3*a + 4, a + 4, 0, 0, 0, 0.8f);
        hud_rect(cx - 0.5f*a - 2, cy - 1.5f*a - 2, a + 4, 3*a + 4, 0, 0, 0, 0.8f);
        hud_rect(cx - 1.5f*a, cy - 0.5f*a, 3*a, a, 0.35f, 0.35f, 0.35f, 1);
        hud_rect(cx - 0.5f*a, cy - 1.5f*a, a, 3*a, 0.35f, 0.35f, 0.35f, 1);
        hud_rect(cx - 0.5f*a, cy + 0.5f*a, a, a, 0.95f * pulse, 0.9f * pulse, 0.75f * pulse, 1);
    }

    int menu_up = g_gh_ui || g_doll_ui || g_shop_ui || g_up_ui || g_lamp_ui || g_store_ui; g_hud_menu = menu_up;      // hud_hide: while the Doll's, the shop's, the workbench's or the lantern's menu is open the normal HUD is hidden
    if (menu_up) { glDisable(GL_TEXTURE_2D); }
    else if (ui_ok) {
        glEnable(GL_TEXTURE_2D); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        // health bar (25,25, 275x28): black back, orange rally, red fill, glow at the tip
        ui_quad("healthBg", 25, 25, 275, 28, 1.0f, 1, 1, 1, 1);
        ui_quad("staminaFg", 25, 25, 275, 28, ghost, 1, 1, 1, 1);
        ui_quad("healthFg", 25, 25, 275, 28, hpf, 1, 1, 1, 1);
        if (hpf > 0.02f && hpf < 0.999f) ui_quad("healthglow", 25 + 275 * hpf - 5.6f, 23, 16, 32, 1.0f, 1, 1, 1, 1);
        // stamina bar (25,59, 180x28)
        ui_quad("healthBg", 25, 59, 180, 28, 1.0f, 1, 1, 1, 0.55f);
        { static float sg_ = 1.0f, sw_ = 0.0f, ls_ = 1.0f;      // like the health bar: what you just spent shows orange for a moment, then drains away; a white tip marks the end of the bar
          if (stf < ls_ - 0.002f) sw_ = 0.45f; ls_ = stf;
          if (stf >= sg_) { sg_ = stf; sw_ = 0.0f; } else if (sw_ > 0.0f) sw_ -= dt; else { sg_ -= 0.9f * dt; if (sg_ < stf) sg_ = stf; }
          if (sg_ > stf + 0.003f) ui_quad("staminaFg", 25, 59, 180, 28, sg_, 1, 1, 1, 1);
          ui_quad("staminaFg", 25, 59, 180, 28, stf, stf < 0.2f ? 1.0f : 0.35f, stf < 0.2f ? 0.6f : 0.95f, stf < 0.2f ? 0.6f : 0.45f, 1);
          if (stf > 0.02f && stf < 0.999f) ui_quad("healthglow", 25 + 180 * stf - 5.6f, 57, 16, 32, 1.0f, 1, 1, 1, 1); }
        // item slots: blood vials and quicksilver bullets are permanently equipped; the quick item (D-pad up cycles it) has its own box below them
        ui_quad("T_FrameTransp", 25, 95, 75, 75, 1.0f, 0.5f, 0.5f, 0.5f, 1);
        ui_quad("T_IconBloodVial", 30, 100, 64, 64, 1.0f, 1, 1, 1, 1);
        hud_number(vials, 95, 148, 3.5f, 1, 1, 1);
        ui_quad("T_FrameTransp", 123, 95, 75, 75, 1.0f, 0.5f, 0.5f, 0.5f, 1);
        ui_quad("T_QuicksilverBullet", 128, 100, 64, 64, 1.0f, 1, 1, 1, 1);
        hud_number(bullets, 193, 148, 3.5f, 1, 1, 1);
        if (inv_has_trans() && g_bxtra > 0) {      // bullet_trans: a small red +N under the bullet counter (N = extra bullets in hand; a dim +5 shows what SELECT would give)
            float fl_ = g_bt_flash > 0.0f ? g_bt_flash : 0.0f, al_ = g_bxtra > 0 ? 1.0f : 0.45f, rr_ = 1.0f, gg_ = 0.12f + 0.5f * fl_; int nn_ = g_bxtra > 0 ? g_bxtra : 5;
            char nb_[8]; snprintf(nb_, sizeof nb_, "%d", nn_); float s_ = 2.3f, nw_ = fa_run(nb_, 0, 0, 5.0f * s_, 0, 0, 0, 0, 0), pw_ = 5.0f * s_ * 0.8f, px_ = 193.0f - nw_ - 4.0f - pw_, py_ = 178.0f + 5.0f * s_ * 0.5f - pw_ * 0.5f, th_ = 2.4f;
            glDisable(GL_TEXTURE_2D); hud_rect((px_ + 1.0f) * hud_k, (py_ + pw_ * 0.5f - th_ * 0.5f + 1.0f) * hud_k, pw_ * hud_k, th_ * hud_k, 0, 0, 0, 0.85f * al_); hud_rect((px_ + pw_ * 0.5f - th_ * 0.5f + 1.0f) * hud_k, (py_ + 1.0f) * hud_k, th_ * hud_k, pw_ * hud_k, 0, 0, 0, 0.85f * al_);
            hud_rect(px_ * hud_k, (py_ + pw_ * 0.5f - th_ * 0.5f) * hud_k, pw_ * hud_k, th_ * hud_k, rr_, gg_, gg_, al_); hud_rect((px_ + pw_ * 0.5f - th_ * 0.5f) * hud_k, py_ * hud_k, th_ * hud_k, pw_ * hud_k, rr_, gg_, gg_, al_);
            glEnable(GL_TEXTURE_2D); hud_number(nn_, 193, 178, s_, rr_, gg_ * al_, gg_ * al_); }
        ui_quad("T_FrameTransp", 25, 185, 75, 75, 1.0f, 0.5f, 0.5f, 0.5f, 1);
        quick_ready();
        { InvRow qr; int have_q = quick_row(g_quick[g_quick_sel], vials, bullets, &qr);
          if (have_q) { inv_slot_icon(&qr, 25, 185, 75); glEnable(GL_TEXTURE_2D); hud_number(qr.n, 95, 238, 3.5f, 1, 1, 1); }      // hud_icons
          g_hud_q = have_q ? qr.n : -1; }
        // echoes (top right)
        {
            float rx = (RES_W / hud_k) - 25; int nd = 1; for (int e = echoes; e >= 10; e /= 10) nd++;
            hud_number(echoes, rx, 28, 6.0f, 1, 1, 1);
            if (g_echo_gain_t > 0.0f) { g_echo_gain_t -= dt; hud_number(g_echo_gain, rx, 72, 3.5f, 1.0f, 0.8f, 0.5f); }
            ui_quad("huntersymbol", rx - nd * 24.0f - 36, 14, 29, 39, 1.0f, 1, 1, 1, 1);
        }
        { float rx_ = (RES_W / hud_k) - 25; int nd_ = 1; for (int e = g_insight; e >= 10; e /= 10) nd_++; hud_number(g_insight, rx_, 112, 3.5f, 0.85f, 0.78f, 0.62f); ui_quad("T_insighticon", rx_ - nd_ * 14.0f - 38, 104, 32, 32, 1.0f, 1, 1, 1, 1); }      // hud_insight: the insight icon and number, always shown under the echoes
        if (lsx >= 0.0f) { eye_hud(lsx / hud_k, lsy / hud_k, dt); ui_quad("T_lockon", lsx / hud_k - 55.0f, lsy / hud_k - 55.0f, 110, 110, 1.0f, 1, 1, 1, 1); } else eye_reset();   /* lock-on marker, with the echo eye pulsing round it */
        if (ehpf >= 0.0f) {                               // enemy health (bottom right, like CanvasEnemyInfo)
            float bx = (RES_W / hud_k) - 50 - 300, by = (RES_H / hud_k) - 26 - 28 - 20;
            ui_quad("healthBg", bx, by, 300, 28, 1.0f, 1, 1, 1, 1);
            ui_quad("healthFg", bx, by, 300, 28, ehpf, 1, 1, 1, 1);
            if (edmg > 0) hud_number(edmg, bx + 300, by - 40, 5.0f, 1.0f, 0.85f, 0.6f);
            if (g_en_name[0]) { float sz_ = 21.0f, w_ = fb_run(g_en_name, 0, 0, sz_, 0, 0, 0, 0, 0); if (w_ > 292.0f) { sz_ *= 292.0f / w_; w_ = 292.0f; } fb_run(g_en_name, bx + 300 - w_, by - 4 - sz_, sz_, 0.9f, 0.85f, 0.8f, 1.0f, 1); }      // eileen_name: small enough to sit over the bar
        }
    } else {
        // fallback (no ui.bin): plain bars
        glDisable(GL_TEXTURE_2D); glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        float x = 25 * hud_k, y = 25 * hud_k, hw = 275 * hud_k, sw = 180 * hud_k, bh = 28 * hud_k;
        hud_rect(x - 2, y - 2, hw + 4, bh + 4, 0, 0, 0, 0.75f);
        hud_rect(x, y, hw * hpf, bh, 0.78f, 0.10f, 0.10f, 1.0f);
        hud_rect(x, y + 34 * hud_k, sw * stf, bh, 0.85f, 0.55f, 0.2f, 1.0f);
    }
    if (!menu_up) {      // poison_sys / frenzy_sys: status icons top middle (poison left, frenzy right when both are showing), a meter under each
        int pz_ = g_pois_build > 0.0f || g_pois_t > 0.0f, fz_ = g_fren > 0.0f;
        float cx_ = RES_W / hud_k * 0.5f;
        for (int k_ = 0; k_ < 2; k_++) {
            if (!(k_ == 0 ? pz_ : fz_)) continue;
            float f_ = k_ == 0 ? (g_pois_t > 0.0f ? g_pois_t / g_pcfg[3] : g_pois_build / g_pcfg[0]) : g_fren / 100.0f; if (f_ > 1.0f) f_ = 1.0f;
            float c_ = (pz_ && fz_) ? cx_ + (k_ == 0 ? -80.0f : 80.0f) : cx_;
            float a_ = k_ == 0 ? (g_pois_t > 0.0f ? 1.0f : 0.55f + 0.45f * f_) : 0.55f + 0.45f * f_;
            if (ui_ok) ui_quad(k_ == 0 ? "T_Icon_SEPoison" : "T_Icon_SEFrenzy", c_ - 36, 16, 72, 72, 1.0f, 1, 1, 1, a_);
            glDisable(GL_TEXTURE_2D); glDisableClientState(GL_TEXTURE_COORD_ARRAY);
            hud_rect((c_ - 60) * hud_k, 94 * hud_k, 120 * hud_k, 7 * hud_k, 0, 0, 0, 0.7f);
            if (k_ == 0) hud_rect((c_ - 60) * hud_k, 94 * hud_k, 120 * hud_k * f_, 7 * hud_k, g_pois_t > 0.0f ? 0.7f : 0.45f, 0.15f, g_pois_t > 0.0f ? 0.9f : 0.6f, 1.0f);
            else hud_rect((c_ - 60) * hud_k, 94 * hud_k, 120 * hud_k * f_, 7 * hud_k, 0.95f, 0.8f - 0.5f * f_, 0.35f - 0.2f * f_, 1.0f);
            if (ui_ok) { glEnable(GL_TEXTURE_2D); glEnableClientState(GL_TEXTURE_COORD_ARRAY); }
        }
    }
    boss_hud(dt);
    if (g_pe_on && g_pe_txt[0]) fa_run(g_pe_txt, 24.0f, RES_H / hud_k - 70.0f, 20.0f, 1.0f, 0.95f, 0.7f, 1.0f, 1);
    if ((g_oe_on || g_ep_on) && g_oe_txt[0]) { char l1_[120]; const char *nl_ = strchr(g_oe_txt, '\n'); size_t n1_ = nl_ ? (size_t)(nl_ - g_oe_txt) : strlen(g_oe_txt); if (n1_ > 119) n1_ = 119; memcpy(l1_, g_oe_txt, n1_); l1_[n1_] = 0;      /* obj_editor / enemy_placer */
        fa_run(l1_, 24.0f, RES_H / hud_k - (nl_ ? 92.0f : 70.0f), 20.0f, 1.0f, 0.95f, 0.7f, 1.0f, 1); if (nl_) fa_run(nl_ + 1, 24.0f, RES_H / hud_k - 66.0f, 16.0f, 0.85f, 0.85f, 0.85f, 1.0f, 1); }
    if (g_te_on && g_te_txt[0]) { { char l1_[100]; const char *nl_ = strchr(g_te_txt, '\n'); size_t n1_ = nl_ ? (size_t)(nl_ - g_te_txt) : strlen(g_te_txt); if (n1_ > 99) n1_ = 99; memcpy(l1_, g_te_txt, n1_); l1_[n1_] = 0; fa_run(l1_, 24.0f, RES_H / hud_k - 76.0f, 18.0f, 1.0f, 0.95f, 0.7f, 1.0f, 1); if (nl_) fa_run(nl_ + 1, 24.0f, RES_H / hud_k - 50.0f, 14.0f, 0.85f, 0.82f, 0.66f, 1.0f, 1); } glDisable(GL_TEXTURE_2D); { float cx_ = RES_W * 0.5f, cy_ = RES_H * 0.5f; hud_rect(cx_ - 9.0f, cy_ - 1.0f, 18.0f, 2.0f, 1, 1, 0.6f, 0.9f); hud_rect(cx_ - 1.0f, cy_ - 9.0f, 2.0f, 18.0f, 1, 1, 0.6f, 0.9f); } }
    if (g_inv_open) inv_draw(vials, bullets);
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
    glColor4f(1, 1, 1, 1);
    glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D); glEnable(GL_DEPTH_TEST); glEnable(GL_FOG); glEnable(GL_ALPHA_TEST);
}

