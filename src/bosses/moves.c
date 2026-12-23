// bosses/moves.c: panel files, boss move tables
static const char *def_text(const char *const (*t)[2], const char *map) { for (int i = 0; t[i][0]; i++) if (!strcasecmp(t[i][0], map)) return t[i][1]; return NULL; }
static int pan_tex_resolve(const char *map, const char *name); static int pan_tex_ident(int tex, char *map, size_t mn, char *name, size_t nn);
static void pan_save(const char *map) {
    char p[160]; pan_path(p, sizeof p, map); FILE *f = fopen(p, "w"); if (!f) return;
    for (int i = 0; i < g_npan; i++) { char m_[48], n_[64]; const Panel *P = &g_pan[i]; fprintf(f, "%.3f %.3f %.3f %.3f %.3f %.4f", P->x, P->y, P->z, P->w, P->h, P->yaw);
        if (P->tex >= 0 && pan_tex_ident(P->tex, m_, sizeof m_, n_, sizeof n_)) fprintf(f, " -2 %s %s\n", m_, n_); else fprintf(f, " %d\n", P->tex >= 0 ? P->tex : -1); }
    fclose(f);
}
static void pan_parse(const char *ln) {
    if (g_npan >= PAN_MAX) return; Panel q; int tx = -1; char m_[48], n_[64]; int c = sscanf(ln, "%f %f %f %f %f %f %d %47s %63s", &q.x, &q.y, &q.z, &q.w, &q.h, &q.yaw, &tx, m_, n_);
    if (c < 6) return; q.tex = -1; if (c >= 7) { if (tx == -2 && c >= 9) q.tex = pan_tex_resolve(m_, n_); else if (tx >= 0 && tx < (int)nTex) q.tex = tx; }
    g_pan[g_npan++] = q;
}
static void pan_load(const char *map) {
    g_npan = 0; g_pan_sel = 0; char p[160]; pan_path(p, sizeof p, map); FILE *f = fopen(p, "r");
    if (f) { char ln[200]; while (fgets(ln, sizeof ln, f)) pan_parse(ln); fclose(f); return; }
    const char *d = def_text(PAN_DEF, map); if (!d) return;      // no file on the card: the panels baked into the game
    while (*d) { char ln[200]; size_t n = 0; while (*d && *d != '\n' && n < sizeof ln - 1) ln[n++] = *d++; ln[n] = 0; if (*d == '\n') d++; pan_parse(ln); }
}

