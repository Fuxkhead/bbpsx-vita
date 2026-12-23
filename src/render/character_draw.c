// render/character_draw.c: draws a skinned character
/* object_blur: per-object motion blur. While the scene's characters are drawn each one is noted (g_obr). After the scene, ob_apply() draws every noted character again with a velocity shader, writing how far each of its pixels moved since the last frame into the picture's ALPHA channel only (depth-tested against the scene, so a creature behind a wall leaves no trace), and then blurs the picture along those directions. Everything that is not a character stays sharp. */
typedef struct { Char *c; float x, y, z, f; float pv[16]; } ObRec;
static ObRec g_obr[16]; static int g_ob_n = 0, g_ob_rec = 0, g_vel_on = 0, g_ob_lvl = 0, g_ob_bad = 0;
static const float *g_vel_prev; static float g_vel_pp[4]; static GLint g_vel_wvpP = -1;
static void ob_record(const float *pv, float x, float y, float z, float face) {
    if (g_ob_n >= 16 || !CUR || !CUR->skinned || CUR->nV == 0 || CUR->nV > 20000) return;
    for (int i = 0; i < g_ob_n; i++) if (g_obr[i].c == CUR) return;
    ObRec *r = &g_obr[g_ob_n++]; r->c = CUR; r->x = x; r->y = y; r->z = z; r->f = face; memcpy(r->pv, pv, sizeof r->pv);
}

// Draws the posed Hunter with the PS1 shader. pv = projection * view (column-major).
static int g_in_chair = 0;      // gi_intro: drawing the wheelchair (the camera rig's own mesh is skipped)
static void draw_hunter_ps1(const PS1Shader *sh, const float *pv, float x, float y, float z, float face) {
    if (g_ob_rec && !g_vel_on) ob_record(pv, x, y, z, face);
    float c = cosf(face), s = sinf(face), my_ = (CUR == &HUNT && g_lefty) ? -1.0f : 1.0f;      // left_hand: the model's side axis is flipped
    float model[16] = { c, s, 0, 0,  -s * my_, c * my_, 0, 0,  0, 0, 1, 0,  x, y, z, 1 };
    float wvp[16];
    mat_mul(wvp, pv, model);
    glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wvp);
    if (sh->uvOffset >= 0) glUniform2f(sh->uvOffset, 0.0f, 0.0f);
    if (sh->affineAmt >= 0) glUniform1f(sh->affineAmt, 0.0f);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, H.skinned);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (const char *)H.skinned + 12);
    if (g_vel_on) { float cp_ = cosf(g_vel_pp[3]), sp_ = sinf(g_vel_pp[3]); float mp_[16] = { cp_, sp_, 0, 0,  -sp_ * my_, cp_ * my_, 0, 0,  0, 0, 1, 0,  g_vel_pp[0], g_vel_pp[1], g_vel_pp[2], 1 }; float wp_[16]; mat_mul(wp_, pv, mp_); glUniformMatrix4fv(g_vel_wvpP, 1, GL_FALSE, wp_); glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 20, g_vel_prev); }
    for (uint32_t i = 0; i < H.nS; i++) {
        if (g_in_chair && H.sec[i].flag == 0) continue;
        if (H.sec[i].flag == 99 || (H.sec[i].flag == 3 && !H.show_alt)) continue;      // note_open: a messenger's open note
        if (H.sec[i].flag >= 10 && H.sec[i].flag <= 14 && g_mhat != (int)H.sec[i].flag - 9) continue; if (H.sec[i].flag >= 5 && H.sec[i].flag <= 8 && !((H.mw_show >> (H.sec[i].flag - 5)) & 1)) continue;      // messenger_hats: only the worn hat
        if (H.sec[i].flag == 2 && (H.show_alt || !H.show_pistol || (CUR == &HUNT && (wpn_l() != 5 || g_pistol_ext)))) continue;      // the pistol: only while firing, and only when it is the left-hand weapon
        if (H.hide_w && (int)i >= H.wsec_lo && (int)i <= H.wsec_i) continue;
        if (i == 0 && CUR == &HUNT && g_att[1] > 0 && g_att_has[1][g_att[1]]) continue;
        if (i == 5 && CUR == &HUNT && g_att[0] > 0 && g_att_has[0][g_att[0]]) continue;
        const uint16_t *src = H.idx + H.sec[i].start; int scnt = (int)H.sec[i].count;
        if (CUR == &HUNT && (g_att[0] == 1 || g_att[0] == 2 || g_att[0] == 3) && g_att_has[0][g_att[0]] && (i == 1 || i == 3 || i == 4)) { src = hood_idx((int)i, &scnt); if (scnt <= 0) continue; }      // hooded hats: only the skull and hair are dropped
        if (H.sec[i].flag >= 16 && !wsec_vis(H.sec[i].flag - 16)) continue;
        glBindTexture(GL_TEXTURE_2D, H.tex[H.sec[i].tex]);
        glDrawElements(GL_TRIANGLES, scnt, GL_UNSIGNED_SHORT, src);
    }
}

