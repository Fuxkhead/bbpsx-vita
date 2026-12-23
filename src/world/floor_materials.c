// world/floor_materials.c: floor materials
// ---- floor materials: floor_<map>.bin (written by convert_level.py) lists the wooden and watery triangles; class 1 = wood, 2 = water
typedef struct { int c; float v[9]; } FloorTri;
static FloorTri *g_ftri; static int g_nftri;
static void floor_free(void) { free(g_ftri); g_ftri = NULL; g_nftri = 0; }
static void floor_load(const char *name) {
    floor_free();
    char p1[160], p2[160]; snprintf(p1, sizeof p1, "ux0:data/bbpsx/floor_%s.bin", name); snprintf(p2, sizeof p2, "app0:floor_%s.bin", name);
    FILE *f = fopen(p1, "rb"); if (!f) f = fopen(p2, "rb"); if (!f) return;
    char mg[4]; uint32_t n = 0;
    if (fread(mg, 1, 4, f) == 4 && !memcmp(mg, "FLR1", 4) && fread(&n, 4, 1, f) == 1 && n > 0 && n < 400000) {
        g_ftri = (FloorTri *)malloc(n * sizeof(FloorTri));
        if (g_ftri) { for (uint32_t i = 0; i < n; i++) { uint32_t c; if (fread(&c, 4, 1, f) != 1 || fread(g_ftri[i].v, 4, 9, f) != 9) { n = i; break; } g_ftri[i].c = (int)c; } g_nftri = (int)n; }
    }
    fclose(f);
}
static int floor_class_at(float x, float y, float z) {            // 0 stone, 1 wood underfoot, 2 standing in water
    int best = 0;
    for (int i = 0; i < g_nftri; i++) {
        const float *v = g_ftri[i].v;
        float mnx = fminf(v[0], fminf(v[3], v[6])), mxx = fmaxf(v[0], fmaxf(v[3], v[6])); if (x < mnx || x > mxx) continue;
        float mny = fminf(v[1], fminf(v[4], v[7])), mxy = fmaxf(v[1], fmaxf(v[4], v[7])); if (y < mny || y > mxy) continue;
        float d = (v[3] - v[0]) * (v[7] - v[1]) - (v[6] - v[0]) * (v[4] - v[1]); if (fabsf(d) < 1e-6f) continue;
        float a = ((x - v[0]) * (v[7] - v[1]) - (v[6] - v[0]) * (y - v[1])) / d, b = ((v[3] - v[0]) * (y - v[1]) - (x - v[0]) * (v[4] - v[1])) / d;
        if (a < 0.0f || b < 0.0f || a + b > 1.0f) continue;
        float tz = v[2] + a * (v[5] - v[2]) + b * (v[8] - v[2]);
        if (g_ftri[i].c == 2) { if (z < tz + 0.35f && z > tz - 2.0f) return 2; }
        else if (fabsf(z - tz) < 0.4f) best = 1;
    }
    return best;
}
