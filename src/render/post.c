// render/post.c: fall weight, dark and CRT overlays, low-res target, motion blur
static float fall_weight(void) {      // fall_weight: the hidden equip load: 0.7 with nothing carried up to 1.0 fully loaded; every weapon you own counts (equipped or not), plus the hat and garb you wear
    static const float WW[NWPN] = { 6, 9, 7, 0, 4, 2, 6, 8, 7, 3, 4, 11, 0, 0, 7, 9, 0 };
    float w = 0.0f; for (int i = 0; i < NWPN; i++) if (g_wown[i]) w += WW[i];
    if (g_att[0] > 0) w += 2.0f; if (g_att[1] > 0) w += 6.0f;
    float load = w / 45.0f; if (load > 1.0f) load = 1.0f;
    return 0.7f + 0.3f * load;
}

static float g_dark = 0.45f;      /* dark_overlay: how much the 3D picture is dimmed (0 - 0.7), works with the lighting shader off; dark.txt */
static int g_dark_done = 0;      /* dark_overlay already drawn this frame (before the fire / glow pass, so lights are not dimmed) */
static void dark_overlay(void) {
    float dk_ = g_dark * (1.0f - 0.85f * g_dream_day);
    if (g_dream_day > 0.01f) {      // a pale, slightly warm wash over the 3D picture: lifts the sky and the whole garden
        glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrthof(0, 1, 1, 0, -1, 1); glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
        glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); glEnableClientState(GL_VERTEX_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        static const float qd_[12] = { 0,0, 1,0, 0,1, 1,0, 1,1, 0,1 };
        glColor4f(0.55f, 0.60f, 0.78f, 0.05f * g_dream_day); glVertexPointer(2, GL_FLOAT, 0, qd_); glDrawArrays(GL_TRIANGLES, 0, 6);
        glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
    }
    if (dk_ < 0.01f) return;
    glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrthof(0, 1, 1, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); glEnableClientState(GL_VERTEX_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    static const float q_[12] = { 0,0, 1,0, 0,1, 1,0, 1,1, 0,1 };
    glColor4f(0.0f, 0.0f, 0.0f, dk_); glVertexPointer(2, GL_FLOAT, 0, q_); glDrawArrays(GL_TRIANGLES, 0, 6);
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
}
static void crt_save(void) { FILE *cf_ = fopen("ux0:data/bbpsx/crt.txt", "w"); if (cf_) { fprintf(cf_, "%d\n", g_crt); fclose(cf_); } }
static void crt_style_step(int dir) {      /* crt_style: OFF -> BASIC (scanlines + vignette, the old default) -> FULL (adds the phosphor mask, the rounded screen with its glare, and signal noise) */
    int cur = g_crt == 0 ? 0 : (g_crt == 3 ? 1 : (g_crt == 31 ? 2 : -1)), nx = cur < 0 ? (dir > 0 ? 1 : 2) : (cur + dir + 3) % 3;
    g_crt = nx == 0 ? 0 : (nx == 1 ? 3 : 31); crt_save(); say(nx == 0 ? "CRT OFF" : (nx == 1 ? "CRT BASIC" : "CRT FULL"));
}
static void crt_overlay(void) {      // screen_fx: scanlines (every other row darkened); CRT adds a darkened edge vignette and a faint bright band rolling down the screen
    if (g_crt <= 0) return;
    static float tm_; tm_ += 0.0167f;
    glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrthof(0, RES_W, RES_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); glEnableClientState(GL_VERTEX_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    if (g_crt & 1) {   // scanlines: one draw call for every dark row
        static float sl[300 * 12]; int n = 0, rows = RES_H / 2; if (rows > 300) rows = 300;
        for (int i = 0; i < rows; i++) { float y0 = (float)(i * 2 + 1), y1 = y0 + 1.0f, x1 = (float)RES_W; float *q = sl + n * 12; q[0] = 0; q[1] = y0; q[2] = x1; q[3] = y0; q[4] = 0; q[5] = y1; q[6] = x1; q[7] = y0; q[8] = x1; q[9] = y1; q[10] = 0; q[11] = y1; n++; }
        glColor4f(0.0f, 0.0f, 0.0f, (g_crt & 2) ? 0.34f : 0.28f); glVertexPointer(2, GL_FLOAT, 0, sl); glDrawArrays(GL_TRIANGLES, 0, n * 6);
    }
    if (g_crt & 2) {
        float W = (float)RES_W, Hh = (float)RES_H, tx = W * 0.012f, ty = Hh * 0.012f;
        for (int i = 0; i < 10; i++) { float w = (i + 1) * tx, h = (i + 1) * ty, a = 0.05f;      // nested frames: the edge gets every layer, the middle none
            hud_rect(0, 0, W, h, 0, 0, 0, a); hud_rect(0, Hh - h, W, h, 0, 0, 0, a); hud_rect(0, h, w, Hh - 2 * h, 0, 0, 0, a); hud_rect(W - w, h, w, Hh - 2 * h, 0, 0, 0, a); }
        float by = fmodf(tm_ * 70.0f, Hh + 120.0f) - 60.0f;      // the rolling band
        for (int bi_ = 0; bi_ < 10; bi_++) { float bh_ = 110.0f - bi_ * 10.0f; hud_rect(0, by - bh_ * 0.5f, W, bh_, 1, 1, 1, 0.0018f); }      /* a soft, much fainter band: ten thin layers instead of three hard-edged ones */
    }
    if (g_crt & 4) {      /* phosphor mask: every third pixel column keeps one colour and dims the other two (multiplied into the picture) */
        static float mk[3][330 * 12]; int nc = RES_W / 3; if (nc > 330) nc = 330; static int mk_w = -1;
        if (mk_w != RES_W) { mk_w = RES_W; for (int c = 0; c < 3; c++) for (int i = 0; i < nc; i++) { float x0 = (float)(i * 3 + c), x1 = x0 + 1.0f, y1 = (float)RES_H; float *q = mk[c] + i * 12; q[0] = x0; q[1] = 0; q[2] = x1; q[3] = 0; q[4] = x0; q[5] = y1; q[6] = x1; q[7] = 0; q[8] = x1; q[9] = y1; q[10] = x0; q[11] = y1; } }
        glBlendFunc(GL_DST_COLOR, GL_ZERO);
        for (int c = 0; c < 3; c++) { glColor4f(c == 0 ? 1.0f : 0.80f, c == 1 ? 1.0f : 0.80f, c == 2 ? 1.0f : 0.80f, 1.0f); glVertexPointer(2, GL_FLOAT, 0, mk[c]); glDrawArrays(GL_TRIANGLES, 0, nc * 6); }
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    if (g_crt & 8) {      /* screen frame: the picture is a rounded, slightly bulging tube - black in the four corners - with a faint glass glare top left */
        float W = (float)RES_W, Hh = (float)RES_H, r = Hh * 0.075f; enum { SEG = 10 }; static float cv[4 * SEG * 6]; int n = 0;
        for (int c = 0; c < 4; c++) { float cx = (c & 1) ? W - r : r, cy = (c & 2) ? Hh - r : r, ox = (c & 1) ? W : 0.0f, oy = (c & 2) ? Hh : 0.0f, sx = (c & 1) ? 1.0f : -1.0f, sy = (c & 2) ? 1.0f : -1.0f;
            for (int i = 0; i < SEG; i++) { float a0 = 1.5707963f * (float)i / SEG, a1 = 1.5707963f * (float)(i + 1) / SEG; float *q = cv + n * 6;
                q[0] = ox; q[1] = oy; q[2] = cx + sx * cosf(a0) * r; q[3] = cy + sy * sinf(a0) * r; q[4] = cx + sx * cosf(a1) * r; q[5] = cy + sy * sinf(a1) * r; n++; } }
        glColor4f(0.0f, 0.0f, 0.0f, 1.0f); glVertexPointer(2, GL_FLOAT, 0, cv); glDrawArrays(GL_TRIANGLES, 0, n * 3);
        { static float gf[(16 + 2) * 2]; static unsigned char gc[(16 + 2) * 4]; float gx = W * 0.2f, gy = Hh * 0.2f, rx = W * 0.2f, ry = Hh * 0.13f;
          gf[0] = gx; gf[1] = gy; gc[0] = 255; gc[1] = 255; gc[2] = 255; gc[3] = 22; for (int i = 0; i <= 16; i++) { float a = 6.2831853f * (float)i / 16.0f; gf[(i + 1) * 2] = gx + cosf(a) * rx; gf[(i + 1) * 2 + 1] = gy + sinf(a) * ry; gc[(i + 1) * 4] = 255; gc[(i + 1) * 4 + 1] = 255; gc[(i + 1) * 4 + 2] = 255; gc[(i + 1) * 4 + 3] = 0; }
          glBlendFunc(GL_SRC_ALPHA, GL_ONE); glEnableClientState(GL_COLOR_ARRAY); glColorPointer(4, GL_UNSIGNED_BYTE, 0, gc); glVertexPointer(2, GL_FLOAT, 0, gf); glDrawArrays(GL_TRIANGLE_FAN, 0, 18); glDisableClientState(GL_COLOR_ARRAY); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); }
    }
    if (g_crt & 16) {      /* signal noise: a faint brightness flicker, now and then a thin bright tear line and a slow dark band */
        float W = (float)RES_W, Hh = (float)RES_H; static unsigned ns_ = 12345u; ns_ = ns_ * 1664525u + 1013904223u; float f_ = (float)((ns_ >> 16) & 255) / 255.0f;
        hud_rect(0, 0, W, Hh, f_ > 0.5f ? 1.0f : 0.0f, f_ > 0.5f ? 1.0f : 0.0f, f_ > 0.5f ? 1.0f : 0.0f, 0.012f * (f_ > 0.5f ? f_ - 0.5f : 0.5f - f_) * 2.0f);
        ns_ = ns_ * 1664525u + 1013904223u; if (((ns_ >> 16) & 15) == 0) { ns_ = ns_ * 1664525u + 1013904223u; float ty = (float)((ns_ >> 16) % (unsigned)RES_H); hud_rect(0, ty, W, 2.0f, 1, 1, 1, 0.05f); }
        float by2 = fmodf(tm_ * 23.0f, Hh + 160.0f) - 80.0f; for (int bi_ = 0; bi_ < 6; bi_++) { float bh_ = 150.0f - bi_ * 22.0f; hud_rect(0, by2 - bh_ * 0.5f, W, bh_, 0, 0, 0, 0.012f); }
    }
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
    glColor4f(1, 1, 1, 1); glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D); glEnableClientState(GL_TEXTURE_COORD_ARRAY); glEnable(GL_DEPTH_TEST); glEnable(GL_FOG); glEnable(GL_ALPHA_TEST);      // give the 3D pass back its state (same as the other overlays): without this the next frame drew with depth test / texturing / fog off
}

static const int LOWRES_W[5] = { 320, 400, 480, 640, 960 }, LOWRES_H[5] = { 182, 226, 272, 362, 544 }; static int g_r3i = 2;      /* 3D resolutions the in-game row steps through: PS1, middle, half, 2/3, full */
static void lowres_make(void) {      /* lowres_3d: make the small off-screen image the 3D scene is drawn into */
    g_fb_flip = fopen_exists("ux0:data/bbpsx/fbflip.txt");
    glGenTextures(1, &g_fbo_tex); glBindTexture(GL_TEXTURE_2D, g_fbo_tex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g_r3w, g_r3h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &g_fbo); glBindFramebuffer(GL_FRAMEBUFFER, g_fbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_fbo_tex, 0);
    glGenRenderbuffers(1, &g_fbo_depth); glBindRenderbuffer(GL_RENDERBUFFER, g_fbo_depth); glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, g_r3w, g_r3h); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, g_fbo_depth);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { g_lowfb = 0; maplog("load: lowres framebuffer incomplete, drawing at full resolution%s%s", "", ""); }
    else { char t_[64]; snprintf(t_, sizeof t_, "3D at %dx%d, HUD at %dx%d", g_r3w, g_r3h, RES_W, RES_H); maplog("load: lowres %s%s", t_, ""); }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
