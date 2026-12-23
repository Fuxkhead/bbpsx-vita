// gameplay/hazards_state.c: frenzy, poison, Winter Lantern and gate state
static float g_cut_t = -1.0f; static void cut_start(void);      // night_cut: seconds into the Deep Night cutscene (-1 = none)
#define WL_BEAM_RANGE 18.0f   /* m */
#define WL_BEAM_RATE  18.0f    /* frenzy per second at point blank-ish */
static float g_wl_beam; static int g_wl_grab_req, g_wl_hold; static float g_wlp[16][3]; static int g_nwlp;      // wl_patrol: the map's BP_WLPoint waypoints
static float g_wlx, g_wly, g_wlf;      // where WL stands (updated by his own update)
#define WLG_DIST   0.9f      /* m: where you stand in front of him while held (wlg_tune) */
static int g_wlg_file = 0; static float g_wlg_face = 0.0f;  /* your facing relative to his: 0 = same way as him (the grabbed animation supplies the turn); wlg_face.txt in radians overrides (3.14159 = the old flipped value) */
#define WLG_FACE   g_wlg_face
static void frenzy_add(float amt) { if (g_sed_t > 0.0f) amt *= 0.2f; g_fren += amt; g_fren_idle = 0.0f; }
static float g_pois_build, g_pois_t, g_pcfg[6] = { 100.0f, 1.0f, 6.0f, 25.0f, 4.0f, 0.0f };      // build-up meter, poisoned seconds left; cfg: meter max, build scale, decay per s outside, poisoned seconds, hp lost per s, feet margin above the water top (poison_cfg.txt)
#define MAX_PTC 64
typedef struct { float cx, cy, h, zmin, ux, uy, nx, ny, thick, f, sgn, thmax; int np, lev, tgt, dirty, fix; uint32_t inst[4], cs[4], cc[4]; float m0[4][16]; float *t0; } Ptc;      // ptc_lift: a drawbridge (SM_Portcullis*): stands upright, a lever swings it down about its bottom edge; f = 0 raised .. 1 flat
static Ptc ptcs[MAX_PTC]; static int nPtc;
static uint8_t lad_lock[MAX_LADS], lad_gate[MAX_LADS];      // lever_ladder: ladders the game places raised (IsClimbable = false) until their lever is pulled: gate = it has a lever, lock = still raised
static char g_lad_done[24][40]; static int g_lad_ndone;

