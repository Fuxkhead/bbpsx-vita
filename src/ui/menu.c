// ui/menu.c: START menu, storage, workshop
static void mn_slot(float sx, float sy, float S, int sel) {
    { const UiTex *ms_ = ic_get("M_Slot");      // menu_art: the ornate slot frame (menuart.bin); the picked slot is bright with a gold edge, the others are dimmed
      if (ms_) { ic_quad(ms_, sx, sy, S, S); glDisable(GL_TEXTURE_2D);
        float X = sx * hud_k, Y = sy * hud_k, Z = S * hud_k;
        if (!sel) hud_rect(X, Y, Z, Z, 0.0f, 0.0f, 0.0f, 0.38f);
        else { float b = 2.5f * hud_k; hud_rect(X - b, Y - b, Z + 2 * b, b, 0.95f, 0.82f, 0.45f, 1); hud_rect(X - b, Y + Z, Z + 2 * b, b, 0.95f, 0.82f, 0.45f, 1); hud_rect(X - b, Y, b, Z, 0.95f, 0.82f, 0.45f, 1); hud_rect(X + Z, Y, b, Z, 0.95f, 0.82f, 0.45f, 1); }
        return; } }
    glEnable(GL_TEXTURE_2D); ui_quad("T_FrameHighlightYellow", sx, sy, S, S, 1.0f, sel ? 1.0f : 0.55f, sel ? 0.92f : 0.48f, sel ? 0.7f : 0.38f, 1.0f);
    if (sel) { glDisable(GL_TEXTURE_2D); float b = 3.0f * hud_k, X = sx * hud_k, Y = sy * hud_k, Z = S * hud_k;
        hud_rect(X - b, Y - b, Z + 2 * b, b, 0.95f, 0.8f, 0.4f, 1); hud_rect(X - b, Y + Z, Z + 2 * b, b, 0.95f, 0.8f, 0.4f, 1);
        hud_rect(X - b, Y, b, Z, 0.95f, 0.8f, 0.4f, 1); hud_rect(X + Z, Y, b, Z, 0.95f, 0.8f, 0.4f, 1); }
}
static void mn_tc(const char *src, char *dst, int cap) {      // menu_style: ALL CAPS menu text -> the title menu's Capitalised words; lone X / O / L1 / R1 become button icons
    int o = 0, inb = 0; const char *p = src;
    while (*p && o < cap - 8) {
        if (*p == '{') inb = 1; if (inb) { dst[o++] = *p; if (*p == '}') inb = 0; p++; continue; }
        if (isalnum((unsigned char)*p)) { const char *q = p; while (isalnum((unsigned char)*q) || *q == '\'') q++; int len = (int)(q - p);
            int btn = (len == 1 && (*p == 'X' || *p == 'O')) || (len == 2 && (!strncmp(p, "L1", 2) || !strncmp(p, "R1", 2)));
            if (btn) { dst[o++] = '{'; for (int k = 0; k < len; k++) dst[o++] = p[k]; dst[o++] = '}'; }
            else for (int k = 0; k < len && o < cap - 2; k++) { char c = p[k]; int first = k == 0 || (k > 0 && p[k - 1] == '/'); dst[o++] = first ? c : (c >= 'A' && c <= 'Z' ? c + 32 : c); }
            p = q; continue; }
        dst[o++] = *p++;
    }
    dst[o] = 0;
}
static void mn_bar(float x, float y, float w, float h) {      // menu_style: the faint light bar with two hair lines, as under the picked entry in the title menu
    glDisable(GL_TEXTURE_2D);
    hud_rect(x, y, w, h, 0.85f, 0.78f, 0.6f, 0.13f);
    hud_rect(x, y, w, 1.0f * hud_k, 0.9f, 0.84f, 0.66f, 0.35f); hud_rect(x, y + h - 1.0f * hud_k, w, 1.0f * hud_k, 0.9f, 0.84f, 0.66f, 0.35f);
}
static void mn_frame(float px, float py, float gw, float W, float Hh, const char *title) {      // menu_style: the world dimmed, the title centred in the title menu's serif with a short gold rule (same look as the tombstone and title menus)
    glEnableClientState(GL_TEXTURE_COORD_ARRAY); glDisable(GL_TEXTURE_2D);
    hud_rect(0, 0, RES_W, RES_H, 0, 0, 0, 0.72f);
    char tb_[96]; mn_tc(title, tb_, sizeof tb_); float tw_ = fb_run(tb_, 0, 0, 24.0f, 0, 0, 0, 0, 0);
    fb_run(tb_, W * 0.5f - tw_ * 0.5f, py - 8.0f, 24.0f, 0.95f, 0.88f, 0.7f, 1.0f, 1);
    glDisable(GL_TEXTURE_2D);
    hud_rect((W * 0.5f - 150.0f) * hud_k, (py + 30.0f) * hud_k, 300.0f * hud_k, 1.0f * hud_k, 0.75f, 0.66f, 0.45f, 0.7f);
    (void)gw;
}
static void mn_sc(const char *src, char *dst, int cap) {      // menu_style: ALL CAPS description -> normal sentence case (capital after a full stop, names kept)
    static const char *NM[] = { "Hunter's Dream", "Hunter's Workshop", "Hunter's Mark", "Gehrman", "Yharnam", "Eileen", "Djura", "Gascoigne", "Micolash", "Henryk", "Ludwig", "Bloodborne", "Doll", "Messenger", "Cleric", "Blood Echoes", "Insight", "Cainhurst", "Byrgenwerth", "Hemwick", "Blades of Mercy", "Saw Cleaver", "Threaded Cane", "Hunter Axe", "Ludwig's", "Kirkhammer", "Bone Ash", "Moonlight Sword" };
    int o = 0, cn = 1, inb = 0;
    for (const char *p = src; *p && o < cap - 2; p++) {
        char c = *p; if (c == '{') inb = 1;
        if (inb) { dst[o++] = c; if (c == '}') inb = 0; continue; }
        if (c >= 'A' && c <= 'Z') { int lone = !((p > src && isalpha((unsigned char)p[-1])) || isalpha((unsigned char)p[1])); dst[o++] = (cn || (lone && c == 'I')) ? c : c + 32; cn = 0; }
        else if (c >= 'a' && c <= 'z') { dst[o++] = cn ? c - 32 : c; cn = 0; }
        else { dst[o++] = c; if (c == '\n') cn = 1; else if ((c == '.' || c == '!' || c == '?') && (p[1] == ' ' || p[1] == '\n' || !p[1])) cn = 1; else if (c != ' ' && c != '"' && c != '(') cn = 0; }
    }
    dst[o] = 0;
    for (unsigned k = 0; k < sizeof NM / sizeof NM[0]; k++) { size_t L = strlen(NM[k]); for (char *q = dst; *q; q++) if (!strncasecmp(q, NM[k], L) && !isalpha((unsigned char)q[L]) && (q == dst || !isalpha((unsigned char)q[-1]))) memcpy(q, NM[k], L); }
}
static void mn_lines(const char *d, float x, float y, float cap, float step, float maxw) {      // description text in the menu serif, sentence case; honours \n and word-wraps to maxw (hud units)
    static char sc[1200]; mn_sc(d, sc, sizeof sc); const float sz = cap * 0.92f;
    char ln[160]; int k = 0; const char *q = sc;
    while (*q) {
        while (*q == ' ') q++;
        if (*q == '\n') { q++; y += step; continue; }
        k = 0; const char *lastsp = NULL; int lastk = 0;
        for (; *q && *q != '\n' && k < 150; q++) { ln[k++] = *q; ln[k] = 0; if (*q == ' ') { lastsp = q; lastk = k - 1; } else if (fb_run(ln, 0, 0, sz, 0, 0, 0, 0, 0) > maxw && lastsp) { k = lastk; q = lastsp; break; } }
        ln[k] = 0; fb_run(ln, x, y, sz, 0.86f, 0.82f, 0.72f, 1.0f, 1); y += step;
        if (*q == '\n') q++;
    }
}
static void mn_panel(float dx, float dy, float dw, float dh) { glDisable(GL_TEXTURE_2D); hud_rect(dx * hud_k, dy * hud_k, dw * hud_k, dh * hud_k, 0.0f, 0.0f, 0.0f, 0.45f); }
static void mn_footer(float px, float Hh, const char *t) { char b_[200]; mn_tc(t, b_, sizeof b_); float W_ = RES_W / hud_k; float hw_ = fb_run(b_, 0, 0, 12.0f, 0, 0, 0, 0, 0); fb_run(b_, W_ * 0.5f - hw_ * 0.5f, Hh - 40.0f, 12.0f, 0.75f, 0.75f, 0.78f, 0.6f, 1); glDisable(GL_TEXTURE_2D); (void)px; }

