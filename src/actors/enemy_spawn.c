// actors/enemy_spawn.c: enemy slots, Rom's models, extra creatures
static void enemy_build(int i) {      // enemy_build: fills slot i (type and home already set) from its prototype and gives it its own pose buffers
        Enemy tmp = PROTO[ENS[i].var ? 17 : proto_of(ENS[i].type)]; if (ENS[i].type == 4 && gh_map()) tmp.hp_max = GH_HP; if (ENS[i].type == 4 && gb_map()) { tmp.hp_max = GB_HP; tmp.cz = 1.3f; tmp.bod = 1.0f; tmp.hrad = 0.7f; tmp.zhi = 2.2f; } if (ENS[i].type == 4 && cb_map()) { tmp.hp_max = CB_HP; tmp.cz = 1.8f; tmp.bod = 1.4f; tmp.hrad = 1.0f; tmp.zhi = 3.2f; } tmp.hx = ENS[i].hx; tmp.hy = ENS[i].hy; tmp.hz = ENS[i].hz; tmp.hyaw = ENS[i].hyaw; tmp.fixed = ENS[i].fixed; tmp.corpse = ENS[i].corpse; tmp.dl_mode = ENS[i].dl_mode;
        if (tmp.type == 23) tmp.ch.show_pistol = tmp.dl_mode == 0;      // messenger_npc: only the note messengers hold a note
        ENS[i] = tmp;                                    // copies share geometry, textures and animations; pose buffers are their own
        Char *c = &ENS[i].ch; size_t per = (size_t)(c->nB + c->nAt) * 12;
        c->skinned = malloc((size_t)c->nV * 5 * sizeof(float)); memcpy(c->skinned, c->rest, (size_t)c->nV * 5 * sizeof(float));
        c->pose = malloc(per * sizeof(float)); c->tmp = malloc(per * sizeof(float));
    }
