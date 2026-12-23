// save/save.c: per-map state, save.bin, last position
// loads map `name` (replacing the current one). 1 = ok, 0 = files not found (the current map is left alone), -1 = failed half way
// what you've changed in each map (doors you opened, items you took) is remembered while the game runs, so it's still that way when you come back
typedef struct { char name[40]; int used, nd, np, ne; uint8_t dopen[MAX_DOORS]; float dsgn[MAX_DOORS][4]; uint8_t ptaken[MAX_PICKS]; uint8_t edead[MAX_ENEMIES]; float epos[MAX_ENEMIES][4]; } MapState;
static MapState mstate[MAX_MAPS];
static MapState *mstate_get(const char *name, int create) {
    for (int i = 0; i < MAX_MAPS; i++) if (mstate[i].used && !strcasecmp(mstate[i].name, name)) return &mstate[i];
    if (!create) return NULL;
    for (int i = 0; i < MAX_MAPS; i++) if (!mstate[i].used) { memset(&mstate[i], 0, sizeof mstate[i]); mstate[i].used = 1; snprintf(mstate[i].name, 40, "%s", name); return &mstate[i]; }
    return NULL;
}
static void picks_refresh(void) { for (int i = 0; i < nPicks; i++) { if (picks[i].dyn) picks[i].taken = 1; else if (!picks[i].norefresh) picks[i].taken = 0; } brk_restore(); }      // resting brings back the vials and bullets; keys, shards, hats ... are one-time
static void mstate_save(void) {
    if (!cur_map[0] || g_ng_wipe) return;
    MapState *m = mstate_get(cur_map, 1); if (!m) return;
    m->nd = nDoors < MAX_DOORS ? nDoors : MAX_DOORS; m->np = nPicks < MAX_PICKS ? nPicks : MAX_PICKS;
    for (int i = 0; i < m->nd; i++) { m->dopen[i] = (uint8_t)(doors_[i].open != 0); for (int k = 0; k < 4; k++) m->dsgn[i][k] = doors_[i].lf[k].sgn; }
    for (int i = 0; i < m->np; i++) m->ptaken[i] = (uint8_t)(picks[i].taken ? (picks[i].norefresh ? 2 : 1) : 0);      // 2 = taken for good
    m->ne = n_en < MAX_ENEMIES ? n_en : MAX_ENEMIES;                                   // enemies you killed stay dead (where they fell)
    for (int i = 0; i < m->ne; i++) { m->edead[i] = (uint8_t)(ENS[i].state == E_DEAD && !EN_NPC(ENS[i].type) && ENS[i].type != 4 && !ENS[i].corpse); if (m->edead[i]) { m->epos[i][0] = ENS[i].p.x; m->epos[i][1] = ENS[i].p.y; m->epos[i][2] = ENS[i].p.z; m->epos[i][3] = ENS[i].face; } else m->epos[i][0] = m->epos[i][1] = m->epos[i][2] = m->epos[i][3] = 0.0f; }      // save_stutter: only the dead are remembered where they lie; live enemies moving used to make save.bin rewrite itself every 3 s
}
static void mstate_restore_enemies(void) {                                             // after setup_enemies(): lay the dead ones back down
    MapState *m = mstate_get(cur_map, 0); if (!m) return;
    for (int i = 0; i < n_en && i < m->ne; i++) if (m->edead[i] && !EN_NPC(ENS[i].type) && ENS[i].type != 4 && !ENS[i].corpse) {      // npc_dead_fix: slots shift when the cast changes (Gascoigne / werewolf gone, Eileen / Henryk in): never lay an NPC down
        enemy_reset(i, spawnX, spawnY, spawnZ);
        ECUR = &ENS[i];
        EN.p.x = m->epos[i][0]; EN.p.y = m->epos[i][1]; EN.p.z = m->epos[i][2]; EN.face = m->epos[i][3]; EN.p.vz = 0.0f;
        EN.hp = 0.0f; EN.state = E_DEAD; EN.st = 100.0f; EN.dmg_t = 0.0f; EN.dmg_sum = 0;
        EN.p.x = EN.p.y = 100000.0f; EN.p.vz = 0.0f; EN.p.grounded = 1; EN.vx = EN.vy = 0.0f;      // no_corpses: enemies killed earlier are gone when you come back (they showed up in a T pose, and they cost draw time)
    }
    ECUR = &ENS[0];
}
static void mstate_forget_kills(void) {                                                // dying / resting at a lamp: every map's enemies and items come back
    for (int i = 0; i < MAX_MAPS; i++) if (mstate[i].used) { memset(mstate[i].edead, 0, sizeof mstate[i].edead); for (int k = 0; k < MAX_PICKS; k++) if (mstate[i].ptaken[k] == 1) mstate[i].ptaken[k] = 0; }
}
static void gate_pair_apply(void) {
    for (int q = 0; q < g_lad_ndone; q++) if (!strncasecmp(g_lad_done[q], "gate:", 5) && !strcasecmp(g_lad_done[q] + 5, cur_map))      // lever_pair: the other end of this gate was opened from the other map
        for (unsigned r = 0; r < sizeof GATEPAIR / sizeof *GATEPAIR; r++) {
            float x = !strcasecmp(GATEPAIR[r].a, cur_map) ? GATEPAIR[r].ax : !strcasecmp(GATEPAIR[r].b, cur_map) ? GATEPAIR[r].bx : 1e9f, y = !strcasecmp(GATEPAIR[r].a, cur_map) ? GATEPAIR[r].ay : GATEPAIR[r].by;
            for (int i = 0; i < nDoors; i++) if (!doors_[i].open && pt_dist(doors_[i].cx, doors_[i].cy, x, y) < 1.5f) { Door *D = &doors_[i]; for (int k = 0; k < D->nl; k++) { DoorLeaf *l = &D->lf[k]; l->sgn = (l->ux * D->fy - l->uy * D->fx) > 0.0f ? 1.0f : -1.0f; } D->open = 1; D->st = 1; door_set(D, 1.0f); door_nocollide(D); }      // lever_pair: swing the same way a lever-opened gate does
        }
}
static void mstate_restore(void) {
    gate_pair_apply();
    MapState *m = mstate_get(cur_map, 0); if (!m) return;
    for (int i = 0; i < nDoors && i < m->nd; i++) if (m->dopen[i]) {
        Door *D = &doors_[i];
        for (int k = 0; k < 4; k++) D->lf[k].sgn = m->dsgn[i][k];
        D->open = 1; door_set(D, 1.0f); door_nocollide(D);
    }
    for (int i = 0; i < nPicks && i < m->np; i++) picks[i].taken = m->ptaken[i];
}
// save.bin: the per-map memory above, written to the Vita so doors, kills and pickups survive quitting. Enemies and items only come back from dying or resting at a lamp.
typedef struct { int echoes; EchoDrop drop; char lamp_map[40]; float lx, ly, lz; int lamp_set; int gas_dead; InvSlot inv[MAX_INV]; char quick[6][24]; int quick_sel; int eq[4], eq_r, eq_l, eq_set; int att[2], att_set; int eileen_met; int arena_done; int eil_state; int stats[5]; int doll_met; int wlv[12]; int gil_gone; int wown[12]; int attown[2][10]; int doll_hi; int hd_done; char litmap[128][32]; float litx[128], lity[128]; int lit_n; int dream_seen; int vb_set, vials_s, bullets_s, gift_s[2]; int sick_open; int insight; int redo_gas, redo_cb; int gb_dead; int gh_dead; int gh_redo; int gb_redo; int cb_dead; int arcane; int ng; int wstore[12]; int astore[2][10]; InvSlot istore[MAX_INV]; int mhat, mhat_own; int wx_own[3], wx_store[3], wx_lv[3]; int gh_beaten; int rom_seen; int amg_dead; int ml_own, ml_store, ml_lv, moon_seen; int shop_unl; float hk_hp, hk_eh; } EchoSave;      /* (moonlight_sword: its fields are added at the end, so older saves still load) */      /* wx_*: weapon ids 12..14 (ids 0..11 keep their arrays above) */
     // new fields go last: older saves are a prefix
