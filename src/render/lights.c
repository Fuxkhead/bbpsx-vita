// render/lights.c: point-light shader and light gathering
// ---- light_shader: real per-pixel point lights on the static world (baked chunks). The nearest few fires / lanterns / torches / Molotovs light the walls and floor around them; lit shader = the dithered-fog shader plus the world position of each pixel.
static const char *ps1_vert_src_l =
    "uniform float4x4 wvp;\n"
    "uniform float2 snapHalf;\n"
    "uniform float2 uvOffset;\n"
    "void main(\n"
    "    float3 aPos,\n"
    "    float2 aUV,\n"
    "    float4 out vPosition : POSITION,\n"
    "    float2 out vUV : TEXCOORD0,\n"
    "    float3 out vAff : TEXCOORD1,\n"
    "    float out vDist : TEXCOORD2,\n"
    "    float2 out vClip : TEXCOORD3,\n"
    "    float3 out vWorld : TEXCOORD4\n"
    ") {\n"
    "    float4 p = mul(float4(aPos, 1.0f), wvp);\n"
    "    if (snapHalf.x > 0.0f && p.w > 0.05f) {\n"
    "        float2 ndc = p.xy / p.w;\n"
    "        ndc = floor(ndc * snapHalf + 0.5f) / snapHalf;\n"
    "        p.xy = ndc * p.w;\n"
    "    }\n"
    "    float2 uv = aUV + uvOffset;\n"
    "    vPosition = p;\n"
    "    vUV = uv;\n"
    "    vAff = float3(uv * p.w, p.w);\n"
    "    vDist = p.w;\n"
    "    vClip = p.xy;\n"
    "    vWorld = aPos;\n"
    "}\n";
#define LIT_UNIFORMS \
    "uniform float4 uLP0;\nuniform float4 uLP1;\nuniform float4 uLP2;\nuniform float4 uLP3;\n" \
    "uniform float3 uLC0;\nuniform float3 uLC1;\nuniform float3 uLC2;\nuniform float3 uLC3;\nuniform float uAmb;\n"
#define LIT_BODY \
    "    float3 lt = float3(uAmb, uAmb, uAmb);\n" \
    "    float3 dv; float la;\n" \
    "    dv = vWorld - uLP0.xyz; la = saturate(1.0f - dot(dv, dv) / max(uLP0.w * uLP0.w, 0.0001f)); lt += uLC0 * (la * la);\n" \
    "    dv = vWorld - uLP1.xyz; la = saturate(1.0f - dot(dv, dv) / max(uLP1.w * uLP1.w, 0.0001f)); lt += uLC1 * (la * la);\n" \
    "    dv = vWorld - uLP2.xyz; la = saturate(1.0f - dot(dv, dv) / max(uLP2.w * uLP2.w, 0.0001f)); lt += uLC2 * (la * la);\n" \
    "    dv = vWorld - uLP3.xyz; la = saturate(1.0f - dot(dv, dv) / max(uLP3.w * uLP3.w, 0.0001f)); lt += uLC3 * (la * la);\n" \
    "    c.rgb = saturate(c.rgb * lt);\n"
static const char *ps1_frag_src_dl =
    "uniform sampler2D tex;\n"
    "uniform float4 fogColor;\n"
    "uniform float2 fogRange;\n"
    "uniform float affineAmt;\n"
    "uniform float alphaCut;\n"
    LIT_UNIFORMS
    "float4 main(\n"
    "    float2 vUV : TEXCOORD0,\n"
    "    float3 vAff : TEXCOORD1,\n"
    "    float vDist : TEXCOORD2,\n"
    "    float2 vClip : TEXCOORD3,\n"
    "    float3 vWorld : TEXCOORD4\n"
    ") {\n"
    "    float2 uv = lerp(vUV, vAff.xy / vAff.z, affineAmt);\n"
    "    float4 c = tex2D(tex, uv);\n"
    "    if (c.a <= alphaCut) discard;\n"
    LIT_BODY
    "    float f = saturate((vDist - fogRange.x) * fogRange.y);\n"
    "    if (f <= 0.0f) return float4(c.rgb, 1.0f);\n"
    "    float2 px = floor(vClip / max(vDist, 0.05f) * float2(240.0f, 136.0f));\n"
    "    float2 cc = floor(frac(px * 0.25f) * 4.0f + 0.5f);\n"
    "    float x0 = fmod(cc.x, 2.0f), x1 = floor(cc.x * 0.5f), y0 = fmod(cc.y, 2.0f), y1 = floor(cc.y * 0.5f);\n"
    "    float d = (abs(x0 - y0) * 8.0f + y0 * 4.0f + abs(x1 - y1) * 2.0f + y1 + 0.5f) / 16.0f;\n"
    "    float fq = min(floor(f * 4.0f + d) * 0.25f, 1.0f);\n"
    "    return float4(lerp(c.rgb, fogColor.rgb, fq), 1.0f);\n"
    "}\n";
