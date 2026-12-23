// ui/splash.c: fades, boot logo, crosshair
static void draw_fade(float a) {                  // black overlay for map changes
    glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrthof(0, RES_W, RES_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glEnableClientState(GL_VERTEX_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    hud_rect(-10, -10, RES_W + 20, RES_H + 20, 0, 0, 0, a > 1.0f ? 1.0f : a);
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
    glColor4f(1, 1, 1, 1);
    glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D); glEnableClientState(GL_TEXTURE_COORD_ARRAY); glEnable(GL_DEPTH_TEST); glEnable(GL_FOG); glEnable(GL_ALPHA_TEST);
}
// boot_splash: ux0:data/bbpsx/logo.bin (u16 w, u16 h, RGBA) is shown as soon as the screen is up, kept while everything loads (at least 2.5 s), then fades out
static GLuint g_spl_tex; static int g_spl_hasa; static int g_spl_w, g_spl_h, g_spl_on; static uint64_t g_spl_t0;      // g_spl_on: the boot screen is up (with or without the logo file)
static void splash_draw(float fadeout, int clear) {      // fadeout 0 = fully shown ... 1 = gone; clear 0 = drawn over the running game
    if (clear) { glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); }
    else if (fadeout < 1.0f) draw_fade(1.0f - fadeout);      // black behind the logo
    if (g_spl_on && fadeout < 1.0f) {
        glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glEnable(GL_TEXTURE_2D); if (fadeout > 0.0f) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); } else glDisable(GL_BLEND);
        glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrthof(0, RES_W, RES_H, 0, -1, 1);
        glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
        glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        if (g_spl_tex) {
        float sc = (float)RES_W / g_spl_w, sh = (float)RES_H / g_spl_h; if (sh < sc) sc = sh;
        float w = g_spl_w * sc, h = g_spl_h * sc, x = (RES_W - w) * 0.5f, y = (RES_H - h) * 0.5f;
        float v[8] = { x, y, x + w, y, x, y + h, x + w, y + h }, t[8] = { 0, 0, 1, 0, 0, 1, 1, 1 };
        glBindTexture(GL_TEXTURE_2D, g_spl_tex); glColor4f(1, 1, 1, 1.0f - fadeout);
        glVertexPointer(2, GL_FLOAT, 0, v); glTexCoordPointer(2, GL_FLOAT, 0, t); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4); }
        { const char *cr_ = "REBUILT BY FUXKHEAD"; float csz_ = 1.6f, cw_ = fa_run(cr_, 0, 0, 5.0f * csz_, 0, 0, 0, 0, 0), hk_ = hud_k; hud_k = 1.0f;      // credit: small, bottom right corner (the font code scales by hud_k, which only the in-game HUD sets - so 1 here)
          glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glEnable(GL_TEXTURE_2D); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
          hud_text(cr_, RES_W - 14.0f - cw_ * 0.5f, RES_H - 14.0f - 5.0f * csz_, csz_, 0.75f, 0.75f, 0.78f, 0.85f * (1.0f - fadeout)); { float vw_ = fa_run("1.09", 0, 0, 5.0f * csz_, 0, 0, 0, 0, 0); hud_text("1.09", 14.0f + vw_ * 0.5f, RES_H - 14.0f - 5.0f * csz_, csz_, 0.75f, 0.75f, 0.78f, 0.85f * (1.0f - fadeout)); } hud_k = hk_; glDisable(GL_BLEND); }
        glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
        glColor4f(1, 1, 1, 1); glDisable(GL_BLEND); glEnable(GL_DEPTH_TEST); glEnable(GL_FOG); glEnable(GL_ALPHA_TEST);
    }
    if (clear && fadeout > 0.0f) draw_fade(fadeout);
}
static void splash_begin(void) {
    g_spl_t0 = sceKernelGetProcessTimeWide(); g_spl_on = 1;
    FILE *f = fopen("ux0:data/bbpsx/logo.bin", "rb"); if (!f) f = fopen("app0:logo.bin", "rb");
    { FILE *lg_ = log_on() ? fopen("ux0:data/bbpsx/splash_log.txt", "w") : NULL; if (lg_) { fprintf(lg_, "logo.bin %s\n", f ? "found" : "NOT FOUND (put it in ux0:data/bbpsx/)"); fclose(lg_); } }
    if (f) {
        uint16_t hd[2];
        if (fread(hd, 2, 2, f) == 2 && hd[0] > 0 && hd[1] > 0 && hd[0] <= 1024 && hd[1] <= 1024) {
            size_t n = (size_t)hd[0] * hd[1] * 4; uint8_t *px = malloc(n);
            if (px && fread(px, 1, n, f) == n) {
                g_spl_w = hd[0]; g_spl_h = hd[1]; for (size_t q_ = 3; q_ < n; q_ += 4) if (px[q_] < 250) { g_spl_hasa = 1; break; } glGenTextures(1, &g_spl_tex); tex_upload(g_spl_tex, g_spl_w, g_spl_h, px); { FILE *lg_ = log_on() ? fopen("ux0:data/bbpsx/splash_log.txt", "a") : NULL; if (lg_) { fprintf(lg_, "loaded %dx%d, drawing\n", g_spl_w, g_spl_h); fclose(lg_); } }
                glBindTexture(GL_TEXTURE_2D, g_spl_tex);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            }
            free(px);
        }
        fclose(f);
    }
    for (int i = 0; i < 3; i++) { splash_draw(0.0f, 1); vglSwapBuffers(GL_FALSE); }
}
static void crosshair_draw(void) {      // free_aim: T_crosshair (crosshair.bin, made by make_crosshair.sh) at the screen's centre, or four small ticks and a dot when the file isn't there
    if (!g_xh_tried) { g_xh_tried = 1; FILE *f = fopen("ux0:data/bbpsx/crosshair.bin", "rb"); if (f) { uint16_t hd[2]; if (fread(hd, 2, 2, f) == 2 && hd[0] > 0 && hd[1] > 0 && hd[0] <= 512 && hd[1] <= 512) { size_t n = (size_t)hd[0] * hd[1] * 4; uint8_t *px = malloc(n); if (px && fread(px, 1, n, f) == n) { g_xh_w = hd[0]; g_xh_h = hd[1]; glGenTextures(1, &g_xh_tex); glBindTexture(GL_TEXTURE_2D, g_xh_tex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g_xh_w, g_xh_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); } free(px); } fclose(f); } }
    glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrthof(0, RES_W, RES_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); glEnableClientState(GL_VERTEX_ARRAY);
    float cx = RES_W * 0.5f, cy = RES_H * 0.5f;
    if (g_xh_tex) {
        float sz = 40.0f, v[8] = { cx - sz * 0.5f, cy - sz * 0.5f, cx + sz * 0.5f, cy - sz * 0.5f, cx - sz * 0.5f, cy + sz * 0.5f, cx + sz * 0.5f, cy + sz * 0.5f }, t[8] = { 0, 0, 1, 0, 0, 1, 1, 1 };
        glEnable(GL_TEXTURE_2D); glEnableClientState(GL_TEXTURE_COORD_ARRAY); glBindTexture(GL_TEXTURE_2D, g_xh_tex); glColor4f(1, 1, 1, 0.95f);
        glVertexPointer(2, GL_FLOAT, 0, v); glTexCoordPointer(2, GL_FLOAT, 0, t); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    } else {
        glDisable(GL_TEXTURE_2D); glDisableClientState(GL_TEXTURE_COORD_ARRAY); glColor4f(0.95f, 0.95f, 0.95f, 0.9f);
        float q[5][8] = { { cx - 14, cy - 1, cx - 6, cy - 1, cx - 14, cy + 1, cx - 6, cy + 1 }, { cx + 6, cy - 1, cx + 14, cy - 1, cx + 6, cy + 1, cx + 14, cy + 1 }, { cx - 1, cy - 14, cx + 1, cy - 14, cx - 1, cy - 6, cx + 1, cy - 6 }, { cx - 1, cy + 6, cx + 1, cy + 6, cx - 1, cy + 14, cx + 1, cy + 14 }, { cx - 1.5f, cy - 1.5f, cx + 1.5f, cy - 1.5f, cx - 1.5f, cy + 1.5f, cx + 1.5f, cy + 1.5f } };
        for (int k = 0; k < 5; k++) { glVertexPointer(2, GL_FLOAT, 0, q[k]); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4); }
        glEnable(GL_TEXTURE_2D); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    }
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
    glColor4f(1, 1, 1, 1); glDisable(GL_BLEND); glEnable(GL_DEPTH_TEST); glEnable(GL_FOG); glEnable(GL_ALPHA_TEST);
}
static int g_spl_fr; static float g_spl_fade0 = -1.0f;
