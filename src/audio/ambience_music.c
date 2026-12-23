// audio/ambience_music.c: ambience, boss music, cutscene audio and camera
// ---- ambience: wind / rain / water / lantern-hum loops that follow where you are, plus the odd lightning, thunder and distant bell
// ux0:data/bbpsx/ambient.txt may override a map's mix, e.g.  junction: wind=0.1 rain=0 water=0.7 lamp=0.5 thunder=0.2 bell=0
typedef struct { int slot; float cur; } AmbLoop;
static AmbLoop g_amb[AMB_LOOPS] = { { S_AMB_WIND, 0 }, { S_AMB_RAIN, 0 }, { S_AMB_WATER, 0 }, { S_AMB_LAMP, 0 } };
static float g_amb_cfg[7]; static char g_amb_map[40]; static float g_thunder_t, g_bell_t, g_thunder_delay, g_amb_water_d = 99.0f, g_amb_scan; static int g_thunder_pend;
static void amb_cfg_load(const char *map) {
    static const char *nm[7] = { "wind", "rain", "water", "lamp", "thunder", "bell", "music" };
    float c[7] = { 0.45f, 0.40f, 0.0f, 0.8f, 1.0f, 1.0f, 2.0f };
    if (!strcasecmp(map, "junction")) { c[0] = 0.15f; c[1] = 0.0f; c[2] = 1.0f; c[4] = 0.25f; c[5] = 0.0f; }          // the sewers: water, hardly any weather
    else if (!strcasecmp(map, "boulderbridge")) { c[2] = 0.9f; }
    else if (!strcasecmp(map, "huntersdream") || !strcasecmp(map, "huntersworkshop")) { c[1] = 0.0f; c[4] = 0.0f; }          /* the Dream: no rain loop, no thunder or lightning flashes (ambient.txt can still override) */
    FILE *f = fopen("ux0:data/bbpsx/ambient.txt", "r");
    if (f) { char ln[200]; while (fgets(ln, sizeof ln, f)) {
        char *col = strchr(ln, ':'); if (!col) continue; *col = 0; char *k = ln; while (*k == ' ' || *k == '\t') k++; char *e = k + strlen(k); while (e > k && (e[-1] == ' ' || e[-1] == '\t')) *--e = 0;
        if (strcasecmp(k, map)) continue;
        for (char *t = strtok(col + 1, " \t\r\n"); t; t = strtok(NULL, " \t\r\n")) { char *eq = strchr(t, '='); if (!eq) continue; *eq = 0; for (int i = 0; i < 7; i++) if (!strcasecmp(t, nm[i])) c[i] = (float)atof(eq + 1); }
    } fclose(f); }
    memcpy(g_amb_cfg, c, sizeof c);
}
// ---- boss music: kept in memory only while you are in the arena (mono, 32 kHz); intro -> loop plays without a gap
static Snd g_mus[8]; static int g_mus_ok, g_mus_state, g_mus_pend, g_hd_mus, g_hd_mus_bad, g_hd_gh; static float g_hd_mvol = 0.55f, g_hd_gvol = 0.30f;      /* g_hd_gh: the track in memory is Gehrman's fight music (snd/mus_gehrman.wav), waiting silent in the burning Dream until he fights you */      /* hd_music: g_hd_mus = the Hunter's Dream's own soundtrack (mus_hd.wav, slot 1) is the music in memory */ static float g_mus_cur, g_mus_tgt, g_mus_rate = 1.0f;
static void music_free(void) {
    g_vo[MUS_VOICE].on = 0; g_vo[MUS_VOICE].cd = NULL; sceKernelDelayThread(30000);
    for (int i = 0; i < 8; i++) { free(g_mus[i].d); memset(&g_mus[i], 0, sizeof g_mus[i]); }
    g_mus_ok = 0; g_mus_state = 0; g_mus_pend = 0; g_mus_cur = g_mus_tgt = 0.0f; g_hd_mus = 0; g_hd_gh = 0;
}
static void gi_snd_load(void) { struct mallinfo mi_ = mallinfo(); GILOG("gi: heap before soundtrack %d / %d KB", (int)(mi_.uordblks / 1024), (int)(mi_.arena / 1024)); if (g_mus_ok) music_free(); if (!g_mus[7].d) snd_load_wav("ux0:data/bbpsx/snd/mus_gascut_1.wav", &g_mus[7], 240, 0, 1); if (g_mus[7].d) g_mus_ok = 1; GILOG("gi: soundtrack %d samples (mus_ok %d)", g_mus[7].n, g_mus_ok); }      // gas_intro: the 46 s soundtrack is only in memory while the cutscene plays
static void music_load(void) {
    static const char *nm[8] = { "mus_intro", "mus_loop1", "mus_trans", "mus_loop2", "mus_cb_intro", "mus_cb_loop", "mus_night", "mus_gascut" };
    int got = 0;
    for (int i = 0; i < 7; i++) { char path[128]; snprintf(path, sizeof path, "ux0:data/bbpsx/snd/%s_1.wav", nm[i]); if (snd_load_wav(path, &g_mus[i], 240, 0, 1)) got++; }
    g_mus_ok = (g_mus[1].d != NULL || g_mus[5].d != NULL || g_mus[6].d != NULL); snd_log("music loaded", got, g_mus_ok);
    for (int i = 0; i < 7; i++) snd_log(nm[i], g_mus[i].n, (int)(g_mus[i].step * 1000.0f));
}
static void mus_play(int first, int then) {                      // start track `first` now and chain track `then` (looping) behind it
    Voice *V = &g_vo[MUS_VOICE]; V->on = 0; __sync_synchronize();
    if (!g_mus[first].d) first = then;
    V->d = g_mus[first].d; V->n = g_mus[first].n; V->step = g_mus[first].step; V->pos = 0.0; V->vl = V->vr = 0.0f;
    if (first == then) { V->loop = 1; V->cd = NULL; }
    else { V->loop = 0; V->cd = g_mus[then].d; V->cn = g_mus[then].n; V->cstep = g_mus[then].step; V->cloop = 1; }
    __sync_synchronize(); V->on = 1;
}
static void music_boss(int ev) {                                // 1 = the fight starts, 2 = he turns into the beast, 0 = fade out, -1 = stop now
    snd_log("music event", ev, g_mus_ok * 10 + g_mus_state);
    if (g_hd_mus) { if (ev == 3 || ev == 4) music_free(); else return; }      /* the Dream's soundtrack ignores boss events (Gehrman's fight has no boss music: it only fades the Dream's track out), and a cutscene takes the music voice over */
    if (!g_mus_ok || !g_snd_run || g_snd_stage < 4) return;
    if (ev == 1) { if (g_mus_state) return; g_mus_state = 1; if (cb_map() && g_mus[5].d) mus_play(4, 5); else mus_play(0, 1); g_mus_cur = 0.0f; g_mus_tgt = 1.0f; g_mus_rate = 1.2f; }
    else if (ev == 2) { if (g_mus_state == 2 || !g_mus_state) return; g_mus_state = 2; g_mus_tgt = 0.0f; g_mus_rate = 3.5f; g_mus_pend = 1; }
    else if (ev == 3) { if (!g_mus[6].d) return; Voice *V = &g_vo[MUS_VOICE]; V->on = 0; __sync_synchronize(); V->d = g_mus[6].d; V->n = g_mus[6].n; V->step = g_mus[6].step; V->pos = 0.0; V->vl = V->vr = 0.0f; V->loop = 0; V->cd = NULL; __sync_synchronize(); V->on = 1; g_mus_state = 3; g_mus_pend = 0; g_mus_cur = g_mus_tgt = 1.0f; }      // night_cut: the Deep Night music plays once
    else if (ev == 4) { if (!g_mus[7].d) return; Voice *V = &g_vo[MUS_VOICE]; V->on = 0; __sync_synchronize(); V->d = g_mus[7].d; V->n = g_mus[7].n; V->step = g_mus[7].step; V->pos = 0.0; V->vl = V->vr = 0.0f; V->loop = 0; V->cd = NULL; __sync_synchronize(); V->on = 1; g_mus_state = 4; g_mus_pend = 0; g_mus_cur = g_mus_tgt = 1.0f; }      // gas_intro: the cutscene's mixed soundtrack (music + voices) plays once
    else if (ev == 0) { g_mus_state = 0; g_mus_tgt = 0.0f; g_mus_rate = 0.45f; g_mus_pend = 0; }
    else { g_vo[MUS_VOICE].on = 0; g_mus_state = 0; g_mus_cur = g_mus_tgt = 0.0f; g_mus_pend = 0; }
}
static void hd_snd_load(void) { music_free(); snd_load_wav("ux0:data/bbpsx/snd/mus_hdintro.wav", &g_mus[7], 40, 0, 1); if (g_mus[7].d) g_mus_ok = 1; { char t_[48]; snprintf(t_, sizeof t_, "hd_intro: sound %d samples", g_mus[7].n); maplog("%s%s", t_, ""); } }      // hd_intro: the foley of the sequence
static void cut_start(void) { g_cut_t = 0.0f; music_boss(3); maplog("cutscene: deep night%s%s", "", ""); }      // night_cut: Seq_DeepNightIntro, 14.7 s
static void cut_end(void) { g_cut_t = -1.0f; if (g_cut_hd) { g_cut_hd = 0; g_hd_rel = 1; music_boss(-1); music_free(); maplog("hd_intro: done%s%s", "", ""); return; } if (g_cut_gas) { g_cut_gas = 0; music_boss(-1); music_free(); music_load();  if (BS.idx >= 0 && BS.idx < n_en) { ENS[BS.idx].p.x = BOSS_HOME_X; ENS[BS.idx].p.y = BOSS_HOME_Y; ENS[BS.idx].face = BOSS_HOME_YAW; } return; } music_boss(-1); g_night_t = 5.0f; }
static float cut_ss(float x) { if (x < 0.0f) x = 0.0f; if (x > 1.0f) x = 1.0f; return x * x * (3.0f - 2.0f * x); }
static void cut_cam(float *ex, float *ey, float *ez, float *fx, float *fy, float *fz) {
    if (g_cut_hd) {      // hd_intro: the camera rig sampled every 0.25 s, relative to where you wake up, turned by the scene's yaw
        int n = (int)(sizeof HD_CAM / sizeof HD_CAM[0]), i = (int)(g_cut_t / 0.25f); if (i < 0) i = 0; if (i > n - 2) i = n - 2;
        const float *a = HD_CAM[i], *b = HD_CAM[i + 1]; float u = (g_cut_t - a[0]) / (b[0] - a[0]); if (u < 0.0f) u = 0.0f; if (u > 1.0f) u = 1.0f;
        float rx = a[1] + (b[1] - a[1]) * u, ry = a[2] + (b[2] - a[2]) * u, rz = a[3] + (b[3] - a[3]) * u, vx = a[4] + (b[4] - a[4]) * u, vy = a[5] + (b[5] - a[5]) * u, vz = a[6] + (b[6] - a[6]) * u;
        float c = cosf(g_hd_yaw), sn = sinf(g_hd_yaw);
        *ex = g_hd_ox + c * rx - sn * ry; *ey = g_hd_oy + sn * rx + c * ry; *ez = g_hd_oz + rz;
        *fx = c * vx - sn * vy; *fy = sn * vx + c * vy; *fz = vz;
        { static int off_ = -1; if (off_ < 0) off_ = file_exists_("ux0:data/bbpsx/hd_cam_free.txt") ? 1 : 0; float gz_ = 0.0f;      /* hd_cam_floor: the sequence's camera dips through the Dream's ground for a moment (the PSX floor is not where the original's was), so the floor popped away and back; it is kept 35 cm above the ground there instead, easing in. hd_cam_free.txt: the old path */
          if (!off_ && cw_floor(&world, *ex, *ey, *ez + 2.0f, &gz_) && fabsf(gz_ - g_hd_oz) < 1.2f && *ez < gz_ + 0.6f) { float d_ = gz_ + 0.6f - *ez, lift_ = d_ < 0.5f ? d_ * d_ : d_ - 0.25f; *ez += lift_ > 0.0f ? lift_ : 0.0f; if (*ez < gz_ + 0.35f) *ez = gz_ + 0.35f; } }
        return;
    }
    if (g_cut_gas) {      // gas_intro: the four shots of Seq_GasIntro, sampled every 0.5 s from the camera rig
        int n = (int)(sizeof GI_CAM / sizeof GI_CAM[0]), i = 0; float t = g_cut_t;
        while (i + 2 < n && GI_CAM[i + 1][0] <= t) i++;
        const float *a = GI_CAM[i], *b = GI_CAM[i + 1]; float u = (t - a[0]) / (b[0] - a[0]); if (u < 0.0f) u = 0.0f; if (u > 1.0f) u = 1.0f;
        *ex = a[1] + (b[1] - a[1]) * u; *ey = a[2] + (b[2] - a[2]) * u; *ez = a[3] + (b[3] - a[3]) * u;
        *fx = a[4] + (b[4] - a[4]) * u; *fy = a[5] + (b[5] - a[5]) * u; *fz = a[6] + (b[6] - a[6]) * u;
        return;
    }      // the sequence's camera: in the arena, looking up at the sky and turning (UE cm / degrees from the sequence, y flipped)
    float s = cut_ss(g_cut_t / 11.2f);
    *ex = -3.278f; *ey = 36.771f + (37.794f - 36.771f) * s; *ez = 2.221f;
    float pitch = (64.645f + (68.178f - 64.645f) * s) * 0.0174533f, yaw = (-19.720f + (-63.799f + 19.720f) * s) * 0.0174533f;
    *fx = cosf(pitch) * cosf(yaw); *fy = -cosf(pitch) * sinf(yaw); *fz = sinf(pitch);
}
static void hd_mus_start(void) {      /* hd_music: the Hunter's Dream soundtrack: one looping file ux0:data/bbpsx/snd/mus_hd.wav (made by make_hd_music.sh), kept in memory only while you are in the Dream; hd_music.txt = volume (default 0.55) */
    if (g_hd_mus_bad || g_hd_mus || g_mus_ok) return;
    if (g_hfire) {      /* the burning house has no Dream music, only Gehrman's fight music (silent until he fights you) while he waits */
        if (!GH_ALIVE) return;
        snd_load_wav("ux0:data/bbpsx/snd/mus_gehrman.wav", &g_mus[1], 330, 0, 1);
        if (!g_mus[1].d) { g_hd_mus_bad = 1; maplog(file_exists_("ux0:data/bbpsx/snd/mus_gehrman.wav") ? "gehrman music: snd/mus_gehrman.wav could not be loaded (not enough memory, or not a 16-bit mono WAV under 12 MB)%s%s" : "gehrman music: snd/mus_gehrman.wav is not on the card%s%s", "", ""); return; }
        { FILE *f = fopen("ux0:data/bbpsx/hd_music.txt", "r"); if (f) { float a = 0.0f, b = 0.0f; int r = fscanf(f, "%f %f", &a, &b); if (r >= 2 && b >= 0.0f && b <= 3.0f) g_hd_gvol = b; fclose(f); } }
        g_mus_ok = 1; g_hd_mus = 1; g_hd_gh = 1; g_mus_state = 0; g_mus_pend = 0; mus_play(1, 1); g_mus_cur = 0.0f; g_mus_tgt = 0.0f;
        { char t_[80]; snprintf(t_, sizeof t_, "gehrman music: %d samples, volume %.2f", g_mus[1].n, g_hd_gvol); maplog("%s%s", t_, ""); }
        return;
    }
    snd_load_wav("ux0:data/bbpsx/snd/mus_hd3.wav", &g_mus[0], 240, 0, 1);      /* the phase 3 piece plays first ... */
    snd_load_wav("ux0:data/bbpsx/snd/mus_hd.wav", &g_mus[1], 240, 0, 1);      /* ... then the phase 1 and 2 loop plays on and repeats */
    if (!g_mus[1].d) { free(g_mus[0].d); memset(&g_mus[0], 0, sizeof g_mus[0]); g_hd_mus_bad = 1; maplog(file_exists_("ux0:data/bbpsx/snd/mus_hd.wav") ? "hunter's dream music: snd/mus_hd.wav could not be loaded (not enough memory, or not a 16-bit mono WAV under 12 MB)%s%s" : "hunter's dream music: snd/mus_hd.wav is not on the card%s%s", "", ""); return; }
    { FILE *f = fopen("ux0:data/bbpsx/hd_music.txt", "r"); if (f) { float v = 0.0f; if (fscanf(f, "%f", &v) == 1 && v >= 0.0f && v <= 3.0f) g_hd_mvol = v; fclose(f); } }
    g_mus_ok = 1; g_hd_mus = 1; g_mus_state = 0; g_mus_pend = 0; mus_play(0, 1); g_mus_cur = 0.0f; g_mus_tgt = 1.0f; g_mus_rate = 0.4f;
    { char t_[96]; snprintf(t_, sizeof t_, "hunter's dream music: intro %d, loop %d samples, volume %.2f", g_mus[0].n, g_mus[1].n, g_hd_mvol); maplog("%s%s", t_, ""); }
}
static void music_update(float dt) {
    if (!g_mus_ok) return;
    Voice *V = &g_vo[MUS_VOICE];
    if (g_hd_mus) {
        if (g_hd_gh) { int f_ = BS.fight && gh_map(); g_mus_tgt = f_ ? 1.0f : 0.0f; g_mus_rate = f_ ? 0.2f : 0.45f; }      /* Gehrman's fight music fades in slowly (5 s) when the fight starts and out when it ends */
        else { if (g_hfire && g_mus_cur <= 0.005f) { music_free(); return; } g_mus_tgt = g_hfire ? 0.0f : 1.0f; g_mus_rate = g_hfire ? 1.2f : 0.5f; }      /* the Dream's track fades out when the house catches fire, then Gehrman's music takes its place */
        if (!V->on && g_mus_tgt > 0.0f) mus_play(1, 1);
    }      /* the Dream's track fades out while Gehrman fights you and comes back after */
    if (g_mus_cur < g_mus_tgt) { g_mus_cur += g_mus_rate * dt; if (g_mus_cur > g_mus_tgt) g_mus_cur = g_mus_tgt; } else if (g_mus_cur > g_mus_tgt) { g_mus_cur -= g_mus_rate * dt; if (g_mus_cur < g_mus_tgt) g_mus_cur = g_mus_tgt; }
    if (g_mus_pend && g_mus_cur <= 0.01f) { g_mus_pend = 0; mus_play(2, 3); g_mus_tgt = 1.0f; g_mus_rate = 2.0f; }
    if (g_mus_tgt <= 0.0f && g_mus_cur <= 0.005f && !g_mus_pend) { V->on = 0; return; }
    V->vl = V->vr = g_mus_cur * (g_hd_mus ? (g_hd_gh ? g_hd_gvol : g_hd_mvol) : g_amb_cfg[6]); // louder boss music (v2)
    { static float lt_; lt_ -= dt; if (lt_ <= 0.0f && g_mus_state) { lt_ = 4.0f; snd_log("music voice on/state/vol%", V->on * 10 + g_mus_state, (int)(V->vl * 100.0f)); snd_log("music pos/len", (int)V->pos, V->n); } }
}
/* fire_crackle: the burning house's sound, made here in code (no sound file): a soft roar of filtered noise with random pops and snaps laid over it, 4 s long and seamless, made the first time the Dream burns and played on the rain loop's voice (the Dream has no rain) */
static int16_t *g_fire_buf; static int g_fire_n;
static uint32_t fx_rng(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x; }
static float fx_f(uint32_t *s) { return (float)(fx_rng(s) & 0xffffffu) / 16777216.0f; }
static void fire_make(void) {
    if (g_fire_buf || g_fire_n < 0) return;
    const int N = SND_RATE * 4; float *b = (float *)calloc((size_t)N, sizeof(float)); int16_t *o = (int16_t *)malloc((size_t)N * sizeof(int16_t));
    if (!b || !o) { free(b); free(o); g_fire_n = -1; return; }
    uint32_t sd = 0x9E3779B9u; float lp1 = 0.0f, lp2 = 0.0f, am = 0.7f, amt = 0.7f;
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < N; i++) {      /* the roar: run twice round so the end meets the start; the second round is kept */
        float w = fx_f(&sd) * 2.0f - 1.0f; lp1 += 0.10f * (w - lp1); lp2 += 0.006f * (w - lp2);
        if ((i & 4095) == 0) amt = 0.45f + 0.55f * fx_f(&sd);
        am += (amt - am) * 0.0006f;
        if (pass == 1) b[i] = (lp1 - lp2) * am * 0.0f;      /* no_muffle: the low roar underneath is gone, only the pops are left */
    }
    for (int k = 0; k < 4 * 90; k++) {      /* about 70 pops a second, a few of them big snaps, some doubled; they wrap round the end of the loop */
        int at = (int)(fx_rng(&sd) % (uint32_t)N); float r = fx_f(&sd), amp = 2500.0f + 15000.0f * r * r * r, tau = (0.0004f + 0.0022f * fx_f(&sd)) * (float)SND_RATE;
        if (fx_f(&sd) < 0.04f) { amp *= 1.6f; tau *= 2.5f; }
        int reps = 1 + (fx_f(&sd) < 0.3f);
        for (int q = 0; q < reps; q++) {
            int len = (int)(tau * 6.0f); float lp = 0.0f, env = 1.0f, dec = expf(-1.0f / tau);
            for (int j = 0; j < len; j++) { float w = fx_f(&sd) * 2.0f - 1.0f; lp += 0.3f * (w - lp); b[(at + j) % N] += (w - lp) * amp * env; env *= dec; }
            at += 300 + (int)(fx_rng(&sd) % 700u); amp *= 0.6f;
        }
    }
    float pk = 1.0f; for (int i = 0; i < N; i++) { float a = fabsf(b[i]); if (a > pk) pk = a; }
    float g = 26000.0f / pk; for (int i = 0; i < N; i++) { float v = b[i] * g; o[i] = (int16_t)(v > 32000.0f ? 32000 : (v < -32000.0f ? -32000 : (int)v)); }
    free(b); g_fire_buf = o; g_fire_n = N;
}
static void amb_update(float dt, float px, float py, float pz, int dead) {
    if (!g_snd_run || g_snd_stage < 4) return;
    if (strcmp(g_amb_map, cur_map)) { snprintf(g_amb_map, sizeof g_amb_map, "%s", cur_map); amb_cfg_load(cur_map); g_thunder_t = 12.0f + frand() * 30.0f; g_bell_t = 45.0f + frand() * 60.0f; g_thunder_pend = 0;
        int arena = !strcasecmp(cur_map, "gascoignearena") || !strcasecmp(cur_map, "clericbeastarena") || rom_map();
        if (arena && (!g_mus_ok || g_hd_mus)) { if (g_hd_mus) music_free(); music_load(); } else if (!arena && g_mus_ok && !(g_hd_mus && (!strcasecmp(cur_map, "huntersdream") || !strcasecmp(cur_map, "huntersworkshop")))) music_free(); }      /* the Dream's soundtrack carries on into the Hunter's Workshop */
    if ((!strcasecmp(cur_map, "huntersdream") || !strcasecmp(cur_map, "huntersworkshop")) && !g_mus_ok && g_cut_t < 0.0f && !g_in_chair ) hd_mus_start();      /* hd_music: the Dream plays its own soundtrack (started again by itself after a cutscene) */
    music_update(dt);
    g_amb_scan -= dt;
    if (g_amb_scan <= 0.0f) {                                       // nearest water surface (xy box distance), a few times a second
        g_amb_scan = 0.25f; float best = 99.0f;
        for (int i = 0; i < g_nftri && g_amb_cfg[2] > 0.0f; i++) {
            if (g_ftri[i].c != 2) continue; const float *v = g_ftri[i].v;
            float mnx = fminf(v[0], fminf(v[3], v[6])), mxx = fmaxf(v[0], fmaxf(v[3], v[6])), mny = fminf(v[1], fminf(v[4], v[7])), mxy = fmaxf(v[1], fmaxf(v[4], v[7]));
            float dx = px < mnx ? mnx - px : (px > mxx ? px - mxx : 0.0f), dy = py < mny ? mny - py : (py > mxy ? py - mxy : 0.0f), d = sqrtf(dx * dx + dy * dy);
            if (d < best) best = d;
        }
        g_amb_water_d = best;
    }
    float tgt[AMB_LOOPS]; tgt[0] = g_amb_cfg[0]; tgt[1] = g_amb_cfg[1];
    { float k = 1.0f - g_amb_water_d / 16.0f; if (k < 0.0f) k = 0.0f; tgt[2] = g_amb_cfg[2] * k; }
    { float best = 99.0f; for (int i = 0; i < nLamps; i++) { if (!lamp_lit(i) || lamp_gone(i)) continue; float dx = lamps_[i].x - px, dy = lamps_[i].y - py, dz = lamps_[i].z - pz, d = sqrtf(dx * dx + dy * dy + dz * dz); if (d < best) best = d; }
      float k = 1.0f - best / 10.0f; if (k < 0.0f) k = 0.0f; tgt[3] = g_amb_cfg[3] * k * k; }
    int in_ws_ = !strcasecmp(cur_map, "huntersworkshop"), fm_ = g_hfire && (in_ws_ || !strcasecmp(cur_map, "huntersdream")); { static int pf_ = 0; if (pf_ != fm_) { pf_ = fm_; g_vo[1].on = 0; __sync_synchronize(); g_amb[1].cur = 0.0f; } }
    if (fm_) { float best = 99.0f; for (int k = 0; k < g_nhf && k < 48; k++) { float dx = g_hf[k][0] - px, dy = g_hf[k][1] - py, d = sqrtf(dx * dx + dy * dy); if (d < best) best = d; } float kf = 1.0f - best / 22.0f; if (kf < 0.0f) kf = 0.0f; tgt[1] = in_ws_ ? 0.60f : 0.10f + 0.70f * kf * kf; }      /* fire_crackle: it follows the Dream's music rules (the Dream and the Workshop, and it runs on through the loading screen between them): a faint crackle anywhere in the burning Dream, loud beside the flames, and all around you inside the Workshop */
    for (int i = 0; i < AMB_LOOPS; i++) {
        AmbLoop *A = &g_amb[i]; Voice *V = &g_vo[i];
        A->cur += (tgt[i] - A->cur) * (dt * 1.6f > 1.0f ? 1.0f : dt * 1.6f);
        if (!V->on) { if (i == 1 && fm_) { if (!g_fire_buf) fire_make(); if (!g_fire_buf || A->cur < 0.003f) continue; V->d = g_fire_buf; V->n = g_fire_n; } else { if (!g_snd_nv[A->slot] || A->cur < 0.003f) continue; V->d = g_snd[A->slot][0].d; V->n = g_snd[A->slot][0].n; } V->pos = (double)(frand() * V->n * 0.5f); V->step = 1.0; V->vl = V->vr = 0.0f; V->loop = 1; __sync_synchronize(); V->on = 1; }
        V->vl = V->vr = A->cur;
    }
    if (dead) return;
    g_thunder_t -= dt;
    if (g_thunder_t <= 0.0f && g_amb_cfg[4] > 0.0f) { snd_play_lr(S_LIGHTNING, 0.5f * g_amb_cfg[4], 0.5f * g_amb_cfg[4], 1.0f); if (g_flash < 0.22f) g_flash = 0.22f; g_thunder_pend = 1; g_thunder_delay = 0.6f + frand() * 2.0f; g_thunder_t = (30.0f + frand() * 50.0f) / (g_amb_cfg[4] > 0.3f ? g_amb_cfg[4] : 0.3f); }
    if (g_thunder_pend) { g_thunder_delay -= dt; if (g_thunder_delay <= 0.0f) { g_thunder_pend = 0; snd_play_lr(S_THUNDER, 0.85f * g_amb_cfg[4], 0.85f * g_amb_cfg[4], 0.95f + frand() * 0.1f); } }
    g_bell_t -= dt;
    if (g_bell_t <= 0.0f) { g_bell_t = 110.0f + frand() * 100.0f; if (g_amb_cfg[5] > 0.0f) snd_play_lr(S_BELL, 0.45f * g_amb_cfg[5], 0.45f * g_amb_cfg[5], 1.0f); }
}
