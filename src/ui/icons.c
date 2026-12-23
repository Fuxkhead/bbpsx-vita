// ui/icons.c: item icons and inventory slots
// ---- item_icons: the game's item art (itemicons.bin, packed by make_itemicons.sh) for the inventory ----
static UiTex ic_t[400]; static int ic_n;      /* (was 160: a bigger icon pack lost its last pictures, the category tabs among them) */
static int load_icons(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    char magic[4]; uint32_t n;
    if (fread(magic, 1, 4, f) != 4 || memcmp(magic, "BBUI", 4) || fread(&n, 4, 1, f) != 1) { fclose(f); return 0; }
    for (uint32_t i = 0; i < n && ic_n < 400; i++) {
        uint8_t nl; uint16_t wh[2];
        if (fread(&nl, 1, 1, f) != 1 || nl > 31) break;
        UiTex *t = &ic_t[ic_n];
        if (fread(t->name, 1, nl, f) != nl) break; t->name[nl] = 0;
        if (fread(wh, 2, 2, f) != 2) break;
        t->w = wh[0]; t->h = wh[1];
        uint8_t *px = malloc((size_t)t->w * t->h * 4);
        if (!px || fread(px, 1, (size_t)t->w * t->h * 4, f) != (size_t)t->w * t->h * 4) { free(px); break; }
        glGenTextures(1, &t->id); glBindTexture(GL_TEXTURE_2D, t->id);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t->w, t->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        free(px); ic_n++;
    }
    fclose(f);
    { int cat_ = 0; for (int q_ = 0; q_ < ic_n; q_++) if (!strcasecmp(ic_t[q_].name, "T_IconCateg_Attire")) cat_ = 1; char t_[120]; snprintf(t_, sizeof t_, "icons: %s: %d in memory, category icons %s", path, ic_n, cat_ ? "found" : "MISSING"); maplog("%s%s", t_, ""); }
    return ic_n > 0;
}
static const UiTex *ic_get(const char *name) { for (int i = 0; i < ic_n; i++) if (!strcasecmp(ic_t[i].name, name)) return &ic_t[i]; return NULL; }
static void ic_norm(const char *in, char *out, int cap);
static const UiTex *ic_find(const char *sub) { for (int i = 0; i < ic_n; i++) { char a[40], b[40]; ic_norm(ic_t[i].name, a, sizeof a); ic_norm(sub, b, sizeof b); if (strstr(a, b)) return &ic_t[i]; } return NULL; }      // first icon whose name contains `sub`
static void ic_tris(float x, float y, float w, float h, const float *p, int n, float r, float g, float b, float a) {
    float v[64]; for (int i = 0; i < n; i++) { v[i * 2] = (x + p[i * 2] * w) * hud_k; v[i * 2 + 1] = (y + p[i * 2 + 1] * h) * hud_k; }
    glDisable(GL_TEXTURE_2D); glColor4f(r, g, b, a); glVertexPointer(2, GL_FLOAT, 0, v); glDrawArrays(GL_TRIANGLES, 0, n);
}
static void ic_paper_over(float x, float y, float w, float h, int k) {      /* a small flame / lightning bolt drawn over the antidote icon */
    if (k == 1) {
        static const float o[] = { .50f,.10f, .30f,.44f, .70f,.44f,  .30f,.44f, .22f,.70f, .50f,.62f,  .70f,.44f, .78f,.70f, .50f,.62f,  .22f,.70f, .50f,.92f, .50f,.62f,  .78f,.70f, .50f,.92f, .50f,.62f };
        static const float i[] = { .50f,.40f, .38f,.72f, .62f,.72f,  .38f,.72f, .50f,.88f, .62f,.72f };
        float ob[sizeof o / sizeof o[0]]; for (unsigned q = 0; q < sizeof o / sizeof o[0]; q++) ob[q] = .5f + (o[q] - .5f) * 1.12f;
        ic_tris(x, y, w, h, ob, 15, 0.1f, 0.0f, 0.0f, 0.8f); ic_tris(x, y, w, h, o, 15, 1.0f, 0.38f, 0.05f, 1.0f); ic_tris(x, y, w, h, i, 6, 1.0f, 0.88f, 0.3f, 1.0f);
    } else {
        static const float o[] = { .50f,.04f, .78f,.04f, .56f,.50f,  .50f,.04f, .56f,.50f, .30f,.50f,  .74f,.42f, .34f,.42f, .40f,.96f };
        float ob[sizeof o / sizeof o[0]]; for (unsigned q = 0; q < sizeof o / sizeof o[0]; q++) ob[q] = .52f + (o[q] - .52f) * 1.15f;
        ic_tris(x, y, w, h, ob, 9, 0.0f, 0.0f, 0.1f, 0.8f); ic_tris(x, y, w, h, o, 9, 0.75f, 0.9f, 1.0f, 1.0f);
    }
    glEnable(GL_TEXTURE_2D); glColor4f(1, 1, 1, 1);
}
static void ic_quad(const UiTex *t, float x, float y, float w, float h) {
    if (!t) return;
    if (g_ic_ov) { int k_ = g_ic_ov; g_ic_ov = 0; float X_ = x * hud_k, Y_ = y * hud_k, UW_ = w * hud_k, UH_ = h * hud_k; float v_[8] = { X_, Y_, X_ + UW_, Y_, X_, Y_ + UH_, X_ + UW_, Y_ + UH_ }, uv_[8] = { 0, 0, 1, 0, 0, 1, 1, 1 }; glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, t->id); glColor4f(1, 1, 1, 1); glVertexPointer(2, GL_FLOAT, 0, v_); glTexCoordPointer(2, GL_FLOAT, 0, uv_); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4); ic_paper_over(x + w * 0.2f, y + h * 0.2f, w * 0.6f, h * 0.6f, k_); glVertexPointer(2, GL_FLOAT, 0, v_); return; }
    float X = x * hud_k, Y = y * hud_k, UW = w * hud_k, UH = h * hud_k;
    float v[8] = { X, Y, X + UW, Y, X, Y + UH, X + UW, Y + UH }, uv[8] = { 0, 0, 1, 0, 0, 1, 1, 1 };
    glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, t->id); glColor4f(1, 1, 1, 1);
    glVertexPointer(2, GL_FLOAT, 0, v); glTexCoordPointer(2, GL_FLOAT, 0, uv); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
