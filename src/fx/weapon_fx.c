// fx/weapon_fx.c: torch, flame and paper effects on weapons
// the burning end of a torch: of the two far ends of a mesh section, the fatter one is the head (the handle is thin)
static int fire_pick_tip(const Char *c, uint32_t sec) {
    if (sec >= c->nS || !c->sec[sec].count) return -1;
    const HSection *S = &c->sec[sec]; float cen[3] = { 0, 0, 0 }; uint32_t n = S->count;
    for (uint32_t i = 0; i < n; i++) { const float *r = &c->rest[c->idx[S->start + i] * 5]; cen[0] += r[0]; cen[1] += r[1]; cen[2] += r[2]; }
    cen[0] /= n; cen[1] /= n; cen[2] /= n;
    int i0 = 0; float best = -1;
    for (uint32_t i = 0; i < n; i++) { const float *r = &c->rest[c->idx[S->start + i] * 5]; float d = (r[0]-cen[0])*(r[0]-cen[0]) + (r[1]-cen[1])*(r[1]-cen[1]) + (r[2]-cen[2])*(r[2]-cen[2]); if (d > best) { best = d; i0 = (int)i; } }
    const float *p0 = &c->rest[c->idx[S->start + i0] * 5]; int i1 = i0; best = -1;
    for (uint32_t i = 0; i < n; i++) { const float *r = &c->rest[c->idx[S->start + i] * 5]; float d = (r[0]-p0[0])*(r[0]-p0[0]) + (r[1]-p0[1])*(r[1]-p0[1]) + (r[2]-p0[2])*(r[2]-p0[2]); if (d > best) { best = d; i1 = (int)i; } }
    const float *p1 = &c->rest[c->idx[S->start + i1] * 5]; float ax[3] = { p1[0]-p0[0], p1[1]-p0[1], p1[2]-p0[2] }, L = sqrtf(ax[0]*ax[0] + ax[1]*ax[1] + ax[2]*ax[2]);
    if (L < 1e-5f) return (int)c->idx[S->start + i0];
    ax[0] /= L; ax[1] /= L; ax[2] /= L;
    float sr0 = 0, sr1 = 0; int n0 = 0, n1 = 0;
    for (uint32_t i = 0; i < n; i++) {
        const float *r = &c->rest[c->idx[S->start + i] * 5]; float v[3] = { r[0]-p0[0], r[1]-p0[1], r[2]-p0[2] }, t = v[0]*ax[0] + v[1]*ax[1] + v[2]*ax[2];
        float rad = sqrtf(fmaxf(0.0f, v[0]*v[0] + v[1]*v[1] + v[2]*v[2] - t * t));
        if (t < 0.25f * L) { sr0 += rad; n0++; } else if (t > 0.75f * L) { sr1 += rad; n1++; }
    }
    return (int)c->idx[S->start + ((n0 ? sr0 / n0 : 0) > (n1 ? sr1 / n1 : 0) ? i0 : i1)];
}
static int g_fs_a = -1, g_fs_b = -1;      // the flamesprayer's two far ends (vertex numbers); the one farther from the Hunter's middle is the muzzle
static int flame_muzzle(Char *c, float x, float y, float z, float face, float *o) {
    if (g_fs_a < 0) {
        int sec = -1; for (uint32_t si = 0; si < c->nS; si++) if (c->sec[si].flag == 24) { sec = (int)si; break; }
        if (sec < 0 || !c->sec[sec].count) { g_fs_a = g_fs_b = -2; return 0; }
        const HSection *S = &c->sec[sec]; int i0 = (int)c->idx[S->start], i1 = i0; float best = -1;
        for (uint32_t i = 0; i < S->count; i++) { int v = (int)c->idx[S->start + i]; const float *a = &c->rest[v * 5], *b = &c->rest[i0 * 5]; float d = (a[0]-b[0])*(a[0]-b[0]) + (a[1]-b[1])*(a[1]-b[1]) + (a[2]-b[2])*(a[2]-b[2]); if (d > best) { best = d; i1 = v; } }
        best = -1; int i2 = i1; for (uint32_t i = 0; i < S->count; i++) { int v = (int)c->idx[S->start + i]; const float *a = &c->rest[v * 5], *b = &c->rest[i1 * 5]; float d = (a[0]-b[0])*(a[0]-b[0]) + (a[1]-b[1])*(a[1]-b[1]) + (a[2]-b[2])*(a[2]-b[2]); if (d > best) { best = d; i2 = v; } }
        g_fs_a = i1; g_fs_b = i2;
    }
    if (g_fs_a < 0) return 0;
    const float *p = &c->skinned[g_fs_a * 5], *q = &c->skinned[g_fs_b * 5];
    const float *m = (p[0]*p[0] + p[1]*p[1] > q[0]*q[0] + q[1]*q[1]) ? p : q, cs = cosf(face), sn = sinf(face);
    float m1_ = m[1] * ((c == &HUNT && g_lefty) ? -1.0f : 1.0f);      // left_hand
    o[0] = x + cs * m[0] - sn * m1_; o[1] = y + sn * m[0] + cs * m1_; o[2] = z + m[2]; return 1;
}
static void flame_jet(float x, float y, float z, float face) {              // one puff of the flamesprayer's stream: flies forward
    for (int i = 0; i < FP_MAX; i++) if (g_fp[i].life <= 0.0f) {
        FPart *q = &g_fp[i]; float sp = 5.0f + frand() * 2.5f;
        q->x = x; q->y = y; q->z = z; q->vx = cosf(face) * sp + (frand() - 0.5f) * 0.8f; q->vy = sinf(face) * sp + (frand() - 0.5f) * 0.8f; q->vz = 0.2f + frand() * 0.6f;
        q->max = q->life = 0.30f + frand() * 0.22f; q->size = 0.55f; q->k = 0; return;
    }
}
static void spark_char_emit(Char *c, int sec, float x, float y, float z, float face) {      // sparks at the head of the weapon in the right hand (Tonitrus)
    if (!c->tipR) { int v = fire_pick_tip(c, (uint32_t)sec); c->tipR = v >= 0 ? v + 1 : -1; }
    if (c->tipR < 0) return;
    const float *m = &c->skinned[(c->tipR - 1) * 5], cs = cosf(face), sn = sinf(face);
    float m1_ = m[1] * ((c == &HUNT && g_lefty) ? -1.0f : 1.0f);      // left_hand: the sparks follow the mirrored weapon
    if (hypotf(m[0], m1_) > 1.3f || m[2] < -0.3f || m[2] > 2.6f) return;      // spark_sane: a tip vertex far from the body (a bad pick) would throw sparks into the street ahead of him
    {      // toni_glow: the blue-white glow of the bolt paper, on the charged mace. The tip vertex is the very end of the model (the glow floated off it), so it is pulled back along the mace toward the hand (toni_glow.txt: how far, 0 = the tip, 1 = the far end by the hand; default 0.25)
        static float fr_ = -1.0f; if (fr_ < 0.0f) { fr_ = 0.25f; FILE *gf_ = fopen("ux0:data/bbpsx/toni_glow.txt", "r"); if (gf_) { float v_; if (fscanf(gf_, "%f", &v_) == 1 && v_ >= -1.0f && v_ <= 2.0f) fr_ = v_; fclose(gf_); } }
        float bx_ = m[0], by_ = m[1], bz_ = m[2], bd_ = -1.0f;
        if (sec >= 0 && (uint32_t)sec < c->nS) { const HSection *S_ = &c->sec[sec]; for (uint32_t k = 0; k < S_->count; k += 2) { uint32_t v_ = c->idx[S_->start + k]; float dx = c->skinned[v_ * 5] - m[0], dy = c->skinned[v_ * 5 + 1] - m[1], dz = c->skinned[v_ * 5 + 2] - m[2], dd = dx * dx + dy * dy + dz * dz; if (dd > bd_) { bd_ = dd; bx_ = c->skinned[v_ * 5]; by_ = c->skinned[v_ * 5 + 1]; bz_ = c->skinned[v_ * 5 + 2]; } } }
        float gx_ = m[0] + (bx_ - m[0]) * fr_, gy_ = (m[1] + (by_ - m[1]) * fr_) * ((c == &HUNT && g_lefty) ? -1.0f : 1.0f), gz_ = m[2] + (bz_ - m[2]) * fr_;
        glow_add_w(x + cs * gx_ - sn * gy_, y + sn * gx_ + cs * gy_, z + gz_, 1.2f + 0.35f * frand(), 1);
    }
    for (int i = 0; i < 2; i++) if (frand() < 60.0f * g_fire_dt * 0.5f) spark_spawn(x + cs * m[0] - sn * m1_, y + sn * m[0] + cs * m1_, z + m[2], 0.22f);
}
// flames from a torch carried by `c` (its skinned vertices are current): sec = the section holding the torch, which = 0 right-hand / 1 left-hand cache slot
static int g_fce_axe;      // gh_axefire: set while Gehrman's axe is the burning thing: a smaller flame, a smaller glow, no embers
static void fire_char_emit(Char *c, int sec, int which, float x, float y, float z, float face) {
    int *tv = which ? &c->tipL : &c->tipR;
    if (!*tv) { int v = fire_pick_tip(c, (uint32_t)sec); *tv = v >= 0 ? v + 1 : -1; }
    if (*tv < 0) return;
    float mm_[3] = { c->skinned[(*tv - 1) * 5], c->skinned[(*tv - 1) * 5 + 1] * ((c == &HUNT && g_lefty) ? -1.0f : 1.0f), c->skinned[(*tv - 1) * 5 + 2] };      // left_hand: mirrored side
    const float *m = mm_, cs = cosf(face), sn = sinf(face);
    glow_add_w(x + cs * m[0] - sn * m[1], y + sn * m[0] + cs * m[1], z + m[2] + 0.2f, g_fce_axe ? 0.9f : 1.7f, 0);      // torches
    if (g_fce_axe) { for (int k = 0; k < 2; k++) fire_spawn_short(x + cs * m[0] - sn * m[1], y + sn * m[0] + cs * m[1], z + m[2], 0.22f); if (frand() < 0.12f) ember_spawn(x + cs * m[0] - sn * m[1], y + sn * m[0] + cs * m[1], z + m[2], 0.2f); return; }      // gh_axefire: no trail, embers back
    { float ex_ = x + cs * m[0] - sn * m[1], ey_ = y + sn * m[0] + cs * m[1], ez_ = z + m[2];      // torch_trail: shorter flames, more embers
      if (frand() < 20.0f * g_fire_dt) { g_fire_life = 0.5f; fire_spawn(ex_, ey_, ez_, 0.30f); g_fire_life = 1.0f; }
      if (frand() < 16.0f * g_fire_dt) ember_spawn(ex_, ey_, ez_, 0.2f); if (frand() < 6.0f * g_fire_dt) ember_spawn(ex_, ey_, ez_ + 0.1f, 0.16f); }
}

