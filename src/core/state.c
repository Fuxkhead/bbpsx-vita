// core/state.c: global settings, tuning constants, player stats

/* elf_pad: if the build stops with "vita-elf-create: Cannot allocate ... bytes for SCE data at end of segment 0; segment 1 overlaps", the read-only segment ended too close to the next one:
   change BB_PAD (any value from 0 to 60000) and build again; each value moves where the segment ends. 0 = no padding (the old layout). */
#define BB_PAD 3000
#if BB_PAD > 0
__attribute__((used)) static const unsigned char bb_pad_[BB_PAD] = { 1 };
#endif
int _newlib_heap_size_user = 128 * 1024 * 1024;      // heap_128: raised from 96 MB: the base game takes about 80 MB, so a big map (Boulder Bridge, the Dream) ran out while its world was being built

// Render resolution (the Vita scales it up to the 960x544 screen). Set in ux0:data/bbpsx/config.txt.
static int RES_W = 960, RES_H = 544;      // default: native HUD and menus, with the 3D drawn at 480x272 (g_lowfb below)
static int g_lowfb = 1, g_r3w = 480, g_r3h = 272, g_fb_flip = 0; static unsigned g_fbo, g_fbo_tex, g_fbo_depth;      /* lowres_3d: the 3D scene is drawn into a small off-screen image and stretched to the screen; the HUD and menus are drawn on top at the full screen resolution */
#define CONFIG_PATH "ux0:data/bbpsx/config.txt"
// PS1 vertex snapping: vertices snap to this virtual screen grid (smaller = more wobble).
static int g_lefty = 0;      // left_hand: the whole Hunter is mirrored (weapon in the left hand, pistol in the right), the D-pad and the aim camera follow; System menu, saved in lefty.txt
static int g_bxtra = 0;      // bullet_trans: the Transfuser's extra bullets (spent before the normal ones)
static float g_bt_flash = 0.0f;      // bullet_trans: the red +5 under the bullet counter flares for a moment after use
static int g_aim = 0, g_mono = 0;      // g_mono: the Monocular's first-person shooting view (only with the Monocular as the selected quick item)
static float g_cam_e[3], g_cam_f[3] = { 1, 0, 0 }; static GLuint g_xh_tex; static int g_xh_w, g_xh_h, g_xh_tried;      // free_aim: D-pad up = third-person free aim (the camera's centre is the crosshair); g_cam_* = last frame's camera position / forward
static int g_crackdbg = 0;      // crackdbg.txt: no sky, bright magenta behind the world - anything magenta is a real hole in the level
static float g_snap_w = 320.0f, g_snap_h = 180.0f;      // snapgrid.txt ("w h") changes the PS1 vertex-snap grid; a finer grid makes the hairline cracks thinner
#define SNAP_W g_snap_w
#define SNAP_H g_snap_h
#define LADDER_AFFINE 0.25f  /* MI_ladder_metal AffineAmt: 0 = perspective-correct, 1 = full PS1 affine */
static int g_fog_on = 1;      // fog is on by default (the System menu FOG row turns it off)
static int g_fog_on_dummy_ = 0; static float g_fog_user = 0.0f, g_fog_map = 100.0f;      // fog_sky: System menu: fog on/off, own distance (0 = the map's)
static float g_fog_def = 60.0f;      /* fog_one: one draw distance for every map: 60 m, or whatever the player sets in the System menu (fog_dist.txt) */
static float g_fog_k = 1.0f;      /* fog_close: the haze reaches full colour at this fraction of the draw distance, so far geometry is already hidden before it is culled */
static int g_noy = 1;      /* stick_noy: standard play ignores the left stick's Y axis */
#define FOGV_END (g_fog_end * g_fog_k)
#define FOG_START (FOGV_END * 0.2f > 7.0f ? 7.0f : FOGV_END * 0.2f)
static int g_nohaze = 0;      /* perf_nohaze: no distance haze in the shader on the slow maps (the cut-off distance still applies) */
static float g_fog_end = 100.0f;      // fog distance (past it everything is fog colour and is not drawn): per map, see map_tune()
#define FOG_END g_fog_end
#define CAM_DIST 3.0f        /* third-person camera distance (m) */
#define CAM_HEIGHT 1.5f      /* camera target height above the Hunter's feet */
#define TURN_SPEED 12.0f     /* how fast the Hunter turns to face his movement (rad/s) */
#define WALK_SPEED   1.8f    /* m/s: stick tilted gently */
#define RUN_SPEED    4.2f    /* m/s: stick pushed fully */
#define SPRINT_SPEED 6.5f    /* m/s: X held */
#define ATTACK_LUNGE 0.85f   /* m: fallback lunge if hunter.bin has no travel data */
// doll_level: the Doll turns blood echoes into levels; the five stats set these (hp, stamina, melee and gun damage)
static float g_hpmax = 100.0f, g_stmax = 100.0f, g_gmul = 1.0f, g_sb = 0.0f, g_kb = 0.0f, g_amul = 1.0f;      // g_sb / g_kb: the strength / skill damage bonuses (each weapon takes its own share)
#define NWPN 17      /* (16: drawing-only, the Moonlight Sword's blade of light) */ /* weapon ids: 0..11 the originals, 12 and 13 are drawing-only ids (the cane's open form, the Tonitrus' lightning), 14 the Burial Blade, 15 the Holy Moonlight Sword */
static const float WSCAL[NWPN][2] = { {0.5f,0.5f}, {0.8f,0.2f}, {0.4f,0.6f}, {0.6f,0.4f}, {0.1f,0.9f}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0.2f,0.8f}, {0.9f,0.1f}, {0,0}, {0,0}, {0.6f,0.4f}, {0.6f,0.4f}, {0,0} };      // doll_level: how much of each stat a weapon uses (strength, skill)
static int g_stat[6] = { 10, 10, 10, 10, 10, 10 };      // vitality, endurance, strength, skill, bloodtinge, arcane
typedef struct { float x, y; char t[200]; } MsgNote;      // note_text: notes_<map>.txt (extract_notes.py): the words each messenger holds
static MsgNote g_notes[32]; static int g_notes_n = 0;
static int g_ghn_slot = -1; static float g_ghn_pos[3];      // gh_puff: the wheelchair Gehrman's slot and his real spot
static int g_gh_end = 0; static int g_gh_post = 0; static int g_gh_ui = 0, g_gh_sel = 0, g_gh_ask = 0, g_gh_dead = 0, g_gh_redo = 0, g_gb_redo = 0;      // gehrman_boss: his offer menu, which choice, the offer is next after his lines, killed (saved)
static int g_note_who = -1; static int g_gehr_met = 0; static int g_doll_who = -1; static int g_doll_post = 0; static int g_doll_ui = 0, g_doll_sel = 0, g_doll_pend[6], g_doll_talk = 0, g_doll_met = 0;      // 0 closed, 1 her menu, 2 channel echoes
static int stat_level(void) { int t = 0; for (int i = 0; i < 6; i++) t += g_stat[i]; return t - 50; }
static int lvl_cost(int L) { float x = 0.02f * L * L * L + 3.06f * L * L + 105.6f * L - 895.0f; return x < 100.0f ? 100 : (int)x; }      // echoes to go from level L to L+1
static float stat_eff(int v, int c1, int c2, float r1, float r2) {      // doll_level: points above 10 count in full up to the first soft cap, at r1 up to the second, at r2 after
    float e = 0.0f; int x = v - 10; if (x <= 0) return (float)x;
    int a_ = c1 - 10; if (a_ > x) a_ = x; e += (float)a_; x -= a_; if (x <= 0) return e;
    int b_ = c2 - c1; if (b_ > x) b_ = x; e += b_ * r1; x -= b_; if (x <= 0) return e;
    return e + x * r2;
}
static int g_ng;      // (defined with its comment further down)
static void stats_apply(void) {      // Bloodborne's soft caps: vitality 30 / 50, endurance 40, strength / skill / bloodtinge 25 / 50
    g_hpmax = 100.0f + stat_eff(g_stat[0], 30, 50, 0.35f, 0.10f) * 6.0f;
    g_stmax = 100.0f + stat_eff(g_stat[1], 40, 99, 0.08f, 0.08f) * 2.5f;
    g_sb = stat_eff(g_stat[2], 25, 50, 0.40f, 0.05f) * 0.025f; g_kb = stat_eff(g_stat[3], 25, 50, 0.40f, 0.05f) * 0.025f;
    g_gmul = 1.0f + stat_eff(g_stat[4], 25, 50, 0.40f, 0.05f) * 0.03f;
    g_amul = 1.0f + stat_eff(g_stat[5], 25, 50, 0.40f, 0.05f) * 0.03f;      // arcane: scales fire / bolt paper, Molotovs and the Blacksky Eye
}
#define HP_MAX        g_hpmax
#define STAM_MAX      g_stmax
#define STAM_REGEN    30.0f  /* per second, once the delay has passed */
#define STAM_DELAY    0.6f   /* s after spending stamina before it refills */
#define COST_ATTACK   20.0f
#define COST_ATTACK_OPEN 27.0f /* transformed cleaver swings cost more */
#define COST_DODGE    18.0f
#define PLAYER_JUMP_V 6.0f   /* player_jump: take-off speed in m/s (gravity 22: about 0.8 m high, 0.55 s in the air) */
#define COST_SPRINT   14.0f  /* per second */
#define FALL_SAFE     4.5f   /* m: drops up to this height don't hurt */
#define FALL_SCALE    0.75f  /* fall damage is scaled to this much of the Bloodborne figure (1.0 = the full formula) */
#define FALL_MAXNL    11.0f  /* m: the longest drop you can survive: it takes 99.9% of max HP at full weight (70% with nothing carried) */
#define FALL_LETHAL   11.5f  /* m: further than this is instant death */
#define HURT_DAMAGE   15.0f  /* D-pad down (debug) */
#define DODGE_DIST   4.0f    /* fallback if an animation has no travel data */    /* m covered by the roll (original animation travels 4.05 m in 0.67 s) */
#define ANIM_BLEND 0.15f     /* seconds to crossfade between animations */
static float g_rain_v = -1.6f; static int g_rain_ld = 0;      // rain_fall: UV units per second the rain cards scroll (rain.txt = a number, negative / positive = which way is down)
#define PAN_V(k_, t_) (fmodf((t_) * ((k_) == 2 ? g_rain_v : WATER_PAN_V), 1.0f))
#define WATER_PAN_V 0.1f     /* MI_WaterSewerTransp PanningSpeed (0,0.1,0), UV units per second */