// the body crumbling away: only a fraction `keep` (0..1) of its triangles are drawn, the same ones every frame, so it breaks up piece by piece
static void draw_hunter_ps1_part(const PS1Shader *sh, const float *pv, float x, float y, float z, float face, float keep) {
    if (keep >= 0.999f) { draw_hunter_ps1(sh, pv, x, y, z, face); return; }
    if (keep <= 0.001f) return;
    float c = cosf(face), s = sinf(face), my_ = (CUR == &HUNT && g_lefty) ? -1.0f : 1.0f;
    float model[16] = { c, s, 0, 0,  -s * my_, c * my_, 0, 0,  0, 0, 1, 0,  x, y, z, 1 }, wvp[16];
    mat_mul(wvp, pv, model);
    glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wvp); glUniform2f(sh->uvOffset, 0.0f, 0.0f); glUniform1f(sh->affineAmt, 0.0f);
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, H.skinned); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (const char *)H.skinned + 12);
    static uint16_t tmp[60000];
    for (uint32_t i = 0; i < H.nS; i++) {
        if (H.sec[i].flag == 99 || (H.sec[i].flag == 3 && !H.show_alt)) continue;      // note_open: a messenger's open note
        if (H.sec[i].flag >= 10 && H.sec[i].flag <= 14 && g_mhat != (int)H.sec[i].flag - 9) continue; if (H.sec[i].flag >= 5 && H.sec[i].flag <= 8 && !((H.mw_show >> (H.sec[i].flag - 5)) & 1)) continue;      // messenger_hats: only the worn hat
        if (H.sec[i].flag == 2 && (H.show_alt || !H.show_pistol || (CUR == &HUNT && (wpn_l() != 5 || g_pistol_ext)))) continue;      // the pistol: only while firing, and only when it is the left-hand weapon
        if (H.hide_w && (int)i >= H.wsec_lo && (int)i <= H.wsec_i) continue;
        if (i == 0 && CUR == &HUNT && g_att[1] > 0 && g_att_has[1][g_att[1]]) continue;
        if (i == 5 && CUR == &HUNT && g_att[0] > 0 && g_att_has[0][g_att[0]]) continue;
        const uint16_t *src = H.idx + H.sec[i].start; int scnt = (int)H.sec[i].count;
        if (CUR == &HUNT && (g_att[0] == 1 || g_att[0] == 2 || g_att[0] == 3) && g_att_has[0][g_att[0]] && (i == 1 || i == 3 || i == 4)) { src = hood_idx((int)i, &scnt); if (scnt <= 0) continue; }      // hooded hats: only the skull and hair are dropped
        if (H.sec[i].flag >= 16 && !wsec_vis(H.sec[i].flag - 16)) continue;
        uint32_t n = 0, ntri = (uint32_t)scnt / 3;
        for (uint32_t t = 0; t < ntri && n + 3 <= 60000; t++) {
            uint32_t hsh = ((uint32_t)(H.sec[i].start / 3 + t) * 2654435761u) >> 20;          // 0..4095, fixed per triangle
            if (hsh < (uint32_t)(keep * 4096.0f)) { const uint16_t *q = src + t * 3; tmp[n++] = q[0]; tmp[n++] = q[1]; tmp[n++] = q[2]; }
        }
        if (!n) continue;
        glBindTexture(GL_TEXTURE_2D, H.tex[H.sec[i].tex]);
        glDrawElements(GL_TRIANGLES, (GLsizei)n, GL_UNSIGNED_SHORT, tmp);
    }
}

// Same for the plain fixed-function renderer (fallback). Expects the view matrix to be loaded.
static void draw_hunter_ffp(float x, float y, float z, float face) {
    float c = cosf(face), s = sinf(face), my_ = (CUR == &HUNT && g_lefty) ? -1.0f : 1.0f;
    float model[16] = { c, s, 0, 0,  -s * my_, c * my_, 0, 0,  0, 0, 1, 0,  x, y, z, 1 };
    glPushMatrix();
    glMultMatrixf(model);
    glEnable(GL_TEXTURE_2D);
    glColor4f(1, 1, 1, 1);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glVertexPointer(3, GL_FLOAT, 20, H.skinned);
    glTexCoordPointer(2, GL_FLOAT, 20, (const char *)H.skinned + 12);
    for (uint32_t i = 0; i < H.nS; i++) {
        if (H.sec[i].flag == 99 || (H.sec[i].flag == 3 && !H.show_alt)) continue;      // note_open: a messenger's open note
        if (H.sec[i].flag >= 10 && H.sec[i].flag <= 14 && g_mhat != (int)H.sec[i].flag - 9) continue; if (H.sec[i].flag >= 5 && H.sec[i].flag <= 8 && !((H.mw_show >> (H.sec[i].flag - 5)) & 1)) continue;      // messenger_hats: only the worn hat
        if (H.sec[i].flag == 2 && (H.show_alt || !H.show_pistol || (CUR == &HUNT && (wpn_l() != 5 || g_pistol_ext)))) continue;      // the pistol: only while firing, and only when it is the left-hand weapon
        if (H.hide_w && (int)i >= H.wsec_lo && (int)i <= H.wsec_i) continue;
        if (i == 0 && CUR == &HUNT && g_att[1] > 0 && g_att_has[1][g_att[1]]) continue;
        if (i == 5 && CUR == &HUNT && g_att[0] > 0 && g_att_has[0][g_att[0]]) continue;
        const uint16_t *src = H.idx + H.sec[i].start; int scnt = (int)H.sec[i].count;
        if (CUR == &HUNT && (g_att[0] == 1 || g_att[0] == 2 || g_att[0] == 3) && g_att_has[0][g_att[0]] && (i == 1 || i == 3 || i == 4)) { src = hood_idx((int)i, &scnt); if (scnt <= 0) continue; }      // hooded hats: only the skull and hair are dropped
        if (H.sec[i].flag >= 16 && !wsec_vis(H.sec[i].flag - 16)) continue;
        glBindTexture(GL_TEXTURE_2D, H.tex[H.sec[i].tex]);
        glDrawElements(GL_TRIANGLES, scnt, GL_UNSIGNED_SHORT, src);
    }
    glPopMatrix();
}

