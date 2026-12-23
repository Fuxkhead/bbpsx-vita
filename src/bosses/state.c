// bosses/state.c: boss types, state and phases
// ------------------------------------------------------------------ Father Gascoigne (gas.bin = the hunter with the axe + pistol, gasbeast.bin = the beast)
// Three phases: 0 = axe folded (one hand), 1 = axe unfolded (two hands), 2 = the beast. Hit windows are read from the animations (the frames where the hand moves fastest).
#define BOSS_HP        964.0f
#define BOSS_P1_HP     643.0f      /* health at which he unfolds the axe */
#define BOSS_P2_HP     321.0f      /* ...and at which he turns into the beast */
#define BOSS_TRIGGER   15.0f       /* m: the fight starts when you come this close */
#define BOSS_VISC_DMG  150.0f
#define BOSS_SHOT_DMG  18.0f
#define BOSS_PVISC_MULT 1.6f       /* his blow on a staggered player does this much more */
#define PSTAG_COOLDOWN 5.0f        /* s before he can stagger you again */
#define BOSS_RATE      1.12f       /* his attacks play this much faster */
#define BOSS_RATE_B    1.18f       /* ...the beast's */
#define BOSS_DMG_UP    1.0f        /* extra damage on top of the move table */
#define BOSS_POISE     100.0f       /* damage taken within a few seconds that makes him flinch */
#define BOSS_GUN_RANGE 16.0f
#define BOSS_HOME_X    6.45f       /* where the map puts him (BPC_Gascoigne_5) */
#define BOSS_HOME_Y    30.29f
#define BOSS_HOME_YAW  (-1.70f)
#define BOSS_WALL_X    0.07f       /* the fog gate behind you (BP_FogWall_2) */
#define BOSS_WALL_Y    7.5f
#define BOSS_WALL_HW   2.6f
#define BOSS_WALL_H    7.7f      /* was 3.4: taller */
enum { BF_SHOOT = 1, BF_BODY = 2, BF_RETREAT = 4, BF_GAP = 8, BF_BEHIND = 16, BF_PURE = 32, BF_GRAB = 64, BF_BEAM = 128, BF_PULL = 256, BF_ARC = 512, BF_GUST = 1024, BF_CHARGE = 2048, BF_AIM = 4096, BF_QUICK = 8192, BF_STEP = 16384, BF_WAVE = 32768, BF_ORB = 65536, BF_METEOR = 1 << 17, BF_ICE = 1 << 18, BF_BLAST = 1 << 19 };      /* orb: (the Moon Presence) he spits a volley of blood orbs that curve after you */      /* wave: (Gehrman, below half health) the swing throws a crescent of light that flies at you */    // pure = a shot only (no melee windows); gap = a lunge that closes the distance; body = also hurts by contact
enum { SUB_WAIT, SUB_CHASE, SUB_ATTACK, SUB_TRANS, SUB_STAG, SUB_DEAD };
typedef struct { const char *name; float dmin, dmax, w, dmg; int fl; } BDef;
typedef struct { int a, wa, fl, nwin; float len, dmin, dmax, w, dmg, win[4][2], shot_f, tx, ty; } BMove;
typedef struct { Char *c; int idle, run, hurt[5], nhurt, counter, mbox, visc, trans, trans2, death, w_closed, w_open, w_unfold, n; float runv, bod, hrad, zlo, zhi, cz; BMove m[16]; int nstr; float str[4], runlen; } BPhase;
static BPhase BPH[6];                // 0-2: Gascoigne's phases; 3: the Cleric Beast; 4-5: Gilbert (on the table / free)
static Char GILC; static int gb_ok = 0, g_gb_dead = 0;      // gilbert_boss: his model (gilb.bin); dead = killed (saved)
#define GB_ALIVE (!g_gb_dead || g_gb_redo)
#define GB_HP 1600.0f
#define GB_Z_SIT 7.70f
static int g_gh_dying;      /* gh_dying: set the moment he is killed (g_gh_dead then makes gh_map() false, which used to cut his death hold short and drop his weapon adjustments, so he got up again) */
static int g_gh_torch;      // gh_torch: Gehrman has lit a torch in his free hand (at half health)
static int g_gb_healed, g_gb_gfail = -1, g_gb_bfa[2] = { -1, -1 }, g_gbt_done;      // gilbert_mech: the heal happened, his failed-grab / break-free attack animations, the bed has fallen
static Char GEHC; static int gh_ok = 0, g_gh_spear = 0; static float g_gh_half = 1.0f;      // g_gh_spear: his weapon is the blood spear, unfolded only g_gh_half of the way      // gehrman_boss: his model (gehr.bin: his body, Gascoigne's hunter animations, axe and pistol)
#define GH_ALIVE (!g_gh_dead || g_gh_redo)
#define GH_READY ((g_gb_dead && !g_gb_redo) && g_gas_dead && !g_gas_redo && g_cb_dead && !g_cb_redo && ((g_story & 4) || (g_rush && g_rush_i >= 5)))      /* in a boss rush he is the sixth fight, so not before the Amygdala; he can be fought only when Gascoigne, the Cleric Beast and Gilbert are all dead */
static int ng_bosses(void) { int rom_ = (g_story & 4) != 0; /* Rom is a boss of the count now (the blood moon: she is dead) */ return rom_ + (g_rush ? (g_rs[0] != 0) + (g_rs[1] != 0) + (g_rs[2] != 0) + (g_rs[3] != 0) : (g_gas_dead != 0) + (g_cb_dead != 0) + (g_gb_dead != 0) + (g_gh_dead != 0)); }      /* boss rush kills do not count */      // new game plus needs all four defeated at least once this playthrough
#define GH_HP 1500.0f
static float gh_dfrac(void) { static float v_ = -1.0f; if (v_ < 0.0f) { v_ = 0.6f; FILE *f_ = fopen("ux0:data/bbpsx/gh_death.txt", "r"); if (f_) { float a_; if (fscanf(f_, "%f", &a_) == 1 && a_ > 0.2f && a_ <= 1.0f) v_ = a_; fclose(f_); } } return v_; }      /* gh_death: his death is the visceraled animation, which ends with him getting up: it is held after this fraction of its length (gh_death.txt) */

