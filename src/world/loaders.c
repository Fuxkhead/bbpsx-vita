// world/loaders.c: map exits and panels
#define LD_FADE_OUT 0.8f     /* seconds to fade to black (play carries on meanwhile) */
#define LD_FADE_IN  0.5f
#define LD_HRANGE_DOOR 6.0f  /* doors: the fade starts this close (m) while you walk up to them... */
#define LD_DOOR_FRONT  3.0f  /* doors: the zone reaches this far in front of the doorway (m)... */
#define LD_DOOR_CROSS  1.6f  /* doors with a physical door: the zone is only this deep (m) in front of the doorway */
#define LD_DOOR_HALFW  1.8f  /* ...and this far to each side of its middle */
#define LD_HRANGE_LAD  2.6f
#define LD_TOP_NEAR    5.0f  /* climbing ladders: the fade starts this far (m) below the top */
static int g_arr_i = -1; static float g_arr_d;          // the loader you just arrived through, and how far from its trigger you landed: walking up to it re-arms it
static unsigned char ld_dis[MAX_LDRS];                 // door_box_off: doorways whose tint the player switched off from the System menu (the doorway itself still works) (kept in ux0:data/bbpsx/ldr_dis.txt as "map loader" lines)
static void ldr_dis_load(void);
static int ld_door[MAX_LDRS];                        // door-type loaders: the closed door standing in front of them (-1 = none): no map change until it is opened
static int chapel_loader_(int i) { int rv_ = 0; const Link *lk_ = link_find(cur_map, ldrs[i].name, &rv_); return lk_ && !strcasecmp(cur_map, "gascoignearena") && !strcasecmp(rv_ ? lk_->fm : lk_->tm, "oedonchapel"); }
static int chapel_gate_door(const Door *D) { if (strcasecmp(cur_map, "gascoignearena")) return 0; if (D->cy > 50.0f) return 1; int k = (int)(D - doors_); for (int i = 0; i < nLdrs; i++) if (ld_door[i] == k && chapel_loader_(i)) return 1; return 0; }
static int chapel_ok_(void) { if (g_rush) return 0;      /* (boss rush: the chapel gate stays shut, whatever you hold) */
    return (g_doors_free > 0) || (g_gb_dead && !g_gb_redo) || inv_have("LostHunterBadge"); }      /* chapel_ok: the way to the chapel is open only once Gilbert has fallen (his badge), or in the free-doors test mode: a saved "gate opened" bit alone is not trusted */
