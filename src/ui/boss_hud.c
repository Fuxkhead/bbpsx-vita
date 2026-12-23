// ui/boss_hud.c: large titles, boss health bar
static GLuint bigTex[3];
// big title text (a serif face pre-rendered into an alpha texture): which 0 = "PREY SLAUGHTERED" (512x64), 1 = "YOU DIED" (256x64); pixel coordinates, wpx = width
static void big_text(int which, float xc, float yc, float wpx, float r, float g, float b, float a) {
    int tw = which == 1 ? 256 : 512;
    if (!bigTex[which]) {
        const unsigned char *src = which == 1 ? BT_DIED : (which == 2 ? BT_NIGHT : BT_PREY); unsigned char *px = malloc((size_t)tw * 64 * 4);
        for (int i = 0; i < tw * 64; i++) { px[i * 4] = px[i * 4 + 1] = px[i * 4 + 2] = 255; px[i * 4 + 3] = src[i]; }
        glGenTextures(1, &bigTex[which]); glBindTexture(GL_TEXTURE_2D, bigTex[which]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, tw, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, px); free(px);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    float hpx = wpx * 64.0f / tw, x0 = xc - wpx * 0.5f, y0 = yc - hpx * 0.5f;
    float v[8] = { x0, y0, x0 + wpx, y0, x0, y0 + hpx, x0 + wpx, y0 + hpx }, uv[8] = { 0, 0, 1, 0, 0, 1, 1, 1 };
    glEnable(GL_TEXTURE_2D); glEnableClientState(GL_TEXTURE_COORD_ARRAY); glBindTexture(GL_TEXTURE_2D, bigTex[which]);
    glColor4f(r, g, b, a); glVertexPointer(2, GL_FLOAT, 0, v); glTexCoordPointer(2, GL_FLOAT, 0, uv); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
static void hud_text(const char *str, float xc, float y, float sz, float r, float g, float b, float a) {      // centred, cap height = 5 sz
    float w = fa_run(str, 0, 0, 5.0f * sz, 0, 0, 0, 0, 0), x = xc - w * 0.5f;
    fa_run(str, x + sz * 0.4f, y + sz * 0.4f, 5.0f * sz, 0, 0, 0, a * 0.85f, 1);
    fa_run(str, x, y, 5.0f * sz, r, g, b, a, 1);
}
static void boss_hud(float dt) {
    float W = RES_W / hud_k, Hh = RES_H / hud_k;
    if (g_boss_hpf >= 0.0f && !g_hud_menu) {                                     // boss health: a long bar along the bottom
        float bw = 640, bx = (W - bw) * 0.5f, by = Hh - 74;
        glDisable(GL_TEXTURE_2D);
        hud_rect((bx - 4) * hud_k, (by - 4) * hud_k, (bw + 8) * hud_k, 22 * hud_k, 0, 0, 0, 0.75f);
        hud_rect(bx * hud_k, by * hud_k, bw * hud_k, 14 * hud_k, 0.18f, 0.03f, 0.03f, 1.0f);
        hud_rect(bx * hud_k, by * hud_k, bw * g_boss_hpf * hud_k, 14 * hud_k, 0.75f, 0.08f, 0.08f, 1.0f);
        glEnable(GL_TEXTURE_2D);
        hud_text_mc(g_boss_name, W * 0.5f, by - 36, 5.4f, 0.9f, 0.85f, 0.8f, 1.0f);      /* boss_names_mc */
    }
    if (g_banner_t > 0.0f) {
        g_banner_t -= dt;
        float k = g_banner_t > 3.4f ? (4.0f - g_banner_t) / 0.6f : (g_banner_t < 0.8f ? g_banner_t / 0.8f : 1.0f); if (k < 0) k = 0; if (k > 1) k = 1;
        glDisable(GL_TEXTURE_2D); hud_rect(0, (Hh * 0.5f - 70) * hud_k, W * hud_k, 140 * hud_k, 0, 0, 0, 0.45f * k); glEnable(GL_TEXTURE_2D);
        { float cx = RES_W * 0.5f, cy = Hh * 0.5f * hud_k, bw = RES_W * 0.62f;
          for (int g = 3; g >= 1; g--) big_text(g_banner_which, cx, cy, bw * (1.0f + 0.035f * g), 0.2f, 0.9f, 0.75f, k * 0.14f);       // soft glow
          big_text(g_banner_which, cx, cy, bw, 0.55f, 1.0f, 0.9f, k); }
    }
    if (g_night_pend && g_banner_shown && g_banner_t <= 0.0f) { g_banner_shown = 0; g_night_pend = 0; if (!strcasecmp(cur_map, "gascoignearena")) cut_start(); else g_night_t = 5.0f; }      // night_sys: once 'PREY SLAUGHTERED' is gone
    if (g_night_t > 0.0f) {
        g_night_t -= dt;
        float k = g_night_t > 4.2f ? (5.0f - g_night_t) / 0.8f : (g_night_t < 1.2f ? g_night_t / 1.2f : 1.0f); if (k < 0) k = 0; if (k > 1) k = 1;
        glDisable(GL_TEXTURE_2D); hud_rect(0, (Hh * 0.5f - 50) * hud_k, W * hud_k, 100 * hud_k, 0, 0, 0, 0.45f * k); glEnable(GL_TEXTURE_2D);
        hud_text("THE NIGHT GROWS DEEP", W * 0.5f, Hh * 0.5f - 22, 9.0f, 0.82f, 0.86f, 1.0f, k);
    }
    if (g_vt_t > 0.0f) {      // map_volumes: the area name when you walk into a level-title volume
        g_vt_t -= dt; float k = g_vt_t > 4.2f ? (5.0f - g_vt_t) / 0.8f : (g_vt_t < 1.2f ? g_vt_t / 1.2f : 1.0f); if (k < 0) k = 0; if (k > 1) k = 1;
        hud_text(g_vt_txt, W * 0.5f, Hh * 0.30f, 7.0f, 0.93f, 0.88f, 0.76f, k);
    }
    if (g_msg_t > 0.0f) {                                                        // door locked / item picked up: a line of text above the prompt
        g_msg_t -= dt;
        float a = g_msg_t < 0.5f ? g_msg_t / 0.5f : 1.0f; if (a < 0.0f) a = 0.0f;
        hud_text(g_msg, W * 0.5f, Hh * 0.64f, 3.4f, 0.96f, 0.9f, 0.76f, a);
    }
    if (g_lampoff_t > 0.0f && !g_wm_open) hud_text_mc("the lamp isn't functional for now", W * 0.5f, Hh * 0.64f, 3.4f, 0.96f, 0.9f, 0.76f, g_lampoff_t < 0.5f ? g_lampoff_t / 0.5f : 1.0f);
    if (g_lampoff_t > 0.0f) { g_lampoff_t -= dt; if (g_lampoff_t < 0.0f) g_lampoff_t = 0.0f; }
}

