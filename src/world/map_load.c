// world/map_load.c: switches map
static int map_load(const char *name) {
    char l1[160], l2[160], i1[160], i2[160];
    snprintf(l1, sizeof l1, "ux0:data/bbpsx/level_%s.bin", name);   snprintf(l2, sizeof l2, "app0:level_%s.bin", name);
    snprintf(i1, sizeof i1, "ux0:data/bbpsx/interact_%s.bin", name); snprintf(i2, sizeof i2, "app0:interact_%s.bin", name);
    if (!file_exists_(l1) && !file_exists_(l2)) return 0;
    maplog("load %s: saving state%s", name, ""); heap_log("before unload"); mstate_save(); save_write(0);
    maplog("load %s: unloading old map%s", name, "");
    { static int nk_ = -1; if (nk_ < 0) nk_ = file_exists_("ux0:data/bbpsx/nokeepmusic.txt");
      int dm_ = (!strcasecmp(cur_map, "huntersdream") || !strcasecmp(cur_map, "huntersworkshop")) && (!strcasecmp(name, "huntersdream") || !strcasecmp(name, "huntersworkshop"));
      if (g_mus_ok && g_hd_mus && !g_hd_gh && !g_hfire && dm_ && !nk_) {      /* keep_music: walking between the Dream and the Workshop, its music is not let go: the sound runs on its own thread, so it plays straight through the loading screen (nokeepmusic.txt on the card switches this off if a big map then runs out of memory) */
          if (g_mus[0].d && g_vo[MUS_VOICE].d != g_mus[0].d) { free(g_mus[0].d); memset(&g_mus[0], 0, sizeof g_mus[0]); }      /* (the opening piece has played already) */
          maplog("load %s: Dream music kept%s", name, ""); heap_log("music kept");
      } else if (g_mus_ok) { music_free(); heap_log("music freed"); } }      /* the old map's music (tens of MB in the arenas) is let go before the next level is read, or the world bake runs out of memory */
    level_unload();
    heap_log("after unload"); maplog("load %s: reading level file%s", name, ""); if (!(load_level(l1) || load_level(l2))) return -1;
    heap_log("after level read"); maplog("load %s: floor, sky, notes%s", name, ""); floor_load(name); sky_load(name); notes_load(name); brk_load(name);
    if (!(load_interact(i1) || load_interact(i2)) && !strcmp(name, "junction")) { if (!load_interact("ux0:data/bbpsx/interact.bin")) load_interact("app0:interact.bin"); }
    g_arena_hold = 0; snprintf(cur_map, sizeof cur_map, "%s", name); levers_load(name); blood_clear(); doors_strip(cur_map); map_tune(cur_map);      // lever_order: the ladders and doors of the map are loaded by now
    if (!strcasecmp(name, "gascoignearena")) {          // the map's leftover gun prop at Gascoigne's spawn: hide small props within 1.5 m of his home
        int nh = 0;
        for (uint32_t i = 0; i < nInst; i++) {
            float *m = insts[i].m; const Drawable *d = &draws[insts[i].draw];
            float sc = sqrtf(m[0]*m[0] + m[1]*m[1] + m[2]*m[2]);
            float cx = m[0]*d->bc[0] + m[4]*d->bc[1] + m[8]*d->bc[2] + m[12], cy = m[1]*d->bc[0] + m[5]*d->bc[1] + m[9]*d->bc[2] + m[13];
            if (hypotf(cx - BOSS_HOME_X, cy - BOSS_HOME_Y) < 1.5f && d->br * sc < 1.0f) { for (int k = 0; k < 11; k++) if (k != 3 && k != 7) m[k] = 0.0f; nh++; }
        }
        { char t[80]; snprintf(t, sizeof t, "hid %d small props at Gascoigne's spawn", nh); maplog("%s%s", t, ""); }
    }
    maplog("load %s: restoring state%s", name, ""); mstate_restore();
    doors_start_open();
    gh_gate_find();
    maplog("load %s: placing enemies%s", name, ""); setup_enemies();
    mstate_restore_enemies();
    maplog("load %s: loaders%s", name, ""); ldr_prepare();
    {   int c[6] = { 0 }, nk = 0, nu = 0; for (int i = 0; i < nDoors; i++) { if (doors_[i].st < 6) c[doors_[i].st]++; else nu++; if (doors_[i].key[0]) nk++; }
        char t[160]; snprintf(t, sizeof t, "doors: %d (open %d, unlocked %d, locked %d (%d need a key), one-way: %d from inside + %d from outside, device %d, no data %d); pickups %d", nDoors, c[0], c[1], c[2], nk, c[3], c[4], c[5], nu, nPicks);
        maplog("%s%s", t, ""); }
    return 1;
}
