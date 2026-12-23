// actors/messenger_gear.c: messenger hats and weapons
static void msg_hat_apply(void) {      // puts every messenger's hats where g_ht says (all messengers share the one model)
    Char *c = g_hat_ch; if (!c || !g_hat_o || c->nV == 0 || !c->rest) return; float dx = g_ht[0], dy = g_ht[1], dz = g_ht[2], sc = g_ht[3]; float ct = cosf(g_ht[4] * 0.0174533f), st = sinf(g_ht[4] * 0.0174533f), cr = cosf(g_ht[5] * 0.0174533f), sr = sinf(g_ht[5] * 0.0174533f);      // tilt: about the side-to-side axis; roll: about the front-to-back axis
    uint8_t *done = calloc(c->nV, 1); if (!done) return;
    for (uint32_t i = 0; i < c->nS; i++) {
        if (c->sec[i].flag < 10 || c->sec[i].flag > 14) continue;
        float cx = 0, cy = 0, lo = 1e9f; int n = 0;
        for (uint32_t k = 0; k < c->sec[i].count; k++) { uint16_t v = c->idx[c->sec[i].start + k]; if (v >= c->nV) continue; cx += g_hat_o[v * 5]; cy += g_hat_o[v * 5 + 1]; if (g_hat_o[v * 5 + 2] < lo) lo = g_hat_o[v * 5 + 2]; n++; }
        if (!n) continue; cx /= (float)n; cy /= (float)n;
        for (uint32_t k = 0; k < c->sec[i].count; k++) { uint16_t v = c->idx[c->sec[i].start + k]; if (v >= c->nV || done[v]) continue; done[v] = 1; const float *O = g_hat_o + (size_t)v * 5; float *P = c->rest + (size_t)v * 5;
            float u = (O[0] - cx) * sc, w = (O[1] - cy) * sc, z = (O[2] - lo) * sc;
            float u2 = u * ct + z * st, z2 = -u * st + z * ct; u = u2; z = z2;      // tilt (about the Y axis)
            float w2 = w * cr - z * sr, z3 = w * sr + z * cr; w = w2; z = z3;      // roll (about the X axis)
            P[0] = cx + u + dx * 0.01f; P[1] = cy + w + dy * 0.01f; P[2] = lo + z + (dz + (c->sec[i].flag == 12 ? 1.3f : 0.0f)) * 0.01f; }      // the top hat sits 1.3 cm higher than the others
    }
    free(done);
}
static void msg_weap_apply(void) {      // the weapons the gift messengers hold out, moved / turned about their own middle
    Char *c = g_hat_ch; if (!c || !g_hat_o || c->nV == 0 || !c->rest) return;
    uint8_t *done = calloc(c->nV, 1); if (!done) return;
    for (int w = 0; w < 4; w++) {
        const float *g = g_wt[w]; float sc = g[3], ct = cosf(g[4] * 0.0174533f), st = sinf(g[4] * 0.0174533f), cr = cosf(g[5] * 0.0174533f), sr = sinf(g[5] * 0.0174533f), cy_ = cosf(g[6] * 0.0174533f), sy_ = sinf(g[6] * 0.0174533f);
        float cx = 0, cy = 0, cz = 0; int n = 0;
        for (uint32_t i = 0; i < c->nS; i++) if (c->sec[i].flag == 5 + w) for (uint32_t k = 0; k < c->sec[i].count; k++) { uint16_t v = c->idx[c->sec[i].start + k]; if (v >= c->nV) continue; cx += g_hat_o[v * 5]; cy += g_hat_o[v * 5 + 1]; cz += g_hat_o[v * 5 + 2]; n++; }
        if (!n) continue; cx /= (float)n; cy /= (float)n; cz /= (float)n;
        for (uint32_t i = 0; i < c->nS; i++) if (c->sec[i].flag == 5 + w) for (uint32_t k = 0; k < c->sec[i].count; k++) { uint16_t v = c->idx[c->sec[i].start + k]; if (v >= c->nV || done[v]) continue; done[v] = 1; const float *O = g_hat_o + (size_t)v * 5; float *P = c->rest + (size_t)v * 5;
            float u = (O[0] - cx) * sc, y = (O[1] - cy) * sc, z = (O[2] - cz) * sc;
            float u2 = u * ct + z * st, z2 = -u * st + z * ct; u = u2; z = z2;
            float y2 = y * cr - z * sr, z3 = y * sr + z * cr; y = y2; z = z3;
            float u3 = u * cy_ - y * sy_, y3 = u * sy_ + y * cy_; u = u3; y = y3;
            P[0] = cx + u + g[0] * 0.01f; P[1] = cy + y + g[1] * 0.01f; P[2] = cz + z + g[2] * 0.01f; }
    }
    free(done);
}
static void msg_weap_save(void) { FILE *f = fopen("ux0:data/bbpsx/weap_tune.txt", "w"); if (f) { for (int w = 0; w < 4; w++) fprintf(f, "%.2f %.2f %.2f %.3f %.1f %.1f %.1f\n", g_wt[w][0], g_wt[w][1], g_wt[w][2], g_wt[w][3], g_wt[w][4], g_wt[w][5], g_wt[w][6]); fclose(f); } }
static void msg_hat_save(void) { FILE *f = fopen("ux0:data/bbpsx/hat_tune.txt", "w"); if (f) { fprintf(f, "%.2f %.2f %.2f %.3f %.1f %.1f\n", g_ht[0], g_ht[1], g_ht[2], g_ht[3], g_ht[4], g_ht[5]); fclose(f); } }
static void msg_hat_tune(void) {      // hat_tune.txt = "dx dy dz scale" (cm, cm, cm, size multiplier), read once when the game starts; it is also written by the in-game adjuster (SELECT in a messenger shop)
    FILE *f = fopen("ux0:data/bbpsx/hat_tune.txt", "r"); if (f) { float a_[6] = { 0.0f, 2.27f, -6.87f, 1.54f, -38.4f, 17.5f }; int r_ = fscanf(f, "%f %f %f %f %f %f", &a_[0], &a_[1], &a_[2], &a_[3], &a_[4], &a_[5]); if (r_ >= 4) for (int k = 0; k < 6; k++) g_ht[k] = a_[k]; fclose(f); }
    if (H.nV == 0 || !H.rest) return; g_hat_o = malloc((size_t)H.nV * 5 * sizeof(float)); if (!g_hat_o) return; memcpy(g_hat_o, H.rest, (size_t)H.nV * 5 * sizeof(float)); g_hat_ch = CUR;
    { FILE *wf = fopen("ux0:data/bbpsx/weap_tune.txt", "r"); if (wf) { float a_[4][7]; int ok_ = 1; for (int w = 0; w < 4 && ok_; w++) for (int k = 0; k < 7; k++) if (fscanf(wf, "%f", &a_[w][k]) != 1) { ok_ = 0; break; } if (ok_) memcpy(g_wt, a_, sizeof g_wt); fclose(wf); } }
    msg_hat_apply(); msg_weap_apply(); if (H.skinned) memcpy(H.skinned, H.rest, (size_t)H.nV * 5 * sizeof(float)); maplog("messenger hats tuned: %s%s", "hat_tune.txt", "");
}
