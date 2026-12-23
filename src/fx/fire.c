// fx/fire.c: fire, glow and ember particles
// ---- fire: glowing upright billboards (map fires, pyres, torch tips, burning boulders); dithered cut-outs drawn additively, PS1 style
typedef struct { float x, y, z, vx, vy, vz, life, max, size, ph; int k; } FPart;      // k: 0 flame, 1 electric spark, 2 ember; ph: sway phase
#define FP_MAX 240
static FPart g_fp[FP_MAX]; static GLuint fireTex, fireTexB, fireTexC, emberTex, sparkTex; static float g_fire_dt = 0.016f;      // fireTex / B / C: the flame young (white-yellow), middle-aged (orange), old (dull red, breaking up)
#define TR_N 6
#define TR_P 14
#define TR_LIFE 0.32f
typedef struct { float x[TR_P], y[TR_P], z[TR_P], age[TR_P]; int n; } Trail;      /* boss_fx: a swipe trail = the last few positions of a striking tip, drawn as a glowing ribbon */
static Trail g_tr[TR_N]; static GLuint trailTex, trailVbo;
static void trail_push(int k, float x, float y, float z) {
    Trail *t = &g_tr[k]; if (t->n >= TR_P) { for (int i = 1; i < TR_P; i++) { t->x[i - 1] = t->x[i]; t->y[i - 1] = t->y[i]; t->z[i - 1] = t->z[i]; t->age[i - 1] = t->age[i]; } t->n = TR_P - 1; }
    t->x[t->n] = x; t->y[t->n] = y; t->z[t->n] = z; t->age[t->n] = 0.0f; t->n++;
}
static void trail_update(float dt) {
    for (int k = 0; k < TR_N; k++) { Trail *t = &g_tr[k]; int j = 0; for (int i = 0; i < t->n; i++) { t->age[i] += dt; if (t->age[i] < TR_LIFE) { if (j != i) { t->x[j] = t->x[i]; t->y[j] = t->y[i]; t->z[j] = t->z[i]; t->age[j] = t->age[i]; } j++; } } t->n = j; }
}
static void trail_tex_init(void) {      /* 16 x 16: bright along the middle of the ribbon, fading to its edges, and from the head (u = 1) back to nothing at the tail (u = 0) */
    uint8_t px[16 * 16 * 4]; for (int v = 0; v < 16; v++) for (int u = 0; u < 16; u++) { float pr = 1.0f - fabsf((v - 7.5f) / 7.5f), in = u / 15.0f, val = pr * pr * in * in; if (val > 1.0f) val = 1.0f; uint8_t *q = px + (v * 16 + u) * 4; q[0] = (uint8_t)(val * 235.0f); q[1] = (uint8_t)(val * 245.0f); q[2] = (uint8_t)(val * 255.0f); q[3] = (uint8_t)(val * 255.0f); }
    glGenTextures(1, &trailTex); glBindTexture(GL_TEXTURE_2D, trailTex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 16, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}
static void fire_flame_tex(GLuint *t, int L) {      // flame_v2: a teardrop with a wavering tongue; L = 0 young / hot, 1 middle, 2 old / cool and breaking up
    enum { W = 24, Hh = 36 }; static uint8_t px[W * Hh * 4]; memset(px, 0, sizeof px); uint32_t r = 7001u + (uint32_t)L * 977u;
    static const int B4[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    for (int y = 0; y < Hh; y++) for (int x = 0; x < W; x++) {
        float v = (float)y / (Hh - 1);                                  // 0 = tip, 1 = base
        float hw = 0.06f + 0.94f * sinf(3.14159f * powf(v, 0.6f)) * (L == 2 ? 0.8f : 1.0f);
        float cx = 0.22f * (1.0f - v) * sinf(v * 5.5f + L * 2.1f);      // the tongue leans to one side near the tip
        float dx = ((x - (W - 1) * 0.5f) / ((W - 1) * 0.5f) - cx) / (hw > 0.05f ? hw : 0.05f), d = fabsf(dx);
        r = r * 1664525u + 1013904223u; float nz = 0.65f * (B4[(y & 3) * 4 + (x & 3)] / 15.0f) + 0.35f * ((float)(r >> 24) / 255.0f);
        float edge = (1.0f - d * d) * (L == 0 ? 1.45f : (L == 1 ? 1.2f : 0.85f));
        if (d < 1.0f && nz < edge) {
            float heat = (1.0f - d) * 0.5f + v * 0.5f + (L == 0 ? 0.3f : (L == 1 ? 0.0f : -0.3f));      // hot at the core and base, red at the tips
            if (heat < 0.0f) heat = 0.0f; if (heat > 1.0f) heat = 1.0f;
            uint8_t *p = px + (y * W + x) * 4;
            p[0] = 255; p[1] = (uint8_t)(55 + 200 * heat); p[2] = (uint8_t)(heat > 0.8f ? 190 * (heat - 0.8f) / 0.2f : 8); p[3] = 255;
        }
    }
    glGenTextures(1, t); glBindTexture(GL_TEXTURE_2D, *t); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, Hh, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}
static void fire_ember_tex(GLuint *t) {      // a tiny glowing speck: yellow core, orange rim
    enum { S = 8 }; static uint8_t px[S * S * 4]; memset(px, 0, sizeof px);
    for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) { float dx = x - 3.5f, dy = y - 3.5f, d = sqrtf(dx * dx + dy * dy); if (d > 3.4f) continue; uint8_t *p = px + (y * S + x) * 4; p[0] = 255; p[1] = (uint8_t)(d < 1.6f ? 230 : 120); p[2] = d < 1.6f ? 120 : 20; p[3] = 255; }
    glGenTextures(1, t); glBindTexture(GL_TEXTURE_2D, *t); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, S, S, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}
static void fire_tex_init(void) {
    uint32_t r = 9137u; fire_flame_tex(&fireTex, 0); fire_flame_tex(&fireTexB, 1); fire_flame_tex(&fireTexC, 2); fire_ember_tex(&emberTex);
    { enum { S = 16 }; static uint8_t sp[S * S * 4]; memset(sp, 0, sizeof sp);      // spark: a small jagged blue-white star
      for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
          float dx = fabsf(x - 7.5f), dy = fabsf(y - 7.5f), m = dx < dy ? dx : dy, M = dx < dy ? dy : dx; r = r * 1664525u + 1013904223u; float nz = (float)(r >> 24) / 255.0f;
          float v = 1.0f - (M * 0.13f + m * 0.9f); if (v < 0.25f || nz > 0.4f + v * 0.7f) continue;
          uint8_t *q = sp + (y * S + x) * 4; q[0] = (uint8_t)(110 + 145 * v); q[1] = (uint8_t)(170 + 85 * v); q[2] = 255; q[3] = 255;
      }
      glGenTextures(1, &sparkTex); glBindTexture(GL_TEXTURE_2D, sparkTex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, S, S, 0, GL_RGBA, GL_UNSIGNED_BYTE, sp);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); }
}
// ---- light_glow: a soft, flickering warm halo round every fire, lit lantern and torch (additive billboards, hidden behind walls)
typedef struct { float x, y, z, r, life; int b, w; } Glow;      // b: 1 = a cool blue halo (lanterns)
#define GLOW_MAX 40
static Glow g_gl[GLOW_MAX]; static GLuint glowTex, glowTexB, glowTexC, glowTexD, glowTexW, soulTex, soulTexR, glowTexR, glowTexP, wEmberTex; static float g_glow_t;      // glow_v2: halo (warm / blue) + a small hot core (warm / blue)
static int g_glow_w;      /* glow_on_weapon: set while a glow that rides on a held weapon is being added: it is drawn exactly on the weapon, not pulled toward the camera */
static void glow_add_c(float x, float y, float z, float r, int blue) {      // refreshed every frame by its source; dies 0.15 s after the source stops
    int free_ = -1;
    for (int i = 0; i < GLOW_MAX; i++) {
        if (g_gl[i].life > 0.0f && fabsf(g_gl[i].x - x) < 0.6f && fabsf(g_gl[i].y - y) < 0.6f && fabsf(g_gl[i].z - z) < 0.8f) { g_gl[i].x = x; g_gl[i].y = y; g_gl[i].z = z; g_gl[i].r = r; g_gl[i].life = 0.15f; g_gl[i].b = blue; g_gl[i].w = g_glow_w; return; }
        if (free_ < 0 && g_gl[i].life <= 0.0f) free_ = i;
    }
    if (free_ >= 0) { g_gl[free_].x = x; g_gl[free_].y = y; g_gl[free_].z = z; g_gl[free_].r = r; g_gl[free_].life = 0.15f; g_gl[free_].b = blue; g_gl[free_].w = g_glow_w; }
}
static void glow_add(float x, float y, float z, float r) { glow_add_c(x, y, z, r, 0); }
static void glow_add_w(float x, float y, float z, float r, int blue) { g_glow_w = 1; glow_add_c(x, y, z, r, blue); g_glow_w = 0; }
#define LPAN_MAX 24
static float g_lpan[LPAN_MAX][7]; static int g_nlpan;      // lamp_panel: untextured flat 5 m quads (the lantern glow planes whose texture was never exported) - not drawn, they become a blue glow instead
static int g_fl_off = -1, g_fl_n, g_fl_key = -1; static char g_fl_map[40]; static float g_fl[32][3]; static int g_fl_src[32]; static int g_fl_pan[LPAN_MAX]; static GLuint g_fl_tex;
static int fl_active(void) { if (g_fl_off < 0) g_fl_off = fopen_exists("ux0:data/bbpsx/no_floorlamps.txt") ? 1 : 0; return !g_fl_off && (!strcasecmp(cur_map, "huntersdream") || !strcasecmp(cur_map, "huntersworkshop") || !strcasecmp(cur_map, "ic_sickroom2") || !strcasecmp(cur_map, "oedonchapel") || !strcasecmp(cur_map, "cw_courtyard")); }
static int g_tb_on; static float g_tb[4];      /* chapel_table: the table the chapel note lies on (x, y, floor z) */
typedef struct { GLuint vbo, ibo, tex; uint32_t ni; } TblPart; static TblPart g_tblp[8]; static int g_tbl_np = -1; static float g_tbl_e[3] = { 0.90f, 0.60f, 0.79f };      /* sick_table: the sickroom table read back from cache_table.bin (-1 = not tried yet, 0 = none: the plain table is used) */
static void tbl_load(void) {
    if (g_tbl_np >= 0) return; g_tbl_np = 0; FILE *f = fopen("ux0:data/bbpsx/cache_table.bin", "rb"); if (!f) { maplog("sick table: no cache_table.bin yet (visit a sickroom), using the plain table%s%s", "", ""); return; }
    char mg[4]; uint16_t np = 0; float e[3]; if (fread(mg, 1, 4, f) != 4 || memcmp(mg, "TBL1", 4) || fread(&np, 2, 1, f) != 1 || fread(e, 4, 3, f) != 3 || np > 8) { fclose(f); maplog("sick table: cache_table.bin is not readable%s%s", "", ""); return; }
    int ok = 1; for (int p = 0; p < np && ok; p++) { uint16_t w, h; uint32_t nv, ni; if (fread(&w, 2, 1, f) != 1 || fread(&h, 2, 1, f) != 1 || w == 0 || h == 0 || w > 1024 || h > 1024) { ok = 0; break; }
        uint8_t *px = malloc((size_t)w * h * 4); if (!px || fread(px, 4, (size_t)w * h, f) != (size_t)w * h) { free(px); ok = 0; break; }
        if (fread(&nv, 4, 1, f) != 1 || fread(&ni, 4, 1, f) != 1 || nv > 20000 || ni > 60000) { free(px); ok = 0; break; }
        float *vv = malloc((size_t)nv * 20 + 4); uint16_t *ii = malloc((size_t)ni * 2 + 4);
        if (!vv || !ii || fread(vv, 20, nv, f) != nv || fread(ii, 2, ni, f) != ni) { free(px); free(vv); free(ii); ok = 0; break; }
        TblPart *T = &g_tblp[g_tbl_np]; glGenTextures(1, &T->tex); tex_upload(T->tex, w, h, px); free(px);
        glGenBuffers(1, &T->vbo); glBindBuffer(GL_ARRAY_BUFFER, T->vbo); glBufferData(GL_ARRAY_BUFFER, (size_t)nv * 20, vv, GL_STATIC_DRAW);
        glGenBuffers(1, &T->ibo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, T->ibo); glBufferData(GL_ELEMENT_ARRAY_BUFFER, (size_t)ni * 2, ii, GL_STATIC_DRAW); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        T->ni = ni; free(vv); free(ii); g_tbl_np++; }
    fclose(f);
    if (g_tbl_np > 0) { g_tbl_e[0] = e[0]; g_tbl_e[1] = e[1]; g_tbl_e[2] = e[2]; } { char t_[120]; snprintf(t_, sizeof t_, "sick table: loaded %d parts, %.2f x %.2f x %.2f m%s", g_tbl_np, e[0], e[1], e[2], ok ? "" : " (file cut short)"); maplog("%s%s", t_, ""); }
}
static int fl_put(float x, float y, float ztop, float zrange, int src, const char *what) {      /* floor_lamps: a lantern on the first surface (floor or table) found looking down from ztop, no more than zrange below it */
    for (int k = 0; k < g_fl_n; k++) if (fabsf(g_fl[k][0] - x) + fabsf(g_fl[k][1] - y) < 1.5f) return -1;      /* one lantern per spot */
    float gz = 0.0f; int ok = cw_floor(&world, x, y, ztop, &gz) && ztop - gz < zrange && g_fl_n < 32; char t_[140];
    snprintf(t_, sizeof t_, "floor lamp: %s at %.2f %.2f (look from %.2f): %s z %.2f", what, x, y, ztop, ok ? "placed" : "no floor, skipped", ok ? gz : 0.0f); maplog("%s%s", t_, "");
    if (!ok) return -1; g_fl[g_fl_n][0] = x; g_fl[g_fl_n][1] = y; g_fl[g_fl_n][2] = gz; g_fl_src[g_fl_n] = src; return g_fl_n++;
}
static void fl_prep(void) {      /* floor_lamps: a lantern under each glow spot of the Dream and the Workshop (the glow panels, plus the Doll's and Gehrman's glow markers); floorlamps.txt (map x y z) adds more */
    int key = g_nlpan * 7 + (!strcasecmp(cur_map, "huntersdream") ? 1 : (!strcasecmp(cur_map, "huntersworkshop") ? 2 : (!strcasecmp(cur_map, "ic_sickroom2") ? 3 : 4))) + ((g_story & 35) << 12) + (nLamps << 20);      /* (a note being read changes it) */
    if (g_fl_key == key && !strcmp(g_fl_map, cur_map)) return; g_fl_key = key; snprintf(g_fl_map, sizeof g_fl_map, "%s", cur_map); g_fl_n = 0; g_tb_on = 0;
    for (int i = 0; i < LPAN_MAX; i++) g_fl_pan[i] = -1;
    { char t_[100]; snprintf(t_, sizeof t_, "floor lamps: %d glow panels on %s, lantern sprite %s", g_nlpan, cur_map, lampTex ? "from the map" : "built in"); maplog("%s%s", t_, ""); }
    for (int i = 0; i < g_nlpan && i < LPAN_MAX; i++) g_fl_pan[i] = fl_put(g_lpan[i][0], g_lpan[i][1], g_lpan[i][2] + 0.3f, 7.0f, i, "glow panel");
    if (!strcasecmp(cur_map, "huntersdream")) { fl_put(6.75f, -12.95f, 2.3f, 3.0f, -1, "the Doll's glow marker"); fl_put(19.8f, -11.2f, 3.0f, 4.0f, -1, "Gehrman's glow marker"); }
    { float nx_, ny_; if (sick2_note_pos(&nx_, &ny_)) fl_put(nx_, ny_, g_plz + 1.6f, 3.5f, -1, "the other sickroom's note (on its table)"); }      /* note_lamps: the other sickroom's note glows from a lantern on its table, until it is read */
    if (!strcasecmp(cur_map, "oedonchapel") && nLamps >= 1) {      /* chapel_table: the chapel note now lies on a table by the lantern, and its glow is a lantern on the table */
        chapel_spot(); tbl_load(); float tx_ = g_cn[0], ty_ = g_cn[1], gz_ = lamps_[0].z;
        if (cw_floor(&world, tx_, ty_, lamps_[0].z + 1.0f, &gz_)) { g_tb[0] = tx_; g_tb[1] = ty_; g_tb[2] = gz_; g_tb[3] = g_cn[2]; g_tb_on = 1; char t_[100]; snprintf(t_, sizeof t_, "chapel table at %.2f %.2f %.2f", tx_, ty_, gz_); maplog("%s%s", t_, ""); }
        float nx_, ny_; if (g_tb_on && chapel_note_pos(&nx_, &ny_) && g_fl_n < 32) { g_fl[g_fl_n][0] = g_tb[0] + cosf(g_tb[3]) * 0.24f; g_fl[g_fl_n][1] = g_tb[1] + sinf(g_tb[3]) * 0.24f; g_fl[g_fl_n][2] = g_tb[2] + (g_tbl_np > 0 ? g_tbl_e[2] : 0.80f); g_fl_src[g_fl_n] = -1; g_fl_n++; maplog("floor lamp: the chapel note's lantern, on its table%s%s", "", ""); } }
    for (int fi_ = 0; fi_ < 2; fi_++) {      /* floorlamps.txt, then floorlamps_<map>.txt (a map's own lanterns, e.g. the courtyard's either side of the chapel doors) */
        char fn_[96]; if (fi_) snprintf(fn_, sizeof fn_, "ux0:data/bbpsx/floorlamps_%s.txt", cur_map); else snprintf(fn_, sizeof fn_, "ux0:data/bbpsx/floorlamps.txt");
        FILE *f = fopen(fn_, "r"); if (f) { char ln[160]; while (fgets(ln, sizeof ln, f)) { char mp[48]; float x, y, z; if (sscanf(ln, "%47s %f %f %f", mp, &x, &y, &z) == 4 && !strcasecmp(mp, cur_map)) fl_put(x, y, z + 1.0f, 3.0f, -1, fi_ ? "floorlamps_<map>.txt" : "floorlamps.txt"); } fclose(f); }
    }
}
static void fl_table_push(Player *p) {      /* chapel_table: the table is solid (it is not in the map's collision, so you are pushed back out of its 0.9 x 0.6 m top, plus your own 0.3 m) */
    if (!g_tb_on || strcasecmp(cur_map, "oedonchapel") || strcmp(g_fl_map, cur_map) || p->z > g_tb[2] + 0.75f) return;
    float c = cosf(g_tb[3]), sn = sinf(g_tb[3]), wx = p->x - g_tb[0], wy = p->y - g_tb[1], dx = wx * c + wy * sn, dy = -wx * sn + wy * c, hx = (g_tbl_np > 0 ? 0.5f * fmaxf(g_tbl_e[0], g_tbl_e[1]) : 0.45f) + 0.3f, hy = (g_tbl_np > 0 ? 0.5f * fminf(g_tbl_e[0], g_tbl_e[1]) : 0.30f) + 0.3f;      /* (in the table's own frame: x along its long side) */
    if (fabsf(dx) >= hx || fabsf(dy) >= hy) return;
    if (hx - fabsf(dx) < hy - fabsf(dy)) dx = dx < 0.0f ? -hx : hx; else dy = dy < 0.0f ? -hy : hy;
    p->x = g_tb[0] + dx * c - dy * sn; p->y = g_tb[1] + dx * sn + dy * c;
}
static GLuint fl_tex(void) { if (lampTex) return lampTex; if (!g_fl_tex) { static uint8_t px_[16 * 32 * 4]; lamp_fallback_tex(px_); glGenTextures(1, &g_fl_tex); tex_upload(g_fl_tex, 16, 32, px_); } return g_fl_tex; }      /* the map's lantern sprite, or the built-in one when this map has none */
static void fl_room(int i) {      /* floor_lamps: the Doll and Gehrman stand on their glow markers; they step 1.1 m to one side (their left or right, whichever has floor at their height) so the lantern stands beside them */
    if (g_fl_off < 0) g_fl_off = fopen_exists("ux0:data/bbpsx/no_floorlamps.txt") ? 1 : 0; if (g_fl_off) return;
    Enemy *E = &ENS[i]; float yw = E->hyaw, z0 = E->hz; { float oz_ = 0.0f; if (cw_floor(&world, E->hx, E->hy, E->hz + 0.8f, &oz_)) z0 = oz_; }      /* (keeps the height she is pinned at above her floor) */
    for (int t = 0; t < 4; t++) { float a = yw + (t == 0 ? 1.5708f : (t == 1 ? -1.5708f : (t == 2 ? 3.1416f : 0.0f))), nx = E->hx + cosf(a) * 1.1f, ny = E->hy + sinf(a) * 1.1f, gz = 0.0f;
        if (cw_floor(&world, nx, ny, E->hz + 0.8f, &gz) && fabsf(gz - z0) < 0.35f) { char t_[120]; snprintf(t_, sizeof t_, "floor lamp: NPC type %d moved from %.2f %.2f to %.2f %.2f", E->type, E->hx, E->hy, nx, ny); maplog("%s%s", t_, ""); E->hx = nx; E->hy = ny; E->hz = gz + (E->hz - z0); return; } }
    maplog("floor lamp: no room found beside an NPC, left where it was%s%s", "", "");
}
static void glow_tex_init(void) {      // glow_v2: 64 px (the old 32 px one banded), a smooth light-like falloff, a colour that runs from deep orange at the edge to pale yellow near the middle, and a second tighter texture for a hot core
    enum { S = 64 }; static uint8_t px[S * S * 4];
    static const float RAMP[5][2][3] = { { { 255, 92, 22 }, { 255, 196, 110 } }, { { 70, 120, 255 }, { 175, 220, 255 } }, { { 255, 150, 50 }, { 255, 238, 190 } }, { { 90, 150, 255 }, { 215, 235, 255 } }, { { 150, 155, 175 }, { 255, 255, 255 } } };      // [4]: the white halo of an item soul
    GLuint *ids[5] = { &glowTex, &glowTexB, &glowTexC, &glowTexD, &glowTexW };
    for (int v = 0; v < 5; v++) {
        int core = v == 2 || v == 3;
        for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
            float dx = (x - (S - 1) * 0.5f) / ((S - 1) * 0.5f), dy = (y - (S - 1) * 0.5f) / ((S - 1) * 0.5f), d = sqrtf(dx * dx + dy * dy), a = 0.0f;
            if (d < 1.0f) { float e = 1.0f - d; a = core ? e * e * e : (e * e * (0.55f + 0.45f * e) * (1.0f - 0.35f * d)); }      // halo: wide and soft; core: tight and bright
            float k = core ? 0.62f : (v == 4 ? 0.34f : 0.50f), t = powf(a, 0.7f), n_ = (float)(((x * 7 + y * 13) & 7) - 3) * (0.5f / 255.0f);      // a trace of ordered noise so the 8-bit gradient does not band
            float g_ = a * k + (a > 0.0f ? n_ : 0.0f); if (g_ < 0.0f) g_ = 0.0f;
            uint8_t *q = px + (y * S + x) * 4;
            for (int c = 0; c < 3; c++) { float col = RAMP[v][0][c] + (RAMP[v][1][c] - RAMP[v][0][c]) * t; float o = col * g_; q[c] = (uint8_t)(o > 255.0f ? 255.0f : o); }
            q[3] = 255;      // glow_fix: opaque, colour already faded to black at the rim (the PS1 shader ignores alpha when blending)
        }
        glGenTextures(1, ids[v]); glBindTexture(GL_TEXTURE_2D, *ids[v]); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, S, S, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
}
static void soul_tex_init(void) {      // item_soul: a small white flame hanging point down (row 0 is the top), and a tiny white speck for its embers
    enum { SW_ = 32, SH_ = 48 }; static uint8_t px[SW_ * SH_ * 4];
    for (int y = 0; y < SH_; y++) for (int x = 0; x < SW_; x++) {
        float v = (float)y / (SH_ - 1), u = ((float)x - (SW_ - 1) * 0.5f) / ((SW_ - 1) * 0.5f), half = v < 0.35f ? sqrtf(fmaxf(0.0f, 1.0f - (0.35f - v) * (0.35f - v) / 0.1225f)) : powf(1.0f - (v - 0.35f) / 0.65f, 1.4f);      // round head, then a taper to the point
        float d = fabsf(u) / fmaxf(half, 0.02f), a = d < 1.0f ? (1.0f - d * d) * (v < 0.2f ? 0.75f + v : 1.0f) * (1.0f - 0.35f * v) : 0.0f, hot = a * a;
        float c = fminf(1.0f, a * 0.8f + hot * 0.5f); uint8_t *q = px + (y * SW_ + x) * 4;
        q[0] = (uint8_t)(c * 235.0f); q[1] = (uint8_t)(c * 240.0f); q[2] = (uint8_t)(c * 255.0f); q[3] = 255;
    }
    glGenTextures(1, &soulTex); glBindTexture(GL_TEXTURE_2D, soulTex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, SW_, SH_, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    for (int i = 0; i < SW_ * SH_; i++) { uint8_t *q = px + i * 4; float c = q[0] / 235.0f; q[0] = (uint8_t)(c * 255.0f); q[1] = (uint8_t)(c * 34.0f); q[2] = (uint8_t)(c * 26.0f); }      // echo_soul: the same flame in blood red
    glGenTextures(1, &soulTexR); glBindTexture(GL_TEXTURE_2D, soulTexR); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, SW_, SH_, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    { enum { GS_ = 64 }; static uint8_t gx[GS_ * GS_ * 4]; for (int y = 0; y < GS_; y++) for (int x = 0; x < GS_; x++) { float dx = (x - (GS_ - 1) * 0.5f) / ((GS_ - 1) * 0.5f), dy = (y - (GS_ - 1) * 0.5f) / ((GS_ - 1) * 0.5f), d = sqrtf(dx * dx + dy * dy), a = d < 1.0f ? (1.0f - d) * (1.0f - d) * (0.55f + 0.45f * (1.0f - d)) : 0.0f, g_ = a * 0.55f; uint8_t *q = gx + (y * GS_ + x) * 4; q[0] = (uint8_t)(255.0f * g_); q[1] = (uint8_t)(36.0f * g_); q[2] = (uint8_t)(24.0f * g_); q[3] = 255; }
      glGenTextures(1, &glowTexR); glBindTexture(GL_TEXTURE_2D, glowTexR); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, GS_, GS_, 0, GL_RGBA, GL_UNSIGNED_BYTE, gx);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); }      // echo_glow: a soft red halo
    { enum { GS_ = 64 }; static uint8_t gx[GS_ * GS_ * 4]; for (int y = 0; y < GS_; y++) for (int x = 0; x < GS_; x++) { float dx = (x - (GS_ - 1) * 0.5f) / ((GS_ - 1) * 0.5f), dy = (y - (GS_ - 1) * 0.5f) / ((GS_ - 1) * 0.5f), d = sqrtf(dx * dx + dy * dy), a = d < 1.0f ? (1.0f - d) * (1.0f - d) * (0.55f + 0.45f * (1.0f - d)) : 0.0f, g_ = a * 0.7f; uint8_t *q = gx + (y * GS_ + x) * 4; q[0] = (uint8_t)(170.0f * g_); q[1] = (uint8_t)(40.0f * g_); q[2] = (uint8_t)(255.0f * g_); q[3] = 255; }
      glGenTextures(1, &glowTexP); glBindTexture(GL_TEXTURE_2D, glowTexP); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, GS_, GS_, 0, GL_RGBA, GL_UNSIGNED_BYTE, gx);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); }      /* rat_glow: a small purple halo (glow type 3) */
    static uint8_t ep[8 * 8 * 4];
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { float dx = (x - 3.5f) / 3.5f, dy = (y - 3.5f) / 3.5f, d = sqrtf(dx * dx + dy * dy), a = d < 1.0f ? (1.0f - d) : 0.0f; uint8_t *q = ep + (y * 8 + x) * 4; q[0] = q[1] = q[2] = 255; q[3] = (uint8_t)(a * 255.0f); }
    glGenTextures(1, &wEmberTex); glBindTexture(GL_TEXTURE_2D, wEmberTex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, ep);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}
