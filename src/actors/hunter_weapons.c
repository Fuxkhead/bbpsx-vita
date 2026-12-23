// actors/hunter_weapons.c: loads weapons.bin; moving weapon parts
// ---- extra weapon meshes (weapons.bin, "BBW1", made by convert_weapons.py): appended to the Hunter as sections with flag 16 + weapon id, glued to hand_r / hand_l
static WAnim *g_cl_wa; static uint32_t g_cl_n; static WAnim *g_xa[NWPN]; static uint32_t g_xn[NWPN];      // g_xa[weapon id]: its own transform animations (weapons.bin); the cleaver's live in hunter.bin
#define g_spr_n g_xn[2]
#define g_spr_wa g_xa[2]
      // transform animation sets: cleaver (hunter.bin), blood spear (weapons.bin)
static int wpn_r_xform(void) { int w = wpn_r(); return w == 0 || (w > 1 && w < NWPN && g_xn[w] > 0); }      // the axe does not transform: SQUARE just grips it with two hands
typedef struct { char name[32]; float fps; uint32_t nf; float *p; } VAnim;      // baked vertex animation (the cane's whip form): nf frames of nV x 3 floats
static VAnim g_va[4]; static int g_nva, g_va_tr = -1, g_va_id = -1; static uint32_t g_cv0, g_cnv;
static int g_cane_open = 0;       // the cane is shown in its second form (changes half way through its transform)
static int g_pistol_ext = 0;      // weapons.bin carries the pistol (tiltable): the one inside hunter.bin stays hidden
static int g_ml_t_have;      /* moonlight_sword: weapons.bin carries the second form */
static int g_axe2h = 0;           // the Hunter's Axe is held in both hands (the left-hand weapon is put away)
static uint32_t g_ax_v0, g_ax_nv; static float *g_ax_rest0, g_ax_axis[3], g_ax_cur = 0.0f, g_ax_k = 1.0f, g_ax_off = 0.0f; static int g_ax_ready = 0;
static int g_hide_wpn;      // ladder_hide: set while he climbs: both hands are busy, so the weapons are put away
static int wsec_vis(int w) {      // is the weapon (or attire piece) with this id drawn right now?
    if (CUR != &HUNT) return (w == 4 || w == 6) && CUR->show_pistol;      // eil_bom: Eileen's Blades of Mercy are drawn while she fights (npc_buss: and Henryk's blunderbuss, the Hunter's own mesh, in his left hand)
    if (w == 13) return !g_hide_wpn && wpn_r() == 11 && g_toni_t > 0.0f;      // toni_fx: the Tonitrus' lightning cards
    if (g_hide_wpn && w < 20) return 0;
    if (g_axe2h && w != 1 && w < 20 && w == wpn_l()) return 0;       // two-handed axe: the other hand is empty
    if (w >= 40) return g_att[0] == w - 40;                          // a hat from attire.bin
    if (w >= 20) return g_att[1] == w - 20;                          // a body outfit from attire.bin
    if (w == 12) return wpn_r() == 10 && g_cane_open;                // the threaded cane's open (whip) form
    if (w == 16) return wpn_r() == 15 && g_axe2h && g_ml_t_have;      /* moonlight_sword: gripped in both hands, the blade of light is out */
    if (w == 15 && wpn_r() == 15 && g_axe2h && g_ml_t_have) return 0;
    if (w == 10 && g_cane_open) return 0;
    if (w == wpn_r()) return 1;                                   // right-hand weapon (the Blades of Mercy carry the id on both blades)
    if (w == wpn_l()) return 1;                                   // left-hand weapon: always in the hand, like the pistol is
    return 0;
}
static int fopen_exists(const char *p) { FILE *f_ = fopen(p, "rb"); if (f_) { fclose(f_); return 1; } return 0; }
static int g_wadd_only = 0;      // 1: add just the Blades of Mercy meshes to the character CUR points at (Eileen), not to the Hunter; 2: just the blunderbuss (Henryk)
static int hunter_add_weapons(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(sz);
    if (!d || fread(d, 1, sz, f) != (size_t)sz) { fclose(f); free(d); return 0; }
    fclose(f);
    if (sz < 8 || memcmp(d, "BBW1", 4) != 0 || !H.ok) { free(d); return 0; }
    static const struct { const char *n; int id; } IDS[] = { { "pistol", 5 }, { "axe", 1 }, { "bloodspear", 2 }, { "bom_r", 4 }, { "bom_l", 4 }, { "blunderbuss", 6 }, { "dbshotgun", 7 }, { "flamesprayer", 8 }, { "torch", 9 }, { "cane", 10 }, { "cane_t", 12 }, { "tonitrus", 11 }, { "burial", 14 }, { "moonlight", 15 }, { "moonlight_t", 16 } };
    int hand_r = H.wbone, hand_l = -1;
    if (g_wadd_only) { if (H.nAt < 2) { free(d); return 0; } hand_r = H.nB; hand_l = H.nB + 1; }      // the two extra skin bones after the attire's own are hand_r and hand_l
    if (!g_wadd_only) for (uint32_t i = 0; i < H.nS; i++) if (H.sec[i].flag == 2 && H.sec[i].count) { hand_l = H.vb[H.idx[H.sec[i].start] * 4]; break; }
    if (hand_l < 0) hand_l = hand_r;
    if (hand_r < 0) { free(d); return 0; }
    float bnv_[2][12]; int bnv_ok = 0;      // eil_bind: Eileen has no hand SKIN bones, only the hand attachment matrices (a bone's world pose). The blades are in bind-pose space, so they are moved into each hand's own space first (inverse bind = inverse(attachment) * skin, read off the Hunter) and then follow the attachment directly.
    if (g_wadd_only && HUNT.ok && HUNT.nA > 0 && HUNT.anim[0].m && HUNT.nAt >= 2 && HUNT.wbone >= 0) {
        int hl_ = -1; for (uint32_t i = 0; i < HUNT.nS; i++) if (HUNT.sec[i].flag == 2 && HUNT.sec[i].count) { hl_ = HUNT.vb[HUNT.idx[HUNT.sec[i].start] * 4]; break; }
        if (hl_ < 0) hl_ = HUNT.wbone;
        const float *fr_ = HUNT.anim[0].m; int bn_[2] = { HUNT.wbone, hl_ };
        for (int sd_ = 0; sd_ < 2; sd_++) {
            const float *A = fr_ + (size_t)(HUNT.nB + sd_) * 12, *S = fr_ + (size_t)bn_[sd_] * 12;
            float a00 = A[0], a01 = A[1], a02 = A[2], a10 = A[4], a11 = A[5], a12 = A[6], a20 = A[8], a21 = A[9], a22 = A[10];
            float c00 = a11 * a22 - a12 * a21, c01 = a02 * a21 - a01 * a22, c02 = a01 * a12 - a02 * a11;
            float c10 = a12 * a20 - a10 * a22, c11 = a00 * a22 - a02 * a20, c12 = a02 * a10 - a00 * a12;
            float c20 = a10 * a21 - a11 * a20, c21 = a01 * a20 - a00 * a21, c22 = a00 * a11 - a01 * a10;
            float det = a00 * c00 + a01 * c10 + a02 * c20; if (fabsf(det) < 1e-9f) { bnv_ok = 0; break; }
            float id = 1.0f / det, R[9] = { c00 * id, c01 * id, c02 * id, c10 * id, c11 * id, c12 * id, c20 * id, c21 * id, c22 * id };      // inverse of the 3x3 part
            float t0 = -(R[0] * A[3] + R[1] * A[7] + R[2] * A[11]), t1 = -(R[3] * A[3] + R[4] * A[7] + R[5] * A[11]), t2 = -(R[6] * A[3] + R[7] * A[7] + R[8] * A[11]);      // inverse translation
            float *O = bnv_[sd_];      // O = inverse(A) * S
            for (int r_ = 0; r_ < 3; r_++) { for (int c_ = 0; c_ < 3; c_++) O[r_ * 4 + c_] = R[r_ * 3] * S[c_] + R[r_ * 3 + 1] * S[4 + c_] + R[r_ * 3 + 2] * S[8 + c_]; O[r_ * 4 + 3] = R[r_ * 3] * S[3] + R[r_ * 3 + 1] * S[7] + R[r_ * 3 + 2] * S[11] + (r_ == 0 ? t0 : (r_ == 1 ? t1 : t2)); }
            bnv_ok = 1;
        }
        { char t_[120]; snprintf(t_, sizeof t_, "eileen: blade bind fix %s (hunter bones %d / %d)", bnv_ok ? "on" : "off", HUNT.wbone, hl_); maplog("%s%s", t_, ""); }
    }
    uint32_t n; memcpy(&n, d + 4, 4); size_t p = 8; int added = 0; if (!g_wadd_only) { g_cl_wa = H.wanim; g_cl_n = H.nWA; }
    for (uint32_t w = 0; w < n && p + 36 <= (size_t)sz; w++) {
        char name[17]; memcpy(name, d + p, 16); name[16] = 0; int side = d[p + 16];
        uint32_t nT, nS, nV, nI; memcpy(&nT, d + p + 20, 4); memcpy(&nS, d + p + 24, 4); memcpy(&nV, d + p + 28, 4); memcpy(&nI, d + p + 32, 4); p += 36;
        size_t texp = p;
        for (uint32_t t = 0; t < nT; t++) { uint8_t l = d[p++]; p += l; uint16_t tw, th; memcpy(&tw, d + p, 2); memcpy(&th, d + p + 2, 2); p += 4 + (size_t)tw * th * 4; }
        size_t secp = p, vp = secp + 12 * (size_t)nS, ip = vp + 20 * (size_t)nV; p = ip + 2 * (size_t)nI;
        if (p > (size_t)sz) break;
        int gid = -1; for (unsigned k = 0; k < sizeof IDS / sizeof *IDS; k++) if (!strcmp(IDS[k].n, name)) gid = IDS[k].id;
        if (gid < 0 || H.nV + nV > 65535 || (g_wadd_only == 1 && gid != 4) || (g_wadd_only == 2 && gid != 6)) continue;
        if (gid == 15 && !g_wadd_only) g_ml_have = 1;
        if (gid == 16 && !g_wadd_only) g_ml_t_have = 1;
        uint32_t t0 = H.nT, s0 = H.nS, v0 = H.nV, i0 = H.nI; int share_ = -1;
        { static int bomt_ = -1; if (!g_wadd_only) bomt_ = -1; else if (g_wadd_only == 1 && nT == 1) { if (bomt_ >= 0) share_ = bomt_; else bomt_ = (int)t0; } }      // eil_bom: the second blade reuses the first one's texture
        if (share_ < 0) { H.tex = realloc(H.tex, (size_t)(H.nT + nT) * sizeof(GLuint)); glGenTextures(nT, H.tex + t0); }
        if (share_ < 0) { size_t q = texp; for (uint32_t t = 0; t < nT; t++) { uint8_t l = d[q++]; q += l; uint16_t tw, th; memcpy(&tw, d + q, 2); memcpy(&th, d + q + 2, 2); q += 4; tex_upload(H.tex[t0 + t], tw, th, d + q); q += (size_t)tw * th * 4; } }
        H.sec = realloc(H.sec, (size_t)(H.nS + nS) * sizeof(HSection));
        for (uint32_t s_ = 0; s_ < nS; s_++) { uint32_t a_, b_; uint16_t t_; memcpy(&a_, d + secp + s_ * 12, 4); memcpy(&b_, d + secp + s_ * 12 + 4, 4); memcpy(&t_, d + secp + s_ * 12 + 8, 2);
            H.sec[s0 + s_].start = i0 + a_; H.sec[s0 + s_].count = b_; H.sec[s0 + s_].tex = (uint16_t)(share_ >= 0 ? share_ : t0 + t_); H.sec[s0 + s_].flag = (uint16_t)(16 + gid); }
        if (gid == 11) {      // toni_fx: the Tonitrus file carries flat lightning cards (other materials than the mace's own texture). They are only part of the charged mace: they get their own id (13), drawn only while it is charged
            int mt_ = -1; { size_t q_ = texp; for (uint32_t t = 0; t < nT; t++) { uint8_t l = d[q_++]; if (l == 10 && !strncasecmp((const char *)d + q_, "t_tonitrus", 10)) mt_ = (int)t; q_ += l; uint16_t tw, th; memcpy(&tw, d + q_, 2); memcpy(&th, d + q_ + 2, 2); q_ += 4 + (size_t)tw * th * 4; } }
            if (mt_ >= 0) for (uint32_t s_ = 0; s_ < nS; s_++) { uint16_t t_; memcpy(&t_, d + secp + s_ * 12 + 8, 2); if ((int)t_ != mt_) H.sec[s0 + s_].flag = 16 + 13; }
        }
        H.rest = realloc(H.rest, (size_t)(v0 + nV) * 5 * sizeof(float)); memcpy(H.rest + (size_t)v0 * 5, d + vp, (size_t)nV * 20);
        if (gid == 11 && nV > 8) {      // toni_low: the Tonitrus sat too high in the hand. Slide it down its own handle (away from the heavy head) by toni_off.txt metres (default 0.15; negative = higher)
            float *P_ = H.rest + (size_t)v0 * 5, cx_ = 0, cy_ = 0, cz_ = 0; for (uint32_t i = 0; i < nV; i++) { cx_ += P_[i * 5]; cy_ += P_[i * 5 + 1]; cz_ += P_[i * 5 + 2]; } cx_ /= nV; cy_ /= nV; cz_ /= nV;
            uint32_t ia_ = 0, ib_ = 0; float bd_ = -1.0f;
            for (uint32_t i = 0; i < nV; i++) { float dx = P_[i * 5] - cx_, dy = P_[i * 5 + 1] - cy_, dz = P_[i * 5 + 2] - cz_, dd = dx * dx + dy * dy + dz * dz; if (dd > bd_) { bd_ = dd; ia_ = i; } }
            bd_ = -1.0f; for (uint32_t i = 0; i < nV; i++) { float dx = P_[i * 5] - P_[ia_ * 5], dy = P_[i * 5 + 1] - P_[ia_ * 5 + 1], dz = P_[i * 5 + 2] - P_[ia_ * 5 + 2], dd = dx * dx + dy * dy + dz * dz; if (dd > bd_) { bd_ = dd; ib_ = i; } }
            float L_ = sqrtf(bd_);
            if (L_ > 0.1f) {
                float ax_[3] = { (P_[ib_ * 5] - P_[ia_ * 5]) / L_, (P_[ib_ * 5 + 1] - P_[ia_ * 5 + 1]) / L_, (P_[ib_ * 5 + 2] - P_[ia_ * 5 + 2]) / L_ };
                float lo_ = 1e9f, hi_ = -1e9f; for (uint32_t i = 0; i < nV; i++) { float t = (P_[i * 5] - cx_) * ax_[0] + (P_[i * 5 + 1] - cy_) * ax_[1] + (P_[i * 5 + 2] - cz_) * ax_[2]; if (t < lo_) lo_ = t; if (t > hi_) hi_ = t; }
                float rl_ = 0, rh_ = 0; int nl_ = 0, nh_ = 0;
                for (uint32_t i = 0; i < nV; i++) { float qx = P_[i * 5] - cx_, qy = P_[i * 5 + 1] - cy_, qz = P_[i * 5 + 2] - cz_, t = qx * ax_[0] + qy * ax_[1] + qz * ax_[2]; qx -= t * ax_[0]; qy -= t * ax_[1]; qz -= t * ax_[2]; float r = sqrtf(qx * qx + qy * qy + qz * qz);
                    if (t < lo_ + 0.25f * (hi_ - lo_)) { rl_ += r; nl_++; } else if (t > hi_ - 0.25f * (hi_ - lo_)) { rh_ += r; nh_++; } }
                float hs_ = (nl_ ? rl_ / nl_ : 0.0f) > (nh_ ? rh_ / nh_ : 0.0f) ? -1.0f : 1.0f;      // +1: the head is at the +axis end
                float off_ = 0.15f; { FILE *tf_ = fopen("ux0:data/bbpsx/toni_off.txt", "r"); if (tf_) { float v_; if (fscanf(tf_, "%f", &v_) == 1) off_ = v_; fclose(tf_); } }
                for (uint32_t i = 0; i < nV; i++) for (int c = 0; c < 3; c++) P_[i * 5 + c] -= hs_ * ax_[c] * off_;
            }
        }
        if (g_wadd_only && bnv_ok) { const float *M_ = bnv_[side ? 1 : 0]; for (uint32_t v = 0; v < nV; v++) { float *q_ = H.rest + (size_t)(v0 + v) * 5, x_ = q_[0], y_ = q_[1], z_ = q_[2]; q_[0] = M_[0] * x_ + M_[1] * y_ + M_[2] * z_ + M_[3]; q_[1] = M_[4] * x_ + M_[5] * y_ + M_[6] * z_ + M_[7]; q_[2] = M_[8] * x_ + M_[9] * y_ + M_[10] * z_ + M_[11]; } }      // eil_bind
        H.vb = realloc(H.vb, (size_t)(v0 + nV) * 4);
        for (uint32_t v = 0; v < nV; v++) { int b = side ? hand_l : hand_r; H.vb[(v0 + v) * 4] = (uint8_t)b; H.vb[(v0 + v) * 4 + 1] = (uint8_t)b; H.vb[(v0 + v) * 4 + 2] = 255; H.vb[(v0 + v) * 4 + 3] = 0; }
        H.idx = realloc(H.idx, (size_t)(i0 + nI) * 2);
        for (uint32_t k = 0; k < nI; k++) { uint16_t x; memcpy(&x, d + ip + k * 2, 2); H.idx[i0 + k] = (uint16_t)(x + v0); }
        for (uint32_t s_ = 0; s_ < nS; s_++) { uint16_t pad; memcpy(&pad, d + secp + s_ * 12 + 10, 2);
            if (pad == 1) for (uint32_t k = 0; k < H.sec[s0 + s_].count; k++) H.vb[H.idx[H.sec[s0 + s_].start + k] * 4 + 3] = 1; }      // the moving blade part of a transforming weapon
        if (gid == 12) { g_cv0 = v0; g_cnv = nV; }
        if (gid == 1) { g_ax_v0 = v0; g_ax_nv = nV; }
        H.nT += (share_ >= 0 ? 0 : nT); H.nS += nS; H.nV += nV; H.nI += nI; added++; if (gid == 5) g_pistol_ext = 1;
    }
    if (g_wadd_only) { free(d); free(H.skinned); H.skinned = malloc((size_t)H.nV * 5 * sizeof(float)); memcpy(H.skinned, H.rest, (size_t)H.nV * 5 * sizeof(float)); return added; }
    if (p + 8 <= (size_t)sz && memcmp(d + p, "WAN1", 4) == 0) {               // transform animations of weapons.bin weapons
        uint32_t ne; memcpy(&ne, d + p + 4, 4); p += 8;
        for (uint32_t e = 0; e < ne && p + 20 <= (size_t)sz; e++) {
            char nm[17]; memcpy(nm, d + p, 16); nm[16] = 0; uint32_t na; memcpy(&na, d + p + 16, 4); p += 20;
            WAnim *wa = calloc(na ? na : 1, sizeof(WAnim)); uint32_t ok = 0;
            for (uint32_t i = 0; i < na && p + 40 <= (size_t)sz; i++) {
                WAnim *w = &wa[ok]; memcpy(w->name, d + p, 32); w->name[31] = 0; memcpy(&w->fps, d + p + 32, 4); memcpy(&w->nf, d + p + 36, 4); p += 40;
                size_t bytes = (size_t)w->nf * 18 * sizeof(float); if (p + bytes > (size_t)sz) break;
                w->m = malloc(bytes); memcpy(w->m, d + p, bytes); p += bytes;
                { char low[32]; for (int c = 0; c < 32; c++) low[c] = (char)tolower((unsigned char)w->name[c]); w->loop = strstr(low, "idle") != NULL; }
                ok++;
            }
            int gx = -1; for (unsigned k = 0; k < sizeof IDS / sizeof *IDS; k++) if (!strcmp(IDS[k].n, nm)) gx = IDS[k].id;
            if (gx > 0 && gx < NWPN && ok) { g_xa[gx] = wa; g_xn[gx] = ok; } else free(wa);
        }
    }
    if (p + 8 <= (size_t)sz && memcmp(d + p, "VAN1", 4) == 0) {               // baked vertex animations (the cane's whip form)
        uint32_t ne; memcpy(&ne, d + p + 4, 4); p += 8;
        for (uint32_t e = 0; e < ne && p + 24 <= (size_t)sz; e++) {
            char nm[17]; memcpy(nm, d + p, 16); nm[16] = 0; uint32_t nv, na; memcpy(&nv, d + p + 16, 4); memcpy(&na, d + p + 20, 4); p += 24;
            for (uint32_t i = 0; i < na && p + 40 <= (size_t)sz; i++) {
                VAnim va; memset(&va, 0, sizeof va); memcpy(va.name, d + p, 32); va.name[31] = 0; memcpy(&va.fps, d + p + 32, 4); memcpy(&va.nf, d + p + 36, 4); p += 40;
                size_t bytes = (size_t)va.nf * nv * 12; if (p + bytes > (size_t)sz) break;
                if (!strcmp(nm, "cane_t") && nv == g_cnv && g_nva < 4) { va.p = malloc(bytes); memcpy(va.p, d + p, bytes); { char low[32]; for (int c = 0; c < 32; c++) low[c] = (char)tolower((unsigned char)va.name[c]); if (strstr(low, "transform")) g_va_tr = g_nva; else if (strstr(low, "idle")) g_va_id = g_nva; } g_va[g_nva++] = va; }
                p += bytes;
            }
        }
    }
    free(d);
    free(H.skinned); H.skinned = malloc((size_t)H.nV * 5 * sizeof(float)); memcpy(H.skinned, H.rest, (size_t)H.nV * 5 * sizeof(float));
    return added;
}
// the axe in both hands: it slides along its haft until the grip (which sits in the right hand) is in the left hand, the right hand takes the lower haft.
// ux0:data/bbpsx/axe_slide.txt  ("scale offset", in metres) tunes it without a rebuild
static void axe_slide(float dt) {
    if (!g_ax_nv || g_ax_nv < 8 || CUR != &HUNT) return;
    float *P = H.rest + (size_t)g_ax_v0 * 5; uint32_t n = g_ax_nv;
    if (!g_ax_ready) {
        g_ax_ready = 1; g_ax_rest0 = malloc((size_t)n * 3 * sizeof(float)); if (!g_ax_rest0) { g_ax_nv = 0; return; }
        for (uint32_t i = 0; i < n; i++) for (int c = 0; c < 3; c++) g_ax_rest0[i*3+c] = P[i*5+c];
        float cx = 0, cy = 0, cz = 0; for (uint32_t i = 0; i < n; i++) { cx += P[i*5]; cy += P[i*5+1]; cz += P[i*5+2]; } cx /= n; cy /= n; cz /= n;
        uint32_t ia = 0; float bd = -1; for (uint32_t i = 0; i < n; i++) { float d = (P[i*5]-cx)*(P[i*5]-cx) + (P[i*5+1]-cy)*(P[i*5+1]-cy) + (P[i*5+2]-cz)*(P[i*5+2]-cz); if (d > bd) { bd = d; ia = i; } }
        uint32_t ib = 0; bd = -1; for (uint32_t i = 0; i < n; i++) { float d = (P[i*5]-P[ia*5])*(P[i*5]-P[ia*5]) + (P[i*5+1]-P[ia*5+1])*(P[i*5+1]-P[ia*5+1]) + (P[i*5+2]-P[ia*5+2])*(P[i*5+2]-P[ia*5+2]); if (d > bd) { bd = d; ib = i; } }
        float L = sqrtf(bd); if (L < 0.1f) { g_ax_nv = 0; return; }
        for (int c = 0; c < 3; c++) g_ax_axis[c] = (P[ib*5+c] - P[ia*5+c]) / L;
        FILE *f = fopen("ux0:data/bbpsx/axe_slide.txt", "r"); if (f) { float k = 1.0f, o = 0.0f; if (fscanf(f, "%f %f", &k, &o) >= 1) { g_ax_k = k; g_ax_off = o; } fclose(f); }
    }
    float target = 0.0f;
    if (g_axe2h && H.nAt >= 2 && H.wbone >= 0) {
        const float *pr = H.pose + (size_t)(H.nB + 0) * 12, *pl = H.pose + (size_t)(H.nB + 1) * 12, *S = H.pose + (size_t)H.wbone * 12;
        float dx = pl[3] - pr[3], dy = pl[7] - pr[7], dz = pl[11] - pr[11];
        float rx = S[0]*dx + S[4]*dy + S[8]*dz, ry = S[1]*dx + S[5]*dy + S[9]*dz, rz = S[2]*dx + S[6]*dy + S[10]*dz;      // into the hand's rest space (transpose of the rotation)
        target = (rx * g_ax_axis[0] + ry * g_ax_axis[1] + rz * g_ax_axis[2]) * g_ax_k + g_ax_off;
        if (target > 0.8f) target = 0.8f; if (target < -0.8f) target = -0.8f;
    }
    float k = dt * 7.0f > 1.0f ? 1.0f : dt * 7.0f; g_ax_cur += (target - g_ax_cur) * k;
    for (uint32_t i = 0; i < n; i++) for (int c = 0; c < 3; c++) P[i*5+c] = g_ax_rest0[i*3+c] + g_ax_axis[c] * g_ax_cur;
}
// the cane's whip form without the baked in-between frames (they swung / spun it): a straight blend from the folded pose to the open pose.
// The open pose is first turned about the handle so that it points the same way as the folded cane (it came out spun round to point backwards).
static float *g_cend;
static void cane_vanim_blend(float k) {
    if (g_va_tr < 0 || g_va_tr >= g_nva || !g_va[g_va_tr].p || !g_cnv || g_cnv < 8) return;
    const VAnim *v = &g_va[g_va_tr]; const float *f0 = v->p, *f1 = v->p + (size_t)(v->nf - 1) * g_cnv * 3; uint32_t n = g_cnv;
    if (!g_cend) {
        g_cend = malloc((size_t)n * 3 * sizeof(float)); if (!g_cend) return;
        float cx = 0, cy = 0, cz = 0; for (uint32_t i = 0; i < n; i++) { cx += f1[i*3]; cy += f1[i*3+1]; cz += f1[i*3+2]; } cx /= n; cy /= n; cz /= n;
        uint32_t ia = 0; float bd = -1; for (uint32_t i = 0; i < n; i++) { float d = (f1[i*3]-cx)*(f1[i*3]-cx) + (f1[i*3+1]-cy)*(f1[i*3+1]-cy) + (f1[i*3+2]-cz)*(f1[i*3+2]-cz); if (d > bd) { bd = d; ia = i; } }
        uint32_t ib = 0; bd = -1; for (uint32_t i = 0; i < n; i++) { float d = (f1[i*3]-f1[ia*3])*(f1[i*3]-f1[ia*3]) + (f1[i*3+1]-f1[ia*3+1])*(f1[i*3+1]-f1[ia*3+1]) + (f1[i*3+2]-f1[ia*3+2])*(f1[i*3+2]-f1[ia*3+2]); if (d > bd) { bd = d; ib = i; } }
        float da = 0, db = 0; for (int c = 0; c < 3; c++) { da += (f0[ia*3+c]-f1[ia*3+c])*(f0[ia*3+c]-f1[ia*3+c]); db += (f0[ib*3+c]-f1[ib*3+c])*(f0[ib*3+c]-f1[ib*3+c]); }
        uint32_t ih = da <= db ? ia : ib, it = da <= db ? ib : ia;                      // the handle end is the one that barely moves
        float a1[3], a0[3], l1 = 0, l0 = 0; for (int c = 0; c < 3; c++) { a1[c] = f1[it*3+c] - f1[ih*3+c]; a0[c] = f0[it*3+c] - f0[ih*3+c]; l1 += a1[c]*a1[c]; l0 += a0[c]*a0[c]; }
        l1 = sqrtf(l1); l0 = sqrtf(l0); float R[9] = {1,0,0,0,1,0,0,0,1};
        if (l1 > 1e-4f && l0 > 1e-4f) {
            for (int c = 0; c < 3; c++) { a1[c] /= l1; a0[c] /= l0; }
            float kx = a1[1]*a0[2] - a1[2]*a0[1], ky = a1[2]*a0[0] - a1[0]*a0[2], kz = a1[0]*a0[1] - a1[1]*a0[0];
            float sn = sqrtf(kx*kx + ky*ky + kz*kz), cs = a1[0]*a0[0] + a1[1]*a0[1] + a1[2]*a0[2];
            if (sn < 1e-4f && cs < 0.0f) { kx = -a1[1]; ky = a1[0]; kz = 0.0f; sn = sqrtf(kx*kx + ky*ky); if (sn < 1e-4f) { kx = 1; ky = 0; kz = 0; sn = 1; } sn = 1.0f; float m = sqrtf(kx*kx + ky*ky + kz*kz); kx /= m; ky /= m; kz /= m; cs = -1.0f; sn = 0.0f; }
            else if (sn >= 1e-4f) { kx /= sn; ky /= sn; kz /= sn; }
            if (sn >= 1e-4f || cs < 0.0f) {                                           // Rodrigues: R = c I + s [k]x + (1-c) k k^T
                float t = 1.0f - cs;
                R[0] = cs + kx*kx*t; R[1] = kx*ky*t - kz*sn; R[2] = kx*kz*t + ky*sn;
                R[3] = ky*kx*t + kz*sn; R[4] = cs + ky*ky*t; R[5] = ky*kz*t - kx*sn;
                R[6] = kz*kx*t - ky*sn; R[7] = kz*ky*t + kx*sn; R[8] = cs + kz*kz*t;
            }
        }
        for (uint32_t i = 0; i < n; i++) {
            float d[3] = { f1[i*3] - f1[ih*3], f1[i*3+1] - f1[ih*3+1], f1[i*3+2] - f1[ih*3+2] };
            for (int r = 0; r < 3; r++) g_cend[i*3+r] = f0[ih*3+r] + R[r*3]*d[0] + R[r*3+1]*d[1] + R[r*3+2]*d[2];
        }
    }
    if (k < 0.0f) k = 0.0f; if (k > 1.0f) k = 1.0f; k = k * k * (3.0f - 2.0f * k);
    for (uint32_t i = 0; i < n; i++) for (int c = 0; c < 3; c++) H.rest[(size_t)(g_cv0 + i) * 5 + c] = f0[i * 3 + c] + (g_cend[i * 3 + c] - f0[i * 3 + c]) * k;
}
// procedural whip motion for the cane's open form: a wave runs from the handle to the tip, big while swinging, a slight sway otherwise
static void cane_whip_wave(float ph, float amp, float sway, float clk) {
    if (!g_cnv || g_cnv < 8) return;
    float *P = H.rest + (size_t)g_cv0 * 5; uint32_t n = g_cnv;
    // cane_grip_idx: pick the handle / tip vertices ONCE from the unperturbed poses (re-picking from the waved mesh swapped the ends mid-swing)
    static int ih_s = -1, it_s = -1; static float Ls = 0;
    if (ih_s < 0) {
        if (g_va_tr < 0 || g_va_tr >= g_nva || !g_va[g_va_tr].p) return;
        const float *f0 = g_va[g_va_tr].p, *f1 = g_va[g_va_tr].p + (size_t)(g_va[g_va_tr].nf - 1) * n * 3;
        float cx = 0, cy = 0, cz = 0; for (uint32_t i = 0; i < n; i++) { cx += f1[i*3]; cy += f1[i*3+1]; cz += f1[i*3+2]; } cx /= n; cy /= n; cz /= n;
        uint32_t ia = 0; float bd = -1; for (uint32_t i = 0; i < n; i++) { float d = (f1[i*3]-cx)*(f1[i*3]-cx) + (f1[i*3+1]-cy)*(f1[i*3+1]-cy) + (f1[i*3+2]-cz)*(f1[i*3+2]-cz); if (d > bd) { bd = d; ia = i; } }
        uint32_t ib = 0; bd = -1; for (uint32_t i = 0; i < n; i++) { float d = (f1[i*3]-f1[ia*3])*(f1[i*3]-f1[ia*3]) + (f1[i*3+1]-f1[ia*3+1])*(f1[i*3+1]-f1[ia*3+1]) + (f1[i*3+2]-f1[ia*3+2])*(f1[i*3+2]-f1[ia*3+2]); if (d > bd) { bd = d; ib = i; } }
        float da = 0, db = 0; for (int c = 0; c < 3; c++) { da += (f0[ia*3+c]-f1[ia*3+c])*(f0[ia*3+c]-f1[ia*3+c]); db += (f0[ib*3+c]-f1[ib*3+c])*(f0[ib*3+c]-f1[ib*3+c]); }
        ih_s = da <= db ? (int)ia : (int)ib; it_s = da <= db ? (int)ib : (int)ia; Ls = sqrtf(bd);
    }
    float L = Ls; if (L < 0.2f) return;
    uint32_t ih = (uint32_t)ih_s, it = (uint32_t)it_s;
    float hx = P[ih*5], hy = P[ih*5+1], hz = P[ih*5+2];
    float ux = (P[it*5]-hx)/L, uy = (P[it*5+1]-hy)/L, uz = (P[it*5+2]-hz)/L;
    float rx = 0, ry = 0, rz = 1; if (fabsf(uz) > 0.9f) { rx = 0; ry = 1; rz = 0; }
    float p1x = uy*rz - uz*ry, p1y = uz*rx - ux*rz, p1z = ux*ry - uy*rx; float pl = sqrtf(p1x*p1x + p1y*p1y + p1z*p1z); if (pl < 1e-4f) return; p1x /= pl; p1y /= pl; p1z /= pl;
    float p2x = uy*p1z - uz*p1y, p2y = uz*p1x - ux*p1z, p2z = ux*p1y - uy*p1x;
    float a = amp * L;
    for (uint32_t i = 0; i < n; i++) {
        float dx = P[i*5]-hx, dy = P[i*5+1]-hy, dz = P[i*5+2]-hz;
        float s = (dx*ux + dy*uy + dz*uz) / L; if (s < 0) s = 0; if (s > 1) s = 1;
        float gt = (s - 0.32f) / 0.68f; if (gt < 0) gt = 0; float w = gt * gt;   // cane_grip_pin: the handle / grip part stays rigid in the hand, only the cord beyond it whips
        float ph1 = ph * 6.2832f * 1.6f - s * 5.5f, sw = sway * L * w;
        float o1 = a * w * sinf(ph1) + sw * sinf(clk * 2.1f - s * 3.0f), o2 = 0.55f * a * w * cosf(ph1) + sw * 0.6f * cosf(clk * 1.7f - s * 2.5f);
        P[i*5] += p1x * o1 + p2x * o2; P[i*5+1] += p1y * o1 + p2y * o2; P[i*5+2] += p1z * o1 + p2z * o2;
    }
}
// the cane's whip form: put baked frame (t seconds into animation a) into the weapon's vertices (they ride rigidly on the hand bone)
static void cane_vanim_pose(int a, float t, int loop) {
    if (a < 0 || a >= g_nva || !g_va[a].p || !g_cnv) return;
    const VAnim *v = &g_va[a]; float fr = t * v->fps, fl = floorf(fr), k = fr - fl; uint32_t i0, i1;
    if (loop) { i0 = (uint32_t)((int)fl % (int)v->nf); if ((int)i0 < 0) i0 += v->nf; i1 = (i0 + 1) % v->nf; }
    else if (fr <= 0.0f) { i0 = i1 = 0; k = 0.0f; } else if (fr >= (float)(v->nf - 1)) { i0 = i1 = v->nf - 1; k = 0.0f; } else { i0 = (uint32_t)fl; i1 = i0 + 1; }
    const float *f0 = v->p + (size_t)i0 * g_cnv * 3, *f1 = v->p + (size_t)i1 * g_cnv * 3;
    for (uint32_t i = 0; i < g_cnv; i++) for (int c = 0; c < 3; c++) H.rest[(size_t)(g_cv0 + i) * 5 + c] = f0[i * 3 + c] + (f1[i * 3 + c] - f0[i * 3 + c]) * k;
}

