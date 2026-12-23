// gameplay/equipment.c: quick items, weapons, attire, shop, story save
// ---- START menu: row 1 = Inventory / Status / System, row 2 = weapons, row 3 = attire, row 4 = six quick items (D-pad up cycles them, Triangle uses). The world keeps running behind it. ----
static int g_inv_open = 0, g_mn_scr = 0, g_mn_row = 0, g_mn_col = 0, g_mn_assign = -1, g_inv_tab = 0, g_inv_sel = 0;      // scr: 0 equipment, 1 item list, 2 status, 3 system
static int g_dbg_ty = 0;      // dbg_spawn: which creature the System menu DEBUG SPAWN row makes
static int g_sys_sel = 0, g_sys_conf = 0, g_menu_quit = 0, g_menu_spawn = 0, g_menu_rest = 0, g_inv_use_vial = 0;
static char g_quick[6][24]; static int g_quick_sel = 0, g_quick_ready = 0, g_quick_use = 0;
static char g_stat_pos[64];      // status_coords: the player's x y z (m) under LOCATION
static char g_stat_l[7][24], g_stat_v[7][40], g_sys_txt[48][32]; static int g_menu_snap = 0, g_menu_ps1 = 0;
#define INV_TABS 6      /* inv_categories: the bag is sorted under the game's own six category icons */
#define INV_COLS 6
static int g_sys_pg = 0;      /* adv_display: 0 = the System menu, 1 = Advanced display settings (the display rows that were crowding the menu) */
#define SYS_N0 11
#define SYS_N1 14
#define SYS_N2 7
static const int SYS_MAP0[SYS_N0] = { 0, 36, 32, 20, 27, 28, 29, 23, 37, 31, 17 };      /* (the EDITORS page, row 42, is hidden: put 42 back before 17 and SYS_N0 to 12 to bring it back) */      /* RESUME, CRT STYLE, FPS CAP, 3D RESOLUTION, the three volumes, RIGHT STICK Y, ADVANCED DISPLAY, RESET GRAPHICS, EXIT */
static const int SYS_MAP1[SYS_N1] = { 41, 8, 22, 16, 18, 38, 39, 40, 19, 21, 24, 34, 33, 31 };      /* BACK, FOG, FOG CLOSENESS, SCANLINES, CRT VIGNETTE, PHOSPHOR MASK, SCREEN FRAME, SIGNAL NOISE, LIGHTING, AMBIENT LIGHT, DARKNESS, AUTO RESOLUTION, MOTION BLUR, RESET GRAPHICS */
static const int SYS_MAP2[SYS_N2] = { 41, 30, 15, 43, 44, 13, 14 };      /* editors_page: BACK, MAP (TEXTURE) EDITOR, PANEL EDITOR, OBJECT EDITOR, ENEMY PLACER, DOOR TINT, NEAREST DOOR TINT */
#define SYS_N (g_sys_pg == 2 ? SYS_N2 : g_sys_pg ? SYS_N1 : SYS_N0)
#define SYS_MAP (g_sys_pg == 2 ? SYS_MAP2 : g_sys_pg ? SYS_MAP1 : SYS_MAP0)
static const char *INV_TAB_NAME[INV_TABS] = { "CONSUMABLES", "KEY ITEMS", "BLOOD STONES", "RIGHT HAND", "LEFT HAND", "ATTIRE" };
static const char *INV_TAB_ICON[INV_TABS] = { "T_IconCateg_Cons", "T_IconCateg_Key", "T_IconCateg_BloodStones", "T_IconCateg_RWeap", "T_IconCateg_LWeap", "T_IconCateg_Attire" };      /* (in itemicons.bin: add_categ_icons.sh puts them there) */
typedef struct { char key[24]; char label[28]; int cat, n, kind; } InvRow;           // kind 0 = an entry of g_inv, 1 = blood vials, 2 = quicksilver bullets (their counts live in the game loop), 3 = "empty the slot"
static void quick_ready(void) { if (g_quick_ready) return; g_quick_ready = 1; memset(g_quick, 0, sizeof g_quick); g_quick_sel = 0; }
static int quick_row(const char *key, int vials, int bullets, InvRow *r) {      // fills r for the item a quick slot holds; 0 when the slot is empty
    if (!key[0]) return 0;
    memset(r, 0, sizeof *r); snprintf(r->key, sizeof r->key, "%s", key);
    if (!strcasecmp(key, "bloodvial") || !strcasecmp(key, "quicksilverbullet")) return 0;      // permanently equipped (own boxes), never a quick-slot item (older saves may still list them)
    for (int i = 0; i < MAX_INV; i++) if (g_inv[i].n > 0 && !strcasecmp(g_inv[i].key, key)) { snprintf(r->label, sizeof r->label, "%s", !strcasecmp(g_inv[i].key, "LightningPaper") ? "BOLT PAPER" : (g_inv[i].label[0] ? g_inv[i].label : g_inv[i].key)); r->cat = g_inv[i].cat; r->n = g_inv[i].n; return 1; }
    return 0;                                                                   // something we no longer carry
}
static int ci_has(const char *hay, const char *sub);
static int trans_name(const char *t) { if (!t || !t[0]) return 0; static char cfg_[40]; static int ld_ = 0; if (!ld_) { ld_ = 1; FILE *f = fopen("ux0:data/bbpsx/bt_item.txt", "r"); if (f) { if (fscanf(f, "%39s", cfg_) != 1) cfg_[0] = 0; fclose(f); } }      // bt_item.txt: the item's exact key, if the guesses below miss
    return (cfg_[0] && ci_has(t, cfg_)) || ci_has(t, "transf") || ci_has(t, "bullettrans") || ci_has(t, "bullet_trans") || ci_has(t, "bullet trans") || (ci_has(t, "bullet") && ci_has(t, "trans") && !ci_has(t, "quicksilver")); }
