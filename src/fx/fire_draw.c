// fx/fire_draw.c: draws beams, fire, glows and trails
static void beam_draw(const PS1Shader *sh, const float *pv, float fx, float fy) {      /* light_beams: called with additive blending on and depth writes off */
    if (g_bm_off > 0) return; int any_ = 0; for (int i = 0; i < BM_MAX; i++) if (g_bm[i].life > 0.0f) { any_ = 1; break; } if (!any_) return;
    if (!g_bm_ready) beam_tex_init();
    float m[16], wvp[16];
    for (int i = 0; i < BM_MAX; i++) { const BeamP *b = &g_bm[i]; if (b->life <= 0.0f) continue;
        float a = bm_alpha(b->age / b->life); int lv = (int)(a * 4.0f + 0.5f) - 1; if (lv < 0) continue; if (lv > 3) lv = 3;
        glBindTexture(GL_TEXTURE_2D, lbmTex[lv]); lamp_matrix(m, b->x, b->y, b->z, 0.07f * (0.6f + 0.4f * a), 0.75f, fx, fy); mat_mul(wvp, pv, m); glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6); }
}
static void fire_draw(const PS1Shader *sh, const float *pv, float fx, float fy) {
    int any = 0; for (int i = 0; i < FP_MAX; i++) if (g_fp[i].life > 0.0f) { any = 1; break; }
    for (int i = 0; i < GLOW_MAX && !any; i++) if (g_gl[i].life > 0.0f) any = 1;
    for (int i = 0; i < nPicks && !any; i++) if (!picks[i].taken) any = 1;
    for (int i = 0; i < TR_N && !any; i++) if (g_tr[i].n >= 2) any = 1;
    if (!any) return;
    if (!soulTex) soul_tex_init();
    if (!fireTex || !sparkTex) fire_tex_init();
    if (!glowTex) glow_tex_init();
    if (!lampVbo) lamp_init();
    float wvp[16], m[16];
    glUniform2f(sh->uvOffset, 0.0f, 0.0f); glUniform1f(sh->affineAmt, 0.0f);
    glBindBuffer(GL_ARRAY_BUFFER, lampVbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
    GLboolean bl_ = glIsEnabled(GL_BLEND); glEnable(GL_BLEND);      // glow_blend: the world is drawn with blending off, so the halo needs it switched on or its black rim paints a square
    glBlendFunc(GL_ONE, GL_ONE); glDepthMask(GL_FALSE); glUniform1f(sh->alphaCut, -1.0f); glUniform4f(sh->fogColor, 0.0f, 0.0f, 0.0f, 0.0f);      // glow_fix: additive, no cut-out, fog fades it to nothing
    for (int gp_ = 0; gp_ < 4; gp_++) {      // light_glow: 3 purple (the blood moon rats), 0 warm orange (fires), 1 cool blue (lanterns), 2 faint white (item souls)
    for (int i = 0; i < GLOW_MAX; i++) { const Glow *g = &g_gl[i]; if (g->life <= 0.0f || g->b != gp_) continue;
        float ph_ = g->x * 3.1f + g->y * 5.3f, fl = 1.0f + 0.09f * sinf(g_glow_t * 11.0f + ph_) + 0.06f * sinf(g_glow_t * 23.0f + ph_ * 1.7f) + 0.04f * sinf(g_glow_t * 4.3f + ph_ * 0.6f), fadein = g->life > 0.12f ? 1.0f : g->life / 0.12f, sz = g->r * fl * (0.6f + 0.4f * fadein);
        float hl_ = sqrtf(fx * fx + fy * fy), ox_ = hl_ > 1e-4f ? -fx / hl_ : 0.0f, oy_ = hl_ > 1e-4f ? -fy / hl_ : 0.0f, off_ = g->w ? 0.0f : fminf(sz * 0.3f, 0.5f);      // glow_pull: drawn a little toward the camera so a wall next to the light does not slice the halo into a hard-edged shape
        glBindTexture(GL_TEXTURE_2D, gp_ == 3 ? glowTexP : (gp_ == 2 ? glowTexW : (gp_ ? glowTexB : glowTex)));
        lamp_matrix(m, g->x + ox_ * off_, g->y + oy_ * off_, g->z, sz * 2.0f, sz * 2.0f, fx, fy); mat_mul(wvp, pv, m); glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6);
        if (g->r >= 0.8f && gp_ < 2) { float cs_ = sz * 0.75f * (0.92f + 0.08f * fl); glBindTexture(GL_TEXTURE_2D, gp_ ? glowTexD : glowTexC); lamp_matrix(m, g->x + ox_ * off_, g->y + oy_ * off_, g->z, cs_ * 2.0f, cs_ * 2.0f, fx, fy); mat_mul(wvp, pv, m); glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6); }      // the hot core
    }
    }
    glBindTexture(GL_TEXTURE_2D, soulTex);      // item_soul: each pickup is a small white flame hanging point down, wavering a little
    for (int i = 0; i < nPicks; i++) {
        const Pickup *pk = &picks[i]; if (pk->taken || fabsf(pk->x - g_plx) + fabsf(pk->y - g_ply) > 30.0f) continue;
        float ph_ = pk->x * 2.3f + pk->y * 4.1f, fl = 1.0f + 0.12f * sinf(g_glow_t * 8.0f + ph_) + 0.07f * sinf(g_glow_t * 17.0f + ph_ * 1.3f);
        lamp_matrix(m, pk->x, pk->y, pk->z + 0.5f + 0.05f * sinf(g_glow_t * 2.5f + ph_), 0.17f * (2.0f - fl), 0.30f * fl, fx, fy); mat_mul(wvp, pv, m);
        glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6);
    }
    if (g_drop.active && !strcasecmp(g_drop.map, cur_map) && fabsf(g_drop.x - g_plx) + fabsf(g_drop.y - g_ply) < 40.0f) {      // echo_soul: your dropped blood echoes - an item soul, but red, with a red glow
        float ph_ = g_drop.x * 1.7f + g_drop.y * 3.1f, fl = 1.0f + 0.12f * sinf(g_glow_t * 7.0f + ph_) + 0.07f * sinf(g_glow_t * 15.0f + ph_ * 1.3f), zb_ = g_drop.z + 0.55f + 0.06f * sinf(g_glow_t * 2.2f + ph_);
        glBindTexture(GL_TEXTURE_2D, glowTexR); lamp_matrix(m, g_drop.x, g_drop.y, zb_ + 0.05f, 1.5f * (0.9f + 0.1f * fl), 1.5f * (0.9f + 0.1f * fl), fx, fy); mat_mul(wvp, pv, m); glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindTexture(GL_TEXTURE_2D, soulTexR); lamp_matrix(m, g_drop.x, g_drop.y, zb_, 0.24f * (2.0f - fl), 0.42f * fl, fx, fy); mat_mul(wvp, pv, m); glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6);
    }
    beam_draw(sh, pv, fx, fy);
    if (!bl_) glDisable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE); glUniform1f(sh->alphaCut, 0.33f);
    for (int pass = 0; pass < 6; pass++) {      // flame_v2: 0-2 flame young / middle / old, 3 spark, 4 ember, 5 white ember (item souls)
        glBindTexture(GL_TEXTURE_2D, pass == 0 ? fireTex : (pass == 1 ? fireTexB : (pass == 2 ? fireTexC : (pass == 3 ? sparkTex : (pass == 4 ? emberTex : wEmberTex)))));
        for (int i = 0; i < FP_MAX; i++) {
            const FPart *q = &g_fp[i]; if (q->life <= 0.0f) continue;
            float k = q->life / q->max;
            int pq = q->k == 1 ? 3 : (q->k == 3 ? 5 : q->k == 2 ? 4 : (k > 0.62f ? 0 : (k > 0.3f ? 1 : 2))); if (pq != pass) continue;
            float sc = k > 0.85f ? 0.5f + (1.0f - k) * 3.3f : k / 0.85f;          // grows in, then shrinks away
            if (pass == 3) lamp_matrix(m, q->x, q->y, q->z, q->size * (0.4f + 0.6f * k), q->size * (0.4f + 0.6f * k), fx, fy);
            else if (pass >= 4) lamp_matrix(m, q->x, q->y, q->z, q->size * (0.5f + 0.5f * k), q->size * (0.5f + 0.5f * k), fx, fy);
            else lamp_matrix(m, q->x, q->y, q->z + q->size * 0.45f, q->size * (0.5f + 0.5f * sc), q->size * 1.5f * (0.35f + 0.65f * sc), fx, fy);
            mat_mul(wvp, pv, m);
            glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6);
        }
    }
    { int tany_ = 0; for (int k = 0; k < TR_N; k++) if (g_tr[k].n >= 2) tany_ = 1;
      if (tany_) {      /* boss_fx: the swipe ribbons */
        static int tro_ = -1; if (tro_ < 0) tro_ = fopen_exists("ux0:data/bbpsx/no_trails.txt") ? 1 : 0; if (tro_) goto trails_done;      /* no_trails.txt switches the ribbons off */
        if (!trailTex) trail_tex_init(); if (!trailVbo) { glGenBuffers(1, &trailVbo); glBindBuffer(GL_ARRAY_BUFFER, trailVbo); glBufferData(GL_ARRAY_BUFFER, TR_N * TR_P * 2 * 20, NULL, GL_DYNAMIC_DRAW); { static int lg_; if (!lg_) { lg_ = 1; maplog("trace: ribbon buffer made%s%s", "", ""); } } }
        GLboolean cf_ = glIsEnabled(GL_CULL_FACE); glDisable(GL_CULL_FACE); glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE); glUniform1f(sh->alphaCut, -1.0f);
        glBindTexture(GL_TEXTURE_2D, trailTex); glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, pv); glBindBuffer(GL_ARRAY_BUFFER, trailVbo);
        float cx_ = fx, cy_ = fy, cz_ = -0.35f, cl_ = sqrtf(cx_ * cx_ + cy_ * cy_ + cz_ * cz_); if (cl_ < 1e-4f) cl_ = 1.0f; cx_ /= cl_; cy_ /= cl_; cz_ /= cl_;
        for (int k = 0; k < TR_N; k++) { const Trail *t = &g_tr[k]; if (t->n < 2) continue; float tv[TR_P * 2 * 5]; int m_ = 0;
            for (int i = 0; i < t->n; i++) {
                int a_ = i < t->n - 1 ? i : i - 1, b_ = a_ + 1; float dx = t->x[b_] - t->x[a_], dy = t->y[b_] - t->y[a_], dz = t->z[b_] - t->z[a_];
                float sx = dy * cz_ - dz * cy_, sy = dz * cx_ - dx * cz_, sz = dx * cy_ - dy * cx_, sl = sqrtf(sx * sx + sy * sy + sz * sz); if (sl < 1e-4f) { sx = 0.0f; sy = 0.0f; sz = 1.0f; sl = 1.0f; } sx /= sl; sy /= sl; sz /= sl;
                float u = 1.0f - t->age[i] / TR_LIFE; if (u < 0.0f) u = 0.0f; float w = 0.085f * (0.3f + 0.7f * u);
                float *q = tv + m_ * 5; q[0] = t->x[i] - sx * w; q[1] = t->y[i] - sy * w; q[2] = t->z[i] - sz * w; q[3] = u; q[4] = 0.0f;
                q += 5; q[0] = t->x[i] + sx * w; q[1] = t->y[i] + sy * w; q[2] = t->z[i] + sz * w; q[3] = u; q[4] = 1.0f; m_ += 2; }
            glBufferSubData(GL_ARRAY_BUFFER, k * TR_P * 2 * 20, m_ * 20, tv); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)(size_t)(k * TR_P * 2 * 20)); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)(size_t)(k * TR_P * 2 * 20 + 12)); glDrawArrays(GL_TRIANGLE_STRIP, 0, m_); }
        glBindBuffer(GL_ARRAY_BUFFER, lampVbo); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
        glUniform1f(sh->alphaCut, 0.33f); if (cf_) glEnable(GL_CULL_FACE); if (!bl_) glDisable(GL_BLEND);
      } }
    trails_done:;
    glDepthMask(GL_TRUE); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}
