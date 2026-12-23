// world/level.c: level data: loading level_<map>.bin, view culling
#define NO_TEX 0xFFFF
#define DEL_TEX 0xFFFD      // map_delete: a piece the texture editor deleted (texswap line "key part -2"): not drawn, no collision

typedef struct { GLuint vbo, ibo; uint32_t nidx; float mn[3], mx[3]; float *cv; uint16_t *ci; uint32_t nv; uint8_t uvu; } Geom;      // uvu: 0 = not checked, 1 = its texture coordinates leave 0..1 (tiles), 2 = they stay inside 0..1 (one copy of the texture)
static uint8_t *texClampNow;      // wrap_fix: per texture, 1 while it is set to clamp-to-edge
typedef struct { uint32_t geom; uint16_t tex; } Part;
typedef struct { uint16_t nparts; Part *parts; float bc[3], br; } Drawable;      // bc / br: bounding sphere (model space) used for culling
typedef struct { uint32_t draw; float m[16]; } Instance;

static Geom *geoms;
static GLuint *texs;
static uint8_t *texPan;                  // 1 = scrolling texture (water)
static uint8_t *texHasA;      // opaque_fast: 1 = the texture has see-through texels
static float *texAff;                    // per-texture affine amount
static GLuint whiteTex;                  // grey fallback for untextured parts
static Drawable *draws;
static Instance *insts;
static uint32_t nTex, nGeom, nDraw, nInst; static char (*texNm)[56];      // texNm: each texture's lower-case name (texture_editor)
static ColWorld world;
/* obj_editor: map objects moved, turned, copied or deleted in the game (objedit_<map>.txt, or baked in as OBJ_DEF), and each instance's
   collision triangles (ICR1 in the interact file); enemy_placer: creatures added to a map (enemies_<map>.txt, or ENM_DEF) */
typedef struct { char k; int inst, src; float o[3], p[3], yaw, cp[3], cyaw; uint32_t cs, cc; float *bk; } ObjEd;      /* k: 'M' moved, 'C' a copy, 'D' deleted, 'X' a copy taken back; o = where the map first put the object (how it is found again); p, yaw = where it is now and its turn from the map's own; cp, cyaw = where its collision is */
#define OE_MAX 256
static ObjEd g_oe[OE_MAX]; static int g_noe, g_oe_on, g_oe_sel = -1, g_oe_mode, g_oe_applied, g_oe_lastdel = -1; static char g_oe_txt[220];
static uint32_t *g_icr, g_nicr;                        /* per map instance: first collision triangle, how many */
static Instance *g_inst0; static uint32_t g_ninst0;    /* the instances as the map placed them */
typedef struct { int type; float x, y, z, yaw; } EnPl;
#define EP_MAX 48
static EnPl g_ep[EP_MAX]; static int g_nep, g_ep_on, g_ep_sel = -1, g_ep_kind, g_ep_base = -1; static char g_ep_map[48];
static float spawnX, spawnY, spawnZ;     // PlayerStart capsule centre

static uint8_t *buf;
static size_t pos;
static uint32_t rd32(void) { uint32_t v; memcpy(&v, buf + pos, 4); pos += 4; return v; }
static uint16_t rd16(void) { uint16_t v; memcpy(&v, buf + pos, 2); pos += 2; return v; }
static uint8_t  rd8(void)  { return buf[pos++]; }
static float    rdf(void)  { float v; memcpy(&v, buf + pos, 4); pos += 4; return v; }

