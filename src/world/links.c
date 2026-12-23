// world/links.c: links between maps, map log
// ------------------------------------------------------------------ several maps, linked by their level loaders
// links.txt (ux0:data/bbpsx/links.txt):  start = junction   and   junction:BP_LevelLoader4 = sewershortcut:BP_LevelLoader_2
// A link works both ways unless the other end has a line of its own. Map "x" is level_x.bin + interact_x.bin.
typedef struct { char fm[40], fl[40], tm[40], tl[40]; } Link;
#define MAX_LINKS 160
#define MAX_MAPS 64
static Link links_[MAX_LINKS]; static int nLinks;
static char maps_[MAX_MAPS][40]; static int nMaps;
static char start_map[40] = "junction", cur_map[40] = "";
static const char *DEFAULT_LINKS = "start = junction\njunction:BP_LevelLoader4 = boulderbridge:BP_LevelLoader2\nboulderbridge:BP_LevelLoader3_2 = gascoignearena:BP_LevelLoader_2\n";
static void map_note(const char *m) {
    for (int i = 0; i < nMaps; i++) if (!strcasecmp(maps_[i], m)) return;
    if (nMaps < MAX_MAPS) { snprintf(maps_[nMaps], 40, "%s", m); nMaps++; }
}
static char *trim_(char *p) { while (*p == ' ' || *p == '\t' || *p == '\r') p++; char *e = p + strlen(p); while (e > p && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) *--e = 0; return p; }
static int split_ref(char *t, char *m, char *l) {          // "map:Loader" -> m, l
    char *c = strchr(t, ':'); if (!c) return 0;
    *c = 0; snprintf(m, 40, "%s", trim_(t)); snprintf(l, 40, "%s", trim_(c + 1));
    for (char *p = m; *p; p++) *p = (char)tolower((unsigned char)*p);
    return m[0] && l[0];
}
static void links_parse(char *txt) {
    for (char *ln = strtok(txt, "\n"); ln; ln = strtok(NULL, "\n")) {
        char *h = strchr(ln, '#'); if (h) *h = 0;
        char *eq = strchr(ln, '='); if (!eq) continue;
        *eq = 0; char *a = trim_(ln), *b = trim_(eq + 1);
        if (!strcasecmp(a, "start")) { snprintf(start_map, 40, "%s", b); for (char *p = start_map; *p; p++) *p = (char)tolower((unsigned char)*p); continue; }
        Link L; memset(&L, 0, sizeof L);
        if (!(split_ref(a, L.fm, L.fl) && split_ref(b, L.tm, L.tl))) continue;      // (split_ref cuts the text at the colon, so each side is parsed exactly once)
        if ((!strcmp(L.fm, "fountainplaza") && !strcasecmp(L.fl, "BP_LevelLoader6_2") && !strcmp(L.tm, "greatbonfire")) || (!strcmp(L.tm, "fountainplaza") && !strcasecmp(L.tl, "BP_LevelLoader6_2") && !strcmp(L.fm, "greatbonfire"))) continue;      // removed on purpose: the east doorway from Fountain Plaza to Great Bonfire (next to the lever) does nothing, whatever links.txt says
        if (nLinks < MAX_LINKS) { links_[nLinks++] = L; map_note(L.fm); map_note(L.tm); }
    }
}
static void links_load(void) {
    nLinks = 0; nMaps = 0;
    char *txt = NULL;
    const char *paths[2] = { "ux0:data/bbpsx/links.txt", "app0:links.txt" };
    for (int i = 0; i < 2 && !txt; i++) {
        FILE *f = fopen(paths[i], "rb"); if (!f) continue;
        fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
        txt = malloc(sz + 1); if (txt) { size_t r = fread(txt, 1, sz, f); txt[r] = 0; } fclose(f);
    }
    if (!txt) { txt = malloc(strlen(DEFAULT_LINKS) + 1); strcpy(txt, DEFAULT_LINKS); }
    links_parse(txt); free(txt);
    { char x_[200]; snprintf(x_, sizeof x_, "ic_firstfloorsickroom:BP_LevelLoader2_2 = ic_sickroom2:BP_LevelLoader_Door2\n"); links_parse(x_); }      /* sick2_door: the locked door in the starting sickroom (BP_LevelLoader2_2, y -19.8) leads here too */
    { char x_[200]; snprintf(x_, sizeof x_, "oedonchapel:BP_LevelLoader_CW = cw_courtyard:BP_LevelLoader_Chapel\n"); links_parse(x_); }      /* cw_door: the chapel's far door (opposite the stairs) and the courtyard outside it (level_cw_courtyard.bin, made by make_cw_courtyard.py) */
    map_note(start_map);
    {   // every converted level_<map>.bin joins the R1+SELECT cycle, linked or not
        SceUID d = sceIoDopen("ux0:data/bbpsx");
        if (d >= 0) { SceIoDirent e; memset(&e, 0, sizeof e);
            while (sceIoDread(d, &e) > 0) {
                const char *n = e.d_name; size_t L = strlen(n);
                if (!strncasecmp(n, "level_", 6) && L > 10 && !strcasecmp(n + L - 4, ".bin")) { char m[40]; snprintf(m, sizeof m, "%.*s", (int)(L - 10 > 39 ? 39 : L - 10), n + 6); map_note(m); }
                memset(&e, 0, sizeof e);
            }
            sceIoDclose(d); }
    }
}
static const Link *link_find(const char *map, const char *ld, int *rev) {      // where does this loader go?
    for (int i = 0; i < nLinks; i++) if (!strcasecmp(links_[i].fm, map) && !strcasecmp(links_[i].fl, ld)) { *rev = 0; return &links_[i]; }
    for (int i = 0; i < nLinks; i++) if (!strcasecmp(links_[i].tm, map) && !strcasecmp(links_[i].tl, ld)) { *rev = 1; return &links_[i]; }
    return NULL;
}
static void maplog(const char *fmt, const char *a, const char *b) {      // log_buffered: the file stays open and is flushed every 2 s (every line while a map is loading, so a crash still shows the last stage); opening and closing it for every line cost a stutter
    static FILE *f = NULL; static uint64_t last_ = 0;
    if (!log_on()) return;
    if (!f) { f = fopen("ux0:data/bbpsx/maplog.txt", "a"); if (!f) return; }
    uint64_t now_ = sceKernelGetProcessTimeWide(); static uint64_t prev_ = 0;
    fprintf(f, fmt, a, b);
    if (!strncmp(fmt, "load", 4) || !strncmp(fmt, "heap", 4) || !strncmp(fmt, "trace", 5) || !strncmp(fmt, "batch", 5) || !strncmp(fmt, "creature", 8) || !strncmp(fmt, "boss", 4) || !strncmp(fmt, "sky", 3)) { if (prev_ && now_ - prev_ >= 30000ull) fprintf(f, "   [+%u ms]", (unsigned)((now_ - prev_) / 1000ull)); prev_ = now_; }      /* load_timing: a line that took 30 ms or more since the last load line shows how long */
    fputc('\n', f);
    if (g_trace > 0 || now_ - last_ > 2000000ull || !strncmp(fmt, "load", 4) || !strncmp(fmt, "heap", 4) || !strncmp(fmt, "trace", 5) || !strncmp(fmt, "batch", 5) || !strncmp(fmt, "sky", 3) || !strncmp(fmt, "eileen", 6) || !strncmp(fmt, "henryk", 6)) { fflush(f); last_ = now_; }
}

static int file_exists_(const char *p) { FILE *f = fopen(p, "rb"); if (!f) return 0; fclose(f); return 1; }