static const char *ps1_frag_src_odl =
    "uniform sampler2D tex;\n"
    "uniform float4 fogColor;\n"
    "uniform float2 fogRange;\n"
    LIT_UNIFORMS
    "float4 main(\n"
    "    float2 vUV : TEXCOORD0,\n"
    "    float3 vAff : TEXCOORD1,\n"
    "    float vDist : TEXCOORD2,\n"
    "    float2 vClip : TEXCOORD3,\n"
    "    float3 vWorld : TEXCOORD4\n"
    ") {\n"
    "    float4 c = tex2D(tex, vUV);\n"
    LIT_BODY
    "    float f = saturate((vDist - fogRange.x) * fogRange.y);\n"
    "    if (f <= 0.0f) return float4(c.rgb, 1.0f);\n"
    "    float2 px = floor(vClip / max(vDist, 0.05f) * float2(240.0f, 136.0f));\n"
    "    float2 cc = floor(frac(px * 0.25f) * 4.0f + 0.5f);\n"
    "    float x0 = fmod(cc.x, 2.0f), x1 = floor(cc.x * 0.5f), y0 = fmod(cc.y, 2.0f), y1 = floor(cc.y * 0.5f);\n"
    "    float d = (abs(x0 - y0) * 8.0f + y0 * 4.0f + abs(x1 - y1) * 2.0f + y1 + 0.5f) / 16.0f;\n"
    "    float fq = min(floor(f * 4.0f + d) * 0.25f, 1.0f);\n"
    "    return float4(lerp(c.rgb, fogColor.rgb, fq), 1.0f);\n"
    "}\n";