static const BDef BD0[] = {            // phase 0: axe folded
    {"1HSwingDiag1", 0, 2.8f, 3, 22, 0}, {"1HSwingBehind", 0, 2.6f, 1, 20, BF_BEHIND}, {"1H2HitCombo", 0, 3.0f, 3, 18, 0}, {"1H3HitCombo", 0, 3.2f, 2, 18, 0},
    {"1HDashSwingDiag", 2.6f, 9, 3, 24, BF_GAP}, {"1HRollHit", 2.6f, 9, 2, 22, BF_GAP}, {"1H2HitShootCombo", 0, 5, 2, 18, BF_SHOOT},
    {"1HShoot", 4, 16, 2, 0, BF_SHOOT | BF_PURE}, {"1HDashBShoot", 0, 3.5f, 2, 0, BF_SHOOT | BF_PURE | BF_RETREAT},
    {"1HDashLShoot", 2.5f, 8, 1, 0, BF_SHOOT | BF_PURE}, {"1HDashRShoot", 2.5f, 8, 1, 0, BF_SHOOT | BF_PURE}, {NULL}
};
static const BDef BD1[] = {            // phase 1: axe unfolded
    {"2HSwingHori1", 0, 3.0f, 3, 30, 0}, {"2HStab1", 0, 3.4f, 2, 30, 0}, {"2HSlam", 0, 3.2f, 2, 42, 0}, {"2H3HitCombo", 0, 3.2f, 2, 28, 0},
    {"2HHeavyHori", 0, 3.4f, 2, 40, 0}, {"2HSpinAttack", 0, 3.0f, 2, 30, 0}, {"2HSwingBehind", 0, 2.6f, 1, 28, BF_BEHIND},
    {"2HRollStab", 2.8f, 9, 3, 32, BF_GAP}, {"2HJumpSlam", 3, 11, 3, 44, BF_GAP | BF_BODY}, {"2HSpinAttackShoot", 0, 6, 1, 26, BF_SHOOT},
    {"2HRollShoot", 2, 9, 1, 0, BF_SHOOT | BF_PURE}, {"2HShoot", 4, 16, 2, 0, BF_SHOOT | BF_PURE}, {"2HDashBShoot", 0, 3.5f, 1, 0, BF_SHOOT | BF_PURE | BF_RETREAT},
    {"2HDashLShoot", 2.5f, 8, 1, 0, BF_SHOOT | BF_PURE}, {"2HDashRShoot", 2.5f, 8, 1, 0, BF_SHOOT | BF_PURE}, {NULL}
};
static const BDef GH0[] = {            // gh_redo, phase 0: the Burial Blade as a curved sword with the pistol: swift flurries, an aimed stagger shot (then a gap-closer), quicksteps and rolls
    {"1HSwingDiag1", 0, 2.8f, 3, 20, 0}, {"1H2HitCombo", 0, 3.0f, 3, 17, 0}, {"1H3HitCombo", 0, 3.2f, 3, 16, 0}, {"1HSwingBehind", 0, 2.6f, 1, 20, BF_BEHIND},
    {"1HDashSwingDiag", 2.6f, 9, 3, 24, BF_GAP}, {"1HRollHit", 2.6f, 9, 3, 22, BF_GAP}, {"1H2HitShootCombo", 0, 5, 2, 18, BF_SHOOT},
    {"1HShoot", 4, 16, 3, 0, BF_SHOOT | BF_PURE | BF_AIM}, {"1HDashBShoot", 0, 3.5f, 2, 0, BF_SHOOT | BF_PURE | BF_RETREAT | BF_STEP},
    {"1HDashLShoot", 2.5f, 8, 1, 0, BF_SHOOT | BF_PURE | BF_STEP}, {"1HDashRShoot", 2.5f, 8, 1, 0, BF_SHOOT | BF_PURE | BF_STEP}, {NULL}
};
static const BDef GH1[] = {            // gh_redo, phase 1: the scythe: wide swings, a pull that drags you in, a charged slam, a leap that sends out gusts, and (below half health) the arcane blast
    {"2HSwingHori1", 0, 9.0f, 3, 30, BF_WAVE}, {"2H3HitCombo", 0, 3.4f, 3, 28, 0}, {"2HSpinAttack", 0, 3.2f, 2, 30, 0}, {"2HHeavyHori", 0, 11.0f, 2, 40, BF_WAVE},
    {"2HSwingBehind", 0, 2.6f, 1, 28, BF_BEHIND}, {"2HSlam", 0, 3.4f, 2, 56, BF_CHARGE},
    {"2HRollStab", 2.8f, 9, 3, 32, BF_GAP}, {"2HJumpSlam", 3, 12, 3, 40, BF_GAP | BF_BODY | BF_GUST}, {"2HShoot", 4, 16, 2, 0, BF_SHOOT | BF_PURE | BF_AIM},
    {"2HDashBShoot", 0, 3.5f, 1, 0, BF_SHOOT | BF_PURE | BF_RETREAT | BF_STEP}, {"2HDashLShoot", 2.5f, 8, 1, 0, BF_SHOOT | BF_PURE | BF_STEP}, {"2HDashRShoot", 2.5f, 8, 1, 0, BF_SHOOT | BF_PURE | BF_STEP},
    {"Transform", 0, 99, 0, 0, BF_QUICK}, {"Transform", 0, 30, 2, 0, BF_ARC}, {NULL}
};
static const BDef BD2[] = {            // phase 2: the beast
    {"Swing1", 0, 3.0f, 3, 32, 0}, {"2HitCombo", 0, 3.2f, 3, 30, 0}, {"5HitCombo", 0, 3.4f, 2, 26, 0}, {"5HitCombo+Kick", 0, 3.4f, 2, 28, BF_BODY},
    {"AtkL", 0, 2.6f, 3, 30, 0}, {"AtkR", 0, 2.6f, 3, 30, 0}, {"Slam", 0, 3.2f, 2, 44, 0}, {"JumpSlam", 0, 4.5f, 2, 46, BF_BODY},
    {"DashAttackShort", 2.5f, 10, 3, 34, BF_GAP | BF_BODY}, {"DashBAttack", 2, 8, 2, 34, BF_GAP}, {NULL}
};