static float g_fire_life = 1.0f;      // torch_trail: scales a flame's life (a held torch uses less, so a moving torch leaves a shorter trail)
static void fire_spawn(float x, float y, float z, float size) {           // one flame puff: `size` = its width in metres
    for (int i = 0; i < FP_MAX; i++) if (g_fp[i].life <= 0.0f) {
        FPart *q = &g_fp[i]; q->x = x + (frand() - 0.5f) * size * 0.5f; q->y = y + (frand() - 0.5f) * size * 0.5f; q->z = z;
        q->vx = (frand() - 0.5f) * 0.25f * size; q->vy = (frand() - 0.5f) * 0.25f * size; q->vz = (0.7f + frand() * 0.7f) * (0.5f + size);
        q->max = q->life = (0.45f + frand() * 0.4f) * g_fire_life; q->size = size; q->k = 0; q->ph = frand() * 6.2832f; return;
    }
}
static void spark_spawn(float x, float y, float z, float size) {          // an electric spark: short-lived, flies off in a random direction
    for (int i = 0; i < FP_MAX; i++) if (g_fp[i].life <= 0.0f) {
        FPart *q = &g_fp[i]; q->x = x + (frand() - 0.5f) * 0.08f; q->y = y + (frand() - 0.5f) * 0.08f; q->z = z + (frand() - 0.5f) * 0.08f;
        q->vx = (frand() - 0.5f) * 3.0f; q->vy = (frand() - 0.5f) * 3.0f; q->vz = (frand() - 0.5f) * 3.0f;
        q->max = q->life = 0.10f + frand() * 0.14f; q->size = size; q->k = 1; return;
    }
}
static void fire_spawn_short(float x, float y, float z, float size) {      // gh_axefire: a flame that lives for a few frames and hardly rises, so a swinging axe wears its fire instead of leaving a trail
    for (int i = 0; i < FP_MAX; i++) if (g_fp[i].life <= 0.0f) {
        FPart *q = &g_fp[i]; q->x = x + (frand() - 0.5f) * size * 0.3f; q->y = y + (frand() - 0.5f) * size * 0.3f; q->z = z;
        q->vx = q->vy = 0.0f; q->vz = 0.25f; q->max = q->life = 0.07f + frand() * 0.04f; q->size = size; q->k = 0; q->ph = frand() * 6.2832f; return;
    }
}
static void ember_spawn(float x, float y, float z, float size) {          // an ember: a glowing speck that drifts up and sways, then fades
    for (int i = 0; i < FP_MAX; i++) if (g_fp[i].life <= 0.0f) {
        FPart *q = &g_fp[i]; q->x = x + (frand() - 0.5f) * size * 0.6f; q->y = y + (frand() - 0.5f) * size * 0.6f; q->z = z + size * 0.3f;
        q->vx = (frand() - 0.5f) * 0.5f; q->vy = (frand() - 0.5f) * 0.5f; q->vz = 0.55f + frand() * 0.7f;
        q->max = q->life = 0.9f + frand() * 0.9f; q->size = 0.045f + frand() * 0.04f; q->k = 2; q->ph = frand() * 6.2832f; return;
    }
}
static void soul_ember(float x, float y, float z) {      // a tiny white ember rising off an item soul (k 3)
    for (int i = 0; i < FP_MAX; i++) if (g_fp[i].life <= 0.0f) {
        FPart *q = &g_fp[i]; q->x = x + (frand() - 0.5f) * 0.12f; q->y = y + (frand() - 0.5f) * 0.12f; q->z = z;
        q->vx = (frand() - 0.5f) * 0.2f; q->vy = (frand() - 0.5f) * 0.2f; q->vz = 0.25f + frand() * 0.3f;
        q->max = q->life = 0.9f + frand() * 0.8f; q->size = 0.035f + frand() * 0.03f; q->k = 3; q->ph = frand() * 6.2832f; return;
    }
}
/* light_beams: P_LightBeams. Thin pale streaks born inside a 0.75 m sphere, 5 a second, each rising 0.5 to 1 m/s for 1 to 2 s, fading in and out along the original's alpha curve; stretched along their own motion (upright). Every lit lantern has them, and lightbeams.txt on the card adds more: one "map x y z" per line. no_beams.txt switches them off. */
#define BM_MAX 40
typedef struct { float x, y, z, vz, age, life; } BeamP;
static BeamP g_bm[BM_MAX]; static GLuint lbmTex[4]; static int g_bm_off = -1, g_bm_ready;
static float g_bm_src[10][3]; static int g_bm_nsrc;
static char g_bmx_map[40]; static float g_bmx[16][3]; static int g_bmx_n;
static const float BM_ALPHA[16] = { 0.0f, 0.1057f, 0.3564f, 0.6545f, 0.9017f, 0.9999f, 0.9701f, 0.8930f, 0.7806f, 0.6447f, 0.4972f, 0.3498f, 0.2146f, 0.1033f, 0.0279f, 0.0f };
static float bm_alpha(float u) { float f = u * 15.0f; if (f < 0.0f) f = 0.0f; if (f > 14.999f) f = 14.999f; int i = (int)f; return BM_ALPHA[i] + (BM_ALPHA[i + 1] - BM_ALPHA[i]) * (f - (float)i); }
static void beam_update(float dt) {
    if (g_bm_off < 0) g_bm_off = fopen_exists("ux0:data/bbpsx/no_beams.txt") ? 1 : 0;
    if (g_bm_off) return;
    for (int i = 0; i < BM_MAX; i++) { BeamP *b = &g_bm[i]; if (b->life <= 0.0f) continue; b->age += dt; if (b->age >= b->life) { b->life = 0.0f; continue; } b->z += b->vz * dt; }
    if (strcmp(g_bmx_map, cur_map)) { snprintf(g_bmx_map, sizeof g_bmx_map, "%s", cur_map); g_bmx_n = 0;
        FILE *f = fopen("ux0:data/bbpsx/lightbeams.txt", "r"); if (f) { char ln[160]; while (fgets(ln, sizeof ln, f) && g_bmx_n < 16) { char mp[48]; float x, y, z; if (sscanf(ln, "%47s %f %f %f", mp, &x, &y, &z) == 4 && !strcasecmp(mp, cur_map)) { g_bmx[g_bmx_n][0] = x; g_bmx[g_bmx_n][1] = y; g_bmx[g_bmx_n][2] = z; g_bmx_n++; } } fclose(f); }
        maplog("light beams: %s%s", g_bmx_n ? "extra spots on this map" : "no extra spots", ""); }
    g_bm_nsrc = 0;
    for (int i = 0; i < g_bmx_n && g_bm_nsrc < 10; i++) if (fabsf(g_bmx[i][0] - g_plx) + fabsf(g_bmx[i][1] - g_ply) <= 25.0f) { g_bm_src[g_bm_nsrc][0] = g_bmx[i][0]; g_bm_src[g_bm_nsrc][1] = g_bmx[i][1]; g_bm_src[g_bm_nsrc][2] = g_bmx[i][2]; g_bm_nsrc++; }
    for (int i = 0; i < nLamps && g_bm_nsrc < 10; i++) if (fabsf(lamps_[i].x - g_plx) + fabsf(lamps_[i].y - g_ply) <= 20.0f && lamp_lit(i)) { g_bm_src[g_bm_nsrc][0] = lamps_[i].x; g_bm_src[g_bm_nsrc][1] = lamps_[i].y; g_bm_src[g_bm_nsrc][2] = lamps_[i].z + 0.9f; g_bm_nsrc++; }
    for (int q = 0; q < g_bm_nsrc; q++) { if (frand() >= 5.0f * dt) continue;
        int k_ = -1; for (int i = 0; i < BM_MAX; i++) if (g_bm[i].life <= 0.0f) { k_ = i; break; } if (k_ < 0) break;
        float dx, dy, dz, d2; do { dx = frand() * 2.0f - 1.0f; dy = frand() * 2.0f - 1.0f; dz = frand() * 2.0f - 1.0f; d2 = dx * dx + dy * dy + dz * dz; } while (d2 > 1.0f);
        BeamP *b = &g_bm[k_]; b->x = g_bm_src[q][0] + dx * 0.75f; b->y = g_bm_src[q][1] + dy * 0.75f; b->z = g_bm_src[q][2] + dz * 0.75f; b->vz = 0.5f + frand() * 0.5f; b->age = 0.0f; b->life = 1.0f + frand(); }
}
static void beam_tex_init(void) {      /* 8 x 32: soft across, brighter in the middle along; four brightness steps (the shader ignores alpha, so a streak fades by stepping down and narrowing) */
    enum { W_ = 8, H_ = 32 }; static uint8_t px[W_ * H_ * 4];
    for (int lv = 0; lv < 4; lv++) {
        float lvk = 0.25f * (float)(lv + 1);
        for (int y = 0; y < H_; y++) for (int x = 0; x < W_; x++) {
            float u = ((float)x - (W_ - 1) * 0.5f) / ((W_ - 1) * 0.5f), v = (float)y / (H_ - 1), a = powf(1.0f - fabsf(u), 1.6f) * powf(sinf(3.14159f * v), 0.8f) * 0.55f * lvk; uint8_t *q = px + (y * W_ + x) * 4;
            q[0] = (uint8_t)(255.0f * a); q[1] = (uint8_t)(228.0f * a); q[2] = (uint8_t)(172.0f * a); q[3] = 255;
        }
        glGenTextures(1, &lbmTex[lv]); glBindTexture(GL_TEXTURE_2D, lbmTex[lv]); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W_, H_, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    g_bm_ready = 1; maplog("light beams: texture made%s%s", "", "");
}
static void fire_update(float dt) {
    beam_update(dt); g_fire_dt = dt; g_glow_t += dt; for (int i = 0; i < GLOW_MAX; i++) if (g_gl[i].life > 0.0f) g_gl[i].life -= dt;
    { int fla_ = fl_active(); if (fla_) { fl_prep(); for (int k = 0; k < g_fl_n; k++) if (fabsf(g_fl[k][0] - g_plx) + fabsf(g_fl[k][1] - g_ply) <= 25.0f) glow_add_w(g_fl[k][0], g_fl[k][1], g_fl[k][2] + 0.3f, g_fl_src[k] >= 0 ? g_lpan[g_fl_src[k]][3] : 2.2f, 0); }      /* floor_lamps: each glow sits inside its lantern and is not pulled toward the camera, so it stays put when the view turns */
    for (int i = 0; i < g_nlpan; i++) if (fabsf(g_lpan[i][0] - g_plx) + fabsf(g_lpan[i][1] - g_ply) <= 25.0f) { if (fla_ && i < LPAN_MAX && g_fl_pan[i] >= 0) continue;      /* floor_lamps: the glow sits inside the lantern and is not pulled toward the camera, so it stays put when the view turns */
        glow_add_c(g_lpan[i][0], g_lpan[i][1], g_lpan[i][2], g_lpan[i][3], 0); if (g_lpan[i][4] > 0.5f) { glow_add_c(g_lpan[i][0] + g_lpan[i][5] * 0.8f, g_lpan[i][1] + g_lpan[i][6] * 0.8f, g_lpan[i][2], g_lpan[i][3], 0); glow_add_c(g_lpan[i][0] - g_lpan[i][5] * 0.8f, g_lpan[i][1] - g_lpan[i][6] * 0.8f, g_lpan[i][2], g_lpan[i][3], 0); } } }      // window_glow: a halo on each side of the pane, so the wall never hides it from either side      // two stacked halos = brighter      // lamp_panel: warm orange
    for (int i = 0; i < nPicks; i++) if (!picks[i].taken && fabsf(picks[i].x - g_plx) + fabsf(picks[i].y - g_ply) <= 22.0f) { glow_add_c(picks[i].x, picks[i].y, picks[i].z + 0.58f, 0.5f, 2); if (frand() < 2.6f * dt) soul_ember(picks[i].x, picks[i].y, picks[i].z + 0.5f); }      // item_soul: a faint white glow and an ember now and then
    if (g_drop.active && !strcasecmp(g_drop.map, cur_map) && fabsf(g_drop.x - g_plx) + fabsf(g_drop.y - g_ply) <= 40.0f) {      // echo_soul: a puddle of blood under it (kept alive while it waits) and a red ember now and then
        static float pt_ = 0.0f; pt_ -= dt; if (pt_ <= 0.0f) { pt_ = 1.0f; int have = 0; for (int i = 0; i < SPL_MAX; i++) if (g_spl[i].size > 0.0f && g_spl[i].maxage > 500.0f && fabsf(g_spl[i].x - g_drop.x) < 0.05f && fabsf(g_spl[i].y - g_drop.y) < 0.05f) have = 1; if (!have) blood_splat_long(g_drop.x, g_drop.y, g_drop.z, 1.3f); }
        if (frand() < 1.6f * dt) ember_spawn(g_drop.x, g_drop.y, g_drop.z + 0.5f, 0.45f);
    }
    for (int i = 0; i < nLamps; i++) if (fabsf(lamps_[i].x - g_plx) + fabsf(lamps_[i].y - g_ply) <= 25.0f && lamp_lit(i)) glow_add_c(lamps_[i].x, lamps_[i].y, lamps_[i].z + 0.9f, 2.6f, 1);      // lit lanterns (cool blue)
    for (int i = 0; i < FP_MAX; i++) { FPart *q = &g_fp[i]; if (q->life <= 0.0f) continue; q->life -= dt; q->x += q->vx * dt; q->y += q->vy * dt; q->z += q->vz * dt; q->vz *= 1.0f - 0.6f * dt;
        if (q->k == 0) { q->x += sinf(q->life * 9.0f + q->ph) * 0.35f * q->size * dt; q->y += cosf(q->life * 7.0f + q->ph) * 0.35f * q->size * dt; }      // flame_v2: the flame wavers
        else if (q->k == 2 || q->k == 3) { q->x += sinf(q->life * 5.0f + q->ph) * 0.35f * dt; q->y += cosf(q->life * 4.0f + q->ph) * 0.35f * dt; q->vz *= 1.0f - 0.2f * dt; } }
    int fin_ = 0; for (int i = 0; i < nFe; i++) if (fabsf(g_fe[i].x - g_plx) + fabsf(g_fe[i].y - g_ply) <= 30.0f) fin_++;
    float fsc_ = fin_ > 4 ? 4.0f / (float)fin_ : 1.0f;                    // fire_cap: every flame puff is a draw call, so many fires in view share a budget
    for (int i = 0; i < nFe; i++) {                                       // placed fires: only near the player
        const FEmit *e = &g_fe[i]; if (fabsf(e->x - g_plx) + fabsf(e->y - g_ply) > 30.0f) continue;
        static const float KS[3] = { 0.32f, 0.5f, 0.8f }; float sz = KS[e->kind < 0 ? 0 : (e->kind > 2 ? 2 : e->kind)] * (e->size > 0.0f ? e->size : 1.0f); if (!strcasecmp(cur_map, "huntersworkshop") || !strcasecmp(cur_map, "ge_parta")) sz *= 0.1f;      // hd_fire_small: the workshop's fire was more than twice too big
        glow_add(e->x, e->y, e->z + 0.3f + sz * 0.8f, fminf(2.0f + sz * 5.0f, 3.6f));      // placed fires
        if (frand() < (18.0f + 14.0f * sz) * dt * (0.5f + 0.5f * fsc_)) fire_spawn(e->x, e->y, e->z, sz);
        if (sz > 0.06f && frand() < (1.0f + 2.5f * sz) * dt * fsc_) ember_spawn(e->x, e->y, e->z + sz * 0.8f, sz);      // flame_v2: now and then an ember floats up
    }
    for (int i = 0; i < MAX_BOUL; i++) if (boul[i].on && frand() < 34.0f * dt) {      // the rolling boulders burn
        float a = frand() * 6.2832f; fire_spawn(boul[i].x + cosf(a) * BOULDER_R * 0.8f, boul[i].y + sinf(a) * BOULDER_R * 0.8f, boul[i].z + BOULDER_R * (0.2f + frand() * 0.9f), 0.55f);
    }
}
