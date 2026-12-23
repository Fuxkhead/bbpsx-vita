// core/math_config.c: matrices, config.txt, stick dead zone
static void look_at_mat(float *m, float ex, float ey, float ez, float fx, float fy, float fz) {
    // up = +Z. f is the (normalised) forward vector.
    float sx = fy * 1 - fz * 0, sy = fz * 0 - fx * 1, sz = 0;     // s = f x up
    float sl = sqrtf(sx*sx + sy*sy + sz*sz); if (sl < 1e-6f) sl = 1e-6f;
    sx /= sl; sy /= sl; sz /= sl;
    float ux = sy * fz - sz * fy, uy = sz * fx - sx * fz, uz = sx * fy - sy * fx;
    float t[16] = {
        sx, ux, -fx, 0,
        sy, uy, -fy, 0,
        sz, uz, -fz, 0,
        -(sx*ex + sy*ey + sz*ez), -(ux*ex + uy*ey + uz*ez), (fx*ex + fy*ey + fz*ez), 1
    };
    memcpy(m, t, sizeof(t));
}

static void look_at(float ex, float ey, float ez, float fx, float fy, float fz) {
    float m[16];
    look_at_mat(m, ex, ey, ez, fx, fy, fz);
    glLoadMatrixf(m);
}

// column-major 4x4: out = a * b
static void mat_mul(float *out, const float *a, const float *b) {
    float r[16];
    for (int c = 0; c < 4; c++)
        for (int rI = 0; rI < 4; rI++) {
            float v = 0;
            for (int k = 0; k < 4; k++) v += a[k * 4 + rI] * b[c * 4 + k];
            r[c * 4 + rI] = v;
        }
    memcpy(out, r, sizeof(r));
}

static void frustum_mat(float *m, float l, float r, float b, float t, float n, float f) {
    memset(m, 0, 16 * sizeof(float));
    m[0] = 2 * n / (r - l);  m[5] = 2 * n / (t - b);
    m[8] = (r + l) / (r - l); m[9] = (t + b) / (t - b);
    m[10] = -(f + n) / (f - n); m[11] = -1;
    m[14] = -2 * f * n / (f - n);
}

// config.txt:  resolution = native | half | ps1 | <width>x<height>
//              snap       = on | off      (PS1 vertex wobble, D-pad left also toggles it in game)
static float g_tbias = 1.0f;      // tex_bias: every texture gets its own tiny depth offset, so where two textures share a plane (a ceiling layered under a beam pattern) the same one always wins instead of both flickering. tbias.txt: 0 = off, negative = the other texture wins, bigger = stronger
static float g_near = 0.15f;      // near plane (m): the larger it is the better the depth buffer separates surfaces that nearly touch (flicker). near.txt overrides (0.05 .. 0.5)
static int cfg_snap = 0;      // vertex snapping is off unless the System menu / the config turns it on
static void load_config(void) {
    FILE *f = fopen(CONFIG_PATH, "r");
    if (!f) {                                   // first run: write a commented default so it can be edited
        f = fopen(CONFIG_PATH, "w");
        if (f) {
            fputs("# BBPSX settings (edit, save, restart the game)\n"
                  "# resolution: native (960x544), half (480x272), ps1 (320x182), ps1hud / halfhud (3D at PS1 / half size with a native HUD, halfhud is the default), or WIDTHxHEIGHT\n"
                  "resolution = halfhud\n"
                  "# snap: on = PS1 vertex wobble, off = steady vertices\n"
                  "snap = on\n", f);
            fclose(f);
        }
        return;
    }
    char line[128];
    while (fgets(line, sizeof line, f)) {
        char key[32], val[64];
        if (line[0] == '#' || sscanf(line, " %31[a-z] = %63s", key, val) != 2) continue;
        if (!strcmp(key, "resolution")) {
            int w, h;
            if (!strcmp(val, "native"))      { RES_W = 960; RES_H = 544; }
            else if (!strcmp(val, "half"))   { RES_W = 480; RES_H = 272; }
            else if (!strcmp(val, "ps1"))    { RES_W = 320; RES_H = 182; }
            else if (!strcmp(val, "ps1hud")) { RES_W = 960; RES_H = 544; g_lowfb = 1; g_r3w = 320; g_r3h = 182; }      /* PS1 resolution 3D, native HUD and menus */
            else if (!strcmp(val, "halfhud")) { RES_W = 960; RES_H = 544; g_lowfb = 1; g_r3w = 480; g_r3h = 272; }
            else if (sscanf(val, "%dx%d", &w, &h) == 2 && w >= 160 && w <= 960 && h >= 90 && h <= 544) { RES_W = w; RES_H = h; }
        } else if (!strcmp(key, "snap")) {
            cfg_snap = 0;      // snap_off: whatever the config file says, vertex snapping starts off (the System menu row turns it on)
        }
    }
    fclose(f);
}

static float dz(int v) {                       // stick 0..255 -> -1..1 with deadzone
    float f = (v - 128) / 128.0f;
    return fabsf(f) < 0.15f ? 0.0f : f;
}


