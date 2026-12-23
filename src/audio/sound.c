// audio/sound.c: sound loading, mixer thread, playback
// ---- sound: .wav files (16-bit mono, 48 kHz, made by tools/convert_sound.py) in ux0:data/bbpsx/snd/, named <slot>_<n>.wav (n = 1..6, one is picked at random)
#define SND_RATE 48000
#define SND_GRAIN 1024                                              // samples per output buffer (21 ms): big enough that a slow frame can't starve the mixer
#define SND_VAR  6
#define NVOICE   24
#define AMB_LOOPS 4                        /* voices 0..3: the ambient loops (wind, rain, water, lantern hum) */
#define MUS_VOICE 4                        /* voice 4: the music */
#define AMB_VOICES 5                       /* voices below this are never given to one-shot sounds */
static void music_boss(int ev);
enum { S_SWING, S_SWING_HEAVY, S_HIT, S_GUN, S_PARRY, S_VISC, S_ENEMY_SWING, S_BOSS_SWING, S_PLAYER_HURT, S_ENEMY_DEATH, S_DODGE, S_RAT_ATK, S_CROW_ATK, S_ENEMY_HURT, S_RAT_HURT, S_RAT_DEATH, S_CROW_DEATH, S_BOSS_SWING_B, S_BOSS_HURT, S_BOSS_DEATH, S_PLAYER_DEATH, S_STEP, S_LADDER, S_DOOR, S_DOOR_BIG, S_SWITCH, S_LIFT, S_DRINK, S_PICKUP, S_ECHO, S_YOUDIED, S_FOG, S_BOSS_AXE, S_BOSS_BEAST, S_BOSS_YELL, S_BOSS_STEP, S_BEAST_STEP, S_BOSS_DASH, S_BOSS_GROWL, S_GUN_DRAW, S_HOLSTER, S_GUN_EMPTY, S_RECOVER, S_LANTERN, S_REFRESH, S_BULLET, S_AGGRO, S_UIBAD, S_STEP_WOOD, S_STEP_WATER, S_SPLASH, S_BOULDER, S_BOULDER_HIT, S_RAT_STEP, S_AMB_WIND, S_AMB_RAIN, S_AMB_WATER, S_AMB_LAMP, S_THUNDER, S_LIGHTNING, S_BELL, S_CB_SWING, S_CB_STEP, S_CB_HOWL, S_CB_HURT, S_CB_DEATH, S_CB_ROAR, S_CB_IMPACT, S_E_OH, S_E_MESS, S_E_WELCOME, S_E_AGGRO, S_E_TAUNT, S_E_KILL, S_E_DEATH, S_E_LAUGH, S_GH_1, S_GH_2, S_GH_3, S_GH_4, S_GH_5, S_GH_6, S_GH_7, S_DL_1, S_DL_2, S_DL_3, S_DL_4, S_DL_5, S_DL_6, S_DL_7, S_DL_8, S_DL_9, S_DL_10, S_DL_11, S_DL_12, S_DL_13, S_DL_14, S_DL_15, S_DL_16, S_W_BLD_CURVE, S_W_BLD_WHIRL, S_W_BLD_GLEAM, S_W_BLD_SLIDE, S_W_BLD_XFORM, S_W_SPEAR_XFORM, S_W_CLEAV_XFORM, S_W_CANE_ASM, S_W_CANE_CHAIN, S_W_SHOT_SHOOT, S_W_SHOT_LOAD, S_W_FLAME_START, S_W_TONI_ACT, S_W_TONI_BREAK, S_MUSICBOX, S_COUNT };
static const char *SND_NAMES[S_COUNT] = { "swing", "swing_heavy", "hit", "gun", "parry", "visc", "enemy_swing", "boss_swing", "player_hurt", "enemy_death", "dodge", "rat_atk", "crow_atk", "enemy_hurt", "rat_hurt", "rat_death", "crow_death", "boss_swing_b", "boss_hurt", "boss_death", "player_death", "step", "ladder", "door", "door_big", "switch", "lift", "drink", "pickup", "echo", "youdied", "fog", "boss_axe", "boss_beast", "boss_yell", "boss_step", "beast_step", "boss_dash", "boss_growl", "gun_draw", "holster", "gun_empty", "recover", "lantern", "refresh", "bullet", "aggro", "uibad", "step_wood", "step_water", "splash", "boulder", "boulder_hit", "rat_step", "amb_wind", "amb_rain", "amb_water", "amb_lamp", "thunder", "lightning", "bell", "cb_swing", "cb_step", "cb_howl", "cb_hurt", "cb_death", "cb_roar", "cb_impact", "e_oh", "e_mess", "e_welcome", "e_aggro", "e_taunt", "e_kill", "e_death", "e_laugh", "gh_l1", "gh_l2", "gh_l3", "gh_l4", "gh_l5", "gh_l6", "gh_l7", "doll_1", "doll_2", "doll_3", "doll_4", "doll_5", "doll_6", "doll_7", "doll_8", "doll_9", "doll_10", "doll_11", "doll_12", "doll_13", "doll_14", "doll_15", "doll_16", "w_bld_curve", "w_bld_whirl", "w_bld_gleam", "w_bld_slide", "w_bld_xform", "w_spear_xform", "w_cleav_xform", "w_cane_asm", "w_cane_chain", "w_shot_shoot", "w_shot_load", "w_flame_start", "w_toni_act", "w_toni_break", "musicbox" };      // e_aggro / e_taunt / e_kill / e_death: Eileen's fight voice (loaded for the hostile Eileen)
typedef struct { int16_t *d; int n; float step; } Snd;       // step: playback step for clips kept at their own sample rate (music)
typedef struct { const int16_t *d; int n; double pos, step; float vl, vr; volatile int loop; const int16_t *volatile cd; int cn, cloop; double cstep; volatile int on; volatile int cat; float lp, lz, lz2, lz3, rv, pk; int dly, pri; } Voice;      /* audio_fx: lp = muffling (1 = clear, small = dull), lz its filter memory, rv = how much goes to the echo, dly = samples to wait before it starts, pri = never stolen, pk = how loud it was started */      // cd..: the clip that follows this one without a gap (music intro -> loop)
static Snd g_snd[S_COUNT][SND_VAR]; static int g_snd_nv[S_COUNT], g_snd_last[S_COUNT];
static Voice g_vo[NVOICE];
/* ---- audio_fx: echo by place, muffling, and a proper mix.
   echo: a small reverb (four feedback delays and two diffusers) fed by every sound effect and voice; how loud and how long it rings follows where you stand (snd_place_update): long under a roof, with a high ceiling longer still, short out of doors.
   muffling: a sound whose source is behind a wall, or far away, loses its top end (a one-pole low-pass per voice) as well as some volume.
   mix: music and the ambient loops duck under loud effects and under speech, effects dip a little under speech, a gain-riding limiter holds the peaks (the old soft clip stays as a safety net), the same sound started several times at once no longer stacks to full volume, panning keeps the level even across the stereo field, and when every voice is busy a new sound replaces the quietest old one instead of being dropped. */
