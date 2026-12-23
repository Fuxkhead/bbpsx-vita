// actors/hunter_skin.c: CPU skinning and left-hand IK
static void axe_boff_apply(int open_) { if (!g_ab_ld) { g_ab_ld = 1; FILE *f = fopen("ux0:data/bbpsx/axe_boff.txt", "r"); if (f) { int n_ = fscanf(f, "%f %f %f %f %f %f", &g_ab[0], &g_ab[1], &g_ab[2], &g_ab[3], &g_ab[4], &g_ab[5]); if (n_ < 3) g_ab[0] = g_ab[1] = g_ab[2] = 0.0f; if (n_ < 6) g_ab[3] = g_ab[4] = g_ab[5] = 0.0f; fclose(f); } } if (H.wset) for (int k = 0; k < 3; k++) H.wm[3 + 4 * k] += g_ab[k + (open_ ? 3 : 0)] * 0.01f; }
static float g_wfwd, g_wgrip, g_gh_grip = 63.0f, g_tip_off, g_wsw, g_sw_pitch = 15.0f;      /* g_wsw: how far the sword is raised to point forward (sword mode, not mid-attack); g_sw_pitch: degrees it points below level */
      /* scythe: g_wfwd = how far the blade is turned to lead the swing (0..1); g_wgrip = cm the hand is slid up the haft toward the blade (sword mode); gh_grip.txt "grip_cm tip_turn_deg" */
