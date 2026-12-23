// world/sky.c: sky, moon, notes, Rom's mist
// sky_export: sky_<map>.bin (every SkyBox of the map, in world space) is drawn first each frame: no fog, no depth, a far projection of its own
typedef struct { GLuint tex, tex2, sil, vbo, ibo; int ni; float cx, cy, cz; } SkyPart;      /* sil: only the black building silhouettes, drawn over the moon; c*: the middle of the sky mesh (the sky is moved to follow the eye, so it never slides) */      // tex2: the Hunter's Dream's brighter daytime sky (shown until the house burns)
static SkyPart g_sky[8]; static int g_sky_n = 0;
/* moon: ux0:data/bbpsx/moon.bin (made by make_moon.sh from Moon.png: w, h as two uint32, then w*h RGBA) is drawn in every sky map at one fixed compass direction, so the moon never moves between maps; moon.txt (optional) = "azimuth elevation size" in degrees. The Hunter's Dream gets it too. */
static int g_moon_aim;      /* blood moon: set when a sky loads; the next frame turns the moon to where the hunter is facing */
static GLuint g_moon_tex_b, g_moon_tex, g_moon_vbo, g_moon_ibo; static int g_moon_state; static float g_moon_az = 215.0f, g_moon_el = 40.0f, g_moon_sz = 5.5f;
static void moon_init(void) {
    g_moon_state = -1; FILE *f = fopen("ux0:data/bbpsx/moon.bin", "rb"); if (!f) return;
    uint32_t wh[2]; if (fread(wh, 4, 2, f) != 2 || wh[0] < 4 || wh[1] < 4 || wh[0] > 512 || wh[1] > 512) { fclose(f); return; }
    size_t n = (size_t)wh[0] * wh[1] * 4; uint8_t *px = (uint8_t *)malloc(n); if (!px || fread(px, 1, n, f) != n) { free(px); fclose(f); return; } fclose(f);
    glGenTextures(1, &g_moon_tex); glBindTexture(GL_TEXTURE_2D, g_moon_tex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (int)wh[0], (int)wh[1], 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    {   /* the blood moon: the same picture recoloured copper-orange (dark maria stay dark red-brown, the bright face glows amber) */
        for (size_t k = 0; k < (size_t)wh[0] * wh[1]; k++) { uint8_t *q_ = px + k * 4; float l_ = (q_[0] + q_[1] + q_[2]) * (1.0f / 765.0f); if (l_ > 1.0f) l_ = 1.0f; l_ = powf(l_, 1.15f);
            float r_ = l_ * 300.0f, g_ = l_ * 165.0f, b_ = l_ * 85.0f;      /* (no floor: the picture's black corners must stay black, the moon is drawn additively) */ q_[0] = r_ > 255.0f ? 255 : (uint8_t)r_; q_[1] = (uint8_t)g_; q_[2] = (uint8_t)b_; }
        glGenTextures(1, &g_moon_tex_b); glBindTexture(GL_TEXTURE_2D, g_moon_tex_b); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (int)wh[0], (int)wh[1], 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); }
    free(px);
    static const uint16_t ix[6] = { 0, 1, 2, 0, 2, 3 }; glGenBuffers(1, &g_moon_vbo); glGenBuffers(1, &g_moon_ibo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_moon_ibo); glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof ix, ix, GL_STATIC_DRAW);
    { FILE *tf = fopen("ux0:data/bbpsx/moon.txt", "r"); if (tf) { float a, b, c; if (fscanf(tf, "%f %f %f", &a, &b, &c) == 3 && c > 0.1f) { g_moon_az = a; g_moon_el = b; g_moon_sz = c; } fclose(tf); } }
    g_moon_state = 1;
}
static GLuint g_mp_tex; static int g_mp_state, g_mp_fw, g_mp_fh, g_mp_cols, g_mp_n; static float g_mp_sc = 1.2f, g_mp_dy = -0.09f, g_mp_fps = 8.9f;      /* moon_pres: the Moon Presence hanging in front of the blood moon: a flip-book of pictures (ux0:data/bbpsx/moonpres.bin, 32 pictures of 224x168 in one 4444 sheet, made from the posed model) so the Vita draws one flat picture and no model; moon_pres.txt = "scale dy fps" */
static int moonpres_ok(void) { return !g_rush && (g_story & 4) && (g_gh_beaten || g_gh_dead) && amg_dead_get(); }      /* shown only in a blood moon cycle where Gehrman has been killed and the Amygdala fight was won */
static void moonpres_draw(float cx, float cy, float cz, float rx, float ry, float rz, float ux, float uy, float uz, float h) {
    { static char lm_[40]; if (strcmp(lm_, cur_map)) { snprintf(lm_, sizeof lm_, "%s", cur_map); char t_[200]; snprintf(t_, sizeof t_, "moon presence gate: boss rush %d, blood moon (Rom dead) %d, Gehrman killed %d, Amygdala dead %d, moonpres.bin on card %d", g_rush != 0, (g_story & 4) != 0, (g_gh_beaten || g_gh_dead) != 0, amg_dead_get() != 0, file_exists_("ux0:data/bbpsx/moonpres.bin") != 0); maplog("%s%s", t_, ""); } }      /* (once per map: which of the conditions is holding him back) */
    if (!moonpres_ok()) return;
    if (!g_mp_state) {
        g_mp_state = -1; FILE *f = fopen("ux0:data/bbpsx/moonpres.bin", "rb"); uint32_t hd[4];
        if (f && fread(hd, 4, 4, f) == 4 && hd[0] >= 8 && hd[0] <= 512 && hd[1] >= 8 && hd[1] <= 512 && hd[2] >= 1 && hd[3] >= 1 && hd[3] <= 64) {
            g_mp_fw = (int)hd[0]; g_mp_fh = (int)hd[1]; g_mp_cols = (int)hd[2]; g_mp_n = (int)hd[3]; int rows = (g_mp_n + g_mp_cols - 1) / g_mp_cols, aw = g_mp_fw * g_mp_cols, ah = g_mp_fh * rows;
            /* the atlas is 2.4 MB: the heap has no room for that in one piece (the world maps run it nearly full), so it is read and uploaded a few rows at a time */
            int rr_ = 16; uint16_t *px = (uint16_t *)malloc((size_t)aw * rr_ * 2); int ok_ = px != NULL;
            if (ok_) {
                glGenTextures(1, &g_mp_tex); glBindTexture(GL_TEXTURE_2D, g_mp_tex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, aw, ah, 0, GL_RGBA, GL_UNSIGNED_SHORT_4_4_4_4, NULL);
                for (int y_ = 0; y_ < ah && ok_; y_ += rr_) { int n_ = ah - y_ < rr_ ? ah - y_ : rr_; if (fread(px, 2, (size_t)aw * n_, f) != (size_t)aw * n_) { ok_ = 0; break; } glTexSubImage2D(GL_TEXTURE_2D, 0, 0, y_, aw, n_, GL_RGBA, GL_UNSIGNED_SHORT_4_4_4_4, px); }
            }
            if (ok_) {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                g_mp_state = 1; { FILE *tf = fopen("ux0:data/bbpsx/moon_pres.txt", "r"); if (tf) { float a, b, c; if (fscanf(tf, "%f %f %f", &a, &b, &c) == 3 && a > 0.1f && c > 0.5f) { g_mp_sc = a; g_mp_dy = b; g_mp_fps = c; } fclose(tf); } }
                maplog("moon presence sky picture loaded%s%s", "", "");
            } else { char t_[120]; snprintf(t_, sizeof t_, "moon presence: could not read the atlas (rows buffer %s, file truncated or unreadable?)", px ? "ok" : "no memory"); maplog("%s%s", t_, ""); }
            free(px);
        }
        if (f) fclose(f); if (g_mp_state < 0) maplog("moon presence sky picture: moonpres.bin missing or bad%s%s", "", "");
    }
    if (g_mp_state < 0) return;
    int fr = ((int)(g_glow_t * g_mp_fps)) % g_mp_n; if (fr < 0) fr = 0; int rows = (g_mp_n + g_mp_cols - 1) / g_mp_cols, col = fr % g_mp_cols, row = fr / g_mp_cols; float aw = (float)(g_mp_fw * g_mp_cols), ah = (float)(g_mp_fh * rows);
    float u0 = (col * g_mp_fw + 0.5f) / aw, u1 = ((col + 1) * g_mp_fw - 0.5f) / aw, v0 = (row * g_mp_fh + 0.5f) / ah, v1 = ((row + 1) * g_mp_fh - 0.5f) / ah;
    float hw = h * g_mp_sc, hh = hw * (float)g_mp_fh / (float)g_mp_fw, oy = h * g_mp_dy, k = 0.999f;
    float qx = cx * 0.0f, v[20];
    float px0 = cx + ux * oy, py0 = cy + uy * oy, pz0 = cz + uz * oy; (void)qx; (void)k;
    v[0] = px0 - rx * hw + ux * hh; v[1] = py0 - ry * hw + uy * hh; v[2] = pz0 - rz * hw + uz * hh; v[3] = u0; v[4] = v0;
    v[5] = px0 + rx * hw + ux * hh; v[6] = py0 + ry * hw + uy * hh; v[7] = pz0 + rz * hw + uz * hh; v[8] = u1; v[9] = v0;
    v[10] = px0 + rx * hw - ux * hh; v[11] = py0 + ry * hw - uy * hh; v[12] = pz0 + rz * hw - uz * hh; v[13] = u1; v[14] = v1;
    v[15] = px0 - rx * hw - ux * hh; v[16] = py0 - ry * hw - uy * hh; v[17] = pz0 - rz * hw - uz * hh; v[18] = u0; v[19] = v1;
    glBindTexture(GL_TEXTURE_2D, g_mp_tex); glBindBuffer(GL_ARRAY_BUFFER, g_moon_vbo); glBufferData(GL_ARRAY_BUFFER, sizeof v, v, GL_STATIC_DRAW); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_moon_ibo);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
    /* the shader writes alpha 1, so the see-through part of the picture would be a black square: cut those pixels out instead */
    GLint pr_ = 0, cl_ = -1; glGetIntegerv(GL_CURRENT_PROGRAM, &pr_); if (pr_) cl_ = glGetUniformLocation((GLuint)pr_, "alphaCut"); if (cl_ >= 0) glUniform1f(cl_, 0.45f);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, 0);
    if (cl_ >= 0) glUniform1f(cl_, -1.0f);
}
static void moon_draw(float ex, float ey, float ez, int blend_after) {
    if (!g_moon_state) moon_init(); if (g_moon_state < 0) return;      /* drawn in the Hunter's Dream too now (its own sky no longer shows one) */
    const float DEG = 0.01745329f, D = 30000.0f; float az = g_moon_az * DEG, el = g_moon_el * DEG, dx = cosf(el) * cosf(az), dy = cosf(el) * sinf(az), dz = sinf(el);
    float rl = sqrtf(dx * dx + dy * dy); if (rl < 1e-4f) return; float rx = dy / rl, ry = -dx / rl, rz = 0.0f, ux = ry * dz - rz * dy, uy = rz * dx - rx * dz, uz = rx * dy - ry * dx, h = D * tanf(g_moon_sz * 1.0f * DEG);
    float cx = ex + dx * D, cy = ey + dy * D, cz = ez + dz * D, v[20] = {
        cx - rx * h + ux * h, cy - ry * h + uy * h, cz - rz * h + uz * h, 0.0f, 0.0f,
        cx + rx * h + ux * h, cy + ry * h + uy * h, cz + rz * h + uz * h, 1.0f, 0.0f,
        cx + rx * h - ux * h, cy + ry * h - uy * h, cz + rz * h - uz * h, 1.0f, 1.0f,
        cx - rx * h - ux * h, cy - ry * h - uy * h, cz - rz * h - uz * h, 0.0f, 1.0f };
    glBindTexture(GL_TEXTURE_2D, ((g_story & 4) && g_moon_tex_b) ? g_moon_tex_b : g_moon_tex); glBindBuffer(GL_ARRAY_BUFFER, g_moon_vbo); glBufferData(GL_ARRAY_BUFFER, sizeof v, v, GL_STATIC_DRAW); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_moon_ibo);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE); glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, 0);      /* additive: any black or dark box around the picture adds nothing */
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); moonpres_draw(cx, cy, cz, rx, ry, rz, ux, uy, uz, h); if (!blend_after) glDisable(GL_BLEND);
}
static void txt_sub(char *t, size_t cap, const char *from, const char *to) {      // note_stick: replace every `from` (any letter case) in t, if it fits in cap
    size_t lf = strlen(from), lt = strlen(to); char *p = t;
    for (;;) {
        while (*p && strncasecmp(p, from, lf)) p++;
        if (!*p) break;
        size_t tl = strlen(t); if (tl - lf + lt + 1 > cap) break;
        memmove(p + lt, p + lf, strlen(p + lf) + 1); memcpy(p, to, lt); p += lt;
    }
}
static void notes_load(const char *name) {
    g_notes_n = 0; char p1[160], p2[160]; snprintf(p1, sizeof p1, "ux0:data/bbpsx/notes_%s.txt", name); snprintf(p2, sizeof p2, "app0:notes_%s.txt", name);
    FILE *f = fopen(p1, "r"); if (!f) f = fopen(p2, "r"); if (!f) return;
    char ln[320];
    while (g_notes_n < 32 && fgets(ln, sizeof ln, f)) {
        char *bar = strchr(ln, '|'); if (!bar) continue; *bar = 0; size_t L = strlen(bar + 1); while (L && (bar[L] == '\n' || bar[L] == '\r')) bar[L--] = 0;
        MsgNote *N = &g_notes[g_notes_n]; if (sscanf(ln, "%f %f", &N->x, &N->y) != 2) continue; snprintf(N->t, sizeof N->t, "%s", bar + 1); { int wk_ = 0, pd_ = 0; for (const char *w_ = N->t; *w_; w_++) { if (!strncasecmp(w_, "Walk", 4)) wk_ = 1; if (!strncasecmp(w_, "PAD", 3)) pd_ = 1; } if (wk_ && pd_) snprintf(N->t, sizeof N->t, "Move Left Thumbstick slightly to walk"); }      /* note_walk */ txt_sub(N->t, sizeof N->t, "{D-PAD}+", "Left Stick+"); txt_sub(N->t, sizeof N->t, "D-PAD +", "Left Stick+"); txt_sub(N->t, sizeof N->t, "D-PAD+", "Left Stick+"); txt_sub(N->t, sizeof N->t, "DPAD+", "Left Stick+"); { int nv_ = 0; for (const char *w3_ = N->t; *w3_; w3_++) if (!strncasecmp(w3_, "Navigate", 8)) nv_ = 1; if (nv_) { txt_sub(N->t, sizeof N->t, "{D-PAD}", "Left Stick"); txt_sub(N->t, sizeof N->t, "D-PAD", "Left Stick"); txt_sub(N->t, sizeof N->t, "DPAD", "Left Stick"); } }      /* note_navigate: the spawn messenger names the left stick */ txt_sub(N->t, sizeof N->t, "Run Left", "Run, Left"); { int lo_ = 0, rl_ = 0; for (const char *w2_ = N->t; *w2_; w2_++) { if (!strncasecmp(w2_, "Lock-on", 7)) lo_ = 1; if (!strncasecmp(w2_, "Release", 7)) rl_ = 1; } if (lo_ && rl_) snprintf(N->t, sizeof N->t, "{D-PAD DOWN}: Lock-on/Release target"); }      /* note_lockon: lock-on is on D-pad down here */ { for (const char *w3_ = N->t; *w3_; w3_++) if (!strncasecmp(w3_, "Rotate camera", 13)) { snprintf(N->t, sizeof N->t, "Right Stick: Adjust camera"); break; } }      /* note_camera: the right stick turns the camera */ g_notes_n++;      // note_stick
    }
    fclose(f);
}
static void sky_free(void) { for (int i = 0; i < g_sky_n; i++) { glDeleteTextures(1, &g_sky[i].tex); if (g_sky[i].tex2) glDeleteTextures(1, &g_sky[i].tex2); if (g_sky[i].sil) glDeleteTextures(1, &g_sky[i].sil); glDeleteBuffers(1, &g_sky[i].vbo); glDeleteBuffers(1, &g_sky[i].ibo); } g_sky_n = 0; }
static int map_interior(const char *name) {      /* (ge_partb is outdoors: it gets the sky) */      // black_sky: maps that are indoors have no sky (and a pure black background); ux0:data/bbpsx/interior.txt adds more map names, one per line
    static const char *IN[] = { "ic_firstfloorsickroom", "ic_sickroom2", "firstfloorsickroom", "ge_parta", "ge_bossarena", "de_basement", "de_operatingroom", "huntersworkshop", NULL };
    for (int i = 0; IN[i]; i++) if (!strcasecmp(name, IN[i])) return 1;
    FILE *f = fopen("ux0:data/bbpsx/interior.txt", "r"); if (f) { char ln[80]; while (fgets(ln, sizeof ln, f)) { size_t l = strlen(ln); while (l && (ln[l - 1] == '\n' || ln[l - 1] == '\r' || ln[l - 1] == ' ')) ln[--l] = 0; if (l && !strcasecmp(ln, name)) { fclose(f); return 1; } } fclose(f); }
    return 0;
}
static float fog_c(int k) { if (rl_map()) { static const float W_[3] = { 0.66f, 0.70f, 0.76f }; return W_[k]; } if (moon_map()) { static const float Q_[3] = { 0.20f, 0.15f, 0.29f }; return Q_[k]; } if (rom_map()) { static const float M_[3] = { 0.17f, 0.21f, 0.27f }; return M_[k]; } static const float A_[3] = { 0.07f, 0.06f, 0.09f }, B_[3] = { 0.15f, 0.19f, 0.30f }; return A_[k] + B_[k] * g_dream_day; }      // rom_arena: a cold grey-blue mist
#define FOGC(k) fog_c(k)
static GLuint g_romfog_tex[3]; static float g_romfog_h = -1.0f; static int g_romfog_n = 3;
static void romfog_draw(const PS1Shader *sh, const float *pv, float tsec, float ex, float ey, float fogA) {      // rom_fog: pale mist lying in the Rom arena's basin: a few layers of cut-out cloud patches (like the game's fog gates) that really hide what is behind them, faded into the fog colour by distance
    if (!rom_map() || moon_map()) return;      /* the Amygdala's basin and Rom's lake (the Moon Presence's water stays clear) */
    if (g_romfog_h < 0.0f) { g_romfog_h = 0.9f; FILE *f = fopen("ux0:data/bbpsx/romfog.txt", "r"); if (f) { float v = 0.0f; int n = 3; int r = fscanf(f, "%f %d", &v, &n); if (r >= 1 && v >= 0.0f && v <= 4.0f) g_romfog_h = v; if (r >= 2 && n >= 1 && n <= 4) g_romfog_n = n; fclose(f); } }      // romfog.txt: "height layers" (default 0.9 3); height 0 = no mist at all (if the frame rate suffers, try "0.9 2")
    if (g_romfog_h <= 0.0f) return;
    if (!lampVbo) lamp_init();
    if (!g_romfog_tex[0]) {
        static uint8_t px[64 * 64 * 4]; float lat[2][1024]; uint32_t sd = 0x9e3779b9u;
        for (int t = 0; t < 3; t++) {      // 0 and 1: the dense layers, 2: the top layer, thinner so you can see a little through it
            for (int o = 0; o < 2; o++) for (int i = 0; i < 1024; i++) { sd = sd * 1664525u + 1013904223u; lat[o][i] = (float)(sd >> 8) / 16777216.0f; }
            for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
                float v = 0.0f;
                for (int o = 0; o < 2; o++) {
                    int n = o ? 32 : 16; float fx = (float)x * n / 64.0f, fy = (float)y * n / 64.0f; int x0 = (int)fx, y0 = (int)fy; float tx = fx - x0, ty = fy - y0; tx = tx * tx * (3.0f - 2.0f * tx); ty = ty * ty * (3.0f - 2.0f * ty);
                    int x1 = (x0 + 1) % n, y1 = (y0 + 1) % n; x0 %= n; y0 %= n;
                    float a = lat[o][y0 * 32 + x0], b = lat[o][y0 * 32 + x1], c = lat[o][y1 * 32 + x0], d = lat[o][y1 * 32 + x1];
                    v += (o ? 0.4f : 0.6f) * ((a * (1 - tx) + b * tx) * (1 - ty) + (c * (1 - tx) + d * tx) * ty);
                }
                int i = (y * 64 + x) * 4; float k = t == 2 ? 0.93f + 0.07f * v : 0.78f + 0.22f * v;      // the top layer is blended with its own brightness as opacity (the shader writes alpha 1), so it is bright: about 95 % opaque
                px[i] = (uint8_t)(k * 205.0f); px[i + 1] = (uint8_t)(k * 218.0f); px[i + 2] = (uint8_t)(k * 228.0f); px[i + 3] = v > (t == 2 ? 0.52f : 0.44f) ? 255 : 0;      // dense layers about 6 pixels in 10 mist, the top layer about 4 in 10; small clouds (about a metre across), many of them
            }
            glGenTextures(1, &g_romfog_tex[t]); tex_upload(g_romfog_tex[t], 64, 64, px);
        }
    }
    glBindBuffer(GL_ARRAY_BUFFER, lampVbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
    glUniform1f(sh->affineAmt, 0.0f); glUniform1f(sh->alphaCut, 0.33f);
    const float T = 20.0f; int cx = (int)floorf(ex / T), cy = (int)floorf(ey / T);
    for (int L = 0; L < g_romfog_n; L++) {
        float fz = g_romfog_h * (g_romfog_n == 1 ? 1.0f : (0.12f + 0.88f * (float)L / (float)(g_romfog_n - 1)));
        glBindTexture(GL_TEXTURE_2D, g_romfog_tex[(L == g_romfog_n - 1 && g_romfog_n > 1) ? 2 : (L & 1)]);
        glUniform2f(sh->uvOffset, tsec * ((L & 1) ? -0.011f : 0.015f) + L * 0.31f, tsec * ((L & 1) ? 0.008f : -0.006f) + L * 0.17f);
        int top_ = (L == g_romfog_n - 1 && g_romfog_n > 1); GLboolean bl_ = glIsEnabled(GL_BLEND);
        if (top_) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR); glDepthMask(GL_FALSE); }      // the top layer is faintly see-through: dst * (1 - mist) + mist * mist, no depth write so the patches never sort against each other
        for (int iy = -1; iy <= 1; iy++) for (int ix = -1; ix <= 1; ix++) {
            float m[16], wvp[16]; memset(m, 0, sizeof m);
            m[0] = T; m[9] = T; m[6] = 1.0f; m[12] = ((float)(cx + ix) + 0.5f) * T; m[13] = ((float)(cy + iy) + 0.5f) * T; m[14] = fz; m[15] = 1.0f;      // the unit quad stands in x/z: laid flat, its local z runs along world y
            mat_mul(wvp, pv, m); glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6);
        }
        if (top_) { glDepthMask(GL_TRUE); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); if (!bl_) glDisable(GL_BLEND); }
    }
    glUniform2f(sh->uvOffset, 0.0f, 0.0f); (void)fogA;
}
/* sky_sil: the black building shapes along the bottom (or top) edge of the sky picture: near-black pixels joined to that edge. Out: a black picture that is opaque only on them (drawn after the moon, so the moon sits behind the buildings). In the Hunter's Dream they are painted over with the sky colour above them instead and no picture is made. sky_sil.txt = brightness limit (0-255, default 14). */
static void sky_silhouette(uint8_t *px, int w, int h, GLuint *out, int fill) {
    *out = 0; if (w < 8 || h < 8) return; int thr = 14; { FILE *tf = fopen("ux0:data/bbpsx/sky_sil.txt", "r"); if (tf) { int v; if (fscanf(tf, "%d", &v) == 1 && v > 0 && v < 120) thr = v; fclose(tf); } if (fill) thr = thr * 2;      /* the Dream paints over more (dark blue edges too), so no building shape stays */ }
    uint8_t *m = (uint8_t *)calloc((size_t)w * h, 1); int *st = (int *)malloc(sizeof(int) * (size_t)w * h); if (!m || !st) { free(m); free(st); return; }
    for (int edge = 0; edge < 2; edge++) {
        int y0 = edge ? 0 : h - 1, n = 0, cnt = 0; for (int x = 0; x < w; x++) { uint8_t *q = px + ((size_t)y0 * w + x) * 4; if (q[0] * 3 + q[1] * 6 + q[2] < thr * 10) cnt++; }
        if (cnt < w / 50) continue;
        memset(m, 0, (size_t)w * h);
        for (int x = 0; x < w; x++) { uint8_t *q = px + ((size_t)y0 * w + x) * 4; if (q[0] * 3 + q[1] * 6 + q[2] < thr * 10) { m[(size_t)y0 * w + x] = 1; st[n++] = y0 * w + x; } }
        while (n > 0) { int i = st[--n], x = i % w, y = i / w; const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
            for (int d = 0; d < 4; d++) { int nx = x + dx[d], ny = y + dy[d]; if (nx < 0) nx = w - 1; if (nx >= w) nx = 0; if (ny < 0 || ny >= h) continue; size_t j = (size_t)ny * w + nx; if (m[j]) continue; uint8_t *q = px + j * 4; if (q[0] * 3 + q[1] * 6 + q[2] < thr * 10) { m[j] = 1; st[n++] = (int)j; } } }
        long tot = 0; for (size_t k = 0; k < (size_t)w * h; k++) tot += m[k]; if (tot < (long)w * h / 400 || tot > (long)w * h * 6 / 10) { memset(m, 0, (size_t)w * h); continue; }
        if (fill) {      /* paint each column's black part with the nearest sky colour on the far side of it */
            for (int x = 0; x < w; x++) { int ref = -1; int dirn = edge ? 1 : -1; int y = edge ? 0 : h - 1; for (; y >= 0 && y < h; y += dirn) if (!m[(size_t)y * w + x]) { ref = y; break; } if (ref < 0) continue;
                for (y = edge ? 0 : h - 1; y >= 0 && y < h; y += dirn) if (m[(size_t)y * w + x]) memcpy(px + ((size_t)y * w + x) * 4, px + ((size_t)ref * w + x) * 4, 4); }
            break;
        }
        int sw = w / 2, sh = h / 2; uint8_t *sp = (uint8_t *)calloc((size_t)sw * sh, 4);
        if (sp) { for (int y = 0; y < sh; y++) for (int x = 0; x < sw; x++) { size_t k = (size_t)y * 2 * w + x * 2; sp[((size_t)y * sw + x) * 4 + 3] = (m[k] || m[k + 1] || m[k + w] || m[k + w + 1]) ? 255 : 0; }
            glGenTextures(1, out); glBindTexture(GL_TEXTURE_2D, *out); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, sw, sh, 0, GL_RGBA, GL_UNSIGNED_BYTE, sp);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT); free(sp); }
        break;
    }
    free(m); free(st);
}
/* sky_dream_fill: the Hunter's Dream has no building shapes at all. For each column of the sky picture, look in the foot of the picture (the half next to the edge the shapes are attached to) for the sharpest dark step: a much darker run below a lighter one is the top edge of a rooftop. Everything beneath it is painted with the sky colour just above, so only sky remains. The picture needs no pure black for this (the first version only found shapes that were near-black and joined to the edge). */
static void sky_dream_clean(uint8_t *px, int w, int h) {      /* the Dream's sky (256x128): the tower tops and the post in the clouds are patched with cloud from elsewhere in the picture, and everything below the horizon is a smooth haze continuing the last clean row, so nothing of the edit shows */
    if (w < 32 || h < 32) return; size_t n = (size_t)w * h * 4; uint8_t *src = (uint8_t *)malloc(n); if (!src) return; memcpy(src, px, n);
    const struct { float x0, x1, off, y0, y1; } P[2] = { { 0.46f, 0.66f, -0.30f, 0.14f, 0.53f }, { 0.79f, 0.86f, -0.50f, 0.30f, 0.53f } };
    int fx = w / 8, fy = h / 7; if (fx < 2) fx = 2; if (fy < 2) fy = 2;
    for (int p = 0; p < 2; p++) {
        int X0 = (int)(P[p].x0 * w), X1 = (int)(P[p].x1 * w), Y0 = (int)(P[p].y0 * h), Y1 = (int)(P[p].y1 * h), of = (int)(P[p].off * w);
        for (int x = X0 - fx; x < X1 + fx; x++) {
            float ax = fminf(1.0f, fminf((float)(x - (X0 - fx)) / fx, (float)((X1 + fx) - x) / fx)); if (ax <= 0.0f) continue;
            int xx = ((x % w) + w) % w, sx = (((x + of) % w) + w) % w;
            for (int y = Y0 - fy; y < Y1 + fy; y++) {
                if (y < 0 || y >= h) continue;
                float ay = fminf(1.0f, fminf((float)(y - (Y0 - fy)) / fy, (float)((Y1 + fy) - y) / fy)); float a = ax * (ay > 0.0f ? ay : 0.0f);
                uint8_t *d = px + ((size_t)y * w + xx) * 4; const uint8_t *q = src + ((size_t)y * w + sx) * 4;
                for (int c = 0; c < 3; c++) d[c] = (uint8_t)(d[c] * (1.0f - a) + q[c] * a + 0.5f);
            }
        }
    }
    for (int y = 0; y < h; y++) for (int x = 0; x < 2; x++) { uint8_t *d = px + ((size_t)y * w + x) * 4; const uint8_t *q = px + ((size_t)y * w + 2) * 4; d[0] = q[0]; d[1] = q[1]; d[2] = q[2]; }      /* (a stray dark mark on the picture's left edge) */
    {   /* below the horizon: the top of the picture turned upside down, so the bottom matches the top (the join is the unshifted mirror; further down the copy slides half a picture sideways so it does not read as a reflection) */
        int R = h / 2; uint8_t *c0 = (uint8_t *)malloc((size_t)R * w * 4); if (c0) { memcpy(c0, px, (size_t)R * w * 4);
            for (int y = R; y < h; y++) { int sr = h - 1 - y; if (sr < 0) sr = 0; if (sr >= R) sr = R - 1; float t = (float)(y - R - 6) / 18.0f; if (t < 0.0f) t = 0.0f; if (t > 1.0f) t = 1.0f;
                for (int x = 0; x < w; x++) for (int c = 0; c < 3; c++) { float a = c0[((size_t)sr * w + x) * 4 + c], b = c0[((size_t)sr * w + (x + w / 2) % w) * 4 + c]; px[((size_t)y * w + x) * 4 + c] = (uint8_t)(a * (1.0f - t) + b * t + 0.5f); } }
            free(c0); }
    }
    float *row = NULL, *ext = NULL;
    free(row); free(ext); free(src);
}
static int sky_dream_fill(uint8_t *px, int w, int h) {
    if (w < 16 || h < 16) return 0;
    int *edge = (int *)malloc(sizeof(int) * (size_t)w); if (!edge) return 0; int best_hits = 0, best_dir = 0;
    for (int dir = 0; dir < 2; dir++) {      /* 0: shapes at the bottom of the picture, 1: at the top */
        int hits = 0;
        for (int x = 0; x < w; x++) {
            edge[x] = -1; float bestd = 0.0f; int by = -1;
            int ya = dir ? 4 : h / 2, yb = dir ? h / 2 : h - 5;
            for (int y = ya; y <= yb; y++) {
                float up = 0, dn = 0;      /* luma 4 rows beyond the step on the sky side, and 4 on the shape side */
                for (int k = 1; k <= 4; k++) { const uint8_t *qa = px + ((size_t)(dir ? y + k : y - k) * w + x) * 4, *qb = px + ((size_t)(dir ? y - k : y + k) * w + x) * 4; up += (qa[0] * 3 + qa[1] * 6 + qa[2]) * 0.1f; dn += (qb[0] * 3 + qb[1] * 6 + qb[2]) * 0.1f; }
                up *= 0.25f; dn *= 0.25f; float d = up - dn;
                if (d > bestd && dn < up * 0.62f) { bestd = d; by = y; }
            }
            if (by >= 0 && bestd > 5.0f) { edge[x] = by; hits++; }
        }
        if (hits > best_hits) { best_hits = hits; best_dir = dir; }
        if (dir == 0 && hits > w / 4) break;      /* clearly the bottom */
        if (dir == 0) { /* look at the top as well before deciding */ }
    }
    if (best_hits < w / 20) { free(edge); return 0; }
    int dir = best_dir;
    if (dir != 0 || best_hits <= w / 4) {      /* (recompute the edges for the chosen side: the loop may have left the other side's) */
        for (int x = 0; x < w; x++) {
            edge[x] = -1; float bestd = 0.0f; int by = -1; int ya = dir ? 4 : h / 2, yb = dir ? h / 2 : h - 5;
            for (int y = ya; y <= yb; y++) { float up = 0, dn = 0; for (int k = 1; k <= 4; k++) { const uint8_t *qa = px + ((size_t)(dir ? y + k : y - k) * w + x) * 4, *qb = px + ((size_t)(dir ? y - k : y + k) * w + x) * 4; up += (qa[0] * 3 + qa[1] * 6 + qa[2]) * 0.1f; dn += (qb[0] * 3 + qb[1] * 6 + qb[2]) * 0.1f; } up *= 0.25f; dn *= 0.25f; if (up - dn > bestd && dn < up * 0.62f) { bestd = up - dn; by = y; } }
            if (by >= 0 && bestd > 5.0f) edge[x] = by;
        }
    }
    /* a column with no step of its own takes the nearest columns' step (a rooftop is wider than one column); a column with a star-sized glitch is smoothed by the median of its neighbours */
    int *e2 = (int *)malloc(sizeof(int) * (size_t)w); if (!e2) { free(edge); return 0; }
    for (int x = 0; x < w; x++) { int v[17], n = 0; for (int k = -8; k <= 8; k++) { int e = edge[(x + k + w) % w]; if (e >= 0) v[n++] = e; }
        if (n < 3) { e2[x] = -1; continue; }
        for (int i = 1; i < n; i++) { int t = v[i], j = i - 1; while (j >= 0 && v[j] > t) { v[j + 1] = v[j]; j--; } v[j + 1] = t; }
        e2[x] = v[n / 2]; }
    { int *e3 = (int *)malloc(sizeof(int) * (size_t)w); if (e3) { for (int x = 0; x < w; x++) { int m = e2[x]; for (int k = -4; k <= 4; k++) { int e = e2[(x + k + w) % w]; if (e < 0) continue; if (m < 0 || (dir ? e > m : e < m)) m = e; } e3[x] = m; } memcpy(e2, e3, sizeof(int) * (size_t)w); free(e3); } }      /* (and the highest step within 4 columns, so a rooftop's sides are covered too) */
    int painted = 0;
    for (int x = 0; x < w; x++) { int e = e2[x]; if (e < 0) continue;
        int ref = dir ? e + 6 : e - 6; if (ref < 0) ref = 0; if (ref >= h) ref = h - 1; const uint8_t *rq = px + ((size_t)ref * w + x) * 4;
        int y0 = dir ? 0 : e - 3, y1 = dir ? e + 3 : h - 1; if (y0 < 0) y0 = 0; if (y1 >= h) y1 = h - 1;
        for (int y = y0; y <= y1; y++) memcpy(px + ((size_t)y * w + x) * 4, rq, 4); painted++; }
    free(edge); free(e2); return painted;
}
static void sky_load(const char *name) {
    sky_free(); g_moon_aim = 1;
    { int in_ = map_interior(name); if (!g_crackdbg) { if (in_) { float bg_[3] = { 0.0f, 0.0f, 0.0f }; FILE *bf_ = fopen("ux0:data/bbpsx/interior_bg.txt", "r"); if (bf_) { float a_, b_, c_; if (fscanf(bf_, "%f %f %f", &a_, &b_, &c_) == 3) { bg_[0] = a_; bg_[1] = b_; bg_[2] = c_; } fclose(bf_); } glClearColor(bg_[0], bg_[1], bg_[2], 1.0f); } else if (!strcasecmp(name, "romarena")) glClearColor(0.17f, 0.21f, 0.27f, 1.0f); else glClearColor(0.07f, 0.06f, 0.09f, 1.0f); } if (in_) return; }      // black_sky: no sky indoors, a black background
    story_load(); if (!g_ng && (g_gh_beaten || g_gh_dead) && !(g_story & 4)) { g_story |= 4 | 2 | 32; story_save(); maplog("story: Gehrman was beaten but the story file lost Rom - blood moon restored%s%s", "", ""); }      /* story_repair: a save where Gehrman has fallen in the first cycle must have had Rom die first (the story file can go missing, which put the sky back to the evening) */
    if (!strcasecmp(name, "oedonchapel") && !(g_story & 8)) { g_story |= 8; story_save(); }
    char nm_[64]; snprintf(nm_, sizeof nm_, "%s", name); int glob_ = 0;      /* sky_all: one sky for every outdoor map (sky_all.txt = the map whose sky it is, default greatbridgeexterior; "off" = every map keeps its own) */
    if (!g_crackdbg) {      /* (the boss arenas get the shared sky too) */
        char an_[48] = "greatbridgeexterior"; FILE *af_ = fopen("ux0:data/bbpsx/sky_all.txt", "r"); if (af_) { char t_[48]; if (fscanf(af_, "%47s", t_) == 1) snprintf(an_, sizeof an_, "%s", t_); fclose(af_); }
        if (strcasecmp(an_, "off")) { char q1_[160], q2_[160]; snprintf(q1_, sizeof q1_, "ux0:data/bbpsx/sky_%s.bin", an_); snprintf(q2_, sizeof q2_, "app0:sky_%s.bin", an_); FILE *tf_ = fopen(q1_, "rb"); if (!tf_) tf_ = fopen(q2_, "rb"); if (tf_) { fclose(tf_); snprintf(nm_, sizeof nm_, "%s", an_); glob_ = 1; } }
    }
    int nob_ = !strcasecmp(name, "huntersdream") || !strcasecmp(name, "romarena") || !strcasecmp(name, "moonarena") || !strcasecmp(name, "romlake");      /* the Dream and the boss arenas: no buildings in the sky (lowered, and any shapes painted over) */
    char p1[160], p2[160]; snprintf(p1, sizeof p1, "ux0:data/bbpsx/sky_%s.bin", nm_); snprintf(p2, sizeof p2, "app0:sky_%s.bin", nm_);
    FILE *f = fopen(p1, "rb"); if (!f) f = fopen(p2, "rb"); if (!f) return;
    char mg[4]; uint32_t np = 0;
    if (fread(mg, 1, 4, f) != 4 || memcmp(mg, "SKY1", 4) || fread(&np, 4, 1, f) != 1) { fclose(f); return; }
    for (uint32_t i = 0; i < np; i++) {
        uint16_t wh[2]; uint32_t nv, ni;
        if (fread(wh, 2, 2, f) != 2) break;
        uint8_t *px = malloc((size_t)wh[0] * wh[1] * 4); if (!px) break;
        if (fread(px, 1, (size_t)wh[0] * wh[1] * 4, f) != (size_t)wh[0] * wh[1] * 4 || fread(&nv, 4, 1, f) != 1 || fread(&ni, 4, 1, f) != 1) { free(px); break; }
        float *vt = malloc((size_t)nv * 20); uint32_t *ix = malloc((size_t)ni * 4); uint16_t *ix16 = malloc((size_t)ni * 2);
        int ok = vt && ix && ix16 && fread(vt, 20, nv, f) == nv && fread(ix, 4, ni, f) == ni && nv < 65536 && g_sky_n < 8;
        if (ok) {
            { float fr_ = (glob_ || !strcasecmp(name, "greatbridgeexterior")) ? 0.15f : 0.0f; { FILE *ag_ = fopen("ux0:data/bbpsx/sky_drop_all.txt", "r"); if (ag_) { float v_; if (glob_ && fscanf(ag_, "%f", &v_) == 1) fr_ = v_; fclose(ag_); } } if (nob_) fr_ = 0.5f;      /* the Dream: the sky sits lower still, so only clean cloud shows above the horizon (sky_drop_huntersdream.txt overrides) */ char sp_[120]; snprintf(sp_, sizeof sp_, "ux0:data/bbpsx/sky_drop_%s.txt", name); FILE *sf_ = fopen(sp_, "r"); if (sf_) { float v_; if (fscanf(sf_, "%f", &v_) == 1) fr_ = v_; fclose(sf_); }
              if (fr_ != 0.0f && nv > 0) { float zl_ = 1e30f, zh_ = -1e30f; for (uint32_t k = 0; k < nv; k++) { float z_ = vt[k * 5 + 2]; if (z_ < zl_) zl_ = z_; if (z_ > zh_) zh_ = z_; } float dz_ = fr_ * (zh_ - zl_); for (uint32_t k = 0; k < nv; k++) vt[k * 5 + 2] -= dz_; if (nob_) { char t_[140]; snprintf(t_, sizeof t_, "sky drop: %s part %u drop %.2f z %.2f..%.2f lowered by %.2f, %u verts", name, (unsigned)i, fr_, zl_, zh_, dz_, (unsigned)nv); maplog("%s%s", t_, ""); } } }      // sky_drop: the whole sky sits lower by this fraction of its own height, so the black band at its foot drops below the horizon (greatbridgeexterior: 0.15; sky_drop_<map>.txt overrides, 0 = off)
            SkyPart *S = &g_sky[g_sky_n++]; for (uint32_t k = 0; k < ni; k++) ix16[k] = (uint16_t)ix[k]; S->ni = (int)ni; S->sil = 0;
            { float x0_ = 1e30f, x1_ = -1e30f, y0_ = 1e30f, y1_ = -1e30f, z0_ = 1e30f, z1_ = -1e30f; for (uint32_t k = 0; k < nv; k++) { float *v_ = vt + k * 5; if (v_[0] < x0_) x0_ = v_[0]; if (v_[0] > x1_) x1_ = v_[0]; if (v_[1] < y0_) y0_ = v_[1]; if (v_[1] > y1_) y1_ = v_[1]; if (v_[2] < z0_) z0_ = v_[2]; if (v_[2] > z1_) z1_ = v_[2]; }
              S->cx = 0.5f * (x0_ + x1_); S->cy = 0.5f * (y0_ + y1_); S->cz = ((z1_ - z0_) < 0.6f * 0.5f * ((x1_ - x0_) + (y1_ - y0_))) ? z0_ : 0.5f * (z0_ + z1_); }      /* a flat dome: its rim is the horizon, so that stands at eye height; a box or sphere is centred */
            if (nob_ || file_exists_("ux0:data/bbpsx/sky_sil_on.txt")) sky_silhouette(px, wh[0], wh[1], &S->sil, nob_);      /* the buildings are part of the sky picture; the moon is placed above them, so no second black layer is drawn (sky_sil_on.txt on the card brings the old layer back) */
            if (nob_ && wh[0] == 256 && wh[1] == 128) { sky_dream_clean(px, wh[0], wh[1]);      /* dream_sky_arenas: the boss arenas we built (Byrgenwerth, the lake, the Moon Presence arena) get exactly the Dream's sky: the same clean picture, the same night and blood-moon stages */  maplog("dream sky: rebuilt clean%s%s", "", ""); }
            else if (nob_) { int pc_ = sky_dream_fill(px, wh[0], wh[1]);
            if (nob_ && file_exists_("ux0:data/bbpsx/sky_dump.txt")) { char dp_[160]; snprintf(dp_, sizeof dp_, "ux0:data/bbpsx/skydump_%s_%u.ppm", name, (unsigned)i); FILE *df_ = fopen(dp_, "wb"); if (df_) { fprintf(df_, "P6\n%d %d\n255\n", (int)wh[0], (int)wh[1]); for (size_t k_ = 0; k_ < (size_t)wh[0] * wh[1]; k_++) fwrite(px + k_ * 4, 1, 3, df_); fclose(df_); } }      /* sky_dump.txt on the card: save the sky picture as it is after the fill, so it can be looked at */
 char t_[80]; snprintf(t_, sizeof t_, "dream sky: %d of %d columns painted over", pc_, (int)wh[0]); maplog("%s%s", t_, ""); }
            {   /* sky_story: 0 = evening (dim orange) from the start until Gascoigne dies, 1 = night (the picture as it is) after him, 2 = the blood moon after Rom (deep purple and red) */
                int stg_ = (g_story & 4) ? 2 : (gas_night() ? 1 : 0); if (nob_) stg_ = (g_story & 4) ? 2 : 1;
                { static float dk_ = -1.0f; if (dk_ < 0.0f) { dk_ = 0.62f; FILE *df_ = fopen("ux0:data/bbpsx/sky_dark.txt", "r"); if (df_) { float t_; if (fscanf(df_, "%f", &t_) == 1 && t_ > 0.05f && t_ <= 1.5f) dk_ = t_; fclose(df_); } }      /* sky_dark: the evening sky (before Gascoigne dies) is darker; sky_dark.txt on the card = its brightness, 1 = as before */
                if (stg_ != 1) { float sk_ = stg_ ? 1.0f : dk_, mr_ = (stg_ ? 0.78f : 1.45f) * sk_, mg_ = (stg_ ? 0.52f : 0.95f) * sk_, mb_ = (stg_ ? 1.25f : 0.62f) * sk_, ar_ = (stg_ ? 20.0f : 52.0f) * sk_, ag_ = (stg_ ? 6.0f : 22.0f) * sk_, ab_ = (stg_ ? 50.0f : 4.0f) * sk_;      /* blood moon stage: deep indigo and violet clouds (the moon itself is recoloured copper) */
                    if (stg_ == 2) {      /* sky_blood2: the blood moon sky as the game shows it: deep indigo clouds with blue-lavender light on their edges, turning to magenta and purple low down. The picture's brightness (stretched between its darkest and brightest few percent) picks the colour along those gradients, so the clouds keep their shape; already coloured pixels keep half their own colour */
                        static const float BL_[4][4] = { { 0.0f, 14, 10, 40 }, { 0.45f, 46, 38, 120 }, { 0.8f, 92, 86, 196 }, { 1.0f, 150, 148, 240 } }, MG_[4][4] = { { 0.0f, 24, 8, 32 }, { 0.45f, 80, 34, 98 }, { 0.8f, 145, 80, 160 }, { 1.0f, 205, 150, 210 } };
                        int hist_[256]; memset(hist_, 0, sizeof hist_); size_t np_ = (size_t)wh[0] * wh[1]; for (size_t k = 0; k < np_; k++) { const uint8_t *q_ = px + k * 4; hist_[(q_[0] + q_[1] + q_[2]) / 3]++; }
                        int lo_ = 0, hi_ = 255; { size_t c_ = 0; for (int b = 0; b < 256; b++) { c_ += hist_[b]; if (c_ >= np_ * 3 / 100) { lo_ = b; break; } } c_ = 0; for (int b = 255; b >= 0; b--) { c_ += hist_[b]; if (c_ >= np_ * 3 / 100) { hi_ = b; break; } } } if (hi_ <= lo_ + 8) { lo_ = 0; hi_ = 255; }
                        for (size_t k = 0; k < np_; k++) { uint8_t *q_ = px + k * 4; float t_ = (((q_[0] + q_[1] + q_[2]) / 3.0f) - lo_) / (float)(hi_ - lo_); if (t_ < 0.0f) t_ = 0.0f; if (t_ > 1.0f) t_ = 1.0f; t_ = powf(t_, 1.6f);
                            float v_ = (float)(k / wh[0]) / (float)(wh[1] > 1 ? wh[1] - 1 : 1), m_ = (v_ - 0.35f) / 0.5f; if (m_ < 0.0f) m_ = 0.0f; if (m_ > 1.0f) m_ = 1.0f; m_ = m_ * m_ * (3.0f - 2.0f * m_) * 0.75f;
                            float cb_[3], cm_[3]; for (int gi_ = 0; gi_ < 2; gi_++) { const float (*G_)[4] = gi_ ? MG_ : BL_; float *o_ = gi_ ? cm_ : cb_; int s_ = 0; while (s_ < 2 && t_ > G_[s_ + 1][0]) s_++; float kk_ = (t_ - G_[s_][0]) / (G_[s_ + 1][0] - G_[s_][0]); if (kk_ < 0.0f) kk_ = 0.0f; if (kk_ > 1.0f) kk_ = 1.0f; for (int c = 0; c < 3; c++) o_[c] = G_[s_][c + 1] + (G_[s_ + 1][c + 1] - G_[s_][c + 1]) * kk_; }
                            int mx_ = q_[0] > q_[1] ? (q_[0] > q_[2] ? q_[0] : q_[2]) : (q_[1] > q_[2] ? q_[1] : q_[2]), mn_ = q_[0] < q_[1] ? (q_[0] < q_[2] ? q_[0] : q_[2]) : (q_[1] < q_[2] ? q_[1] : q_[2]);
                            for (int c = 0; c < 3; c++) { float v2_ = cb_[c] + (cm_[c] - cb_[c]) * m_; if (mx_ - mn_ > 40) v2_ = v2_ * 0.5f + q_[c] * 0.5f; q_[c] = v2_ > 255.0f ? 255 : (v2_ < 0.0f ? 0 : (uint8_t)v2_); } }
                    } else
                    for (size_t k = 0; k < (size_t)wh[0] * wh[1]; k++) { uint8_t *q_ = px + k * 4; float r_ = q_[0] * mr_ + ar_, g_ = q_[1] * mg_ + ag_, b_ = q_[2] * mb_ + ab_;
                        q_[0] = r_ > 255 ? 255 : (uint8_t)r_; q_[1] = g_ > 255 ? 255 : (uint8_t)g_; q_[2] = b_ > 255 ? 255 : (uint8_t)b_; } } } }
            glGenTextures(1, &S->tex); glBindTexture(GL_TEXTURE_2D, S->tex);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, wh[0], wh[1], 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
            S->tex2 = 0; if (!strcasecmp(name, "huntersdream")) {      // dream_sky: a brighter sky: the night texture screened with a pale blue (the stars and the moon keep their shapes), shown until the house burns
                float tr_ = 0.40f, tg_ = 0.50f, tb_ = 0.72f; { FILE *tf_ = fopen("ux0:data/bbpsx/dream_sky.txt", "r"); if (tf_) { float a_, b_, c_; if (fscanf(tf_, "%f %f %f", &a_, &b_, &c_) == 3) { tr_ = a_; tg_ = b_; tb_ = c_; } fclose(tf_); } }
                for (size_t k = 0; k < (size_t)wh[0] * wh[1]; k++) { uint8_t *q_ = px + k * 4; q_[0] = (uint8_t)(255.0f * (1.0f - (1.0f - q_[0] / 255.0f) * (1.0f - tr_))); q_[1] = (uint8_t)(255.0f * (1.0f - (1.0f - q_[1] / 255.0f) * (1.0f - tg_))); q_[2] = (uint8_t)(255.0f * (1.0f - (1.0f - q_[2] / 255.0f) * (1.0f - tb_))); }
                glGenTextures(1, &S->tex2); glBindTexture(GL_TEXTURE_2D, S->tex2); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, wh[0], wh[1], 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT); glBindTexture(GL_TEXTURE_2D, S->tex);
            }
            glGenBuffers(1, &S->vbo); glBindBuffer(GL_ARRAY_BUFFER, S->vbo); glBufferData(GL_ARRAY_BUFFER, (size_t)nv * 20, vt, GL_STATIC_DRAW);
            glGenBuffers(1, &S->ibo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, S->ibo); glBufferData(GL_ELEMENT_ARRAY_BUFFER, (size_t)ni * 2, ix16, GL_STATIC_DRAW);
        }
        free(px); free(vt); free(ix); free(ix16); if (!ok) break;
    }
    fclose(f);
    { char t[140]; snprintf(t, sizeof t, "sky: %s: %d parts, picture %s%s", name, g_sky_n, nm_, glob_ ? " (shared sky)" : ""); maplog("%s%s", t, ""); }
}