static int ld_lad[MAX_LDRS], ld_up[MAX_LDRS];        // ladder-type loaders: which ladder they belong to, and whether it climbs up
static float ld_best[MAX_LDRS], ld_bestdz[MAX_LDRS]; static int ld_in[MAX_LDRS];
static const struct { const char *map, *loader; } LDR_OFF[] = { { "greatbonfire", "BP_LevelLoader6_2" } };      // loaders that must not work (ldr_off): the right-hand gate in the Great Bonfire
static void ldr_prepare(void) {
    for (int k = 0; k < (int)(sizeof LDR_OFF / sizeof LDR_OFF[0]); k++) {
        if (strcasecmp(cur_map, LDR_OFF[k].map)) continue;
        for (int i = 0; i < nLdrs; i++) if (!strcmp(ldrs[i].name, LDR_OFF[k].loader)) {
            char t[100]; snprintf(t, sizeof t, "loader %s switched off (%s)", ldrs[i].name, cur_map); maplog("%s%s", t, "");
            for (int j = i; j + 1 < nLdrs; j++) ldrs[j] = ldrs[j + 1]; nLdrs--; i--; }
    }
    g_cw_door = -1;
    if (!strcasecmp(cur_map, "oedonchapel") && nLdrs < MAX_LDRS && file_exists_("ux0:data/bbpsx/level_cw_courtyard.bin")) {      /* cw_door: the door at the chapel's far end (opposite the stairs, x -12) becomes the way out to the Cathedral Ward courtyard */
        int b_ = -1; for (int k = 0; k < nDoors; k++) if (doors_[k].cx < -8.0f && fabsf(doors_[k].cy) < 2.5f && (b_ < 0 || doors_[k].cx < doors_[b_].cx)) b_ = k;
        if (b_ >= 0) { const Door *D = &doors_[b_]; float ix = -D->cx, iy = -D->cy, il = sqrtf(ix * ix + iy * iy); if (il < 0.01f) { ix = 1.0f; iy = 0.0f; il = 1.0f; } ix /= il; iy /= il;
            Loader *L = &ldrs[nLdrs++]; memset(L, 0, sizeof *L); snprintf(L->name, sizeof L->name, "BP_LevelLoader_CW"); L->type = 1;
            L->box[0] = D->cx; L->box[1] = D->cy; L->box[2] = D->zc + 1.95f; L->ent[0] = D->cx + ix * 1.8f; L->ent[1] = D->cy + iy * 1.8f; L->ent[2] = D->zc;
            L->yaw = atan2f(iy, ix); L->org[0] = L->box[0]; L->org[1] = L->box[1]; L->org[2] = L->box[2]; g_cw_door = b_;
            { Door *Dw = &doors_[b_]; if (!Dw->open) { for (int k = 0; k < Dw->nl; k++) { DoorLeaf *l = &Dw->lf[k]; l->sgn = (l->ux * Dw->fy - l->uy * Dw->fx) > 0.0f ? 1.0f : -1.0f; } Dw->open = 1; door_set(Dw, 1.0f); door_nocollide(Dw); } Dw->st = 1; }      /* cw_door_open: the way to the courtyard stands open whenever you come into the chapel */
            char t_[140]; snprintf(t_, sizeof t_, "cw_door: chapel door %d at %.2f %.2f leads to the courtyard", b_, D->cx, D->cy); maplog("%s%s", t_, ""); }
        else maplog("cw_door: no door at the chapel's far end%s%s", "", "");
    }
    ldr_dis_load(); g_own_n = nTex; pan_load(cur_map); ts_load(cur_map); oe_load(cur_map); ep_load(cur_map);
    for (int i = 0; i < nLdrs; i++) {
        ld_door[i] = -1;
        if (ldrs[i].type == 1) {
            float bd = 3.2f;
            for (int k = 0; k < nDoors; k++) { float d = pt_dist(ldrs[i].box[0], ldrs[i].box[1], doors_[k].cx, doors_[k].cy); if (d < bd && fabsf(doors_[k].zc - ldrs[i].box[2]) < 4.0f) { bd = d; ld_door[i] = k; } }
            if (ld_door[i] >= 0) { char t[120]; snprintf(t, sizeof t, "  loader %s is behind door %d", ldrs[i].name, ld_door[i]); maplog("%s%s", t, ""); }
        }
        ld_lad[i] = -1; ld_up[i] = ldrs[i].ent[2] < ldrs[i].box[2];     /* arrival below the trigger = you climb up to leave */ ld_in[i] = 0;
        if (ldrs[i].type == 2) {
            float best = 2.0f;
            for (int k = 0; k < nLads; k++) { float d = pt_dist(ldrs[i].org[0], ldrs[i].org[1], lads[k].cx, lads[k].cy); if (d < best) { best = d; ld_lad[i] = k; } }
        }
        char t[200]; snprintf(t, sizeof t, "  loader %s type %u ladder %d up %d at %.1f %.1f %.1f", ldrs[i].name, (unsigned)ldrs[i].type, ld_lad[i], ld_up[i], ldrs[i].box[0], ldrs[i].box[1], ldrs[i].box[2]); maplog("%s%s", t, "");
    }
}
static void ldr_dis_save(void) {
    char lines[96][80]; int n = 0; FILE *f = fopen("ux0:data/bbpsx/ldr_dis.txt", "r");
    if (f) { while (n < 96 && fgets(lines[n], 80, f)) { size_t l = strlen(lines[n]); while (l && (lines[n][l - 1] == '\n' || lines[n][l - 1] == '\r')) lines[n][--l] = 0; if (l && strncmp(lines[n], cur_map, strlen(cur_map)) != 0) n++; else if (l && lines[n][strlen(cur_map)] != ' ') n++; } fclose(f); }
    for (int i = 0; i < nLdrs && n < 96; i++) if (ld_dis[i]) snprintf(lines[n++], 80, "%s %s", cur_map, ldrs[i].name);
    f = fopen("ux0:data/bbpsx/ldr_dis.txt", "w"); if (f) { for (int i = 0; i < n; i++) fprintf(f, "%s\n", lines[i]); fclose(f); }
}
static void ldr_dis_load(void) {
    memset(ld_dis, 0, sizeof ld_dis); FILE *f = fopen("ux0:data/bbpsx/ldr_dis.txt", "r"); if (!f) return; char ln[80];
    while (fgets(ln, sizeof ln, f)) { char m[40], n[40]; if (sscanf(ln, "%39s %39s", m, n) == 2 && !strcasecmp(m, cur_map)) for (int i = 0; i < nLdrs; i++) if (!strcmp(ldrs[i].name, n)) ld_dis[i] = 1; }
    fclose(f);
}
static int ldr_nearest(float px, float py) {              // the map-change doorway closest to (px, py)
    int b = -1; float bd = 1e9f; for (int i = 0; i < nLdrs; i++) { int rv_ = 0; if (ldrs[i].type == 2 || !link_find(cur_map, ldrs[i].name, &rv_)) continue; float d = pt_dist(px, py, ldrs[i].box[0], ldrs[i].box[1]); if (d < bd) { bd = d; b = i; } }
    return b;
}
#define LD_K 0.35f      // door_small: the tint outline is drawn this much of the real zone's size (the trigger itself is unchanged)
static int ldr_in_zone(int i, float px, float py, float pz, int ladder_now) {
    const Loader *L = &ldrs[i];
    if (ld_door[i] >= 0 && !doors_[ld_door[i]].open) return 0;      // a closed door in the way: nothing to walk through yet
    if (!chapel_ok_() && chapel_loader_(i)) return 0;      /* chapel_locked: the way to the Oedon Chapel does not work until the gate has been opened with the Lost Hunter Badge (Gilbert), whatever state the gate was left in */
    float dx = px - L->box[0], dy = py - L->box[1], dz = (pz + 0.9f) - L->box[2], hd = sqrtf(dx * dx + dy * dy);
    if (L->type == 2) {
        if (ld_lad[i] >= 0 && ld_up[i]) {                                                                       // climbing up: fade near the top
            const Ladder *LA = &lads[ld_lad[i]];
            if (ladder_now == ld_lad[i] && pz >= LA->z1 - LD_TOP_NEAR) return 1;
            return pz >= LA->z1 - 3.5f && pt_dist(px, py, LA->cx, LA->cy) < 3.0f;                              // ...or already topped out
        }
        if (ld_lad[i] >= 0) return ladder_now == ld_lad[i] && pz <= L->box[2] + 3.0f;                         // climbing down: fade a little before the original trigger point
        return hd < LD_HRANGE_LAD && dz > -1.6f && dz < 2.2f;
    }
    {   // doors: a doorway-shaped zone on the approach side (the arrival side: you appear there, so you walk back out from there), not a circle around it
        float ux = L->ent[0] - L->box[0], uy = L->ent[1] - L->box[1], ul = sqrtf(ux * ux + uy * uy);
        if (dz > -3.5f && dz < 2.6f) {
            if (ul < 0.3f) return hd < 2.4f;
            ux /= ul; uy /= ul;
            float t = (dx * ux + dy * uy), perp = fabsf(dx * -uy + dy * ux);      // t: metres in front of the door (on the arrival side), perp: sideways from its middle
            { int ge_ = !strncasecmp(cur_map, "ge_", 3); float fr_ = ld_door[i] >= 0 ? LD_DOOR_CROSS : (ge_ ? 1.1f : LD_DOOR_FRONT), hw_ = ge_ ? 1.3f : LD_DOOR_HALFW;      // ge_snug: the estate's open doorways (Gilbert's room) need a deliberate step in
            { int rv2_ = 0; const Link *lk_ = link_find(cur_map, L->name, &rv2_); if (lk_ && !strncasecmp(cur_map, "de_", 3) && !strcasecmp(rv2_ ? lk_->fm : lk_->tm, "greatbridgeexterior")) { fr_ = 0.6f; hw_ = 0.8f; } }      // bridge_small: the way out to the Great Bridge from the estate's first floor was easy to walk into by accident
            if (!strcasecmp(cur_map, "oedonchapel") && strcmp(L->name, "BP_LevelLoader_CW")) { fr_ = 0.6f; hw_ = 4.2f; }      /* oedon_zone: the chapel's way out is the dark panel across the stairs: the zone is the panel's width and only reaches it */
            return t > -0.8f && t < fr_ && perp < hw_; }      // a physical door: you only travel once you step into the doorway itself, not just because it opened while you stood near it
        }
        return 0;
    }                                                                // doors: walking up to it
}

