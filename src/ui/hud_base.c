// ui/hud_base.c: ui.bin, quads, eye popup, echo helpers
// ---- 2D HUD: original UI art from ui.bin (packed by tools/convert_ui.py), laid out like W_MainPlayerUI (1920x1080 units) ----
typedef struct { char name[32]; GLuint id; int w, h; int crop; float cu0, cv0, cu1, cv1; } UiTex;      // crop: only the picture is drawn, not the caption under it (button_crop)
static UiTex ui_t[40]; static int ui_n = 0, ui_ok = 0;

static int load_ui(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    char magic[4]; uint32_t n;
    if (fread(magic, 1, 4, f) != 4 || memcmp(magic, "BBUI", 4) || fread(&n, 4, 1, f) != 1) { fclose(f); return 0; }
    for (uint32_t i = 0; i < n && ui_n < 40; i++) {
        uint8_t nl; uint16_t wh[2];
        if (fread(&nl, 1, 1, f) != 1 || nl > 31) break;
        UiTex *t = &ui_t[ui_n];
        if (fread(t->name, 1, nl, f) != nl) break; t->name[nl] = 0;
        if (fread(wh, 2, 2, f) != 2) break;
        t->w = wh[0]; t->h = wh[1];
        uint8_t *px = malloc((size_t)t->w * t->h * 4);
        if (!px || fread(px, 1, (size_t)t->w * t->h * 4, f) != (size_t)t->w * t->h * 4) { free(px); break; }
        t->crop = 0;
        if (!strncasecmp(t->name, "T_D-pad", 7) || !strcasecmp(t->name, "T_ButtonStart") || !strcasecmp(t->name, "T_ButtonSelect")) {      // button_crop: these carry their name as small text under the picture, which makes the picture look small: draw just the picture (the first block of rows that have anything in them)
            int W_ = t->w, H_ = t->h, y0 = -1, y1 = -1;
            for (int y = 0; y < H_; y++) { int on = 0; for (int x = 0; x < W_ && !on; x++) on = px[((size_t)y * W_ + x) * 4 + 3] > 24; if (on) { if (y0 < 0) y0 = y; y1 = y; } else if (y0 >= 0 && y - y1 >= 3) break; }
            if (y0 >= 0) { int x0 = W_, x1 = -1; for (int y = y0; y <= y1; y++) for (int x = 0; x < W_; x++) if (px[((size_t)y * W_ + x) * 4 + 3] > 24) { if (x < x0) x0 = x; if (x > x1) x1 = x; }
                if (x1 >= x0 && (x1 - x0 + 1 < W_ || y1 - y0 + 1 < H_)) { t->crop = 1; t->cu0 = (float)x0 / W_; t->cu1 = (float)(x1 + 1) / W_; t->cv0 = (float)y0 / H_; t->cv1 = (float)(y1 + 1) / H_; } }
        }
        glGenTextures(1, &t->id);
        glBindTexture(GL_TEXTURE_2D, t->id);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t->w, t->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        free(px); ui_n++;
    }
    fclose(f);
    return ui_n > 0;
}
static const UiTex *ui_get(const char *name) {
    for (int i = 0; i < ui_n; i++) if (!strcasecmp(ui_t[i].name, name)) return &ui_t[i];
    return NULL;
}

