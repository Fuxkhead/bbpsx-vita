// world/interact_state.c: doors, ladders, volumes: types and state
// ------------------------------------------------------------------ doors and ladders (interact.bin, "BBI1")
#define IX_RANGE      2.2f    /* how close (m) to a door to open it */
#define LAD_RANGE     1.5f
#define LAD_OFF       0.12f   /* how far in front of the ladder's centre the Hunter hangs (m) */
#define LAD_SPEED     1.0f    /* climb speed (m/s) = the climb animation's own rise per second; X doubles both */
#define LAD_REACH     1.62f   /* how far the ReachTop / ClimbDownStart animations lift / drop the Hunter (m) */
#define DOOR_OPEN_ANG 1.75f   /* radians the leaves swing */
typedef struct { uint32_t inst; float hx, hy, ux, uy; uint32_t cs, cc; float base[16]; float sgn; float *bk; } DoorLeaf;      // bk: the leaf's collision triangles, saved before an opened door removes them
typedef struct { float cx, cy, zc, fx, fy; int dbl, nl, open; DoorLeaf lf[4]; int st, which, autoexit, fidx; float afx, afy; char key[24], keyname[28]; } Door;      // st: the game's own lock state (0 open, 1 unlocked, 2 locked (key), 3 locked from inside, 4 locked from outside, 5 locked by device, 255 = unknown); afx/afy: the door Blueprint's forward direction
typedef struct { float cx, cy, z0, z1, px, py; } Ladder;
#define MAX_DOORS 96
#define MAX_LADS  64
static Door doors_[MAX_DOORS]; static int nDoors;
static int g_wch[32], g_nwch; static float g_wch_orig[32][16]; static uint8_t g_wch_have[32];      // chair instances and their matrices as the map placed them (wch_orig)      // instances that are wheelchairs (the one beside a wheelchair enemy rides with him)
static Ladder lads[MAX_LADS]; static int nLads;
static float lad_dz[MAX_LADS], lad_z0o[MAX_LADS], lad_z1o[MAX_LADS], lad_up[MAX_LADS]; static int *lad_mv[MAX_LADS]; static int lad_nmv[MAX_LADS]; static float *lad_bz[MAX_LADS];      // lever_slide: drop distance, original lowest rung, raised amount 1..0, moving segment instances + their raised z
typedef struct { float cx, cy, cz, hx, hy, hz, c, s, a, b; char k, w; char txt[40]; } Vol;      // map_volumes: volumes_<map>.txt = the map's invisible actors (F fall-to-death, T level title, A enemies-lose-hunter, D damage), from extract_volumes.py
static Vol g_vol[48]; static int g_nvol, g_nvolA, g_nvolD, g_nvolF, g_nvolT, g_vol_off;
static int vol_in(char k, float x, float y, float z) {      // -> index + 1 of the first volume of that kind containing the point, 0 if none (boxes can be turned by the actor's yaw)
    for (int i = 0; i < g_nvol; i++) { const Vol *v = &g_vol[i]; if (v->k != k) continue;
        float ux = x - v->cx, uy = -(y - v->cy), lx = ux * v->c + uy * v->s, ly = -ux * v->s + uy * v->c;
        float m_ = v->k == 'T' ? 0.4f : 0.0f; if (fabsf(lx) < v->hx + m_ && fabsf(ly) < v->hy + m_ && fabsf(z - v->cz) < v->hz) return i + 1; }
    return 0;
}
static char g_vt_last[40], g_vt_txt[40]; static float g_vt_t; static int g_vt_arrive;      // level title on screen / the last one shown (a title is not shown again while you stay in the same area name)
typedef struct { float cx, cy, cz, hx, hy, hz, dps; } PBox; static PBox g_pbox[8]; static int g_npbox;      // poison_sys: poison_<map>.txt = the map's BP_ContinuousDamageVolume boxes (purple water)
static int g_mbox_used;      // music_box: played in this fight (permanent item, once per fight)
static char cur_map[40];
static float g_sed_t, g_fren, g_fren_idle, g_night_t;      // sedative_buff: g_sed_t = seconds of sedative left (frenzy builds up at a fifth of the rate)
static int g_night_pend;      // frenzy_sys: frenzy meter (0..100, full = death), seconds since it last grew; night_sys: the 'night grows deep' text timer / pending flag