static GLuint tintTex;
static void ldr_tint_wall(const PS1Shader *sh, const float *pv, float cx, float cy, float zc, float w, float h, float yaw) {
    float m[16], wvp[16]; memset(m, 0, sizeof m);
    float c_ = cosf(yaw), s_ = sinf(yaw); m[0] = w * c_; m[1] = w * s_; m[4] = -s_; m[5] = c_; m[10] = h; m[12] = cx; m[13] = cy; m[14] = zc; m[15] = 1.0f;
    mat_mul(wvp, pv, m); glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6);
}
static void ldr_tint_draw(const PS1Shader *sh, const float *pv, float px, float py, float pz) {      // door_tint: a see-through black panel over every doorway zone within 25 m of the player (or the free cam), so you can see where the map-change triggers are
    if (!lampVbo) lamp_init();
    int any_ = 0;
    for (int i = 0; i < nLdrs; i++) { int rv_ = 0; if (ldrs[i].type != 2 && fabsf(px - ldrs[i].box[0]) < 25.0f && fabsf(py - ldrs[i].box[1]) < 25.0f && link_find(cur_map, ldrs[i].name, &rv_) && !ld_dis[i]) { any_ = 1; break; } }
    if (!any_) return;
    if (!tintTex) {
        static uint8_t px_[4 * 4 * 4];      // a solid black panel, mostly opaque (alpha 185 of 255)
        for (int k = 0; k < 16; k++) { px_[k * 4] = px_[k * 4 + 1] = px_[k * 4 + 2] = 178; px_[k * 4 + 3] = 255; }
        glGenTextures(1, &tintTex); tex_upload(tintTex, 4, 4, px_);
    }
    glBindBuffer(GL_ARRAY_BUFFER, lampVbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
    glUniform1f(sh->affineAmt, 0.0f); glUniform2f(sh->uvOffset, 0.0f, 0.0f); glBindTexture(GL_TEXTURE_2D, tintTex);
    GLboolean bl_ = glIsEnabled(GL_BLEND); glEnable(GL_BLEND); glBlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_COLOR); glDepthMask(GL_FALSE); glUniform1f(sh->alphaCut, -1.0f);      // the shader writes alpha 1, so the panel darkens what is behind it with the colour instead: dst * (1 - colour)
    for (int i = 0; i < nLdrs; i++) {
        const Loader *L = &ldrs[i];
        int rv_ = 0; if (L->type == 2 || fabsf(px - L->box[0]) >= 25.0f || fabsf(py - L->box[1]) >= 25.0f || !link_find(cur_map, L->name, &rv_) || ld_dis[i]) continue;      // only doorways that lead to another map
        float ux = L->ent[0] - L->box[0], uy = L->ent[1] - L->box[1], ul = sqrtf(ux * ux + uy * uy), fr = LD_DOOR_FRONT * LD_K, hw = LD_DOOR_HALFW * LD_K, bk = 0.8f * LD_K;
        if (ul < 0.3f) { ux = 1.0f; uy = 0.0f; fr = 2.4f * LD_K; hw = 2.4f * LD_K; bk = 2.4f * LD_K; }
        else {
            ux /= ul; uy /= ul;
            int ge_ = !strncasecmp(cur_map, "ge_", 3); fr = (ld_door[i] >= 0 ? LD_DOOR_CROSS : (ge_ ? 1.1f : LD_DOOR_FRONT)) * LD_K; hw = (ge_ ? 1.3f : LD_DOOR_HALFW) * LD_K;
        }
        float sx = -uy, sy = ux, zc = L->box[2] - 0.85f, h = 5.3f, tm = (fr - bk) * 0.5f, len = fr + bk, bx = L->box[0], by = L->box[1];
        float yw = atan2f(sy, sx), yl = atan2f(uy, ux);
        ldr_tint_wall(sh, pv, bx + ux * fr, by + uy * fr, zc, 2.0f * hw, h, yw);
        ldr_tint_wall(sh, pv, bx - ux * bk, by - uy * bk, zc, 2.0f * hw, h, yw);
        ldr_tint_wall(sh, pv, bx + ux * tm + sx * hw, by + uy * tm + sy * hw, zc, len, h, yl);
        ldr_tint_wall(sh, pv, bx + ux * tm - sx * hw, by + uy * tm - sy * hw, zc, len, h, yl);
    }
    glDepthMask(GL_TRUE); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glUniform1f(sh->alphaCut, 0.33f); if (!bl_) glDisable(GL_BLEND);
}