static float g_wadj[6]; static int g_wadj_on;      // g_wadj: slide (cm) and turn (deg) of Gehrman's spear in his hand, x y z rx ry rz; g_wadj_on is set only while he is being posed
static void hunter_skin_core(void) {
    float Mc[12]; int blade = H.wset && H.hand >= 0;
    if (blade) {                                            // blade part: hand pose * the weapon's own animation
        const float *S = H.pose + (size_t)H.hand * 12, *W = H.wm;
        for (int r = 0; r < 3; r++) {
            for (int c = 0; c < 3; c++) Mc[r * 4 + c] = S[r*4]*W[c] + S[r*4+1]*W[4+c] + S[r*4+2]*W[8+c];
            Mc[r * 4 + 3] = S[r*4]*W[3] + S[r*4+1]*W[7] + S[r*4+2]*W[11] + S[r*4+3];
        }
    }
    float WA[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }, WP[3] = { 0, 0, 0 }, WT[3] = { 0, 0, 0 }; int wadj = 0;      // g_wadj: slide / turn the weapon's still and moving parts in the hand (around the middle of the still part)
    if (g_wadj_on) {
        double sx = 0, sy = 0, sz = 0; int n = 0;
        for (uint32_t v = 0; v < H.nV; v++) if (H.vb[v * 4 + 3] == 2) { sx += H.rest[v * 5]; sy += H.rest[v * 5 + 1]; sz += H.rest[v * 5 + 2]; n++; }
        if (n) {
            wadj = 1; WP[0] = (float)(sx / n); WP[1] = (float)(sy / n); WP[2] = (float)(sz / n);
            float cx = cosf(g_wadj[3] * 0.0174533f), sxr = sinf(g_wadj[3] * 0.0174533f), cy = cosf(g_wadj[4] * 0.0174533f), sy_ = sinf(g_wadj[4] * 0.0174533f), cz = cosf(g_wadj[5] * 0.0174533f), sz_ = sinf(g_wadj[5] * 0.0174533f);
            WA[0] = cz * cy; WA[1] = cz * sy_ * sxr - sz_ * cx; WA[2] = cz * sy_ * cx + sz_ * sxr;
            WA[3] = sz_ * cy; WA[4] = sz_ * sy_ * sxr + cz * cx; WA[5] = sz_ * sy_ * cx - cz * sxr;
            WA[6] = -sy_; WA[7] = cy * sxr; WA[8] = cy * cx;
            WT[0] = g_wadj[0] * 0.01f; WT[1] = g_wadj[1] * 0.01f; WT[2] = g_wadj[2] * 0.01f;      /* (the grip is set after skinning, along the weapon's measured axis: see grip_fix) */
        }
    }
    for (uint32_t v = 0; v < H.nV; v++) {
        const float *r = &H.rest[v * 5];
        float rx_ = r[0], ry_ = r[1], rz_ = r[2];
        if (wadj && (H.vb[v * 4 + 3] == 1 || H.vb[v * 4 + 3] == 2)) { float dx = rx_ - WP[0], dy = ry_ - WP[1], dz = rz_ - WP[2]; rx_ = WP[0] + WA[0]*dx + WA[1]*dy + WA[2]*dz + WT[0]; ry_ = WP[1] + WA[3]*dx + WA[4]*dy + WA[5]*dz + WT[1]; rz_ = WP[2] + WA[6]*dx + WA[7]*dy + WA[8]*dz + WT[2]; }
        if (blade && H.vb[v * 4 + 3] == 1) {
            float *o = &H.skinned[v * 5];
            o[0] = Mc[0]*rx_ + Mc[1]*ry_ + Mc[2]*rz_ + Mc[3];
            o[1] = Mc[4]*rx_ + Mc[5]*ry_ + Mc[6]*rz_ + Mc[7];
            o[2] = Mc[8]*rx_ + Mc[9]*ry_ + Mc[10]*rz_ + Mc[11];
            if (g_wadj_on && H.scale > 0.0f && H.scale != 1.0f) { o[0] *= H.scale; o[1] *= H.scale; o[2] *= H.scale; }      // (the handle is scaled with his body; the blade must be too, or it drifts off the end of the handle once the weapon is turned)
            continue;
        }
        const float *s0 = H.pose + (size_t)H.vb[v * 4] * 12, *s1 = H.pose + (size_t)H.vb[v * 4 + 1] * 12;
        float w0 = H.vb[v * 4 + 2] * (1.0f / 255.0f), w1 = 1.0f - w0;
        float x = rx_, y = ry_, z = rz_;
        float *o = &H.skinned[v * 5];
        o[0] = w0 * (s0[0]*x + s0[1]*y + s0[2]*z + s0[3]) + w1 * (s1[0]*x + s1[1]*y + s1[2]*z + s1[3]);
        o[1] = w0 * (s0[4]*x + s0[5]*y + s0[6]*z + s0[7]) + w1 * (s1[4]*x + s1[5]*y + s1[6]*z + s1[7]);
        o[2] = w0 * (s0[8]*x + s0[9]*y + s0[10]*z + s0[11]) + w1 * (s1[8]*x + s1[9]*y + s1[10]*z + s1[11]);
        if (H.scale > 0.0f && H.scale != 1.0f) { o[0] *= H.scale; o[1] *= H.scale; o[2] *= H.scale; }
    }
    if (H.limp) for (uint32_t v = 0; v < H.nV; v++) if (H.limp[v]) { float *o = &H.skinned[v * 5]; float z_ = o[2] - H.limp[v] * (1.0f / 255.0f) * H.limp_d; if (z_ < 0.05f) z_ = o[2] < 0.05f ? o[2] : 0.05f; o[2] = z_; }      /* limb_break: a broken limb hangs lower (never through the floor) */
    if (g_wadj_on) { static unsigned dc_ = 0; if ((dc_++ % 300) == 0) { int n1_ = 0, n2_ = 0, n0_ = 0; for (uint32_t v = 0; v < H.nV; v++) { int k_ = H.vb[v * 4 + 3]; if (k_ == 1) n1_++; else if (k_ == 2) n2_++; else n0_++; } char t_[220]; snprintf(t_, sizeof t_, "hunter_skin gehrman: wsw %.2f grip %.0f blade %d hand %d wset %d flags 1:%d 2:%d other:%d wadj %d", g_wsw, g_wgrip, blade, H.hand, H.wset, n1_, n2_, n0_, wadj); maplog("%s%s", t_, ""); } }      /* (log_on.txt: which weapon vertices the game treats as the blade and the haft) */
    if (g_wadj_on && blade && g_gh_grip > 0.001f && H.hand >= 0) {      /* grip_fix: slide the whole weapon along its own measured axis so the hand holds it g_wgrip cm below the end that carries the blade (the axis comes from the skinned still part, so no file axis is assumed) */
        uint32_t vt = 0, vbm = 0; float zt = 1e9f, zb = -1e9f; int ns = 0;
        for (uint32_t v = 0; v < H.nV; v++) if (H.vb[v * 4 + 3] == 2) { float z = H.rest[v * 5 + 2]; ns++; if (z < zt) { zt = z; vt = v; } if (z > zb) { zb = z; vbm = v; } }
        if (ns > 8) {
            float a_[3], sc_ = (H.scale > 0.0f && H.scale != 1.0f) ? H.scale : 1.0f; const float *S_ = H.pose + (size_t)H.hand * 12; float P0[3] = { S_[3] * sc_, S_[7] * sc_, S_[11] * sc_ };
            for (int i = 0; i < 3; i++) a_[i] = H.skinned[vt * 5 + i] - H.skinned[vbm * 5 + i];
            float al = sqrtf(a_[0]*a_[0] + a_[1]*a_[1] + a_[2]*a_[2]);
            if (al > 0.2f) {
                for (int i = 0; i < 3; i++) a_[i] /= al;
                float smax = -1e9f; for (uint32_t v = 0; v < H.nV; v++) { int k = H.vb[v * 4 + 3]; if (k != 2) continue;      /* (the haft only, so the hand sits at the same place on the weapon whether it is a sword or a scythe, like the hunter's) */ const float *o = &H.skinned[v * 5]; float p_ = o[0]*a_[0] + o[1]*a_[1] + o[2]*a_[2]; if (p_ > smax) smax = p_; }
                float sh = P0[0]*a_[0] + P0[1]*a_[1] + P0[2]*a_[2], dnow = smax - sh, dwant = g_gh_grip * 0.01f * sc_, dl = dnow - dwant;
                { static unsigned gc_ = 0; if ((gc_++ % 240) == 0) { char t_[200]; snprintf(t_, sizeof t_, "grip_fix: hand is %.0f cm below the top of the haft, wants %.0f, slide %.0f cm", dnow * 100.0f / sc_, g_gh_grip, dl * 100.0f / sc_); maplog("%s%s", t_, ""); } }
                for (uint32_t v = 0; v < H.nV; v++) { int k = H.vb[v * 4 + 3]; if (k != 1 && k != 2) continue; float *o = &H.skinned[v * 5]; for (int i = 0; i < 3; i++) o[i] -= a_[i] * dl; }
            }
        }
    }
    if (g_wadj_on && blade && g_wsw > 0.001f && H.hand >= 0) {      // sword_fwd: in sword mode, between swings, the blade points out in front of him (a little below level) instead of hanging down
        uint32_t vt = 0, vbm = 0; float zt = 1e9f, zb = -1e9f; int ns = 0;
        for (uint32_t v = 0; v < H.nV; v++) if (H.vb[v * 4 + 3] == 2) { float z = H.rest[v * 5 + 2]; ns++; if (z < zt) { zt = z; vt = v; } if (z > zb) { zb = z; vbm = v; } }
        if (ns > 8) {
            float a_[3], sc_ = (H.scale > 0.0f && H.scale != 1.0f) ? H.scale : 1.0f; const float *S_ = H.pose + (size_t)H.hand * 12; float P0[3] = { S_[3] * sc_, S_[7] * sc_, S_[11] * sc_ };
            for (int i = 0; i < 3; i++) a_[i] = H.skinned[vt * 5 + i] - H.skinned[vbm * 5 + i];
            float al = sqrtf(a_[0]*a_[0] + a_[1]*a_[1] + a_[2]*a_[2]);
            if (al > 0.2f) {
                float el = g_sw_pitch * 0.0174533f, t_[3] = { cosf(el), 0.0f, -sinf(el) };
                for (int i = 0; i < 3; i++) a_[i] /= al;
                float kx = a_[1]*t_[2] - a_[2]*t_[1], ky = a_[2]*t_[0] - a_[0]*t_[2], kz = a_[0]*t_[1] - a_[1]*t_[0], kl = sqrtf(kx*kx + ky*ky + kz*kz), dt_ = a_[0]*t_[0] + a_[1]*t_[1] + a_[2]*t_[2];
                { static unsigned lc_ = 0; if ((lc_++ % 240) == 0) { char t_[200]; snprintf(t_, sizeof t_, "sword raise: wsw %.2f grip %.0f axis %.2f %.2f %.2f turn %.0f deg", g_wsw, g_wgrip, a_[0], a_[1], a_[2], atan2f(kl, dt_) * 57.2958f); maplog("%s%s", t_, ""); } }      /* (log_on.txt: what the raise is doing) */
                if (kl > 0.001f) {
                    float th = atan2f(kl, dt_) * g_wsw, ct = cosf(th), st = sinf(th), k_[3] = { kx / kl, ky / kl, kz / kl };
                    for (uint32_t v = 0; v < H.nV; v++) {
                        int k = H.vb[v * 4 + 3]; if (k != 1 && k != 2) continue;
                        float *o = &H.skinned[v * 5]; float d[3] = { o[0] - P0[0], o[1] - P0[1], o[2] - P0[2] };
                        float kd = k_[0]*d[0] + k_[1]*d[1] + k_[2]*d[2];
                        float cr[3] = { k_[1]*d[2] - k_[2]*d[1], k_[2]*d[0] - k_[0]*d[2], k_[0]*d[1] - k_[1]*d[0] };
                        for (int i = 0; i < 3; i++) o[i] = P0[i] + d[i] * ct + cr[i] * st + k_[i] * kd * (1.0f - ct);
                    }
                }
            }
        }
    }
    if (g_wadj_on && blade && fabsf(g_wfwd) > 0.001f) {      // scythe_tip: turn the weapon about its haft so the blade reaches out in front of him (+X in the model's space) while he swings
        double cs[3] = { 0, 0, 0 }, cm[3] = { 0, 0, 0 }; int ns = 0, nm = 0; uint32_t vt = 0, vbm = 0; float zt = 1e9f, zb = -1e9f;
        for (uint32_t v = 0; v < H.nV; v++) {
            int k = H.vb[v * 4 + 3]; const float *o = &H.skinned[v * 5];
            if (k == 2) { cs[0] += o[0]; cs[1] += o[1]; cs[2] += o[2]; ns++; float z = H.rest[v * 5 + 2]; if (z < zt) { zt = z; vt = v; } if (z > zb) { zb = z; vbm = v; } }
            else if (k == 1) { cm[0] += o[0]; cm[1] += o[1]; cm[2] += o[2]; nm++; }
        }
        if (ns > 8 && nm > 8) {
            float P0[3] = { (float)(cs[0] / ns), (float)(cs[1] / ns), (float)(cs[2] / ns) }, a_[3], r_[3], f_[3];
            for (int i = 0; i < 3; i++) a_[i] = H.skinned[vt * 5 + i] - H.skinned[vbm * 5 + i];
            float al = sqrtf(a_[0]*a_[0] + a_[1]*a_[1] + a_[2]*a_[2]);
            if (al > 0.2f) {
                for (int i = 0; i < 3; i++) { a_[i] /= al; r_[i] = (float)(cm[i] / nm) - P0[i]; }
                float ra = r_[0]*a_[0] + r_[1]*a_[1] + r_[2]*a_[2]; for (int i = 0; i < 3; i++) r_[i] -= a_[i] * ra;
                f_[0] = 1.0f - a_[0] * a_[0]; f_[1] = -a_[0] * a_[1]; f_[2] = -a_[0] * a_[2];
                float rl = sqrtf(r_[0]*r_[0] + r_[1]*r_[1] + r_[2]*r_[2]), fl = sqrtf(f_[0]*f_[0] + f_[1]*f_[1] + f_[2]*f_[2]);
                if (rl > 0.08f && fl > 0.25f) {
                    for (int i = 0; i < 3; i++) { r_[i] /= rl; f_[i] /= fl; }
                    float cx_ = r_[1]*f_[2] - r_[2]*f_[1], cy_ = r_[2]*f_[0] - r_[0]*f_[2], cz_ = r_[0]*f_[1] - r_[1]*f_[0];
                    float th = atan2f(a_[0]*cx_ + a_[1]*cy_ + a_[2]*cz_, r_[0]*f_[0] + r_[1]*f_[1] + r_[2]*f_[2]);
                    th = (th + g_tip_off * 0.0174533f) * g_wfwd; float ct = cosf(th), st = sinf(th);
                    for (uint32_t v = 0; v < H.nV; v++) {
                        int k = H.vb[v * 4 + 3]; if (k != 1 && k != 2) continue;
                        float *o = &H.skinned[v * 5]; float d[3] = { o[0] - P0[0], o[1] - P0[1], o[2] - P0[2] };
                        float ad = a_[0]*d[0] + a_[1]*d[1] + a_[2]*d[2];
                        float cr[3] = { a_[1]*d[2] - a_[2]*d[1], a_[2]*d[0] - a_[0]*d[2], a_[0]*d[1] - a_[1]*d[0] };
                        for (int i = 0; i < 3; i++) o[i] = P0[i] + d[i] * ct + cr[i] * st + a_[i] * ad * (1.0f - ct);
                    }
                }
            }
        }
    }
}

