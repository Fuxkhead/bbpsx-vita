// world/props.c: boulder, gem and lantern meshes; door, elevator and ladder helpers
static GLuint sphVbo, sphTex; static int sphN;
static void sphere_init(void) {                    // UV sphere (12 x 8) with an earthy 16x16 texture for the boulders
    enum { SEG = 12, RING = 8 };
    static float v[SEG * RING * 6 * 5]; int n = 0;
    for (int r = 0; r < RING; r++) for (int sg = 0; sg < SEG; sg++) {
        float p0 = 3.14159265f * r / RING, p1 = 3.14159265f * (r + 1) / RING, t0 = 6.2831853f * sg / SEG, t1 = 6.2831853f * (sg + 1) / SEG;
        float P[4][3] = { { sinf(p0)*cosf(t0), sinf(p0)*sinf(t0), cosf(p0) }, { sinf(p0)*cosf(t1), sinf(p0)*sinf(t1), cosf(p0) },
                          { sinf(p1)*cosf(t1), sinf(p1)*sinf(t1), cosf(p1) }, { sinf(p1)*cosf(t0), sinf(p1)*sinf(t0), cosf(p1) } };
        float U[4][2] = { { (float)sg / SEG, (float)r / RING }, { (float)(sg + 1) / SEG, (float)r / RING }, { (float)(sg + 1) / SEG, (float)(r + 1) / RING }, { (float)sg / SEG, (float)(r + 1) / RING } };
        static const int I[6] = { 0, 1, 2, 0, 2, 3 };
        for (int k = 0; k < 6; k++) { v[n++] = P[I[k]][0]; v[n++] = P[I[k]][1]; v[n++] = P[I[k]][2]; v[n++] = U[I[k]][0]; v[n++] = U[I[k]][1]; }
    }
    sphN = n / 5;
    glGenBuffers(1, &sphVbo); glBindBuffer(GL_ARRAY_BUFFER, sphVbo); glBufferData(GL_ARRAY_BUFFER, n * sizeof(float), v, GL_STATIC_DRAW);
    uint8_t px[16 * 16 * 4]; uint32_t h = 12345u;
    for (int i = 0; i < 256; i++) {
        h = h * 1664525u + 1013904223u; int nz = (int)((h >> 24) & 31);
        int blk = (((i % 16) / 4) + ((i / 16) / 4)) & 1;                                  // faint brick-ish blocks
        int c = 92 + nz + (blk ? 14 : 0);
        px[i*4] = (uint8_t)(c + 8); px[i*4+1] = (uint8_t)(c - 4); px[i*4+2] = (uint8_t)(c - 20); px[i*4+3] = 255;
    }
    glGenTextures(1, &sphTex); glBindTexture(GL_TEXTURE_2D, sphTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 16, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
}
static void boulder_matrix(float *m, const Boulder *b) {      // translate * roll about the axis across the rolling direction * radius
    float ax = -b->dy, ay = b->dx, c = cosf(b->ang), sn = sinf(b->ang), t = 1.0f - c, R = BOULDER_R;
    memset(m, 0, 16 * sizeof(float));
    m[0] = (c + ax*ax*t) * R;      m[1] = (ax*ay*t) * R;          m[2] = (ay*sn) * R;
    m[4] = (ax*ay*t) * R;          m[5] = (c + ay*ay*t) * R;      m[6] = (-ax*sn) * R;
    m[8] = (-ay*sn) * R;           m[9] = (ax*sn) * R;            m[10] = c * R;
    m[12] = b->x; m[13] = b->y; m[14] = b->z; m[15] = 1.0f;
}

static GLuint gemVbo, gemTex, echoTex, gemCat[8];
static void gem_init(void) {                       // a small faceted gem: octahedron, 4 flat shades picked by u
    static const float P[6][3] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1.5f}, {0,0,-1.5f} };
    static const int F[8][3] = { {0,2,4}, {2,1,4}, {1,3,4}, {3,0,4}, {2,0,5}, {1,2,5}, {3,1,5}, {0,3,5} };
    float v[24 * 5]; int n = 0;
    for (int f = 0; f < 8; f++) for (int k = 0; k < 3; k++) {
        v[n++] = P[F[f][k]][0]; v[n++] = P[F[f][k]][1]; v[n++] = P[F[f][k]][2];
        v[n++] = ((f % 4) + 0.5f) / 4.0f; v[n++] = 0.5f;
    }
    glGenBuffers(1, &gemVbo); glBindBuffer(GL_ARRAY_BUFFER, gemVbo); glBufferData(GL_ARRAY_BUFFER, sizeof v, v, GL_STATIC_DRAW);
    static const uint8_t px[4 * 4] = { 255,236,170,255, 232,190,96,255, 196,150,64,255, 255,250,215,255 };
    { static const uint8_t ex[4 * 4] = { 255,150,140,255, 214,52,60,255, 150,26,44,255, 255,214,200,255 };
      glGenTextures(1, &echoTex); glBindTexture(GL_TEXTURE_2D, echoTex);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 4, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, ex);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); }
    {   // one colour per kind of item: 0 blood vial, 1 bullets, 2 consumable, 3 key (gold), 4 attire, 5 material, 6 other, 7 weapon
        static const uint8_t pal[8][16] = {
            { 255,140,160,255, 220,50,90,255, 140,20,50,255, 255,210,220,255 },
            { 235,240,255,255, 170,185,215,255, 110,125,160,255, 255,255,255,255 },
            { 255,200,120,255, 235,140,50,255, 170,90,30,255, 255,235,190,255 },
            { 255,236,170,255, 232,190,96,255, 196,150,64,255, 255,250,215,255 },
            { 150,240,220,255, 60,180,160,255, 30,110,100,255, 210,255,245,255 },
            { 210,170,255,255, 150,100,230,255, 90,60,160,255, 235,215,255,255 },
            { 240,240,240,255, 190,190,190,255, 130,130,130,255, 255,255,255,255 },
            { 170,220,255,255, 80,150,240,255, 40,90,170,255, 225,240,255,255 } };
        for (int c = 0; c < 8; c++) {
            glGenTextures(1, &gemCat[c]); glBindTexture(GL_TEXTURE_2D, gemCat[c]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 4, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, pal[c]);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }
    }
    glGenTextures(1, &gemTex); glBindTexture(GL_TEXTURE_2D, gemTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 4, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}
