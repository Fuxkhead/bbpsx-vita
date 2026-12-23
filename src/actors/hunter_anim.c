// actors/hunter_anim.c: animation loading, sampling, blending
// ---- extra Hunter animations (hunter_anims.bin, "HAN1", made by convert_hanims.py): appended to the Hunter's own list
static int hunter_add_anims(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(sz); if (!d || fread(d, 1, sz, f) != (size_t)sz) { fclose(f); free(d); return 0; } fclose(f);
    if (sz < 8 || memcmp(d, "HAN1", 4) != 0 || !H.ok) { free(d); return 0; }
    uint32_t n; memcpy(&n, d + 4, 4); size_t p = 8, per = (size_t)(H.nB + H.nAt) * 12; int added = 0;
    for (uint32_t i = 0; i < n && p + 48 <= (size_t)sz; i++) {
        HAnim a; memset(&a, 0, sizeof a); memcpy(a.name, d + p, 32); a.name[31] = 0; memcpy(&a.fps, d + p + 32, 4); memcpy(&a.nf, d + p + 36, 4); memcpy(&a.tx, d + p + 40, 4); memcpy(&a.ty, d + p + 44, 4); p += 48;
        size_t bytes = per * a.nf * sizeof(float); if (p + bytes > (size_t)sz) break;
        a.m = malloc(bytes); memcpy(a.m, d + p, bytes); p += bytes;
        { char low[32]; for (int c = 0; c < 32; c++) low[c] = (char)tolower((unsigned char)a.name[c]); a.loop = strstr(low, "idle") || strstr(low, "loop") || strstr(low, "run") || strstr(low, "walk") || (strstr(low, "sprint") && !strstr(low, "attack")); }      /* sprint: the two-handed sprint must loop, not hold its last frame */
        H.anim = realloc(H.anim, (size_t)(H.nA + 1) * sizeof(HAnim)); H.anim[H.nA++] = a; added++;
    }
    free(d); return added;
}