static void ic_norm(const char *in, char *out, int cap) { int n = 0; for (; *in && n < cap - 1; in++) if (isalnum((unsigned char)*in)) out[n++] = (char)tolower((unsigned char)*in); out[n] = 0; }
static const UiTex *ic_by_text(const char *key, const char *label) {      // the icon for a bag item, matched by name (longest icon name found inside the item's key or label wins)
    char a[64], b[64]; ic_norm(key, a, sizeof a); ic_norm(label, b, sizeof b);
    g_ic_ov = 0;
    for (int pass = 0; pass < 2; pass++) { const char *tx = pass ? b : a; if (!tx[0]) continue;
        if (strstr(tx, "firepaper") || strstr(tx, "lightningpaper")) { { const UiTex *pi_ = ic_get(strstr(tx, "fire") ? "T_IconFirePaper" : "T_IconBoltPaper"); if (pi_) return pi_; }      // paper_icons: the real art (papericons.bin), else the antidote with a flame / bolt over it
            int ov_ = strstr(tx, "fire") ? 1 : 2; const UiTex *ab_ = ic_by_text("Antidote", "Antidote"); g_ic_ov = ab_ ? ov_ : 0; return ab_; }
        if (strstr(tx, "key")) { if (strstr(tx, "gilb")) return ic_get(strstr(tx, "2nd") || strstr(tx, "key2") ? "T_KeyGilb2" : "T_KeyGilb"); if (strstr(tx, "basement")) return ic_get("T_KeyBasement"); if (strstr(tx, "clinic")) return ic_get("T_KeyClinic"); if (strstr(tx, "sewer")) return ic_get("T_KeySewer"); if (strstr(tx, "dev")) return ic_get("T_KeyDev"); }
        if (strstr(tx, "molotov")) return ic_get("T_MolotovCocktail"); if (strstr(tx, "knife") || strstr(tx, "knives")) return ic_get("T_ThrowingKnife"); if (strstr(tx, "brooch")) return ic_get("T_RedJeweledBrooch");
    }
    const UiTex *best = NULL; int bl = 0;
    for (int pass = 0; pass < 2; pass++) { const char *tx = pass ? b : a; if (!tx[0]) continue;
        for (int i = 0; i < ic_n; i++) { const char *nm = ic_t[i].name; if (!strncasecmp(nm, "T_Key", 5) || strstr(nm, "Attire") || strstr(nm, "Hat") || strstr(nm, "Cleaver") || strstr(nm, "Mercy") || strstr(nm, "Spear") || strstr(nm, "Blunder") || strstr(nm, "Shotgun") || strstr(nm, "Flamespray") || strstr(nm, "Axe") || strstr(nm, "Pistol") || strstr(nm, "Cane") || strstr(nm, "Tonitrus") || strstr(nm, "Torch")) continue;
            char c[40]; const char *q = nm; if (!strncasecmp(q, "T_", 2)) q += 2; if (!strncasecmp(q, "Icon", 4)) q += 4; else if (!strncasecmp(q, "Badge", 5)) q += 5; ic_norm(q, c, sizeof c);
            int isb = !strncasecmp(nm, "T_Badge", 7); if (isb && !strstr(tx, "badge")) continue;
            int cl = (int)strlen(c); if (cl >= 5 && cl > bl && strstr(tx, c)) { best = &ic_t[i]; bl = cl; } }
        if (best) return best; }
    return NULL;
}
static const char *ICON_WPN[NWPN] = { "T_IconCleaver", "T_IconHunterAxe", "T_IconBloodSpear", NULL, "T_IconBladesOfMercy", "T_IconPistol", "T_IconBlunder", "T_IconDBShotgun", "T_IconFlamesprayer", "T_IconTorch", "T_IconThreadedCane", "T_IconTonitrus", NULL, NULL, "T_IconBurialBlade", "T_IconMoonlight", NULL };
static const char *ICON_HAT[10] = { "T_IconHatHunter", "T_IconHatBlackHood", "T_IconHatCrowfeather", "T_IconHatDoll", "T_IconHatGas", NULL, "T_IconHatMerchant", "T_IconHatSteepled", "T_IconHatRumpled", "T_IconHatTop" };
static const char *ICON_BODY[8] = { "T_IconAttireHunter", "T_IconAttireCrowfeather", "T_IconAttireDoll", "T_IconAttireForeign", "T_IconAttireGas", "T_IconAttireHenryk", NULL, "T_IconAttireYharnamClothes" };
static const UiTex *ic_row(const InvRow *r) {      // the icon of an inventory row (kind 0 item / 4 weapon / 5 attire), NULL if it has none
    if (r->kind == 0 && (trans_name(r->key) || trans_name(r->label))) { static const char *TN_[6] = { "T_IconBulletsTrans", "T_IconBulletTrans", "T_IconBulletTransfuser", "T_IconTransfuser", "T_IconBloodBullets", "T_IconBloodBullet" }; for (int q_ = 0; q_ < 6; q_++) { const UiTex *t_ = ic_get(TN_[q_]); if (t_) return t_; } }      /* bt_shown: its own icon, under whichever of these names the pack has */
    if (r->kind == 0) return ic_by_text(r->key, r->label);
    if (r->kind == 4) { int w = atoi(r->key); return (w >= 0 && w < NWPN && ICON_WPN[w]) ? ic_get(ICON_WPN[w]) : NULL; }
    if (r->kind == 5) { int k = atoi(r->key); if (g_mn_assign == 20 || r->cat == 20) return (k >= 0 && k < 10 && ICON_HAT[k]) ? ic_get(ICON_HAT[k]) : NULL; return (k >= 0 && k < 8 && ICON_BODY[k]) ? ic_get(ICON_BODY[k]) : NULL; }
    return NULL;
}
static void ic_shop(int id, float x, float y, float sz) {      // shop_icons: a shop entry's art (0 vial, 1 bullet, 100+w weapon, 200+k hat, 300+k garb)
    const UiTex *t = NULL;
    if (id == 0) { glEnable(GL_TEXTURE_2D); ui_quad("T_IconBloodVial", x, y, sz, sz, 1, 1, 1, 1, 1); return; }
    if (id == 1) { glEnable(GL_TEXTURE_2D); ui_quad("T_QuicksilverBullet", x, y, sz, sz, 1, 1, 1, 1, 1); return; }
    if (id >= 2 && id <= 9) { const char *nm_ = id == 9 ? "HuntersMarkBold" : id == 2 ? "Antidote" : (id == 3 ? "Sedative" : (id == 4 ? "Pebble" : (id == 5 ? "Molotov" : (id == 6 ? "FirePaper" : (id == 8 ? "ThrowingKnife" : "LightningPaper"))))); const UiTex *m_ = ic_by_text(nm_, nm_); if (m_) ic_quad(m_, x, y, sz, sz); return; }
    if (id >= 300) { int k = id - 300; if (k < 8 && ICON_BODY[k]) t = ic_get(ICON_BODY[k]); }
    else if (id >= 200) { int k = id - 200; if (k < 10 && ICON_HAT[k]) t = ic_get(ICON_HAT[k]); }
    else if (id >= 100) { int w = id - 100; if (w < NWPN && ICON_WPN[w]) t = ic_get(ICON_WPN[w]); }
    if (t) ic_quad(t, x, y, sz, sz);
}
static void inv_gem(int cat, float sx, float sy, float Z) {      // a picked-up item with no art of its own: the coloured gem for its category
    float X = sx * hud_k, Y = sy * hud_k, Zk = Z * hud_k;
    float v[8] = { X, Y, X + Zk, Y, X, Y + Zk, X + Zk, Y + Zk }, uv[8] = { 0, 0, 1, 0, 0, 1, 1, 1 };
    glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, gemCat[cat & 7]); glColor4f(1, 1, 1, 1);
    glVertexPointer(2, GL_FLOAT, 0, v); glTexCoordPointer(2, GL_FLOAT, 0, uv); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