static void gem_matrix(float *m, const Pickup *p, float t) {
    float a = t * 2.0f, c = cosf(a) * 0.17f, s = sinf(a) * 0.17f;
    memset(m, 0, 16 * sizeof(float));
    m[0] = c; m[1] = s; m[4] = -s; m[5] = c; m[10] = 0.17f;
    m[12] = p->x; m[13] = p->y; m[14] = p->z + 0.55f + 0.08f * sinf(t * 2.5f); m[15] = 1.0f;
}

static void lamp_init(void) {                       // a unit quad standing in the x/z plane, centred, for the lantern billboards
    static const float v[6 * 5] = { -0.5f,0,-0.5f, 0,1,  0.5f,0,-0.5f, 1,1,  0.5f,0,0.5f, 1,0,  -0.5f,0,-0.5f, 0,1,  0.5f,0,0.5f, 1,0,  -0.5f,0,0.5f, 0,0 };
    glGenBuffers(1, &lampVbo); glBindBuffer(GL_ARRAY_BUFFER, lampVbo); glBufferData(GL_ARRAY_BUFFER, sizeof v, v, GL_STATIC_DRAW);
    static const uint8_t px[2 * 2 * 4] = { 44,46,56,255, 70,74,88,255, 52,54,66,255, 34,36,44,255 };      // dark iron for the post
    glGenTextures(1, &lampPostTex); glBindTexture(GL_TEXTURE_2D, lampPostTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}
static void lamp_matrix(float *m, float x, float y, float z, float w, float h, float fx, float fy) {   // faces the camera about the vertical axis
    float hl = sqrtf(fx * fx + fy * fy), rx = hl > 1e-4f ? fy / hl : 1.0f, ry = hl > 1e-4f ? -fx / hl : 0.0f;
    memset(m, 0, 16 * sizeof(float));
    m[0] = rx * w; m[1] = ry * w; m[5] = 1.0f; m[10] = h; m[12] = x; m[13] = y; m[14] = z; m[15] = 1.0f;
}
static float smooth01(float x) { x = x < 0 ? 0 : (x > 1 ? 1 : x); return x * x * (3.0f - 2.0f * x); }

// swing every leaf of door D open by fraction k (0..1) about its hinge, away from direction (ddx,ddy)
static void door_set(Door *D, float k) {
    for (int i = 0; i < D->nl; i++) {
        DoorLeaf *l = &D->lf[i]; float *m = insts[l->inst].m;
        float a = l->sgn * DOOR_OPEN_ANG * k, c = cosf(a), s = sinf(a);
        for (int col = 0; col < 3; col++) {
            float x = l->base[col*4], y = l->base[col*4+1];
            m[col*4] = c * x - s * y; m[col*4+1] = s * x + c * y; m[col*4+2] = l->base[col*4+2];
        }
        float tx = l->base[12] - l->hx, ty = l->base[13] - l->hy;
        m[12] = l->hx + c * tx - s * ty; m[13] = l->hy + s * tx + c * ty; m[14] = l->base[14];
    }
}
static void door_nocollide(Door *D) {
    for (int i = 0; i < D->nl; i++) {
        DoorLeaf *l = &D->lf[i];
        if (!l->bk && l->cc > 0) { l->bk = malloc((size_t)l->cc * 9 * sizeof(float)); if (l->bk) for (uint32_t t = 0; t < l->cc && l->cs + t < (uint32_t)world.ntris; t++) memcpy(l->bk + t * 9, world.tris[l->cs + t].v, 9 * sizeof(float)); }
        for (uint32_t t = l->cs; t < l->cs + l->cc && t < (uint32_t)world.ntris; t++) {
            float *v = world.tris[t].v; v[0] = 0; v[1] = 0; v[2] = -9999; v[3] = 0.01f; v[4] = 0; v[5] = -9999; v[6] = 0; v[7] = 0.01f; v[8] = -9999;
        }
    }
}
static void door_close(Door *D) {                      // put an opened door back: leaves swing shut and block again
    for (int i = 0; i < D->nl; i++) {
        DoorLeaf *l = &D->lf[i];
        if (l->bk) for (uint32_t t = 0; t < l->cc && l->cs + t < (uint32_t)world.ntris; t++) memcpy(world.tris[l->cs + t].v, l->bk + t * 9, 9 * sizeof(float));
    }
    door_set(D, 0.0f); D->open = 0;
}
// 1 if any horizontal-ish surface (either side) lies over (x,y) with zlo < z < zhi. Used to tell a ledge you can stand on (clear above) from an underside.
static int surf_between(const ColWorld *w, float x, float y, float zlo, float zhi) {
    int c = cw_celly(w, y) * w->gw + cw_cellx(w, x);
    for (int k = w->cellStart[c]; k < w->cellStart[c+1]; k++) {
        const float *t = w->tris[w->items[k]].v;
        float n[3]; tri_normal(t, n);
        if (fabsf(n[2]) < 0.7f) continue;
        float d = (t[4]-t[1])*(t[6]-t[0]) - (t[3]-t[0])*(t[7]-t[1]);
        if (fabsf(d) < 1e-12f) continue;
        float px = x - t[0], py = y - t[1];
        float a = ((t[4]-t[1])*px - (t[3]-t[0])*py) / d, b = ((t[6]-t[0])*py - (t[7]-t[1])*px) / d;
        if (a < -1e-4f || b < -1e-4f || a + b > 1.0001f) continue;
        float z = t[2] + b * (t[5]-t[2]) + a * (t[8]-t[2]);
        if (z > zlo && z < zhi) return 1;
    }
    return 0;
}
static float pt_dist(float x, float y, float a, float b) { return sqrtf((x - a) * (x - a) + (y - b) * (y - b)); }
static void elv_shift(Elevator *E, float dz) {                       // move the car (drawn instance + its collision triangles) up / down by dz
    for (int k = 0; k < E->np; k++) {
        insts[E->p[k].inst].m[14] += dz;
        for (uint32_t t = E->p[k].cs; t < E->p[k].cs + E->p[k].cc && t < (uint32_t)world.ntris; t++) { float *v = world.tris[t].v; v[2] += dz; v[5] += dz; v[8] += dz; }
    }
}
static int near_switch(float x, float y, float z) {
    for (int i = 0; i < nElv; i++) {
        Elevator *E = &elvs[i];
        if (E->dir == 0 && pt_dist(x, y, E->sx, E->sy) < 1.6f && fabsf(z - E->cur) < 1.3f) return i;
    }
    return -1;
}
static int near_door(float x, float y, float z) {
    int best = -1; float bd = IX_RANGE;
    for (int i = 0; i < nDoors; i++) {
        Door *D = &doors_[i]; if (D->open || fabsf(z - D->zc) > 2.5f) continue;
        float d = pt_dist(x, y, D->cx, D->cy);
        for (int k = 0; k < D->nl; k++) {
            float e = pt_dist(x, y, D->lf[k].hx, D->lf[k].hy); if (e < d) d = e;
            e = pt_dist(x, y, D->lf[k].hx + D->lf[k].ux, D->lf[k].hy + D->lf[k].uy); if (e < d) d = e;
        }
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}
static int near_ladder(float x, float y, float z) {
    int best = -1; float bd = LAD_RANGE;
    for (int i = 0; i < nLads; i++) {
        Ladder *L = &lads[i]; if (lad_lock[i]) continue; if (z < L->z0 - 1.7f || z > L->z1 + 0.5f) continue;     // (z0 is the lowest rung: allow standing a little below it)   lad_reach: the clinic ladder's lowest rung is 1.2 m above its floor
        float d = pt_dist(x, y, L->cx, L->cy);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}


