// editors/object_editor.c: object editor
/* ---- obj_editor ---- */
static int oe_find(int inst) { for (int k = 0; k < g_noe; k++) if (g_oe[k].inst == inst && g_oe[k].k != 'X') return k; return -1; }
static int oe_by_pos(const float *o) {      /* the map's own instance first placed at o (within 5 cm) */
    int best = -1; float bd = 0.05f;
    for (uint32_t i = 0; i < g_ninst0; i++) { float d = fabsf(g_inst0[i].m[12] - o[0]) + fabsf(g_inst0[i].m[13] - o[1]) + fabsf(g_inst0[i].m[14] - o[2]); if (d < bd) { bd = d; best = (int)i; } }
    return best;
}
static const float *oe_base(int i) {      /* how the map placed it (a copy: how the map placed its source) */
    if ((uint32_t)i < g_ninst0) return g_inst0[i].m;
    for (int k = 0; k < g_noe; k++) if ((g_oe[k].k == 'C' || g_oe[k].k == 'X') && g_oe[k].inst == i && (uint32_t)g_oe[k].src < g_ninst0) return g_inst0[g_oe[k].src].m;
    return NULL;
}
static void oe_matrix(int i, const float *p, float yaw) {
    const float *b = oe_base(i); if (!b) return; float c = cosf(yaw), sn = sinf(yaw), *m = insts[i].m;
    for (int col = 0; col < 3; col++) { float x = b[col * 4], y = b[col * 4 + 1]; m[col * 4] = c * x - sn * y; m[col * 4 + 1] = sn * x + c * y; m[col * 4 + 2] = b[col * 4 + 2]; m[col * 4 + 3] = 0.0f; }
    m[12] = p[0]; m[13] = p[1]; m[14] = p[2]; m[15] = 1.0f;
}
static void oe_col_move(uint32_t cs, uint32_t cc, const float *p0, float y0, const float *p1, float y1) {      /* its collision triangles from (p0, y0) to (p1, y1) */
    float c = cosf(y1 - y0), sn = sinf(y1 - y0);
    for (uint32_t t = cs; t < cs + cc && t < (uint32_t)world.ntris; t++) { float *v = world.tris[t].v; if (v[2] < -9000.0f) continue;
        for (int k = 0; k < 3; k++) { float x = v[k * 3] - p0[0], y = v[k * 3 + 1] - p0[1], z = v[k * 3 + 2] - p0[2]; v[k * 3] = c * x - sn * y + p1[0]; v[k * 3 + 1] = sn * x + c * y + p1[1]; v[k * 3 + 2] = z + p1[2]; } }
}
static void oe_col_rebuild(void) { ColTri *t = world.tris; int n = world.ntris; free(world.cellStart); free(world.items); cw_build(&world, t, n); }
static int oe_entry(int i) {      /* the edit for instance i (made when it is first touched) */
    int k = oe_find(i); if (k >= 0) return k;
    if (g_noe >= OE_MAX || (uint32_t)i >= g_ninst0) return -1;
    ObjEd *e = &g_oe[g_noe]; memset(e, 0, sizeof *e); e->k = 'M'; e->inst = i; e->src = i;
    for (int a = 0; a < 3; a++) e->o[a] = e->p[a] = e->cp[a] = g_inst0[i].m[12 + a];
    if (g_icr && (uint32_t)i < g_nicr) { e->cs = g_icr[i * 2]; e->cc = g_icr[i * 2 + 1]; }
    return g_noe++;
}
static void oe_commit(int k, int rebuild) {      /* its collision (and a barrel's hit box) follows it */
    ObjEd *e = &g_oe[k]; if (e->k == 'D' || e->k == 'X') return;
    float dx = e->p[0] - e->cp[0], dy = e->p[1] - e->cp[1], dz = e->p[2] - e->cp[2];
    if (fabsf(dx) + fabsf(dy) + fabsf(dz) + fabsf(e->yaw - e->cyaw) < 1e-5f) return;
    for (int b = 0; b < g_nbrk; b++) if (g_brk[b].inst == e->inst) { g_brk[b].cx += dx; g_brk[b].cy += dy; g_brk[b].z0 += dz; }
    if (e->cc) { oe_col_move(e->cs, e->cc, e->cp, e->cyaw, e->p, e->yaw); if (rebuild) oe_col_rebuild(); }
    memcpy(e->cp, e->p, sizeof e->cp); e->cyaw = e->yaw;
}
static void oe_set(int k, const float *p, float yaw) { ObjEd *e = &g_oe[k]; memcpy(e->p, p, sizeof e->p); e->yaw = yaw; oe_matrix(e->inst, e->p, e->yaw); }
static int oe_copy(int src, const float *p, float yaw, int rebuild) {      /* a new object, the same as the map's instance src, at p turned yaw */
    if (g_noe >= OE_MAX || (uint32_t)src >= g_ninst0) return -1;
    Instance *ni = realloc(insts, ((size_t)nInst + 1) * sizeof(Instance)); if (!ni) return -1; insts = ni;
    int j = (int)nInst++; insts[j].draw = g_inst0[src].draw;
    ObjEd *e = &g_oe[g_noe++]; memset(e, 0, sizeof *e); e->k = 'C'; e->inst = j; e->src = src;
    for (int a = 0; a < 3; a++) e->o[a] = g_inst0[src].m[12 + a];
    memcpy(e->p, p, sizeof e->p); e->yaw = yaw; oe_matrix(j, e->p, e->yaw);
    uint32_t scs = 0, scc = 0; float sp[3], sy = 0.0f; for (int a = 0; a < 3; a++) sp[a] = e->o[a];
    if (g_icr && (uint32_t)src < g_nicr) { scs = g_icr[src * 2]; scc = g_icr[src * 2 + 1]; }
    { int ks = oe_find(src); if (ks >= 0) { if (g_oe[ks].k == 'D') scc = 0; else { memcpy(sp, g_oe[ks].cp, sizeof sp); sy = g_oe[ks].cyaw; } } }
    if (scc && scs + scc <= (uint32_t)world.ntris) {      /* its collision: the source's triangles, copied to the end and moved */
        ColTri *nt = realloc(world.tris, ((size_t)world.ntris + scc) * sizeof(ColTri));
        if (nt) { memcpy(nt + world.ntris, nt + scs, scc * sizeof(ColTri)); world.tris = nt; e->cs = (uint32_t)world.ntris; e->cc = scc; world.ntris += (int)scc;
            memcpy(e->cp, sp, sizeof sp); e->cyaw = sy; oe_col_move(e->cs, e->cc, e->cp, e->cyaw, e->p, e->yaw); memcpy(e->cp, e->p, sizeof e->cp); e->cyaw = e->yaw;
            if (rebuild) oe_col_rebuild(); }
    }
    return j;
}
static void oe_delete(int i) {
    int k = oe_entry(i); if (k < 0) return; ObjEd *e = &g_oe[k];
    oe_commit(k, 0); e->k = e->k == 'C' ? 'X' : 'D';
    if (e->cc && !e->bk) { e->bk = malloc((size_t)e->cc * sizeof(ColTri)); if (e->bk) memcpy(e->bk, world.tris + e->cs, (size_t)e->cc * sizeof(ColTri)); }
    for (uint32_t t = e->cs; t < e->cs + e->cc && t < (uint32_t)world.ntris; t++) { float *v = world.tris[t].v; v[0] = 0; v[1] = 0; v[2] = -9999; v[3] = 0.01f; v[4] = 0; v[5] = -9999; v[6] = 0; v[7] = 0.01f; v[8] = -9999; }
    for (int b = 0; b < g_nbrk; b++) if (g_brk[b].inst == i) { free(g_brk[b].bk); for (int q = b; q + 1 < g_nbrk; q++) g_brk[q] = g_brk[q + 1]; g_nbrk--; break; }      /* a deleted barrel is gone for good */
    if (e->k == 'D') g_oe_lastdel = k;
}
static void oe_undelete(int k) {
    ObjEd *e = &g_oe[k]; if (e->k != 'D') return; e->k = 'M';
    if (e->bk) { memcpy(world.tris + e->cs, e->bk, (size_t)e->cc * sizeof(ColTri)); free(e->bk); e->bk = NULL; }
    oe_col_rebuild();
}
static float oe_bottom(int k) {      /* the lowest point of its collision (or of its bounding sphere) */
    ObjEd *e = &g_oe[k]; float z = 1e30f;
    for (uint32_t t = e->cs; t < e->cs + e->cc && t < (uint32_t)world.ntris; t++) { const float *v = world.tris[t].v; if (v[2] < -9000.0f) continue; for (int a = 0; a < 3; a++) if (v[a * 3 + 2] < z) z = v[a * 3 + 2]; }
    if (z > 1e29f) { const float *m = insts[e->inst].m; const Drawable *d = &draws[insts[e->inst].draw]; float sc = sqrtf(m[8] * m[8] + m[9] * m[9] + m[10] * m[10]); z = m[2] * d->bc[0] + m[6] * d->bc[1] + m[10] * d->bc[2] + m[14] - d->br * sc; }
    return z;
}
static void oe_drop(int k) {      /* set it on the floor under it (its own collision is lifted out of the way while looking) */
    ObjEd *e = &g_oe[k]; oe_commit(k, 1); float bz = oe_bottom(k), gz = 0.0f;
    for (uint32_t t = e->cs; t < e->cs + e->cc && t < (uint32_t)world.ntris; t++) { float *v = world.tris[t].v; if (v[2] > -9000.0f) { v[2] += 20000.0f; v[5] += 20000.0f; v[8] += 20000.0f; } }
    int ok = cw_floor(&world, e->p[0], e->p[1], bz + 1.0f, &gz);
    for (uint32_t t = e->cs; t < e->cs + e->cc && t < (uint32_t)world.ntris; t++) { float *v = world.tris[t].v; if (v[2] > 9000.0f) { v[2] -= 20000.0f; v[5] -= 20000.0f; v[8] -= 20000.0f; } }
    if (!ok) { say("NO FLOOR UNDER IT"); return; }
    float p[3] = { e->p[0], e->p[1], e->p[2] + (gz - bz) }; oe_set(k, p, e->yaw); oe_commit(k, 1);
}
static void oe_save(const char *map) {
    char pth[160]; snprintf(pth, sizeof pth, "ux0:data/bbpsx/objedit_%s.txt", map); int n = 0;
    FILE *f = fopen(pth, "w"); if (!f) return;
    for (int k = 0; k < g_noe; k++) { const ObjEd *e = &g_oe[k];
        if (e->k == 'M' && fabsf(e->p[0] - e->o[0]) + fabsf(e->p[1] - e->o[1]) + fabsf(e->p[2] - e->o[2]) + fabsf(e->yaw) < 1e-4f) continue;      /* (back where the map had it) */
        if (e->k == 'M' || e->k == 'C') { fprintf(f, "%c %.3f %.3f %.3f %.3f %.3f %.3f %.4f\n", e->k, e->o[0], e->o[1], e->o[2], e->p[0], e->p[1], e->p[2], e->yaw); n++; }
        else if (e->k == 'D') { fprintf(f, "D %.3f %.3f %.3f\n", e->o[0], e->o[1], e->o[2]); n++; } }
    fclose(f); if (!n) remove(pth);
}
static void oe_line(const char *ln) {
    char c = 0; float o[3], p[3] = { 0, 0, 0 }, yaw = 0.0f; int nr = sscanf(ln, " %c %f %f %f %f %f %f %f", &c, &o[0], &o[1], &o[2], &p[0], &p[1], &p[2], &yaw);
    if (nr < 4) return; int i = oe_by_pos(o);
    if (i < 0) { char t_[120]; snprintf(t_, sizeof t_, "objedit: nothing at %.2f %.2f %.2f any more (line skipped)", o[0], o[1], o[2]); maplog("%s%s", t_, ""); return; }
    if (c == 'M' && nr >= 8) { int k = oe_entry(i); if (k >= 0) { oe_set(k, p, yaw); oe_commit(k, 0); } }
    else if (c == 'C' && nr >= 8) oe_copy(i, p, yaw, 0);
    else if (c == 'D') oe_delete(i);
}
static void oe_load(const char *map) {      /* the map's object edits: the card's file, else the ones baked into the game */
    if (g_oe_applied || !g_inst0) return; g_oe_applied = 1;
    char pth[160]; snprintf(pth, sizeof pth, "ux0:data/bbpsx/objedit_%s.txt", map); FILE *f = fopen(pth, "r");
    if (f) { char ln[200]; while (fgets(ln, sizeof ln, f)) oe_line(ln); fclose(f); }
    else { const char *d = def_text(OBJ_DEF, map); if (d) while (*d) { char ln[200]; size_t n = 0; while (*d && *d != '\n' && n < sizeof ln - 1) ln[n++] = *d++; ln[n] = 0; if (*d == '\n') d++; oe_line(ln); } }
    if (g_noe) { oe_col_rebuild(); char t_[120]; snprintf(t_, sizeof t_, "objedit %s: %d objects moved / copied / deleted%s", map, g_noe, g_icr ? "" : " (no ICR1 in the interact file: re-convert the map so their collision moves too)"); maplog("%s%s", t_, ""); }
}
