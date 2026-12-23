// actors/hunter_model.c: character model types; loads hunter.bin
// ------------------------------------------------------------------ the Hunter (hunter.bin, "BBH1" / "BBH2")
typedef struct { uint32_t start, count; uint16_t tex, flag; } HSection;     // flag 2 = the pistol (drawn only while firing)
typedef struct { char name[32]; float fps; uint32_t nf; float *m; int loop; float tx, ty; } HAnim;     // tx,ty: travel (m) relative to facing     // m: nf * (nB + nAt) * 12
typedef struct { char name[32]; float fps; uint32_t nf; float *m; int loop; } WAnim;   // weapon-skeleton animation: per frame blade matrix (12) + damage edge start/end (3+3)
typedef struct {
    int ok;
    uint32_t nV, nI, nB, nA, nAt, nS, nT;
    GLuint *tex;
    HSection *sec;
    float *rest;            // nV * 5  (x y z u v), rest pose
    uint8_t *vb;            // nV * 4  (bone0, bone1, w0, pad)
    uint16_t *idx;
    HAnim *anim;
    float *skinned;         // nV * 5, rebuilt every frame
    float scale;            // model size multiplier (0 = 1); applied when skinning
    float *pose;            // (nB + nAt) * 12, current blended pose
    float *tmp;
    float wa[3], wb[3]; int wbone;   // weapon blade ends (rest pose) and the bone that carries it
    int mw_show;      // messenger_weapons: bit k = the messenger's weapon mesh k (section flag 5 + k) is drawn
    int show_alt; int show_pistol; int wsec_i, wsec_lo, hide_w; int tipR, tipL;      // wsec_i = the weapon's mesh section, hide_w = skip drawing it (player only)
    WAnim *wanim; uint32_t nWA; int hand;   // transforming weapon: its own animations; hand = skin bone carrying it (-1: none)
    int wset; float wm[12], wds[3], wde[3]; // current weapon pose (set with weapon_sample)
    uint8_t *lmb, *lmf;      /* limb_map (the "LMB1" block at the end of a boss file): per bone, which limb it belongs to (0 body, 1 right arm, 2 left arm, 3 legs, 4+ a tail) and how far along that limb it sits (0..255); NULL = the file has none */
    uint8_t *limp; float limp_d;      /* limb_break: per vertex, how far (0..255 of limp_d metres) a broken limb hangs down; NULL = nothing broken */
} Char;
static Char HUNT;
static Char *CUR = &HUNT;          // the character the hunter_* helpers work on
#define H (*CUR)

static int hunter_anim_find(const char *name) {
    for (uint32_t i = 0; i < H.nA; i++) if (!strcmp(H.anim[i].name, name)) return (int)i;
    return -1;
}

// case-insensitive "contains"
static int ci_has(const char *hay, const char *sub) {
    size_t n = strlen(sub);
    for (; *hay; hay++) { size_t i = 0; while (i < n && hay[i] && tolower((unsigned char)hay[i]) == tolower((unsigned char)sub[i])) i++; if (i == n) return 1; }
    return 0;
}
// the first animation whose name CONTAINS `sub` (ignoring case)
static int hunter_anim_has(const char *sub) {
    for (uint32_t i = 0; i < H.nA; i++) if (ci_has(H.anim[i].name, sub)) return (int)i;
    return -1;
}

// find the first animation whose name matches (ignoring case and any prefix up to the last underscore)
static int hunter_anim_pick(const char *a, const char *b) {
    for (uint32_t i = 0; i < H.nA; i++) {
        const char *n = H.anim[i].name;
        const char *u = strrchr(n, '_');                // "HunterDodge_RollFront" -> "RollFront"
        if (u) n = u + 1;
        if (!strcasecmp(n, a) || (b && !strcasecmp(n, b))) return (int)i;
    }
    return -1;
}