static float mn_fa(const char *str, float x, float y, float capH, float r, float g, float b, float a, int draw) {      // menu_style: the same call as fa_run, but the text is drawn in the menu serif in Capitalised words
    char t_[200]; mn_tc(str, t_, sizeof t_); return fb_run(t_, x, y, capH * 0.88f, r, g, b, a, draw);
}
static int store_rows(int *kd, int *ix) {      // storage: every weapon / hat / garb you own, carried or kept; then your items
    int n = 0;
    for (int w = 0; w < NWPN; w++) if (w != 3 && (g_wown[w] || g_wstore[w])) { kd[n] = 0; ix[n++] = w; }
    for (int k = 1; k < 10; k++) if (g_att_own[0][k] || g_astore[0][k]) { kd[n] = 1; ix[n++] = k; }
    for (int k = 0; k < 8; k++) if (k != 6 && (g_att_own[1][k] || g_astore[1][k])) { kd[n] = 2; ix[n++] = k; }
    for (int i = 0; i < MAX_INV && n < 120; i++) if (g_inv[i].n > 0 && g_inv[i].key[0]) { kd[n] = 3; ix[n++] = i; }      // item_store: what is in your bag (X stores it)
    for (int i = 0; i < MAX_INV && n < 120; i++) if (g_istore[i].n > 0) { kd[n] = 4; ix[n++] = i; }      // item_store: what is already stored (X takes it back)
    return n;
}
static void store_draw(void) {
    float W = RES_W / hud_k, Hh = RES_H / hud_k; float px = W * 0.10f, py = Hh * 0.13f, gw = W * 0.80f;
    mn_frame(px, py, gw, W, Hh, "ITEM STORAGE");
    int kd[128], ix[128]; int n = store_rows(kd, ix); if (g_store_sel >= n) g_store_sel = n > 0 ? n - 1 : 0;
    const int vis = 7; int top = g_store_sel - vis / 2; if (top > n - vis) top = n - vis; if (top < 0) top = 0;
    if (n == 0) mn_fa("NOTHING TO STORE", px + 8, py + 74.0f, 24.0f, 0.7f, 0.66f, 0.58f, 1.0f, 1);
    for (int r = 0; r < vis && top + r < n; r++) { int i = top + r; float y = py + 70.0f + r * 46.0f; int sel = i == g_store_sel;
        int st = kd[i] == 0 ? g_wstore[ix[i]] : (kd[i] >= 3 ? kd[i] == 4 : g_astore[kd[i] - 1][ix[i]]);
        char nmb_[48]; const char *nm = kd[i] == 0 ? WPN[ix[i]].name : (kd[i] == 1 ? ATT_HAT_N[ix[i]] : (kd[i] == 2 ? ATT_BODY_N[ix[i]] : NULL));
        if (kd[i] >= 3) { const InvSlot *q_ = kd[i] == 3 ? &g_inv[ix[i]] : &g_istore[ix[i]]; if (q_->n > 1) snprintf(nmb_, sizeof nmb_, "%s X%d", q_->label, q_->n); else snprintf(nmb_, sizeof nmb_, "%s", q_->label); nm = nmb_; }
        if (sel) { glDisable(GL_TEXTURE_2D); mn_bar((px - 14) * hud_k, (y - 10) * hud_k, (gw + 28) * hud_k, 42.0f * hud_k); }
        float cr = sel ? 1.0f : 0.68f, cg = sel ? 0.95f : 0.66f, cb = sel ? 0.8f : 0.58f;
        mn_fa(nm, px + 8, y, 22.0f, cr, cg, cb, 1.0f, 1);
        const char *tx = st ? "STORED" : "CARRIED"; float vw = mn_fa(tx, 0, 0, 20.0f, 0, 0, 0, 0, 0); mn_fa(tx, px + gw - vw, y + 2, 20.0f, st ? 0.62f : cr, st ? 0.78f : cg, st ? 0.9f : cb, 1.0f, 1); }
    mn_footer(px, Hh, "{D-PAD UP}{D-PAD DOWN}  MOVE      X  STORE OR TAKE      O  BACK");
}
static const char *MN_WPN_S[4] = { "RIGHT HAND 1", "RIGHT HAND 2", "LEFT HAND 1", "LEFT HAND 2" };
static const char *MN_ATT[4] = { "HUNTER HAT", "HUNTER GARB", "HUNTER GLOVES", "HUNTER TROUSERS" }, *MN_ATT_A[4] = { "HAT", "GARB", "ARM", "LEG" }, *MN_ATT_S[4] = { "HEAD", "CHEST", "", "" };
static const char *MN_TOP[3] = { "ITEMS", "STATUS", "SYSTEM" }, *MN_TOP_D[3] = { "Look through everything you carry.", "Your hunter at a glance.", "Change the graphics and controls, or exit to the main menu." };