static int g_r3_user = 2, g_r3_auto = 0;      /* auto_res: g_r3_user = the resolution you picked (the one that is saved); g_r3_auto = the game has lowered it for now */
static void lowres_step(int dir) {      /* the System menu row: step the 3D resolution, rebuild the off-screen image, remember it */
    int i = g_r3i + dir; if (i < 0) i = 4; if (i > 4) i = 0;
    glFinish(); glBindFramebuffer(GL_FRAMEBUFFER, 0); glDeleteFramebuffers(1, &g_fbo); glDeleteRenderbuffers(1, &g_fbo_depth); glDeleteTextures(1, &g_fbo_tex);
    g_r3i = i; g_r3w = LOWRES_W[i]; g_r3h = LOWRES_H[i]; lowres_make();
    if (!g_r3_auto) { g_r3_user = i; FILE *rf_ = fopen("ux0:data/bbpsx/res3d.txt", "w"); if (rf_) { fprintf(rf_, "%d\n", i); fclose(rf_); } }
}
static int g_ares_on = 1;      /* auto_res on / off (System menu; autores_off.txt on the card = off) */
static void ares_toggle(void) { g_ares_on = !g_ares_on; if (g_ares_on) remove("ux0:data/bbpsx/autores_off.txt"); else { FILE *f_ = fopen("ux0:data/bbpsx/autores_off.txt", "w"); if (f_) { fprintf(f_, "off\n"); fclose(f_); } } }
static void autores_tick(float dt, int paused, const char *map) {      /* auto_res: where the graphics chip is the limit the 3D image drops a step, but NEVER below the default 480x272 (or below your own pick if that is lower), and it climbs back by itself after 40 s of smooth running; if it has to drop again after a climb it stays down for that visit. A map change starts at your own choice again. With the 30 / 24 fps caps the frame time is held up by the cap, so only a frame time well over the cap counts as slow, and it does not climb on its own. Off: System menu row or autores_off.txt. */
    static char lm_[40]; static float t_, sum_, up_t_; static int n_, tried_, locked_;
    if (!g_lowfb) return;
    if (!g_ares_on || strcmp(lm_, map)) { snprintf(lm_, sizeof lm_, "%s", map); t_ = sum_ = up_t_ = 0.0f; n_ = 0; tried_ = locked_ = 0; if (g_r3i != g_r3_user) { g_r3_auto = 1; lowres_step(g_r3_user - g_r3i); } g_r3_auto = 0; return; }
    if (paused || dt > 0.1f) { t_ = sum_ = 0.0f; n_ = 0; return; }
    t_ += dt; sum_ += dt; n_++;
    int dropped_ = g_r3i < g_r3_user; if (dropped_) up_t_ += dt; else up_t_ = 0.0f;
    if (t_ < 6.0f) return;
    float avg_ = sum_ / (float)n_; t_ = sum_ = 0.0f; n_ = 0;
    float per_ = g_fps_cap == 30 ? 1.0f / 30.0f : (g_fps_cap == 45 ? 1.0f / 45.0f : (g_fps_cap == 24 ? 1.0f / 24.0f : 0.0f)), slow_ = per_ > 0.0f ? per_ * 1.35f : 0.027f, fast_ = 0.019f;
    int floor_ = g_r3_user < 2 ? g_r3_user : 2;
    if (avg_ > slow_ && g_r3i > floor_) { if (tried_) locked_ = 1; g_r3_auto = 1; lowres_step(-1); { char t_[96]; snprintf(t_, sizeof t_, "auto_res: %.0f fps, image now %d wide", 1.0f / avg_, LOWRES_W[g_r3i]); maplog("%s%s", t_, ""); } }
    else if (dropped_ && !locked_ && per_ <= 0.0f && up_t_ >= 40.0f && avg_ < fast_) { tried_ = 1; up_t_ = 0.0f; g_r3_auto = 1; lowres_step(1); g_r3_auto = g_r3i != g_r3_user; { char t_[96]; snprintf(t_, sizeof t_, "auto_res: smooth again, image back to %d wide", LOWRES_W[g_r3i]); maplog("%s%s", t_, ""); } }
}
static const char *ob_vv_src =
    "uniform float4x4 wvp;\n"
    "uniform float4x4 wvpP;\n"
    "uniform float2 snapHalf;\n"
    "uniform float2 uvOffset;\n"
    "uniform float useP;\n"
    "void main(\n"
    "    float3 aPos,\n"
    "    float2 aUV,\n"
    "    float3 aPrev,\n"
    "    float4 out vPosition : POSITION,\n"
    "    float2 out vUV : TEXCOORD0,\n"
    "    float2 out vVel : TEXCOORD1\n"
    ") {\n"
    "    float4 p = mul(float4(aPos, 1.0f), wvp);\n"
    "    float4 q = mul(float4(aPrev, 1.0f), wvpP);\n"
    "    float2 a = p.xy / max(p.w, 0.05f);\n"
    "    float2 b = q.xy / max(q.w, 0.05f);\n"
    "    vVel = a - b;\n"
    "    if (useP > 0.5f) {\n"
    "        p = q;\n"
    "    } else if (snapHalf.x > 0.0f && p.w > 0.05f) {\n"
    "        float2 ndc = p.xy / p.w;\n"
    "        ndc = floor(ndc * snapHalf + 0.5f) / snapHalf;\n"
    "        p.xy = ndc * p.w;\n"
    "    }\n"
    "    p.z = p.z - p.w * 0.0002f;\n"
    "    vPosition = p;\n"
    "    vUV = aUV + uvOffset;\n"
    "}\n";