#define CB_HP        1267.0f
#define CB_HOME_X    (rom_map() ? 7.0f : -25.0f)       /* BPC_ClericBeast_2 */
#define CB_HOME_Y    (rom_map() ? 0.0f : 62.5f)       /* between the lantern (y=55) and the far gate (y=70.5) */
static const BDef BD3[] = {            // the Cleric Beast
    {"SwipeL", 0, 3.6f, 6, 32, 0}, {"2HitComboL-R1", 0, 3.8f, 4, 30, 0}, {"2HitComboR-L1", 0, 3.8f, 4, 30, 0}, {"GroundPunchR", 0, 3.6f, 2, 38, 0},
    {"GroundSlapL", 0, 3.6f, 2, 34, 0}, {"GroundSlapLStepBack", 0, 3.4f, 1, 30, 0}, {"JumpSlam", 5.0f, 13, 2, 46, BF_GAP | BF_BODY}, {"Scream1", 0, 0.0f, 0, 0, 0}, {NULL}
};
static const BDef BDA[] = {            // the Amygdala (his own animations from make_amyg.py)
    {"ArcaneBeam", 5.0f, 22.0f, 2, 0, BF_SHOOT | BF_PURE | BF_BEAM}, {"ClawFlurry", 0, 3.6f, 5, 24, 0}, {"WhipLash", 0, 7.0f, 3, 28, 0}, {"SpinSweep", 0, 4.0f, 3, 32, BF_BODY}, {"RearUpSlam", 0, 3.8f, 2, 44, 0},
    {"LegStomp", 0, 4.5f, 2, 36, BF_BODY}, {"PalmSlam", 0, 4.2f, 3, 46, 0}, {"WideSweep", 0, 4.5f, 3, 34, 0}, {"HindStomp", 0, 4.5f, 3, 36, BF_BEHIND}, {"AcidVomit", 0, 2.0f, 3, 48, BF_BODY}, {"UnderGrab", 0, 2.0f, 3, 55, BF_BODY}, {"BackHop", 2.0f, 8.0f, 2, 0, BF_GAP | BF_RETREAT}, {"JumpSlam", 5.0f, 13, 2, 46, BF_GAP | BF_BODY}, {"Scream1", 0, 0.0f, 0, 0, 0}, {NULL}
};
static const BDef BDM[] = {            /* the Moon Presence (moon_moves): what the guide video shows, low on all fours, fast, lots of wide sweeps and dives, almost no waiting; his tendril sweeps reach further, the beam is rare */
    {"ClawFlurry", 0, 4.2f, 6, 24, 0}, {"WhipLash", 0, 9.0f, 5, 28, 0}, {"SpinSweep", 0, 5.2f, 6, 32, BF_BODY}, {"WideSweep", 0, 5.8f, 6, 34, 0}, {"RearUpSlam", 0, 4.2f, 2, 44, 0},
    {"PalmSlam", 0, 4.6f, 3, 46, 0}, {"JumpSlam", 3.0f, 15, 5, 46, BF_GAP | BF_BODY}, {"ArcaneBeam", 6.0f, 24.0f, 3, 0, BF_PURE | BF_ORB}, {"BackHop", 2.0f, 8.0f, 1, 0, BF_GAP | BF_RETREAT}, {"Scream1", 0, 0.0f, 0, 0, 0}, {NULL}      /* moon_unique: no beam (that is the Amygdala's): the same rearing-up now spits blood orbs */
};
static const BDef BDR[] = {            /* Rom (rom_fight): she has no claws to speak of. From afar the crystals rain down; anywhere, they burst from the ground under you while she lies on her back; close in, she rears and bursts, or throws her bulk about */
    {"MeteorSlam", 9.0f, 80.0f, 5, 0, BF_PURE | BF_METEOR}, {"IceRoll", 0, 80.0f, 4, 0, BF_PURE | BF_ICE}, {"BlastSlam", 0, 8.0f, 6, 0, BF_PURE | BF_BLAST}, {"FlailCombo", 0, 6.5f, 3, 26, BF_BODY}, {NULL}
};
static const BDef BD4[] = {            // Gilbert on his table: only his arms reach
    {"Table1AtkL1", 0, 3.0f, 3, 30, 0}, {"Table1AtkR1", 0, 3.0f, 3, 30, 0}, {"Table2AtkL1", 0, 3.2f, 2, 36, 0}, {"Table2AtkR1", 0, 3.2f, 2, 36, 0}, {"Table2RoarL", 0, 9, 1, 0, 0}, {"Table2RoarR", 0, 9, 1, 0, 0}, {NULL}
};
static const BDef BD5[] = {            // Gilbert free of the table
    {"FreeAtkSlam", 0, 3.6f, 3, 40, 0}, {"FreeAtkSlam2HitCombo", 0, 3.8f, 3, 34, 0}, {"FreeAtkSwipe2HitCombo", 0, 3.8f, 3, 30, 0},
    {"FreeDashFAtk", 3.0f, 10, 2, 34, BF_GAP | BF_BODY}, {"FreeDashFLAtk", 2.6f, 9, 2, 32, BF_GAP}, {"FreeDashFRAtk", 2.6f, 9, 2, 32, BF_GAP},
    {"FreeDashFL2Atk", 2.6f, 9, 1, 32, BF_GAP}, {"FreeDashFR2Atk", 2.6f, 9, 1, 32, BF_GAP}, {"FreeDashRAtkLunge", 2.6f, 9, 2, 36, BF_GAP},
    {"FreeDashLAtkJump", 3.0f, 11, 2, 40, BF_GAP | BF_BODY}, {"GrabHunter", 0, 2.7f, 2, 55, BF_BODY | BF_GRAB}, {NULL}
};
static void maplog(const char *fmt, const char *a, const char *b);
static double g_prof[5]; static int g_prof_n;      // per-frame time (us): update, enemy update, draw, swap + enemies in view; averaged into the cull line of maplog.txt
static int cpick(const Char *c, const char *a) {                 // animation whose name (after the last underscore) is `a`
    for (uint32_t i = 0; i < c->nA; i++) { const char *n = c->anim[i].name, *u = strrchr(n, '_'); if (u) n = u + 1; if (!strcasecmp(n, a)) return (int)i; }
    return -1;
}
static int cwpick(const Char *c, const char *a) {
    for (uint32_t i = 0; i < c->nWA; i++) { const char *n = c->wanim[i].name, *u = strrchr(n, '_'); if (u) n = u + 1; if (!strcasecmp(n, a)) return (int)i; }
    return -1;
}