/* ---- rom_fight: Rom and her children are only in memory while you are at her lake (the Hunter's Dream has no room to spare for them) */
static void char_unload(Char *c) {
    if (c->tex && c->nT) glDeleteTextures(c->nT, c->tex);
    if (c->anim) for (uint32_t i = 0; i < c->nA; i++) free(c->anim[i].m);
    if (c->wanim) for (uint32_t i = 0; i < c->nWA; i++) free(c->wanim[i].m);
    free(c->tex); free(c->sec); free(c->rest); free(c->vb); free(c->idx); free(c->anim); free(c->wanim); free(c->skinned); free(c->pose); free(c->tmp); free(c->lmb); free(c->lmf);
    memset(c, 0, sizeof *c);
}
static void rom_assets(void) {
    Enemy *se_ = ECUR; Char *sc_ = CUR;
    if (rl_map()) {
        if (!g_rom_have) { CUR = &ROMC; g_rom_have = load_hunter("ux0:data/bbpsx/rom.bin"); maplog("boss: rom.bin %s%s", g_rom_have ? "ok (Rom's lake)" : "missing", ""); }
        if (!g_spd_have && !en_have[13]) {
            ECUR = &PROTO[proto_of(13)]; CUR = &ENEMY;
            if (load_hunter("ux0:data/bbpsx/romchild.bin")) {
                enemy_init_anims(13);
                if (EN.a_idle >= 0 || EN.a_run >= 0) { g_spd_have = 1; EN.hp_max = 80.0f; EN.aggro = 12.0f; EN.reach = 2.0f; EN.dmg = 16.0f; EN.bod = 0.8f; EN.hrad = 0.7f; EN.stop = 1.2f; EN.atk_rate = 1.1f; }
                else { char_unload(&ENEMY); }
            }
            maplog("creature: romchild.bin %s%s", g_spd_have ? "ok (Rom's children)" : "missing", "");
        }
    } else {
        if (g_rom_have) { char_unload(&ROMC); g_rom_have = 0; }
        if (g_spd_have) { char_unload(&PROTO[proto_of(13)].ch); g_spd_have = 0; }
    }
    /* lazy_boss: the Amygdala (amyg.bin, amyg2.bin) lives in memory only in the Byrgenwerth arena, the Moon Presence (moonp1.bin, moonp2.bin) only in his water arena; the Hunter's Dream and every other map keep that memory free */
    if (!strcasecmp(cur_map, "romarena")) {
        if (!g_amg_have) { CUR = &AMGC; g_anim_half = 1; g_amg_have = load_hunter("ux0:data/bbpsx/amyg.bin"); CUR = &AMGC2; g_amg2_have = g_amg_have && load_hunter("ux0:data/bbpsx/amyg2.bin"); g_anim_half = 0; maplog("boss: amyg.bin %s%s", g_amg_have ? "ok (loaded for this arena)" : "missing", ""); }
    } else {
        if (g_amg2_have) { char_unload(&AMGC2); g_amg2_have = 0; }
        if (g_amg_have) { char_unload(&AMGC); g_amg_have = 0; }
    }
    if (moon_map()) {
        if (!g_moon_have) { CUR = &MOONC[0]; g_anim_half = 1; g_moon_have = load_hunter("ux0:data/bbpsx/moonp1.bin"); CUR = &MOONC[1]; if (g_moon_have && !load_hunter("ux0:data/bbpsx/moonp2.bin")) { MOONC[1] = MOONC[0]; g_moon_alias = 1; } else g_moon_alias = 0; g_anim_half = 0; maplog("boss: moonp1.bin %s%s", g_moon_have ? "ok (loaded for this arena)" : "missing", ""); }
    } else if (g_moon_have) { if (!g_moon_alias) char_unload(&MOONC[1]); else memset(&MOONC[1], 0, sizeof MOONC[1]); char_unload(&MOONC[0]); g_moon_have = 0; g_moon_alias = 0; }
    ECUR = se_; CUR = sc_;
}
static uint8_t g_xslot[MAX_ENEMIES];      /* hard_extras: 1 = a lone wolf / troll set out beside a group (notices you from further away), 2 = a torch bearer beside a lone troll */
static uint32_t hx_rng(uint32_t *s_) { *s_ = *s_ * 1664525u + 1013904223u; return *s_ >> 8; }
static int hx_ord(int t) { return t == 5 || t == 6 || t == 7 || (t >= 8 && t <= 16); }
static int hx_live(int j) { return hx_ord(ENS[j].type) && !ENS[j].fixed && !ENS[j].corpse; }
static int hx_free(float x, float y, float z, float mind) { for (int j = 0; j < n_en; j++) if (hx_ord(ENS[j].type) || ENS[j].type == 4) { float dx = ENS[j].hx - x, dy = ENS[j].hy - y; if (dx * dx + dy * dy < mind * mind) return 0; } (void)z; return 1; }
static int hx_place(int type, float cx, float cy, float cz, float r0, float r1, uint32_t *rg, int slotk) {      /* one extra creature at a floor spot r0..r1 m from (cx, cy), in the open (no wall between), not on top of anyone */
    if (n_en >= MAX_ENEMIES - 2 || !en_have[type]) return 0;
    for (int tr = 0; tr < 12; tr++) {
        float an = (float)(hx_rng(rg) % 6283u) * 0.001f, rr = r0 + (float)(hx_rng(rg) % 1000u) * 0.001f * (r1 - r0), fz;
        float x = cx + rr * cosf(an), y = cy + rr * sinf(an);
        if (!cw_floor(&world, x, y, cz + 1.0f, &fz) || fabsf(fz - cz) > 1.2f) continue;
        float o[3] = { cx, cy, cz + 1.2f }, d[3] = { cosf(an), sinf(an), 0.0f }, th;
        if (cw_raycast(&world, o, d, rr, &th)) continue;
        if (!hx_free(x, y, fz, 3.0f)) continue;
        ENS[n_en].var = 0; ENS[n_en].type = type; ENS[n_en].hx = x; ENS[n_en].hy = y; ENS[n_en].hz = fz; ENS[n_en].hyaw = an + 3.14159265f; g_xslot[n_en] = (uint8_t)slotk; n_en++; return 1;
    }
    return 0;
}
static void hard_extras(void) {      /* hard_extras: the blood moon puts more creatures on the map. Rules: ordinary creatures only (no bosses, NPCs, sick rooms or the Dream); never in a spot that already holds five or more; the total never passes the slot limit. A group of two or more gets a lone wolf or troll standing off to one side with a longer notice distance, so it reaches you first and you can fight it alone if you do not rush in; a troll standing alone gets a torch bearer beside it. Placement is seeded by the map name, so it is the same every visit, and extras are only ever added after every other creature, so saved kills keep their slots. */
    memset(g_xslot, 0, sizeof g_xslot);
    int tier = hard_tier(); if (!tier) return;
    if (!strcasecmp(cur_map, "huntersdream") || strstr(cur_map, "sickroom") || rom_map() || cb_map() || gb_map() || !strcasecmp(cur_map, "gascoignearena") || !strcasecmp(cur_map, "drydock")) return;
    for (int i = 0; i < n_en; i++) if (ENS[i].type == 4 || ENS[i].type == 19 || ENS[i].type == 20 || ENS[i].type == 21 || ENS[i].type == 22 || ENS[i].type == 23 || ENS[i].type == 25) return;
    uint32_t rg = 2166136261u; for (const char *c_ = cur_map; *c_; c_++) rg = (rg ^ (uint32_t)(unsigned char)*c_) * 16777619u; rg += (uint32_t)g_ng * 7919u;
    int n0 = n_en, grp[MAX_ENEMIES], ng_ = 0; float gcx[MAX_ENEMIES], gcy[MAX_ENEMIES], gcz[MAX_ENEMIES]; int gsz[MAX_ENEMIES]; uint8_t seen[MAX_ENEMIES]; memset(seen, 0, sizeof seen); (void)grp;
    for (int i = 0; i < n0; i++) {
        if (seen[i] || !hx_live(i)) continue;
        int m = 0; float sx = 0, sy = 0, sz = 0;
        for (int j = 0; j < n0; j++) if (hx_live(j)) { float dx = ENS[j].hx - ENS[i].hx, dy = ENS[j].hy - ENS[i].hy; if (dx * dx + dy * dy < 12.0f * 12.0f && fabsf(ENS[j].hz - ENS[i].hz) < 4.0f) { seen[j] = 1; m++; sx += ENS[j].hx; sy += ENS[j].hy; sz += ENS[j].hz; } }
        if (m < 1) continue;
        gcx[ng_] = sx / m; gcy[ng_] = sy / m; gcz[ng_] = sz / m; gsz[ng_] = m; grp[ng_] = i; ng_++;
    }
    int ntroll_ok = en_have[7], nwolf_ok = en_have[5], added = 0;
    int cap_ = !strcasecmp(cur_map, "rabiddogalley") ? 1 : 99;      /* Rabid Dog Alley: one extra creature only, in every tier and cycle */
    for (int pass = 1; pass <= 2; pass++) {      /* pass 1 = tier 1 (and every cycle), pass 2 only from the last hour on, or from the third cycle: slot order of pass 1 never changes */
        if (pass == 2 && !(tier >= 2 || g_ng >= 2)) break;
        for (int k = 0; k < ng_; k++) {
            if (n_en >= MAX_ENEMIES - 2 || added >= cap_) break;
            int crowd = 0; for (int j = 0; j < n_en; j++) if (hx_ord(ENS[j].type)) { float dx = ENS[j].hx - gcx[k], dy = ENS[j].hy - gcy[k]; if (dx * dx + dy * dy < 14.0f * 14.0f) crowd++; }
            if (crowd >= 5) continue;      /* already too many in this room */
            int pick_troll = ntroll_ok && (!nwolf_ok || (hx_rng(&rg) & 1));
            if (gsz[k] >= 2) {
                int t_ = pick_troll ? 7 : (nwolf_ok ? 5 : 0); if (!t_) continue;
                if (hx_place(t_, gcx[k], gcy[k], gcz[k], 9.0f, 14.0f, &rg, 1)) added++;
            } else if (pass == 1) {
                int ti_ = grp[k];
                if (ENS[ti_].type == 7 && en_have[8] && hx_place(8, ENS[ti_].hx, ENS[ti_].hy, ENS[ti_].hz, 2.5f, 3.5f, &rg, 2)) added++;
            }
        }
    }
    if (added) { char t_[96]; snprintf(t_, sizeof t_, "hard tier %d (cycle %d): %d extra creatures, %d on the map", tier, g_ng + 1, added, n_en); maplog("%s%s", t_, ""); }
}