static int inv_has_trans(void) { for (int i = 0; i < MAX_INV; i++) if (g_inv[i].n > 0 && (trans_name(g_inv[i].key) || trans_name(g_inv[i].label))) return 1; return 0; }      // bullet_trans: the Bullet Transfuser (found in the sickroom) is carried
static int quick_is_vial(void) { quick_ready(); return !strcasecmp(g_quick[g_quick_sel], "bloodvial"); }
static int g_quick_mono(void) { quick_ready(); const char *k = g_quick[g_quick_sel]; if (!k[0]) return 0; for (int i = 0; i < MAX_INV; i++) if (g_inv[i].n > 0 && !strcasecmp(g_inv[i].key, k)) return ci_has(k, "monocul") || ci_has(g_inv[i].label, "monocul"); return 0; }      // the selected quick item is the Monocular (and still carried)
static void quick_cycle(void) { quick_ready(); for (int k = 1; k <= 6; k++) { int i = (g_quick_sel + k) % 6; if (g_quick[i][0] && strcasecmp(g_quick[i], "bloodvial") && strcasecmp(g_quick[i], "quicksilverbullet")) { g_quick_sel = i; return; } } }
// ---- weapons: right hand R1 / R2, left hand L1 / L2 ----
typedef struct { const char *name, *abbr, *desc; int hand; float mult; int gun, cost; } WpnDef;      // hand 0 right, 1 left; mult = damage multiplier; gun = fires with L1 for `cost` bullets
static WpnDef WPN[NWPN] = {
    { "SAW CLEAVER", "SAW", "A trick weapon.\nPress {SQUARE} to transform it.", 0, 1.0f, 0, 0 },
    { "HUNTERS AXE", "AXE", "Hits harder than the cleaver.\n{SQUARE} grips it two-handed. Hold {R1} to spin.", 0, 1.2f, 0, 0 },
    { "BLOODSPEAR", "SPEAR", "A long spear that hits hard.\nPress {SQUARE} to transform it.", 0, 1.1f, 0, 0 },
    { "BAREHANDED", "FIST", "Fight with your fists.\nWeak, but free.", 0, 0.35f, 0, 0 },
    { "BLADES OF MERCY", "BLADE", "Twin blades, fast and light.\nHits softer. Uses both hands.", 0, 0.8f, 0, 0 },
    { "HUNTER PISTOL", "PISTOL", "The hunter's pistol.\nFires with {L1}. Costs one bullet.", 1, 1.0f, 1, 1 },
    { "BLUNDERBUSS", "BUSS", "A short scattergun that hits hard.\nCosts one bullet.", 1, 1.005f, 1, 1 },
    { "DOUBLE BARREL SHOTGUN", "SHOT", "Both barrels at once. Hits very hard.\nCosts two bullets.", 1, 2.6f, 1, 2 },
    { "FLAMESPRAYER", "FLAME", "Hold {L1} to spray fire.\nUses a bullet every few moments.", 1, 0.7f, 1, 1 },
    { "TORCH", "TORCH", "A lit torch. Beasts fear its flame and keep\nback, seldom daring to strike.", 1, 1.0f, 0, 0 },
    { "THREADED CANE", "CANE", "A whip-like cane, quick and light.\nPress {SQUARE} to transform it.", 0, 0.9f, 0, 0 },
    { "TONITRUS", "TONI", "A sparking mace that hits hard.\n{SQUARE} charges it with lightning for 12 seconds.", 0, 1.3f, 0, 0 },
    { "", "", "", 0, 1.0f, 0, 0 },      /* 12: not a weapon (the cane's open form is drawn under this id) */
    { "", "", "", 0, 1.0f, 0, 0 },      /* 13: not a weapon (the Tonitrus' lightning cards) */
    { "BURIAL BLADE", "BURIAL", "Gehrman's curved sword.\n{SQUARE} opens it into a scythe.", 0, 1.15f, 0, 0 },
    { "HOLY MOONLIGHT SWORD", "MOON", "A greatsword of pale light.\n{SQUARE} grips it in both hands: every third swing throws a wave of moonlight.", 0, 1.25f, 0, 0 },      /* 15: moonlight_sword (weapons.bin built with the Moonlight folder) */
    { "", "", "", 0, 1.0f, 0, 0 },      /* 16: not a weapon (the Moonlight Sword with its blade of light out is drawn under this id) */
};
static int g_wown[NWPN] = { 1, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0 };      // weapon_shop: weapons you own (start: saw cleaver, fists, hunter pistol); the rest are bought from the messengers in the dream
static int WPN_PRICE[NWPN] = { 2000, 4000, 5000, 0, 0, 1500, 1800, 0, 4500, 0, 2000, 5500, 0, 0, 10000, 12000, 0 };      // 0 = never sold (fists, blades of mercy, double barrel shotgun: found in the map, torch)
static int g_cb_dead;      // forward declaration (defined with the Cleric Beast code)
static int amg_dead_get(void); static int g_rush, g_amg_rez;      /* forward declarations (Amygdala kill flag) */
static void save_write(int force);      // cb_saved: forward declaration
static int g_gas_redo, g_cb_redo;      // rematch: a bloodstone chunk offered at the Dream's lantern brings the fallen bosses back for another fight (saved); the story flags stay as they are
#define GAS_ALIVE (!g_gas_dead || g_gas_redo)
static int rom_map(void); static int moon_map(void); static int rl_map(void);      // rom_arena: the Byrgenwerth lake arena (level_romarena.bin): the Amygdala fights there, the Cleric Beast stays on his bridge
#define CB_ALIVE (rom_map() ? (moon_map() || rl_map() || g_rush || !amg_dead_get() || g_amg_rez) : (!g_cb_dead || g_cb_redo))      /* rom_arena: the Amygdala is back every time you enter */
static int g_rom_seen, g_rom_seen_s;      /* g_rom_seen_s: seen the arena in this run of the game (not saved): in a new game plus the crater is listed only from that, the other sickroom's note or Rom's death, whatever an older save still says */
#define ROM_LISTED ((g_story & 32) || (g_ng > 0 ? (g_rom_seen_s || (g_story & 4)) : g_rom_seen))      /* g_rom_seen: you have been to the Byrgenwerth arena (the Amygdala's door in the Dream took you there): kept in the save */
static int g_gehr_oedon;      /* gehr_oedon: he has told you to go to the Oedon Chapel (this session) */
static int g_story, g_rl_drop, g_rl_wake; static float g_rl_dt;      /* story: bit 1 = Gilbert fell (the Lost Hunter Badge is yours), 2 = the chapel note is read (Moonside Lake and the Moonlight Sword are open), 4 = Rom is dead (the sky bleeds, Gehrman can be fought), 8 = you have been in the Oedon Chapel; saved in story.txt */
static int g_ml_have, g_moon_seen, g_ml_now, g_ml_chain, g_ml_fire; static float g_ml_dmg; static float g_rm_vis = 1.0f; static int g_rm_stage, g_rm_tp, g_rm_fade; static void rom_assets(void);      /* rom_fight: g_rm_stage 0 = she does not attack (until 75% health), 1, 2 = after her first / second vanishing; g_rm_tp = a vanishing is due; g_rm_fade 1 out, 2 in; g_rm_vis how much of her shows */
static int g_rom_have, g_spd_have; static void rom_reset(void); static int g_rm_sp[8], g_rm_nsp;      /* g_rm_sp: the enemy slots her children stand in */      /* moonlight_sword: g_ml_have = weapons.bin carries it; g_moon_seen = you have stood before the Moon Presence (kept in the save): from then on the messengers sell it; moonlight_now.txt on the card sells it from the start, for testing */
static int g_shop_unl;      /* shop_unlocks: what the messengers sell once Gascoigne (1), the Cleric Beast (2) or the Moonlight story (4) has happened: kept across new game plus (saved) */
#define SH_GAS (g_gas_dead || (g_shop_unl & 1))
#define SH_CB (g_cb_dead || (g_shop_unl & 2))
static int g_burial_test, g_gh_beaten, g_burial_now;      /* g_gh_beaten: Gehrman has been defeated at least once (kept in the save, so respawned or new-game-plus bosses do not lock the Burial Blade again) */
static int wpn_stocked(int w) {      // weapon_shop: what the messengers sell. always: saw cleaver, hunter pistol, threaded cane, blunderbuss | after the Cleric Beast or Gascoigne: bloodspear, flamesprayer, tonitrus | after Gascoigne: hunter axe
    if (w == 0 || w == 5 || w == 10 || w == 6) return 1;      // (the Blades of Mercy and Eileen's clothes are sold for insight only, once you hold the Crow Hunter Badge)
    if (w == 11) return 0;      // the Tonitrus is sold for insight only
    if (w == 15) return g_ml_have && ((g_story & 2) || (g_shop_unl & 4) || g_ml_now);      /* moonlight_sword */
    if (w == 14) return g_burial_test && (g_gh_beaten || g_gh_dead || g_gh_redo || g_burial_now);      /* the Burial Blade is sold once Gehrman has been beaten for the first time (burial_now.txt on the card: for testing, sold from the start) */
    if (w == 2 || w == 8) return SH_GAS || SH_CB;
    if (w == 1) return SH_GAS;
    return 0;
}
static int g_wlv[NWPN];                                  // wpn_upgrade: each weapon's level (+0..+10)
typedef struct { const char *key, *label; int cost, amt, kind, a, b; } InsItem;      // kind 0 a bag item, 1 a weapon (a = weapon number), 2 a hat (a = number), 3 a garb (a = number); b = what has to be true first (0 nothing, 1 you have met Eileen, 2 Henryk has fallen, 3 a boss has fallen)
static const InsItem INS_ITEMS[] = {      // ins_shop: the second messenger in the Hunter's Dream sells these for insight
    { "FirePaper", "FIRE PAPER", 1, 1, 0, 0, 0 }, { "LightningPaper", "BOLT PAPER", 1, 1, 0, 0, 0 },
    { "ThrowingKnife", "THROWING KNIFE X5", 2, 5, 0, 0, 0 },
    { "BloodStoneShard", "BLOOD STONE SHARD", 10, 1, 0, 0, 0 }, { "TwinBloodStoneShards", "TWIN BLOOD STONE SHARDS", 7, 1, 0, 0, 0 }, { "BloodstoneChunk", "BLOODSTONE CHUNK", 14, 1, 0, 0, 0 },
    { "BlackskyEye", "BLACKSKY EYE", 12, 1, 0, 0, 0 },
    { "", "TONITRUS", 15, 0, 1, 11, 3 }, { "", "BLADES OF MERCY", 12, 0, 1, 4, 4 },
    { "", "CROWFEATHER GARB", 12, 0, 3, 1, 4 }, { "", "CROWFEATHER HAT", 8, 0, 2, 2, 4 },
    { "", "HENRYK GARB", 12, 0, 3, 5, 2 },
    { "ColdbloodDew1", "COLDBLOOD DEW 1", 1, 1, 0, 0, 0 }, { "ColdbloodDew2", "COLDBLOOD DEW 2", 2, 1, 0, 0, 0 }, { "ColdbloodDew3", "COLDBLOOD DEW 3", 4, 1, 0, 0, 0 },
    { "ThickColdblood5", "THICK COLDBLOOD 5", 8, 1, 0, 0, 0 }, { "ThickColdblood6", "THICK COLDBLOOD 6", 15, 1, 0, 0, 0 },
    { "HuntersMarkBold", "HUNTERS MARK", 5, 1, 0, 0, 0 },
    { "", "MESSENGER NO HAT", 0, 0, 4, 0, 0 }, { "", "MESSENGER HUNTERS HAT", 1, 0, 4, 1, 0 }, { "", "MESSENGER RUMPLED HAT", 1, 0, 4, 2, 0 }, { "", "MESSENGER TOP HAT", 2, 0, 4, 3, 0 }, { "", "MESSENGER STEEPLED HAT", 2, 0, 4, 4, 0 }, { "", "MESSENGER DOLL HAT", 2, 0, 4, 5, 0 } };      // kind 4: a hat for every messenger (a = 1..5, 0 takes it off); the worn one is g_mhat, the bought ones are bits of g_mhat_own      // the Coldblood items give echoes when used, but cost insight here
