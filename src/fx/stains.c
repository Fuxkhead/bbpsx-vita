// fx/stains.c: blood state, stains
// ---- blood: droplets that spray off every hit and fall to the floor as flat splatters
#define BL_MAX   420
#define SPL_MAX  96
typedef struct { float x, y, z, vx, vy, vz, life, size; } BDrop;
typedef struct { float x, y, z, size, rot, age, maxage; } BSplat;
#define SMK_MAX 110
typedef struct { float x, y, z, vx, vy, vz, life, size; } BSmoke;
static BSmoke g_smk[SMK_MAX]; static GLuint smokeTex;
static BDrop g_bl[BL_MAX]; static BSplat g_spl[SPL_MAX]; static int g_spl_n;
static GLuint bloodDropTex, bloodSplatTex;
static float g_plx, g_ply, g_plz, g_shake, g_plface;
static float g_lb_hp[5], g_lb_pt[3]; static int g_lb_broke, g_lb_pt_ok, g_lb_req;      /* limb_break: the three beast bosses have limbs that break (0 right arm, 1 left arm, 2 head, 3 legs, 4 tail); g_lb_pt = where your blade was when it struck */
static void limb_reset(void);
static const char g_velf_pad[6000] __attribute__((used)) = { 1 };      /* velf_pad: padding only. vita-elf-create needs about 3.5 KB of free room straight after the program's code, before its data starts; the last build happened to end just short of that ("Cannot allocate 3524 bytes for SCE data at end of segment 0"). These bytes move the end of the code so the room is there again. If that error ever comes back, change 6000 to another size (say 12000) */
static float g_slow_t, g_slow_k = 1.0f;      /* boss_cine: the whole game runs at g_slow_k of its speed for g_slow_t more (real) seconds: the killing blow, a visceral, a phase change, a heavy hit. An empty ux0:data/bbpsx/cine_off.txt turns it off */
static void cine_slow(float secs, float k) { (void)secs; (void)k; }      /* boss_cine: slow motion is switched off (asked for): the flashes and camera shake at those moments stay */
typedef struct { uint16_t v[3]; float b0, b1, size, rot, age, life; } Stain;      // blood on the Hunter: stuck to a triangle of his model (corner indices + where in it), so it moves with his animation
#define STAIN_MAX 130
static Stain g_stain[STAIN_MAX]; static int g_stain_n; static GLuint stainTex;
static int stain_off(void) {      // noblood_switch: a file ux0:data/bbpsx/noblood.txt turns the blood patches on the Hunter off (to tell whether they are what changes his colour)
    static int v = -1; if (v < 0) { { FILE *nf_ = fopen("ux0:data/bbpsx/noblood.txt", "rb"); v = nf_ ? 1 : 0; if (nf_) fclose(nf_); } maplog("blood patches: %s%s", v ? "OFF (noblood.txt)" : "on", ""); }
    return v;
}
static void stain_add(int n, float zlo, float zhi) {      // pick triangles of the body (not the hats or weapons) between those heights, side-on to the middle of the body
    if (stain_off()) return;
    if (!HUNT.ok || !HUNT.skinned || !HUNT.nS) return;
    float ztop_ = 0.0f; for (uint32_t si = 0; si < HUNT.nS; si++) { if (HUNT.sec[si].flag != 0) continue; const uint16_t *ix_ = HUNT.idx + HUNT.sec[si].start; for (uint32_t q_ = 0; q_ < HUNT.sec[si].count; q_++) { float z_ = HUNT.skinned[ix_[q_] * 5 + 2]; if (z_ > ztop_) ztop_ = z_; } }      // head_pose: the top of his head in this very pose (a hurt or bent-over animation lowers it, which let blood onto the face)
    float zhead_ = ztop_ - 0.42f; if (zhead_ > 1.45f || ztop_ < 0.5f) zhead_ = 1.45f;
    int ok_ = 0; if (zhi > zhead_) zhi = zhead_;      // the body: up to the shoulders; the head gets at most 8% of the spots (below)
    for (int k = 0; k < n; k++) {
        float cr_ = frand(); int cls_ = cr_ < 0.5f ? 0 : (cr_ < 0.8f ? 2 : 1), head_ = 0;      // no_head_blood: the hat and face stay clean
         float zt_ = head_ ? 1.5f + frand() * 0.3f : zlo + frand() * (zhi - zlo);      // 50% front, 30% back, 20% sides; the height is picked first so the dense head / hand triangles don't hog it
        for (int tries = 0; tries < 400; tries++) {
            uint32_t si = (uint32_t)(frand() * HUNT.nS); if (si >= HUNT.nS) si = HUNT.nS - 1;
            if (HUNT.sec[si].flag != 0 || HUNT.sec[si].count < 3) continue;
            uint32_t nt = HUNT.sec[si].count / 3, ti = (uint32_t)(frand() * nt); if (ti >= nt) ti = nt - 1;
            const uint16_t *ix = HUNT.idx + HUNT.sec[si].start + ti * 3; const float *P0 = HUNT.skinned + ix[0] * 5, *P1 = HUNT.skinned + ix[1] * 5, *P2 = HUNT.skinned + ix[2] * 5;
            float cz = (P0[2] + P1[2] + P2[2]) / 3.0f; if (fabsf(cz - zt_) > (tries < 250 ? 0.1f : 0.35f)) continue;
            { float cx0_ = (P0[0] + P1[0] + P2[0]) / 3.0f, cy0_ = (P0[1] + P1[1] + P2[1]) / 3.0f; if (cx0_ * cx0_ + cy0_ * cy0_ > 1e-4f) { float ang_ = fabsf(atan2f(cy0_, cx0_)); if (cls_ == 0 ? ang_ > 1.3f : (cls_ == 2 ? ang_ < 2.0f : (ang_ < 1.3f || ang_ > 2.0f))) continue; } }      // model +x is the way he faces
            float ux = P1[0] - P0[0], uy = P1[1] - P0[1], uz = P1[2] - P0[2], vx = P2[0] - P0[0], vy = P2[1] - P0[1], vz = P2[2] - P0[2];
            float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx, nl = sqrtf(nx * nx + ny * ny + nz * nz);
            if (nl < 1e-6f) continue;
            float cx = (P0[0] + P1[0] + P2[0]) / 3.0f, cy = (P0[1] + P1[1] + P2[1]) / 3.0f, cl = sqrtf(cx * cx + cy * cy);
            if ((g_att[1] == 3 || g_att[1] == 7) && cx < -0.16f && cz > 0.3f && cz < 1.05f) continue;      // foreign_tail: the foreign garb has no coat tail, so nothing sticks where the Hunter's own coat hangs behind him
            if (cz > zhead_ || cl > 0.55f || (cl > 0.3f && (cx > 0.25f || cz < 0.8f))) continue;      // arm_blood: the upper arms and sleeves get blood, but not the hands or forearms out in front (where the weapons are) and never the hat
            if (cl > 1e-3f && fabsf((nx * cx + ny * cy) / (nl * cl)) < 0.2f) continue;      // faces up / down / along the body: nothing would show
            Stain *q = &g_stain[g_stain_n++ % STAIN_MAX];
            q->v[0] = ix[0]; q->v[1] = ix[1]; q->v[2] = ix[2];
            q->b0 = frand() * 0.7f; q->b1 = frand() * (1.0f - q->b0); q->size = 0.03f + frand() * 0.04f; q->rot = frand() * 6.2832f; q->age = 0.0f; q->life = 22.0f + frand() * 10.0f;
            ok_++; break;
        }
    }
    (void)ok_;      // log_quiet: this line was written on every hit, in the middle of the fight
}
static int g_were_counter = -1, g_were_vdeath = -1, g_were_vsurv = -1;      // werewolf: stagger / visceral animations (same indices for every copy)
static int g_cb_hide, g_cb_hide_ok; static float g_cb_z0;      // cb_intro: he waits out of sight behind the back wall of the arena until you come in, then leaps over it
static int g_cb_landed;      // cb_intro: the leap has touched down (the slam of the animation lands now)
static int g_cb_intro;      // cb_intro: 1 the beast leaps in from his spawn, 2 he roars
static int g_gh_chain, g_gh_atkn, g_pl_heal_go, g_pl_shot_go, g_pl_atk_go; static float g_gh_punish, g_gh_pcd, g_gh_atkwin;      /* gh_hard: Gehrman's combo length left / your attack count / your heal, shot and swing events / delayed punish timer, its cooldown, the attack-string window */
static int g_gb_leap, g_gb_chain; static float g_gb_l0[3], g_gb_l1[3], g_gb_lcd, g_gb_ft;      // gb_ai: a leap between floors in progress (from, to), the time until the next one, a combo left, the next fire trail
typedef struct { float x, y, z, t, tick; } GhFire; static GhFire g_ghf[4];      /* gh_hard: the torch's burning ground (phase 2) */
static void moon_fx_reset(void);
static int g_mp_drain, g_mp_drain_req, g_amg_arms; static float g_mp_drain_cd, g_mp_open_t; static void cb_roar_shake(float amt);      /* real_feel: the Moon Presence's blood drain (0 none, 1 roaring, 2 done) and the opening after it; the Amygdala has torn his arms off */
static int g_pl_roll_go, g_cb_chain, g_cb_p2; static float g_cb_punish, g_cb_pcd, g_cb_rate_x = 1.0f;      // cb_hard: the player rolled / combo length left / rage announced / delayed punish timer / its cooldown / speed of a lunge
static float g_burn_dmg;      /* burning ground: damage that hurts without a flinch, so you can still move or roll out of the fire */
static float g_pl_pend[2], g_cam_lag[2];      /* smooth shove: pending knockback eased in over frames; camera lag so the view glides after a push */
static float g_pl_pull[2];      /* gh_redo: the boss drags / shoves you: a sideways step the main loop applies (through the world's collision) next frame */
static float g_gh_warp = 1.0f;      /* gh_delay: how fast the current blow is playing against its normal pace */
typedef struct { float x, y, z, dx, dy, t; int on, hit; } GhWave; static GhWave g_gwv[3];      /* gh_wave: the crescents of light his scythe throws */
typedef struct { float x, y, z, r, sp, dm, t; int a, hit; } GhRing; typedef struct { float x, y, z, fuse; int on; } GhBlast;      /* gh_redo: an expanding gust / a ground blast about to go off */
static GhRing g_gring[4]; static GhBlast g_gbl[4]; static float g_gh_arc_cd, g_gh_pull_cd, g_gh_step_cd, g_gh_seq_t, g_gh_tr[6][4], g_gh_lx, g_gh_ly; static int g_gh_seq, g_gh_qdone, g_gh_shit;
static void gh_fx_reset(void);
static int g_pl_windup, g_pl_stagged, g_pl_stag_req, g_pl_visc_hit, g_pvisc_go, g_pvisc_abort, g_pvisc_n; static float g_pstag_cd;     // Gascoigne staggering / viscerating the player (see boss_update)
static int g_fire_dot;      /* burn ticks: damage with no flinch, no hurt sound and no blood */
static int g_vshake, g_blood_gun, g_gush_idx = -1; static float g_gush_t;      // g_blood_gun: the hit is a pistol shot (sprays forward only); g_gush: a visceral's fountain                                   // the Hunter's position, kept up to date for the direction of sprays

