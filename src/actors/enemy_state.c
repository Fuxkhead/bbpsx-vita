// actors/enemy_state.c: enemy types and constants
// ------------------------------------------------------------------ enemy: a sabre Yharnamite (enemy.bin: same rig and format as the Hunter)
#define ENEMY_HP      60.0f
#define ENEMY_AGGRO   14.0f
#define ENEMY_REACH   1.9f      /* m: it starts a swing this close */
#define ENEMY_DMG     18.0f
#define CLEAVER_DMG   22.0f
#define NUM_YHARN     0         /* sabre Yharnamites that spawn around the player (0 = none) */
#define MAX_ENEMIES   24
static int n_en = 0;
#define NUM_ENEMIES   n_en      /* how many enemies are in the level right now */
#define HEAL_AMT      45.0f     /* HP restored by one blood vial */
#define HEAL_APPLY    0.45f     /* fraction of the drink animation at which the vial is used up and the HP arrives */
#define VIALS_MAX     20
#define BULLETS_MAX   20
#define BX_MAX 5
#define BUL_SPEND(n) do { int n_ = (n); int t_ = n_ < g_bxtra ? n_ : g_bxtra; g_bxtra -= t_; bullets -= (n_ - t_); if (bullets < 0) bullets = 0; } while (0)      /* extra bullets go first */
#define BULLETS_TRANS 25      /* bullet_trans: the Transfuser can take the stock 5 over the usual maximum */
#define BUL_ADD(n) do { int b0_ = bullets; bullets += (n); int cp_ = b0_ > BULLETS_MAX ? b0_ : BULLETS_MAX; if (bullets > cp_) bullets = cp_; } while (0)      /* gains never cut a transfused stock back down */
#define PISTOL_HOLD   1.6f      /* s the pistol stays in his hand after a shot */
#define GUN_RANGE     14.0f     /* m */
#define GUN_DMG       10.0f
#define GUN_FIRE_AT   0.25f     /* fraction of Hunter_ShootPistol at which the shot goes off */
#define GUN_END       0.62f     /* fraction at which the animation is cut (the recovery is skipped) */
#define GUN_SPEED     1.85f     /* playback speed of the shoot animation */
#define PARRY_WINDOW  0.20f     /* a shot landing in the first part of an enemy's attack staggers it instead of just hurting it */
#define STAGGER_TIME  3.0f      /* s an enemy stays open for a visceral attack */
#define VISC_RANGE    2.6f      /* m: R1 within this distance of a staggered enemy starts a visceral attack */
#define VISC_DMG      70.0f
#define VISC_SPEED    1.4f
#define OPEN_SPEED    1.6f      /* playback speed of the transformed cleaver's attacks */
#define OPEN_CHAIN    0.45f     /* fraction of a transformed swing after which the next tap starts the next swing */
#define CLEAVER_DMG_OPEN 28.0f  /* damage per hit with the transformed cleaver */
#define LOCK_RANGE    15.0f     /* m: L1 locks onto the enemy within this distance (clear line of sight) */
#define BODY_RADIUS   0.8f      /* m: the Hunter and the enemy can't get closer than this */
#define RAT_SPEED     4.074f     /* m/s */
#define RAT_SCALE     1.35f     /* the rat model is drawn this much bigger */
#define CROW_SPEED    1.0f
#define CROW_JUMP_SPEED 3.0f    /* m/s while a crow leaps off a ledge */
#define RAT_YAW       0.0f      /* extra turn (radians) if the rat model faces the wrong way */
#define CROW_YAW      0.0f
enum { E_IDLE, E_CHASE, E_ATTACK, E_HURT, E_DEAD };
static int cwpick(const Char *c, const char *a);      /* (defined further down) */
#define EN_NPC(t) ((t) == 19 || (t) == 20 || (t) == 21 || (t) == 22 || (t) == 23 || (t) == 24)      // friendly NPCs standing in the world: 19 Eileen, 20 Henryk (arena_scene)
typedef struct {
    int ok, placed, state, hits, stagger;                 // hits: bit mask of the swing halves that already connected
    Player p;
    float face, hp, st, sdur, cool, dmg_t; int dmg_sum;
    int a_cur, a_prev; float t_cur, t_prev, blend, blend_len;
    float face_t;
    float vx, vy, run_v, walk_v;
    int a_idle, a_walk, a_run, a_atk[4], n_atk, a_hurt[6], n_hurt, a_death, next_atk, next_hurt; int a_stag, a_vdeath, a_dalt[6], n_dalt, a_imp[2], n_imp;      /* yh_anims: a stagger pose, the visceral fall, and the other death falls */
    float fs_acc, fs_x, fs_y;            // footstep distance accumulator (rats)
    float xf, xf_t; int xf_dir;      /* henryk_xform: how far his saw cleaver is unfolded (0 closed .. 1 open) */
    int leave; float lv_t, lv_vis, hide_end;       // henryk_leave: 0 stays, 1 walks to the lamp, 2 dissolves in smoke, 3 gone
    int ally, tgt; float tgt_t, down_t;    // hk_fight: Eileen fighting on your side (ally); Henryk's target (0 you, 1 Eileen) and how long it holds; Eileen's time on the ground
    int hostile, a_fight;                // eileen_boss: 1 = Eileen has turned on you; a_fight = her fighting idle
    int ch_hold; float bk_t, strafe, strafe_t; float steer_a, steer_t; int dl_mode, dl_dodge, a_stepL, a_stepR, a_stepB, a_roll; float dl_t, dl_cd, dl_mt;      // eileen_duel: 0 circling, 1 closing in to strike; dl_dodge = a sidestep / roll in progress; her step and roll animations; decision timer, roll cooldown, closing-in timeout
    int var;                             // 1 = the troll that carries the brick (trollbrick.bin) instead of the statue
    int corpse;                          // 1 = a dead creature the map lays in the level (stays dead)
    int wch, wch_ok; float wch_m0[16], wch_p0[3], wch_f0, wch_zo;      // wheelchair enemy: his chair (instance + 1), its start matrix, his start position / facing (0 = not set up yet)
    float see_t; int see_v;              // line-of-sight check cache (en_sees)
    float burn_t, burn_tick;             // burning: seconds of fire left on this creature, and the timer for its next tick of damage
    float stag_cd;                       // giant pig: seconds until a hit can stagger him again (no stun-lock)
    int visc_used;                       // a visceral has already landed on this stagger (he can't be viscerated again without another shot)
    int type;                            // 0 = sabre Yharnamite, 1 = rat, 2 = carrion crow, 4 = Gascoigne
    float ng_m; float hp_max, aggro, reach, dmg, cz, bod, hrad, zlo, zhi, stop, atk_rate, loco_rate, yaw_off, hx, hy, hz, hyaw, jump_t; int cfg_always_run, fixed;
    Char ch;                             // shares the model/animations with the others but has its own pose buffers
} Enemy;
static double g_prof_e[3]; static double g_prof_rm[2]; static int g_en_st[5];      // enemy physics us, pose+skin us, calls per state (idle/chase/attack/hurt/dead): see the prof line in maplog.txt