static int lit_build(PS1Shader *s, GLint *u, const char *vsrc, const char *fsrc) {      // the lit programs: the usual uniforms plus 4 lights (position + radius, colour) and the ambient level
    if (!ps1_build_src(s, vsrc, fsrc)) return 0;
    static const char *N[9] = { "uLP0", "uLP1", "uLP2", "uLP3", "uLC0", "uLC1", "uLC2", "uLC3", "uAmb" };
    for (int i = 0; i < 9; i++) u[i] = glGetUniformLocation(s->prog, N[i]);
    return 1;
}
static float g_Lp[4][4], g_Lc[4][3], g_lit_amb = 0.7f, g_lit_int = 0.9f; static int g_lit_user = 1, g_lit_okv = 0;      // g_lit_user: the LIGHTING row in the pause menu (light.txt); g_lit_okv: the lit programs compiled
static int lit_gather_raw(float ex, float ey, float ez) {      // the 4 glows that matter most to this view become lights; returns how many
    int idx[4] = { -1, -1, -1, -1 }; float sc[4] = { 1e9f, 1e9f, 1e9f, 1e9f }; int n = 0;
    for (int i = 0; i < GLOW_MAX; i++) {
        const Glow *g = &g_gl[i]; if (g->life <= 0.0f || g->r < 0.9f) continue;
        float dx = g->x - ex, dy = g->y - ey, dz = g->z - ez, R = g->r * 2.6f, s = (dx * dx + dy * dy + dz * dz) / (R * R);      // nearest in units of its own reach
        int slot = -1; for (int k = 0; k < 4; k++) if (idx[k] < 0 || s < sc[k]) { if (slot < 0 || sc[k] > sc[slot]) slot = k; }
        if (slot >= 0) { idx[slot] = i; sc[slot] = s; }
    }
    for (int k = 0; k < 4; k++) {
        if (idx[k] < 0) { g_Lp[k][0] = g_Lp[k][1] = g_Lp[k][2] = 0.0f; g_Lp[k][3] = 0.0f; g_Lc[k][0] = g_Lc[k][1] = g_Lc[k][2] = 0.0f; continue; }
        const Glow *g = &g_gl[idx[k]]; float ph = g->x * 3.1f + g->y * 5.3f, fl = 1.0f + 0.10f * sinf(g_glow_t * 11.0f + ph) + 0.06f * sinf(g_glow_t * 23.0f + ph * 1.7f), fade = g->life > 0.12f ? 1.0f : g->life / 0.12f, I = g_lit_int * fl * fade;
        g_Lp[k][0] = g->x; g_Lp[k][1] = g->y; g_Lp[k][2] = g->z; g_Lp[k][3] = g->r * 2.6f * (0.97f + 0.03f * fl);
        if (g->b) { g_Lc[k][0] = 0.28f * I; g_Lc[k][1] = 0.55f * I; g_Lc[k][2] = 1.0f * I; } else { g_Lc[k][0] = 1.0f * I; g_Lc[k][1] = 0.58f * I; g_Lc[k][2] = 0.24f * I; }
        n++;
    }
    return n;
}
/* lit_smooth: lights fade in and out instead of popping when the nearest-four set changes (a flame dying, a new torch coming into reach), and a light that moves keeps its slot */
static int lit_gather(float ex, float ey, float ez) {
    lit_gather_raw(ex, ey, ez);
    static struct { float p[4], c[3], a; int on, tgt; } T[8];
    int seen[8] = { 0 };
    for (int k = 0; k < 4; k++) {
        if (g_Lp[k][3] <= 0.0f) continue;
        int jb = -1; float bd = 1.0f;
        for (int q = 0; q < 8; q++) if (T[q].on && !seen[q]) { float dx = T[q].p[0] - g_Lp[k][0], dy = T[q].p[1] - g_Lp[k][1], dz = T[q].p[2] - g_Lp[k][2], d = dx * dx + dy * dy + dz * dz; if (d < bd) { bd = d; jb = q; } }
        if (jb < 0) { float la = 2.0f; for (int q = 0; q < 8; q++) { if (!T[q].on) { jb = q; break; } if (T[q].a < la && !seen[q]) { la = T[q].a; jb = q; } } if (jb < 0) continue; T[jb].on = 1; T[jb].a = 0.0f; }
        for (int c = 0; c < 4; c++) T[jb].p[c] = g_Lp[k][c]; for (int c = 0; c < 3; c++) T[jb].c[c] = g_Lc[k][c];
        T[jb].tgt = 1; seen[jb] = 1;
    }
    for (int q = 0; q < 8; q++) { if (!T[q].on) continue; if (!seen[q]) T[q].tgt = 0; T[q].a += ((float)T[q].tgt - T[q].a) * 0.14f; if (!T[q].tgt && T[q].a < 0.02f) T[q].on = 0; }
    int n = 0, used[8] = { 0 };
    for (int k = 0; k < 4; k++) {
        int jb = -1; float ba = 0.0f; for (int q = 0; q < 8; q++) if (T[q].on && !used[q] && T[q].a > ba) { ba = T[q].a; jb = q; }
        if (jb < 0) { g_Lp[k][0] = g_Lp[k][1] = g_Lp[k][2] = g_Lp[k][3] = 0.0f; g_Lc[k][0] = g_Lc[k][1] = g_Lc[k][2] = 0.0f; continue; }
        used[jb] = 1; for (int c = 0; c < 4; c++) g_Lp[k][c] = T[jb].p[c]; for (int c = 0; c < 3; c++) g_Lc[k][c] = T[jb].c[c] * T[jb].a; n++;
    }
    return n;
}