static void inv_draw_equip(int vials, int bullets) {
    float W = RES_W / hud_k, Hh = RES_H / hud_k; const float S = 84.0f, G = 12.0f, RG = 10.0f;
    float px = W * 0.085f, py = Hh * 0.13f, gw = 6 * (S + G) - G, ty = py + 64.0f;
    mn_frame(px, py, gw, W, Hh, "INVENTORY");
    static const int NC[4] = { 3, 4, 2, 6 };
    for (int r = 0; r < 4; r++) for (int c = 0; c < NC[r]; c++) {
        float sx = px + c * (S + G), sy = ty + r * (S + G + RG); int sel = r == g_mn_row && c == g_mn_col;
        mn_slot(sx, sy, S, sel);
        glEnable(GL_TEXTURE_2D);
        if (r == 0) { const UiTex *tt_ = ic_get(c == 0 ? "M_TabItems" : (c == 1 ? "M_TabStatus" : "M_TabSystem"));
            if (tt_) { ic_quad(tt_, sx + S * 0.09f, sy + S * 0.09f, S * 0.82f, S * 0.82f); if (!sel) { glDisable(GL_TEXTURE_2D); hud_rect((sx + S * 0.09f) * hud_k, (sy + S * 0.09f) * hud_k, S * 0.82f * hud_k, S * 0.82f * hud_k, 0.0f, 0.0f, 0.0f, 0.38f); } }
            else fa_run(MN_TOP[c], sx + 8.0f, sy + S * 0.5f - 7.0f, 13.0f, 0.92f, 0.85f, 0.66f, 1.0f, 1); }
        else if (r == 1) { if (g_eq[c] >= 0 && g_eq[c] < NWPN && ICON_WPN[g_eq[c]] && ic_get(ICON_WPN[g_eq[c]])) ic_quad(ic_get(ICON_WPN[g_eq[c]]), sx + 10, sy + 10, S - 20, S - 20); else if (g_eq[c] >= 0) { const char *ab = WPN[g_eq[c]].abbr; float cap = strlen(ab) > 4 ? 13.0f : 17.0f; fa_run(ab, sx + 8.0f, sy + S * 0.5f - cap * 0.5f, cap, 0.95f, 0.9f, 0.75f, 1.0f, 1); }
               else if (g_eq[c] < 0) slot_hint(c < 2 ? "T_IconCateg_RWeap" : "T_IconCateg_LWeap", sx, sy, S);      /* slot_hints: an empty slot shows, dimmed, what kind of thing goes in it */
               if (c == g_eq_r || c == g_eq_l) { glDisable(GL_TEXTURE_2D); hud_rect((sx + 6) * hud_k, (sy + S - 7) * hud_k, (S - 12) * hud_k, 3.0f * hud_k, 0.95f, 0.8f, 0.4f, 1); } }
        else if (r == 2 && (c == 0 ? ICON_HAT[g_att[0]] : ICON_BODY[g_att[1]]) && ic_get(c == 0 ? ICON_HAT[g_att[0]] : ICON_BODY[g_att[1]])) ic_quad(ic_get(c == 0 ? ICON_HAT[g_att[0]] : ICON_BODY[g_att[1]]), sx + 10, sy + 10, S - 20, S - 20);
        else if (r == 2 && ic_get("T_IconCateg_Attire")) slot_hint("T_IconCateg_Attire", sx, sy, S);      /* (a piece of attire with no picture of its own) */
        else if (r == 2) { const char *ab = c == 0 ? ATT_HAT_A[g_att[0]] : ATT_BODY_A[g_att[1]]; fa_run(ab, sx + (strlen(ab) > 3 ? 8.0f : 12.0f), sy + S * 0.5f - 8.0f, strlen(ab) > 3 ? 14.0f : 16.0f, 0.95f, 0.9f, 0.75f, 1.0f, 1); }
        else { InvRow qr; if (quick_row(g_quick[c], vials, bullets, &qr)) { inv_slot_icon(&qr, sx, sy, S); hud_number(qr.n, sx + S - 7, sy + S - 28, 2.6f, 1, 1, 1); } else slot_hint("T_IconCateg_Cons", sx, sy, S);
               if (c == g_quick_sel) { glDisable(GL_TEXTURE_2D); hud_rect((sx + 6) * hud_k, (sy + S - 7) * hud_k, (S - 12) * hud_k, 3.0f * hud_k, 0.95f, 0.8f, 0.4f, 1); } }
    }
    // the highlighted slot, described on the right
    float dx = px + gw + 56.0f, dw = W - dx - 60.0f, dh = 4 * (S + G + RG) - RG;
    if (dw > 200.0f) {
        mn_panel(dx, ty, dw, dh);
        const char *head = "", *name = "", *desc = ""; char sub[40] = ""; InvRow qr; memset(&qr, 0, sizeof qr);
        if (g_mn_row == 0) { head = "MENU"; name = MN_TOP[g_mn_col]; desc = MN_TOP_D[g_mn_col]; }
        else if (g_mn_row == 1) { head = MN_WPN_S[g_mn_col]; int w = g_eq[g_mn_col]; name = w >= 0 ? WPN[w].name : "EMPTY"; desc = w >= 0 ? WPN[w].desc : "Press {X} to choose a weapon for this slot.\n{D-PAD RIGHT} and {D-PAD LEFT} swap your hands in the field."; }
        else if (g_mn_row == 2) { head = MN_ATT_S[g_mn_col]; name = g_mn_col == 0 ? ATT_HAT_N[g_att[0]] : ATT_BODY_N[g_att[1]]; desc = "What your hunter wears.\nPress {X} to change it."; }
        else { head = "QUICK ITEM"; snprintf(sub, sizeof sub, "SLOT %d", g_mn_col + 1);
               if (quick_row(g_quick[g_mn_col], vials, bullets, &qr)) { name = qr.label; desc = inv_desc(&qr); } else { name = "EMPTY"; desc = "Press {X} to choose an item for this slot.\n{D-PAD UP} in the field uses the selected quick item.\nTap it twice to cycle."; } }
        fa_run(head, dx + 24, ty + 20, 18.0f, 0.74f, 0.68f, 0.52f, 1.0f, 1);
        fa_run(name, dx + 24, ty + 62, 28.0f, 0.95f, 0.88f, 0.68f, 1.0f, 1);
        if (sub[0]) fa_run(sub, dx + dw - 160.0f, ty + 20, 18.0f, 0.74f, 0.68f, 0.52f, 1.0f, 1);
        if (qr.label[0] && g_mn_row == 3) { char hb[24]; snprintf(hb, sizeof hb, "HELD %d", qr.n); fa_run(hb, dx + 24, ty + 112, 20.0f, 0.78f, 0.74f, 0.66f, 1.0f, 1); }
        glDisable(GL_TEXTURE_2D); hud_rect((dx + 24) * hud_k, (ty + 150) * hud_k, (dw - 48) * hud_k, 1.5f * hud_k, 0.6f, 0.52f, 0.36f, 0.8f);
        mn_lines(desc, dx + 24, ty + 168.0f, 18.0f, 32.0f, dw - 48.0f);
    }
    mn_footer(px, Hh, "{D-PAD UP}{D-PAD DOWN}  MOVE      X  SELECT      O  CLOSE");
}
static void inv_draw_items(int vials, int bullets) {
    float W = RES_W / hud_k, Hh = RES_H / hud_k;
    InvRow rows[MAX_INV + 3]; int n = inv_rows(rows, g_inv_tab, vials, bullets, g_mn_assign >= 10 ? g_mn_assign : (g_mn_assign >= 0 ? 1 : 0));
    if (g_inv_sel >= n) g_inv_sel = n > 0 ? n - 1 : 0;
    const float S = 84.0f, G = 12.0f; const int VIS = 3;
    float px = W * 0.085f, py = Hh * 0.13f, gw = INV_COLS * (S + G) - G;
    mn_frame(px, py, gw, W, Hh, g_mn_assign >= 20 ? "CHOOSE ATTIRE" : g_mn_assign >= 10 ? "CHOOSE A WEAPON" : g_mn_assign >= 0 ? "CHOOSE AN ITEM" : "ITEMS");
    float ty = py + 64.0f;
    if (g_mn_assign < 0) {
        const float TS = 66.0f, TG = 8.0f;      /* inv_categories: six smaller tabs, each with its category picture */
        for (int t = 0; t < INV_TABS; t++) {
            float sx = px + t * (TS + TG), sy_ = ty + (S - TS) * 0.5f; int on = t == g_inv_tab;
            mn_slot(sx, sy_, TS, on); glEnable(GL_TEXTURE_2D);
            const UiTex *tb_ = ic_get(INV_TAB_ICON[t]); if (!tb_) tb_ = t == 1 ? ic_get("T_KeyBasement") : (t == 2 ? ic_find("shard") : NULL);
            if (tb_) { ic_quad(tb_, sx + 7, sy_ + 7, TS - 14, TS - 14); if (!on) { glDisable(GL_TEXTURE_2D); hud_rect((sx + 7) * hud_k, (sy_ + 7) * hud_k, (TS - 14) * hud_k, (TS - 14) * hud_k, 0.04f, 0.03f, 0.03f, 0.45f); glEnable(GL_TEXTURE_2D); } }
            else if (t == 0) ui_quad("T_IconBloodVial", sx + 9, sy_ + 9, TS - 18, TS - 18, 1.0f, 1, 1, 1, on ? 1.0f : 0.55f);
            else { static const char *TA_[INV_TABS] = { "USE", "KEY", "STN", "R", "L", "ATT" }; fa_run(TA_[t], sx + 9.0f, sy_ + TS * 0.5f - 9.0f, 18.0f, 0.9f, 0.82f, 0.62f, on ? 1.0f : 0.5f, 1); }
        }
        { char tn_[48]; mn_tc(INV_TAB_NAME[g_inv_tab], tn_, sizeof tn_); fb_run(tn_, px + 4.0f, ty + S + 2.0f, 18.0f, 0.93f, 0.85f, 0.65f, 1.0f, 1); }      /* (the category name sits under the tab row, clear of the item panel on the right) */
    }
    float gy = ty + S + 34.0f; int selrow = g_inv_sel / INV_COLS, top = selrow - (VIS - 1); if (top < 0) top = 0;
    int rowsTotal = n > 0 ? (n - 1) / INV_COLS + 1 : 1; if (top > rowsTotal - 1) top = rowsTotal - 1; if (top < 0) top = 0;
    if (g_mn_assign >= 0) gy = ty;
    for (int r = 0; r < VIS; r++) for (int c = 0; c < INV_COLS; c++) {
        int i = (top + r) * INV_COLS + c; float sx = px + c * (S + G), sy = gy + r * (S + G);
        mn_slot(sx, sy, S, i == g_inv_sel);
        if (i < n) {
            inv_slot_icon(&rows[i], sx, sy, S);
            if (rows[i].kind == 3) fb_run("None", sx + 10, sy + S * 0.5f - 8.0f, 15.0f, 0.8f, 0.74f, 0.6f, 1.0f, 1);
            else if ((rows[i].kind == 4 || rows[i].kind == 5) && ic_row(&rows[i])) ic_quad(ic_row(&rows[i]), sx + 10, sy + 10, S - 20, S - 20);
            else if (rows[i].kind == 5) { const char *ab = ((g_mn_assign == 20 || rows[i].cat == 20) ? ATT_HAT_A : ATT_BODY_A)[atoi(rows[i].key)]; float cap = strlen(ab) > 3 ? 14.0f : 17.0f; fa_run(ab, sx + 8.0f, sy + S * 0.5f - cap * 0.5f, cap, 0.95f, 0.9f, 0.75f, 1.0f, 1); }
            else if (rows[i].kind == 4) { const char *ab = WPN[atoi(rows[i].key)].abbr; float cap = strlen(ab) > 4 ? 13.0f : 17.0f; fa_run(ab, sx + 8.0f, sy + S * 0.5f - cap * 0.5f, cap, 0.95f, 0.9f, 0.75f, 1.0f, 1); }
            else if (rows[i].kind || rows[i].n > 1) hud_number(rows[i].n, sx + S - 7, sy + S - 28, 2.6f, 1, 1, 1);
        }
    }
    if (rowsTotal > VIS) {
        glDisable(GL_TEXTURE_2D);
        if (top > 0) hud_rect((px + gw + 10) * hud_k, gy * hud_k, 5 * hud_k, 24 * hud_k, 0.8f, 0.7f, 0.5f, 0.9f);
        if (top + VIS < rowsTotal) hud_rect((px + gw + 10) * hud_k, (gy + VIS * (S + G) - G - 24) * hud_k, 5 * hud_k, 24 * hud_k, 0.8f, 0.7f, 0.5f, 0.9f);
    }
    float dx = px + gw + 56.0f, dw = W - dx - 60.0f;
    if (dw > 200.0f) {
        mn_panel(dx, ty, dw, gy + VIS * (S + G) - ty - G);
        if (g_inv_sel < n) {
            const InvRow *r = &rows[g_inv_sel];
            { char lb_[96]; mn_tc(r->label, lb_, sizeof lb_); fb_run(lb_, dx + 24, ty + 22, 26.0f, 0.95f, 0.88f, 0.68f, 1.0f, 1); }
            if (r->kind != 3 && r->kind != 4) { char hb[24]; snprintf(hb, sizeof hb, "Held %d", r->n); fb_run(hb, dx + 24, ty + 74, 18.0f, 0.78f, 0.74f, 0.66f, 1.0f, 1); }
            glDisable(GL_TEXTURE_2D); hud_rect((dx + 24) * hud_k, (ty + 108) * hud_k, (dw - 48) * hud_k, 1.5f * hud_k, 0.6f, 0.52f, 0.36f, 0.8f);
            mn_lines(inv_desc(r), dx + 24, ty + 126.0f, 18.0f, 32.0f, dw - 48.0f);
        } else fa_run("NOTHING HERE", dx + 24, ty + 22, 24.0f, 0.6f, 0.56f, 0.48f, 1.0f, 1);
    }
    mn_footer(px, Hh, g_mn_assign >= 0 ? "{D-PAD UP}{D-PAD DOWN}  MOVE      X  EQUIP      O  BACK" : "{D-PAD UP}{D-PAD DOWN}  MOVE      L1 R1  CHANGE TAB      X  USE      O  BACK");
}
static void inv_draw_status(void) {
    float W = RES_W / hud_k, Hh = RES_H / hud_k; float px = W * 0.085f, py = Hh * 0.13f, gw = 6 * 96.0f - 12.0f;
    mn_frame(px, py, gw, W, Hh, "STATUS");
    for (int i = 0; i < 7; i++) {
        float y = py + 84.0f + i * 62.0f;
        glDisable(GL_TEXTURE_2D); hud_rect((px - 10) * hud_k, (y + 46) * hud_k, (gw + 20) * hud_k, 1.0f * hud_k, 0.5f, 0.44f, 0.3f, 0.6f);
        fa_run(g_stat_l[i], px, y, 22.0f, 0.78f, 0.72f, 0.58f, 1.0f, 1);
        if (i == 6 && g_stat_pos[0]) fa_run(g_stat_pos, px, y + 27.0f, 16.0f, 0.62f, 0.78f, 0.62f, 1.0f, 1);
        float vw = fa_run(g_stat_v[i], 0, 0, 24.0f, 0, 0, 0, 0, 0); fa_run(g_stat_v[i], px + gw - vw, y, 24.0f, 0.97f, 0.92f, 0.78f, 1.0f, 1);
    }
    mn_footer(px, Hh, "O  BACK");
}
static void inv_draw_system(void) {
    float W = RES_W / hud_k, Hh = RES_H / hud_k; float px = W * 0.085f, py = Hh * 0.13f, gw = 6 * 96.0f - 12.0f;
    mn_frame(px, py, gw, W, Hh, g_sys_pg == 2 ? "EDITORS" : g_sys_pg ? "ADVANCED DISPLAY" : "SYSTEM");
    for (int i = 0; i < SYS_N; i++) {
        float stp_ = fminf(50.0f, (Hh - 80.0f - (py + 70.0f)) / (float)SYS_N);      // sys_fit: every row has to fit above the footer
        float y = py + 70.0f + i * stp_; int sel = i == g_sys_sel; char t_[96]; mn_tc(g_sys_txt[SYS_MAP[i]], t_, sizeof t_);
        float tw_ = fb_run(t_, 0, 0, 17.0f, 0, 0, 0, 0, 0), cx_ = W * 0.5f - tw_ * 0.5f;
        if (sel) mn_bar((W * 0.5f - (tw_ + 70.0f) * 0.5f) * hud_k, (y - 6.0f) * hud_k, (tw_ + 70.0f) * hud_k, 29.0f * hud_k);
        glEnable(GL_TEXTURE_2D); fb_run(t_, cx_ + 1.0f, y + 1.0f, 17.0f, 0, 0, 0, 0.7f, 1);
        if (sel) fb_run(t_, cx_, y, 17.0f, 1.0f, 0.97f, 0.86f, 1.0f, 1); else fb_run(t_, cx_, y, 17.0f, 0.72f, 0.7f, 0.66f, 0.9f, 1);
    }
    mn_footer(px, Hh, "{D-PAD UP}{D-PAD DOWN}  MOVE      X  SELECT      O  BACK");
}
static void inv_draw(int vials, int bullets) {
    if (g_mn_scr == 1) inv_draw_items(vials, bullets); else if (g_mn_scr == 2) inv_draw_status(); else if (g_mn_scr == 3) inv_draw_system(); else inv_draw_equip(vials, bullets);
    glDisable(GL_TEXTURE_2D);
}
static int g_hud_q = -1;
static const char *UP_MAT[4] = { "BLOOD STONE SHARD", "TWIN BLOOD STONE SHARDS", "BLOOD STONE CHUNK", "BLOOD ROCK" };
static int up_mat_idx(int tier) {      // wpn_upgrade: the bag slot holding that tier of blood stone (matched by name), -1 if none
    for (int i = 0; i < MAX_INV; i++) { if (g_inv[i].n <= 0) continue; const char *k = g_inv[i].key, *l = g_inv[i].label;
        int tw = ci_has(k, "twin") || ci_has(l, "twin");
        if (tier == 0 && (ci_has(k, "shard") || ci_has(l, "shard")) && !tw) return i;
        if (tier == 1 && tw) return i;
        if (tier == 2 && (ci_has(k, "chunk") || ci_has(l, "chunk"))) return i;
        if (tier == 3 && (ci_has(k, "rock") || ci_has(l, "rock"))) return i; }
    return -1; }