// paper_both: fire / lightning paper on the Blades of Mercy shows on BOTH blades (each blade's mesh is found by the hand bone that carries it)
static void paper_both(const Char *c, float x, float y, float z, float face, int kind, int sw_) {
    float cs = cosf(face), sn = sinf(face), ys = (c == &HUNT && g_lefty) ? -1.0f : 1.0f, rt_ = sw_ ? 70.0f : 7.0f;
    for (uint32_t si = 0; si < c->nS; si++) {
        const HSection *S = &c->sec[si]; if (S->flag != 20 || !S->count) continue;
        int b0 = c->vb[c->idx[S->start] * 4];
        for (int grp = 0; grp < 2; grp++) {
            float cen[3] = { 0, 0, 0 }; int n = 0;
            for (uint32_t k = 0; k < S->count; k += 2) { uint32_t v = c->idx[S->start + k]; if ((c->vb[v * 4] != b0) != grp) continue; const float *p = &c->skinned[v * 5]; cen[0] += p[0]; cen[1] += p[1]; cen[2] += p[2]; n++; }
            if (n < 2) continue; cen[0] /= n; cen[1] /= n; cen[2] /= n;
            float far_[3] = { cen[0], cen[1], cen[2] }, bd = -1.0f;
            for (uint32_t k = 0; k < S->count; k += 2) { uint32_t v = c->idx[S->start + k]; if ((c->vb[v * 4] != b0) != grp) continue; const float *p = &c->skinned[v * 5]; float d = (p[0]-cen[0])*(p[0]-cen[0]) + (p[1]-cen[1])*(p[1]-cen[1]) + (p[2]-cen[2])*(p[2]-cen[2]); if (d > bd) { bd = d; far_[0] = p[0]; far_[1] = p[1]; far_[2] = p[2]; } }
            if (frand() < rt_ * g_fire_dt) {
                float u = -0.8f + 1.8f * frand(), mx = cen[0] + (far_[0] - cen[0]) * u, my = (cen[1] + (far_[1] - cen[1]) * u) * ys, mz = cen[2] + (far_[2] - cen[2]) * u;
                float px_ = x + cs * mx - sn * my, py_ = y + sn * mx + cs * my, pz_ = z + mz;
                if (kind == 1) { fire_spawn_short(px_, py_, pz_, 0.22f); if (frand() < 0.4f) ember_spawn(px_, py_, pz_, 0.12f); if (sw_) glow_add_w(px_, py_, pz_, 1.2f, 0); }
                else { spark_spawn(px_, py_, pz_, 0.2f); if (sw_) glow_add_w(px_, py_, pz_, 1.2f, 1); }
            }
        }
    }
}

static void turn_to(float *face, float target, float step) {
    float d = target - *face;
    while (d >  3.14159265f) d -= 6.28318531f;
    while (d < -3.14159265f) d += 6.28318531f;
    *face += d > step ? step : (d < -step ? -step : d);
}