// Uploads an RGBA texture (nearest filtering). Cut-out textures get coverage-preserving mipmaps.
static void tex_upload(GLuint id, int w, int h, const uint8_t *data) {
    glBindTexture(GL_TEXTURE_2D, id);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        if (mip_has_cutout(data, w * h)) {
            // cut-out texture: coverage-preserving mips, picked per-pixel with no blending (keeps the PS1 look,
            // removes the shimmer / vanishing of thin rails and bars at a distance)
            float target = mip_coverage(data, w * h, 1.f);
            uint8_t *a = malloc((size_t)w * h * 4), *b = malloc((size_t)w * h * 4);
            memcpy(a, data, (size_t)w * h * 4);
            {   // edge_colour: see-through and half-see-through texels carry whatever colour the exporter left behind (often bright); the cut-out edge
                // then shows it as a bright rim. Their colour is replaced by the average of the solid texels around them (alpha is untouched).
                for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
                    const uint8_t *s = data + ((size_t)y * w + x) * 4; if (s[3] >= 250) continue;
                    for (int rr = 1; rr <= 4; rr++) {
                        int n = 0, sr = 0, sg = 0, sb = 0;
                        for (int dy = -rr; dy <= rr; dy++) for (int dx = -rr; dx <= rr; dx++) {
                            if (dx > -rr && dx < rr && dy > -rr && dy < rr) continue;
                            int xx = x + dx, yy = y + dy; if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
                            const uint8_t *q = data + ((size_t)yy * w + xx) * 4; if (q[3] < 250) continue;
                            sr += q[0]; sg += q[1]; sb += q[2]; n++;
                        }
                        if (n) { uint8_t *d = a + ((size_t)y * w + x) * 4; d[0] = (uint8_t)(sr / n); d[1] = (uint8_t)(sg / n); d[2] = (uint8_t)(sb / n); break; }
                    }
                }
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, a);
            }
            int cw = w, ch = h, lvl = 0;
            while (cw > 1 || ch > 1) {
                int nw, nh;
                mip_next(a, cw, ch, b, &nw, &nh, target);
                lvl++;
                glTexImage2D(GL_TEXTURE_2D, lvl, GL_RGBA, nw, nh, 0, GL_RGBA, GL_UNSIGNED_BYTE, b);
                uint8_t *t = a; a = b; b = t; cw = nw; ch = nh;
            }
            free(a); free(b);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST);
        } else {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);   // PS1: no filtering
        }
}

// ---- culling: frustum planes from the view-projection matrix, and a sphere test (+ fog distance: past FOG_END everything is fog colour = the clear colour)
static void frustum_planes(const float *pv, float pl[6][4]) {
    for (int k = 0; k < 6; k++) {
        int axis = k >> 1; float sg = (k & 1) ? -1.0f : 1.0f;
        for (int c = 0; c < 4; c++) pl[k][c] = pv[c * 4 + 3] + sg * pv[c * 4 + axis];
        float l = sqrtf(pl[k][0]*pl[k][0] + pl[k][1]*pl[k][1] + pl[k][2]*pl[k][2]);
        if (l > 1e-8f) for (int c = 0; c < 4; c++) pl[k][c] /= l;
    }
}
static int sph_visible(float cx, float cy, float cz, float r, const float pl[6][4], float ex, float ey, float ez, float fwx, float fwy, float fwz) {
    float dx = cx - ex, dy = cy - ey, dz = cz - ez;
    if (dx*fwx + dy*fwy + dz*fwz - r > FOG_END) return 0;
    for (int k = 0; k < 6; k++) if (pl[k][0]*cx + pl[k][1]*cy + pl[k][2]*cz + pl[k][3] < -r) return 0;
    return 1;
}
static int inst_visible(const Instance *I, const Drawable *d, const float pl[6][4], float ex, float ey, float ez, float fwx, float fwy, float fwz) {
    const float *m = I->m;
    float cx = m[0]*d->bc[0] + m[4]*d->bc[1] + m[8]*d->bc[2] + m[12];
    float cy = m[1]*d->bc[0] + m[5]*d->bc[1] + m[9]*d->bc[2] + m[13];
    float cz = m[2]*d->bc[0] + m[6]*d->bc[1] + m[10]*d->bc[2] + m[14];
    float s0 = m[0]*m[0] + m[1]*m[1] + m[2]*m[2], s1 = m[4]*m[4] + m[5]*m[5] + m[6]*m[6], s2 = m[8]*m[8] + m[9]*m[9] + m[10]*m[10];
    float sc = sqrtf(s0 > s1 ? (s0 > s2 ? s0 : s2) : (s1 > s2 ? s1 : s2));
    float r = d->br * sc + 0.05f;
    float dx = cx - ex, dy = cy - ey, dz = cz - ez;
    if (dx*fwx + dy*fwy + dz*fwz - r > FOG_END) return 0;                  // the shader's fog distance is view depth: past FOG_END it is pure fog colour
    for (int k = 0; k < 6; k++) if (pl[k][0]*cx + pl[k][1]*cy + pl[k][2]*cz + pl[k][3] < -r) return 0;
    return 1;
}
static uint32_t g_cull_drawn, g_cull_total;
static float g_fpl_prev[6][4]; static int g_fpl_ok; static unsigned g_frame_ctr;      // last frame's view frustum: enemies behind you or off-screen are not skinned