static void up_need(int lv, int *tier, int *cnt) { int n = lv + 1; *tier = (n - 1) / 3; if (*tier > 3) *tier = 3; *cnt = *tier >= 3 ? 1 : ((n - 1) % 3) + 1; if (*tier >= 3) { *tier = 2; *cnt = 4; } }      // no_rock: +10 takes 4 chunks instead of a blood rock      // the next level (lv -> lv + 1): +1..+3 shards x1..3, +4..+6 twin shards, +7..+9 chunks, +10 a rock
static const int UP_W[13] = { 0, 1, 2, 14, 15, 4, 10, 11, 5, 6, 7, 8, 9 };      /* (14: the Burial Blade, listed after the Blood Spear) */
static int up_owned(int *out) { int n = 0; for (int i = 0; i < 13; i++) if (g_wown[UP_W[i]]) out[n++] = UP_W[i]; return n; }      // up_owned: the workbench lists only the weapons you own
static const int SHOP_COST[10] = { 120, 50, 60, 90, 30, 70, 450, 550, 40, 500 };      // vial, bullet, antidote, sedative, pebbles (x5), molotov cocktail
#define BENCH_X 26.5f      /* workbench (weapon upgrades): in the Hunters Workshop map. Its y was given without a sign, so both +27 and -27 count */
#define BENCH_Y 27.0f
#define BENCH_Z 4.6f
static int bench_near(float x, float y, float z) { return fabsf(z - BENCH_Z) < 1.8f && (hypotf(x - BENCH_X, y - BENCH_Y) < 2.2f || hypotf(x - BENCH_X, y + BENCH_Y) < 2.2f); }
static GLuint g_title_tex; static int g_title_w, g_title_h; static void title_quad(GLuint tex, float x, float y, float w, float h, float a);      // (defined with the title screen)
static float g_shop_x = 1e6f, g_shop_y = 1e6f;      // shop_msg: where the shop messenger stands (the map's BP_Store)      // blood vial, quicksilver bullet
static int g_adj_w, g_adj_gift;      // the adjuster is on the held weapons (of the gift messenger g_adj_gift: 1 cleaver + cane, 2 pistol + blunderbuss) and not on the hats
static float g_ht[6] = { 0.0f, 2.27f, -6.87f, 1.54f, -38.4f, 17.5f }; static int g_hat_adj; static float *g_hat_o; static Char *g_hat_ch;      // messenger_hats: sideways / front-back / up (cm) and size of the hats; g_hat_o = the hats' own rest positions
static float g_wt[4][7] = { { 0.00f, 0.13f, 0.00f, 1.000f, 1.3f, 0.5f, 0.0f }, { 0.07f, 0.07f, 0.00f, 1.160f, 27.4f, -51.5f, 5.3f }, { -3.54f, 0.00f, 0.00f, 1.000f, -0.0f, -0.3f, 37.2f }, { 0.00f, 0.00f, -6.34f, 1.000f, 0.0f, 0.0f, 0.0f } }; static int g_wsel;      // built-in positions of the held weapons (cleaver, cane, pistol, blunderbuss) static int g_wsel;      // messenger_weapons: per weapon (cleaver, cane, pistol, blunderbuss): side, front, up (cm), size, tilt, roll, turn (degrees)
