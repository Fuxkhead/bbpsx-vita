// combat/lockon.c: lock-on targets, Moon Presence shape
// ---- lock-on target selection
static float wrap_pi(float a) { while (a > 3.14159265f) a -= 6.28318531f; while (a < -3.14159265f) a += 6.28318531f; return a; }
// where a lock-on aims: pt 0 = the body; on the Cleric Beast 1 = head, 2 = left leg, 3 = right leg
#define AMYG_LP_X (0.5f)      /* the rear lock-on spot in the model's rest pose: just above his hips (the hind legs hang from z ~1.7 at the back) */
#define AMYG_LP_Z 2.0f
static int g_amyg_on;      // the Amygdala test model is loaded in place of the Cleric Beast: its lock-on follows the body through the jump
static int en_lp_count(int i) { return (ENS[i].type == 4 && cb_map() && ENS[i].state != E_DEAD) ? 2 : 1; }
static int en_bone_world(const Enemy *e, int k, float *x, float *y, float *z) {       // where the lock-on bone k (0 head, 1/2 feet) is in the world; 0 if it has none
    if (g_cb_lpb[k] < 0 || !e->ch.pose) return 0;
    const float *m = e->ch.pose + (size_t)g_cb_lpb[k] * 12, *r = g_cb_lpr[k];
    float lx = m[0] * r[0] + m[1] * r[1] + m[2] * r[2] + m[3], ly = m[4] * r[0] + m[5] * r[1] + m[6] * r[2] + m[7], lz = m[8] * r[0] + m[9] * r[1] + m[10] * r[2] + m[11];
    float cs = cosf(e->face + e->yaw_off), sn = sinf(e->face + e->yaw_off);
    *x = e->p.x + cs * lx - sn * ly; *y = e->p.y + sn * lx + cs * ly; *z = e->p.z + lz; return 1;
}
static int g_lock_origin = -1;      /* lock_model: lock_origin.txt on the card turns it off (the old behaviour: the lock-on sits on the enemy's origin) */
static void en_lockpoint(int i, int pt, float *x, float *y, float *z) {
    const Enemy *e = &ENS[i]; if (g_lock_origin < 0) g_lock_origin = file_exists_("ux0:data/bbpsx/lock_origin.txt") ? 1 : 0;
    *x = e->p.x; *y = e->p.y; *z = e->p.z + e->cz; int cen_ = 0;
    int gb_ = e->type == 4 && (gh_map() || !strcasecmp(cur_map, "gascoignearena"));      /* lock_body: Father Gascoigne and Gehrman follow their body again, but only the body: their weapons (the long axe, the scythe) pulled the middle away from them */
    if (e->ch.skinned && e->ch.nV > 16 && (e->type != 4 || gb_) && !g_lock_origin) {      /* lock_model: the lock-on sits on the middle of the model as it is drawn this frame (its root can lag behind a lunge or a roll), not on its origin */
        double sx_ = 0.0, sy_ = 0.0; int n_ = 0; for (uint32_t v_ = 0; v_ < e->ch.nV; v_ += 4) { if (gb_ && e->ch.vb) { int b_ = e->ch.vb[v_ * 4]; if (b_ == e->ch.wbone || b_ == e->ch.hand || (e->ch.lmb && b_ < (int)e->ch.nB && e->ch.lmb[b_] != 0)) continue; } const float *q_ = &e->ch.skinned[v_ * 5]; sx_ += q_[0]; sy_ += q_[1]; n_++; }      /* (for the two of them: no weapon or hand verts, and only the trunk when the file says which bones are limbs) */
        if (n_ > 0) { float lx_ = (float)(sx_ / n_), ly_ = (float)(sy_ / n_), cs0_ = cosf(e->face + e->yaw_off), sn0_ = sinf(e->face + e->yaw_off), wx0_ = e->p.x + cs0_ * lx_ - sn0_ * ly_, wy0_ = e->p.y + sn0_ * lx_ + cs0_ * ly_;
            if (hypotf(wx0_ - e->p.x, wy0_ - e->p.y) < (gb_ ? 1.5f : 3.0f)) { *x = wx0_; *y = wy0_; cen_ = 1; } } }
    if (g_amyg_on && e->type == 4 && e->ch.pose && e->ch.nAt >= 4 && pt <= 1) {      // Amygdala: point 1 = the middle of his body (the posed spine_2 attachment, it rises and travels with him), point 0 = low at the back, between the hind legs and the tail
        float lx, ly, lz;
        if (pt == 1) { const float *m = e->ch.pose + (size_t)(e->ch.nB + 3) * 12; lx = m[3]; ly = m[7]; lz = m[11]; }
        else { const float *m = e->ch.pose, rx = AMYG_LP_X, ry = 0.0f, rz = AMYG_LP_Z; lx = m[0] * rx + m[1] * ry + m[2] * rz + m[3]; ly = m[4] * rx + m[5] * ry + m[6] * rz + m[7]; lz = m[8] * rx + m[9] * ry + m[10] * rz + m[11]; }
        float cs_ = cosf(e->face + e->yaw_off), sn_ = sinf(e->face + e->yaw_off);
        float wx_ = e->p.x + cs_ * lx - sn_ * ly, wy_ = e->p.y + sn_ * lx + cs_ * ly, wz_ = e->p.z + lz;
        if (hypotf(wx_ - e->p.x, wy_ - e->p.y) < 6.0f && wz_ > e->p.z - 0.2f && wz_ < e->p.z + 8.0f) { *x = wx_; *y = wy_; *z = wz_; return; }
    }
    if (e->type == 5 && pt <= 0 && !cen_) { float wa_ = e->face + e->yaw_off; *x += cosf(wa_) * 0.8f; *y += sinf(wa_) * 0.8f; *z += 0.1f; }      // werewolf: the lock-on sat on its rump (its origin); it hangs in the middle of the body now
    if (pt <= 0 || pt >= en_lp_count(i)) return;
    float cs = cosf(e->face), sn = sinf(e->face), bx, by, bz, cx, cy, cz;
    if (pt == 1) {                                                        // the head: its bone if that gives a sensible spot, otherwise high up in front of him
        if (en_bone_world(e, 0, &bx, &by, &bz) && bz > e->p.z + 1.8f && bz < e->p.z + (g_amyg_on ? 8.0f : 4.2f)) { *x = bx; *y = by; *z = bz; return; }
        *x = e->p.x + cs * 0.9f; *y = e->p.y + sn * 0.9f; *z = e->p.z + 2.9f; return;
    }
}
/* ---- moon_shape: the Moon Presence is solid where his body really is, not a big round pillar. You are pushed out of the parts of him that are at your height (his legs, tails, a low-hanging arm) and can walk under whatever is above your head; your blade hits wherever it touches him, the tails and legs included */
static int moon_shape_on(void) { return EN.type == 4 && ((moon_map() && g_moon_have) || (rl_map() && g_rom_have)) && EN.state != E_DEAD && ENEMY.skinned && ENEMY.nV > 0; }
static int moon_blade_hit(const float *A, const float *B) {
    if (!moon_shape_on()) return 0;
    float cs = cosf(EN.face), sn = sinf(EN.face), a[3], d[3];
    { float ax = A[0] - EN.p.x, ay = A[1] - EN.p.y, bx = B[0] - EN.p.x, by = B[1] - EN.p.y; a[0] = ax * cs + ay * sn; a[1] = -ax * sn + ay * cs; a[2] = A[2] - EN.p.z; d[0] = bx * cs + by * sn - a[0]; d[1] = -bx * sn + by * cs - a[1]; d[2] = B[2] - EN.p.z - a[2]; }
    float l2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2]; if (l2 < 1e-6f) return 0;
    float mx = a[0] + d[0] * 0.5f, my = a[1] + d[1] * 0.5f, mz = a[2] + d[2] * 0.5f, rr = sqrtf(l2) * 0.5f + 0.4f;
    for (uint32_t v = 0; v < ENEMY.nV; v += 3) {
        const float *q = &ENEMY.skinned[v * 5]; float wx = q[0] - a[0], wy = q[1] - a[1], wz = q[2] - a[2];
        if (fabsf(q[0] - mx) > rr || fabsf(q[1] - my) > rr || fabsf(q[2] - mz) > rr) continue;
        float t = (wx * d[0] + wy * d[1] + wz * d[2]) / l2; if (t < 0.0f) t = 0.0f; if (t > 1.0f) t = 1.0f;
        float ex = wx - d[0] * t, ey = wy - d[1] * t, ez = wz - d[2] * t;
        if (ex * ex + ey * ey + ez * ez < 0.38f * 0.38f) return 1;
    }
    return 0;
}
static void moon_push(float *px, float *py, float pz) {
    float cs = cosf(EN.face), sn = sinf(EN.face), wx = *px - EN.p.x, wy = *py - EN.p.y, lx = wx * cs + wy * sn, ly = -wx * sn + wy * cs, lz = pz - EN.p.z, r = 0.5f, best = r * r, bx = 0.0f, by = 0.0f; int hit = 0;
    for (uint32_t v = 0; v < ENEMY.nV; v += 2) {
        const float *q = &ENEMY.skinned[v * 5]; float dz = q[2] - lz; if (dz < 0.2f || dz > 1.7f) continue;      /* only what is between your shins and your head */
        float dx = lx - q[0], dy = ly - q[1]; if (fabsf(dx) > r || fabsf(dy) > r) continue;
        float d2 = dx * dx + dy * dy; if (d2 < best) { best = d2; bx = dx; by = dy; hit = 1; }
    }
    if (!hit) return;
    float d = sqrtf(best); if (d < 1e-3f) { bx = lx; by = ly; d = sqrtf(bx * bx + by * by); if (d < 1e-3f) { bx = 1.0f; by = 0.0f; d = 1.0f; } }
    float push = r - d; if (push > 0.1f) push = 0.1f;      /* (a step at a time: no sudden throw when a leg swings into you) */
    lx = bx / d * push; ly = by / d * push; *px += lx * cs - ly * sn; *py += lx * sn + ly * cs;
}
// does the player's blade (A to B) touch one of the Cleric Beast's lock-on points (head, legs)? Then it counts as a hit even if the body cylinder missed.
static int blade_hits_lockpts(const float *A, const float *B, int i) {
    int n = en_lp_count(i); if (n < 2) return 0;
    for (int pt = 1; pt < n; pt++) {
        float px, py, pz; en_lockpoint(i, pt, &px, &py, &pz);
        float d[3] = { B[0] - A[0], B[1] - A[1], B[2] - A[2] }, w[3] = { px - A[0], py - A[1], pz - A[2] };
        float l2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2], t = l2 > 1e-6f ? (w[0] * d[0] + w[1] * d[1] + w[2] * d[2]) / l2 : 0.0f;
        if (t < 0.0f) t = 0.0f; if (t > 1.0f) t = 1.0f;
        float qx = A[0] + d[0] * t - px, qy = A[1] + d[1] * t - py, qz = A[2] + d[2] * t - pz;
        if (qx * qx + qy * qy + qz * qz < 0.9f * 0.9f) return 1;
    }
    return 0;
}
// alive, close enough and in line of sight
static int en_targetable(int i, const Player *pl, float maxd) {
    const Enemy *e = &ENS[i];
    if (e->state == E_DEAD || e->ally || (EN_NPC(e->type) && !e->hostile)) return 0;
    float dx = e->p.x - pl->x, dy = e->p.y - pl->y, dz_ = e->p.z + e->cz - (pl->z + 1.4f), d = sqrtf(dx * dx + dy * dy);
    if (d > maxd || d < 0.05f) return 0;
    float o[3] = { pl->x, pl->y, pl->z + 1.4f }, v[3] = { dx, dy, dz_ }, th, l3 = sqrtf(dx * dx + dy * dy + dz_ * dz_);
    v[0] /= l3; v[1] /= l3; v[2] /= l3;
    return !cw_raycast(&world, o, v, l3 - 0.4f, &th);
}
// the enemy closest to the camera's line of sight (the one you're looking at)
static int en_pick(const Player *pl, float yaw) {
    int best = -1; float bd = 1e9f;
    for (int i = 0; i < NUM_ENEMIES; i++) {
        if (!en_targetable(i, pl, LOCK_RANGE)) continue;
        float d = fabsf(wrap_pi(atan2f(ENS[i].p.y - pl->y, ENS[i].p.x - pl->x) - yaw));
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}
// the next target to the right (dir > 0) or left (dir < 0) of the current one, as seen from the player
static int en_switch(int cur, int dir, const Player *pl) {
    float cb = atan2f(ENS[cur].p.y - pl->y, ENS[cur].p.x - pl->x), bd = 1e9f; int best = cur;
    for (int i = 0; i < NUM_ENEMIES; i++) {
        if (i == cur || !en_targetable(i, pl, LOCK_RANGE)) continue;
        float off = wrap_pi(atan2f(ENS[i].p.y - pl->y, ENS[i].p.x - pl->x) - cb);   // > 0 = counter-clockwise = to the left
        if (dir > 0) off = -off;
        if (off > 0.02f && off < bd) { bd = off; best = i; }
    }
    return best;
}