static void maplog(const char *fmt, const char *a, const char *b);
#define LVL_POOL (3584u * 1024u)
static uint8_t *g_lvl_pool; static int g_lvl_pool_tried;      /* lvl_pool: the level file is read into a block that is set aside once, at the first map load while the heap is still clean (a 2 MB malloc failed on a fragmented heap and killed the map change) */
static uint8_t *lvl_alloc(long sz) {
    if (!g_lvl_pool_tried) { g_lvl_pool_tried = 1; g_lvl_pool = malloc(LVL_POOL); }
    if (g_lvl_pool && (unsigned long)sz <= LVL_POOL) return g_lvl_pool;
    return malloc(sz);
}
static void lvl_free(uint8_t *p) { if (p && p != g_lvl_pool) free(p); }
static int fopen_exists(const char *p);
static uint32_t *g_lt_off; static uint16_t *g_lt_w, *g_lt_h; static uint32_t g_lt_n;      /* sick_table: where each texture's pixels sit in the level file while it is being read */
static void tbl_capture(const char *path) {      /* sick_table: while a sickroom loads, its table (the one under the other sickroom's note, the same table in the starting sickroom, or one with "table" / "desk" in its texture name) is written to cache_table.bin on the card, made on the Vita from the level file already there, so the chapel can show the same table */
    int s2 = strstr(path, "sickroom2") != NULL; if (!s2 && fopen_exists("ux0:data/bbpsx/cache_table.bin")) return;      /* (the other sickroom's own table is preferred and always rewritten) */
    int best = -1; float bA = 1e9f, bb[6] = { 0 };
    for (uint32_t i = 0; i < nInst; i++) { const Drawable *d = &draws[insts[i].draw]; const float *m = insts[i].m; if (d->nparts < 1 || d->nparts > 8) continue;
        float mn[3] = { 1e30f, 1e30f, 1e30f }, mx[3] = { -1e30f, -1e30f, -1e30f }; int named = 0, nvt = 0, okp = 1;
        for (uint16_t p = 0; p < d->nparts; p++) { const Part *pt = &d->parts[p]; if (pt->geom >= nGeom) { okp = 0; break; } const Geom *g = &geoms[pt->geom]; if (!g->cv || !g->ci) { okp = 0; break; } nvt += (int)g->nv;
            if (pt->tex < nTex && texNm && (strstr(texNm[pt->tex], "table") || strstr(texNm[pt->tex], "desk"))) named = 1;
            for (int c = 0; c < 8; c++) { float q[3] = { (c & 1) ? g->mx[0] : g->mn[0], (c & 2) ? g->mx[1] : g->mn[1], (c & 4) ? g->mx[2] : g->mn[2] };
                for (int k = 0; k < 3; k++) { float w = m[k] * q[0] + m[4 + k] * q[1] + m[8 + k] * q[2] + m[12 + k]; if (w < mn[k]) mn[k] = w; if (w > mx[k]) mx[k] = w; } } }
        if (!okp || nvt > 4000) continue;
        float dx = mx[0] - mn[0], dy = mx[1] - mn[1], dz = mx[2] - mn[2];
        if (dz < 0.5f || dz > 1.25f || dx < 0.35f || dy < 0.35f || dx > 2.6f || dy > 2.6f) continue;
        float tx_ = -25.3f, ty_ = s2 ? 6.08f : -3.63f, mg_ = s2 ? 0.3f : 1.0f;      /* the other sickroom is the starting one mirrored (across y = 1.23, going by the two matching panels), so the same table stands at about -25.3 -3.6 there */
        int under = (s2 || strstr(path, "firstfloorsickroom")) && tx_ > mn[0] - mg_ && tx_ < mx[0] + mg_ && ty_ > mn[1] - mg_ && ty_ < mx[1] + mg_;
        if (!(under || named)) continue;
        float A = dx * dy - (under ? 100.0f : 0.0f); if (A < bA) { bA = A; best = (int)i; bb[0] = mn[0]; bb[1] = mn[1]; bb[2] = mn[2]; bb[3] = mx[0]; bb[4] = mx[1]; bb[5] = mx[2]; } }
    if (best < 0) { maplog("sick table: no table found in %s%s", path, ""); return; }
    const Drawable *d = &draws[insts[best].draw]; const float *m = insts[best].m; float cx = 0.5f * (bb[0] + bb[3]), cy = 0.5f * (bb[1] + bb[4]), cz = bb[2];
    FILE *f = fopen("ux0:data/bbpsx/cache_table.bin", "wb"); if (!f) return;
    uint16_t np = 0; for (uint16_t p = 0; p < d->nparts; p++) if (d->parts[p].tex < g_lt_n && d->parts[p].tex < nTex) np++;
    fwrite("TBL1", 1, 4, f); fwrite(&np, 2, 1, f); { float e_[3] = { bb[3] - bb[0], bb[4] - bb[1], bb[5] - bb[2] }; fwrite(e_, 4, 3, f); }
    for (uint16_t p = 0; p < d->nparts; p++) { const Part *pt = &d->parts[p]; if (pt->tex >= g_lt_n || pt->tex >= nTex) continue; const Geom *g = &geoms[pt->geom];
        uint16_t w = g_lt_w[pt->tex], h = g_lt_h[pt->tex]; fwrite(&w, 2, 1, f); fwrite(&h, 2, 1, f); fwrite(buf + g_lt_off[pt->tex], 4, (size_t)w * h, f);
        uint32_t nv = g->nv, ni = g->nidx; fwrite(&nv, 4, 1, f); fwrite(&ni, 4, 1, f);
        for (uint32_t v = 0; v < nv; v++) { const float *q = g->cv + (size_t)v * 5; float o[5]; for (int k = 0; k < 3; k++) o[k] = m[k] * q[0] + m[4 + k] * q[1] + m[8 + k] * q[2] + m[12 + k]; o[0] -= cx; o[1] -= cy; o[2] -= cz; o[3] = q[3]; o[4] = q[4]; fwrite(o, 4, 5, f); }
        fwrite(g->ci, 2, ni, f); }
    fclose(f);
    { char t_[160]; snprintf(t_, sizeof t_, "sick table: instance %d, %d parts, %.2f x %.2f x %.2f m, saved to cache_table.bin", best, (int)np, bb[3] - bb[0], bb[4] - bb[1], bb[5] - bb[2]); maplog("%s%s", t_, ""); }
}
static int load_level(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    { char t_[64]; snprintf(t_, sizeof t_, "%ld bytes", sz); maplog("load: level file %s%s", t_, ""); }
    buf = lvl_alloc(sz);
    if (!buf) { maplog("load: level file ALLOC FAILED%s%s", "", ""); fclose(f); return 0; }
    { size_t got_ = fread(buf, 1, sz, f); for (int try_ = 0; got_ != (size_t)sz && try_ < 3; try_++) { maplog("load: level file short read, retrying%s%s", "", ""); fseek(f, 0, SEEK_SET); got_ = fread(buf, 1, sz, f); } if (got_ != (size_t)sz) { maplog("load: level file READ FAILED%s%s", "", ""); lvl_free(buf); buf = NULL; fclose(f); return 0; } }
    fclose(f);
    if (memcmp(buf, "BBL2", 4) != 0) { lvl_free(buf); return 0; }     // old BBL1 files: re-run the converter
    pos = 4;
    nTex = rd32(); nGeom = rd32(); nDraw = rd32(); nInst = rd32();
    uint32_t nCol = rd32();
    spawnX = rdf(); spawnY = rdf(); spawnZ = rdf();
    {
        ColTri *ct = malloc((nCol ? nCol : 1) * sizeof(ColTri));
        if (!ct) { lvl_free(buf); return 0; }
        memcpy(ct, buf + pos, (size_t)nCol * sizeof(ColTri));
        pos += (size_t)nCol * sizeof(ColTri);
        maplog("load: collision build%s%s", "", ""); if (!cw_build(&world, ct, (int)nCol)) { lvl_free(buf); return 0; }
    }
    { char t_[64]; snprintf(t_, sizeof t_, "%u textures", (unsigned)nTex); maplog("load: uploading %s%s", t_, ""); }

    texs = calloc(nTex ? nTex : 1, sizeof(GLuint));
    texPan = calloc(nTex ? nTex : 1, 1);
    texAff = calloc(nTex ? nTex : 1, sizeof(float));
    texHasA = calloc(nTex ? nTex : 1, 1); texNm = calloc(nTex ? nTex : 1, 56);
    glGenTextures(nTex, texs); texClampNow = calloc(nTex ? nTex : 1, 1);
    free(g_lt_off); free(g_lt_w); free(g_lt_h); g_lt_n = nTex; g_lt_off = calloc(nTex ? nTex : 1, 4); g_lt_w = calloc(nTex ? nTex : 1, 2); g_lt_h = calloc(nTex ? nTex : 1, 2); if (!g_lt_off || !g_lt_w || !g_lt_h) g_lt_n = 0;      /* sick_table */
    for (uint32_t i = 0; i < nTex; i++) {
        if ((i & 31) == 31) { char t_[48]; snprintf(t_, sizeof t_, "texture %u", (unsigned)i); maplog("load: %s%s", t_, ""); }
        uint8_t nameLen = rd8();
        {   // scrolling textures are recognised by name
            char nm[64]; size_t n = nameLen < 63 ? nameLen : 63;
            for (size_t k = 0; k < n; k++) { char c = (char)buf[pos + k]; nm[k] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
            nm[n] = 0; if (texNm) { strncpy(texNm[i], nm, 55); texNm[i][55] = 0; }
            texPan[i] = strstr(nm, "watertransp") != NULL ? 1 : (strstr(nm, "t_rain") != NULL ? 2 : 0);      // 2 = rain: falls fast
            texAff[i] = strstr(nm, "ladder_metal") != NULL ? LADDER_AFFINE : 0.0f;
        }
        pos += nameLen;
        uint16_t w = rd16(), h = rd16();
        if (i < g_lt_n) { g_lt_off[i] = (uint32_t)pos; g_lt_w[i] = w; g_lt_h[i] = h; }
        glBindTexture(GL_TEXTURE_2D, texs[i]);
        tex_upload(texs[i], w, h, buf + pos);
        for (size_t k = 3; k < (size_t)w * h * 4; k += 4) if (buf[pos + k] < 250) { texHasA[i] = 1; break; }
        pos += (size_t)w * h * 4;
    }

    geoms = calloc(nGeom ? nGeom : 1, sizeof(Geom));
    for (uint32_t i = 0; i < nGeom; i++) {
        uint32_t nv = rd32(), ni = rd32();
        glGenBuffers(1, &geoms[i].vbo);
        glBindBuffer(GL_ARRAY_BUFFER, geoms[i].vbo);
        glBufferData(GL_ARRAY_BUFFER, nv * 20, buf + pos, GL_STATIC_DRAW);
        for (int k = 0; k < 3; k++) { geoms[i].mn[k] = 1e30f; geoms[i].mx[k] = -1e30f; }
        for (uint32_t v = 0; v < nv; v++) {
            float p3[3]; memcpy(p3, buf + pos + (size_t)v * 20, 12);
            for (int k = 0; k < 3; k++) { if (p3[k] < geoms[i].mn[k]) geoms[i].mn[k] = p3[k]; if (p3[k] > geoms[i].mx[k]) geoms[i].mx[k] = p3[k]; }
        }
        geoms[i].nv = nv; geoms[i].cv = malloc((size_t)nv * 20 + 4); if (geoms[i].cv) memcpy(geoms[i].cv, buf + pos, (size_t)nv * 20);
        pos += (size_t)nv * 20;
        glGenBuffers(1, &geoms[i].ibo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, geoms[i].ibo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, ni * 2, buf + pos, GL_STATIC_DRAW);
        geoms[i].ci = malloc((size_t)ni * 2 + 4); if (geoms[i].ci) memcpy(geoms[i].ci, buf + pos, (size_t)ni * 2);
        pos += (size_t)ni * 2;
        geoms[i].nidx = ni;
    }

    draws = calloc(nDraw ? nDraw : 1, sizeof(Drawable));
    for (uint32_t i = 0; i < nDraw; i++) {
        draws[i].nparts = rd16();
        draws[i].parts = calloc(draws[i].nparts ? draws[i].nparts : 1, sizeof(Part));
        for (uint16_t p = 0; p < draws[i].nparts; p++) {
            draws[i].parts[p].geom = rd32();
            draws[i].parts[p].tex = rd16();
        }
        {   // bounding sphere of the whole drawable
            float mn[3] = { 1e30f, 1e30f, 1e30f }, mx[3] = { -1e30f, -1e30f, -1e30f };
            for (uint16_t p = 0; p < draws[i].nparts; p++) {
                const Geom *g = &geoms[draws[i].parts[p].geom];
                for (int k = 0; k < 3; k++) { if (g->mn[k] < mn[k]) mn[k] = g->mn[k]; if (g->mx[k] > mx[k]) mx[k] = g->mx[k]; }
            }
            if (mn[0] > mx[0]) { mn[0] = mn[1] = mn[2] = mx[0] = mx[1] = mx[2] = 0.0f; }
            for (int k = 0; k < 3; k++) draws[i].bc[k] = 0.5f * (mn[k] + mx[k]);
            float dx = mx[0] - mn[0], dy = mx[1] - mn[1], dz = mx[2] - mn[2];
            draws[i].br = 0.5f * sqrtf(dx*dx + dy*dy + dz*dz);
        }
    }

    insts = calloc(nInst ? nInst : 1, sizeof(Instance));
    for (uint32_t i = 0; i < nInst; i++) {
        insts[i].draw = rd32();
        float r[12];
        for (int k = 0; k < 12; k++) r[k] = rdf();
        float *m = insts[i].m;                 // 3x4 row-major -> 4x4 column-major
        m[0] = r[0]; m[1] = r[4]; m[2]  = r[8];  m[3]  = 0;
        m[4] = r[1]; m[5] = r[5]; m[6]  = r[9];  m[7]  = 0;
        m[8] = r[2]; m[9] = r[6]; m[10] = r[10]; m[11] = 0;
        m[12] = r[3]; m[13] = r[7]; m[14] = r[11]; m[15] = 1;
    }
    if (strstr(path, "sickroom") && !fopen_exists("ux0:data/bbpsx/no_sicktable.txt")) tbl_capture(path);      /* sick_table */
    free(g_inst0); g_inst0 = malloc((nInst ? nInst : 1) * sizeof(Instance)); g_ninst0 = g_inst0 ? nInst : 0; if (g_inst0) memcpy(g_inst0, insts, nInst * sizeof(Instance));      /* obj_editor */
    for (int k = 0; k < g_noe; k++) { free(g_oe[k].bk); g_oe[k].bk = NULL; } g_noe = 0; g_oe_sel = -1; g_oe_lastdel = -1; g_oe_applied = 0; free(g_icr); g_icr = NULL; g_nicr = 0;
    lvl_free(buf);
    return 1;
}