// Samples animation `a` at time t (seconds, looping) into out (per floats).
static int g_drift_anim = -1;      // climbing loop: its baked-in vertical root drift is removed so the loop doesn't snap back every cycle
static void hunter_sample(int a, float t, float *out) {
    const HAnim *an = &H.anim[a];
    size_t per = (size_t)(H.nB + H.nAt) * 12;
    float fr = t * an->fps;
    float fl = floorf(fr);
    uint32_t i0, i1; float k = fr - fl;
    if (a == g_drift_anim && CUR == &HUNT) {            // the climb cycle's last frame repeats its first: loop over nf-1 frames
        float pf = (float)(an->nf - 1); fr = fmodf(fr, pf); if (fr < 0.0f) fr += pf;
        fl = floorf(fr); k = fr - fl; i0 = (uint32_t)fl; i1 = i0 + 1; if (i1 > an->nf - 1) i1 = an->nf - 1;
    } else if (an->loop) {
        i0 = (uint32_t)((int)fl % (int)an->nf); if ((int)i0 < 0) i0 += an->nf;
        i1 = (i0 + 1) % an->nf;
    } else {                                            // clamp: hold the first / last frame
        if (fr <= 0.0f) { i0 = i1 = 0; k = 0.0f; }
        else if (fr >= (float)(an->nf - 1)) { i0 = i1 = an->nf - 1; k = 0.0f; }
        else { i0 = (uint32_t)fl; i1 = i0 + 1; }
    }
    const float *m0 = an->m + i0 * per, *m1 = an->m + i1 * per;
    for (size_t i = 0; i < per; i++) out[i] = m0[i] + (m1[i] - m0[i]) * k;
    if (a == g_drift_anim && CUR == &HUNT) {
        uint32_t nb = H.nB + H.nAt; float s0 = 0, st = 0;
        for (uint32_t b = 0; b < nb; b++) { s0 += an->m[b * 12 + 11]; st += out[b * 12 + 11]; }
        float dz = (st - s0) / (float)nb;
        for (uint32_t b = 0; b < nb; b++) out[b * 12 + 11] -= dz;
    }
}
/* wlg_noturn: how far the grabbed animation itself has turned the body (the bone that turns most among the first three, against the idle pose), so the hold can turn you back by the same amount and you never visibly spin */
static float wlg_root_yaw(int an, float t) {
    static float *sc_ = NULL; static float idle_[3][9]; static int have_ = 0; static int idle_a = -2;
    int ia = hunter_anim_pick("IdleArmsCrossed", NULL); if (ia < 0) ia = hunter_anim_has("Idle"); if (ia < 0) ia = 0;
    if (!sc_) sc_ = (float *)malloc((size_t)(H.nB + H.nAt + 2) * 12 * sizeof(float)); if (!sc_) return 0.0f;
    if (!have_ || idle_a != ia) { hunter_sample(ia, 0.0f, sc_); for (int b = 0; b < 3 && b < (int)H.nB; b++) { const float *m = sc_ + (size_t)b * 12; idle_[b][0] = m[0]; idle_[b][1] = m[1]; idle_[b][2] = m[2]; idle_[b][3] = m[4]; idle_[b][4] = m[5]; idle_[b][5] = m[6]; idle_[b][6] = m[8]; idle_[b][7] = m[9]; idle_[b][8] = m[10]; } have_ = 1; idle_a = ia; }
    hunter_sample(an, t < 0.0f ? 0.0f : t, sc_);
    float best = 0.0f;
    for (int b = 0; b < 3 && b < (int)H.nB; b++) {
        const float *m = sc_ + (size_t)b * 12; const float *I = idle_[b];
        float D00 = m[0]*I[0] + m[1]*I[1] + m[2]*I[2], D10 = m[4]*I[0] + m[5]*I[1] + m[6]*I[2];      /* first column of R_anim * R_idle^T */
        float y = atan2f(D10, D00); if (fabsf(y) > fabsf(best)) best = y;
    }
    return g_lefty ? -best : best;
}

// pose = blend of current anim (tc) and previous anim (tp) with weight `blend` for the previous one.
static void hunter_pose(int ac, float tc, int ap, float tp, float blend) {
    hunter_sample(ac, tc, H.pose);
    if (ap >= 0 && blend > 0.0f) {
        hunter_sample(ap, tp, H.tmp);
        size_t per = (size_t)(H.nB + H.nAt) * 12;
        for (size_t i = 0; i < per; i++) H.pose[i] += (H.tmp[i] - H.pose[i]) * blend;
    }
}