static void slot_hint(const char *name, float sx, float sy, float S) {      /* slot_hints: the category picture, dimmed, in an empty slot */
    const UiTex *t_ = ic_get(name); if (!t_) return;
    glEnable(GL_TEXTURE_2D); ic_quad(t_, sx + 14, sy + 14, S - 28, S - 28); glDisable(GL_TEXTURE_2D); hud_rect((sx + 14) * hud_k, (sy + 14) * hud_k, (S - 28) * hud_k, (S - 28) * hud_k, 0.04f, 0.03f, 0.03f, 0.62f); glEnable(GL_TEXTURE_2D);
}
static void inv_slot_icon(const InvRow *r, float sx, float sy, float S) {
    glEnable(GL_TEXTURE_2D);
    if (r->kind == 1) ui_quad("T_IconBloodVial", sx + 11, sy + 11, S - 22, S - 22, 1.0f, 1, 1, 1, 1);
    else if (r->kind == 2) ui_quad("T_QuicksilverBullet", sx + 12, sy + 12, S - 24, S - 24, 1.0f, 1, 1, 1, 1);
    else if (r->kind == 0) { const UiTex *ic_ = ic_row(r); if (ic_) ic_quad(ic_, sx + 10, sy + 10, S - 20, S - 20); else inv_gem(r->cat, sx + S * 0.25f, sy + S * 0.25f, S * 0.5f); }
}