static volatile float g_rv_wet = 0.06f, g_rv_fb = 0.72f, g_rv_damp = 0.35f; static float g_nx_lp = 1.0f, g_nx_rv = -1.0f; static int g_nx_dly, g_nx_pri; static volatile unsigned g_snd_tick; static unsigned g_snd_when[512]; static int g_audio_fx = 1;      /* audio_fx_off.txt on the card turns the echo, muffling and ducking off (the plain mixer) */
static int g_snd_port = -1, g_snd_run; static SceUID g_snd_thread = -1;
static float g_camfx = 1.0f, g_camfy = 0.0f, g_snd_master = 0.7f;
// ---- volume_ctl: three volume sliders (SYSTEM menu): 0 sound effects, 1 background (ambient loops, music, thunder, bells), 2 voices; saved in volume.txt as percent
static int g_fps_cap = 60;      /* fps_cap: 60, 30 or 24 frames a second (System menu, fps.txt); 45 is gone: on the 60 Hz screen it can only be paced 1, 1, 2 refreshes, which judders more than an even 30 */
static void fps_cap_step(int d) { static const int V_[3] = { 60, 30, 24 }; int i = 0; for (int k = 0; k < 3; k++) if (V_[k] == g_fps_cap) i = k; i = (i + d + 3) % 3; g_fps_cap = V_[i]; FILE *f_ = fopen("ux0:data/bbpsx/fps.txt", "w"); if (f_) { fprintf(f_, "%d\n", g_fps_cap); fclose(f_); } }
static void fps_limit(void) {      /* fps_cap: after the swap, wait on the screen refresh until enough time has passed since the previous frame was let go: 25 ms for 30 fps (two refreshes), 25 / 41.7 ms alternating for 24 fps (two, then three). The old version counted waits, but one wait can return at once, so a frame counter showed 60 for the 30 cap and 40 for the 24 cap. */
    static int tog_ = 0; static uint64_t prev_ = 0; uint64_t now_ = sceKernelGetProcessTimeWide();
    if (g_fps_cap == 45) {      /* fps45: counted in screen refreshes, not in milliseconds (the swap does not always wait for a refresh, so the old time-based wait let it run at about 51): every frame moves the target on by 4/3 of a refresh, and the frame waits until that refresh has come */
        static long tg3_ = -1; long vc3_ = (long)sceDisplayGetVcount() * 3;
        if (tg3_ < 0 || vc3_ > tg3_ + 9 || vc3_ < tg3_ - 9) tg3_ = vc3_;
        tg3_ += 4; int g_ = 0; while ((long)sceDisplayGetVcount() * 3 < tg3_ - 2 && g_++ < 8) sceDisplayWaitVblankStart();
        prev_ = sceKernelGetProcessTimeWide(); return;
    }
    if (g_fps_cap < 60 && prev_) {
        int n_ = g_fps_cap == 30 ? 2 : (g_fps_cap == 45 ? ((++tog_ % 3 == 0) ? 2 : 1) : ((tog_ ^= 1) ? 3 : 2));      /* 45: two refreshes in three get one frame, the third waits two (1, 1, 2 = 22 ms on average) */ uint64_t need_ = (uint64_t)(((float)n_ - 0.5f) * 16683.0f);
        int g_ = 0; while (now_ - prev_ < need_ && g_++ < 8) { sceDisplayWaitVblankStart(); now_ = sceKernelGetProcessTimeWide(); }
    }
    prev_ = now_;
}
static float g_vlm[3] = { 0.3f, 0.2f, 0.3f }; static int g_vlm_pc[3] = { 30, 20, 30 };      /* new player defaults */ static uint8_t g_snd_cat[S_COUNT];
static void vol_save(void) { FILE *f = fopen("ux0:data/bbpsx/volume.txt", "w"); if (f) { fprintf(f, "%d %d %d\n", g_vlm_pc[0], g_vlm_pc[1], g_vlm_pc[2]); fclose(f); } }
static void vol_set(int k, int pc) { if (pc < 0) pc = 0; if (pc > 100) pc = 100; g_vlm_pc[k] = pc; g_vlm[k] = pc * 0.01f; }
static void vol_init(void) {
    FILE *f = fopen("ux0:data/bbpsx/volume.txt", "r"); if (f) { int a, b, c; if (fscanf(f, "%d %d %d", &a, &b, &c) == 3) { vol_set(0, a); vol_set(1, b); vol_set(2, c); } fclose(f); }
    for (int i = 0; i < S_COUNT; i++) { const char *n = SND_NAMES[i]; size_t l = strlen(n); int c = 0;
        if (!strncmp(n, "amb_", 4) || !strcmp(n, "thunder") || !strcmp(n, "lightning") || !strcmp(n, "bell")) c = 1;
        else if (!strncmp(n, "e_", 2) || !strncmp(n, "gh_l", 4) || !strncmp(n, "doll_", 5) || !strcmp(n, "aggro") || (l > 5 && !strcmp(n + l - 5, "_hurt")) || (l > 6 && !strcmp(n + l - 6, "_death")) || strstr(n, "yell") || strstr(n, "growl") || strstr(n, "roar") || strstr(n, "howl") || strstr(n, "laugh") || !strcmp(n, "youdied")) c = 2;
        g_snd_cat[i] = (uint8_t)c; }
}
static int g_snd_loop[128];                                         // 1 = an ambient loop slot (long clips, seamless loop)
static int g_snd_fade[128];                                         // seconds of fade-out applied to the end of a slot's clips (0 = none)
static int g_snd_cap[128];                                          // max variants to pick from for a slot (0 = all)
static long g_snd_bytes; static int g_snd_maxfiles = 999, g_snd_prio = 1; static int g_snd_stage = 4;      // ux0:data/bbpsx/audio.txt: 0 off, 1 load files only, 2 + open the audio port, 3 + start the thread (it only sleeps), 4 everything
static int log_on(void) { static int on_ = -1; if (on_ < 0) { FILE *f_ = fopen("ux0:data/bbpsx/log_on.txt", "r"); on_ = f_ ? 1 : 0; if (f_) fclose(f_); } return on_; }      // logs (maplog.txt, snd_log.txt, splash_log.txt) are only written when a file log_on.txt exists in the data folder
static void snd_log(const char *msg, int a, int b) {
    if (!log_on()) return;              // ux0:data/bbpsx/snd_log.txt: where the sound start-up got to (written and closed at every step)
    FILE *f = fopen("ux0:data/bbpsx/snd_log.txt", "a"); if (!f) return; fprintf(f, "%s %d %d\n", msg, a, b); fclose(f);
}


