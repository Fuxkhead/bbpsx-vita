// actors/enemy_shared.c: map predicates, enemy slots, random numbers
static int moon_map(void) { return !strcasecmp(cur_map, "moonarena"); }      /* moon_arena: the Moon Presence's water arena (level_moonarena.bin from make_moonarena.py): it runs on the Amygdala's boss code */
static int rl_map(void) { return !strcasecmp(cur_map, "romlake"); }      /* rom_fight: Rom's own lake (level_romlake.bin from make_romlake.py): Rom, the Vacuous Spider and her children; like the Moon Presence's, it runs on the beast boss code */
static int rom_map(void) { return !strcasecmp(cur_map, "romarena") || moon_map() || rl_map(); }
static int cb_map(void) { return !strcasecmp(cur_map, "clericbeastarena") || rom_map(); }      // (the Amygdala reuses the Cleric Beast's boss code)
static int gb_map(void) { return !strcasecmp(cur_map, "ge_bossarena"); }      // gilbert_boss: the cabin
static int bb_map(void) { return cb_map() || gb_map(); }      // a single-model beast boss (not Gascoigne)
static void maplog(const char *fmt, const char *a, const char *b);
static Enemy ENS[MAX_ENEMIES], PROTO[26];          // PROTO[3]: Father Gascoigne (enemy type 4)
#define EN_SHOOTER(t) ((t) == 11 || (t) == 17)      // rifleman / wheelchair pistol
#define EN_BEAST(t) (((t) >= 5 && (t) <= 7) || ((t) >= 12 && (t) <= 16))      // creatures that growl, not Yharnamites
static int proto_of(int type) { return type == 4 ? 3 : (type >= 5 ? type - 1 : type); }      // PROTO slots: 0-2 sabre/rat/crow, 3 Gascoigne, 4 werewolf, 5 rabid dog, 6 troll
static Enemy *ECUR = &ENS[0];            // the enemy the en_* helpers work on
#define EN (*ECUR)
#define ENEMY (ECUR->ch)
#define EN_DUEL(e) ((e).hostile && ((e).type == 19 || (e).type == 20))      // hk_fight: Eileen and Henryk fight with the same duelling moves
static int en_ok = 0;
static void boss_reset(void); static void boss_hurt(float dmg); static void boss_stagger(void); static float boss_update(float dt, const Player *pl, int invuln);
static int boss_parryable(void);
static uint32_t rng_state = 12345u;
static float frand(void) { rng_state = rng_state * 1664525u + 1013904223u; return (rng_state >> 8) * (1.0f / 16777216.0f); }