#define INS_N 24
static int g_mhat = 0, g_mhat_own = 0;      // messenger_hats: the hat every messenger wears (0 none, 1 hunters, 2 rumpled, 3 top, 4 steepled, 5 doll) and the bought ones (bit a); saved
static int g_ins = 0; static float g_ishop_x = 1e6f, g_ishop_y = 1e6f;      // g_ins: the open shop is the insight shop
static int g_shop_ui, g_shop_sel, g_shop_who = -1, g_shop_held[10], g_up_ui, g_up_sel, g_up_who = -1, g_gehr_talk;      // shop_ui: the messengers' shop; up_ui: Gehrman's menu (1) / the weapon upgrade list (2)
static int g_slot = 0;      // save slots: 0 uses save.bin / lastpos.txt (older saves keep working), 1 and 2 use save_2.bin / save_3.bin and lastpos_2.txt / lastpos_3.txt
static void slot_file(char *b, size_t n, const char *base, const char *ext, int slot) { if (!slot) snprintf(b, n, "ux0:data/bbpsx/%s.%s", base, ext); else snprintf(b, n, "ux0:data/bbpsx/%s_%d.%s", base, slot + 1, ext); }
static int g_intro_new = 0;      // gi_intro: no save in this slot (a new hunter): the opening cutscene plays
static int g_ng = 0, g_ng_wipe = 0, g_ng_conf = 0, g_ngp_go = 0;      // new game plus: how many cycles you have finished (saved), a wipe is in progress (mstate_save does nothing), the menu row waits for a second press
static float ng_hpm(void) { return 1.0f + 0.5f * (g_ng > 8 ? 8 : g_ng); }      // enemy health (and echo reward) multiplier: +50% per cycle
static int g_si_boss[3];      // bosses_needed: per save slot, how many of the four bosses that hunter has defeated (read by the title menu)
static float ng_dmm(void) { return 1.0f + 0.5f * (g_ng > 8 ? 8 : g_ng); }      // damage enemies deal: +50% per cycle
static void story_save(void) { char p_[96]; slot_file(p_, sizeof p_, "storyb", "txt", g_slot); FILE *f_ = fopen(p_, "w"); if (f_) { fprintf(f_, "%d\n", g_story); fclose(f_); }      /* story_backup: a copy is written first, so a crash while the main file is being rewritten (it is emptied when opened) cannot lose the story */
    slot_file(p_, sizeof p_, "story", "txt", g_slot); f_ = fopen(p_, "w"); if (f_) { fprintf(f_, "%d\n", g_story); fclose(f_); } }
