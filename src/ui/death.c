// ui/death.c: YOU DIED screen
// ------------------------------------------------------------------ YOU DIED screen
#define DEATH_TEXT_AT   0.9f   /* s after dying: the banner starts to appear */
#define DEATH_BLACK_AT  3.6f   /* s: fade to black starts */
#define DEATH_TOTAL     4.8f   /* s: respawn */
static const char *DEATH_GLYPH[6][7] = {
    { "X...X", "X...X", ".X.X.", "..X..", "..X..", "..X..", "..X.." },     /* Y */
    { ".XXX.", "X...X", "X...X", "X...X", "X...X", "X...X", ".XXX." },     /* O */
    { "X...X", "X...X", "X...X", "X...X", "X...X", "X...X", ".XXX." },     /* U */
    { "XXXX.", "X...X", "X...X", "X...X", "X...X", "X...X", "XXXX." },     /* D */
    { "XXXXX", "..X..", "..X..", "..X..", "..X..", "..X..", "XXXXX" },     /* I */
    { "XXXXX", "X....", "X....", "XXXX.", "X....", "X....", "XXXXX" },     /* E */
};
static void draw_death(float t, float came_back) {
    float dark = t < 0 ? 0.0f : (t / 1.6f > 1.0f ? 1.0f : t / 1.6f) * 0.72f;
    float banner = (t - DEATH_TEXT_AT) / 1.3f; banner = banner < 0 ? 0 : (banner > 1 ? 1 : banner);
    float black = t > DEATH_BLACK_AT ? (t - DEATH_BLACK_AT) / (DEATH_TOTAL - DEATH_BLACK_AT) : 0.0f; if (black > 1.0f) black = 1.0f;
    if (came_back > 0.0f) black = came_back;
    glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrthof(0, RES_W, RES_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glEnableClientState(GL_VERTEX_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    if (dark > 0.0f) hud_rect(-10, -10, RES_W + 20, RES_H + 20, 0.10f, 0.0f, 0.0f, dark);
    if (banner > 0.0f) {
        float cy = RES_H * 0.5f, bh = RES_H * 0.24f;
        hud_rect(-10, cy - bh * 0.5f, RES_W + 20, bh, 0.0f, 0.0f, 0.0f, 0.62f * banner);
        float sc = RES_H * 0.02f * (1.0f + 0.07f * banner);              // the letters creep larger while they fade in
        big_text(1, RES_W * 0.5f, cy, RES_W * 0.40f * (1.0f + 0.07f * banner), 0.62f, 0.04f, 0.04f, banner);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisable(GL_TEXTURE_2D);
    }
    if (black > 0.0f) hud_rect(-10, -10, RES_W + 20, RES_H + 20, 0, 0, 0, black);
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
    glColor4f(1, 1, 1, 1);
    glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D); glEnableClientState(GL_TEXTURE_COORD_ARRAY); glEnable(GL_DEPTH_TEST); glEnable(GL_FOG); glEnable(GL_ALPHA_TEST);
}