static MapState last_written[MAX_MAPS]; static EchoSave last_es; static int have_last;
static void save_write(int force) {
    EchoSave es; memset(&es, 0, sizeof es); quick_ready(); memcpy(es.inv, g_inv, sizeof es.inv); memcpy(es.quick, g_quick, sizeof es.quick); es.quick_sel = g_quick_sel; memcpy(es.eq, g_eq, sizeof es.eq); es.eq_r = g_eq_r; es.eq_l = g_eq_l; es.eq_set = 1; memcpy(es.wstore, g_wstore, sizeof es.wstore); for (int k_ = 0; k_ < 3; k_++) { es.wx_store[k_] = g_wstore[12 + k_]; es.wx_own[k_] = g_wown[12 + k_]; es.wx_lv[k_] = g_wlv[12 + k_]; } es.gh_beaten = g_gh_beaten; es.shop_unl = g_shop_unl; es.hk_hp = g_hk_hp; es.hk_eh = g_hk_eh; es.rom_seen = g_rom_seen; es.amg_dead = amg_dead_get(); es.ml_own = g_wown[15]; es.ml_store = g_wstore[15]; es.ml_lv = g_wlv[15]; es.moon_seen = g_moon_seen; memcpy(es.astore, g_astore, sizeof es.astore); memcpy(es.istore, g_istore, sizeof es.istore); es.mhat = g_mhat; es.mhat_own = g_mhat_own; es.att[0] = g_att[0]; es.att[1] = g_att[1]; es.att_set = 1; es.echoes = g_echoes; es.drop = g_drop; snprintf(es.lamp_map, sizeof es.lamp_map, "%s", g_lamp_map); es.lx = g_lamp_x; es.ly = g_lamp_y; es.lz = g_lamp_z; es.lamp_set = g_lamp_set; es.gas_dead = g_rush ? g_rs[0] : g_gas_dead; es.eileen_met = g_eileen_met; es.arena_done = g_arena_done; es.eil_state = g_eil_state; memcpy(es.stats, g_stat, sizeof es.stats); es.arcane = g_stat[5]; es.ng = g_ng; es.doll_met = g_doll_met; memcpy(es.wlv, g_wlv, sizeof es.wlv); es.gil_gone = g_gil_gone; memcpy(es.wown, g_wown, sizeof es.wown); memcpy(es.attown, g_att_own, sizeof g_att_own); es.doll_hi = g_doll_hi; es.hd_done = g_hd_done; memcpy(es.litmap, g_lit_map, sizeof g_lit_map); memcpy(es.litx, g_lit_x, sizeof g_lit_x); memcpy(es.lity, g_lit_y, sizeof g_lit_y); es.lit_n = g_lit_n; es.dream_seen = g_dream_seen; es.vb_set = 1; es.vials_s = g_cur_vials >= 0 ? g_cur_vials : g_start_vials; es.bullets_s = g_cur_bullets >= 0 ? g_cur_bullets : g_start_bullets; es.gift_s[0] = g_gift_taken[0]; es.gift_s[1] = g_gift_taken[1]; es.sick_open = g_sick_open; es.insight = g_insight; es.redo_gas = g_rush ? g_rs[4] : g_gas_redo; es.redo_cb = g_rush ? g_rs[5] : g_cb_redo; es.gb_dead = g_rush ? g_rs[2] : g_gb_dead; es.gh_dead = g_rush ? g_rs[3] : g_gh_dead; es.gh_redo = g_rush ? g_rs[7] : g_gh_redo; es.gb_redo = g_rush ? g_rs[6] : g_gb_redo; es.cb_dead = g_rush ? g_rs[1] : g_cb_dead;      // cb_saved: the Cleric Beast stays dead after quitting
    if (!force && have_last && !memcmp(last_written, mstate, sizeof mstate) && !memcmp(&last_es, &es, sizeof es)) return;
    char sp_[96]; slot_file(sp_, sizeof sp_, "save", "bin", g_slot); FILE *f = fopen(sp_, "wb");
    if (!f) { maplog("save.bin: could not open for writing%s%s", "", ""); return; }
    uint32_t hdr[3] = { 0x31534242u, (uint32_t)sizeof(MapState), MAX_MAPS };
    size_t a = fwrite(hdr, sizeof hdr, 1, f), b = fwrite(mstate, sizeof mstate, 1, f); fwrite(&es, sizeof es, 1, f); fclose(f);
    int dead = 0; for (int i = 0; i < MAX_MAPS; i++) if (mstate[i].used) for (int k = 0; k < MAX_ENEMIES; k++) dead += mstate[i].edead[k];
    { char t[160]; snprintf(t, sizeof t, "save.bin written (%d, %d), %d dead enemies remembered", (int)a, (int)b, dead); maplog("%s%s", t, ""); }
    memcpy(last_written, mstate, sizeof mstate); last_es = es; have_last = 1;
}
static void save_load(void) {
    char sp_[96]; slot_file(sp_, sizeof sp_, "save", "bin", g_slot); FILE *f = fopen(sp_, "rb"); if (!f) { g_intro_new = 1; maplog("save.bin: none found%s%s", "", ""); g_rom_seen = 0; g_gh_beaten = 0; g_shop_unl = 0; g_story = 0; g_moon_seen = 0; { char sq_[96]; slot_file(sq_, sizeof sq_, "story", "txt", g_slot); remove(sq_); slot_file(sq_, sizeof sq_, "storyb", "txt", g_slot); remove(sq_); }      /* (a new hunter starts with no story: an erased hunter's story.txt used to be read back, which opened the travel list's Moonside Lake and Byrgenwerth in a new game) */ amg_dead_set(0); g_amg_rez = 0; { char lq_[96]; slot_file(lq_, sizeof lq_, "ladders", "txt", g_slot); remove(lq_); g_lad_ndone = 0; }      /* (a new hunter starts with every ladder up and every lever unpulled, even if an erased one left its file behind) */ memset(g_istore, 0, sizeof g_istore); for (int i = 0; i < 12; i++) g_wown[i] = i == 3; for (int i = 0; i < 4; i++) g_eq[i] = -1; g_eq_r = 0; g_eq_l = 2; g_start_vials = g_start_bullets = 0; g_gift_taken[0] = g_gift_taken[1] = 0; inv_add("HuntersMarkBold", "HUNTERS MARK", 2, 1); return; }      // hunters_mark_start: one mark in the bag of a new hunter      // starter_kit: a new game has nothing but fists, no vials and no bullets
    uint32_t hdr[3] = { 0, 0, 0 };
    if (fread(hdr, sizeof hdr, 1, f) == 1 && hdr[0] == 0x31534242u && hdr[1] == sizeof(MapState) && hdr[2] == MAX_MAPS && fread(mstate, sizeof mstate, 1, f) == 1) {
        EchoSave es; memset(&es, 0, sizeof es);
        size_t nr = fread(&es, 1, sizeof es, f);
        if (nr >= offsetof(EchoSave, lamp_map)) { g_echoes = es.echoes; g_drop = es.drop; g_drop.map[39] = 0; }
        if (nr >= offsetof(EchoSave, gas_dead) + sizeof(int)) g_gas_dead = es.gas_dead != 0;
        if (nr >= offsetof(EchoSave, eileen_met) + sizeof(int)) g_eileen_met = es.eileen_met != 0;
        if (nr >= offsetof(EchoSave, arena_done) + sizeof(int)) g_arena_done = es.arena_done != 0;
        if (nr >= offsetof(EchoSave, doll_met) + sizeof(int)) { int ok_ = 1; for (int i = 0; i < 5; i++) if (es.stats[i] < 1 || es.stats[i] > 99) ok_ = 0; if (ok_) { memcpy(g_stat, es.stats, sizeof es.stats); g_stat[5] = 10; if (nr >= offsetof(EchoSave, arcane) + sizeof(int) && es.arcane >= 1 && es.arcane <= 99) g_stat[5] = es.arcane; stats_apply(); } g_doll_met = es.doll_met != 0; }      // doll_level
        if (nr >= offsetof(EchoSave, astore) + sizeof es.astore) { memcpy(g_wstore, es.wstore, sizeof es.wstore); memcpy(g_astore, es.astore, sizeof g_astore); }      // storage: what is kept in the Workshop
        g_mhat = 0; g_mhat_own = 0; if (nr >= offsetof(EchoSave, mhat_own) + sizeof(int) && es.mhat >= 0 && es.mhat <= 5) { g_mhat = es.mhat; g_mhat_own = es.mhat_own & 0x1C; if (g_mhat == 1 || g_mhat == 5) g_mhat = 0; }      // messenger_hats
        memset(g_istore, 0, sizeof g_istore); if (nr >= offsetof(EchoSave, istore) + sizeof es.istore) { memcpy(g_istore, es.istore, sizeof g_istore); for (int q_ = 0; q_ < MAX_INV; q_++) { g_istore[q_].key[23] = 0; g_istore[q_].label[27] = 0; if (g_istore[q_].n < 0 || g_istore[q_].n > 99) g_istore[q_].n = 0; } }      // item_store
        if (nr >= offsetof(EchoSave, ng) + sizeof(int) && es.ng >= 0 && es.ng < 100) g_ng = es.ng;      // ngplus
        if (nr >= offsetof(EchoSave, wlv) + sizeof es.wlv) { int ok_ = 1; for (int i = 0; i < 12; i++) if (es.wlv[i] < 0 || es.wlv[i] > 10) ok_ = 0; if (ok_) memcpy(g_wlv, es.wlv, sizeof es.wlv); }      // wpn_upgrade
        if (nr >= offsetof(EchoSave, gil_gone) + sizeof(int)) g_gil_gone = es.gil_gone != 0;
        if (nr >= offsetof(EchoSave, wown) + sizeof es.wown) memcpy(g_wown, es.wown, sizeof es.wown);;      // weapon_shop: an older save keeps the starting kit and whatever it has equipped
        if (nr >= offsetof(EchoSave, wx_lv) + sizeof es.wx_lv) { for (int k_ = 0; k_ < 3; k_++) { g_wstore[12 + k_] = es.wx_store[k_]; g_wown[12 + k_] = es.wx_own[k_]; g_wlv[12 + k_] = es.wx_lv[k_] >= 0 && es.wx_lv[k_] <= 10 ? es.wx_lv[k_] : 0; } }      /* (a save from before the Burial Blade has none of these) */
        if (nr >= offsetof(EchoSave, gh_beaten) + sizeof es.gh_beaten) g_gh_beaten = es.gh_beaten != 0;
        if (nr >= offsetof(EchoSave, shop_unl) + sizeof es.shop_unl) g_shop_unl = es.shop_unl;
        g_hk_hp = g_hk_eh = 0.0f; if (nr >= offsetof(EchoSave, hk_eh) + sizeof es.hk_eh) { g_hk_hp = es.hk_hp >= 0.0f && es.hk_hp <= 1.0f ? es.hk_hp : 0.0f; g_hk_eh = es.hk_eh >= 0.0f && es.hk_eh <= 1.0f ? es.hk_eh : 0.0f; }
        if (nr >= offsetof(EchoSave, moon_seen) + sizeof es.moon_seen) { g_wown[15] = es.ml_own != 0; g_wstore[15] = es.ml_store != 0; g_wlv[15] = es.ml_lv >= 0 && es.ml_lv <= 10 ? es.ml_lv : 0; g_moon_seen = es.moon_seen != 0; } else { g_wown[15] = g_wstore[15] = g_wlv[15] = 0; g_moon_seen = 0; }      /* moonlight_sword */
        if (nr >= offsetof(EchoSave, rom_seen) + sizeof es.rom_seen) g_rom_seen = es.rom_seen != 0; else g_rom_seen = 1;      /* (a save from before this keeps the arena on its list) */
        if (nr >= offsetof(EchoSave, amg_dead) + sizeof es.amg_dead) { amg_dead_set(es.amg_dead != 0); g_amg_rez = 0; }      /* amg_save: the Amygdala's death belongs to the save (it used to be one file shared by every save, so a kill in an old game kept him away in a new one) */;      /* (older saves: the shop also checks g_gh_dead) */
        for (int k = 0; k < 4; k++) if (g_eq[k] >= 0 && g_eq[k] < NWPN) g_wown[g_eq[k]] = 1;
        if (nr >= offsetof(EchoSave, attown) + sizeof es.attown) memcpy(g_att_own, es.attown, sizeof g_att_own);
        if (nr >= offsetof(EchoSave, doll_hi) + sizeof(int)) g_doll_hi = es.doll_hi != 0;
        g_hd_done = nr >= offsetof(EchoSave, hd_done) + sizeof(int) ? es.hd_done != 0 : 1;      // hd_intro: a save from before the intro existed has had it
        if (nr >= offsetof(EchoSave, lit_n) + sizeof(int) && es.lit_n >= 0 && es.lit_n <= 128) { memcpy(g_lit_map, es.litmap, sizeof g_lit_map); memcpy(g_lit_x, es.litx, sizeof g_lit_x); memcpy(g_lit_y, es.lity, sizeof g_lit_y); g_lit_n = es.lit_n; for (int q_ = 0; q_ < g_lit_n; q_++) g_lit_map[q_][31] = 0; }
        else if (g_lamp_set) lamp_light_it(g_lamp_map, g_lamp_x, g_lamp_y);      // lamp_light: a save from before lighting existed: the lantern you rest at counts as lit
        if (nr >= offsetof(EchoSave, gift_s) + sizeof es.gift_s) { g_gift_taken[0] = es.gift_s[0] != 0; g_gift_taken[1] = es.gift_s[1] != 0; if (es.vb_set) { g_start_vials = es.vials_s < 0 ? 0 : (es.vials_s > 20 ? 20 : es.vials_s); g_start_bullets = es.bullets_s < 0 ? 0 : (es.bullets_s > 20 ? 20 : es.bullets_s); } } else { g_gift_taken[0] = g_gift_taken[1] = 1; }      // starter_kit: an older save already has its weapons (no free gifts) and full vials
        if (nr >= offsetof(EchoSave, sick_open) + sizeof(int)) g_sick_open = es.sick_open != 0;
        if (nr >= offsetof(EchoSave, redo_cb) + sizeof(int)) { g_gas_redo = es.redo_gas != 0; g_cb_redo = es.redo_cb != 0; }
        if (nr >= offsetof(EchoSave, gb_dead) + sizeof(int)) g_gb_dead = es.gb_dead != 0;      // gilbert_boss
        if (nr >= offsetof(EchoSave, gh_dead) + sizeof(int)) g_gh_dead = es.gh_dead != 0;      // gehrman_boss
        if (nr >= offsetof(EchoSave, gh_redo) + sizeof(int)) g_gh_redo = es.gh_redo != 0;
        if (nr >= offsetof(EchoSave, gb_redo) + sizeof(int)) g_gb_redo = es.gb_redo != 0;
        if (nr >= offsetof(EchoSave, cb_dead) + sizeof(int)) g_cb_dead = es.cb_dead != 0;      // cb_saved
        if (nr >= offsetof(EchoSave, insight) + sizeof(int)) g_insight = es.insight > 0 ? es.insight : 0; else g_insight = (g_gas_dead ? 3 : 0) + g_lit_n;      // insight: an older save gets what it has earned so far
        g_dream_seen = nr >= offsetof(EchoSave, dream_seen) + sizeof(int) ? es.dream_seen != 0 : 1;      // lamp_gone: an older save has been to the Dream
        for (int sl_ = 0; sl_ < 2; sl_++) if (g_att[sl_] >= 0 && g_att[sl_] < 10) g_att_own[sl_][g_att[sl_]] = 1;      // attire_shop: what you wear is yours
        if (file_exists_("ux0:data/bbpsx/allweapons.txt")) for (int sl_ = 0; sl_ < 2; sl_++) for (int k_ = 0; k_ < 10; k_++) g_att_own[sl_][k_] = 1;
        if (file_exists_("ux0:data/bbpsx/allweapons.txt")) for (int i = 0; i < NWPN; i++) if (i != 12 && i != 13 && i != 16) g_wown[i] = 1;      // weapon_shop: testing switch
        if (nr >= offsetof(EchoSave, eil_state) + sizeof(int)) g_eil_state = es.eil_state >= 0 && es.eil_state <= 3 ? es.eil_state : 0;
        if (nr >= offsetof(EchoSave, eq_set) + sizeof(int) && es.eq_set) { for (int i = 0; i < 4; i++) g_eq[i] = es.eq[i] >= -1 && es.eq[i] < NWPN && (es.eq[i] < 0 || WPN[es.eq[i]].hand == (i >= 2)) && es.eq[i] != 3 ? es.eq[i] : -1; g_eq_r = es.eq_r == 1 ? 1 : 0; g_eq_l = es.eq_l == 3 ? 3 : 2; wpn_fix_active(); }
        if (nr >= offsetof(EchoSave, att_set) + sizeof(int) && es.att_set) { g_att[0] = es.att[0] >= 0 && es.att[0] < 10 ? es.att[0] : 0; g_att[1] = es.att[1] >= 0 && es.att[1] < 8 ? es.att[1] : 0; }
        if (nr >= offsetof(EchoSave, quick) + sizeof es.quick + sizeof(int)) { memcpy(g_quick, es.quick, sizeof g_quick); for (int i = 0; i < 6; i++) g_quick[i][23] = 0; g_quick_sel = es.quick_sel >= 0 && es.quick_sel < 6 ? es.quick_sel : 0; g_quick_ready = 1; }
        if (nr >= offsetof(EchoSave, quick)) { memcpy(g_inv, es.inv, sizeof g_inv); for (int i = 0; i < MAX_INV; i++) { g_inv[i].key[23] = 0; g_inv[i].label[27] = 0; } }
        if (nr >= offsetof(EchoSave, gas_dead) && es.lamp_set) { es.lamp_map[39] = 0; snprintf(g_lamp_map, sizeof g_lamp_map, "%s", es.lamp_map); g_lamp_x = es.lx; g_lamp_y = es.ly; g_lamp_z = es.lz; g_lamp_set = 1; }
        memcpy(last_written, mstate, sizeof mstate); last_es = es; have_last = 1; maplog("save.bin: loaded%s%s", "", "");
    } else { memset(mstate, 0, sizeof mstate); maplog("save.bin: wrong layout, ignored%s%s", "", ""); }       // an older / different save layout: start fresh
    fclose(f);
}
static char g_lp_map[40]; static float g_lp_x, g_lp_y, g_lp_z, g_lp_yaw; static int g_lp_set = 0;      // lastpos: where you were when the game last ran (lastpos.txt)
static void lastpos_load(void) {
    char lp_[96]; slot_file(lp_, sizeof lp_, "lastpos", "txt", g_slot); FILE *f = fopen(lp_, "r"); if (!f) return;
    char m[40]; float x, y, z, w;
    if (fscanf(f, "%39s %f %f %f %f", m, &x, &y, &z, &w) == 5 && strcasecmp(m, "mainmenu") && strcasecmp(m, "ps1intro")) {
        char p1[160]; snprintf(p1, sizeof p1, "ux0:data/bbpsx/level_%s.bin", m);
        if (!strcasecmp(m, "gascoignearena") && file_exists_("ux0:data/bbpsx/level_huntersdream.bin")) { snprintf(start_map, sizeof start_map, "huntersdream"); g_lp_set = 0; }      // dream_start: leaving the game in the Gascoigne arena puts you back in the Hunter's Dream (not straight into the intro)
        else if (file_exists_(p1)) { snprintf(g_lp_map, sizeof g_lp_map, "%s", m); g_lp_x = x; g_lp_y = y; g_lp_z = z; g_lp_yaw = w; g_lp_set = 1; snprintf(start_map, sizeof start_map, "%s", m); }
    }
    fclose(f);
}
static void lastpos_write(const char *m, float x, float y, float z, float w) {
    static char lm[40] = ""; static float lx = 1e9f, ly = 1e9f;
    if (!m[0] || (!strcmp(lm, m) && fabsf(x - lx) + fabsf(y - ly) < 0.5f)) return;      // only when the map changed or you moved
    char lp_[96]; slot_file(lp_, sizeof lp_, "lastpos", "txt", g_slot); FILE *f = fopen(lp_, "w"); if (!f) return;
    fprintf(f, "%s %.3f %.3f %.3f %.4f\n", m, x, y, z, w); fclose(f);
    snprintf(lm, sizeof lm, "%s", m); lx = x; ly = y;
}