static void story_load(void) { char p_[96]; slot_file(p_, sizeof p_, "story", "txt", g_slot); g_story = 0; int ok_ = 0; FILE *f_ = fopen(p_, "r"); if (f_) { int v_; if (fscanf(f_, "%d", &v_) == 1) { g_story = v_; ok_ = 1; } fclose(f_); }
    if (!ok_) { slot_file(p_, sizeof p_, "storyb", "txt", g_slot); f_ = fopen(p_, "r"); if (f_) { int v_; if (fscanf(f_, "%d", &v_) == 1) { g_story = v_; ok_ = 1; } fclose(f_); } if (ok_) maplog("story: the story file was empty - the backup was used%s%s", "", ""); } }
static float g_cn[3]; static char g_cn_map[40]; static int g_cn_nd = -1;      /* chapel_spot: where the chapel note's table stands (x, y, the way its long side runs) */
static void chapel_spot(void) {      /* chapel_spot: chapel_note.txt ("x y yaw", set in game with L1 + R1 + O held for 2 s) wins; otherwise to the left of the north door (behind you on your left, facing the exit from the lantern), seen from inside the room, about 1 m in from the wall */
    if (!strcmp(g_cn_map, cur_map) && g_cn_nd == nDoors) return; snprintf(g_cn_map, sizeof g_cn_map, "%s", cur_map); g_cn_nd = nDoors;
    g_cn[0] = lamps_[0].x; g_cn[1] = lamps_[0].y + 1.8f; g_cn[2] = 0.0f;
    { FILE *f = fopen("ux0:data/bbpsx/chapel_note.txt", "r"); if (f) { float a, b, c; int r = fscanf(f, "%f %f %f", &a, &b, &c); fclose(f); if (r == 3) { g_cn[0] = a; g_cn[1] = b; g_cn[2] = c; maplog("chapel note: placed from chapel_note.txt%s%s", "", ""); return; } } }
    int best = -1; float bs = -1e9f;      /* north_door: standing at the lantern facing the exit (+x), the north door is behind you on your left: the door whose direction from the lantern is closest to (-1, +1) */
    for (int i = 0; i < nDoors; i++) { char t_[100]; snprintf(t_, sizeof t_, "chapel door %d at %.2f %.2f facing %.2f %.2f", i, doors_[i].cx, doors_[i].cy, doors_[i].fx, doors_[i].fy); maplog("%s%s", t_, "");
        float dx = doors_[i].cx - lamps_[0].x, dy = doors_[i].cy - lamps_[0].y, dl = sqrtf(dx * dx + dy * dy); if (dl < 0.5f) continue; float sc = (-dx + dy) / (dl * 1.41421f); if (sc > bs) { bs = sc; best = i; } }
    if (best < 0) return;
    float fx = doors_[best].cx - lamps_[0].x, fy = doors_[best].cy - lamps_[0].y, fl = sqrtf(fx * fx + fy * fy); if (fl < 0.1f) return; fx /= fl; fy /= fl;
    float lx = -fy, ly = fx, gz0 = lamps_[0].z; { float g_ = 0.0f; if (cw_floor(&world, lamps_[0].x, lamps_[0].y, lamps_[0].z + 1.0f, &g_)) gz0 = g_; }
    static const float TRY_[6][2] = { { 2.9f, 0.9f }, { 2.5f, 0.9f }, { 3.3f, 1.0f }, { 2.9f, 1.4f }, { 2.1f, 1.0f }, { 1.6f, 1.0f } };      /* (well to the side of the doorway, so it is out of the way) */      /* (along the wall to the door's left, in from the wall): the first with floor under it wins */
    for (int t = 0; t < 6; t++) { float x = doors_[best].cx + lx * TRY_[t][0] - fx * TRY_[t][1], y = doors_[best].cy + ly * TRY_[t][0] - fy * TRY_[t][1], gz = 0.0f;
        if (cw_floor(&world, x, y, gz0 + 1.0f, &gz) && gz - gz0 < 0.6f && gz0 - gz < 4.0f) {      /* (the floor by the doors is lower than the lantern's: anything up to 4 m down counts) */ g_cn[0] = x; g_cn[1] = y; g_cn[2] = atan2f(ly, lx); char t_[120]; snprintf(t_, sizeof t_, "chapel note: left of door %d (try %d), table at %.2f %.2f", best, t, x, y); maplog("%s%s", t_, ""); return; } }
    maplog("chapel note: no floor left of the north door, the table stays by the lantern%s%s", "", "");
}
static int chapel_note_pos(float *x_, float *y_) { if (strcasecmp(cur_map, "oedonchapel") || !(g_story & 1) || nLamps < 1) return 0; chapel_spot(); *x_ = g_cn[0]; *y_ = g_cn[1]; return 1; }      /* chapel_note: once Gilbert is dead the note lies on its table, and it stays there (read or not) */
static int sick2_note_pos(float *x_, float *y_) { if (strcasecmp(cur_map, "ic_sickroom2")) return 0;      /* (it stays after it is read) */ *x_ = -25.3f; *y_ = 6.08f; return 1; }      /* sick2_note: the glow on the table in the other sickroom, until its note is read */
static int g_gil_gone;      // gil_gate: the estate doors have been opened, so Gilbert no longer talks through his window
static int g_lamp_ui, g_lamp_sel, g_lamp_go, g_lamp_i, g_lamp_dream, g_lamp_ws;      // lamp_menu: the lantern's menu (rest / travel / leave); go: 1 rest, 2 rest and travel
static float wup_mul(int w) { return (w >= 0 && w < NWPN) ? 1.0f + 0.11f * g_wlv[w] : 1.0f; }      // each upgrade level adds 11% damage (+10 = x2.1)
static int g_eq[4] = { 0, -1, 5, -1 }, g_eq_r = 0, g_eq_l = 2;       // slots: R1 R2 L1 L2 (index into WPN, -1 empty); g_eq_r / g_eq_l = the slot in use (0 / 1 and 2 / 3)
static int wpn_r(void) { return g_eq[g_eq_r]; }
static int wpn_l(void) { return g_eq[g_eq_r] == 4 ? -1 : g_eq[g_eq_l]; }      // bom_hands: the Blades of Mercy take both hands, so nothing is held in the left while they are the weapon in use
static int wpn_r_cleaver(void) { return wpn_r() == 0; }
#define BB_FAST 1.2f      /* the opened Burial Blade swings this much faster than the axe's two-handed swings (its swing animations are played faster, and the chain window opens a little sooner) */
#define wr_axe_ (wpn_r() == 1 || wpn_r() == 15)      /* moonlight_sword: it is handled exactly like the Hunter's Axe (one-handed swings; SQUARE grips it in both hands for the heavy two-handed set) */
#define w2h_open_ ((wpn_r() == 1 || wpn_r() == 14 || wpn_r() == 15) && cl_open)      /* held in both hands: the Hunter's Axe, and the Burial Blade once it is opened into a scythe (cl_open) */
static int wpn_r_xform(void);      // cleaver, or the blood spear once its transform animations are loaded
static float g_cfx_t = 0.0f;      // charge_fx: the white sparkle after a heavy charge is fully wound (seconds left)
static float g_toni_t = 0.0f;       // seconds of Tonitrus charge left (12 s after SQUARE)
#define TONI_CHARGE 12.0f
static float g_paper_t = 0.0f; static int g_paper_kind = 0, g_paper_w = -1; static int g_ic_ov = 0;      /* fire / lightning paper: 1 fire, 2 lightning; seconds left, the weapon it is on, icon overlay flag */
#define PAPER_SECS 90.0f
static float wpn_rmult(void) { int w = wpn_r(); int sw_ = (w >= 0 && w < NWPN) ? w : 3; return (1.0f + WSCAL[sw_][0] * g_sb + WSCAL[sw_][1] * g_kb) * (w < 0 ? WPN[3].mult : (w == 11 && g_toni_t > 0.0f ? WPN[w].mult * 1.6f : WPN[w].mult)) * wup_mul(w); }
static float wpn_stam(void) {      // stam_scale: what a swing costs: each weapon has its own weight, and Endurance lowers it (about -0.5% per point above 10, at most -30%)
    static const float W[NWPN] = { 1.0f, 1.3f, 1.1f, 0.5f, 0.8f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.85f, 1.4f, 1.0f, 1.0f, 1.15f, 1.3f, 1.0f };      // cleaver axe spear fist blades . . . . . cane tonitrus
    int w = wpn_r(); float k = (w >= 0 && w < NWPN) ? W[w] : 1.0f, e = 1.0f - 0.005f * (float)(g_stat[1] - 10); if (e < 0.7f) e = 0.7f; if (e > 1.0f) e = 1.0f;
    return k * e;
}
static float wpn_lmult(void) { int w = wpn_l(); return g_gmul * (w < 0 ? 1.0f : WPN[w].mult) * wup_mul(w); }
static int wpn_lgun(void) { int w = wpn_l(); return w >= 0 && WPN[w].gun; }
static int wpn_lcost(void) { int w = wpn_l(); return w >= 0 && WPN[w].cost > 0 ? WPN[w].cost : 1; }
static void wpn_fix_active(void) { if (g_eq[g_eq_r] < 0 && g_eq[g_eq_r ^ 1] >= 0) g_eq_r ^= 1; if (g_eq[g_eq_l] < 0 && g_eq[g_eq_l == 2 ? 3 : 2] >= 0) g_eq_l = g_eq_l == 2 ? 3 : 2; }
static int wpn_swap(int left);
static int wpn_swap(int left) {       // D-pad right / left in the field: the other filled slot of that hand; returns the new weapon index or -2
    int *act = left ? &g_eq_l : &g_eq_r, other = left ? (*act == 2 ? 3 : 2) : (*act == 0 ? 1 : 0);
    if (g_eq[other] < 0) return -2;
    if (left && g_eq[g_eq_r] == 4) { say("HANDS FULL  BLADES OF MERCY"); return -2; }      // bom_hands
    *act = other; return g_eq[other];
}
// charged attacks: hold R1 (longer than a tap) to wind up, let go to strike. Per weapon (and per form): the wind-up animation, the strike, a damage multiplier.
// The animations come from hunter_anims2.bin (make_heavyanims.sh); a weapon whose animations are missing simply has no charged attack.
typedef struct { int w, open; const char *chg, *atk; float dmg; } HvyDef;
static const HvyDef HVY[] = {
    { 0, 0, "HunterCleav_AttackCharge2", "HunterCleav_AttackHeavy", 2.0f }, { 0, 1, "HunterCleav_ChargeTrans", "HunterCleav_AtkTransCharged", 2.0f },
    { 2, 0, "HunterCleav_AttackCharge2", "HunterCleav_AttackHeavy", 2.0f }, { 2, 1, "HunterBldSpr_ChargeTrans", "HunterBldSpr_AtkTransCharged", 2.0f },
    { 1, 0, "HunterAxe_Charge", "HunterAxe_ChargeAttack", 2.2f },
    { 4, 0, "HunterBoM_Charge", "HunterBoM_ChargedAttack", 1.8f }, { 4, 1, "HunterBoM_TransCharge", "HunterBoM_TransHeavy1", 1.8f },
    { 10, 0, "Hunter_CaneCharge", "Hunter_CaneAtkCharged", 1.8f }, { 10, 1, NULL, "Hunter_CaneTransAtkHeavyL-R", 1.8f },
    { 11, 0, "HunterTori_Charge", "HunterTori_AtkCharge", 2.2f },
    { 3, 0, "HunterHand_Charge", "HunterHand_AtkCharged", 2.0f },
};
#define N_HVY ((int)(sizeof HVY / sizeof *HVY))
// ---- attire: slot 0 = head (hats), slot 1 = chest (body outfits). Option 0 is the Hunter's own; the rest come from attire.bin (convert_attire.py)
static int g_att[2] = { 1, 3 }; static int g_att_has[2][10];      // new game: the black hood and the foreign garb
static const char *ATT_HAT_N[10] = { "HUNTER HAT", "BLACK HOOD", "CROWFEATHER HAT", "DOLL HAT", "GASCOIGNE HAT", "HUNTER CAP", "MERCHANT MASK", "STEEPLED HAT", "RUMPLED HAT", "TOP HAT" };
static float g_store_pt[3]; static int g_store_set, g_store_ld;      // storage_pos.txt: where the storage stands in the Hunter's Workshop (set in game: hold L1 + R1 + O for 2 s where you want it)
static int store_near_r(float x, float y, float z, float r) {
    if (!g_store_ld) { g_store_ld = 1; FILE *f = fopen("ux0:data/bbpsx/storage_pos.txt", "r"); if (f) { if (fscanf(f, "%f %f %f", &g_store_pt[0], &g_store_pt[1], &g_store_pt[2]) == 3) g_store_set = 1; fclose(f); } }
    if (!g_store_set) { g_store_pt[0] = 32.79f; g_store_pt[1] = -22.55f; g_store_pt[2] = 4.55f; g_store_set = 1; }      // default spot (set by the developer); storage_pos.txt overrides it
    return g_store_set && hypotf(x - g_store_pt[0], y - g_store_pt[1]) < r && fabsf(z - g_store_pt[2]) < 1.8f;
}
static int g_wstore[NWPN], g_astore[2][10], g_store_ui, g_store_sel;      // storage: weapons / attire left in the Hunter's Workshop (they stay yours, but no longer weigh on you: the hidden equip load only counts what you carry)
static int g_att_own[2][10] = { { 0, 1 }, { 0, 0, 0, 1 } };      // attire_shop: hats [0] / garbs [1] you own: bare head, black hood / foreign garb to start
static int g_doll_hi;      // doll_secret: the Crow said 'Tell the doll I said hello' (unlocks the Doll's attire in the shop)
static const int ATT_PRICE[2][10] = { { 1800, 0, 0, 3000, 4000, 0, 0, 2400, 2000, 2500 }, { 4000, 0, 6000, 0, 9000, 8000, 0, 3500, 0, 0 } };      // 0 = not sold
static int att_stocked(int slot, int k) {      // attire_shop: what the messengers sell and when it becomes available
    if (ATT_PRICE[slot][k] <= 0 || (k > 0 && !g_att_has[slot][k])) return 0;
    if (slot == 0) switch (k) { case 0: return 1; case 2: return 0; case 4: return SH_GAS; case 7: case 8: case 9: return stat_level() >= 15;      /* hat 2 (Crowfeather) is sold for insight */ case 3: return g_doll_hi; }
    else switch (k) { case 0: return 1; case 1: return 0; case 2: return g_doll_hi; case 4: return SH_GAS; case 5: return 0; case 7: return SH_GAS || SH_CB; }
    return 0;
}
static int badge_have(void);
static int ins_ok(int i) { const InsItem *t = &INS_ITEMS[i]; if (t->kind == 4 && (t->a == 1 || t->a == 5)) return 0; /* no hunters hat, no doll hat for the messengers */ if (t->b == 4 && !badge_have()) return 0; if (t->kind == 2) return g_att_has[0][t->a]; if (t->kind == 3) return g_att_has[1][t->a]; return t->b == 0 || t->b == 4 || (t->b == 1 && g_eileen_met) || (t->b == 2 && g_arena_done) || (t->b == 3 && (g_gas_dead || g_cb_dead)); }
static int ins_own(int i) { const InsItem *t = &INS_ITEMS[i]; if (t->kind == 4) return t->a > 0 && ((g_mhat_own >> t->a) & 1); return t->kind == 1 ? (g_wown[t->a] || g_wstore[t->a]) : (t->kind == 2 ? (g_att_own[0][t->a] || g_astore[0][t->a]) : (t->kind == 3 ? (g_att_own[1][t->a] || g_astore[1][t->a]) : 0)); }
static int shop_items(int *ids) {
    if (g_ins) { int n = 0; for (int i = 0; i < INS_N; i++) if (ins_ok(i)) ids[n++] = 400 + i; ids[n++] = -1; return n; }      // 0 blood vial, 1 quicksilver bullet, 100+w a weapon, 200+k a hat, 300+k a garb, -1 leave
    int n = 0;
    if (g_gift) { if (g_gift == 1) { ids[n++] = 100; ids[n++] = 110; } else { ids[n++] = 105; ids[n++] = 106; } ids[n++] = -1; return n; }      // gift_msgr: R: Saw Cleaver / Threaded Cane, L: Hunter Pistol / Blunderbuss
    ids[n++] = 0; ids[n++] = 1; ids[n++] = 2; ids[n++] = 3; ids[n++] = 4; ids[n++] = 5; ids[n++] = 6; ids[n++] = 7; ids[n++] = 8; ids[n++] = 9;      /* throwing knife */ /* fire paper, lightning paper */ // shop_meds: 2 antidote, 3 sedative; 4 pebbles (5 at a time), 5 molotov cocktail
    for (int w = 0; w < NWPN; w++) if (wpn_stocked(w)) ids[n++] = 100 + w;
    for (int k = 0; k < 10; k++) if (att_stocked(0, k)) ids[n++] = 200 + k;
    for (int k = 0; k < 10; k++) if (att_stocked(1, k)) ids[n++] = 300 + k;
    ids[n++] = -1; return n;
}
static const char *ATT_HAT_A[10] = { "HAT", "HOOD", "CROW", "DOLL", "GAS", "CAP", "MASK", "STEP", "RUMP", "TOP" };
static const char *ATT_BODY_N[8] = { "HUNTER GARB", "CROWFEATHER GARB", "DOLL ATTIRE", "FOREIGN GARB", "GASCOIGNE GARB", "HENRYK GARB", "UNADORNED", "YHARNAM CLOTHES" };
static const char *ATT_BODY_A[8] = { "GARB", "CROW", "DOLL", "FORN", "GAS", "HENR", "BARE", "YHAR" };
// ---- att_pickup: a hat / garb picked up in the world is an article of attire you can wear, not a bag item
static int att_from_item(const char *key, const char *label, int *slot, int *k) {
    char t[96]; int n = 0; for (const char *q = key; *q && n < 46; q++) if (isalnum((unsigned char)*q)) t[n++] = (char)tolower((unsigned char)*q);
    for (const char *q = label; *q && n < 94; q++) if (isalnum((unsigned char)*q)) t[n++] = (char)tolower((unsigned char)*q); t[n] = 0;
    int hat = strstr(t, "hat") || strstr(t, "hood") || strstr(t, "cap") || strstr(t, "mask") || strstr(t, "tophat"), body = strstr(t, "garb") || strstr(t, "attire") || strstr(t, "clothes") || strstr(t, "clothing") || strstr(t, "unadorned") || strstr(t, "robe") || strstr(t, "body");      // body: the map calls the Yharnam clothes "YhnmtBody"
    if (hat && !body) {
        *slot = 0;
        if (strstr(t, "cap")) *k = 5; else if (strstr(t, "hood")) *k = 1; else if (strstr(t, "crow")) *k = 2; else if (strstr(t, "doll")) *k = 3; else if (strstr(t, "gasc")) *k = 4;
        else if (strstr(t, "merchant")) *k = 6; else if (strstr(t, "steeple")) *k = 7; else if (strstr(t, "rumple")) *k = 8; else if (strstr(t, "tophat") || strstr(t, "top")) *k = 9; else if (strstr(t, "hunter")) *k = 0; else return 0;
        return 1;
    }
    if (body) {
        *slot = 1;
        if (strstr(t, "crow")) *k = 1; else if (strstr(t, "doll")) *k = 2; else if (strstr(t, "foreign")) *k = 3; else if (strstr(t, "gasc")) *k = 4; else if (strstr(t, "henryk")) *k = 5;
        else if (strstr(t, "unadorned") || strstr(t, "bare")) *k = 6; else if (strstr(t, "yharnam") || strstr(t, "yhnmt")) *k = 7; else if (strstr(t, "hunter")) *k = 0; else return 0;
        return 1;
    }
    return 0;
}
static int wpn_from_item(const char *key, const char *label) {      // weapon_pickup: which weapon an item is, by its name, whatever category the map filed it under (-1: not a weapon)
    static const struct { const char *k; int w; } WK_[] = { { "shotgun", 7 }, { "doublebarrel", 7 }, { "dbshotgun", 7 }, { "blunderbuss", 6 }, { "blunder", 6 }, { "hunteraxe", 1 }, { "huntersaxe", 1 }, { "axe", 1 }, { "bloodspear", 2 }, { "spear", 2 }, { "flamesprayer", 8 }, { "flame", 8 }, { "torch", 9 }, { "threadedcane", 10 }, { "cane", 10 }, { "tonitrus", 11 }, { "sawcleaver", 0 }, { "cleaver", 0 }, { "pistol", 5 }, { "mercy", 4 }, { "blades", 4 } };
    char t[96]; int n = 0; for (const char *q = key; *q && n < 46; q++) if (isalnum((unsigned char)*q)) t[n++] = (char)tolower((unsigned char)*q);
    for (const char *q = label; *q && n < 94; q++) if (isalnum((unsigned char)*q)) t[n++] = (char)tolower((unsigned char)*q); t[n] = 0;
    for (unsigned i = 0; i < sizeof WK_ / sizeof WK_[0]; i++) if (strstr(t, WK_[i].k)) return WK_[i].w;
    return -1;
}
static void att_migrate(void) {      // attire that landed in the bag (older pickups) becomes wearable
    for (int i = 0; i < MAX_INV; i++) if (g_inv[i].n > 0 && g_inv[i].cat != 0 && g_inv[i].cat != 1 && g_inv[i].cat != 3) { int w_ = wpn_from_item(g_inv[i].key, g_inv[i].label); if (w_ >= 0) { g_wown[w_] = 1; g_inv[i].n = 0; g_inv[i].key[0] = 0; } }      // a weapon that landed in the bag is owned now
    for (int i = 0; i < MAX_INV; i++) if (g_inv[i].n > 0 && g_inv[i].cat >= 4 && g_inv[i].cat != 7) { int sl, k; if (att_from_item(g_inv[i].key, g_inv[i].label, &sl, &k)) { g_att_own[sl][k] = 1; g_inv[i].n = 0; g_inv[i].key[0] = 0; } }
}
