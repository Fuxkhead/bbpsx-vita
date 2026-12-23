// bosses/fog_gates.c: fog sheets and gates
static void fog_sheet_draw_y(const PS1Shader *sh, const float *pv, float tsec, float fog, float wx, float wy, float whw, float wz, float yaw) {      // yaw: the sheet's width runs along (cos, sin)
    if (fog < 0.02f) return;
    if (!lampVbo) lamp_init();
    if (!fogTex) {      /* fog_real: the original fog texture; thicker towards the bottom rows, as the old noise was */
        static uint8_t px[64 * 64 * 4];
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
            const uint8_t *c = g_fogrep + (y * 64 + x) * 3; int i = (y * 64 + x) * 4; float lum = c[0] * 0.3f + c[1] * 0.59f + c[2] * 0.11f, thr = 215.0f - (float)y * (75.0f / 63.0f);
            px[i] = c[0]; px[i + 1] = c[1]; px[i + 2] = c[2]; px[i + 3] = lum > thr ? 255 : 0;
        }
        glGenTextures(1, &fogTex); tex_upload(fogTex, 64, 64, px);
    }
    glBindBuffer(GL_ARRAY_BUFFER, lampVbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
    glUniform1f(sh->affineAmt, 0.0f); glBindTexture(GL_TEXTURE_2D, fogTex);
    float h = g_fogsheet_h * fog, w = 2.0f * whw;
    for (int L = 0; L < 2; L++) {
        glUniform2f(sh->uvOffset, tsec * (L ? -0.045f : 0.03f), tsec * (L ? 0.02f : -0.012f));
        float m[16], wvp[16]; memset(m, 0, sizeof m);
        float cy_ = cosf(yaw), sy_ = sinf(yaw); m[0] = w * cy_; m[1] = w * sy_; m[4] = -sy_; m[5] = cy_; m[10] = h; m[12] = wx - sy_ * L * 0.07f; m[13] = wy + cy_ * L * 0.07f; m[14] = wz + h * 0.5f; m[15] = 1.0f;
        mat_mul(wvp, pv, m); glUniformMatrix4fv(sh->wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6);
    }
    glUniform2f(sh->uvOffset, 0.0f, 0.0f);
}
static void fog_sheet_draw(const PS1Shader *sh, const float *pv, float tsec, float fog, float wx, float wy, float whw, float wz) { fog_sheet_draw_y(sh, pv, tsec, fog, wx, wy, whw, wz, 0.0f); }
static void boss_fog_draw(const PS1Shader *sh, const float *pv, float tsec) { fog_sheet_draw(sh, pv, tsec, BS.fog, BOSS_WALL_X, BOSS_WALL_Y, BOSS_WALL_HW, BS.wallz); }

// ---- the Cleric Beast's fog gate (the map's BP_FogWall_2 across the entry, behind the player start): closes once you walk in, opens when the beast is dead
#define CB_WALL_X   (-25.012f)
#define CB_WALL_Y   9.814f
#define CB_WALL_HW  2.38f
static float g_cb_fog = 0.0f, g_cb_z = 0.0f, g_cb_dh = 8.5f;      // g_cb_dh: how tall the fog sheet stands (the archway is much taller than the old 3.4 m); ux0:data/bbpsx/cb_gate_h.txt overrides it
static void cb_gate_update(const Player *pl, float dt) {
    if (!cb_map()) { g_cb_fog = 0.0f; return; }
    { static int ld_ = 0; if (!ld_) { ld_ = 1; FILE *hf_ = fopen("ux0:data/bbpsx/cb_gate_h.txt", "r"); if (hf_) { float v_; if (fscanf(hf_, "%f", &v_) == 1 && v_ > 1.0f && v_ < 30.0f) g_cb_dh = v_; fclose(hf_); } } }
    if (!g_cb_shut && !g_cb_open && fabsf(pl->x - CB_WALL_X) < CB_WALL_HW && pl->y > CB_WALL_Y + 1.8f && pl->y < CB_WALL_Y + 8.0f) { g_cb_shut = 1; maplog("cleric gate: shut behind the player%s%s", "", ""); }
    float tg = (g_cb_shut && !g_cb_open) ? 1.0f : 0.0f;
    g_cb_fog += (tg > g_cb_fog ? 1.0f : -1.0f) * 1.2f * dt; if (g_cb_fog > 1.0f) g_cb_fog = 1.0f; if (g_cb_fog < 0.0f) g_cb_fog = 0.0f; if (fabsf(tg - g_cb_fog) < 0.02f) g_cb_fog = tg;
}
static void cb_gate_wall(Player *pl) {
    if (!cb_map() || g_cb_fog < 0.5f) return;
    if (fabsf(pl->x - CB_WALL_X) < CB_WALL_HW + 0.8f && pl->y < CB_WALL_Y + 0.45f && pl->y > CB_WALL_Y - 0.6f) pl->y = CB_WALL_Y + 0.45f;
}

