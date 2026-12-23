// world/doors.c: lantern menu list, opening doors, per-map tuning
static int fight_lamp_off(void) { return g_eil_state == 1; }      /* fight_lamp: the Tomb of Oedon lantern is dead while Henryk and Eileen fight there (any ending, Eileen killed or friendly again, turns it back on) */
static void lamp_off_pop(void) { g_lampoff_t = 2.6f; snd_play(S_UIBAD, 0.8f); maplog("lantern: not functional (fight)%s%s", "", ""); }
static void wm_build(void) {      // read the lantern list out of every linked map's interact file
    g_wm_n = 0;
    if (g_lit_n == 0) {      // no lantern lit yet (a Hunter's Mark used at the very start): the clinic sickroom's lantern counts as lit, so the tombstone has a way out
        char q1[160]; snprintf(q1, sizeof q1, "ux0:data/bbpsx/interact_ic_firstfloorsickroom.bin"); FILE *f0 = fopen(q1, "rb"); if (!f0) f0 = fopen("app0:interact_ic_firstfloorsickroom.bin", "rb");
        if (f0) { fseek(f0, 0, SEEK_END); long sz0 = ftell(f0); fseek(f0, 0, SEEK_SET); uint8_t *d0 = malloc(sz0 > 0 ? sz0 : 1);
            if (d0 && fread(d0, 1, sz0, f0) == (size_t)sz0) { for (long k = 0; k + 20 <= sz0; k++) if (d0[k] == 'L' && d0[k+1] == 'M' && d0[k+2] == 'P' && d0[k+3] == '1') { uint32_t n0; memcpy(&n0, d0 + k + 4, 4); if (n0 > 0) { float lx0, ly0; memcpy(&lx0, d0 + k + 8, 4); memcpy(&ly0, d0 + k + 12, 4); lamp_light_it("ic_firstfloorsickroom", lx0, ly0); maplog("tombstone: lit the sickroom lantern%s", "", ""); } break; } }
            free(d0); fclose(f0); }
    }
    for (int i = 0; i < nMaps && g_wm_n < 158; i++) {
        if (!strcasecmp(maps_[i], "huntersdream")) continue;      // (debug: every map is listed, lanterns first, then its spawn point)
        if (!strcasecmp(maps_[i], "romlake") && !((g_story & 2) || file_exists_("ux0:data/bbpsx/rom_now.txt"))) continue;      /* (Moonside Lake is not on the list until the chapel note is read) */
        if (!strcasecmp(maps_[i], "moonarena") && !file_exists_("ux0:data/bbpsx/moon_lantern.txt")) continue;      /* (the Moon Presence's water is off the list unless moon_lantern.txt is on the card: this was only checked for the extra entry, not for the lantern list) */
        if (!strcasecmp(maps_[i], "romarena") && !ROM_LISTED) continue;      /* (nor is Byrgenwerth until the other sickroom's note is read) */
        static int al_ = -1; if (al_ < 0) al_ = file_exists_("ux0:data/bbpsx/alllamps.txt") ? 1 : 0;      // alllamps.txt = the old debug list (every map and lantern)
        int had_ = 0;
        char p1[160], p2[160]; snprintf(p1, sizeof p1, "ux0:data/bbpsx/interact_%s.bin", maps_[i]); snprintf(p2, sizeof p2, "app0:interact_%s.bin", maps_[i]);
        FILE *f = fopen(p1, "rb"); if (!f) f = fopen(p2, "rb");
        if (!f && !al_) continue;
        if (!f) { char l1_[160]; snprintf(l1_, sizeof l1_, "ux0:data/bbpsx/level_%s.bin", maps_[i]); if (file_exists_(l1_) && g_wm_n < 160) { WmEnt *E = &g_wm[g_wm_n++]; memset(E, 0, sizeof *E); snprintf(E->map, sizeof E->map, "%s", maps_[i]); } continue; }
        fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
        uint8_t *d = malloc(sz); if (!d || fread(d, 1, sz, f) != (size_t)sz) { fclose(f); free(d); continue; } fclose(f);
        long q = -1; for (long k = 0; k + 8 <= sz; k++) if (d[k] == 'L' && d[k+1] == 'M' && d[k+2] == 'P' && d[k+3] == '1') { q = k; break; }
        if (q >= 0) {
            uint32_t n; memcpy(&n, d + q + 4, 4); q += 8;
            for (uint32_t k = 0; k < n && q + 12 <= sz && g_wm_n < 158; k++, q += 12) {
                { float lx_, ly_; memcpy(&lx_, d + q, 4); memcpy(&ly_, d + q + 4, 4); if (!al_ && !lamp_lit_at(maps_[i], lx_, ly_)) continue; if ((g_gas_redo && !strcasecmp(maps_[i], "gascoignearena")) || (g_cb_redo && !strcasecmp(maps_[i], "clericbeastarena"))) continue; }      // lamp_light: only lit lanterns (rematch_lamp: not while the boss there is back)
                WmEnt *E = &g_wm[g_wm_n++]; snprintf(E->map, sizeof E->map, "%s", maps_[i]); memcpy(&E->x, d + q, 4); memcpy(&E->y, d + q + 4, 4); memcpy(&E->z, d + q + 8, 4); E->n = (int)k + 1; had_++;
            }
        }
        free(d);
        if (al_ && g_wm_n < 160) { WmEnt *E = &g_wm[g_wm_n++]; memset(E, 0, sizeof *E); snprintf(E->map, sizeof E->map, "%s", maps_[i]); }      // n = 0: the map's spawn point
    }
    { int have_ = 0; for (int k = 0; k < g_wm_n; k++) if (!strcasecmp(g_wm[k].map, "romarena")) have_ = 1;      // rom_arena: always offered when its level file is there (the spawn point, next to its lantern), even if the lantern list could not be read
      if (!have_ && ROM_LISTED && g_wm_n < 160 && file_exists_("ux0:data/bbpsx/level_romarena.bin")) { WmEnt *E = &g_wm[g_wm_n++]; memset(E, 0, sizeof *E); snprintf(E->map, sizeof E->map, "romarena"); } }
    { int hr_ = 0; for (int k = 0; k < g_wm_n; k++) if (!strcasecmp(g_wm[k].map, "romlake")) hr_ = 1;      /* rom_fight: offered whenever its level file is on the card */
      if (!hr_ && g_wm_n < 160 && file_exists_("ux0:data/bbpsx/level_romlake.bin") && ((g_story & 2) || file_exists_("ux0:data/bbpsx/rom_now.txt"))) { WmEnt *E = &g_wm[g_wm_n++]; memset(E, 0, sizeof *E); snprintf(E->map, sizeof E->map, "romlake"); } }
    { int hm_ = 0; for (int k = 0; k < g_wm_n; k++) if (!strcasecmp(g_wm[k].map, "moonarena")) hm_ = 1;      /* moon_arena: offered once you have stood before the Moon Presence (or with moon_now.txt on the card, for testing) */
      if (!hm_ && g_wm_n < 160 && file_exists_("ux0:data/bbpsx/level_moonarena.bin") && file_exists_("ux0:data/bbpsx/moon_lantern.txt")) { WmEnt *E = &g_wm[g_wm_n++]; memset(E, 0, sizeof *E); snprintf(E->map, sizeof E->map, "moonarena"); } }
    if (!ROM_LISTED) { int w_ = 0; for (int k = 0; k < g_wm_n; k++) if (strcasecmp(g_wm[k].map, "romarena")) g_wm[w_++] = g_wm[k]; g_wm_n = w_; }      /* rom_seen: the Byrgenwerth arena is on the travel list only after the Amygdala has taken you there once, or you have read the other sickroom's note (in a new game it is not) */
    if (g_wm_n == 0) { const char *fb_ = file_exists_("ux0:data/bbpsx/level_ic_firstfloorsickroom.bin") ? "ic_firstfloorsickroom" : start_map; WmEnt *E = &g_wm[g_wm_n++]; memset(E, 0, sizeof *E); snprintf(E->map, sizeof E->map, "%s", fb_); }      // no lantern lit at all: the way back is the start
    { char t[40]; snprintf(t, sizeof t, "%d", g_wm_n); maplog("tombstone menu: %s lanterns%s", t, ""); }
}
static int lamp_stand(float *x, float *y, float *z) {       // a spot next to the lantern (towards the map's spawn point if it can), on the floor
    float a0 = atan2f(spawnY - g_lamp_y, spawnX - g_lamp_x);
    for (int k = 0; k < 8; k++) {
        float a = a0 + k * 0.785398f, cx = g_lamp_x + cosf(a) * 0.9f, cy = g_lamp_y + sinf(a) * 0.9f, gz;
        if (cw_floor(&world, cx, cy, g_lamp_z + 0.6f, &gz) && fabsf(gz - g_lamp_z) < 0.5f) { *x = cx; *y = cy; *z = gz; return 1; }
    }
    *x = g_lamp_x; *y = g_lamp_y; *z = g_lamp_z; return 0;
}
// The lock rules of the game's own door Blueprint (E_WhichDoorState): 0 open, 1 unlocked, 2 locked (needs its key), 3 locked from inside, 4 locked from outside, 5 locked by a device.
// 3 / 4 are the one-way doors: "Does not open from this side". "Inside" is the back of the door (the side opposite its forward arrow). free_doors.txt on the Vita switches all of this off.
static int g_cw_door = -1;      /* cw_door: the chapel door that leads to the courtyard (-1 = none) */
static int g_doors_free = -1;
static int chapel_gate_door(const Door *D);
static int chapel_ok_(void);      /* the gate at the top of the Gascoigne arena's stairs (the one that leads to the Oedon Chapel): found by its position OR as the door standing in front of the loader that goes to the chapel */
static int door_try(Door *D, float px, float py) {
    if (g_doors_free < 0) g_doors_free = file_exists_("ux0:data/bbpsx/free_doors.txt") ? 1 : 0;
    if (!strcasecmp(cur_map, "ic_firstfloorsickroom") && fabsf(D->cx + 25.93f) < 1.0f && fabsf(D->cy - 0.84f) < 1.0f) { if (D->st != 0 && D->st != 1) D->st = 1; return 1; }      /* sickroom_exit: the back door is the way out of the starting room, in every game and every new game plus: nothing can lock it */
    if (!g_doors_free && !strcasecmp(cur_map, "ic_firstfloorsickroom") && fabsf(D->cx + 25.93f) < 1.0f && fabsf(D->cy + 18.66f) < 1.0f) {      /* sick2_door: the starting sickroom's other door (the locked one, y -18.7) opens only once Rom is dead (rom_now.txt on the card: for testing); the back door is the ordinary way out and always opens */
        if (!(g_story & 4) && !file_exists_("ux0:data/bbpsx/rom_now.txt")) { say("LOCKED"); snd_play(S_UIBAD, 0.8f); { char dl_[140]; snprintf(dl_, sizeof dl_, "door refused: %s at %.1f %.1f, state %d, key '%s'", cur_map, D->cx, D->cy, D->st, D->key); maplog("%s%s", dl_, ""); } return 0; }
        if (D->st != 0 && D->st != 1) { D->st = 1; say("UNLOCKED"); snd_play(S_SWITCH, 0.9f); }
        return 1;
    }
    if (!g_doors_free && chapel_gate_door(D)) {      /* chapel_gate: the gate at the top of the arena stairs (add_arena_gate.sh) opens only for the Lost Hunter Badge, which Gilbert's death gives */
        if (!chapel_ok_()) { say("LOCKED BY LOST HUNTER BADGE"); snd_play(S_UIBAD, 0.8f); { char dl_[140]; snprintf(dl_, sizeof dl_, "door refused: %s at %.1f %.1f, state %d, key '%s'", cur_map, D->cx, D->cy, D->st, D->key); maplog("%s%s", dl_, ""); } return 0; }
        if (D->st != 0 && D->st != 1) { D->st = 1; say("UNLOCKED"); snd_play(S_SWITCH, 0.9f); }
        if (!(g_story & 16)) { g_story |= 16; story_save(); }      /* chapel_gate_open: from now on it stands open */
        return 1;
    }
    if (!strcasecmp(cur_map, "oedonchapel") && g_cw_door >= 0 && D == &doors_[g_cw_door]) { if (D->st != 0 && D->st != 1) D->st = 1; return 1; }      /* cw_door: the far door opens onto the courtyard */
    if (!g_doors_free && !strcasecmp(cur_map, "oedonchapel")) { D->st = 2; say("LOCKED"); snd_play(S_UIBAD, 0.8f); return 0; }      /* chapel_doors: none of the chapel's doors can be opened */
    if (!g_doors_free && !strcasecmp(cur_map, "huntersdream") && D->st >= 2 && D->st != 255) {      // gehrman_boss: the Dream's one locked door (the garden gate) opens once Gilbert is dead
        if (!g_gb_dead) { say("LOCKED"); snd_play(S_UIBAD, 0.8f); { char dl_[140]; snprintf(dl_, sizeof dl_, "door refused: %s at %.1f %.1f, state %d, key '%s'", cur_map, D->cx, D->cy, D->st, D->key); maplog("%s%s", dl_, ""); } return 0; }
        if (D->st != 0 && D->st != 1) { D->st = 1; say("UNLOCKED"); snd_play(S_SWITCH, 0.9f); }
        return 1;
    }
    if (!g_doors_free && !strcasecmp(cur_map, "gilbert") && D->st != 255 && (D->st == 2 || (D->key[0] && !strcasecmp(D->key, "GilbsKey1stFlr")))) {      // gil_gate: the estate's wooden doors open only once Father Gascoigne is dead AND Gilbert has given you his key
        if (!g_gas_dead) { say("LOCKED"); snd_play(S_UIBAD, 0.8f); { char dl_[140]; snprintf(dl_, sizeof dl_, "door refused: %s at %.1f %.1f, state %d, key '%s'", cur_map, D->cx, D->cy, D->st, D->key); maplog("%s%s", dl_, ""); } return 0; }
        if (!inv_have("GilbsKey1stFlr")) { say("LOCKED BY GILBS KEY 1ST FLR"); snd_play(S_UIBAD, 0.8f); { char dl_[140]; snprintf(dl_, sizeof dl_, "door refused: %s at %.1f %.1f, state %d, key '%s'", cur_map, D->cx, D->cy, D->st, D->key); maplog("%s%s", dl_, ""); } return 0; }
        if (D->st != 0 && D->st != 1) { D->st = 1; say("UNLOCKED"); snd_play(S_SWITCH, 0.9f); }
        g_gil_gone = 1; return 1;
    }
    if (g_doors_free || D->st == 255 || D->st <= 1) return 1;
    float side = (px - D->cx) * D->afx + (py - D->cy) * D->afy;               // > 0: in front of the door (outside), < 0: behind it (inside)
    switch (D->st) {
    case 3: if (side < 0.0f) { say("DOES NOT OPEN FROM THIS SIDE"); snd_play(S_UIBAD, 0.8f); { char dl_[140]; snprintf(dl_, sizeof dl_, "door refused: %s at %.1f %.1f, state %d, key '%s'", cur_map, D->cx, D->cy, D->st, D->key); maplog("%s%s", dl_, ""); } return 0; } return 1;
    case 4: if (side >= 0.0f) { say("DOES NOT OPEN FROM THIS SIDE"); snd_play(S_UIBAD, 0.8f); { char dl_[140]; snprintf(dl_, sizeof dl_, "door refused: %s at %.1f %.1f, state %d, key '%s'", cur_map, D->cx, D->cy, D->st, D->key); maplog("%s%s", dl_, ""); } return 0; } return 1;
    case 2:
        if (g_gas_dead && !strcasecmp(cur_map, "gilbert") && fabsf(D->cx + 36.35f) < 1.5f && fabsf(D->cy - 65.5f) < 1.5f) { D->st = 1; say("UNLOCKED"); snd_play(S_SWITCH, 0.9f); return 1; }      // gas_door: the lamp-level double doors into the estate open once Father Gascoigne is dead
        if (D->key[0] && inv_have(D->key)) { D->st = 1; say("UNLOCKED"); snd_play(S_SWITCH, 0.9f); return 1; }
        if (D->key[0]) { char t[72]; snprintf(t, sizeof t, "LOCKED BY %s", D->keyname[0] ? D->keyname : D->key); say(t); } else say("LOCKED");
        snd_play(S_UIBAD, 0.8f); { char dl_[140]; snprintf(dl_, sizeof dl_, "door refused: %s at %.1f %.1f, state %d, key '%s'", cur_map, D->cx, D->cy, D->st, D->key); maplog("%s%s", dl_, ""); } return 0;
    case 5: say("LOCKED BY DEVICE"); snd_play(S_UIBAD, 0.8f); { char dl_[140]; snprintf(dl_, sizeof dl_, "door refused: %s at %.1f %.1f, state %d, key '%s'", cur_map, D->cx, D->cy, D->st, D->key); maplog("%s%s", dl_, ""); } return 0;
    }
    return 1;
}
static const struct { const char *map; float x, y, z; } DOOR_SHUT[] = { { "streets1", 18.4f, 47.2f, 17.1f }, { "streets1", 0.1f, 6.3f, 7.4f }, { "firstfloorsickroom", 41.7f, 38.6f, 9.2f } };      // doors_shut: doors the game places open that start closed here (spots where the Hunter stood next to them)
static void doors_start_open(void) {                  // doors the designers placed already open (LockedState = Open)
    if (!strcasecmp(cur_map, "gilbert")) for (int i = 0; i < nDoors; i++) { char t_[140]; snprintf(t_, sizeof t_, "gilbert door %d at %.1f %.1f %.1f st %d key '%s' dbl %d", i, doors_[i].cx, doors_[i].cy, doors_[i].zc, doors_[i].st, doors_[i].key, doors_[i].dbl); maplog("%s%s", t_, ""); }
    for (int i = 0; i < nDoors; i++) {
        Door *D = &doors_[i];
        if (!strcasecmp(cur_map, "oedonchapel") && !g_doors_free) { if (D->open) door_close(D); D->st = 2; continue; }      /* chapel_doors: every door in the Oedon Chapel stands shut and locked */
        if (!strcasecmp(cur_map, "cw_courtyard") && D->st == 255) D->st = 0;      /* cw_door_open: the courtyard's chapel doors (no state of their own) stand open whenever you arrive */
        if (D->st != 0 || D->open) continue;
        { int keep_ = 0; for (size_t q = 0; q < sizeof DOOR_SHUT / sizeof DOOR_SHUT[0]; q++) if (!strcasecmp(cur_map, DOOR_SHUT[q].map) && hypotf(D->cx - DOOR_SHUT[q].x, D->cy - DOOR_SHUT[q].y) < 5.0f && fabsf(D->zc - DOOR_SHUT[q].z) < 4.0f) keep_ = 1;
          if (keep_) { D->st = 1; { char t_[100]; snprintf(t_, sizeof t_, "door %d kept shut (%.1f %.1f %.1f)", i, D->cx, D->cy, D->zc); maplog("%s%s", t_, ""); } continue; } }      // doors_shut
        for (int k = 0; k < D->nl; k++) { DoorLeaf *l = &D->lf[k]; l->sgn = (l->ux * D->fy - l->uy * D->fx) > 0.0f ? 1.0f : -1.0f; }
        D->open = 1; D->st = 1; door_set(D, 1.0f); door_nocollide(D);
    }
}
// doors that don't belong (can't be used / stand in the wrong place): leaves hidden below the world, no collision, no interaction  (doors_strip)
static const struct { const char *map; float x, y; } DOOR_STRIP[] = { { "greatbridgeexterior", -5.16f, 43.03f } };
static int en_in_view(float x, float y, float z) {      // perf_cull: skip drawing enemies outside this frame's view frustum
    if (!g_fpl_ok) return 1;
    for (int k = 0; k < 6; k++) if (g_fpl_prev[k][0] * x + g_fpl_prev[k][1] * y + g_fpl_prev[k][2] * (z + 1.0f) + g_fpl_prev[k][3] < -3.0f) return 0;
    return 1;
}
static void map_tune(const char *name) {      // per-map settings (map_tune)
    (void)name; g_fog_end = g_fog_def; g_nohaze = 0;      /* fog_one: no per-map distances any more */      /* fog_100: every map starts at 100 m (the FOG row in the System menu and ux0:data/bbpsx/fog_<map>.txt still change it per map) */
    g_fog_user = g_fog_def;
    g_fog_map = g_fog_end; if (g_fog_user > 0.0f) g_fog_end = g_fog_user; else if (!g_fog_on) g_fog_end = 100.0f;
    glFogf(GL_FOG_END, FOGV_END);
}
static void doors_strip(const char *name) {
    for (size_t k = 0; k < sizeof DOOR_STRIP / sizeof DOOR_STRIP[0]; k++) {
        if (strcasecmp(name, DOOR_STRIP[k].map)) continue;
        for (int i = 0; i < nDoors; i++) {
            Door *D = &doors_[i]; if (!D->nl || fabsf(D->cx - DOOR_STRIP[k].x) > 1.5f || fabsf(D->cy - DOOR_STRIP[k].y) > 1.5f) continue;
            door_nocollide(D);
            for (int l = 0; l < D->nl; l++) { float *m = insts[D->lf[l].inst].m; m[14] -= 9000.0f; }
            D->nl = 0; D->cx = D->cy = 1.0e6f; D->st = 255; D->open = 0;
            char t[100]; snprintf(t, sizeof t, "door %d removed (%s)", i, name); maplog("%s%s", t, "");
        }
    }
}
static void ldr_prepare(void);