static const char *ob_vf_src =
    "uniform sampler2D tex;\n"
    "uniform float alphaCut;\n"
    "float4 main(\n"
    "    float2 vUV : TEXCOORD0,\n"
    "    float2 vVel : TEXCOORD1\n"
    ") {\n"
    "    float4 c = tex2D(tex, vUV);\n"
    "    if (c.a <= alphaCut) discard;\n"
    "    float2 v = vVel;\n"
    "    if (v.y < 0.0f) v = -v;\n"
    "    float m = length(v);\n"
    "    float lv = floor(sqrt(saturate(m * 4.0f)) * 15.0f + 0.5f);\n"
    "    float code = 0.0f;\n"
    "    if (lv >= 1.0f) {\n"
    "        float ang = atan2(v.y, v.x);\n"
    "        float idx = min(floor(ang * 4.7746483f), 14.0f);\n"
    "        code = idx * 16.0f + lv;\n"
    "    }\n"
    "    return float4(0.0f, 0.0f, 0.0f, code / 255.0f);\n"
    "}\n";
static const char *ob_bv_src =
    "void main(\n"
    "    float2 aPos,\n"
    "    float2 aUV,\n"
    "    float4 out vPosition : POSITION,\n"
    "    float2 out vUV : TEXCOORD0\n"
    ") {\n"
    "    vPosition = float4(aPos, 0.0f, 1.0f);\n"
    "    vUV = aUV;\n"
    "}\n";
