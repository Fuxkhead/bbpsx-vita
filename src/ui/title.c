// ui/title.c: title menu, controls, credits
// ------------------------------------------------------------------ title screen: the artwork behind, the boot logo at the top, the menu under it
static GLuint g_title_tex; static int g_title_w, g_title_h;
static void title_load(void) {      // title.bin: u16 width, u16 height, then RGBA (same layout as logo.bin)
    FILE *f = fopen("ux0:data/bbpsx/title.bin", "rb"); if (!f) f = fopen("app0:title.bin", "rb"); if (!f) return;
    uint16_t hd[2];
    if (fread(hd, 2, 2, f) == 2 && hd[0] > 0 && hd[1] > 0 && hd[0] <= 1024 && hd[1] <= 1024) {
        size_t n = (size_t)hd[0] * hd[1] * 4; uint8_t *px = malloc(n);
        if (px && fread(px, 1, n, f) == n) { g_title_w = hd[0]; g_title_h = hd[1]; glGenTextures(1, &g_title_tex); tex_upload(g_title_tex, g_title_w, g_title_h, px); glBindTexture(GL_TEXTURE_2D, g_title_tex);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); }
        free(px);
    }
    fclose(f);
}
static void title_quad(GLuint tex, float x, float y, float w, float h, float a) {
    float v[8] = { x, y, x + w, y, x, y + h, x + w, y + h }, t[8] = { 0, 0, 1, 0, 0, 1, 1, 1 };
    glBindTexture(GL_TEXTURE_2D, tex); glColor4f(1, 1, 1, a); glVertexPointer(2, GL_FLOAT, 0, v); glTexCoordPointer(2, GL_FLOAT, 0, t); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
static void title_draw(const char **items, int n, int sel, float fade, const char *note) {
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glEnable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrthof(0, RES_W, RES_H, 0, -1, 1); glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    float hk_ = hud_k; hud_k = 1.0f;
    if (g_title_tex) { float sc = (float)RES_W / g_title_w, sh = (float)RES_H / g_title_h; if (sh > sc) sc = sh; float w = g_title_w * sc, h = g_title_h * sc; title_quad(g_title_tex, (RES_W - w) * 0.5f, (RES_H - h) * 0.5f, w, h, fade); }
    glDisable(GL_TEXTURE_2D); hud_rect(0, RES_H * 0.55f, (float)RES_W, RES_H * 0.45f, 0.0f, 0.0f, 0.0f, 0.38f * fade); hud_rect(0, 0, (float)RES_W, RES_H * 0.55f, 0.0f, 0.0f, 0.0f, 0.12f * fade); glEnable(GL_TEXTURE_2D);      // dim the lower part so the menu reads
    float menu_y = RES_H * 0.62f;      // title_orig: laid out like the original game's title screen: big logo in the middle, a small plain serif list under it, the credits along the bottom
    if (g_spl_tex) {      // the logo (a logo with no transparency is blended so its black drops out)
        float lw = RES_W * 0.52f, lh = lw * g_spl_h / g_spl_w; if (lh > RES_H * 0.30f) { lh = RES_H * 0.30f; lw = lh * g_spl_w / g_spl_h; }
        float lx = (RES_W - lw) * 0.5f, ly = RES_H * 0.40f - lh * 0.5f; if (!g_spl_hasa) glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_COLOR);
        title_quad(g_spl_tex, lx, ly, lw, lh, fade); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    const float cap_ = 15.0f, step_ = 25.0f;
    for (int i = 0; i < n; i++) { float y = menu_y + i * step_; int on = i == sel;
        char tc_[64]; { int k_ = 0, up_ = 1; for (const char *q_ = items[i]; *q_ && k_ < 62; q_++) { char c_ = *q_; if (c_ >= 'A' && c_ <= 'Z') c_ = up_ ? c_ : (char)(c_ + 32); up_ = (c_ == ' ' || c_ == '-'); tc_[k_++] = c_; } tc_[k_] = 0; }
        float tw_ = fb_run(tc_, 0, 0, cap_, 0, 0, 0, 0, 0);
        if (on) {      // the picked entry: brighter words with a faint light bar behind them that slides from entry to entry
            static float sel_w = 0.0f, sel_y = 0.0f; float bw_ = tw_ + 60.0f;
            if (sel_w <= 0.0f || fabsf(sel_y - y) > 200.0f) { sel_w = bw_; sel_y = y; } else { sel_w += (bw_ - sel_w) * 0.35f; sel_y += (y - sel_y) * 0.35f; }
            glDisable(GL_TEXTURE_2D);
            hud_rect(RES_W * 0.5f - sel_w * 0.5f, sel_y - 6.0f, sel_w, cap_ + 12.0f, 0.85f, 0.78f, 0.6f, 0.13f * fade);
            hud_rect(RES_W * 0.5f - sel_w * 0.5f, sel_y - 6.0f, sel_w, 1.0f, 0.9f, 0.84f, 0.66f, 0.35f * fade); hud_rect(RES_W * 0.5f - sel_w * 0.5f, sel_y + cap_ + 5.0f, sel_w, 1.0f, 0.9f, 0.84f, 0.66f, 0.35f * fade);
            glEnable(GL_TEXTURE_2D); }
        fb_run(tc_, RES_W * 0.5f - tw_ * 0.5f + 1.0f, y + 1.0f, cap_, 0.0f, 0.0f, 0.0f, 0.7f * fade, 1);
        if (on) fb_run(tc_, RES_W * 0.5f - tw_ * 0.5f, y, cap_, 1.0f, 0.97f, 0.86f, fade, 1); else fb_run(tc_, RES_W * 0.5f - tw_ * 0.5f, y, cap_, 0.72f, 0.7f, 0.66f, 0.9f * fade, 1); }
    if (note && note[0]) { float nw_ = fb_run(note, 0, 0, 12.0f, 0, 0, 0, 0, 0); fb_run(note, RES_W * 0.5f - nw_ * 0.5f, RES_H - 74.0f, 12.0f, 0.9f, 0.55f, 0.45f, fade, 1); }
    { const char *h_ = "{D-PAD UP}{D-PAD DOWN}  Move      {X}  Select      {O}  Back"; float hw_ = fb_run(h_, 0, 0, 9.0f, 0, 0, 0, 0, 0); fb_run(h_, RES_W * 0.5f - hw_ * 0.5f, RES_H - 46.0f, 9.0f, 0.75f, 0.75f, 0.78f, 0.55f * fade, 1); }
    { const char *c_ = "Bloodborne PSX is a fan project. Bloodborne is a trademark of Sony Interactive Entertainment.  Rebuilt by Fuxkhead", *v_ = "App ver. 1.09";
      float cw_ = fb_run(c_, 0, 0, 8.0f, 0, 0, 0, 0, 0), vw_ = fb_run(v_, 0, 0, 8.0f, 0, 0, 0, 0, 0);
      fb_run(c_, RES_W * 0.5f - cw_ * 0.5f, RES_H - 24.0f, 8.0f, 0.7f, 0.7f, 0.72f, 0.7f * fade, 1); fb_run(v_, RES_W - 14.0f - vw_, RES_H - 56.0f, 8.0f, 0.7f, 0.7f, 0.72f, 0.6f * fade, 1); } hud_k = hk_;
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
    glColor4f(1, 1, 1, 1); glDisable(GL_BLEND); glEnable(GL_DEPTH_TEST); glEnable(GL_FOG); glEnable(GL_ALPHA_TEST);
}
static int slot_info(int slot, int *lvl, int *cyc) {      // is there a hunter in this slot; its level and cycle (read straight from the save file)
    char p[96]; slot_file(p, sizeof p, "save", "bin", slot); FILE *f = fopen(p, "rb"); if (!f) return 0;
    uint32_t hd[3] = { 0, 0, 0 }; int ok = fread(hd, sizeof hd, 1, f) == 1 && hd[0] == 0x31534242u; *lvl = 1; *cyc = 1;
    if (ok && fseek(f, (long)(sizeof hd + sizeof(MapState) * (size_t)MAX_MAPS), SEEK_SET) == 0) {
        EchoSave es; memset(&es, 0, sizeof es); size_t nr = fread(&es, 1, sizeof es, f);
        if (nr >= offsetof(EchoSave, doll_met) + sizeof(int)) { int t = 0, good = 1; for (int i = 0; i < 5; i++) { if (es.stats[i] < 1 || es.stats[i] > 99) good = 0; t += es.stats[i]; } int arc = 10; if (nr >= offsetof(EchoSave, arcane) + sizeof(int) && es.arcane >= 1 && es.arcane <= 99) arc = es.arcane; if (good) *lvl = t + arc - 50; }
        if (nr >= offsetof(EchoSave, ng) + sizeof(int) && es.ng >= 0 && es.ng < 100) *cyc = es.ng + 1;
        g_si_boss[slot] = (es.gas_dead != 0) + ((nr >= offsetof(EchoSave, gb_dead) + sizeof(int)) ? es.gb_dead != 0 : 0) + ((nr >= offsetof(EchoSave, gh_dead) + sizeof(int)) ? es.gh_dead != 0 : 0) + ((nr >= offsetof(EchoSave, cb_dead) + sizeof(int)) ? es.cb_dead != 0 : 0);
        { char sp_[96]; slot_file(sp_, sizeof sp_, "story", "txt", slot); FILE *sf_ = fopen(sp_, "r"); if (sf_) { int v_ = 0; if (fscanf(sf_, "%d", &v_) == 1 && (v_ & 4)) g_si_boss[slot]++; fclose(sf_); } }      /* rom_boss: her death is in the story file */
    }
    fclose(f); return 1;
}
// ------------------------------------------------------------------ credits: credits.txt (made from the game's own credit widgets), scrolled over the title art
static void controls_run(void) {      // controls_screen: the button layout, reached from the title menu
    static const char *K[15] = { "Left stick", "Right stick", "{R1}", "{L1}", "{SQUARE}", "{TRIANGLE}", "{O}", "{X}", "{D-PAD UP}", "{D-PAD DOWN}", "{D-PAD LEFT}", "{D-PAD RIGHT}", "Front screen", "{R1}", "{START}" };
    static const char *A[15] = { "Move  (a light push walks)", "Look around", "Attack  (hold for a charged attack)", "Fire the pistol  (hold to aim, with {SQUARE})", "Transform your weapon", "Drink a blood vial", "Tap to roll,  hold to sprint", "Open, talk, use, pick up", "Use the quick item  (tap twice to cycle)", "Lock on or off", "Swap the left hand weapon", "Swap the right hand weapon", "Tap to lock on,  flick to change target", "Visceral attack on a staggered enemy", "Open the menu" };
    SceCtrlData pad; sceCtrlPeekBufferPositive(0, &pad, 1); unsigned prev = 0xffffffffu;
    for (;;) {
        sceCtrlPeekBufferPositive(0, &pad, 1); unsigned p = pad.buttons & ~prev; prev = pad.buttons;
        if (p & (SCE_CTRL_CIRCLE | SCE_CTRL_START | SCE_CTRL_CROSS)) break;
        glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glEnable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrthof(0, RES_W, RES_H, 0, -1, 1); glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
        glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        float hk_ = hud_k; hud_k = 1.0f;
        if (g_title_tex) { float sc = (float)RES_W / g_title_w, sh = (float)RES_H / g_title_h; if (sh > sc) sc = sh; float w = g_title_w * sc, h = g_title_h * sc; title_quad(g_title_tex, (RES_W - w) * 0.5f, (RES_H - h) * 0.5f, w, h, 0.35f); }
        glDisable(GL_TEXTURE_2D); hud_rect(0, 0, (float)RES_W, (float)RES_H, 0.0f, 0.0f, 0.0f, 0.62f); glEnable(GL_TEXTURE_2D);
        float tw = fb_run("Controls", 0, 0, 24.0f, 0, 0, 0, 0, 0); fb_run("Controls", RES_W * 0.5f - tw * 0.5f, RES_H * 0.07f, 24.0f, 0.95f, 0.88f, 0.7f, 1.0f, 1);
        glDisable(GL_TEXTURE_2D); hud_rect(RES_W * 0.5f - 160.0f, RES_H * 0.07f + 36.0f, 320.0f, 1.0f, 0.75f, 0.66f, 0.45f, 0.7f); glEnable(GL_TEXTURE_2D);
        for (int i = 0; i < 15; i++) { int col = i / 8, row = i % 8; float x = col ? RES_W * 0.51f : 34.0f, y = RES_H * 0.24f + row * 44.0f; const float cap = 14.0f;
            fb_run(K[i], x, y, cap, 1.0f, 0.93f, 0.72f, 1.0f, 1);
            fb_run(A[i], x, y + 19.0f, cap * 0.8f, 0.82f, 0.8f, 0.74f, 1.0f, 1); }
        { const char *h_ = "{O}  Back"; float hw = fb_run(h_, 0, 0, 10.0f, 0, 0, 0, 0, 0); fb_run(h_, RES_W * 0.5f - hw * 0.5f, RES_H - 34.0f, 10.0f, 0.78f, 0.76f, 0.7f, 0.8f, 1); }
        hud_k = hk_; glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
        glColor4f(1, 1, 1, 1); glDisable(GL_BLEND); glEnable(GL_DEPTH_TEST); glEnable(GL_FOG); glEnable(GL_ALPHA_TEST);
        vglSwapBuffers(GL_FALSE);
    }
}
static void credits_run(void) {
    char *buf = NULL; long bn = 0; FILE *f = fopen("ux0:data/bbpsx/credits.txt", "rb"); if (!f) f = fopen("app0:credits.txt", "rb");
    if (f) { fseek(f, 0, SEEK_END); bn = ftell(f); fseek(f, 0, SEEK_SET); if (bn > 0 && bn < 400000) { buf = malloc((size_t)bn + 2); if (buf && fread(buf, 1, (size_t)bn, f) != (size_t)bn) { free(buf); buf = NULL; } } fclose(f); }
    int nl = 0, cap = 0; char **ln = NULL; float *ly = NULL;
    if (buf) {
        buf[bn] = 0; char *q = buf;
        while (*q) { char *e = strchr(q, '\n'); if (e) *e = 0; size_t L = strlen(q); if (L && q[L - 1] == '\r') q[L - 1] = 0;
            if (nl >= cap) { cap = cap ? cap * 2 : 512; ln = realloc(ln, sizeof(char *) * (size_t)cap); ly = realloc(ly, sizeof(float) * (size_t)cap); }
            ln[nl++] = q; if (!e) break; q = e + 1; }
    }
    static const char *none[1] = { "NO CREDITS FILE FOUND  (ux0:data/bbpsx/credits.txt)" };
    float tot = 0.0f;
    for (int i = 0; i < nl; i++) { ly[i] = tot; char c = ln[i][0]; tot += !c ? 22.0f : (c == 'H' ? 56.0f : (c == 'T' ? 30.0f : 24.0f)); }
    SceCtrlData pad; sceCtrlPeekBufferPositive(0, &pad, 1); unsigned prev = 0xffffffffu; float pos = -(float)RES_H * 0.85f, spd = 38.0f; int paused = 0;
    uint64_t tl = sceKernelGetProcessTimeWide();
    for (;;) {
        sceCtrlPeekBufferPositive(0, &pad, 1); unsigned p = pad.buttons & ~prev; prev = pad.buttons;
        uint64_t tn = sceKernelGetProcessTimeWide(); float dt = (float)(tn - tl) * 1e-6f; if (dt > 0.1f) dt = 0.1f; tl = tn;
        if (p & (SCE_CTRL_CIRCLE | SCE_CTRL_START)) break;
        if (p & SCE_CTRL_CROSS) paused = !paused;
        float mv = 0.0f; if (pad.buttons & SCE_CTRL_DOWN) mv = 260.0f; if (pad.buttons & SCE_CTRL_UP) mv = -260.0f;
        if (pad.ly > 196) mv = 260.0f * (pad.ly - 196) / 59.0f; if (pad.ly < 60) mv = -260.0f * (60 - pad.ly) / 60.0f;
        if (pad.buttons & SCE_CTRL_RTRIGGER) mv += 400.0f; if (pad.buttons & SCE_CTRL_LTRIGGER) mv -= 400.0f;
        pos += (paused ? 0.0f : spd) * dt + mv * dt; if (pos < -(float)RES_H * 0.85f) pos = -(float)RES_H * 0.85f;
        if (nl && pos > tot + (float)RES_H * 0.15f) break;
        glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glEnable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrthof(0, RES_W, RES_H, 0, -1, 1); glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
        glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        float hk_ = hud_k; hud_k = 1.0f;
        if (g_title_tex) { float sc = (float)RES_W / g_title_w, sh = (float)RES_H / g_title_h; if (sh > sc) sc = sh; float w = g_title_w * sc, h = g_title_h * sc; title_quad(g_title_tex, (RES_W - w) * 0.5f, (RES_H - h) * 0.5f, w, h, 0.35f); }
        glDisable(GL_TEXTURE_2D); hud_rect(0, 0, (float)RES_W, (float)RES_H, 0.0f, 0.0f, 0.0f, 0.55f); glEnable(GL_TEXTURE_2D);
        float top = RES_H * 0.10f, bot = RES_H * 0.90f;
        if (!nl) hud_text(none[0], RES_W * 0.5f, RES_H * 0.5f, 2.5f, 0.9f, 0.55f, 0.45f, 1.0f);
        for (int i = 0; i < nl; i++) {
            float y = (float)RES_H + ly[i] - (pos + (float)RES_H * 0.85f);
            if (y < top - 60.0f || y > bot + 10.0f) continue;
            char c = ln[i][0]; if (!c) continue;
            const char *t = ln[i] + 2; float sz = c == 'H' ? 4.0f : (c == 'T' ? 2.6f : 2.3f);
            float w = fb_run(t, 0, 0, 5.0f * sz, 0, 0, 0, 0, 0); float maxw = RES_W - 60.0f; if (w > maxw) sz *= maxw / w;
            float a = 1.0f; if (y < top + 40.0f) a = (y - top + 20.0f) / 60.0f; if (y > bot - 50.0f) a = (bot - y) / 50.0f; if (a <= 0.0f) continue; if (a > 1.0f) a = 1.0f;
            if (c == 'H') hud_text_mc(t, RES_W * 0.5f, y, sz, 0.95f, 0.82f, 0.50f, a);
            else if (c == 'T') hud_text_mc(t, RES_W * 0.5f, y, sz, 0.72f, 0.66f, 0.56f, a);
            else hud_text_mc(t, RES_W * 0.5f, y, sz, 0.96f, 0.95f, 0.92f, a);
        }
        hud_text(paused ? "PAUSED   X RESUME   O BACK" : "{D-PAD UP}{D-PAD DOWN} SCROLL   X PAUSE   O BACK", RES_W * 0.5f, RES_H - 24.0f, 1.6f, 0.75f, 0.75f, 0.78f, 0.8f);
        hud_k = hk_;
        glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
        glColor4f(1, 1, 1, 1); glDisable(GL_BLEND); glEnable(GL_DEPTH_TEST); glEnable(GL_FOG); glEnable(GL_ALPHA_TEST);
        vglSwapBuffers(GL_FALSE);
    }
    free(ln); free(ly); free(buf);
    do { sceCtrlPeekBufferPositive(0, &pad, 1); } while (pad.buttons & (SCE_CTRL_CROSS | SCE_CTRL_CIRCLE | SCE_CTRL_START));
}
static int title_run(void) {      // returns 1 for new game plus (g_slot is the chosen hunter); two levels: pick a hunter, then what to do with it
    { FILE *sf_ = fopen("ux0:data/bbpsx/slot.txt", "r"); if (sf_) { int v_; if (fscanf(sf_, "%d", &v_) == 1 && v_ >= 0 && v_ < 3) g_slot = v_; fclose(sf_); } }
    uint64_t th0 = sceKernelGetProcessTimeWide(); while ((sceKernelGetProcessTimeWide() - th0) < 1800000ull) { splash_draw(0.0f, 1); vglSwapBuffers(GL_FALSE); }      // the boot logo stays up for a moment first
    g_spl_on = 0; title_load();
    char lab[8][48]; const char *items[8]; int act[8]; int n = 0;
    SceCtrlData pad; sceCtrlPeekBufferPositive(0, &pad, 1); unsigned prev = 0xffffffffu; uint64_t t0 = sceKernelGetProcessTimeWide();
    int level = 0, sel = g_slot, cs = 0, conf = 0; float stk_t = 0.0f; int res = 0; char note[64] = ""; int have[3], lv[3], cy[3];
    int rf = 0;      // title_fps: the three save files were opened and read every frame; now only when something may have changed
    for (;;) {
        if (rf-- <= 0) { for (int k = 0; k < 3; k++) have[k] = slot_info(k, &lv[k], &cy[k]); rf = 90; }
        n = 0;
        int anyhave = have[0] || have[1] || have[2];
        if (level == 2 && !anyhave) { level = 0; sel = 0; }
        if (level == 0) {
            if (anyhave) { items[n] = "LOAD GAME"; act[n++] = 10; items[n] = "NEW GAME"; act[n++] = 11; } else { items[n] = "NEW GAME"; act[n++] = 11; }
            items[n] = "CONTROLS"; act[n++] = 12; items[n] = "CREDITS"; act[n++] = 8; items[n] = "QUIT"; act[n++] = 9;
        } else if (level == 2 || level == 3) {
            for (int k = 0; k < 3; k++) { if (have[k]) snprintf(lab[n], sizeof lab[n], "HUNTER %d   LEVEL %d%s", k + 1, lv[k], cy[k] > 1 ? "  NG+" : ""); else snprintf(lab[n], sizeof lab[n], "HUNTER %d   EMPTY", k + 1); items[n] = lab[n]; act[n++] = k; }
            items[n] = "BACK"; act[n++] = 7;
        } else if (have[cs]) { items[n] = "CONTINUE"; act[n++] = 0; if (g_si_boss[cs] < 5) snprintf(lab[n], sizeof lab[n], "NEW GAME PLUS  %d OF 5 BOSSES", g_si_boss[cs]); else snprintf(lab[n], sizeof lab[n], "NEW GAME PLUS"); items[n] = lab[n]; act[n++] = 1; items[n] = "DELETE THIS HUNTER"; act[n++] = 2; items[n] = "BACK"; act[n++] = 3; }
        else { items[n] = "BEGIN A NEW HUNTER"; act[n++] = 0; items[n] = "BACK"; act[n++] = 3; }
        if (sel >= n) sel = n - 1;
        sceCtrlPeekBufferPositive(0, &pad, 1); unsigned p = pad.buttons & ~prev; prev = pad.buttons;
        float el = (float)(sceKernelGetProcessTimeWide() - t0) * 1e-6f, fade = el / 0.8f; if (fade > 1.0f) fade = 1.0f;
        int up = (p & SCE_CTRL_UP) != 0, dn = (p & SCE_CTRL_DOWN) != 0;
        if (pad.ly < 60 || pad.ly > 196) { if (stk_t <= 0.0f) { if (pad.ly < 60) up = 1; else dn = 1; stk_t = 0.22f; } else stk_t -= 0.016f; } else stk_t = 0.0f;
        if (up && sel > 0) { sel--; conf = 0; note[0] = 0; } if (dn && sel < n - 1) { sel++; conf = 0; note[0] = 0; }
        if ((p & SCE_CTRL_CIRCLE) && level == 1) { level = 2; sel = cs; conf = 0; note[0] = 0; }
        else if ((p & SCE_CTRL_CIRCLE) && (level == 2 || level == 3)) { level = 0; sel = 0; conf = 0; note[0] = 0; }
        else if (p & (SCE_CTRL_CROSS | SCE_CTRL_START)) {
            int a = act[sel]; rf = 0;
            if (level == 0) {
                if (a == 9) sceKernelExitProcess(0);
                if (a == 8) { credits_run(); prev = 0xffffffffu; continue; }
                if (a == 12) { controls_run(); prev = 0xffffffffu; continue; }
                if (a == 10) { level = 2; sel = 0; conf = 0; note[0] = 0; for (int k = 0; k < 3; k++) if (have[k]) { sel = k; break; } }
                else if (a == 11) {
                    int fe = -1; for (int k = 0; k < 3; k++) if (!have[k]) { fe = k; break; }
                    if (fe >= 0) { g_slot = fe; { FILE *sf_ = fopen("ux0:data/bbpsx/slot.txt", "w"); if (sf_) { fprintf(sf_, "%d\n", g_slot); fclose(sf_); } } res = 0; break; }
                    level = 3; sel = 0; conf = 0; snprintf(note, sizeof note, "ALL HUNTERS TAKEN  CHOOSE ONE TO ERASE"); }
            }
            else if (level == 2 || level == 3) {
                if (a == 7) { level = 0; sel = 0; conf = 0; note[0] = 0; }
                else if (level == 2) { cs = a; level = 1; sel = 0; conf = 0; note[0] = 0; }
                else if (!conf) { conf = 1; snprintf(note, sizeof note, "THIS ERASES HUNTER %d  PRESS X AGAIN", a + 1); }
                else { char fp_[96]; slot_file(fp_, sizeof fp_, "save", "bin", a); remove(fp_); slot_file(fp_, sizeof fp_, "lastpos", "txt", a); remove(fp_); slot_file(fp_, sizeof fp_, "ladders", "txt", a); remove(fp_); slot_file(fp_, sizeof fp_, "story", "txt", a); remove(fp_); slot_file(fp_, sizeof fp_, "storyb", "txt", a); remove(fp_);
                    g_slot = a; { FILE *sf_ = fopen("ux0:data/bbpsx/slot.txt", "w"); if (sf_) { fprintf(sf_, "%d\n", g_slot); fclose(sf_); } } res = 0; break; }
            }
            else if (a == 3) { level = 2; sel = cs; conf = 0; note[0] = 0; }
            else if (a == 1 && g_si_boss[cs] < 5) { snprintf(note, sizeof note, "DEFEAT ALL FIVE BOSSES FIRST"); }
            else if (a == 0 || a == 1) {
                if (a == 1 && !conf) { conf = 1; snprintf(note, sizeof note, "PRESS X AGAIN TO BEGIN NEW GAME PLUS"); }
                else { g_slot = cs; { FILE *sf_ = fopen("ux0:data/bbpsx/slot.txt", "w"); if (sf_) { fprintf(sf_, "%d\n", g_slot); fclose(sf_); } } res = a == 1; break; }
            } else if (a == 2) {
                if (!conf) { conf = 1; snprintf(note, sizeof note, "THIS ERASES THE HUNTER  PRESS X AGAIN"); }
                else { char fp_[96]; slot_file(fp_, sizeof fp_, "save", "bin", cs); remove(fp_); slot_file(fp_, sizeof fp_, "lastpos", "txt", cs); remove(fp_); slot_file(fp_, sizeof fp_, "ladders", "txt", cs); remove(fp_); slot_file(fp_, sizeof fp_, "story", "txt", cs); remove(fp_); slot_file(fp_, sizeof fp_, "storyb", "txt", cs); remove(fp_); level = 2; sel = cs; conf = 0; snprintf(note, sizeof note, "HUNTER %d ERASED", cs + 1); }
            }
        }
        title_draw(items, n, sel, fade, note); vglSwapBuffers(GL_FALSE);
    }
    { const char *ld[1] = { "LOADING" }; for (int k = 0; k < 2; k++) { title_draw(ld, 1, 0, 1.0f, ""); vglSwapBuffers(GL_FALSE); } }
    do { sceCtrlPeekBufferPositive(0, &pad, 1); } while (pad.buttons & (SCE_CTRL_CROSS | SCE_CTRL_START));
    return res;
}
static void splash_overlay(void) {      // drawn over every game frame until the world has been running for a while: it stays up through the loading and the first seconds of play
    if (!g_spl_on) return;
    float el = (float)(sceKernelGetProcessTimeWide() - g_spl_t0) * 1e-6f; g_spl_fr++;
    if (g_spl_fade0 < 0.0f && ((g_spl_fr >= 150 && el >= 4.0f) || el >= 9.0f)) { g_spl_fade0 = el; FILE *lg_ = log_on() ? fopen("ux0:data/bbpsx/splash_log.txt", "a") : NULL; if (lg_) { fprintf(lg_, "fade starts after %.1f s, %d frames\n", el, g_spl_fr); fclose(lg_); } }      // (or 9 s whatever the frame rate)      // 150 frames and 4 s: shaders compiled, the first map drawn
    float f = g_spl_fade0 < 0.0f ? 0.0f : (el - g_spl_fade0) / 0.8f;
    if (f >= 1.0f) { if (g_spl_tex) glDeleteTextures(1, &g_spl_tex); g_spl_tex = 0; g_spl_on = 0; return; }
    splash_draw(f, 0);
}