// ---- gilbert_fog / gehrman_fog: fog gates for the other two bosses
#define GB_WALL_X   2.5f       /* BP_FogWall_2 in Gilbert's cabin */
#define GB_WALL_Y   25.0f
#define GB_WALL_HW  2.38f
static float g_gb_fog = 0.0f, g_gb_z = 0.0f, g_gb_dhw = 1.2f, g_gb_dh = 5.2f; static int g_gb_shut = 0;      /* gb_gate_look: how wide / tall Gilbert's fog sheet is drawn (gb_gate.txt: half width, height) - the wall that stops you is unchanged */
static void gb_gate_update(const Player *pl, float dt) {      // Gilbert: shuts behind you once you walk in; opens when he is dead
    if (!gb_map()) { g_gb_fog = 0.0f; return; }
    if (!g_gb_shut && GB_ALIVE && fabsf(pl->x - GB_WALL_X) < GB_WALL_HW && pl->y > GB_WALL_Y + 1.8f && pl->y < GB_WALL_Y + 30.0f) { g_gb_shut = 1; maplog("gilbert gate: shut behind the player%s%s", "", ""); }
    float tg = (g_gb_shut && GB_ALIVE) ? 1.0f : 0.0f;
    g_gb_fog += (tg > g_gb_fog ? 1.0f : -1.0f) * 1.2f * dt; if (g_gb_fog > 1.0f) g_gb_fog = 1.0f; if (g_gb_fog < 0.0f) g_gb_fog = 0.0f; if (fabsf(tg - g_gb_fog) < 0.02f) g_gb_fog = tg;
}
static void gb_gate_wall(Player *pl) {
    if (!gb_map() || g_gb_fog < 0.5f) return;
    if (fabsf(pl->x - GB_WALL_X) < GB_WALL_HW + 0.8f && pl->y < GB_WALL_Y + 0.45f && pl->y > GB_WALL_Y - 0.6f) pl->y = GB_WALL_Y + 0.45f;
}
static float g_ghg[5], g_gh_fog = 0.0f; static int g_ghg_ok = 0, g_ghg_side = 0;      // Gehrman: the Dream's one locked door (x, y, forward x, forward y, floor z)
static void gh_gate_find(void) {
    g_ghg_ok = 0; g_gh_fog = 0.0f; g_ghg_side = 0;
    if (strcasecmp(cur_map, "huntersdream")) return;
    for (int i = 0; i < nDoors; i++) if (doors_[i].st >= 2 && doors_[i].st != 255 && doors_[i].st < 6) {
        float l = hypotf(doors_[i].afx, doors_[i].afy); if (l < 0.01f) continue;
        float gz; g_ghg[0] = doors_[i].cx; g_ghg[1] = doors_[i].cy; g_ghg[2] = doors_[i].afx / l; g_ghg[3] = doors_[i].afy / l;
        g_ghg[4] = cw_floor(&world, doors_[i].cx, doors_[i].cy, doors_[i].zc + 1.0f, &gz) ? gz : doors_[i].zc - 1.0f; g_ghg_ok = 1;
        { char t[120]; snprintf(t, sizeof t, "gehrman gate: door at %.1f %.1f facing %.2f %.2f, floor %.1f", g_ghg[0], g_ghg[1], g_ghg[2], g_ghg[3], g_ghg[4]); maplog("%s%s", t, ""); }
        break;
    }
}
#define GH_GATE_HW 2.4f
static void gh_gate_update(const Player *pl, float dt) {      // fog across the gate while the fight is on
    g_gh_fog = 0.0f; g_ghg_side = 0; (void)pl; (void)dt; return;      // gh_nogate: Gehrman's fog gate is gone for good
    if (!g_ghg_ok || !gh_map()) { g_gh_fog = 0.0f; return; }
    float tg = (BS.fight && BS.sub != SUB_DEAD) ? 1.0f : 0.0f;
    g_gh_fog += (tg > g_gh_fog ? 1.0f : -1.0f) * 1.2f * dt; if (g_gh_fog > 1.0f) g_gh_fog = 1.0f; if (g_gh_fog < 0.0f) g_gh_fog = 0.0f; if (fabsf(tg - g_gh_fog) < 0.02f) g_gh_fog = tg;
    float arena = ((GH_X - g_ghg[0]) * g_ghg[2] + (GH_Y - g_ghg[1]) * g_ghg[3]) > 0.0f ? 1.0f : -1.0f;
    float sa = ((pl->x - g_ghg[0]) * g_ghg[2] + (pl->y - g_ghg[1]) * g_ghg[3]) * arena;
    if (tg < 0.5f && g_gh_fog < 0.02f) { g_ghg_side = 0; return; }      // gh_gate_fix: no fight, no fog: nothing is remembered about which side you were on
    if (sa > 0.45f) g_ghg_side = 1; else if (sa < -0.6f) g_ghg_side = -1;
}
static void gh_gate_wall(Player *pl) {      // you can walk in through the fog, never back out
    (void)pl; return;      // gh_nogate
    if (!g_ghg_ok || g_gh_fog < 0.5f || g_ghg_side != 1) return;
    float arena = ((GH_X - g_ghg[0]) * g_ghg[2] + (GH_Y - g_ghg[1]) * g_ghg[3]) > 0.0f ? 1.0f : -1.0f;
    float dx = pl->x - g_ghg[0], dy = pl->y - g_ghg[1], sa = (dx * g_ghg[2] + dy * g_ghg[3]) * arena, al = -dx * g_ghg[3] + dy * g_ghg[2];
    if (fabsf(al) < GH_GATE_HW + 0.8f && sa < 0.45f && sa > -0.6f) { float k = (0.45f - sa) * arena; pl->x += g_ghg[2] * k; pl->y += g_ghg[3] * k; static int lg_ = 0; if (!lg_) { lg_ = 1; maplog("gehrman gate: pushed you back (side %d)%s", g_ghg_side == 1 ? "in" : "out", ""); } }
}