static const char *ob_bf_src =
    "uniform sampler2D tex;\n"
    "uniform float strength;\n"
    "uniform float yd;\n"
    "float4 main(float2 vUV : TEXCOORD0) {\n"
    "    float4 base = tex2D(tex, vUV);\n"
    "    float code = floor(base.a * 255.0f + 0.5f);\n"
    "    if (strength < 0.0f) return float4(base.a, base.a, base.a, 1.0f);\n"
    "    if (code < 1.0f || code >= 240.0f) return float4(base.rgb, 1.0f);\n"
    "    float idx = floor(code / 16.0f);\n"
    "    float lv = code - idx * 16.0f;\n"
    "    float ang = (idx + 0.5f) * 0.20943951f;\n"
    "    float m = 0.25f * (lv / 15.0f) * (lv / 15.0f);\n"
    "    float2 d = float2(cos(ang), sin(ang) * yd) * (m * 0.5f * strength);\n"
    "    float3 s = base.rgb;\n"
    "    s = s + tex2D(tex, vUV - d * 0.5f).rgb;\n"
    "    s = s + tex2D(tex, vUV - d * 0.357f).rgb;\n"
    "    s = s + tex2D(tex, vUV - d * 0.214f).rgb;\n"
    "    s = s + tex2D(tex, vUV - d * 0.071f).rgb;\n"
    "    s = s + tex2D(tex, vUV + d * 0.071f).rgb;\n"
    "    s = s + tex2D(tex, vUV + d * 0.214f).rgb;\n"
    "    s = s + tex2D(tex, vUV + d * 0.357f).rgb;\n"
    "    s = s + tex2D(tex, vUV + d * 0.5f).rgb;\n"
    "    return float4(s * 0.11111111f, 1.0f);\n"
    "}\n";