static float dark_factor(const char *name) {      // dark_files: ux0:data/bbpsx/dark_<name>.txt holds a brightness factor (0.5 = half as bright, 1.0 = as it came) for one garb / hat / the Hunter's own body texture; no file = unchanged
    char p_[96], n_[24]; size_t k_ = 0; for (; name[k_] && k_ < 23; k_++) n_[k_] = (char)tolower((unsigned char)name[k_]); n_[k_] = 0;
    snprintf(p_, sizeof p_, "ux0:data/bbpsx/dark_%s.txt", n_); FILE *f_ = fopen(p_, "r"); float v_ = !strcmp(n_, "hunter") ? 0.4f : 1.0f; if (f_) { float t_; if (fscanf(f_, "%f", &t_) == 1 && t_ > 0.05f && t_ <= 1.0f) v_ = t_; fclose(f_); }
    return v_;
}
static float g_hat_avg[3]; static int g_hat_avg_ok;      // hat_match: the average colour of the Hunter's hat texture (0..255), measured from attire.bin; garbs are shifted towards it
static uint8_t *g_body_px; static int g_body_w, g_body_h; static uint32_t g_body_i;      // hat_match: a copy of the Hunter's own garb texture so it can be re-uploaded once the hat colour is known
static void hat_match_scale(const double *garb, float *sc) {      // per-channel factor that moves the garb's average colour onto the hat's: only ever darkens (never above 1), never below 0.15
    for (int c = 0; c < 3; c++) { float v = garb[c] > 1.0 ? (float)(g_hat_avg[c] / garb[c]) : 1.0f; sc[c] = v > 1.0f ? 1.0f : (v < 0.15f ? 0.15f : v); }
}
static int g_anim_half;      /* anim_half: while set, load_hunter keeps every second frame of each animation (playback blends between frames, so it looks the same and takes half the memory). Used for the big boss models: with all of them loaded the Hunter's Dream ran out of memory and drew without its world */
static int load_hunter(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(sz);
    if (!d || fread(d, 1, sz, f) != (size_t)sz) { fclose(f); free(d); return 0; }
    fclose(f);
    if (sz < 32 || (memcmp(d, "BBH1", 4) != 0 && memcmp(d, "BBH2", 4) != 0)) { free(d); return 0; }
    int ver2 = d[3] == '2';
    size_t p = 4;
    memcpy(&H.nV, d + p, 28); p += 28;                  // nV nI nB nA nAt nS nT (7 x u32, in this order)
    H.tex = calloc(H.nT ? H.nT : 1, sizeof(GLuint));
    glGenTextures(H.nT, H.tex);
    for (uint32_t i = 0; i < H.nT; i++) {
        uint8_t l = d[p++]; p += l;
        uint16_t w, h; memcpy(&w, d + p, 2); memcpy(&h, d + p + 2, 2); p += 4;
        { const uint8_t *src_ = d + p; uint8_t *dk_ = NULL; float k_ = 1.0f; { char nm_[40]; size_t ln_ = l < 39 ? l : 39; memcpy(nm_, d + p - 4 - l, ln_); nm_[ln_] = 0; if (!strcasecmp(nm_, "T_HunterBody") && strstr(path, "hunter.bin")) k_ = dark_factor("hunter"); }
          if (k_ < 0.999f && (dk_ = malloc((size_t)w * h * 4))) { for (size_t m_ = 0; m_ < (size_t)w * h; m_++) { dk_[m_ * 4] = (uint8_t)(src_[m_ * 4] * k_); dk_[m_ * 4 + 1] = (uint8_t)(src_[m_ * 4 + 1] * k_); dk_[m_ * 4 + 2] = (uint8_t)(src_[m_ * 4 + 2] * k_); dk_[m_ * 4 + 3] = src_[m_ * 4 + 3]; } src_ = dk_; }
          { char nm2_[40]; size_t ln2_ = l < 39 ? l : 39; memcpy(nm2_, d + p - 4 - l, ln2_); nm2_[ln2_] = 0; if (!strcasecmp(nm2_, "T_HunterBody") && strstr(path, "hunter.bin")) { free(g_body_px); g_body_px = malloc((size_t)w * h * 4); if (g_body_px) { memcpy(g_body_px, src_, (size_t)w * h * 4); g_body_w = w; g_body_h = h; g_body_i = i; } } }
          tex_upload(H.tex[i], w, h, src_); free(dk_); }
        p += (size_t)w * h * 4;
    }
    H.sec = calloc(H.nS ? H.nS : 1, sizeof(HSection));
    for (uint32_t i = 0; i < H.nS; i++) {
        uint32_t a, b; uint16_t t;
        memcpy(&a, d + p, 4); memcpy(&b, d + p + 4, 4); memcpy(&t, d + p + 8, 2); p += 12;
        uint16_t fl; memcpy(&fl, d + p - 12 + 10, 2);
        H.sec[i].start = a; H.sec[i].count = b; H.sec[i].tex = t; H.sec[i].flag = fl;
    }
    H.rest = malloc((size_t)H.nV * 5 * sizeof(float));
    H.vb = malloc((size_t)H.nV * 4);
    for (uint32_t i = 0; i < H.nV; i++) {
        memcpy(&H.rest[i * 5], d + p, 20); memcpy(&H.vb[i * 4], d + p + 20, 4); p += 24;
    }
    H.idx = malloc((size_t)H.nI * 2); memcpy(H.idx, d + p, (size_t)H.nI * 2); p += (size_t)H.nI * 2;
    p += 16 * (size_t)H.nAt;                            // attachment names (fixed order: hand_r, hand_l, head, spine_2)
    H.anim = calloc(H.nA ? H.nA : 1, sizeof(HAnim));
    size_t per = (size_t)(H.nB + H.nAt) * 12;
    for (uint32_t i = 0; i < H.nA; i++) {
        memcpy(H.anim[i].name, d + p, 32); H.anim[i].name[31] = 0;
        memcpy(&H.anim[i].fps, d + p + 32, 4); memcpy(&H.anim[i].nf, d + p + 36, 4);
        if (ver2) { memcpy(&H.anim[i].tx, d + p + 40, 4); memcpy(&H.anim[i].ty, d + p + 44, 4); p += 48; } else { p += 40; }
        {   // one-shot animations hold their last frame instead of looping
            char low[32]; for (int c = 0; c < 32; c++) low[c] = (char)tolower((unsigned char)H.anim[i].name[c]);
            { char *tr = strstr(low, "troll"); while (tr) { tr[2] = '0'; tr = strstr(tr + 1, "troll"); } }      // "TrollAnim_Walk" contains "roll": it isn't a one-shot roll, keep it looping
            H.anim[i].loop = !(strstr(low, "attack") || strstr(low, "hurt") || strstr(low, "roll") || strstr(low, "dodge") || strstr(low, "quickstep") ||
                strstr(low, "stab") || strstr(low, "combo") || strstr(low, "hitreact") || strstr(low, "death") || strstr(low, "visceral") ||
                strstr(low, "counter") || strstr(low, "atk0") || strstr(low, "slam") || strstr(low, "clawflurry") || strstr(low, "whiplash") || strstr(low, "spinsweep") || strstr(low, "legstomp") || strstr(low, "armtear") || strstr(low, "arcanebeam") || strstr(low, "backhop") || strstr(low, "damage") || strstr(low, "pull"));      // lever_loop: Switch_SwitchPull plays once
        }
        if (g_anim_half && H.anim[i].nf >= 8 && H.anim[i].fps > 40.0f) {      /* (only animations stored at 60 frames a second: the Moon Presence's are already at 30) */
            uint32_t nf0 = H.anim[i].nf, nf1 = (nf0 - 1) / 2 + 1 + ((nf0 & 1) ? 0 : 1); const float *src_ = (const float *)(d + p);      /* every second frame, and always the last one */
            H.anim[i].m = malloc(per * nf1 * sizeof(float));
            for (uint32_t k_ = 0; k_ < nf1; k_++) { uint32_t s_ = k_ * 2; if (s_ > nf0 - 1) s_ = nf0 - 1; memcpy(H.anim[i].m + (size_t)k_ * per, (const uint8_t *)src_ + (size_t)s_ * per * sizeof(float), per * sizeof(float)); }
            H.anim[i].nf = nf1; H.anim[i].fps *= 0.5f; p += per * nf0 * sizeof(float);
        } else {
        H.anim[i].m = malloc(per * H.anim[i].nf * sizeof(float));
        memcpy(H.anim[i].m, d + p, per * H.anim[i].nf * sizeof(float)); p += per * H.anim[i].nf * sizeof(float);
        }
    }
    H.lmb = H.lmf = NULL;
    if (p + 8 <= (size_t)sz && memcmp(d + p, "LMB1", 4) == 0) {      /* limb_map */
        uint32_t n_; memcpy(&n_, d + p + 4, 4);
        if (n_ == H.nB && p + 8 + 2 * (size_t)n_ <= (size_t)sz) { H.lmb = malloc(n_ ? n_ : 1); H.lmf = malloc(n_ ? n_ : 1); if (H.lmb && H.lmf) { memcpy(H.lmb, d + p + 8, n_); memcpy(H.lmf, d + p + 8 + n_, n_); } else { H.lmb = H.lmf = NULL; } }
        p += 8 + 2 * (size_t)n_;
    }
    H.nWA = 0; H.wanim = NULL; H.hand = -1;
    for (uint32_t v = 0; v < H.nV; v++) if (H.vb[v * 4 + 3] == 1) { H.hand = H.vb[v * 4]; break; }
    if (p + 8 <= (size_t)sz && memcmp(d + p, "WPN1", 4) == 0) {           // trailing block: the weapon's own animations
        uint32_t n; memcpy(&n, d + p + 4, 4); p += 8;
        H.wanim = calloc(n ? n : 1, sizeof(WAnim));
        for (uint32_t i = 0; i < n; i++) {
            WAnim *w = &H.wanim[i];
            memcpy(w->name, d + p, 32); w->name[31] = 0; memcpy(&w->fps, d + p + 32, 4); memcpy(&w->nf, d + p + 36, 4); p += 40;
            w->m = malloc((size_t)w->nf * 18 * sizeof(float)); memcpy(w->m, d + p, (size_t)w->nf * 18 * sizeof(float)); p += (size_t)w->nf * 18 * sizeof(float);
            { char low[32]; for (int c = 0; c < 32; c++) low[c] = (char)tolower((unsigned char)w->name[c]); w->loop = strstr(low, "idle") != NULL; }
        }
        H.nWA = n;
    }
    free(d);
    H.skinned = malloc((size_t)H.nV * 5 * sizeof(float));
    memcpy(H.skinned, H.rest, (size_t)H.nV * 5 * sizeof(float));
    H.pose = malloc(per * sizeof(float));
    H.tmp = malloc(per * sizeof(float));
    H.wbone = -1;
    if (H.nS >= 2) {                                   // the weapon is the last section: find its two far ends (blade tip / pommel)
        uint32_t wi = H.nS - 1; while (wi > 0 && (H.sec[wi].flag == 2 || H.sec[wi].flag == 3 || (H.sec[wi].flag >= 10 && H.sec[wi].flag <= 14))) wi--;          // skip the pistol section
        const HSection *ws = &H.sec[wi];
        float c[3] = { 0, 0, 0 }; uint32_t n = ws->count;
        for (uint32_t i = 0; i < n; i++) { const float *r = &H.rest[H.idx[ws->start + i] * 5]; c[0] += r[0]; c[1] += r[1]; c[2] += r[2]; }
        if (n) { c[0] /= n; c[1] /= n; c[2] /= n; }
        float best = -1; uint32_t i0 = 0;
        for (uint32_t i = 0; i < n; i++) { const float *r = &H.rest[H.idx[ws->start + i] * 5]; float d = (r[0]-c[0])*(r[0]-c[0]) + (r[1]-c[1])*(r[1]-c[1]) + (r[2]-c[2])*(r[2]-c[2]); if (d > best) { best = d; i0 = i; } }
        const float *p0 = &H.rest[H.idx[ws->start + i0] * 5]; best = -1; uint32_t i1 = i0;
        for (uint32_t i = 0; i < n; i++) { const float *r = &H.rest[H.idx[ws->start + i] * 5]; float d = (r[0]-p0[0])*(r[0]-p0[0]) + (r[1]-p0[1])*(r[1]-p0[1]) + (r[2]-p0[2])*(r[2]-p0[2]); if (d > best) { best = d; i1 = i; } }
        memcpy(H.wa, p0, 12); memcpy(H.wb, &H.rest[H.idx[ws->start + i1] * 5], 12);
        if (n) H.wbone = H.vb[H.idx[ws->start] * 4];
        H.wsec_i = (int)wi; H.wsec_lo = (int)wi;
        for (int k = (int)wi - 1; k >= 0 && k >= (int)wi - 4; k--) {                  // the cleaver's other mesh parts (handle...): rigid on the same hand bone, right before the blade section
            const HSection *hs = &H.sec[k]; int rigid = hs->count > 0 && hs->flag == 0;
            for (uint32_t q = 0; rigid && q < hs->count; q++) { const uint8_t *b = &H.vb[H.idx[hs->start + q] * 4]; if (b[0] != H.wbone || b[1] != H.wbone || b[2] != 255) rigid = 0; }
            if (!rigid) break; H.wsec_lo = k;
        }
    }
    H.ok = H.nA > 0 && H.nV > 0;
    return H.ok;
}