static int snd_load_wav(const char *path, Snd *out, int maxsec, int fades, int native) {
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    uint8_t hd[12]; if (fread(hd, 1, 12, f) != 12 || memcmp(hd, "RIFF", 4) || memcmp(hd + 8, "WAVE", 4)) { fclose(f); return 0; }
    int ch = 1, rate = SND_RATE, bits = 16, ok = 0;
    for (;;) {
        uint8_t ck[8]; if (fread(ck, 1, 8, f) != 8) break;
        uint32_t sz = ck[4] | (ck[5] << 8) | (ck[6] << 16) | ((uint32_t)ck[7] << 24);
        if (!memcmp(ck, "fmt ", 4)) { uint8_t fm[16]; if (sz < 16 || fread(fm, 1, 16, f) != 16) break; ch = fm[2] | (fm[3] << 8); rate = fm[4] | (fm[5] << 8) | (fm[6] << 16) | (fm[7] << 24); bits = fm[14] | (fm[15] << 8); fseek(f, sz - 16 + (sz & 1), SEEK_CUR); }
        else if (!memcmp(ck, "data", 4)) {
            if (bits != 16 || ch < 1 || ch > 2 || sz > 12u * 1024 * 1024) break;
            int frames = sz / (2 * ch);
            if (native && ch == 1 && !fades) {      /* long mono music at its own rate: read straight into the sound buffer (no second copy, so a 9 MB track needs 9 MB of heap, not 19 MB) */
                int n1 = frames; if (n1 > maxsec * rate) n1 = maxsec * rate; int16_t *d1 = malloc((size_t)(n1 + 2) * 2); if (!d1) break;
                if ((int)fread(d1, 2, n1, f) != n1) { free(d1); break; }
                d1[n1] = d1[n1 + 1] = 0; out->d = d1; out->n = n1; out->step = (float)rate / SND_RATE; ok = 1; break;
            }
            int16_t *raw = malloc((size_t)frames * ch * 2); if (!raw) break;
            if ((int)fread(raw, 2 * ch, frames, f) != frames) { free(raw); break; }
            int orate = native ? rate : SND_RATE; int n = (int)((long long)frames * orate / rate); if (n > maxsec * orate) n = maxsec * orate; if (!native && g_snd_bytes + (long)n * 2 > 40L * 1024 * 1024) { free(raw); break; } int16_t *d = malloc((size_t)(n + 2) * 2); if (!d) { free(raw); break; }
            for (int i = 0; i < n; i++) {                                    // downmix and resample to 48 kHz
                float sp = (float)i * rate / orate; int p = (int)sp; float fr = sp - p; if (p + 1 >= frames) { p = frames - 2 < 0 ? 0 : frames - 2; fr = 1.0f; }
                float a = ch == 2 ? (raw[p * 2] + raw[p * 2 + 1]) * 0.5f : raw[p], b = ch == 2 ? (raw[p * 2 + 2] + raw[p * 2 + 3]) * 0.5f : raw[p + 1];
                d[i] = (int16_t)(a + (b - a) * fr);
            }
            d[n] = d[n + 1] = 0; for (int i = 0; fades && i < 128 && i < n / 2; i++) { float g = (float)i / 128.0f; d[i] = (int16_t)(d[i] * g); d[n - 1 - i] = (int16_t)(d[n - 1 - i] * g); }      // short fades so a sound never starts or ends with a click
            free(raw); out->d = d; out->n = n; out->step = native ? (float)rate / SND_RATE : 1.0f; if (!native) g_snd_bytes += (long)n * 2; ok = 1; break;
        } else fseek(f, sz + (sz & 1), SEEK_CUR);
    }
    fclose(f); return ok;
}
static int snd_thread_fn(SceSize args, void *argp) {
    static int16_t buf[SND_GRAIN * 2] __attribute__((aligned(64))); static float acc[SND_GRAIN * 2];
    snd_log("mixer: running", 0, 0);
    while (g_snd_run) {
        if (g_snd_stage < 4) { sceKernelDelayThread(20000); continue; }
        static float accA[SND_GRAIN * 2], rin[SND_GRAIN];
        memset(acc, 0, sizeof acc); memset(accA, 0, sizeof accA); memset(rin, 0, sizeof rin); int any_ = 0, speech_ = 0; g_snd_tick++;
        for (int v = 0; v < NVOICE; v++) {
            Voice *V = &g_vo[v]; if (!V->on) continue; any_ = 1; const float cg_ = v < AMB_VOICES ? g_vlm[1] : g_vlm[V->cat < 3 ? V->cat : 0];
            int amb_ = v < AMB_VOICES; float *dst_ = amb_ ? accA : acc, lp_ = (!amb_ && g_audio_fx && V->lp > 0.0f && V->lp < 0.999f) ? V->lp : 1.0f, lz_ = V->lz, rv_ = (amb_ || !g_audio_fx) ? 0.0f : V->rv;
            if (!amb_ && V->cat == 2) speech_ = 1;
            for (int i = 0; i < SND_GRAIN; i++) {
                if (!amb_ && V->dly > 0) { V->dly--; continue; }
                int p = (int)V->pos;
                if (V->loop) { if (p >= V->n) { V->pos -= V->n; p = (int)V->pos; } }
                else if (p + 1 >= V->n) { if (V->cd) { V->d = V->cd; V->n = V->cn; V->step = V->cstep; V->loop = V->cloop; V->cd = NULL; V->pos = 0.0; p = 0; } else { V->on = 0; break; } }
                int p1 = p + 1 >= V->n ? 0 : p + 1;
                float fr = (float)(V->pos - p), s = V->d[p] + (V->d[p1] - V->d[p]) * fr;
                if (V->step < 0.99f && p > 0 && p + 2 < V->n) { float a_ = V->d[p - 1], b_ = V->d[p], c_ = V->d[p + 1], d_ = V->d[p + 2]; s = b_ + 0.5f * fr * (c_ - a_ + fr * (2.0f * a_ - 5.0f * b_ + 4.0f * c_ - d_ + fr * (3.0f * (b_ - c_) + d_ - a_))); }      /* smoother (cubic) playback of low-rate clips: the plain straight-line version leaves a harsh edge on 16 kHz music */
                if (V->step < 0.8f) { float ia_ = 1.0f - expf(-2.827f * (float)V->step); V->lz2 += ia_ * (s - V->lz2); V->lz3 += ia_ * (V->lz2 - V->lz3); s = V->lz3; }      /* image filter: a clip stored at 16-24 kHz and played at 48 kHz leaves a hissy mirror copy of its highs above its own top frequency (the crackle): two gentle poles take that off */
                if (lp_ < 1.0f) { lz_ += lp_ * (s - lz_); s = lz_; }
                dst_[i * 2] += s * V->vl * cg_; dst_[i * 2 + 1] += s * V->vr * cg_; if (rv_ > 0.0f) rin[i] += s * (V->vl + V->vr) * 0.5f * cg_ * rv_; V->pos += V->step;
            }
            V->lz = lz_;
        }
        {   /* the echo */
            static float cb_[4][2400], cl_[4], ap_[2][400]; static int ci_[4], ai_[2]; static const int CL_[4] = { 1687, 1601, 2053, 2251 }, AL_[2] = { 347, 113 };
            float wet_ = g_audio_fx ? g_rv_wet : 0.0f, fb_ = g_rv_fb, dm_ = g_rv_damp; static float wetp_ = 0.0f;
            for (int i = 0; i < SND_GRAIN; i++) {
                float x = rin[i] + 1e-15f, o_[4];
                for (int c = 0; c < 4; c++) { float y = cb_[c][ci_[c]]; cl_[c] = y * (1.0f - dm_) + cl_[c] * dm_; cb_[c][ci_[c]] = x + cl_[c] * fb_; if (++ci_[c] >= CL_[c]) ci_[c] = 0; o_[c] = y; }
                float l_ = o_[0] + o_[2] + 0.3f * (o_[1] + o_[3]), r_ = o_[1] + o_[3] + 0.3f * (o_[0] + o_[2]);
                { float b_ = ap_[0][ai_[0]]; ap_[0][ai_[0]] = l_ + b_ * 0.5f; l_ = b_ - l_ * 0.5f; if (++ai_[0] >= AL_[0]) ai_[0] = 0; }
                { float b_ = ap_[1][ai_[1]]; ap_[1][ai_[1]] = r_ + b_ * 0.5f; r_ = b_ - r_ * 0.5f; if (++ai_[1] >= AL_[1]) ai_[1] = 0; }
                float w_ = wetp_ + (wet_ - wetp_) * ((float)i / SND_GRAIN);
                acc[i * 2] += l_ * w_ * 0.22f; acc[i * 2 + 1] += r_ * w_ * 0.22f;
            }
            wetp_ = wet_;
        }
        {   /* the mix: duck the background under loud effects and under speech, then ride the peaks */
            static float duck_ = 1.0f, sfx_ = 1.0f, lim_ = 1.0f; float pk_ = 0.0f, k_ = g_snd_master * (1.0f / 32768.0f);
            for (int i = 0; i < SND_GRAIN * 2; i++) { float a_ = acc[i] < 0.0f ? -acc[i] : acc[i]; if (a_ > pk_) pk_ = a_; }
            pk_ *= k_;
            float dt_ = 1.0f - (pk_ - 0.2f) * 1.3f; if (dt_ > 1.0f) dt_ = 1.0f; if (dt_ < 0.5f) dt_ = 0.5f; if (speech_ && dt_ > 0.65f) dt_ = 0.65f; if (!g_audio_fx) dt_ = 1.0f;
            float d0_ = duck_, s0_ = sfx_; duck_ += (dt_ < duck_ ? 0.6f : 0.04f) * (dt_ - duck_); { float st_ = (speech_ && g_audio_fx) ? 0.8f : 1.0f; sfx_ += 0.2f * (st_ - sfx_); }
            float pf_ = 0.0f;
            for (int i = 0; i < SND_GRAIN; i++) { float t_ = (float)i / SND_GRAIN, dg_ = d0_ + (duck_ - d0_) * t_, sg_ = s0_ + (sfx_ - s0_) * t_;
                acc[i * 2] = acc[i * 2] * sg_ + accA[i * 2] * dg_; acc[i * 2 + 1] = acc[i * 2 + 1] * sg_ + accA[i * 2 + 1] * dg_;
                float a_ = acc[i * 2] < 0.0f ? -acc[i * 2] : acc[i * 2], b_ = acc[i * 2 + 1] < 0.0f ? -acc[i * 2 + 1] : acc[i * 2 + 1]; if (a_ > pf_) pf_ = a_; if (b_ > pf_) pf_ = b_; }
            pf_ *= k_; float lt_ = pf_ > 0.74f ? 0.74f / pf_ : 1.0f, l0_ = lim_; if (lt_ < lim_) lim_ = lt_; else lim_ += 0.03f * (lt_ - lim_);
            if (l0_ < 0.999f || lim_ < 0.999f) for (int i = 0; i < SND_GRAIN; i++) { float t_ = (float)i / (SND_GRAIN * 0.25f); if (t_ > 1.0f) t_ = 1.0f; float g_ = l0_ + (lim_ - l0_) * t_; acc[i * 2] *= g_; acc[i * 2 + 1] *= g_; }      /* (the gain comes down over the first quarter of the buffer; the soft clip below catches what gets through) */
        }
        for (int i = 0; i < SND_GRAIN * 2; i++) {                      // gentle limiter instead of hard clipping when several sounds stack up
            float y = acc[i] * g_snd_master * (1.0f / 32768.0f), a = y < 0.0f ? -y : y;
            if (a > 0.85f) { float t = 0.85f + 0.15f * tanhf((a - 0.85f) * (1.0f / 0.15f)); y = y < 0.0f ? -t : t; }
            if (any_) { static uint32_t rs_ = 2463534242u; rs_ ^= rs_ << 13; rs_ ^= rs_ >> 17; rs_ ^= rs_ << 5; static float rp_; float r_ = (float)(rs_ & 0xFFFFu) * (1.0f / 65536.0f); y = y * 32767.0f + (r_ - rp_); rp_ = r_; }      // dither: quiet sounds (the ambient loops turned right down) were cut off at the last bit, which is a steady fizz; a tiny shaped noise turns that into a far fainter hiss (only while something plays, so silence stays silent)
            else y *= 32767.0f;
            y += y < 0.0f ? -0.5f : 0.5f; if (y > 32767.0f) y = 32767.0f; if (y < -32768.0f) y = -32768.0f;
            buf[i] = (int16_t)y;
        }
        { uint64_t t0_ = sceKernelGetProcessTimeWide(); int r = sceAudioOutOutput(g_snd_port, buf); static int errs;
          { static int quick; if (sceKernelGetProcessTimeWide() - t0_ < 2000) { if (++quick > 40) sceKernelDelayThread(5000); } else quick = 0; }          // the call normally blocks for a whole buffer; if it keeps coming back at once, don't spin
          if (r < 0) { if (errs == 0) snd_log("audio output error", r, 0); if (++errs > 50) g_snd_run = 0; sceKernelDelayThread(10000); } else errs = 0; }
    }
    return 0;
}
static void snd_init(void) {
    { FILE *f_ = fopen("ux0:data/bbpsx/audio_fx_off.txt", "r"); if (f_) { fclose(f_); g_audio_fx = 0; } }
    int total = 0; g_snd_cap[S_STEP] = 2; g_snd_fade[S_LANTERN] = 2200; g_snd_loop[S_AMB_WIND] = g_snd_loop[S_AMB_RAIN] = g_snd_loop[S_AMB_WATER] = g_snd_loop[S_AMB_LAMP] = 1; g_snd_fade[S_THUNDER] = 1800; g_snd_fade[S_BELL] = 1800;
    { static const struct { int s, ms; } cf[] = { {S_SWING,160},{S_SWING_HEAVY,220},{S_HIT,160},{S_GUN,450},{S_PARRY,300},{S_VISC,450},{S_ENEMY_SWING,160},{S_BOSS_SWING,220},{S_BOSS_SWING_B,220},{S_PLAYER_HURT,250},{S_ENEMY_DEATH,350},{S_DODGE,140},{S_RAT_ATK,200},{S_CROW_ATK,250},{S_ENEMY_HURT,220},{S_RAT_HURT,180},{S_RAT_DEATH,250},{S_CROW_DEATH,250},{S_BOSS_HURT,260},{S_BOSS_DEATH,600},{S_BOSS_YELL,300},{S_BOSS_DASH,250},{S_BOSS_GROWL,350},{S_BOSS_AXE,300},{S_BOSS_BEAST,500},{S_LIGHTNING,1400},{S_BOULDER_HIT,300},{S_SPLASH,250} };
      for (unsigned i = 0; i < sizeof cf / sizeof cf[0]; i++) if (!g_snd_fade[cf[i].s]) g_snd_fade[cf[i].s] = cf[i].ms; }   // combat tails fade out instead of cutting                              // footsteps: only the first two files
    if (log_on()) { FILE *f = fopen("ux0:data/bbpsx/snd_log.txt", "w"); if (f) fclose(f); }
    vol_init();
    g_snd_stage = 0; { FILE *f = fopen("ux0:data/bbpsx/audio.txt", "r"); if (f) { if (fscanf(f, "%d %d %d", &g_snd_stage, &g_snd_maxfiles, &g_snd_prio) < 1) g_snd_stage = 0; fclose(f); } }
    if (g_snd_maxfiles < 300) g_snd_maxfiles = 999;                  // an old debugging limit in audio.txt must not cut off the sounds at the end of the list (the ambient loops)       // "stage [max files to load]"
    snd_log("init: stage", g_snd_stage, 0);
    if (g_snd_stage < 1) return;
    snd_log("init: loading", 0, 0);
    for (int pass_ = 0; pass_ < 3; pass_++) for (int s = 0; s < S_COUNT; s++) for (int v = 0; v < SND_VAR; v++) {      // snd_prio: Eileen and the weapon clips first, then 3 variants of everything else, then the rest while memory lasts
        if (pass_ == 0 ? s < S_E_OH : (s >= S_E_OH || (pass_ == 1 ? v >= 3 : v < 3))) continue;
        char path[128]; snprintf(path, sizeof path, "ux0:data/bbpsx/snd/%s_%d.wav", SND_NAMES[s], v + 1);
        if (total >= g_snd_maxfiles) break;
        { struct mallinfo mi = mallinfo(); snd_log(path, (int)(mi.uordblks / 1024), (int)(mi.arena / 1024)); }          // heap in use / heap size, KB, before each file
        if (snd_load_wav(path, &g_snd[s][g_snd_nv[s]], g_snd_loop[s] ? 24 : (s == S_MUSICBOX ? 16 : ((s >= S_E_OH && s <= S_DL_16) ? 30 : 4)), !g_snd_loop[s], 0)) {
            Snd *q = &g_snd[s][g_snd_nv[s]];
            if (g_snd_loop[s] && q->n > SND_RATE) {                      // make it loop seamlessly: blend the tail into the head and drop the tail
                int xf = SND_RATE * 3 / 4; if (xf > q->n / 3) xf = q->n / 3;
                for (int i = 0; i < xf; i++) { float t = (float)i / (float)xf, a = sinf(t * 1.5707963f), b = cosf(t * 1.5707963f); q->d[i] = (int16_t)(q->d[i] * a + q->d[q->n - xf + i] * b); }
                q->n -= xf;
            }
            if (g_snd_fade[s] > 0 && q->n > 0) { int fn = g_snd_fade[s] * SND_RATE / 1000; if (fn > q->n / 2) fn = q->n / 2; for (int i = 0; i < fn; i++) { float k = (float)(fn - i) / (float)fn; q->d[q->n - fn + i] = (int16_t)(q->d[q->n - fn + i] * k * k); } }       // smooth tail
            g_snd_nv[s]++; total++;
        }
    }
    snd_log("init: loaded files, KB", total, (int)(g_snd_bytes / 1024));
    { char t_[64]; snprintf(t_, sizeof t_, "weapon clips loaded: %d", g_snd_nv[S_W_BLD_CURVE] + g_snd_nv[S_W_TONI_ACT] + g_snd_nv[S_W_SHOT_SHOOT] + g_snd_nv[S_W_CANE_ASM]); snd_log(t_, 0, 0); }
    if (!total || g_snd_stage < 2) return;
    g_snd_port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN, SND_GRAIN, SND_RATE, SCE_AUDIO_OUT_MODE_STEREO);
    snd_log("init: audio port", g_snd_port, 0);
    if (g_snd_port < 0) return;
    if (g_snd_stage < 3) { g_snd_run = 1; return; }
    g_snd_run = 1; g_snd_thread = sceKernelCreateThread("bbpsx_snd", snd_thread_fn, g_snd_prio == 2 ? 0x10000100 : 0x60, 0x20000, 0, 0, NULL);
    snd_log("init: thread", g_snd_thread, 0);
    if (g_snd_thread >= 0) { int r = sceKernelStartThread(g_snd_thread, 0, NULL); snd_log("init: thread started", r, 0); } else g_snd_run = 0;
}
static void snd_quit(void) {
    snd_log("quit: stopping audio", 0, 0);
    g_snd_run = 0; if (g_snd_thread >= 0) { sceKernelWaitThreadEnd(g_snd_thread, NULL, NULL); sceKernelDeleteThread(g_snd_thread); g_snd_thread = -1; }
    if (g_snd_port >= 0) { sceAudioOutReleasePort(g_snd_port); g_snd_port = -1; }
}
static Voice g_vpend[4];      /* sounds waiting one frame for a voice that was taken from a quieter sound */
static void snd_pend_flush(void) {
    for (int q = 0; q < 4; q++) { Voice *P = &g_vpend[q]; if (!P->on) continue; P->on = 0;
        int vi = -1; for (int i = AMB_VOICES; i < NVOICE; i++) if (!g_vo[i].on) { vi = i; break; } if (vi < 0) continue;
        Voice *V = &g_vo[vi]; V->d = P->d; V->n = P->n; V->pos = 0.0; V->step = P->step; V->vl = P->vl; V->vr = P->vr; V->loop = 0; V->cd = NULL; V->cat = P->cat; V->lp = P->lp; V->lz = 0.0f; V->lz2 = V->lz3 = 0.0f; V->rv = P->rv; V->dly = P->dly; V->pri = P->pri; V->pk = P->pk; __sync_synchronize(); V->on = 1; }
}
static void snd_play_lr(int slot, float vl, float vr, float pitch) {
    if (!g_snd_run) return;
    if (slot == S_SWING_HEAVY && !g_snd_nv[slot]) slot = S_SWING;
    if (slot < 0 || slot >= S_COUNT || !g_snd_nv[slot]) return;
    int n = g_snd_nv[slot]; if (g_snd_cap[slot] && n > g_snd_cap[slot]) n = g_snd_cap[slot];
    int k = (int)(frand() * n) % n; if (n > 1 && k == g_snd_last[slot]) k = (k + 1) % n; g_snd_last[slot] = k;
    float nlp_ = g_nx_lp, nrv_ = g_nx_rv; int ndl_ = g_nx_dly, npr_ = g_nx_pri; g_nx_lp = 1.0f; g_nx_rv = -1.0f; g_nx_dly = 0; g_nx_pri = 0;
    if (g_audio_fx && slot < 512) { unsigned t_ = g_snd_tick; if (g_snd_when[slot] && t_ - g_snd_when[slot] < 2u && !ndl_) { vl *= 0.6f; vr *= 0.6f; } g_snd_when[slot] = t_ ? t_ : 1u; }      /* the same sound again within about 40 ms (three enemies hit by one swing): quieter, so they do not add up to a bang */
    int vi = -1; for (int i = AMB_VOICES; i < NVOICE; i++) if (!g_vo[i].on) { vi = i; break; }
    if (vi < 0 && g_audio_fx) {      /* every voice busy: the quietest old sound that is not protected makes way, if it is quieter than this one */
        float q_ = vl + vr; for (int i = AMB_VOICES; i < NVOICE; i++) { const Voice *o_ = &g_vo[i]; if (o_->pri || o_->loop || o_->cd) continue; float l_ = o_->pk * (o_->n > 0 ? 1.0f - 0.7f * (float)(o_->pos / o_->n) : 1.0f); if (l_ < q_) { q_ = l_; vi = i; } }
        if (vi >= 0) {      /* (the old sound is stopped now; the new one starts on the next frame, once the mixer has let go of that voice: its fields must not change under the mixer's feet) */
            g_vo[vi].on = 0; __sync_synchronize();
            for (int q = 0; q < 4; q++) if (!g_vpend[q].on) { Voice *P = &g_vpend[q]; memset(P, 0, sizeof *P); P->d = g_snd[slot][k].d; P->n = g_snd[slot][k].n; P->step = pitch * g_snd[slot][k].step; P->vl = vl; P->vr = vr; P->cat = g_snd_cat[slot]; P->lp = nlp_; P->rv = nrv_ >= 0.0f ? nrv_ : (P->cat == 0 ? 1.0f : (P->cat == 2 ? 0.6f : 0.5f)); P->dly = ndl_; P->pri = npr_; P->pk = vl + vr; P->on = 1; break; }
            return;
        }
    }
    if (vi < 0) return;
    Voice *V = &g_vo[vi]; V->d = g_snd[slot][k].d; V->n = g_snd[slot][k].n; V->pos = 0.0; V->step = pitch * g_snd[slot][k].step; V->vl = vl; V->vr = vr; V->loop = 0; V->cd = NULL; V->cat = g_snd_cat[slot];
    V->lp = nlp_; V->lz = 0.0f; V->lz2 = V->lz3 = 0.0f; V->rv = nrv_ >= 0.0f ? nrv_ : (V->cat == 0 ? 1.0f : (V->cat == 2 ? 0.6f : 0.5f)); V->dly = ndl_; V->pri = npr_ || slot == S_PLAYER_HURT || slot == S_PARRY || slot == S_VISC || slot == S_PLAYER_DEATH || slot == S_YOUDIED; V->pk = vl + vr;
    __sync_synchronize(); V->on = 1;
}
// transform sound for the saw cleaver / blood spear / cane: the first 0.25 s of the switch clip, faded out  (xform_snd)
static int16_t *g_xf_d[SND_VAR]; static int g_xf_n[SND_VAR];
static void snd_xform(float vol) {
    if (!g_snd_run || !g_snd_nv[S_SWITCH]) return;
    int k = (int)(frand() * g_snd_nv[S_SWITCH]) % g_snd_nv[S_SWITCH]; if (k >= SND_VAR) k = 0;
    if (!g_xf_d[k]) { int n = SND_RATE / 4; const Snd *q = &g_snd[S_SWITCH][k]; if (n > q->n) n = q->n; if (n < 16) return;
        g_xf_d[k] = malloc(n * sizeof(int16_t)); if (!g_xf_d[k]) return; g_xf_n[k] = n;
        int fn = n * 2 / 3; for (int i = 0; i < n; i++) { float g = 1.0f; if (i >= n - fn) { g = (float)(n - i) / (float)fn; g *= g; } g_xf_d[k][i] = (int16_t)(q->d[i] * g); } }
    int vi = -1; for (int i = AMB_VOICES; i < NVOICE; i++) if (!g_vo[i].on) { vi = i; break; }
    if (vi < 0) return;
    Voice *V = &g_vo[vi]; V->d = g_xf_d[k]; V->n = g_xf_n[k]; V->pos = 0.0; V->step = g_snd[S_SWITCH][k].step; V->vl = vol; V->vr = vol; V->loop = 0; V->cd = NULL; V->cat = 0; V->lp = 1.0f; V->lz = 0.0f; V->lz2 = V->lz3 = 0.0f; V->rv = 1.0f; V->dly = 0; V->pri = 0; V->pk = vol * 2.0f; __sync_synchronize(); V->on = 1;
}
static void snd_stop_dlg(void) {      // dlg_mute: silence every spoken dialogue line still playing (Eileen's and Gehrman's), so a skipped line doesn't talk over the next one
    for (int s = S_E_OH; s <= S_DL_16; s++) for (int v = 0; v < g_snd_nv[s] && v < SND_VAR; v++) { const int16_t *d = g_snd[s][v].d; if (!d) continue; for (int q = AMB_VOICES; q < NVOICE; q++) if (g_vo[q].on && g_vo[q].d == d) g_vo[q].on = 0; }
}
static void snd_play(int slot, float vol) { snd_play_lr(slot, vol, vol, 0.95f + frand() * 0.1f); }
static int wsl(int s, int open) {          // the player's weapon sound: the weapon's own clips (assets/Audio/Gameplay/WeaponSpecific) when it has them, else the shared slot
    int w = wpn_r(), l = wpn_l(), o = s;
    if (s == S_SWING) { if (w == 4) o = S_W_BLD_CURVE; else if (w == 10 && open) o = S_W_CANE_CHAIN; }
    else if (s == S_SWING_HEAVY) { if (w == 4) o = S_W_BLD_WHIRL; else if (w == 10 && open) o = S_W_CANE_CHAIN; }
    else if (s == S_GUN) { if (l == 6 || l == 7) o = S_W_SHOT_SHOOT; }
    else if (s == S_DODGE) { if (w == 4) o = S_W_BLD_SLIDE; }
    return g_snd_nv[o] ? o : s;
}
static void wxform(void) {                  // SQUARE: transform the right-hand weapon
    int w = wpn_r(), a = -1, b = -1;
    if (w == 0) a = S_W_CLEAV_XFORM; else if (w == 2) a = S_W_SPEAR_XFORM; else if (w == 4) { a = S_W_BLD_XFORM; b = S_W_BLD_GLEAM; } else if (w == 10) a = S_W_CANE_ASM;
    if (a >= 0 && g_snd_nv[a]) { snd_play(a, 0.9f); if (b >= 0 && g_snd_nv[b]) snd_play(b, 0.6f); } else snd_xform(0.6f);
}
// a sound out in the world: quieter with distance, panned by where it is relative to the camera
static void snd_play_at_p(int slot, float x, float y, float vol, float pitch);
static void snd_play_at(int slot, float x, float y, float vol) { snd_play_at_p(slot, x, y, vol, 0.95f + frand() * 0.1f); }
static float g_rally_cd, g_aggro_cd;
static float g_noise = 0.0f; static int g_sneak = 0;      /* enemy_hearing: how far (m) the sound you are making carries this frame, and whether you are creeping */
static float hear_scale(void) { static float v_ = -1.0f; if (v_ < 0.0f) { v_ = 1.0f; FILE *f_ = fopen("ux0:data/bbpsx/hearing.txt", "r"); if (f_) { float a_; if (fscanf(f_, "%f", &a_) == 1 && a_ >= 0.0f && a_ <= 4.0f) v_ = a_; fclose(f_); } } return v_; }      /* hearing.txt: 1 = normal, 0 = deaf, 2 = twice as sharp */
static float g_lure_x, g_lure_y, g_lure_z, g_lure_t;      // pebble_lure: where a pebble landed; idle enemies nearby walk to it while the timer runs
static int g_thr_pend, g_thr_kind, g_thr_inv; static float g_thr_cd;      // throwables: a throw is wound up (1 = pebble, 2 = molotov), which bag slot it comes from, and the cooldown
static void snd_play_at_p(int slot, float x, float y, float vol, float pitch) {
    float dx = x - g_plx, dy = y - g_ply, d = sqrtf(dx * dx + dy * dy); if (d > 45.0f) return;
    float att = 1.0f / (1.0f + d * d * 0.03f), hl = sqrtf(g_camfx * g_camfx + g_camfy * g_camfy), rx = hl > 1e-4f ? g_camfy / hl : 1.0f, ry = hl > 1e-4f ? -g_camfx / hl : 0.0f;
    float pan = d > 0.5f ? (dx * rx + dy * ry) / d : 0.0f, v = vol * att;
    if (!g_audio_fx) { snd_play_lr(slot, v * (pan > 0.0f ? 1.0f - pan * 0.7f : 1.0f), v * (pan < 0.0f ? 1.0f + pan * 0.7f : 1.0f), pitch); return; }
    float lp_ = 1.0f;
    if (d > 12.0f) { lp_ = 1.0f - (d - 12.0f) * (0.6f / 30.0f); if (lp_ < 0.4f) lp_ = 0.4f; }      /* far away: the top end goes first */
    if (d > 2.5f) {      /* behind a wall: dull and quieter (a ray from your head to the source, at head height) */
        float o_[3] = { g_plx, g_ply, g_plz + 1.5f }, dr_[3] = { dx / d, dy / d, 0.0f }, th_;
        if (cw_raycast(&world, o_, dr_, d - 0.6f, &th_)) { lp_ *= 0.16f; v *= 0.7f; }
    }
    if (pan > 1.0f) pan = 1.0f; if (pan < -1.0f) pan = -1.0f;
    float gl_ = cosf((pan + 1.0f) * 0.7853982f) * 1.4142136f, gr_ = sinf((pan + 1.0f) * 0.7853982f) * 1.4142136f;      /* even level across the field; a sound hard to one side still leaks a little into the other ear */
    if (gl_ > 1.15f) gl_ = 1.15f; if (gr_ > 1.15f) gr_ = 1.15f; if (gl_ < 0.2f) gl_ = 0.2f; if (gr_ < 0.2f) gr_ = 0.2f;
    /* boss_voices: the Amygdala and the Moon Presence borrow the Cleric Beast's cries; each gets its own voice by pitch and by a second, later layer. Amygdala: higher and chittering over a deep undertone. Moon Presence: slow and low, with a thin high echo of itself a moment after */
    int cbs_ = (slot == S_CB_ROAR || slot == S_CB_HOWL || slot == S_CB_HURT || slot == S_CB_DEATH), bossv_ = cbs_ || slot == S_CB_SWING || slot == S_CB_IMPACT || slot == S_CB_STEP;
    if (bossv_ && rl_map()) {      /* Rom: thin, high and quiet, with a higher glassy ring after it */
        g_nx_lp = lp_; snd_play_lr(slot, v * gl_ * 0.7f, v * gr_ * 0.7f, pitch * 1.55f);
        if (cbs_) { g_nx_lp = lp_; g_nx_dly = (int)(SND_RATE * 0.12f); g_nx_rv = 1.6f; snd_play_lr(slot, v * gl_ * 0.3f, v * gr_ * 0.3f, pitch * 2.3f); }
        return;
    }
    if (bossv_ && moon_map()) {
        float p_ = pitch * (cbs_ ? 0.7f : 0.82f);
        g_nx_lp = lp_; g_nx_pri = cbs_; snd_play_lr(slot, v * gl_, v * gr_, p_);
        if (cbs_) { g_nx_lp = lp_; g_nx_dly = (int)(SND_RATE * 0.21f); g_nx_rv = 1.6f; snd_play_lr(slot, v * gl_ * 0.4f, v * gr_ * 0.4f, p_ * 1.5f); }
        return;
    }
    if (bossv_ && rom_map()) {
        float p_ = pitch * (cbs_ ? 1.24f : 1.1f);
        g_nx_lp = lp_; g_nx_pri = cbs_; snd_play_lr(slot, v * gl_, v * gr_, p_);
        if (cbs_) { g_nx_lp = lp_ * 0.5f; g_nx_dly = (int)(SND_RATE * 0.06f); snd_play_lr(slot, v * gl_ * 0.55f, v * gr_ * 0.55f, p_ * 0.5f); }
        return;
    }
    g_nx_lp = lp_; snd_play_lr(slot, v * gl_, v * gr_, pitch);
}
/* snd_place_update: what the echo should be where you stand. Three rays go up from your head (straight, and tilted two ways); roofs they find mean indoors, and the higher the roof the longer the ring. Open sky: a short, faint slap. The chapel and the lake arenas ring longest. Checked four times a second and eased in, so walking through a door changes the sound smoothly */
static void snd_place_update(float dt, float px, float py, float pz) {
    static float t_ = 0.0f, wet_ = 0.06f, fb_ = 0.72f, tw_ = 0.06f, tf_ = 0.72f, td_ = 0.35f, dm_ = 0.35f;
    t_ -= dt;
    if (t_ <= 0.0f) {
        t_ = 0.25f; int hits_ = 0; float hs_ = 0.0f, o_[3] = { px, py, pz + 1.5f }; static const float D_[3][3] = { { 0.0f, 0.0f, 1.0f }, { 0.45f, 0.2f, 0.87f }, { -0.3f, -0.4f, 0.866f } };
        for (int k = 0; k < 3; k++) { float th_; if (cw_raycast(&world, o_, D_[k], 30.0f, &th_)) { hits_++; hs_ += th_; } }
        if (hits_ >= 2) { float h_ = hs_ / hits_; if (h_ > 16.0f) h_ = 16.0f; tw_ = 0.2f + 0.008f * h_; tf_ = 0.76f + 0.0075f * h_; td_ = 0.3f; }      /* indoors */
        else if (hits_ == 1) { tw_ = 0.12f; tf_ = 0.76f; td_ = 0.35f; }      /* a doorway, an arch */
        else { tw_ = 0.05f; tf_ = 0.7f; td_ = 0.45f; }      /* open air */
        if (!strcasecmp(cur_map, "oedonchapel")) { tw_ += 0.08f; tf_ += 0.02f; }
        if (rom_map()) { if (tw_ < 0.16f) tw_ = 0.16f; if (tf_ < 0.86f) tf_ = 0.86f; td_ = 0.25f; }      /* the lake: wide, open and cold: a long thin tail */
        if (tf_ > 0.9f) tf_ = 0.9f; if (tw_ > 0.4f) tw_ = 0.4f;
    }
    float k_ = dt * 1.5f; if (k_ > 1.0f) k_ = 1.0f;
    wet_ += (tw_ - wet_) * k_; fb_ += (tf_ - fb_) * k_; dm_ += (td_ - dm_) * k_;
    g_rv_wet = wet_; g_rv_fb = fb_; g_rv_damp = dm_;
}
static void rally_ping_v(float amt, float vol) { if (amt > 1.5f && g_rally_cd <= 0.0f) { snd_play(S_RECOVER, vol); g_rally_cd = 0.4f; } }
static void rally_ping(float amt) { rally_ping_v(amt, 0.8f); }       // health won back by hitting