static float en_len(int a);
static float gh_dlen(int a) {      /* gh_death2: how long his fall plays before it is held: up to the moment he lies lowest (the frame where the mean height of the bones is least), so he never starts to get up; gh_death.txt still overrides it */
    static int ov_ = -1, ca_ = -2; static const void *ck_ = NULL; static float ct_ = 0.0f;
    if (ov_ < 0) { FILE *f_ = fopen("ux0:data/bbpsx/gh_death.txt", "r"); ov_ = f_ ? 1 : 0; if (f_) fclose(f_); }
    float full = en_len(a); if (a < 0 || ov_) return full * gh_dfrac();
    if (ca_ != a || ck_ != (const void *)ENEMY.anim) {
        ca_ = a; ck_ = (const void *)ENEMY.anim; ct_ = 0.0f; const HAnim *A = &ENEMY.anim[a];
        if (A->m && A->nf >= 4 && ENEMY.nB > 0) {
            size_t per = (size_t)ENEMY.nB + ENEMY.nAt; float lo = 1e9f, hi = -1e9f; float *zs = (float *)malloc(A->nf * sizeof(float));
            if (zs) {
                for (uint32_t f = 0; f < A->nf; f++) { float z = 0.0f; for (uint32_t b = 0; b < ENEMY.nB; b++) z += A->m[(f * per + b) * 12 + 11]; z /= (float)ENEMY.nB; zs[f] = z; if (z < lo) lo = z; if (z > hi) hi = z; }
                for (uint32_t f = 0; f < A->nf; f++) if (zs[f] <= lo + 0.03f * (hi - lo)) { ct_ = (float)(f + 1) / A->fps; break; }
                free(zs);
            }
        }
        { char t_[100]; snprintf(t_, sizeof t_, "gehrman: death held at %.2f s of %.2f s", ct_, full); maplog("%s%s", t_, ""); }
    }
    return (ct_ > 0.2f && ct_ < full) ? ct_ : full * gh_dfrac();
}
static const float g_ghp[3] = { 6.76f, -38.24f, 2.70f };      // the flower garden: where he waits (placed in game)
#define GH_X g_ghp[0]
#define GH_Y g_ghp[1]
#define GH_Z g_ghp[2]
static int gh_map(void) { return gh_ok && GH_ALIVE && GH_READY && !strcasecmp(cur_map, "huntersdream"); }      // after Gilbert falls, Gehrman waits in the garden
static int g_cb_lpb[3] = { -1, -1, -1 }; static float g_cb_lpr[3][3];      // the Cleric Beast's extra lock-on points: head, left leg, right leg (a bone each + a spot in its rest pose)
static Char ROMC;      /* rom_fight: ROMC = Rom (rom.bin); her children (romchild.bin) take the unused dog-crow's creature slot (type 13). Both are loaded on entering her lake and freed on leaving it */
static Char CBC, AMGC, AMGC2, MOONC[2]; static int g_amg2_have, g_amg_arms_m;      /* arm_tear: AMGC2 = the Amygdala with his arms torn off and held as clubs (amyg2.bin); g_amg_arms_m mirrors g_amg_arms for cb_char */
static int g_moon_alias; static int g_amg_have, g_moon_have, g_moon_form, g_moon_start;      /* moon_arena: MOONC = the Moon Presence (moonp1.bin, moonp2.bin: his two forms); g_moon_form = which one is in play */                    // the Cleric Beast's model (clericbeast.bin); AMGC = the Amygdala (amyg.bin), used in the Rom arena
static Char *cb_char(void) { if (rl_map() && g_rom_have) return &ROMC; if (moon_map() && g_moon_have) return &MOONC[g_moon_form ? 1 : 0]; return (rom_map() && g_amg_have) ? ((g_amg_arms_m && g_amg2_have) ? &AMGC2 : &AMGC) : &CBC; }
static int cb_ok = 0, g_cb_dead = 0, g_cb_open = 0, g_cb_shut = 0;      // dead: he has been killed this session; open/shut: his fog gate
static Char GASB;                   // the beast model (the hunter model is PROTO[3].ch)
static int boss_ok = 0;
static struct { int idx, phase, sub, fight, stage, mv, pend, shot_done, dead_done, last_mv, pvisc, gone, nostag; float vis; float poise, armor, fog, wallz; } BS = { -1 };
static GLuint fogTex; static int g_ldr_tint = 0;
typedef struct { float x, y, z, w, h, yaw; int tex; } Panel;      // tex: -1 = the see-through black panel; otherwise a texture of the map (or borrowed) drawn solid, tiled every 1.5 m
//       // panel_editor: a see-through black panel stood in the map (centre, width, height, turn); kept per map in ux0:data/bbpsx/panels_<map>.txt
#define PAN_MAX 48
static Panel g_pan[PAN_MAX]; static int g_npan, g_pan_sel, g_pe_mode;
