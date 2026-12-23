// world/level_unload.c: frees the current level
static void level_unload(void) {
    floor_free();
    batch_free();
    for (uint32_t i = 0; i < nGeom && geoms; i++) { glDeleteBuffers(1, &geoms[i].vbo); glDeleteBuffers(1, &geoms[i].ibo); free(geoms[i].cv); free(geoms[i].ci); }
    free(geoms); geoms = NULL; nGeom = 0;
    if (texs) glDeleteTextures(nTex, texs);
    free(texNm); texNm = NULL; cat_free(); free(texClampNow); texClampNow = NULL; free(texs); free(texPan); free(texAff); free(texHasA); texHasA = NULL; texs = NULL; texPan = NULL; texAff = NULL; nTex = 0;
    for (uint32_t i = 0; i < nDraw && draws; i++) free(draws[i].parts);
    free(draws); draws = NULL; nDraw = 0;
    free(insts); insts = NULL; nInst = 0;
    cw_free(&world); memset(&world, 0, sizeof world);
    if (lampTex) glDeleteTextures(1, &lampTex); if (gleamTex) glDeleteTextures(1, &gleamTex); if (beamTex) glDeleteTextures(1, &beamTex); lampTex = gleamTex = beamTex = 0; nLamps = 0; lamp_hidden = 0; lamp_ovr_map[0] = 0;
    for (int i = 0; i < nDoors; i++) for (int k = 0; k < doors_[i].nl; k++) { free(doors_[i].lf[k].bk); doors_[i].lf[k].bk = NULL; }
    for (int i = 0; i < nPtc; i++) { free(ptcs[i].t0); ptcs[i].t0 = NULL; } nPtc = 0;      // ptc_lift
    for (int i = 0; i < MAX_LADS; i++) { free(lad_mv[i]); free(lad_bz[i]); lad_mv[i] = NULL; lad_bz[i] = NULL; lad_nmv[i] = 0; lad_dz[i] = 0; lad_up[i] = 0; }      // lever_slide
    nDoors = nLads = nPicks = nSpawns = nLdrs = nBsp = nElv = nFe = 0; g_ep_base = -1; g_nwch = 0; g_gbt_ok = 0; memset(g_wch_have, 0, sizeof g_wch_have); memset(boul, 0, sizeof boul); boul_t = 3.0f; boul_next = 0;
}
