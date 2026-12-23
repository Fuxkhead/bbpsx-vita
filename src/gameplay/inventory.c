// gameplay/inventory.c: lanterns, inventory, on-screen messages
// ---- save-point lanterns: rest (X) to refill and bring the enemies back; dying sends you to the last one you lit
typedef struct { float x, y, z; } Lamp;
#define MAX_LAMPS 4
static void maplog(const char *fmt, const char *a, const char *b);
static int lamp_blank(int w, int h, const uint8_t *p) {      // a sprite that is one flat opaque colour (the white panels) or almost invisible
    size_t n = (size_t)w * h, vis = 0; int lo = 255, hi = 0; if (!n) return 1;
    for (size_t i = 0; i < n; i++) { const uint8_t *px = p + i * 4; if (px[3] > 128) { vis++; int l = (px[0] + px[1] + px[2]) / 3; if (l < lo) lo = l; if (l > hi) hi = l; } }
    if (vis * 100 < n * 3) return 1;
    return vis * 100 >= n * 95 && hi - lo < 40;
}
static void lamp_fallback_tex(uint8_t *px) {      // a small iron lantern with amber glass, 16 x 32
    memset(px, 0, 16 * 32 * 4);
    for (int y = 0; y < 32; y++) for (int x = 0; x < 16; x++) {
        int hw = y < 4 ? 5 : (y < 28 ? 6 : 5); float dx = fabsf(x - 7.5f); if (dx > hw - 0.5f) continue;
        uint8_t *p = px + (y * 16 + x) * 4; int frame = (y < 4 || y >= 28 || dx > hw - 2.0f || y == 8 || y == 20);
        if (frame) { p[0] = 52; p[1] = 48; p[2] = 44; } else { float g = 1.0f - dx / 6.0f; p[0] = (uint8_t)(200 + 55 * g); p[1] = (uint8_t)(120 + 90 * g); p[2] = (uint8_t)(40 + 60 * g); }
        p[3] = 255;
    }
}
static Lamp lamps_[MAX_LAMPS]; static int nLamps; static GLuint lampTex, gleamTex, lampVbo;
static int g_lamp_set = 0; static char g_lamp_map[40]; static float g_lamp_x, g_lamp_y, g_lamp_z;
static char g_lit_map[128][32]; static float g_lit_x[128], g_lit_y[128]; static int g_lit_n, g_lamp_light;      // lamp_light: the lanterns you have lit (saved); g_lamp_light = the open menu is the 'light it?' question
static int g_insight;      // insight: +3 per boss slain, +1 per lantern lit; the higher it is the likelier the blood stone drops (saved)
static int g_sick_open;      // death_dream: dying before any lantern was rested at sends you to the Dream and lights the sickroom's lantern for good (saved)
static int lamp_lit_at(const char *map, float x, float y) {
    if (g_sick_open && !strcasecmp(map, "ic_firstfloorsickroom")) return 1;
    if (!strcasecmp(map, "huntersdream") || !strcasecmp(map, "huntersworkshop") || !strcasecmp(map, "romarena") || !strcasecmp(map, "moonarena") || !strcasecmp(map, "romlake")) return 1;      // the Dream's and the Workshop's own lanterns are always lit
    for (int i = 0; i < g_lit_n; i++) if (!strcasecmp(g_lit_map[i], map) && fabsf(g_lit_x[i] - x) < 0.6f && fabsf(g_lit_y[i] - y) < 0.6f) return 1;
    return 0;
}
static int g_start_vials = 20, g_start_bullets = 20, g_cur_vials = -1, g_cur_bullets = -1, g_gift_taken[2], g_gift, g_drop_bul, g_drop_vial;      // starter_kit: vials / bullets are saved now; gift = the weapon messenger's free choice; drop_* = what enemies dropped, collected by the main loop
static int g_dream_seen;      // lamp_gone: you have been to the Hunter's Dream (saved)
static int lamp_gone(int i) { (void)i; return !g_dream_seen && !strcasecmp(cur_map, "ic_firstfloorsickroom"); }      // the sickroom's lantern does not exist until you have travelled to the Dream from another lantern
static int lamp_lit(int i) { return lamp_lit_at(cur_map, lamps_[i].x, lamps_[i].y); }
static void lamp_light_it(const char *map, float x, float y) { if (lamp_lit_at(map, x, y) || g_lit_n >= 128) return; snprintf(g_lit_map[g_lit_n], 32, "%s", map); g_lit_x[g_lit_n] = x; g_lit_y[g_lit_n] = y; g_lit_n++; }
static GLuint lampPostTex, beamTex; static char lamp_ovr_map[40];
static int g_gas_dead = 0;          /* Father Gascoigne has been killed (saved): his arena lantern exists from then on */
static int lamp_hidden = 0;         /* lanterns this map has but that are held back (the arena's, until the boss is dead) */
static float g_boss_hpf = -1.0f;    /* boss health bar (0..1), < 0 = none */
static int g_hud_menu;      // hud_hide: a menu is open (the boss bar is hidden, the pop-up messages stay)
static const char *g_boss_name = ""; static const char *g_en_name = "";      // g_en_name: a small name over the corner enemy bar (Eileen)
static int g_banner_shown = 0;      // night_sys: the 'PREY SLAUGHTERED' banner has appeared (the night cutscene waits for it to finish)
static int g_banner_which = 0;      // 0 PREY SLAUGHTERED, 2 NIGHTMARE SLAIN
static float g_banner_t = 0.0f;     /* seconds left of the big "PREY SLAUGHTERED" text */
typedef struct { int count, cat; char key[24], label[28]; } PItem;     // cat: 0 blood vial, 1 quicksilver bullets, 2 consumable, 3 key, 4 attire, 5 material, 6 other, 7 weapon unlocked
typedef struct { float x, y, z; int kind, count, taken; int ni, norefresh; PItem it[2]; int dyn; } Pickup;      // kind 0 = blood vials, 1 = quicksilver bullets (old files); ni > 0: what the game's own Blueprint says it gives
#define MAX_PICKS 32
// what you are carrying besides vials and bullets (keys, shards, molotovs ...): saved in save.bin
typedef struct { char key[24]; char label[28]; int cat, n; } InvSlot;
#define MAX_INV 40
static InvSlot g_inv[MAX_INV];
static int inv_have(const char *key) { for (int i = 0; i < MAX_INV; i++) if (g_inv[i].n > 0 && !strcasecmp(g_inv[i].key, key)) return g_inv[i].n; return 0; }
static int inv_cat_fix(const char *k, int c);
static void inv_add(const char *key, const char *label, int cat, int n) {
    cat = inv_cat_fix(key, cat); int f = -1; if (!strcasecmp(key, "LightningPaper")) label = "BOLT PAPER";      // renamed: lightning paper is bolt paper
    for (int i = 0; i < MAX_INV; i++) { if (g_inv[i].n > 0 && !strcasecmp(g_inv[i].key, key)) { f = i; break; } if (g_inv[i].n <= 0 && f == -1) f = -2 - i; }      // inv_reuse: any used-up slot is free again (before, a slot whose item ran out stayed taken, so a long game filled all 40 and new items such as keys were silently lost)
    if (f <= -2) { int i = -2 - f; memset(&g_inv[i], 0, sizeof g_inv[i]); snprintf(g_inv[i].key, sizeof g_inv[i].key, "%s", key); snprintf(g_inv[i].label, sizeof g_inv[i].label, "%s", label); g_inv[i].cat = cat; f = i; }
    if (f < 0) { maplog("inventory FULL: could not add %s%s", key, ""); return; }
    g_inv[f].n += n; if (g_inv[f].n > (cat == 3 ? 1 : 99)) g_inv[f].n = cat == 3 ? 1 : 99;
}
static InvSlot g_istore[MAX_INV];      // item_store: ordinary items kept in the Hunter's Workshop storage (saved; they free their bag slots)
static int inv_room(const char *key) { for (int i = 0; i < MAX_INV; i++) { if (g_inv[i].n > 0 && !strcasecmp(g_inv[i].key, key)) return 1; if (g_inv[i].n <= 0) return 1; } return 0; }      // bag_full: can this item still be added?
static int ci_has(const char *hay, const char *sub);
static int coldblood_echoes(const char *k) { return ci_has(k, "thick") ? (ci_has(k, "6") ? 10000 : 5000) : (ci_has(k, "3") ? 2000 : (ci_has(k, "2") ? 1000 : 500)); }      // echo consumables: Dew 1 / 2 / 3 = 500 / 1000 / 2000, Thick Coldblood 5 / 6 = 5000 / 10000 (guessed amounts)
static int inv_cat_fix(const char *k, int c) { return (ci_has(k, "huntersmark") || ci_has(k, "coldblood") || ci_has(k, "dew") || ci_has(k, "blacksky") || (ci_has(k, "throw") && ci_has(k, "knife"))) ? 2 : c; }      // coldblood / blacksky: usable items (they can sit in a quick slot), not materials
static int inv_med(const char *w) { int n = 0; for (int i = 0; i < MAX_INV; i++) if (g_inv[i].n > 0 && ci_has(g_inv[i].key, w)) n += g_inv[i].n; return n; }      // shop_meds: how many antidotes / sedatives are carried (any key containing the word)
static void inv_med_add(const char *w) {      // adds one to the stack you already carry (whatever key the map gave it), else starts a new one
    for (int i = 0; i < MAX_INV; i++) if (g_inv[i].n > 0 && ci_has(g_inv[i].key, w)) { if (g_inv[i].n < 99) g_inv[i].n++; return; }
    if (w[0] == 'f') inv_add("FirePaper", "FIRE PAPER", 2, 1); else if (w[0] == 'l') inv_add("LightningPaper", "BOLT PAPER", 2, 1); else if (w[0] == 'p') inv_add("Pebble", "PEBBLE", 2, 1); else if (w[0] == 'm') inv_add("Molotov", "MOLOTOV COCKTAIL", 2, 1); else if (w[0] == 'k') inv_add("ThrowingKnife", "THROWING KNIFE", 2, 1);      // throwables
    else inv_add(w[0] == 'a' ? "Antidote" : "Sedative", w[0] == 'a' ? "ANTIDOTE" : "SEDATIVE", 2, 1);
}
static float g_lampoff_t = 0.0f;      /* fight_lamp: seconds left of the "lamp isn't functional" pop up */
static char g_msg[72]; static float g_msg_t = 0.0f;               // a line of text low on the screen (door locked, item picked up ...)
static int g_eil_dd = 0;      // eil_drunk: 0 calm, 1 you hit her in the Drydock and she is speaking, 2 the fight starts
static int g_eil_state = 0, g_dlg_arena = 0; static float g_eil_taunt = 8.0f;      // eileen_boss: 0 friendly, 1 hostile in the arena, 2 killed; the open dialogue is the arena scene
static const char *g_dlg_spk[12]; static int g_arena_done = 0, g_arena_spawned = 0, g_arena_hold = 0; static float g_arena_wait = 0.0f;      // arena_hold: set when Gascoigne dies in this visit, Eileen and Henryk stay away until the arena is loaded again
//      // arena_scene: who speaks each line; the scene has played; delay before Henryk and Eileen walk in
static float g_dlg_t; static int g_dlg_cont;      // dlg_cont: 1 while one voice clip runs across several pages (Gehrman's refusal): turning a page must not cut it
static int g_dlg_snd[12];      // eileen_voice: the voice clip (sound slot, or -1) for each dialogue line
static int g_dlg_open = 0, g_dlg_i = 0, g_dlg_n = 0, g_dlg_who = -1, g_eileen_met = 0, g_eileen_rep = 0;      // eileen_npc: the dialogue box (lines, which one is showing, which enemy slot is talking) and whether she has been met
static const char *g_dlg[12]; static const char *g_dlg_name = ""; static int g_gl_ask = -1, g_win_who = -1;      /* little_girl: the page of her talk where you choose to help or refuse (-1: none) */
#define GL_ASK (g_gl_ask >= 0 && g_dlg_open && g_dlg_i == g_gl_ask && g_dlg_who < 0 && g_win_who == 1)
static int g_pe_on, g_crt = 3, g_te_on; static char g_pe_txt[140], g_te_txt[240];      // panel_editor: on, and the line shown at the bottom while it is
static void say(const char *s_) {
    static const char *const QUIET[] = { "BOUGHT ", "LEVEL ", "GAINED ", "BLOOD BULLETS +", "RECEIVED " };      // quiet_msgs: confirmations the HUD already shows (shops, level up, echoes); warnings, locks and key items still pop up
    for (unsigned i = 0; i < sizeof QUIET / sizeof *QUIET; i++) if (!strncmp(s_, QUIET[i], strlen(QUIET[i]))) return;
    snprintf(g_msg, sizeof g_msg, "%s", s_); g_msg_t = 2.6f; }

