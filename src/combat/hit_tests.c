// combat/hit_tests.c: blade position and hit tests
// world-space ends of a character's weapon in its current pose
static void char_blade(const Char *c, float x, float y, float z, float face, float *A, float *B) {
    if (c->wbone < 0) { A[0] = B[0] = x; A[1] = B[1] = y; A[2] = B[2] = z + 1.0f; return; }
    const float *m = c->pose + (size_t)(c->wset && c->hand >= 0 ? c->hand : c->wbone) * 12;
    float cs = cosf(face), sn = sinf(face);
    int dm = c->wset && (c->wds[0] != 0.0f || c->wds[1] != 0.0f || c->wds[2] != 0.0f || c->wde[0] != 0.0f || c->wde[1] != 0.0f || c->wde[2] != 0.0f);      // animations without a damage edge (the cane's) keep the default blade
    for (int k = 0; k < 2; k++) {
        const float *q = dm ? (k ? c->wde : c->wds) : (k ? c->wb : c->wa); float *o = k ? B : A;
        float mx = m[0]*q[0] + m[1]*q[1] + m[2]*q[2] + m[3];
        float my = m[4]*q[0] + m[5]*q[1] + m[6]*q[2] + m[7];
        float mz = m[8]*q[0] + m[9]*q[1] + m[10]*q[2] + m[11];
        if (c == &HUNT && g_lefty) my = -my;      // left_hand: the blade (hits, blood) is on the mirrored side too
        o[0] = x + cs * mx - sn * my; o[1] = y + sn * mx + cs * my; o[2] = z + mz;
    }
}
static void char_pt(const Char *c, float x, float y, float z, float face, const float *q, float *o) {      /* a point fixed in the weapon (given in the rest pose) carried by the hand: where the Moonlight Sword's own blade really is */
    if (c->wbone < 0) { o[0] = x; o[1] = y; o[2] = z + 1.0f; return; }
    const float *m = c->pose + (size_t)(c->wset && c->hand >= 0 ? c->hand : c->wbone) * 12; float cs = cosf(face), sn = sinf(face);
    float mx = m[0]*q[0] + m[1]*q[1] + m[2]*q[2] + m[3], my = m[4]*q[0] + m[5]*q[1] + m[6]*q[2] + m[7], mz = m[8]*q[0] + m[9]*q[1] + m[10]*q[2] + m[11];
    if (c == &HUNT && g_lefty) my = -my;
    o[0] = x + cs * mx - sn * my; o[1] = y + sn * mx + cs * my; o[2] = z + mz;
}
#define VDOT(u,v) ((u)[0]*(v)[0] + (u)[1]*(v)[1] + (u)[2]*(v)[2])
// squared distance between segments p1-q1 and p2-q2
static float seg_seg_d2(const float *p1, const float *q1, const float *p2, const float *q2) {
    float d1[3], d2[3], r[3];
    for (int i = 0; i < 3; i++) { d1[i] = q1[i] - p1[i]; d2[i] = q2[i] - p2[i]; r[i] = p1[i] - p2[i]; }
    float a = VDOT(d1, d1), e = VDOT(d2, d2), f = VDOT(d2, r), s, t;
    if (a < 1e-9f && e < 1e-9f) return VDOT(r, r);
    if (a < 1e-9f) { s = 0; t = f / e; }
    else {
        float c = VDOT(d1, r);
        if (e < 1e-9f) { t = 0; s = -c / a; }
        else {
            float b = VDOT(d1, d2), den = a * e - b * b;
            s = den > 1e-9f ? (b * f - c * e) / den : 0.0f;
            if (s < 0) s = 0; if (s > 1) s = 1;
            t = (b * s + f) / e;
            if (t < 0) { t = 0; s = -c / a; } else if (t > 1) { t = 1; s = (b - c) / a; }
        }
    }
    if (s < 0) s = 0; if (s > 1) s = 1;
    float dd = 0;
    for (int i = 0; i < 3; i++) { float v = (p1[i] + d1[i] * s) - (p2[i] + d2[i] * t); dd += v * v; }
    return dd;
}
// does the blade A-B touch an upright capsule (feet at cx,cy,cz) of radius r?
static int blade_hits_h(const float *A, const float *B, float cx, float cy, float cz, float r, float zlo, float zhi) {
    float p[3] = { cx, cy, cz + zlo }, q[3] = { cx, cy, cz + zhi };
    float rr = r + 0.12f;
    return seg_seg_d2(A, B, p, q) < rr * rr;
}
static int blade_hits(const float *A, const float *B, float cx, float cy, float cz, float r) { return blade_hits_h(A, B, cx, cy, cz, r, 0.25f, 1.45f); }