static PS1Shader g_ovs; static GLuint g_obb_prog; static GLint g_obb_tex = -1, g_obb_str = -1, g_obb_yd = -1, g_ovs_useP = -1;
static unsigned g_ob_fbo, g_ob_tex, g_ob_out; static int g_ob_w, g_ob_h, g_ob_init;
typedef struct { Char *c; float *prev; uint32_t nv; unsigned stamp; float x, y, z, f; } ObSlot;
static ObSlot g_obs[24]; static unsigned g_ob_frame;
static const float OB_STR[4] = { 0.0f, 0.6f, 1.0f, 1.8f };
static const char *OB_NAMES[4] = { "OFF", "LIGHT", "MEDIUM", "HEAVY" };
static GLuint ob_compile(const char *vsrc, const char *fsrc, const char *a0, const char *a1, const char *a2) {
    GLuint vs = glCreateShader(GL_CG_VERTEX_SHADER_EXT), fs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    GLint vl = (GLint)strlen(vsrc), fl = (GLint)strlen(fsrc), okv = 0, okf = 0, lk = 0;
    glShaderSource(vs, 1, &vsrc, &vl); glCompileShader(vs); glShaderSource(fs, 1, &fsrc, &fl); glCompileShader(fs);
    glGetShaderiv(vs, GL_COMPILE_STATUS, &okv); glGetShaderiv(fs, GL_COMPILE_STATUS, &okf);
    if (!okv || !okf) return 0;
    GLuint pr = glCreateProgram(); glAttachShader(pr, vs); glAttachShader(pr, fs);
    if (a0) { glBindAttribLocation(pr, 0, a0); }
    if (a1) { glBindAttribLocation(pr, 1, a1); }
    if (a2) { glBindAttribLocation(pr, 2, a2); }
    glLinkProgram(pr); glGetProgramiv(pr, GL_LINK_STATUS, &lk);
    return lk ? pr : 0;
}
static int ob_init(void) {      /* object_blur: both programs are compiled once; if the compiler refuses either, the row says so and nothing else changes */
    if (g_ob_init) return !g_ob_bad;
    g_ob_init = 1; memset(&g_ovs, 0, sizeof g_ovs);
    GLuint a = ob_compile(ob_vv_src, ob_vf_src, "aPos", "aUV", "aPrev"), b = a ? ob_compile(ob_bv_src, ob_bf_src, "aPos", "aUV", NULL) : 0;
    if (!a || !b) { g_ob_bad = 1; maplog("object blur: shaders failed to compile (%s)%s", a ? "blur" : "velocity", ""); return 0; }
    g_ovs.prog = a; g_ovs.wvp = glGetUniformLocation(a, "wvp"); g_vel_wvpP = glGetUniformLocation(a, "wvpP"); g_ovs.snapHalf = glGetUniformLocation(a, "snapHalf"); g_ovs.uvOffset = glGetUniformLocation(a, "uvOffset");
    g_ovs_useP = glGetUniformLocation(a, "useP"); g_ovs.alphaCut = glGetUniformLocation(a, "alphaCut"); g_ovs.tex = glGetUniformLocation(a, "tex"); g_ovs.affineAmt = -1; g_ovs.fogColor = -1; g_ovs.fogRange = -1;
    g_obb_prog = b; g_obb_tex = glGetUniformLocation(b, "tex"); g_obb_str = glGetUniformLocation(b, "strength"); g_obb_yd = glGetUniformLocation(b, "yd");
    if (g_ovs.wvp < 0 || g_vel_wvpP < 0 || g_ovs_useP < 0 || g_ovs.tex < 0 || g_ovs.alphaCut < 0 || g_obb_tex < 0 || g_obb_str < 0 || g_obb_yd < 0) { g_ob_bad = 1; maplog("object blur: a shader input is missing, switched off%s%s", "", ""); return 0; }
    maplog("object blur: shaders ready%s%s", "", ""); return 1;
}
static void ob_free(void) { if (g_ob_w) { glBindFramebuffer(GL_FRAMEBUFFER, 0); glDeleteFramebuffers(1, &g_ob_fbo); glDeleteTextures(1, &g_ob_tex); } g_ob_w = g_ob_h = 0; g_ob_out = 0; }
static int ob_make(void) {
    glGenTextures(1, &g_ob_tex); glGenFramebuffers(1, &g_ob_fbo);
    glBindTexture(GL_TEXTURE_2D, g_ob_tex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g_r3w, g_r3h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindFramebuffer(GL_FRAMEBUFFER, g_ob_fbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_ob_tex, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { g_ob_w = 1; ob_free(); g_ob_bad = 1; maplog("object blur: framebuffer incomplete, switched off%s%s", "", ""); return 0; }
    glBindFramebuffer(GL_FRAMEBUFFER, 0); g_ob_w = g_r3w; g_ob_h = g_r3h; return 1;
}
static void ob_step(int d) { g_ob_lvl = (g_ob_lvl + d + 4) % 4; FILE *f_ = fopen("ux0:data/bbpsx/oblur.txt", "w"); if (f_) { fprintf(f_, "%d\n", g_ob_lvl); fclose(f_); } }
static ObSlot *ob_slot(Char *c) {
    int w_ = 0; for (int i = 0; i < 24; i++) { if (g_obs[i].c == c) return &g_obs[i]; if (g_obs[i].stamp < g_obs[w_].stamp) w_ = i; }
    ObSlot *s = &g_obs[w_]; free(s->prev); memset(s, 0, sizeof *s); s->c = c; return s;
}
static void ob_apply(int snap_on, float alpha_cut) {      /* object_blur: called once the 3D scene is drawn, before motion_blur and the present; see the note above ObRec */
    static char lm_[40]; if (strcmp(lm_, cur_map)) { snprintf(lm_, sizeof lm_, "%s", cur_map); for (int i = 0; i < 24; i++) g_obs[i].stamp = 0; }
    int n_ = g_ob_n; g_ob_n = 0; g_ob_rec = 0; g_ob_out = 0;
    if (g_ob_lvl <= 0 || !g_lowfb || g_ob_bad || n_ <= 0) return;
    if (!ob_init()) return;
    g_ob_frame++;
    float ppos_[16][4]; int use_[16], any_ = 0;
    for (int i = 0; i < n_; i++) {
        ObRec *r = &g_obr[i]; ObSlot *s = ob_slot(r->c);
        float dx = r->x - s->x, dy = r->y - s->y, dz = r->z - s->z;
        use_[i] = s->prev && s->nv == r->c->nV && s->stamp + 1 == g_ob_frame && (dx * dx + dy * dy + dz * dz) < 9.0f;
        ppos_[i][0] = s->x; ppos_[i][1] = s->y; ppos_[i][2] = s->z; ppos_[i][3] = s->f; any_ |= use_[i];
    }
    { static int lg_ = 0; if (lg_ < 8 && n_ > 0) { lg_++; char t_[96]; snprintf(t_, sizeof t_, "object blur: %d characters noted, %d with a last-frame pose", n_, any_ ? 1 : 0); maplog("%s%s", t_, ""); } }
    float W_ = (float)g_r3w, H_ = (float)g_r3h;
    if (any_) {
        Char *sv_ = CUR;
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE);
        glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glDisable(GL_BLEND); glDisable(GL_TEXTURE_2D);
        glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrthof(0, W_, 0, H_, -1, 1);
        glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
        glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        float v[8] = { 0, 0, W_, 0, 0, H_, W_, H_ }, uv[8] = { 0, 0, 1, 0, 0, 1, 1, 1 };
        glVertexPointer(2, GL_FLOAT, 0, v); glTexCoordPointer(2, GL_FLOAT, 0, uv);
        glColor4f(0, 0, 0, 0); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
        glColor4f(1, 1, 1, 1);
        glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE);
        glUseProgram(g_ovs.prog); glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2);
        glUniform1i(g_ovs.tex, 0); glUniform1f(g_ovs.alphaCut, alpha_cut);
        if (g_ovs.snapHalf >= 0) glUniform2f(g_ovs.snapHalf, snap_on ? SNAP_W * 0.5f : 0.0f, snap_on ? SNAP_H * 0.5f : 0.0f);
        for (int i = 0; i < n_; i++) if (use_[i]) {
            ObRec *r = &g_obr[i]; ObSlot *s = ob_slot(r->c); CUR = r->c; g_vel_on = 1; g_vel_prev = s->prev;
            g_vel_pp[0] = ppos_[i][0]; g_vel_pp[1] = ppos_[i][1]; g_vel_pp[2] = ppos_[i][2]; g_vel_pp[3] = ppos_[i][3];
            for (int ps_ = 0; ps_ < 2; ps_++) { glUniform1f(g_ovs_useP, ps_ ? 1.0f : 0.0f); draw_hunter_ps1(&g_ovs, r->pv, r->x, r->y, r->z, r->f); }
            g_vel_on = 0;
        }
        CUR = sv_;
        glDisableVertexAttribArray(0); glDisableVertexAttribArray(1); glDisableVertexAttribArray(2); glUseProgram(0);
        glDepthMask(GL_TRUE); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glEnable(GL_DEPTH_TEST); glEnable(GL_FOG); glEnable(GL_ALPHA_TEST);
    }
    for (int i = 0; i < n_; i++) {      /* what each one looked like this frame is what the next frame compares with */
        ObRec *r = &g_obr[i]; ObSlot *s = ob_slot(r->c); size_t n = (size_t)r->c->nV * 5;
        if (s->nv != r->c->nV || !s->prev) { free(s->prev); s->prev = (float *)malloc(n * sizeof(float)); s->nv = s->prev ? r->c->nV : 0; }
        if (s->prev) memcpy(s->prev, r->c->skinned, n * sizeof(float));
        s->stamp = g_ob_frame; s->x = r->x; s->y = r->y; s->z = r->z; s->f = r->f;
    }
    if (!any_) return;
    if (g_ob_w != g_r3w || g_ob_h != g_r3h) { ob_free(); if (!ob_make()) return; }
    glBindFramebuffer(GL_FRAMEBUFFER, g_ob_fbo); glViewport(0, 0, g_r3w, g_r3h);
    glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glDisable(GL_BLEND);
    glUseProgram(g_obb_prog); glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
    glBindTexture(GL_TEXTURE_2D, g_fbo_tex); glUniform1i(g_obb_tex, 0); static int dbg_ = -1; if (dbg_ < 0) dbg_ = file_exists_("ux0:data/bbpsx/oblur_debug.txt"); glUniform1f(g_obb_str, dbg_ ? -1.0f : OB_STR[g_ob_lvl]); glUniform1f(g_obb_yd, g_fb_flip ? -1.0f : 1.0f);
    static const float qv_[8] = { -1, -1, 1, -1, -1, 1, 1, 1 }, quv_[8] = { 0, 0, 1, 0, 0, 1, 1, 1 };
    glBindBuffer(GL_ARRAY_BUFFER, 0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, qv_); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, quv_);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDisableVertexAttribArray(0); glDisableVertexAttribArray(1); glUseProgram(0);
    glEnable(GL_DEPTH_TEST); glEnable(GL_FOG); glEnable(GL_ALPHA_TEST);
    glBindFramebuffer(GL_FRAMEBUFFER, g_fbo); glViewport(0, 0, g_r3w, g_r3h);
    g_ob_out = g_ob_tex;
}
static int g_mb_lvl = 0, g_mb_bad = 0;      /* motion_blur: 0 off, 1..5 stronger (System menu, mblur.txt) */
static unsigned g_mb_fbo[2], g_mb_tex[2], g_mb_out; static int g_mb_w, g_mb_h, g_mb_cur, g_mb_valid;
static const char *MB_NAMES[6] = { "OFF", "LIGHT", "MEDIUM", "STRONG", "HEAVY", "EXTREME" };
static void mb_free(void) { if (g_mb_w) { glBindFramebuffer(GL_FRAMEBUFFER, 0); glDeleteFramebuffers(2, g_mb_fbo); glDeleteTextures(2, g_mb_tex); } g_mb_w = g_mb_h = 0; g_mb_valid = 0; g_mb_out = 0; }
static int mb_make(void) {      /* motion_blur: two colour-only images the size of the 3D picture; each frame is mixed with the last mixed one */
    glGenTextures(2, g_mb_tex); glGenFramebuffers(2, g_mb_fbo);
    for (int k = 0; k < 2; k++) {
        glBindTexture(GL_TEXTURE_2D, g_mb_tex[k]); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g_r3w, g_r3h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindFramebuffer(GL_FRAMEBUFFER, g_mb_fbo[k]); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_mb_tex[k], 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { g_mb_w = 1; mb_free(); g_mb_bad = 1; maplog("motion blur: framebuffer incomplete, switched off%s%s", "", ""); return 0; }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0); g_mb_w = g_r3w; g_mb_h = g_r3h; g_mb_valid = 0; return 1;
}
static void mb_step(int d) { g_mb_lvl = (g_mb_lvl + d + 6) % 6; FILE *f_ = fopen("ux0:data/bbpsx/mblur.txt", "w"); if (f_) { fprintf(f_, "%d\n", g_mb_lvl); fclose(f_); } }
static void mb_apply(int reset) {      /* motion_blur: called once the 3D scene is drawn, before it goes to the screen. The picture shown is this frame mixed with the previous shown one (weight per level: 30 / 45 / 58 / 70 / 80 percent of the old picture); the HUD is drawn afterwards and stays sharp. A map change, fade or resolution change starts clean. */
    static char lm_[40]; if (strcmp(lm_, cur_map)) { snprintf(lm_, sizeof lm_, "%s", cur_map); g_mb_valid = 0; }
    g_mb_out = 0;
    if (g_mb_lvl <= 0 || !g_lowfb || g_mb_bad) { g_mb_valid = 0; return; }
    if (g_mb_w != g_r3w || g_mb_h != g_r3h) { mb_free(); if (!mb_make()) return; }
    if (reset) g_mb_valid = 0;
    static const float B_[6] = { 0.0f, 0.30f, 0.45f, 0.58f, 0.70f, 0.80f };
    int dst = g_mb_valid ? (g_mb_cur ^ 1) : 0; float W_ = (float)g_r3w, H_ = (float)g_r3h;
    glBindFramebuffer(GL_FRAMEBUFFER, g_mb_fbo[dst]); glViewport(0, 0, g_r3w, g_r3h);
    glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrthof(0, W_, 0, H_, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    float v[8] = { 0, 0, W_, 0, 0, H_, W_, H_ }, uv[8] = { 0, 0, 1, 0, 0, 1, 1, 1 };
    glVertexPointer(2, GL_FLOAT, 0, v); glTexCoordPointer(2, GL_FLOAT, 0, uv);
    glBindTexture(GL_TEXTURE_2D, g_ob_out ? g_ob_out : g_fbo_tex); glColor4f(1, 1, 1, 1); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    if (g_mb_valid) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glBindTexture(GL_TEXTURE_2D, g_mb_tex[g_mb_cur]); glColor4f(1, 1, 1, B_[g_mb_lvl]); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4); glDisable(GL_BLEND); }
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
    glColor4f(1, 1, 1, 1); glEnable(GL_DEPTH_TEST); glEnable(GL_FOG); glEnable(GL_ALPHA_TEST);
    glBindFramebuffer(GL_FRAMEBUFFER, g_fbo); glViewport(0, 0, g_r3w, g_r3h);
    g_mb_cur = dst; g_mb_valid = 1; g_mb_out = g_mb_tex[dst];
}
static void lowres_present(void) {      /* lowres_3d: the off-screen 3D image goes to the real screen, blocky (nearest) and full size, before the HUD is drawn */
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, RES_W, RES_H);
    glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrthof(0, RES_W, RES_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glBindTexture(GL_TEXTURE_2D, g_mb_out ? g_mb_out : (g_ob_out ? g_ob_out : g_fbo_tex)); glColor4f(1, 1, 1, 1);
    float v0 = g_fb_flip ? 0.0f : 1.0f, v1 = 1.0f - v0;
    float v[8] = { 0, 0, (float)RES_W, 0, 0, (float)RES_H, (float)RES_W, (float)RES_H }, uv[8] = { 0, v0, 1, v0, 0, v1, 1, v1 };
    glVertexPointer(2, GL_FLOAT, 0, v); glTexCoordPointer(2, GL_FLOAT, 0, uv); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
    glColor4f(1, 1, 1, 1); glEnable(GL_DEPTH_TEST); glEnable(GL_FOG); glEnable(GL_ALPHA_TEST);
    g_mb_out = 0; g_ob_out = 0;
}