static GLuint panSelTex;
static void panels_draw(const PS1Shader *sh, const float *pv) {      // the panels: black see-through; the selected one (editor on) is red
    if (!g_npan) return;
    if (!tintTex) { static uint8_t px_[4 * 4 * 4]; for (int k = 0; k < 16; k++) { px_[k * 4] = px_[k * 4 + 1] = px_[k * 4 + 2] = 178; px_[k * 4 + 3] = 255; } glGenTextures(1, &tintTex); tex_upload(tintTex, 4, 4, px_); }
    static GLuint panOpTex; if (!panOpTex) { static uint8_t po_[4 * 4 * 4]; for (int k = 0; k < 16; k++) { po_[k * 4] = po_[k * 4 + 1] = po_[k * 4 + 2] = 255; po_[k * 4 + 3] = 255; } glGenTextures(1, &panOpTex); tex_upload(panOpTex, 4, 4, po_); }      // opaque_panels: outside the editor a panel is solid black (dst * (1 - 1)), so what stands behind it - the player, a lever - can't be seen through it
    if (!panSelTex) { static uint8_t px_[4 * 4 * 4]; for (int k = 0; k < 16; k++) { px_[k * 4] = 70; px_[k * 4 + 1] = 190; px_[k * 4 + 2] = 190; px_[k * 4 + 3] = 255; } glGenTextures(1, &panSelTex); tex_upload(panSelTex, 4, 4, px_); }
    if (!lampVbo) lamp_init();
    glBindBuffer(GL_ARRAY_BUFFER, lampVbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
    glUniform1f(sh->affineAmt, 0.0f); glUniform2f(sh->uvOffset, 0.0f, 0.0f);
    GLboolean bl_ = glIsEnabled(GL_BLEND);
    { int anyt_ = 0; for (int i = 0; i < g_npan; i++) if (g_pan[i].tex >= 0 && g_pan[i].tex < (int)nTex && texs[g_pan[i].tex]) anyt_ = 1;
      if (anyt_) { glDisable(GL_BLEND); glDepthMask(GL_TRUE); glUniform1f(sh->alphaCut, 0.33f);      // panel_texture: solid, tiled every 1.5 m
        for (int i = 0; i < g_npan; i++) { const Panel *P = &g_pan[i]; if (P->tex < 0 || P->tex >= (int)nTex || !texs[P->tex]) continue; if (g_pe_on && i == g_pan_sel && ((int)(tsec_hud * 4.0f) & 1)) continue;      // the picked one blinks while editing
            glBindTexture(GL_TEXTURE_2D, texs[P->tex]); if (g_nowrap_fix != 0) { glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); if (texClampNow) texClampNow[P->tex] = 1; }      /* wrap_fix: each tile shows its texture once (0..1), so clamp it: no row from the opposite edge */
            int nx_ = (int)ceilf(P->w / 1.5f), ny_ = (int)ceilf(P->h / 1.5f); if (nx_ < 1) nx_ = 1; if (ny_ < 1) ny_ = 1; if (nx_ > 40) nx_ = 40; if (ny_ > 40) ny_ = 40; float c_ = cosf(P->yaw), s_ = sinf(P->yaw);
            for (int ty_ = 0; ty_ < ny_; ty_++) for (int tx_ = 0; tx_ < nx_; tx_++) { float ox_ = ((tx_ + 0.5f) / nx_ - 0.5f) * P->w, oz_ = ((ty_ + 0.5f) / ny_ - 0.5f) * P->h; ldr_tint_wall(sh, pv, P->x + c_ * ox_, P->y + s_ * ox_, P->z + oz_, P->w / nx_, P->h / ny_, P->yaw); }
            if (g_nowrap_fix != 0) { glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT); if (texClampNow) texClampNow[P->tex] = 0; } } } }
    glEnable(GL_BLEND); glBlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_COLOR); glDepthMask(GL_FALSE); glUniform1f(sh->alphaCut, -1.0f);      // the shader writes alpha 1, so the panel darkens what is behind it with the colour instead: dst * (1 - colour)
    for (int pass = 0; pass < 2; pass++) {      // plain panels first, the selected one last
        glBindTexture(GL_TEXTURE_2D, pass ? panSelTex : tintTex);
        for (int i = 0; i < g_npan; i++) { int sel_ = g_pe_on && i == g_pan_sel; if (sel_ != pass) continue; const Panel *P = &g_pan[i]; if (P->tex >= 0 && !sel_) continue; ldr_tint_wall(sh, pv, P->x, P->y, P->z, P->w, P->h, P->yaw); }
    }
    glDepthMask(GL_TRUE); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glUniform1f(sh->alphaCut, 0.33f); if (!bl_) glDisable(GL_BLEND);
}