/* two-handed Moonlight Sword: the left hand follows the sword's hilt, the left arm bends at the elbow to reach it (two-bone IK on hunter.bin's left arm: bones 3 upper arm, 4 forearm, 5 hand; the right arm is left to the animation) */
static int g_ik2h = 0; static float g_ik2h_w = 0.0f;
typedef struct { float r[9], t[3]; } Xf_;
static void xf_from_(const float *m, Xf_ *o) { o->r[0] = m[0]; o->r[1] = m[1]; o->r[2] = m[2]; o->t[0] = m[3]; o->r[3] = m[4]; o->r[4] = m[5]; o->r[5] = m[6]; o->t[1] = m[7]; o->r[6] = m[8]; o->r[7] = m[9]; o->r[8] = m[10]; o->t[2] = m[11]; }
static void xf_to_(const Xf_ *x, float *m) { m[0] = x->r[0]; m[1] = x->r[1]; m[2] = x->r[2]; m[3] = x->t[0]; m[4] = x->r[3]; m[5] = x->r[4]; m[6] = x->r[5]; m[7] = x->t[1]; m[8] = x->r[6]; m[9] = x->r[7]; m[10] = x->r[8]; m[11] = x->t[2]; }
static void xf_pt_(const Xf_ *x, const float *p, float *o) { for (int i = 0; i < 3; i++) o[i] = x->r[i*3]*p[0] + x->r[i*3+1]*p[1] + x->r[i*3+2]*p[2] + x->t[i]; }
static void xf_mul_(const Xf_ *a, const Xf_ *b, Xf_ *o) { Xf_ t; for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) t.r[i*3+j] = a->r[i*3]*b->r[j] + a->r[i*3+1]*b->r[3+j] + a->r[i*3+2]*b->r[6+j]; t.t[i] = a->r[i*3]*b->t[0] + a->r[i*3+1]*b->t[1] + a->r[i*3+2]*b->t[2] + a->t[i]; } *o = t; }
static void v3n_(float *v) { float l = sqrtf(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]); if (l > 1e-8f) { v[0] /= l; v[1] /= l; v[2] /= l; } }
static void rot_to_(const float *a0, const float *b0, float *R) {      /* the rotation that turns direction a0 onto b0 */
    float a[3] = { a0[0], a0[1], a0[2] }, b[3] = { b0[0], b0[1], b0[2] }; v3n_(a); v3n_(b);
    float v[3] = { a[1]*b[2] - a[2]*b[1], a[2]*b[0] - a[0]*b[2], a[0]*b[1] - a[1]*b[0] }, c = a[0]*b[0] + a[1]*b[1] + a[2]*b[2], s = sqrtf(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]);
    for (int i = 0; i < 9; i++) R[i] = (i % 4 == 0) ? 1.0f : 0.0f;
    if (s < 1e-6f) { if (c < 0.0f) { R[0] = R[4] = R[8] = -1.0f; } return; }
    float k[3] = { v[0] / s, v[1] / s, v[2] / s }, K[9] = { 0, -k[2], k[1], k[2], 0, -k[0], -k[1], k[0], 0 }, K2[9];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) K2[i*3+j] = K[i*3]*K[j] + K[i*3+1]*K[3+j] + K[i*3+2]*K[6+j];
    for (int i = 0; i < 9; i++) R[i] += K[i] * s + K2[i] * (1.0f - c);
}
static void xf_about_(const float *R, const float *p, Xf_ *o) { for (int i = 0; i < 9; i++) o->r[i] = R[i]; for (int i = 0; i < 3; i++) o->t[i] = p[i] - (R[i*3]*p[0] + R[i*3+1]*p[1] + R[i*3+2]*p[2]); }
static void hunter_ik_left_(void) {
    const float Sb[3] = { -0.0675f, -0.1479f, 1.4206f }, Eb[3] = { -0.083f, -0.3146f, 1.1815f }, PLb[3] = { -0.005f, -0.463f, 0.955f }, PRb[3] = { 0.0f, 0.46f, 0.975f };      /* left shoulder, left elbow, left palm, right palm in the bind pose (hunter.bin) */
    Xf_ M3, M4, M5, MR; xf_from_(H.pose + 3 * 12, &M3); xf_from_(H.pose + 4 * 12, &M4); xf_from_(H.pose + 5 * 12, &M5); xf_from_(H.pose + 9 * 12, &MR);
    float S[3], E[3], Pp[3], Pr[3], ax[3], tg[3];
    xf_pt_(&M3, Sb, S); xf_pt_(&M4, Eb, E); xf_pt_(&M5, PLb, Pp); xf_pt_(&MR, PRb, Pr);
    { const float a0_[3] = { 0.9843f, -0.0095f, 0.1765f }; for (int i = 0; i < 3; i++) ax[i] = a0_[0] * MR.r[i*3] + a0_[1] * MR.r[i*3+1] + a0_[2] * MR.r[i*3+2]; } v3n_(ax);      /* (this used to overwrite ax[0] and ax[1] while it was still reading them, so the axis it used came out about 120 degrees from the real one in the standing pose: the left hand was turned to lie along an axis that is not the sword's. The axis is now worked out from the sword's own bind direction in weapons.bin, (0.9843, -0.0095, 0.1765)) */      /* the sword's axis, pommel to tip */
    static float ik_[3] = { 115.0f, 0.04f, 0.11f }; static int ik_ld_; if (!ik_ld_) { ik_ld_ = 1; FILE *f_ = fopen("ux0:data/bbpsx/moon_ik.txt", "r"); if (f_) { float a_, b_, c_; if (fscanf(f_, "%f %f %f", &a_, &b_, &c_) == 3) { ik_[0] = a_; ik_[1] = b_; ik_[2] = c_; } fclose(f_); } }      /* (moon_ik.txt: the most the left shoulder may swing in degrees, then how far below the right palm the left palm may sit, nearest and furthest, in metres) */
    { float sd_ = (Pr[0] - Pp[0]) * ax[0] + (Pr[1] - Pp[1]) * ax[1] + (Pr[2] - Pp[2]) * ax[2]; if (sd_ < ik_[1]) sd_ = ik_[1]; if (sd_ > ik_[2]) sd_ = ik_[2]; for (int i = 0; i < 3; i++) tg[i] = Pr[i] - sd_ * ax[i]; }      /* the left palm goes to the point of the hilt nearest to where the animation put it (10 to 27 cm below the right one), so the arm is bent as little as possible from the animation's own pose */
    float L1 = sqrtf((E[0]-S[0])*(E[0]-S[0]) + (E[1]-S[1])*(E[1]-S[1]) + (E[2]-S[2])*(E[2]-S[2])), L2 = sqrtf((Pp[0]-E[0])*(Pp[0]-E[0]) + (Pp[1]-E[1])*(Pp[1]-E[1]) + (Pp[2]-E[2])*(Pp[2]-E[2]));
    { float d0_[3] = { tg[0] - S[0], tg[1] - S[1], tg[2] - S[2] }; if (d0_[0]*d0_[0] + d0_[1]*d0_[1] + d0_[2]*d0_[2] < 0.0025f) return; }
    float tg0_[3] = { tg[0], tg[1], tg[2] }, E2[3];
    {   /* the upper arm may swing at most about 90 degrees from where the animation had it. The attack animations were made for a longer weapon with the hands up to a metre and a half apart, so with the hand on the short hilt the shoulder was swung up to 160 degrees, and the shoulder popped into the torso. Where the hilt is further than that, the hand stops short of it (slides back toward where the animation had the palm) instead */
        float lo_ = 0.0f, hi_ = 1.0f, cosmax_ = cosf(ik_[0] * 0.0174533f);
        for (int it_ = 0; it_ < 26; it_++) {
            float k_ = (it_ == 0) ? 1.0f : (it_ == 25 ? lo_ : 0.5f * (lo_ + hi_));
            for (int i = 0; i < 3; i++) tg[i] = Pp[i] + k_ * (tg0_[i] - Pp[i]);
            float d[3] = { tg[0] - S[0], tg[1] - S[1], tg[2] - S[2] }, D = sqrtf(d[0]*d[0] + d[1]*d[1] + d[2]*d[2]); if (D < 0.02f) D = 0.02f;
            float dn[3] = { d[0] / D, d[1] / D, d[2] / D }; if (D > L1 + L2 - 0.002f) D = L1 + L2 - 0.002f; if (D < fabsf(L1 - L2) + 0.002f) D = fabsf(L1 - L2) + 0.002f;
            float a = (L1*L1 - L2*L2 + D*D) / (2.0f * D), hh = L1*L1 - a*a; hh = hh > 0.0f ? sqrtf(hh) : 0.0f;
            float pole[3] = { E[0] - S[0], E[1] - S[1], E[2] - S[2] }, pd = pole[0]*dn[0] + pole[1]*dn[1] + pole[2]*dn[2]; for (int i = 0; i < 3; i++) pole[i] -= pd * dn[i];
            if (pole[0]*pole[0] + pole[1]*pole[1] + pole[2]*pole[2] < 0.0004f) { pole[0] = 0.0f; pole[1] = -0.6f; pole[2] = -1.0f; pd = pole[0]*dn[0] + pole[1]*dn[1] + pole[2]*dn[2]; for (int i = 0; i < 3; i++) pole[i] -= pd * dn[i]; }
            v3n_(pole);      /* the elbow stays on the side the animation bent it to (down and out only if the animation's arm is straight) */
            for (int i = 0; i < 3; i++) E2[i] = S[i] + dn[i] * a + pole[i] * hh;
            float u1_[3] = { E[0]-S[0], E[1]-S[1], E[2]-S[2] }, u2_[3] = { E2[0]-S[0], E2[1]-S[1], E2[2]-S[2] }; v3n_(u1_); v3n_(u2_);
            float cs_ = u1_[0]*u2_[0] + u1_[1]*u2_[1] + u1_[2]*u2_[2];
            if (it_ == 0) { if (cs_ >= cosmax_) break; }
            else if (it_ < 25) { if (cs_ < cosmax_) hi_ = k_; else lo_ = k_; }
        }
    }
    float R1[9], R2[9], v1[3] = { E[0]-S[0], E[1]-S[1], E[2]-S[2] }, v2[3] = { E2[0]-S[0], E2[1]-S[1], E2[2]-S[2] }; Xf_ T1, T2, N3, N4, N5, tmp;
    rot_to_(v1, v2, R1);
    {   /* the elbow keeps bending in the plane the animation bent it in: the arm is rolled about its own axis (shoulder to elbow) so the elbow's hinge lines up with the new bend. Without this the forearm came out rolled by up to 70 degrees against the upper arm, which was the twisted look. (tested on the Gascoigne two-hand animations: the elbow roll goes to zero) */
        float vp_[3] = { Pp[0]-E[0], Pp[1]-E[1], Pp[2]-E[2] }, h0_[3] = { v1[1]*vp_[2] - v1[2]*vp_[1], v1[2]*vp_[0] - v1[0]*vp_[2], v1[0]*vp_[1] - v1[1]*vp_[0] };
        float u_[3] = { v2[0], v2[1], v2[2] }, w2_[3] = { tg[0]-E2[0], tg[1]-E2[1], tg[2]-E2[2] };
        float n_[3] = { u_[1]*w2_[2] - u_[2]*w2_[1], u_[2]*w2_[0] - u_[0]*w2_[2], u_[0]*w2_[1] - u_[1]*w2_[0] };
        if (h0_[0]*h0_[0] + h0_[1]*h0_[1] + h0_[2]*h0_[2] > 1e-8f && n_[0]*n_[0] + n_[1]*n_[1] + n_[2]*n_[2] > 1e-8f) {
            v3n_(h0_); v3n_(n_); v3n_(u_);
            float h1_[3]; for (int i = 0; i < 3; i++) h1_[i] = R1[i*3]*h0_[0] + R1[i*3+1]*h0_[1] + R1[i*3+2]*h0_[2];
            float d1_ = h1_[0]*u_[0] + h1_[1]*u_[1] + h1_[2]*u_[2], d2_ = n_[0]*u_[0] + n_[1]*u_[1] + n_[2]*u_[2];
            for (int i = 0; i < 3; i++) { h1_[i] -= d1_ * u_[i]; n_[i] -= d2_ * u_[i]; }
            if (h1_[0]*h1_[0] + h1_[1]*h1_[1] + h1_[2]*h1_[2] > 1e-10f && n_[0]*n_[0] + n_[1]*n_[1] + n_[2]*n_[2] > 1e-10f) {
                v3n_(h1_); v3n_(n_);
                float cr_[3] = { h1_[1]*n_[2] - h1_[2]*n_[1], h1_[2]*n_[0] - h1_[0]*n_[2], h1_[0]*n_[1] - h1_[1]*n_[0] };
                float th_ = atan2f(u_[0]*cr_[0] + u_[1]*cr_[1] + u_[2]*cr_[2], h1_[0]*n_[0] + h1_[1]*n_[1] + h1_[2]*n_[2]), sn_ = sinf(th_), cs_ = cosf(th_);
                float K_[9] = { 0, -u_[2], u_[1], u_[2], 0, -u_[0], -u_[1], u_[0], 0 }, K2_[9], Rr_[9], Rn_[9];
                for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) K2_[i*3+j] = K_[i*3]*K_[j] + K_[i*3+1]*K_[3+j] + K_[i*3+2]*K_[6+j];
                for (int i = 0; i < 9; i++) Rr_[i] = ((i % 4 == 0) ? 1.0f : 0.0f) + K_[i] * sn_ + K2_[i] * (1.0f - cs_);
                for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) Rn_[i*3+j] = Rr_[i*3]*R1[j] + Rr_[i*3+1]*R1[3+j] + Rr_[i*3+2]*R1[6+j];
                for (int i = 0; i < 9; i++) R1[i] = Rn_[i];
            }
        }
    }
    xf_about_(R1, S, &T1);
    float P1[3]; xf_pt_(&T1, Pp, P1);
    float u1[3] = { P1[0]-E2[0], P1[1]-E2[1], P1[2]-E2[2] }, u2[3] = { tg[0]-E2[0], tg[1]-E2[1], tg[2]-E2[2] }; rot_to_(u1, u2, R2); xf_about_(R2, E2, &T2);
    xf_mul_(&T1, &M3, &N3); xf_mul_(&T1, &M4, &tmp); xf_mul_(&T2, &tmp, &N4); xf_mul_(&T1, &M5, &tmp); xf_mul_(&T2, &tmp, &N5);
    {   /* the hand turns to lie along the hilt */
        float hx[3] = { N5.r[0], N5.r[3], N5.r[6] }, tx[3] = { ax[0], ax[1], ax[2] }; if (hx[0]*tx[0] + hx[1]*tx[1] + hx[2]*tx[2] < 0.0f) { tx[0] = -tx[0]; tx[1] = -tx[1]; tx[2] = -tx[2]; }
        float Rl[9]; Xf_ H5; rot_to_(hx, tx, Rl); xf_about_(Rl, tg, &H5); xf_mul_(&H5, &N5, &N5);
    }
    xf_to_(&N3, H.pose + 3 * 12); xf_to_(&N4, H.pose + 4 * 12); xf_to_(&N5, H.pose + 5 * 12);
}
static void hunter_skin(void) {
    float sv_[36]; int ik_ = g_ik2h && CUR == &HUNT && H.nB == 21 && H.wbone == 9;
    if (ik_) { memcpy(sv_, H.pose + 3 * 12, 36 * sizeof(float)); hunter_ik_left_(); if (g_ik2h_w < 0.999f) for (int i_ = 0; i_ < 36; i_++) H.pose[3 * 12 + i_] = sv_[i_] + (H.pose[3 * 12 + i_] - sv_[i_]) * g_ik2h_w; }
    hunter_skin_core();
    if (ik_) memcpy(H.pose + 3 * 12, sv_, 36 * sizeof(float));
}

