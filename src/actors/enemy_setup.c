// actors/enemy_setup.c: builds the enemy list of a map
static void setup_enemies(void) {                 // (re)build the enemy list from this map's creature placements
    ep_spawns();      /* enemy_placer */
    rom_assets();      /* rom_fight: load or free her models first */
    g_amyg_on = rom_map() && (rl_map() ? g_rom_have : (moon_map() ? g_moon_have : g_amg_have)); if (moon_map()) { g_moon_form = 0; { FILE *mf_ = fopen("ux0:data/bbpsx/moon_phase.txt", "r"); if (mf_) { int v_ = 0; if (fscanf(mf_, "%d", &v_) == 1 && v_ == 2) g_moon_form = 1; fclose(mf_); } } g_moon_start = g_moon_form; } if (cb_map() && (cb_ok || g_amg_have || g_moon_have || g_rom_have)) cb_init();      // rom_arena: the Cleric Beast's phase table is rebuilt for whichever model this arena uses
    for (int i = 0; i < n_en; i++) { free(ENS[i].ch.skinned); free(ENS[i].ch.pose); free(ENS[i].ch.tmp); }
    memset(ENS, 0, sizeof ENS); g_note_who = -1;
    g_toni_t = 0.0f; n_en = 0; BS.idx = -1; BS.fog = 0.0f; BS.fight = 0; lamps_gate();
    { FILE *gf_ = fopen("ux0:data/bbpsx/gb_gate.txt", "r"); if (gf_) { float a_, b_; if (fscanf(gf_, "%f %f", &a_, &b_) == 2 && a_ > 0.3f && a_ < 6.0f && b_ > 1.0f && b_ < 12.0f) { g_gb_dhw = a_; g_gb_dh = b_; } fclose(gf_); } }
    g_gb_shut = 0; g_gb_fog = 0.0f; { float gz_; g_gb_z = cw_floor(&world, GB_WALL_X, GB_WALL_Y + 0.6f, 9.5f, &gz_) ? gz_ : GB_Z_SIT; }
    g_cb_shut = 0; g_cb_open = (g_cb_dead && !g_cb_redo) || rom_map(); g_cb_fog = 0.0f; { float gz; g_cb_z = cw_floor(&world, CB_WALL_X, CB_WALL_Y + 0.6f, 3.0f, &gz) ? gz : 0.0f; }
    for (int i = 0; i < NUM_YHARN && en_have[0] && n_en < MAX_ENEMIES; i++) ENS[n_en++].type = 0;
    for (int i = 0; i < nSpawns && n_en < MAX_ENEMIES; i++) if (spawns[i].type == 3 && en_have[0]) { ENS[n_en].type = 0; ENS[n_en].fixed = 1; ENS[n_en].hx = spawns[i].x; ENS[n_en].hy = spawns[i].y; ENS[n_en].hz = spawns[i].z; ENS[n_en].hyaw = spawns[i].yaw; n_en++; }      // Huntsmen placed by the map
    if (!strcasecmp(cur_map, "gascoignearena") && g_gas_dead && !g_gas_redo && g_eil_state == 0) { g_arena_done = 1; g_eil_angry = 0; g_eil_fell = 0; g_eil_keep = 0.0f; }      // hk_fight: the old arena scene is replaced by the fight
    if (!strcasecmp(cur_map, "gascoignearena") && g_gas_dead && !g_gas_redo && g_eil_state == 2 && !badge_have()) { if (g_eil_fell) badge_drop(g_eil_dpos[0], g_eil_dpos[1], g_eil_dpos[2]); else if (nLamps > 0) badge_drop(lamps_[0].x + 1.5f, lamps_[0].y + 1.5f, lamps_[0].z); }      // hk_fight: the badge is still lying there
    if (!strcasecmp(cur_map, "gascoignearena") && g_gas_dead && !g_gas_redo && !g_arena_hold) for (int i = 0; i < nSpawns && n_en < MAX_ENEMIES; i++) if ((spawns[i].type == 19 && en_have[19] && g_eil_state != 2) || (spawns[i].type == 23 && en_have[20] && g_eil_state == 0)) {      // arena_scene: Eileen and Henryk wait in the arena once Gascoigne is dead
        float sx_ = spawns[i].x, sy_ = spawns[i].y, sz_ = spawns[i].z;
        if (nLamps > 0) {      // stand close to the lantern: the same side of it as their placement, Eileen 2 m out, Henryk 2 m out and off to one side
            float dx_ = sx_ - lamps_[0].x, dy_ = sy_ - lamps_[0].y, dl_ = sqrtf(dx_ * dx_ + dy_ * dy_); if (dl_ < 0.1f) { dx_ = 0.0f; dy_ = 1.0f; dl_ = 1.0f; } dx_ /= dl_; dy_ /= dl_;
            if (spawns[i].type == 19) { sx_ = lamps_[0].x + dx_ * 2.0f; sy_ = lamps_[0].y + dy_ * 2.0f; } else { sx_ = lamps_[0].x + dx_ * 1.6f - dy_ * 2.0f; sy_ = lamps_[0].y + dy_ * 1.6f + dx_ * 2.0f; }
            float gz_; sz_ = cw_floor(&world, sx_, sy_, lamps_[0].z + 2.5f, &gz_) ? gz_ : lamps_[0].z;
        }
        ENS[n_en].type = spawns[i].type == 19 ? 19 : 20; ENS[n_en].fixed = 1; ENS[n_en].hx = sx_; ENS[n_en].hy = sy_; ENS[n_en].hz = sz_; ENS[n_en].hyaw = spawns[i].yaw; n_en++;
    }
    if (en_have[23]) for (int i = 0; i < nSpawns && n_en < MAX_ENEMIES; i++) if (spawns[i].type >= 26 && spawns[i].type <= 28) {      // messenger_npc: the little messengers stand about holding their notes (27 / 28: the weapon-giving ones, right / left hand)
        ENS[n_en].type = 23; ENS[n_en].dl_mode = spawns[i].type == 27 ? 1 : (spawns[i].type == 28 ? 2 : 0); ENS[n_en].fixed = 1; ENS[n_en].hx = spawns[i].x; ENS[n_en].hy = spawns[i].y; ENS[n_en].hz = spawns[i].z; ENS[n_en].hyaw = spawns[i].type == 26 ? (float)((int)(spawns[i].x * 7.3f + spawns[i].y * 3.1f) % 628) / 100.0f : spawns[i].yaw; n_en++;
    }
    g_md_slot = -1;
    if (!strcasecmp(cur_map, "huntersdream") && en_have[23] && n_en < MAX_ENEMIES) {      // mode_msg: the messenger of the game modes: the last note messenger (modes_messenger.txt = x y z yaw adds him at a spot of your choice instead)
        FILE *mf_ = fopen("ux0:data/bbpsx/modes_messenger.txt", "r"); float a_ = 12.906f, b_ = -31.825f, c_ = 6.461f, d_ = -0.2768f; int ok_ = 1; if (mf_) { float e_[4]; if (fscanf(mf_, "%f %f %f %f", &e_[0], &e_[1], &e_[2], &e_[3]) == 4) { a_ = e_[0]; b_ = e_[1]; c_ = e_[2]; d_ = e_[3]; } fclose(mf_); }      // (baked in: the bath at the top of the Dream; the file only overrides it)
        if (ok_) { ENS[n_en].type = 23; ENS[n_en].dl_mode = 0; ENS[n_en].fixed = 1; ENS[n_en].hx = a_; ENS[n_en].hy = b_; ENS[n_en].hz = c_; ENS[n_en].hyaw = d_; g_md_slot = n_en; n_en++; }
        else {      // the bath the hunter stood in front of (status screen: X 13.3, Y 32.7 (the sign is hard to read, both are tried), Z 5.5): the closest note messenger to it, within 6 m; otherwise the last one
            static const float PX_[2] = { 13.3f, 13.3f }, PY_[2] = { -32.7f, 32.7f }; float bd_ = 36.0f;
            for (int k = n_en - 1; k >= 0; k--) if (ENS[k].type == 23 && ENS[k].dl_mode == 0) for (int q_ = 0; q_ < 2; q_++) { float dx_ = ENS[k].hx - PX_[q_], dy_ = ENS[k].hy - PY_[q_], d2_ = dx_ * dx_ + dy_ * dy_; if (d2_ < bd_) { bd_ = d2_; g_md_slot = k; } }
            if (g_md_slot < 0) for (int k = n_en - 1; k >= 0; k--) if (ENS[k].type == 23 && ENS[k].dl_mode == 0) { g_md_slot = k; break; }
        }
        if (g_md_slot >= 0) { char t_[96]; snprintf(t_, sizeof t_, "mode_msg: messenger %d at %.2f %.2f %.2f", g_md_slot, ENS[g_md_slot].hx, ENS[g_md_slot].hy, ENS[g_md_slot].hz); maplog("%s%s", t_, ""); }
    }
    g_shop_x = g_shop_y = 1e6f; g_ishop_x = g_ishop_y = 1e6f;
    if (!strcasecmp(cur_map, "huntersdream") && en_have[23]) for (int i = 0; i < nSpawns && n_en < MAX_ENEMIES; i++) if (spawns[i].type == 30) {      // shop_msg: the shop messenger stands on the map's BP_Store
        ENS[n_en].type = 23; ENS[n_en].dl_mode = 0; ENS[n_en].fixed = 1; { float yw_ = spawns[i].yaw, ox_ = 0.3052f * cosf(yw_) + 0.0089f * sinf(yw_), oy_ = 0.3052f * sinf(yw_) - 0.0089f * cosf(yw_); ENS[n_en].hx = spawns[i].x + ox_; ENS[n_en].hy = spawns[i].y + oy_; ENS[n_en].hz = spawns[i].z + 1.0088f; ENS[n_en].hyaw = yw_; g_shop_x = ENS[n_en].hx; g_shop_y = ENS[n_en].hy; } n_en++; { char t_[80]; snprintf(t_, sizeof t_, "shop messenger at %.1f %.1f", g_shop_x, g_shop_y); maplog("%s%s", t_, ""); } break; }
    if (!strcasecmp(cur_map, "huntersdream") && en_have[23] && n_en < MAX_ENEMIES) {      // ins_shop: a second shop messenger on the bird bath at the map's BP_MessengerAttire (insight shop); insight_shop.txt = x y z yaw to move it
        float ix_ = 15.272f, iy_ = -14.199f, iz_ = 6.455f, iyw_ = 0.625f; FILE *fi_ = fopen("ux0:data/bbpsx/insight_shop.txt", "r"); if (fi_) { float a_, b_, c_, d_; if (fscanf(fi_, "%f %f %f %f", &a_, &b_, &c_, &d_) == 4) { ix_ = a_; iy_ = b_; iz_ = c_; iyw_ = d_; } fclose(fi_); }
        float ox_ = 0.3052f * cosf(iyw_) + 0.0089f * sinf(iyw_), oy_ = 0.3052f * sinf(iyw_) - 0.0089f * cosf(iyw_);
        ENS[n_en].type = 23; ENS[n_en].dl_mode = 0; ENS[n_en].fixed = 1; ENS[n_en].hx = ix_ + ox_; ENS[n_en].hy = iy_ + oy_; ENS[n_en].hz = iz_ + 1.0088f; ENS[n_en].hyaw = iyw_; g_ishop_x = ENS[n_en].hx; g_ishop_y = ENS[n_en].hy; n_en++;
        { char t_[96]; snprintf(t_, sizeof t_, "ins_shop: messenger at %.2f %.2f %.2f", ix_, iy_, iz_); maplog("%s%s", t_, ""); } }
    if (!strcasecmp(cur_map, "huntersdream") && en_have[23] && n_en < MAX_ENEMIES) {      // tomb_msg: a messenger on the slab in front of the tombstone that takes you out of the Dream; tomb_messenger.txt = x y z yaw to move it
        float mx_ = 0.124f, my_ = -7.289f, mz_ = 0.152f, myw_ = 0.3450f;      /* just in front of where the hunter stood at the tombstone (lastpos 0.877 -7.018 0.152, facing 3.4866), turned back toward them */
        FILE *fm_ = fopen("ux0:data/bbpsx/tomb_messenger.txt", "r"); if (fm_) { float a_, b_, c_, d_; if (fscanf(fm_, "%f %f %f %f", &a_, &b_, &c_, &d_) == 4) { mx_ = a_; my_ = b_; mz_ = c_; myw_ = d_; } fclose(fm_); }
        ENS[n_en].type = 23; ENS[n_en].dl_mode = 0; ENS[n_en].fixed = 1; ENS[n_en].hx = mx_; ENS[n_en].hy = my_; ENS[n_en].hz = mz_; ENS[n_en].hyaw = myw_; n_en++;
        { char t_[96]; snprintf(t_, sizeof t_, "tomb_msg: messenger at %.2f %.2f %.2f", mx_, my_, mz_); maplog("%s%s", t_, ""); } }
    if (!strcasecmp(cur_map, "huntersdream") && en_have[22] && !(GH_ALIVE && GH_READY && gh_ok)) for (int i = 0; i < nSpawns && n_en < MAX_ENEMIES; i++) if (spawns[i].type == 25) {      // gehrman_npc: Gehrman waits in the Hunter's Dream
        ENS[n_en].type = 22; ENS[n_en].fixed = 1; ENS[n_en].hx = spawns[i].x; ENS[n_en].hy = spawns[i].y; ENS[n_en].hz = spawns[i].z; ENS[n_en].hyaw = spawns[i].yaw;
        if (!file_exists_("ux0:data/bbpsx/npc_spawn.txt")) { float gz_ = 0.0f; ENS[n_en].hx = 19.8f; ENS[n_en].hy = -11.2f; ENS[n_en].hz = cw_floor(&world, 19.8f, -11.2f, 3.0f, &gz_) ? gz_ : ENS[n_en].hz; { char t_[80]; snprintf(t_, sizeof t_, "npc_glow: Gehrman at 19.8 -11.2 z %.2f", ENS[n_en].hz); maplog("%s%s", t_, ""); } }      // npc_glow: the glow marker under him in the Dream
        fl_room(n_en);      /* floor_lamps: he moves aside for the lantern on his glow marker */
        g_ghn_slot = n_en; g_ghn_pos[0] = ENS[n_en].hx; g_ghn_pos[1] = ENS[n_en].hy; g_ghn_pos[2] = ENS[n_en].hz;
        if (!GH_ALIVE) ENS[n_en].hz = -300.0f;      // gh_puff: he is dead for good - out of sight and out of reach until the bosses are called back
        n_en++;
    }
    if (!strcasecmp(cur_map, "huntersdream")) { int n24_ = 0; for (int i = 0; i < nSpawns; i++) if (spawns[i].type == 24) n24_++; char t_[100]; snprintf(t_, sizeof t_, "doll_diag: model=%d spawns24=%d n_en=%d", en_have[21], n24_, n_en); maplog("%s%s", t_, ""); }      // doll_diag
    if (!strcasecmp(cur_map, "huntersdream") && en_have[21]) for (int i = 0; i < nSpawns && n_en < MAX_ENEMIES; i++) if (spawns[i].type == 24) {      // doll_npc: the Doll waits in the Hunter's Dream
        ENS[n_en].type = 21; ENS[n_en].fixed = 1; ENS[n_en].hx = 6.75f; ENS[n_en].hy = -12.95f; ENS[n_en].hz = 1.47f;      /* npc_glow: on the glow marker */ { float gz_ = 0.0f; cw_floor(&world, 6.75f, -12.95f, 2.3f, &gz_); { char t_[80]; snprintf(t_, sizeof t_, "doll_pos: floor z %.2f (pinned at %.2f)", gz_, ENS[n_en].hz); maplog("%s%s", t_, ""); } }      /* doll_pos: where she stands now, on whatever floor is there */ ENS[n_en].hyaw = atan2f(spawnY - ENS[n_en].hy, spawnX - ENS[n_en].hx); n_en++;      // doll_face: she faces where the Hunter wakes up
        fl_room(n_en - 1);      /* floor_lamps: she moves aside for the lantern on her glow marker */
    }
    g_eil_dd = 0; if (!strcasecmp(cur_map, "drydock") && en_have[19] && !gas_night() && g_eil_state < 2) for (int i = 0; i < nSpawns && n_en < MAX_ENEMIES; i++) if (spawns[i].type == 19) {      // eileen_npc: Eileen the Crow waits at the Drydock
        ENS[n_en].type = 19; ENS[n_en].fixed = 1; ENS[n_en].hx = spawns[i].x; ENS[n_en].hy = spawns[i].y; ENS[n_en].hz = spawns[i].z; ENS[n_en].hyaw = spawns[i].yaw; n_en++;
    }
    for (int i = 0; i < nSpawns && n_en < MAX_ENEMIES; i++) if (spawns[i].type >= 20 && spawns[i].type <= 22) {      // corpses (crow / rabid dog / werewolf lying dead in the level)
        int ty = spawns[i].type == 20 ? 2 : (spawns[i].type == 21 ? 6 : 5); if (!en_have[ty]) continue;
        ENS[n_en].type = ty; ENS[n_en].corpse = 1; ENS[n_en].fixed = 1; ENS[n_en].hx = spawns[i].x; ENS[n_en].hy = spawns[i].y; ENS[n_en].hz = spawns[i].z; ENS[n_en].hyaw = spawns[i].yaw;
        if (ty == 5) { float dz_, fw_, sd_; corpse_tune(cur_map, &dz_, &fw_, &sd_); float a_ = spawns[i].yaw + PROTO[proto_of(5)].yaw_off; ENS[n_en].hz += dz_; ENS[n_en].hx += cosf(a_) * fw_ - sinf(a_) * sd_; ENS[n_en].hy += sinf(a_) * fw_ + cosf(a_) * sd_; }
        n_en++;
    }
    if (!strcasecmp(cur_map, "ic_firstfloorsickroom")) { for (int i = 0; i < nSpawns; i++) if (spawns[i].type == 17) spawns[i].type = -1; }      // noclinic_wc: no wheelchair men in the clinic (their chairs stay as scenery)
    g_nwlp = 0; for (int i = 0; i < nSpawns && g_nwlp < 16; i++) if (spawns[i].type == 29) { g_wlp[g_nwlp][0] = spawns[i].x; g_wlp[g_nwlp][1] = spawns[i].y; g_wlp[g_nwlp][2] = spawns[i].z; g_nwlp++; }      // wl_patrol: his waypoints
    if (en_have[25] && gas_night()) for (int i = 0; i < nSpawns && n_en < MAX_ENEMIES; i++) if (spawns[i].type == 29) {      // wl_spawn: one WL per map, standing at its first BP_WLPoint
        ENS[n_en].dl_mode = 1; ENS[n_en].type = 25; ENS[n_en].fixed = 1; ENS[n_en].hx = spawns[i].x; ENS[n_en].hy = spawns[i].y; ENS[n_en].hz = spawns[i].z; ENS[n_en].hyaw = spawns[i].yaw; n_en++; { char t_[100]; snprintf(t_, sizeof t_, "wl at %.1f %.1f %.1f", spawns[i].x, spawns[i].y, spawns[i].z); maplog("%s%s", t_, ""); } break; }
    for (int i = 0; i < nSpawns && n_en < MAX_ENEMIES; i++) { int st_ = spawns[i].type, var_ = 0; if (st_ == 18) { var_ = 0; st_ = 7; }      // no_troll_prop: spawn code 18 is a plain troll now (no brick)      // troll_brick: spawn code 18 = the troll with the brick
      if (((st_ >= 1 && st_ <= 2) || (st_ >= 5 && st_ <= 17)) && en_have[st_]) { ENS[n_en].var = var_; ENS[n_en].type = st_; ENS[n_en].hx = spawns[i].x; ENS[n_en].hy = spawns[i].y; ENS[n_en].hz = spawns[i].z; ENS[n_en].hyaw = spawns[i].yaw; n_en++; } }
    if (boss_ok && GAS_ALIVE && !strcasecmp(cur_map, "gascoignearena") && n_en < MAX_ENEMIES) {         // Father Gascoigne (the map's BPC_Gascoigne placement, or the built-in spot)
        float bx = BOSS_HOME_X, by = BOSS_HOME_Y, bz = 1.2f, bw = BOSS_HOME_YAW, gz;
        for (int i = 0; i < nSpawns; i++) if (spawns[i].type == 4) { bx = spawns[i].x; by = spawns[i].y; bz = spawns[i].z; bw = spawns[i].yaw; }
        ENS[n_en].type = 4; ENS[n_en].hx = bx; ENS[n_en].hy = by; ENS[n_en].hz = bz; ENS[n_en].hyaw = bw; BS.idx = n_en; n_en++;
        BS.wallz = cw_floor(&world, BOSS_WALL_X, BOSS_WALL_Y + 0.6f, 3.0f, &gz) ? gz : spawnZ - 0.9f;
    }
    if (cb_ok && CB_ALIVE && cb_map() && n_en < MAX_ENEMIES) {         // the Cleric Beast (BPC_ClericBeast_2), at the far end of the arena
        { float kb_ = 20.0f; g_cb_hide_ok = !fopen_exists("ux0:data/bbpsx/cb_nointro.txt") && !rom_map(); { FILE *kf_ = fopen("ux0:data/bbpsx/cb_spawn.txt", "r"); if (kf_) { if (fscanf(kf_, "%f", &kb_) != 1) kb_ = 20.0f; fclose(kf_); } } ENS[n_en].type = 4; ENS[n_en].hx = CB_HOME_X; ENS[n_en].hy = CB_HOME_Y + (g_cb_hide_ok ? kb_ : 0.0f); } ENS[n_en].hz = 0.3f; ENS[n_en].hyaw = -1.5708f; BS.idx = n_en; n_en++;
    }
    g_rm_nsp = 0;
    if (rl_map() && g_rom_have && g_spd_have && BS.idx >= 0) for (int k = 0; k < 6 && n_en < MAX_ENEMIES; k++) {      /* rom_fight: her first wave of children (six), in a ring round her */
        float a_ = 1.0472f * k + 0.4f, r_ = 6.5f + 1.2f * (k % 3); ENS[n_en].type = 13; ENS[n_en].fixed = 1; ENS[n_en].hx = CB_HOME_X + cosf(a_) * r_; ENS[n_en].hy = CB_HOME_Y + sinf(a_) * r_; ENS[n_en].hz = 0.3f; ENS[n_en].hyaw = a_; g_rm_sp[g_rm_nsp++] = n_en; n_en++;
    }
    if (gb_ok && GB_ALIVE && gb_map() && n_en < MAX_ENEMIES) {         // gilbert_boss: BPC_Gilb_2 on his table
        ENS[n_en].type = 4; ENS[n_en].hx = 2.438f; ENS[n_en].hy = 72.262f; ENS[n_en].hz = GB_Z_SIT; ENS[n_en].hyaw = 3.4f; BS.idx = n_en; n_en++;
    }
    if (gh_map() && n_en < MAX_ENEMIES) {         // gehrman_boss: he waits in the flower garden
        ENS[n_en].type = 4; ENS[n_en].hx = GH_X; ENS[n_en].hy = GH_Y; ENS[n_en].hz = GH_Z; ENS[n_en].hyaw = 0.0f; BS.idx = n_en; n_en++;
    }
    {      // extra_spawns: creatures added by hand. Built in: a werewolf at 43.7 -15.9 and a giant pig 2 m beside it (41.7 -15.9), Streets1, z -21 (more, or other places: ux0:data/bbpsx/extra_spawns.txt, one per line "map type x y z yaw", type 5 werewolf, 15 giant pig, 16 were-pig, 6 rabid dog, 7 troll; z -999 = stand on the floor there)
        static const char *XD = "streets1 5 43.7 -15.9 -20.99 0\nstreets1 15 41.7 -15.9 -20.99 0\n"; char xb_[2048]; int xn_ = 0; FILE *xf_ = fopen("ux0:data/bbpsx/extra_spawns.txt", "r");
        if (xf_) { xn_ = (int)fread(xb_, 1, sizeof xb_ - 1, xf_); fclose(xf_); } if (xn_ <= 0) { snprintf(xb_, sizeof xb_, "%s", XD); xn_ = (int)strlen(xb_); } xb_[xn_ > 0 ? xn_ : 0] = 0;
        for (char *ln_ = strtok(xb_, "\n"); ln_ && n_en < MAX_ENEMIES; ln_ = strtok(NULL, "\n")) {
            char m_[48]; int ty_; float x_, y_, z_, yw_ = 0.0f; if (sscanf(ln_, "%47s %d %f %f %f %f", m_, &ty_, &x_, &y_, &z_, &yw_) < 5 || strcasecmp(m_, cur_map) || ty_ < 5 || ty_ > 17 || !en_have[ty_]) continue;
            { float gz_ = 0.0f; if (z_ < -900.0f) z_ = cw_floor(&world, x_, y_, 12.0f, &gz_) ? gz_ : 0.0f; else if (cw_floor(&world, x_, y_, z_ + 1.5f, &gz_) && gz_ > z_ - 3.0f) z_ = gz_; }      // a given z: stand on the floor within 3 m below it
            ENS[n_en].var = 0; ENS[n_en].type = ty_; ENS[n_en].hx = x_; ENS[n_en].hy = y_; ENS[n_en].hz = z_; ENS[n_en].hyaw = yw_; n_en++; { char t_[100]; snprintf(t_, sizeof t_, "extra_spawn: type %d at %.1f %.1f %.2f", ty_, x_, y_, z_); maplog("%s%s", t_, ""); }
        }
    }
    if (!cb_map() && GAS_ALIVE && en_have[5] && n_en < MAX_ENEMIES && !strcasecmp(cur_map, "gascoignearena")) { ENS[n_en].type = 5; ENS[n_en].corpse = 2; ENS[n_en].fixed = 1; ENS[n_en].hx = GI_X; ENS[n_en].hy = GI_Y; ENS[n_en].hz = -300.0f; ENS[n_en].hyaw = 0.0f; n_en++; }      // gas_intro: the werewolf actor
    if (en_have[24]) for (int k = 0; k < g_nlev && n_en < MAX_ENEMIES; k++) { ENS[n_en].type = 24; ENS[n_en].fixed = 1; ENS[n_en].hx = g_lev[k].x; ENS[n_en].hy = g_lev[k].y; ENS[n_en].hz = g_lev[k].z; ENS[n_en].hyaw = g_lev[k].yaw + lever_flip_rad(); ENS[n_en].dl_mode = 100 + k; n_en++; }      // lever_mesh (lever_flip: turned round so it swings the way the hunter's arm does): a lever model at every BP_Switch
    hard_extras();      /* hard_tier: after everything else, so no earlier slot moves */
    for (int i = 0; i < n_en; i++) enemy_build(i);
    for (int i = 0; i < n_en; i++) if (g_xslot[i] == 1) ENS[i].aggro *= 1.6f;      /* the lone wolf / troll notices you sooner than the group does */
    uint8_t wused[32] = { 0 };
    chairs_lower();
    gb_bed_apply();
    for (int i = 0; i < n_en; i++) if (ENS[i].type == 17) {          // each wheelchair man takes the chair mesh standing next to him
        int bk = -1; float bd = 3.5f;
        for (int k = 0; k < g_nwch; k++) { if (wused[k] || g_wch[k] < 0 || g_wch[k] >= (int)nInst) continue; const float *m = g_wch_have[k] ? g_wch_orig[k] : insts[g_wch[k]].m; float d = sqrtf((m[12] - ENS[i].hx) * (m[12] - ENS[i].hx) + (m[13] - ENS[i].hy) * (m[13] - ENS[i].hy)); if (d < bd) { bd = d; bk = k; } }
        if (bk >= 0) { if (!g_wch_have[bk]) { memcpy(g_wch_orig[bk], insts[g_wch[bk]].m, sizeof g_wch_orig[bk]); g_wch_have[bk] = 1; } memcpy(insts[g_wch[bk]].m, g_wch_orig[bk], sizeof g_wch_orig[bk]);      // wch_orig: always from the map's own placement, never from where the chair was left
            ENS[i].wch = g_wch[bk] + 1; ENS[i].wch_ok = 0; memcpy(ENS[i].wch_m0, g_wch_orig[bk], sizeof ENS[i].wch_m0); wused[bk] = 1; }
        { char t[100]; snprintf(t, sizeof t, "wheelchair enemy %d: chair %d (%.1f m)", i, bk >= 0 ? ENS[i].wch - 1 : -1, bk >= 0 ? bd : 0.0f); maplog("%s%s", t, ""); }
    }
    en_ok = n_en > 0;
    ECUR = &ENS[0];
}
