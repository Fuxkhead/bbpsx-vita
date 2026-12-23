// combat/guns.c: pistol shots, fire damage
// a pistol shot from the player along `face`; `prefer` is the locked target (auto-aim). Returns the enemy hit, -1 for none; *parry = 1 if it staggered one.
static int gun_fire(const Player *pl, float face, int prefer, int *parry) {
    float ox = pl->x, oy = pl->y, oz = pl->z + 1.3f, dx = cosf(face), dy = sinf(face), bt = GUN_RANGE; int best = -1;
    *parry = 0;
    for (int i = 0; i < NUM_ENEMIES; i++) {
        const Enemy *e = &ENS[i];
        if (e->state == E_DEAD) continue;
        float ex = e->p.x - ox, ey = e->p.y - oy, t = ex * dx + ey * dy, lat = fabsf(-ex * dy + ey * dx);
        if (t < 0.3f || t >= bt || lat > (i == prefer ? 2.5f : 0.7f)) continue;
        float o[3] = { ox, oy, oz }, v[3] = { ex, ey, e->p.z + e->cz - oz }, th, l3 = sqrtf(ex * ex + ey * ey + v[2] * v[2]);
        v[0] /= l3; v[1] /= l3; v[2] /= l3;
        if (cw_raycast(&world, o, v, l3 - 0.4f, &th)) continue;       // wall in the way
        best = i; bt = t;
    }
    if (best >= 0) {
        ECUR = &ENS[best]; g_blood_gun = 1;
        if (((EN.type == 0 || EN.type == 5 || (EN.type >= 8 && EN.type <= 10)) && EN.state == E_ATTACK && EN.st < EN.sdur * PARRY_WINDOW * (wpn_l() == 7 ? 1.5f : (wpn_l() == 6 ? 1.045f : 1.0f))) || (EN.type == 4 && boss_parryable())) { enemy_stagger(); enemy_hurt(GUN_DMG * (wpn_l() == 6 ? WPN[5].mult * g_gmul : wpn_lmult()) * 0.3f); *parry = 1; }      // shotgun_parry: the Double Barrel Shotgun has a 50% wider parry window
        else enemy_hurt(GUN_DMG * wpn_lmult());
        g_blood_gun = 0;
    }
    return best;
}

