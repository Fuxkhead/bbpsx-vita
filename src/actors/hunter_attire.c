// actors/hunter_attire.c: loads attire.bin; hat adjustment
// ---- attire.bin ("BBA1", made by convert_attire.py): other body outfits (flag 16 + 20 + n) and hats (flag 16 + 40 + n)
static void maplog(const char *fmt, const char *a, const char *b);
// ---- hat_adjust: every hat from attire.bin can be shifted in game (System menu, HAT row); the numbers are saved in hat_off.txt
static float g_hat_off[3] = { 0.0f, 0.0f, 0.0f };      // metres: [0] forward (+) / back (-), [1] up, [2] to the right
static int g_hat_ax = 0; static float *g_hat_orig[10]; static uint32_t g_hat_v0[10], g_hat_n[10];
static uint32_t *g_hatb_v; static float *g_hatb_o; static uint32_t g_hatb_n; static int g_hatb_init;      // the Hunter's own hat: section 5 of hunter.bin
static void hat_base_init(void) {
    g_hatb_init = 1; if (!HUNT.ok || HUNT.nS <= 5 || !HUNT.sec[5].count) return;
    uint8_t *seen = calloc(HUNT.nV ? HUNT.nV : 1, 1); if (!seen) return;
    uint32_t n = 0; for (uint32_t k = 0; k < HUNT.sec[5].count; k++) { uint32_t v = HUNT.idx[HUNT.sec[5].start + k]; if (v < HUNT.nV && !seen[v]) { seen[v] = 1; n++; } }
    g_hatb_v = malloc((size_t)(n ? n : 1) * 4); g_hatb_o = malloc((size_t)(n ? n : 1) * 12);
    if (g_hatb_v && g_hatb_o) { uint32_t q = 0; for (uint32_t v = 0; v < HUNT.nV && q < n; v++) if (seen[v]) { g_hatb_v[q] = v; memcpy(&g_hatb_o[q * 3], &HUNT.rest[(size_t)v * 5], 12); q++; } g_hatb_n = q; }
    free(seen); { char t[80]; snprintf(t, sizeof t, "hat_adjust: the Hunter's own hat has %u vertices", g_hatb_n); maplog("%s%s", t, ""); }
}
static void hat_apply(void) {      // rest pose of each hat = as converted + the offset (the file's forward is -y in the model, its right is -x)
    if (!g_hatb_init) hat_base_init();
    for (uint32_t q = 0; q < g_hatb_n; q++) { float *r = &HUNT.rest[(size_t)g_hatb_v[q] * 5]; const float *o = &g_hatb_o[q * 3]; r[0] = o[0] - g_hat_off[2]; r[1] = o[1] - g_hat_off[0]; r[2] = o[2] + g_hat_off[1]; }
    for (int k = 0; k < 10; k++) if (g_hat_orig[k] && g_hat_n[k] && g_hat_v0[k] + g_hat_n[k] <= HUNT.nV)
        for (uint32_t v = 0; v < g_hat_n[k]; v++) { float *r = &HUNT.rest[(size_t)(g_hat_v0[k] + v) * 5]; const float *o = &g_hat_orig[k][v * 3]; r[0] = o[0] - g_hat_off[2]; r[1] = o[1] - g_hat_off[0]; r[2] = o[2] + g_hat_off[1]; }
}
static void hat_cfg_load(void) { FILE *f = fopen("ux0:data/bbpsx/hat_off.txt", "r"); if (f) { float a, b, c; if (fscanf(f, "%f %f %f", &a, &b, &c) == 3) { g_hat_off[0] = a; g_hat_off[1] = b; g_hat_off[2] = c; } fclose(f); } }
static void hat_cfg_save(void) { FILE *f = fopen("ux0:data/bbpsx/hat_off.txt", "w"); if (f) { fprintf(f, "%.3f %.3f %.3f\n", g_hat_off[0], g_hat_off[1], g_hat_off[2]); fclose(f); } }
static void body_match_hat(void) {      // hat_match: the Hunter's own garb texture is shifted towards the hat's colour (only darkened)
    if (!g_hat_avg_ok || !g_body_px || !H.ok) return;
    double sm[3] = { 0, 0, 0 }; size_t cn = 0, n = (size_t)g_body_w * g_body_h; for (size_t m = 0; m < n; m++) { const uint8_t *q = g_body_px + m * 4; if (q[3] > 128) { sm[0] += q[0]; sm[1] += q[1]; sm[2] += q[2]; cn++; } }
    if (cn < 50) return; for (int c = 0; c < 3; c++) sm[c] /= (double)cn;
    float sc[3]; hat_match_scale(sm, sc); { char t_[160]; snprintf(t_, sizeof t_, "hat_match: own garb colour %.0f %.0f %.0f -> scale %.2f %.2f %.2f", sm[0], sm[1], sm[2], sc[0], sc[1], sc[2]); maplog("%s%s", t_, ""); }
    if (sc[0] > 0.999f && sc[1] > 0.999f && sc[2] > 0.999f) return;
    uint8_t *o = malloc(n * 4); if (!o) return; for (size_t m = 0; m < n; m++) { o[m * 4] = (uint8_t)(g_body_px[m * 4] * sc[0]); o[m * 4 + 1] = (uint8_t)(g_body_px[m * 4 + 1] * sc[1]); o[m * 4 + 2] = (uint8_t)(g_body_px[m * 4 + 2] * sc[2]); o[m * 4 + 3] = g_body_px[m * 4 + 3]; }
    tex_upload(H.tex[g_body_i], g_body_w, g_body_h, o); free(o);
}
static int hunter_add_attire(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(sz); if (!d || fread(d, 1, sz, f) != (size_t)sz) { fclose(f); free(d); return 0; } fclose(f);
    if (sz < 8 || memcmp(d, "BBA1", 4) != 0 || !H.ok) { free(d); return 0; }
    static const char *BN[7] = { "crowfeather", "doll", "foreign", "gas", "henryk", "unadorned", "yharnam" };
    static const char *HN[9] = { "blackhood", "crowfeather_h", "doll_h", "gas_h", "hunter_h", "merchant", "steepled", "rumpled", "tophat" };
    uint32_t n; memcpy(&n, d + 4, 4); size_t p = 8; int added = 0;
    { size_t p2 = 8; for (uint32_t w2 = 0; w2 < n && p2 + 36 <= (size_t)sz; w2++) {      // hat_match: measure the Hunter's hat texture
        char nm2[17]; memcpy(nm2, d + p2, 16); nm2[16] = 0; int k2 = d[p2 + 16]; uint32_t nT2, nS2, nV2, nI2; memcpy(&nT2, d + p2 + 20, 4); memcpy(&nS2, d + p2 + 24, 4); memcpy(&nV2, d + p2 + 28, 4); memcpy(&nI2, d + p2 + 32, 4); p2 += 36;
        size_t tp = p2; double sm[3] = { 0, 0, 0 }; size_t cn = 0; int hh = k2 != 0 && !strcmp(nm2, "hunter_h");
        for (uint32_t t = 0; t < nT2; t++) { uint8_t l = d[tp++]; tp += l; uint16_t tw, th; memcpy(&tw, d + tp, 2); memcpy(&th, d + tp + 2, 2); tp += 4; if (hh) for (size_t m = 0; m < (size_t)tw * th; m++) { const uint8_t *q = d + tp + m * 4; if (q[3] > 128) { sm[0] += q[0]; sm[1] += q[1]; sm[2] += q[2]; cn++; } } tp += (size_t)tw * th * 4; }
        p2 = tp + 12 * (size_t)nS2 + 24 * (size_t)nV2 + 2 * (size_t)nI2; if (p2 > (size_t)sz) break;
        if (hh && cn > 50) { for (int c = 0; c < 3; c++) g_hat_avg[c] = (float)(sm[c] / cn); g_hat_avg_ok = 1; { char t_[100]; snprintf(t_, sizeof t_, "hat_match: hat colour %.0f %.0f %.0f", g_hat_avg[0], g_hat_avg[1], g_hat_avg[2]); maplog("%s%s", t_, ""); } }
    } }
    for (uint32_t w = 0; w < n && p + 36 <= (size_t)sz; w++) {
        char name[17]; memcpy(name, d + p, 16); name[16] = 0; int kind = d[p + 16];
        uint32_t nT, nS, nV, nI; memcpy(&nT, d + p + 20, 4); memcpy(&nS, d + p + 24, 4); memcpy(&nV, d + p + 28, 4); memcpy(&nI, d + p + 32, 4); p += 36;
        size_t texp = p;
        for (uint32_t t = 0; t < nT; t++) { uint8_t l = d[p++]; p += l; uint16_t tw, th; memcpy(&tw, d + p, 2); memcpy(&th, d + p + 2, 2); p += 4 + (size_t)tw * th * 4; }
        size_t secp = p, vp = secp + 12 * (size_t)nS, ip = vp + 24 * (size_t)nV; p = ip + 2 * (size_t)nI;
        if (p > (size_t)sz) break;
        int opt = -1; if (kind == 0) { for (int k = 0; k < 7; k++) if (!strcmp(BN[k], name)) opt = k + 1; } else { for (int k = 0; k < 9; k++) if (!strcmp(HN[k], name)) opt = k + 1; }
        if (opt < 0 || H.nV + nV > 65535) continue;
        int gid = (kind ? 40 : 20) + opt;
        uint32_t t0 = H.nT, s0 = H.nS, v0 = H.nV, i0 = H.nI;
        H.tex = realloc(H.tex, (size_t)(H.nT + nT) * sizeof(GLuint)); glGenTextures(nT, H.tex + t0);
        float gsc_[3] = { 1, 1, 1 };
        if (kind == 0 && g_hat_avg_ok && !strcmp(name, "foreign")) { double gs_[3] = { 0, 0, 0 }; size_t gc_ = 0; size_t q0 = texp; for (uint32_t t = 0; t < nT; t++) { uint8_t l = d[q0++]; q0 += l; uint16_t tw, th; memcpy(&tw, d + q0, 2); memcpy(&th, d + q0 + 2, 2); q0 += 4; for (size_t m = 0; m < (size_t)tw * th; m++) { const uint8_t *qq = d + q0 + m * 4; if (qq[3] > 128) { gs_[0] += qq[0]; gs_[1] += qq[1]; gs_[2] += qq[2]; gc_++; } } q0 += (size_t)tw * th * 4; }
            if (gc_ > 50) { for (int c = 0; c < 3; c++) gs_[c] /= (double)gc_; hat_match_scale(gs_, gsc_); { char t_[160]; snprintf(t_, sizeof t_, "hat_match: %s colour %.0f %.0f %.0f -> scale %.2f %.2f %.2f", name, gs_[0], gs_[1], gs_[2], gsc_[0], gsc_[1], gsc_[2]); maplog("%s%s", t_, ""); } } }
        { size_t q = texp; for (uint32_t t = 0; t < nT; t++) { uint8_t l = d[q++]; q += l; uint16_t tw, th; memcpy(&tw, d + q, 2); memcpy(&th, d + q + 2, 2); q += 4; { const uint8_t *src_ = d + q; uint8_t *dk_ = NULL;
              float k_ = dark_factor(name), kc_[3] = { 1, 1, 1 };
              if (kind == 0 && g_hat_avg_ok && !strcmp(name, "foreign")) { kc_[0] = gsc_[0]; kc_[1] = gsc_[1]; kc_[2] = gsc_[2]; }      // hat_match: the starting garb is pulled towards the hat's colour
              for (int c_ = 0; c_ < 3; c_++) kc_[c_] *= k_;
              if (kc_[0] < 0.999f || kc_[1] < 0.999f || kc_[2] < 0.999f) {      // dark_files / hat_match: this piece's texture scaled per channel
                  dk_ = malloc((size_t)tw * th * 4); if (dk_) { for (size_t m_ = 0; m_ < (size_t)tw * th; m_++) { dk_[m_ * 4] = (uint8_t)(src_[m_ * 4] * kc_[0]); dk_[m_ * 4 + 1] = (uint8_t)(src_[m_ * 4 + 1] * kc_[1]); dk_[m_ * 4 + 2] = (uint8_t)(src_[m_ * 4 + 2] * kc_[2]); dk_[m_ * 4 + 3] = src_[m_ * 4 + 3]; } src_ = dk_; } }
              tex_upload(H.tex[t0 + t], tw, th, src_); free(dk_); }
              q += (size_t)tw * th * 4; } }
        H.sec = realloc(H.sec, (size_t)(H.nS + nS) * sizeof(HSection));
        for (uint32_t s_ = 0; s_ < nS; s_++) { uint32_t a_, b_; uint16_t t_; memcpy(&a_, d + secp + s_ * 12, 4); memcpy(&b_, d + secp + s_ * 12 + 4, 4); memcpy(&t_, d + secp + s_ * 12 + 8, 2);
            H.sec[s0 + s_].start = i0 + a_; H.sec[s0 + s_].count = b_; H.sec[s0 + s_].tex = (uint16_t)(t0 + t_); H.sec[s0 + s_].flag = (uint16_t)(16 + gid); }
        H.rest = realloc(H.rest, (size_t)(v0 + nV) * 5 * sizeof(float)); H.vb = realloc(H.vb, (size_t)(v0 + nV) * 4);
        for (uint32_t v = 0; v < nV; v++) { memcpy(H.rest + (size_t)(v0 + v) * 5, d + vp + (size_t)v * 24, 20); memcpy(H.vb + (size_t)(v0 + v) * 4, d + vp + (size_t)v * 24 + 20, 4); }
        H.idx = realloc(H.idx, (size_t)(i0 + nI) * 2);
        for (uint32_t k = 0; k < nI; k++) { uint16_t x; memcpy(&x, d + ip + k * 2, 2); H.idx[i0 + k] = (uint16_t)(x + v0); }
        if (kind != 0 && opt >= 0 && opt < 10) { free(g_hat_orig[opt]); g_hat_orig[opt] = malloc((size_t)nV * 3 * sizeof(float)); g_hat_v0[opt] = v0; g_hat_n[opt] = nV; if (g_hat_orig[opt]) for (uint32_t v = 0; v < nV; v++) memcpy(&g_hat_orig[opt][v * 3], &H.rest[(size_t)(v0 + v) * 5], 12); }      // hat_adjust
        H.nT += nT; H.nS += nS; H.nV += nV; H.nI += nI; g_att_has[kind ? 0 : 1][opt] = 1; added++;
    }
    free(d);
    if (CUR == &HUNT) { hat_cfg_load(); hat_apply(); }      // hat_adjust
    free(H.skinned); H.skinned = malloc((size_t)H.nV * 5 * sizeof(float)); memcpy(H.skinned, H.rest, (size_t)H.nV * 5 * sizeof(float));
    return added;
}