static float hud_k;   // HUD units (1080p reference) -> pixels
// Draw a texture (or its left `frac` part) in HUD units; tint rgba.
static void ui_quad(const char *name, float x, float y, float w, float h, float frac, float r, float g, float b, float a) {
    const UiTex *t = ui_get(name); if (!t || frac <= 0.0f) return;
    if (frac > 1.0f) frac = 1.0f;
    float u0 = 0.0f, v0 = 0.0f, u1 = frac, v1 = 1.0f;
    if (t->crop) {      // button_crop: only the picture, fitted into the box (the caption is left out and the picture fills the space instead)
        float cw_ = (t->cu1 - t->cu0) * t->w, ch_ = (t->cv1 - t->cv0) * t->h, as_ = ch_ > 0.0f ? cw_ / ch_ : 1.0f;
        if (as_ > 1.0f) { float nh = w / as_; y += (h - nh) * 0.5f; h = nh; } else { float nw = h * as_; x += (w - nw) * 0.5f; w = nw; }
        u0 = t->cu0; v0 = t->cv0; u1 = t->cu0 + (t->cu1 - t->cu0) * frac; v1 = t->cv1;
    }
    float X = x * hud_k, Y = y * hud_k, UW = w * hud_k * frac, UH = h * hud_k;
    float v[8] = { X, Y, X + UW, Y, X, Y + UH, X + UW, Y + UH };
    float uv[8] = { u0, v0, u1, v0, u0, v1, u1, v1 };
    glBindTexture(GL_TEXTURE_2D, t->id);
    glColor4f(r, g, b, a);
    glVertexPointer(2, GL_FLOAT, 0, v);
    glTexCoordPointer(2, GL_FLOAT, 0, uv);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
/* echo_eye: P_EchoEye as the lock-on marker's glow. Every 0.33 s a ring of the lock-on picture is born on the marker, spins slowly (up to 0.2 turn/s either way), swells to about twice its size and fades out over 2 s; moving the marker leaves short 0.4 s rings behind it. Blue-violet, added to the picture. no_lockeye.txt on the card switches it off. */
typedef struct { float x, y, age, life, rot, rate; int follow; } EyeP;
static EyeP g_eye[16]; static float g_eye_acc, g_eye_tacc, g_eye_px, g_eye_py; static int g_eye_had, g_eye_off = -1;
static void ui_quad_rot(const char *name, float cx, float cy, float size, float ang, float r, float g, float b, float a) {
    const UiTex *t = ui_get(name); if (!t) return;
    float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f; if (t->crop) { u0 = t->cu0; v0 = t->cv0; u1 = t->cu1; v1 = t->cv1; }
    float hs = size * hud_k * 0.5f, X = cx * hud_k, Y = cy * hud_k, c_ = cosf(ang) * hs, s_ = sinf(ang) * hs;
    float v[8] = { X + (-c_ + s_), Y + (-s_ - c_), X + (c_ + s_), Y + (s_ - c_), X + (-c_ - s_), Y + (-s_ + c_), X + (c_ - s_), Y + (s_ + c_) };
    float uv[8] = { u0, v0, u1, v0, u0, v1, u1, v1 };
    glBindTexture(GL_TEXTURE_2D, t->id); glColor4f(r, g, b, a); glVertexPointer(2, GL_FLOAT, 0, v); glTexCoordPointer(2, GL_FLOAT, 0, uv); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
static void eye_spawn(float x, float y, float life, int follow) {
    int k_ = -1; for (int i = 0; i < 16; i++) if (g_eye[i].life <= 0.0f) { k_ = i; break; } if (k_ < 0) return;
    EyeP *e = &g_eye[k_]; e->x = x; e->y = y; e->age = 0.0f; e->life = life; e->rot = (float)(rand() & 1023) / 1023.0f * 6.2832f; e->rate = ((float)(rand() & 1023) / 1023.0f * 0.4f - 0.2f) * 6.2832f; e->follow = follow;
}
static void eye_hud(float mx, float my, float dt) {
    if (g_eye_off < 0) g_eye_off = fopen_exists("ux0:data/bbpsx/no_lockeye.txt") ? 1 : 0;
    if (g_eye_off) return;
    if (dt > 0.1f) dt = 0.1f;
    g_eye_acc += 3.0f * dt; while (g_eye_acc >= 1.0f) { g_eye_acc -= 1.0f; eye_spawn(0.0f, 0.0f, 2.0f, 1); }
    if (g_eye_had) { float dx = mx - g_eye_px, dy = my - g_eye_py, d_ = sqrtf(dx * dx + dy * dy); g_eye_tacc += d_ / 30.0f; int n_ = 0; while (g_eye_tacc >= 1.0f && n_ < 2) { g_eye_tacc -= 1.0f; n_++; float u_ = (float)n_ / 3.0f; eye_spawn(g_eye_px + dx * u_, g_eye_py + dy * u_, 0.4f, 0); } if (g_eye_tacc > 1.0f) g_eye_tacc = 0.0f; }
    g_eye_px = mx; g_eye_py = my; g_eye_had = 1;
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);      /* added to the picture, like the original's glow */
    for (int i = 0; i < 16; i++) { EyeP *e = &g_eye[i]; if (e->life <= 0.0f) continue; e->age += dt; if (e->age >= e->life) { e->life = 0.0f; continue; }
        float k = e->age / e->life, sc = 1.0f + 1.04f * k, al = (1.0f - k) * (e->follow ? 0.16f : 0.07f);      /* eye_subtle: faint, the trail fainter still */
        ui_quad_rot("T_lockon", e->follow ? mx : e->x, e->follow ? my : e->y, 110.0f * sc, e->rot + e->rate * e->age, 0.88f, 0.90f, 1.0f, al); }      /* nearly white, a touch of blue */
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glColor4f(1, 1, 1, 1);
}
static void eye_reset(void) { for (int i = 0; i < 16; i++) g_eye[i].life = 0.0f; g_eye_had = 0; g_eye_acc = 0.0f; g_eye_tacc = 0.0f; }
static float g_rallyf = 0.0f;   /* (health + recoverable health) / max, for the orange part of the health bar */
#define RALLY_GRACE   1.2f      /* s after a hit that the lost health stays fully recoverable */
#define RALLY_DRAIN   8.0f      /* HP/s it then fades at */
#define RALLY_RATIO   0.4f      /* recovered HP per point of damage dealt with the cleaver */
static float g_flash = 0.0f;    /* muzzle flash overlay, 0..1 */
// blood echoes: earned by killing, all lost on death and left as a drop where you died (one drop only: dying again first loses it for good)
#define ECHO_RAT   25
#define ECHO_CROW  35
#define ECHO_YHARN 53
#define ECHO_GAS   4500      // boss_echo
static int g_echoes = 0, g_echo_gain = 0; static float g_echo_gain_t = 0.0f;
typedef struct { int active, amt; char map[40]; float x, y, z; } EchoDrop;
static EchoDrop g_drop;
static int echo_value(int type) { switch (type) { case 19: return 5000; case 1: return ECHO_RAT; case 2: return ECHO_CROW; case 4: return ECHO_GAS; case 5: return 150; case 6: return 40; case 7: return 250; case 8: case 9: return 65; case 10: return 95; case 11: return 70; case 12: case 13: case 14: return 60; case 15: return 220; case 16: return 200; case 17: return 90; default: return ECHO_YHARN; } }      // 5 werewolf, 6 rabid dog, 7 troll, 8-11 the other Yharnamites
static void echo_matrix(float *m, float t) {            // the dropped echoes: a bigger, slower red gem
    Pickup p; memset(&p, 0, sizeof p); p.x = g_drop.x; p.y = g_drop.y; p.z = g_drop.z + 0.25f;
    gem_matrix(m, &p, t * 0.7f);
    m[0] *= 1.9f; m[1] *= 1.9f; m[4] *= 1.9f; m[5] *= 1.9f; m[10] *= 1.9f;
}
static float tsec_hud = 0.0f;
#ifndef SEG_PAD_BYTES
#define SEG_PAD_BYTES 6000      /* seg_pad: size of the padding below; change it when vita-elf-create says 'segment 1 overlaps' */
#endif
__attribute__((used)) static const char g_seg_pad_[SEG_PAD_BYTES] = { 1 };      // padding: nudges the code/rodata segment off a boundary that makes vita-elf-create fail ("segment 1 overlaps")
typedef struct { char map[40]; float x, y, z; int n; } WmEnt;      // tombstone menu: one entry per lantern in the linked maps
static WmEnt g_wm[160]; static int g_wm_n = 0, g_wm_sel = 0, g_wm_open = 0;
static const char *wm_nice(const char *m) {      /* lamp_names: what the lantern list calls each map */
    if (!strcasecmp(m, "gascoignearena")) return "Tomb of Oedon";
    if (!strcasecmp(m, "clericbeastarena")) return "Great Bridge";
    if (!strcasecmp(m, "gilbert")) return "Central Yharnam";
    if (strstr(m, "firstfloorsickroom")) return "1st Floor Sickroom";
    if (!strcasecmp(m, "ic_sickroom2")) return "The Other Sickroom";
    if (strstr(m, "deepsewers")) return "Deep Sewers";
    if (!strcasecmp(m, "greatbonfire")) return "Great Bonfire";
    if (!strcasecmp(m, "ge_bossarena")) return "Gilbert Estate";
    if (!strcasecmp(m, "romarena")) return "Forbidden Woods Crater"; if (!strcasecmp(m, "moonarena")) return "Moonlit Water"; if (!strcasecmp(m, "romlake")) return "Moonside Lake";
    if (!strcasecmp(m, "oedonchapel")) return "Oedon Chapel";      /* cathedral_ward: the first room of the Cathedral Ward */
    return NULL;
}
static const float DREAM_STONES[2][2] = { { -26.81f, -21.41f }, { -0.33f, -7.29f } };
// boss_rush: the mode messenger (the last note messenger of the Dream: talk to him; ux0:data/bbpsx/modes_messenger.txt = "x y z yaw" puts him somewhere else) opens a small menu of game modes. Boss rush: the Dream's other tombstone takes you to the next boss arena
static int g_wm_mode = 0; static const char *g_md_txt[2]; static int g_rush = 0, g_rush_i = 0, g_rush_heal = 0, g_md_slot = -1; static float g_rush_ask = 0.0f, g_rush_clr = -1.0f, g_rush_time = 0.0f;
static int g_gb_dead;      // (defined with the Gilbert code)
static int g_rs[8];      // boss_rush: the story flags as they were when the run began (gas, cb, gb, gh dead; their redo flags): the run puts them back at the end, and the night does not deepen while it lasts
static void rush_snap(void) { g_rs[0] = g_gas_dead; g_rs[1] = g_cb_dead; g_rs[2] = g_gb_dead; g_rs[3] = g_gh_dead; g_rs[4] = g_gas_redo; g_rs[5] = g_cb_redo; g_rs[6] = g_gb_redo; g_rs[7] = g_gh_redo; }
static int g_hfire; static int g_nhf = -1;      /* (the burning-house latch, defined with the Dream code) */
static void rush_unsnap(void) { g_hfire = 0; g_nhf = -1; g_gas_dead = g_rs[0]; g_cb_dead = g_rs[1]; g_gb_dead = g_rs[2]; g_gh_dead = g_rs[3]; g_gas_redo = g_rs[4]; g_cb_redo = g_rs[5]; g_gb_redo = g_rs[6]; g_gh_redo = g_rs[7]; }
static int gas_night(void) { return g_rush ? g_rs[0] : g_gas_dead; }      // is the night deep (Gascoigne fell for real)?
static const char *const RUSH_MAPS[5] = { "clericbeastarena", "gascoignearena", "ge_bossarena", "romlake", "romarena" };      // (the fourth fight: Rom in her lake, the fifth the Amygdala at Byrgenwerth; the sixth is Gehrman, in the Dream itself: no map to load)      // BP_GravestoneLevelLoader3 / _2 in MP_HuntersDream
static int g_prompt_x = 0;      /* 1 = a pickup / echo drop is in reach (press X) */
static int g_prompt = 0;        /* 1 = something to interact with is in reach (door / ladder) */
static void hud_rect(float x, float y, float w, float h, float r, float g, float b, float a) {
    float v[8] = { x, y, x + w, y, x, y + h, x + w, y + h };
    glColor4f(r, g, b, a);
    glVertexPointer(2, GL_FLOAT, 0, v);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
