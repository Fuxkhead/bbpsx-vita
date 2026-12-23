// editors/enemy_placer.c: enemy placer
/* ---- enemy_placer ---- */
static const char *const EP_NAME[] = { "HUNTSMAN CLEAVER", "HUNTSMAN SABRE", "HUNTSMAN SHIELD AND TORCH", "HUNTSMAN TORCH AND AXE", "HUNTSMAN RIFLE", "RAT", "CARRION CROW", "WEREWOLF", "RABID DOG", "TROLL", "DOG RAT", "CROW DOG", "GIANT PIG", "WERE PIG", "WHEELCHAIR MAN" };
static const int EP_CODE[] = { 3, 8, 9, 10, 11, 1, 2, 5, 6, 7, 12, 14, 15, 16, 17 };
#define EP_NK ((int)(sizeof EP_CODE / sizeof EP_CODE[0]))
static const char *ep_name(int code) { for (int k = 0; k < EP_NK; k++) if (EP_CODE[k] == code) return EP_NAME[k]; return "CREATURE"; }
static void ep_line(const char *ln) { EnPl e; if (g_nep < EP_MAX && sscanf(ln, "%d %f %f %f %f", &e.type, &e.x, &e.y, &e.z, &e.yaw) == 5) g_ep[g_nep++] = e; }
static void ep_load(const char *map) {      /* the creatures added to this map: the card's file, else the ones baked into the game */
    if (!strcmp(g_ep_map, map)) return; snprintf(g_ep_map, sizeof g_ep_map, "%s", map); g_nep = 0; g_ep_sel = -1;
    char pth[160]; snprintf(pth, sizeof pth, "ux0:data/bbpsx/enemies_%s.txt", map); FILE *f = fopen(pth, "r");
    if (f) { char ln[160]; while (fgets(ln, sizeof ln, f)) ep_line(ln); fclose(f); }
    else { const char *d = def_text(ENM_DEF, map); if (d) while (*d) { char ln[160]; size_t n = 0; while (*d && *d != '\n' && n < sizeof ln - 1) ln[n++] = *d++; ln[n] = 0; if (*d == '\n') d++; ep_line(ln); } }
    if (g_nep) { char t_[80]; snprintf(t_, sizeof t_, "enemies %s: %d placed creatures added", map, g_nep); maplog("%s%s", t_, ""); }
}
static void ep_save(void) {
    char pth[160]; snprintf(pth, sizeof pth, "ux0:data/bbpsx/enemies_%s.txt", cur_map);
    if (!g_nep) { remove(pth); return; }
    FILE *f = fopen(pth, "w"); if (!f) return;
    for (int i = 0; i < g_nep; i++) fprintf(f, "%d %.3f %.3f %.3f %.4f\n", g_ep[i].type, g_ep[i].x, g_ep[i].y, g_ep[i].z, g_ep[i].yaw);
    fclose(f);
}
static void ep_spawns(void) {      /* the map's own creature placements, then the added ones (each rebuild starts again from the map's own) */
    if (g_ep_base < 0) g_ep_base = nSpawns; else nSpawns = g_ep_base;
    if (strcmp(g_ep_map, cur_map)) ep_load(cur_map);
    for (int i = 0; i < g_nep && nSpawns < MAX_SPAWNS; i++) { Spawn sp; sp.x = g_ep[i].x; sp.y = g_ep[i].y; sp.z = g_ep[i].z; sp.yaw = g_ep[i].yaw; sp.type = g_ep[i].type; spawns[nSpawns++] = sp; }
}