// legs / upper body layers: hunter_layers.txt ("index name" per skin bone, written by convert_hanims.py --layers). Charging and the axe's grip play on the upper body only,
// so he can keep walking or running under them.
static int g_lay_ok = 0, g_lay_pel = -1; static uint8_t g_lay_up[64];
static void hunter_layers_load(const char *path) {
    FILE *f = fopen(path, "r"); if (!f) return;
    char line[96]; int n = 0, sp1 = -1; memset(g_lay_up, 1, sizeof g_lay_up);
    while (fgets(line, sizeof line, f)) {
        int idx; char nm[80]; if (sscanf(line, "%d %79s", &idx, nm) != 2 || idx < 0 || idx >= 64) continue;
        char low[80]; int k = 0; for (; nm[k] && k < 79; k++) low[k] = (char)tolower((unsigned char)nm[k]); low[k] = 0;
        int lower = strstr(low, "thigh") || strstr(low, "calf") || strstr(low, "foot") || strstr(low, "ball") || strstr(low, "toe") || strstr(low, "pelvis") || strstr(low, "root") || strstr(low, "knee") || strstr(low, "leg") || strstr(low, "coat");
        g_lay_up[idx] = lower ? 0 : 1; if (strstr(low, "pelvis")) g_lay_pel = idx; if (!strcmp(low, "spine_1")) sp1 = idx; n++;
    }
    fclose(f);
    if (g_lay_pel < 0 && sp1 >= 0) { g_lay_pel = sp1; g_lay_up[sp1] = 0; }          // no pelvis bone in this skeleton: the lowest spine bone is the hips reference and follows the legs
    g_lay_ok = (n == (int)H.nB && n > 0);
}
// pose = legs (and hips) from `loco`, the upper body from the action pose now in H.pose, carried along with the hips
static void hunter_layer_mix(const float *loco) {
    size_t nb = H.nB + H.nAt; float D[12] = { 1,0,0,0, 0,1,0,0, 0,0,1,0 };
    if (g_lay_pel >= 0) {
        const float *L = loco + (size_t)g_lay_pel * 12, *A = H.pose + (size_t)g_lay_pel * 12;
        for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) D[r*4+c] = L[r*4]*A[c*4] + L[r*4+1]*A[c*4+1] + L[r*4+2]*A[c*4+2];      // Rl * Ra^T
        for (int r = 0; r < 3; r++) D[r*4+3] = L[r*4+3] - (D[r*4]*A[3] + D[r*4+1]*A[7] + D[r*4+2]*A[11]);
    }
    for (size_t b = 0; b < nb; b++) {
        float *P = H.pose + b * 12; int up = b >= H.nB ? 1 : g_lay_up[b];
        if (!up) { memcpy(P, loco + b * 12, 12 * sizeof(float)); continue; }
        float o[12];
        for (int r = 0; r < 3; r++) { for (int c = 0; c < 3; c++) o[r*4+c] = D[r*4]*P[c] + D[r*4+1]*P[4+c] + D[r*4+2]*P[8+c]; o[r*4+3] = D[r*4]*P[3] + D[r*4+1]*P[7] + D[r*4+2]*P[11] + D[r*4+3]; }
        memcpy(P, o, sizeof o);
    }
}
static int weapon_pick(const char *a) {                       // "Cleaver_Open" -> matches "Open" (name after the last underscore)
    for (uint32_t i = 0; i < H.nWA; i++) {
        const char *n = H.wanim[i].name, *u = strrchr(n, '_');
        if (u) n = u + 1;
        if (!strcasecmp(n, a)) return (int)i;
        if (!strcasecmp(a, "CloseIdle") && !strcasecmp(n, "ClosedIdle")) return (int)i;
    }
    return -1;
}
// hooded hats: instead of hiding his whole head/hair sections (that also removed the skin of the neck and arms), drop only the triangles
// that are weighted purely to the head bone (the skull) and all of the hair; everything lower stays drawn
static int g_head_b = -2;
static const uint16_t *hood_idx(int i, int *cnt) {
    static uint16_t buf[6000];
    if (g_head_b == -2) {
        int hist[256]; memset(hist, 0, sizeof hist); g_head_b = -1;
        if (H.nS > 4) { for (uint32_t k = 0; k < H.sec[4].count; k++) hist[H.vb[H.idx[H.sec[4].start + k] * 4]]++;
            int best = 0; for (int b = 1; b < 256; b++) if (hist[b] > hist[best]) best = b; if (hist[best] > 0) g_head_b = best; }
    }
    int n = 0;
    static float zkeep = -1e9f; static int zk_init = 0;      // hood_jaw: the lower part of the face (the jaw) stays drawn under a hood; everything above it is the skull
    if (!zk_init) {
        zk_init = 1; float frac = 0.55f; FILE *cf = fopen("ux0:data/bbpsx/hood_cfg.txt", "r"); if (cf) { float t_; if (fscanf(cf, "%f", &t_) == 1 && t_ >= 0.0f && t_ <= 1.5f) frac = t_; fclose(cf); }
        if (H.nS > 2 && H.sec[2].count > 0) { float lo = 1e9f, hi = -1e9f; for (uint32_t k = 0; k < H.sec[2].count; k++) { float z = H.rest[(size_t)H.idx[H.sec[2].start + k] * 5 + 2]; if (z < lo) lo = z; if (z > hi) hi = z; } zkeep = lo + frac * (hi - lo); { char t[96]; snprintf(t, sizeof t, "hood_jaw: face z %.3f..%.3f, jaw kept below %.3f", lo, hi, zkeep); maplog("%s%s", t, ""); } }
    }
    if (i == 4) { if (g_att[0] == 1 || g_att[0] == 3) { *cnt = (int)H.sec[4].count; return H.idx + H.sec[4].start; } *cnt = 0; return buf; }      // hood_hair: the Black Hood and the Doll Hat show his hair (what is inside the hat is hidden by the hat itself); the Crowfeather Hat still hides it
    if (g_head_b < 0) { *cnt = (int)H.sec[i].count; return H.idx + H.sec[i].start; }
    for (uint32_t k = 0; k + 2 < H.sec[i].count && n + 3 <= 6000; k += 3) {
        int all = 1;
        for (int q = 0; q < 3; q++) { const uint8_t *v = H.vb + (size_t)H.idx[H.sec[i].start + k + q] * 4; if (!(v[0] == g_head_b && (v[1] == g_head_b || v[2] >= 230))) all = 0; }
        if (all) { float zc = 0.0f; for (int q = 0; q < 3; q++) zc += H.rest[(size_t)H.idx[H.sec[i].start + k + q] * 5 + 2]; if (zc / 3.0f < zkeep) all = 0; }      // hood_jaw
        if (!all) { buf[n++] = H.idx[H.sec[i].start + k]; buf[n++] = H.idx[H.sec[i].start + k + 1]; buf[n++] = H.idx[H.sec[i].start + k + 2]; }
    }
    *cnt = n; return buf;
}
static float weapon_len(int a) { return (a >= 0 && a < (int)H.nWA) ? H.wanim[a].nf / H.wanim[a].fps : 0.0f; }
// sets the weapon pose from weapon animation a at time t (looping for idles, otherwise holding the last frame)
static void weapon_sample(int a, float t) {
    if (a < 0 || a >= (int)H.nWA) { H.wset = 0; return; }
    const WAnim *w = &H.wanim[a];
    float fr = t * w->fps, fl = floorf(fr), k = fr - fl; uint32_t i0, i1;
    if (w->loop) { i0 = (uint32_t)((int)fl % (int)w->nf); if ((int)i0 < 0) i0 += w->nf; i1 = (i0 + 1) % w->nf; }
    else if (fr <= 0.0f) { i0 = i1 = 0; k = 0.0f; }
    else if (fr >= (float)(w->nf - 1)) { i0 = i1 = w->nf - 1; k = 0.0f; }
    else { i0 = (uint32_t)fl; i1 = i0 + 1; }
    float o[18];
    for (int i = 0; i < 18; i++) o[i] = w->m[i0 * 18 + i] + (w->m[i1 * 18 + i] - w->m[i0 * 18 + i]) * k;
    memcpy(H.wm, o, 12 * sizeof(float)); memcpy(H.wds, o + 12, 12); memcpy(H.wde, o + 15, 12);
    H.wset = 1;
}
static float g_gh_boff[3];      // gh_boff: where the spear's blade sits relative to its handle, cm in the weapon's bind frame (gh_half.txt: "fraction x y z"), applied in proportion to how far it is unfolded
static void gh_blade_pose(int a, float f) {      // the spear's blade at fraction f of its transform, shifted by g_gh_boff
    weapon_sample(a, weapon_len(a) * f);
    if (H.wset) for (int k = 0; k < 3; k++) H.wm[3 + 4 * k] += g_gh_boff[k] * 0.01f * f;
}

static float g_ab[6]; static int g_ab_ld;      // axe_boff: ux0:data/bbpsx/axe_boff.txt = "x y z" (cm, in the weapon's bind frame): moves the folded axe's moving part along its haft so the two halves of the handle meet (Gascoigne, Gehrman); tune without a rebuild