static int gun_fire_free(const Player *pl, int *parry) {      // free_aim: the shot follows the camera's centre ray, so it can go any direction (up / down included)
    float o[3] = { g_cam_e[0], g_cam_e[1], g_cam_e[2] }, d[3] = { g_cam_f[0], g_cam_f[1], g_cam_f[2] }, bt = GUN_RANGE + 4.0f; int best = -1; *parry = 0;
    float tmin = (pl->x - o[0]) * d[0] + (pl->y - o[1]) * d[1] + (pl->z + 1.3f - o[2]) * d[2]; if (tmin < 0.5f) tmin = 0.5f;      // nothing between the camera and the Hunter
    for (int i = 0; i < NUM_ENEMIES; i++) {
        const Enemy *e = &ENS[i]; if (e->state == E_DEAD) continue;
        float cx = e->p.x - o[0], cy = e->p.y - o[1], cz = e->p.z + e->cz - o[2], t = cx * d[0] + cy * d[1] + cz * d[2];
        if (t < tmin || t >= bt) continue;
        float qx = cx - d[0] * t, qy = cy - d[1] * t, qz = cz - d[2] * t, r = e->type == 4 ? 1.1f : 0.6f;
        if (qx * qx + qy * qy + qz * qz > r * r) continue;
        float v[3] = { cx, cy, cz }, th, l3 = sqrtf(cx * cx + cy * cy + cz * cz); if (l3 < 0.01f) continue;
        v[0] /= l3; v[1] /= l3; v[2] /= l3;
        if (cw_raycast(&world, o, v, l3 - 0.4f, &th)) continue;
        best = i; bt = t;
    }
    if (best >= 0) {
        ECUR = &ENS[best]; g_blood_gun = 1;
        if (((EN.type == 0 || EN.type == 5 || (EN.type >= 8 && EN.type <= 10)) && EN.state == E_ATTACK && EN.st < EN.sdur * PARRY_WINDOW * (wpn_l() == 7 ? 1.5f : (wpn_l() == 6 ? 1.045f : 1.0f))) || (EN.type == 4 && boss_parryable())) { enemy_stagger(); enemy_hurt(GUN_DMG * (wpn_l() == 6 ? WPN[5].mult * g_gmul : wpn_lmult()) * 0.3f); *parry = 1; }
        else enemy_hurt(GUN_DMG * wpn_lmult());
        g_blood_gun = 0;
    }
    return best;
}
static int fire_vuln(const Enemy *e) { return EN_BEAST(e->type) || e->type == 1 || e->type == 2 || (e->type == 4 && bb_map()); }      // fire_weak: beasts and animals (werewolves, dogs, pigs, rats, crows ...) plus the Cleric Beast and Gilbert take 1.5x fire damage
static void fire_hurt(Enemy *e, float dmg, int dot) { ECUR = e; g_blood_gun = 1; g_fire_dot = dot; enemy_hurt((fire_vuln(e) ? dmg * 1.5f : dmg) * g_amul); g_fire_dot = 0; g_blood_gun = 0; }      // callers put ECUR / CUR back (arcane scales every fire hit: papers, Molotovs, burning, torch)
static void paper_bonus(float base) {      /* fire / lightning paper: a strike lands extra elemental damage (nothing between strikes) */
    if (g_paper_t <= 0.0f || EN.state == E_DEAD || EN.hp <= 0.0f || EN_NPC(EN.type) && !EN.hostile) return;
    if (g_paper_kind == 1) { fire_hurt(ECUR, base * 0.45f, 0); for (int k = 0; k < 8; k++) ember_spawn(EN.p.x + (frand() - 0.5f) * 0.5f, EN.p.y + (frand() - 0.5f) * 0.5f, EN.p.z + EN.cz * (0.5f + frand()), 0.12f); glow_add(EN.p.x, EN.p.y, EN.p.z + EN.cz, 1.6f); }
    else { enemy_hurt(base * 0.5f * g_amul); for (int k = 0; k < 10; k++) spark_spawn(EN.p.x + (frand() - 0.5f) * 0.4f, EN.p.y + (frand() - 0.5f) * 0.4f, EN.p.z + EN.cz * (0.5f + frand()), 0.2f); glow_add_c(EN.p.x, EN.p.y, EN.p.z + EN.cz, 1.6f, 1); }
}
static void ignite(Enemy *e, float secs) {      // set a creature alight (or keep it burning for longer)
    if (e->state == E_DEAD || EN_NPC(e->type)) return;
    if (e->burn_t <= 0.0f) { e->burn_tick = 0.0f; for (int k = 0; k < 4; k++) ember_spawn(e->p.x + (frand() - 0.5f) * 0.7f, e->p.y + (frand() - 0.5f) * 0.7f, e->p.z + e->cz * (0.4f + frand() * 1.3f), 0.1f); }      // burn_embers: a burst of embers when it catches
    if (e->burn_t < secs) e->burn_t = secs;
}
static int flame_burn(const Player *pl, float face, float dmg) {          // the flamesprayer's stream: hurts everything in a narrow cone in front of the Hunter
    float ox = pl->x, oy = pl->y, dx = cosf(face), dy = sinf(face); int hits = 0;
    for (int i = 0; i < NUM_ENEMIES; i++) {
        const Enemy *e = &ENS[i]; if (e->state == E_DEAD) continue;
        float ex = e->p.x - ox, ey = e->p.y - oy, t = ex * dx + ey * dy, lat = fabsf(-ex * dy + ey * dx);
        if (t < 0.2f || t > 3.4f || lat > 0.55f + t * 0.22f || fabsf(e->p.z - pl->z) > 2.2f) continue;
        float o[3] = { ox, oy, pl->z + 1.2f }, v[3] = { ex, ey, e->p.z + e->cz - o[2] }, th, l3 = sqrtf(ex * ex + ey * ey + v[2] * v[2]);
        if (l3 > 0.01f) { v[0] /= l3; v[1] /= l3; v[2] /= l3; if (cw_raycast(&world, o, v, l3 - 0.4f, &th)) continue; }
        fire_hurt(&ENS[i], dmg, 0); ignite(&ENS[i], 3.0f); hits++;
    }
    return hits;
}