static int g_rst_conf;      // gfx_reset: the Reset row has been pressed once
static void gfx_reset(void) {      // gfx_reset: every graphics setting back to the built-in default, and the saved files for them removed
    static const char *F_[] = { "crt.txt", "light.txt", "light_off.txt", "light_amb.txt", "dark.txt", "fog_k.txt", "res3d.txt", "fps.txt", "volume.txt", "mblur.txt", "oblur.txt", "autores_off.txt", NULL };
    for (int i = 0; F_[i]; i++) { char p_[96]; snprintf(p_, sizeof p_, "ux0:data/bbpsx/%s", F_[i]); remove(p_); }
    { SceUID d_ = sceIoDopen("ux0:data/bbpsx"); if (d_ >= 0) { SceIoDirent e_; memset(&e_, 0, sizeof e_); while (sceIoDread(d_, &e_) > 0) { const char *n_ = e_.d_name; size_t l_ = strlen(n_); if (!strncasecmp(n_, "fog_", 4) && l_ > 8 && !strcasecmp(n_ + l_ - 4, ".txt")) { char p_[160]; snprintf(p_, sizeof p_, "ux0:data/bbpsx/%s", n_); remove(p_); } memset(&e_, 0, sizeof e_); } sceIoDclose(d_); } }      // the per-map fog distances
    g_crt = 3; g_lit_user = 1; g_lit_amb = 0.7f; g_dark = 0.45f; g_fps_cap = 60; g_mb_lvl = 0; g_ob_lvl = 0; g_ares_on = 1; vol_set(0, 30); vol_set(1, 20); vol_set(2, 30); g_fog_k = 1.0f; g_fog_on = 1; g_fog_def = 60.0f; g_fog_user = 60.0f; g_fog_map = 60.0f; g_fog_end = 60.0f; glFogf(GL_FOG_END, FOGV_END);
    if (g_lowfb && g_r3i != 2) { g_r3_auto = 0; lowres_step(2 - g_r3i); remove("ux0:data/bbpsx/res3d.txt"); }
}


