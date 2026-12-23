// actors/npc_dialogue.c: levers, NPC talk, arena scene, chairs
static int en_have[32];
static void lever_pull(int k) {      // lever_mesh: play the pull on lever k (the entity spawned for it) and leave it down
    for (int i = 0; i < n_en; i++) if (ENS[i].type == 24 && ENS[i].dl_mode == 100 + k) { Enemy *sv = ECUR; ECUR = &ENS[i]; int a = EN.a_atk[0]; if (a >= 0) { EN.a_idle = EN.a_walk = EN.a_run = a; en_play(a, 0.05f, 1); } ECUR = sv; }
}
static int near_npc(float x, float y, float z) {      // eileen_npc: a friendly NPC within talking distance
    if (gh_map() && BS.idx >= 0 && BS.idx < n_en && ENS[BS.idx].type == 4 && !BS.fight && BS.sub == SUB_WAIT && hypotf(ENS[BS.idx].p.x - x, ENS[BS.idx].p.y - y) < 2.8f && fabsf(ENS[BS.idx].p.z - z) < 2.5f) return BS.idx;      // gehrman_boss: talk to him before the fight
    for (int i = 0; i < n_en; i++) if (ENS[i].type == 23 && (ENS[i].dl_mode == 0 || ((ENS[i].dl_mode == 1 || ENS[i].dl_mode == 2) && !g_gift_taken[ENS[i].dl_mode - 1] && !strcasecmp(cur_map, "huntersdream"))) && ENS[i].leave == 2 && hypotf(ENS[i].p.x - x, ENS[i].p.y - y) < 2.2f && fabsf(ENS[i].p.z - z) < 2.0f) return i;      // note_open: a messenger holding its note out (gift_near: the two gift messengers too, until their gift is taken)
    for (int i = 0; i < n_en; i++) if ((ENS[i].type == 19 || ENS[i].type == 21 || ENS[i].type == 22) && !ENS[i].hostile && ENS[i].placed && hypotf(ENS[i].p.x - x, ENS[i].p.y - y) < 2.3f && fabsf(ENS[i].p.z - z) < 2.0f) return i;
    return -1;
}
static void dlg_close(void) { if (g_doll_post) { g_doll_post = 0; if (g_dlg_who >= 0 && g_dlg_who == g_doll_who && g_dlg_i >= 0) { g_doll_ui = 2; g_doll_sel = 0; memset(g_doll_pend, 0, sizeof g_doll_pend); snd_play(S_LANTERN, 0.6f); } } else if (g_gh_post) { g_gh_sel = g_gh_post - 1; g_gh_post = 0; g_gh_ui = 2; } else if (g_gh_ask) { g_gh_ask = 0; if (g_dlg_i >= g_dlg_n) { g_gh_ui = 1; g_gh_sel = 0; } } g_note_who = -1; if (g_dlg_open && g_eil_dd == 1) g_eil_dd = 2; if (g_dlg_open && g_dlg_arena && g_eil_state == 0) g_eil_state = 1; g_dlg_open = 0; g_dlg_arena = 0; g_dlg_cont = 0; }      // eileen_boss: the arena scene ending starts the fight
static void dlg_voice(void) {      // eileen_voice: play the clip that goes with the line now showing
    if (g_dlg_i >= 0 && g_dlg_i < g_dlg_n && g_dlg_snd[g_dlg_i] >= 0) {
        int sl = g_dlg_snd[g_dlg_i];
        if (!g_snd_nv[sl] && sl >= S_E_OH && sl < S_COUNT) {      // voice_lazy: the clip was not loaded at start (missing, or the load pass ran out of memory): try it once now, and say so when the file is not there
            char pth[128]; snprintf(pth, sizeof pth, "ux0:data/bbpsx/snd/%s_1.wav", SND_NAMES[sl]);
            if (snd_load_wav(pth, &g_snd[sl][0], 30, 1, 1)) g_snd_nv[sl] = 1; else { static unsigned char lg_[128]; if (sl >= 0 && sl < 128 && !lg_[sl]) { lg_[sl] = 1; char m_[200]; snprintf(m_, sizeof m_, "voice clip not loaded: snd/%s_1.wav (%s)", SND_NAMES[sl], file_exists_(pth) ? "the file is on the card but could not be read: it must be a 16-bit PCM WAV, 12 MB or less" : "the file is missing from the card"); maplog("%s%s", m_, ""); } }      /* (loaded at its own rate, so the sound memory limit cannot refuse it; a clip that still fails is named in the maplog) */      // no pop-up for a missing voice clip: the subtitle simply shows without sound
        }
        { static int lc_; if (lc_ < 60 && sl >= 0 && sl < S_COUNT) { lc_++; char t_[140]; snprintf(t_, sizeof t_, "voice: %s loaded %d, sound running %d, stage %d, samples %d", SND_NAMES[sl], g_snd_nv[sl], g_snd_run, g_snd_stage, g_snd_nv[sl] ? g_snd[sl][0].n : 0); maplog("%s%s", t_, ""); } }      /* (what the game knows about the clip it is about to play, for the maplog) */
        snd_play_lr(sl, 1.0f, 1.0f, 1.0f);
    }
}

// win_npc: the people behind windows and doors (BP_UniversalInteract in the maps): Gilbert, the Little Girl, a laughing resident, and some notices. Lines are the maps' own text; the order is a reading of the level scripts.
typedef struct { const char *map; float x, y, z; int kind; } WinNpc;
static const WinNpc WINNPC[] = {
    { "gilbert", -39.07f, 68.09f, 29.6f, 0 }, { "fountainplaza", 15.58f, 151.21f, 6.8f, 1 }, { "fountainplaza", -12.39f, 146.62f, 7.87f, 2 },
    { "rabiddogalley", -4.93f, 61.39f, -1.62f, 3 }, { "sewershortcut", -21.86f, 27.23f, 1.87f, 4 }, { "de_basement", -1.47f, 15.11f, 1.12f, 5 } };
static int g_win_talks[8]; static float g_win_x, g_win_y;      // how many times each kind has been talked to this session; where the open conversation is
static int near_win(float x, float y, float z) {
    for (int i = 0; i < (int)(sizeof WINNPC / sizeof WINNPC[0]); i++) if (!strcasecmp(WINNPC[i].map, cur_map) && !(WINNPC[i].kind == 0 && g_gil_gone) && hypotf(WINNPC[i].x - x, WINNPC[i].y - y) < 2.6f && fabsf(WINNPC[i].z - z) < 3.0f) return i;
    return -1;
}
static void win_talk(int wi) {
    const WinNpc *W = &WINNPC[wi]; int n = g_win_talks[W->kind]++; g_dlg_n = 0; g_dlg_i = 0; g_dlg_who = -1; memset(g_dlg_spk, 0, sizeof g_dlg_spk);
    for (int i = 0; i < 12; i++) g_dlg_snd[i] = -1;
    g_gl_ask = -1;
    g_win_x = W->x; g_win_y = W->y; g_win_who = W->kind;
    #define L_(t) g_dlg[g_dlg_n++] = (t)
    if (W->kind == 0) {      // Gilbert: he talks to you through the window; the first time he gives you the key to the estate's first floor
        g_dlg_name = "Gilbert";
        if (n == 0 && !inv_have("GilbsKey1stFlr")) {
            L_("Oh, you must be a hunter."); L_("I'm Gilbert. A fellow outsider."); L_("You must have had a fine time of it. Yharnam has... a special way of treating guests.");
            L_("Well, I don't think I could stand if I wanted to..."); L_("But I'm willing to help, if there's anything that can be done."); L_("Whatever your reasons might be, you should plan a swift exit.");
            L_("I made no use of it, but perhaps you..."); inv_add("GilbsKey1stFlr", "GILBS KEY 1ST FLR", 3, 1); say("Received Gilbs Key 1st Flr"); snd_play(S_PICKUP, 1.0f);
        } else if (n <= 1) {
            L_("Paleblood, you say?"); L_("Hmm... Never heard of it."); L_("But if it's blood you're interested in, you should try the Healing Church.");
            L_("The church contains all knowledge on blood ministration, and all varieties of blood."); L_("And deep within the Cathedral Ward is the old grand cathedral.");
            L_("...the birthplace of the Healing Church's special blood, or so they say."); L_("Yharnamites don't share much with outsiders."); L_("Normally, they wouldn't let you near the place, but...");
            L_("The hunt is on tonight. This might be your chance...");
        } else {
            L_("You could try the sewers."); L_("From there the sewers lead to the Cathedral Ward."); L_("The sewers lead from the town south of the Great Bridge to the Cathedral Ward.");
            L_("Not much of a choice with the bridge closed."); L_("I'm afraid I'm of little help now."); L_("Ahh, you needn't concern yourself with me.");
        }
    } else if (W->kind == 1) {      // the little girl at the window
        g_dlg_name = "Little Girl";
        int br = 0; for (int i = 0; i < MAX_INV; i++) if (g_inv[i].n > 0 && (ci_has(g_inv[i].key, "brooch") || ci_has(g_inv[i].label, "brooch"))) { br = i + 1; break; }
        if (br) { g_inv[br - 1].n--; L_("...Was it really her?"); L_("...Mummy... mummy..."); L_("Don't leave me alone..."); L_("..."); say("Gave the brooch to the little girl"); }
        else if (!(g_story & 128) && !inv_have("MusicBox")) {      /* she asks; X helps (the rest of her talk, and the Music Box), O refuses (just her goodbye, and she asks again next time) */
            L_("Oh, hello kind hunter."); L_("Are you a hunter?"); L_("Then, please, will you look for my mum?"); g_gl_ask = 2; L_("Really? Oh, thank you!"); L_("My mum wears a red jeweled brooch.");
            L_("If you find my mum, give her this music box."); L_("And when daddy forgets us we play it for him so he remembers."); L_("Thanks for chatting."); L_("Take care, on your hunt.");
        } else { L_("Can you look for my mum?"); L_("My m-mum wears a red jeweled brooch."); L_("Oh, and if you find her, give her that music box I gave you."); L_("Please, I know you can do it."); L_("Take care, on your hunt."); }
    } else if (W->kind == 2) {      // the laughing resident
        g_dlg_name = "Resident";
        L_("I don't reckon you're from 'round here!"); L_("Well, pffft, stuck outside on a night of the hunt!"); L_("Ahh, you poor, poor thing..."); L_("Hahahahaha.....");
    } else if (W->kind == 3) { g_dlg_name = ""; L_("No response. The resident appears to be dead."); }
    else if (W->kind == 4) { g_dlg_name = "Resident"; L_("Wretched outsider!"); L_("Tryin' to fool me to open this door?"); L_("Heavens, the depths of depravity..."); }
    else { g_dlg_name = ""; L_("What happened here?"); }
    #undef L_
    g_dlg_open = 1;
}
static void arena_scene_start(void);
static void npc_talk(int i) {      // Eileen the Crow: what she says depends on whether you have met her and on how far the hunt has gone
    g_doll_post = 0; g_dlg_cont = 0; g_dlg_n = 0; g_dlg_i = 0; g_dlg_who = i; g_dlg_name = "Eileen the Crow"; memset(g_dlg_spk, 0, sizeof g_dlg_spk);
    if (ENS[i].type == 4 && gh_map()) {      // gehrman_boss: his offer, then the choice
        g_dlg_name = "Gehrman";
        if (g_rush) {      /* boss_rush: no offer, he joins the hunt at once */
            g_dlg[g_dlg_n++] = "Dear oh dear. What was it? The hunt, the blood, or the horrible dream?"; g_dlg[g_dlg_n++] = "Tonight, Gehrman joins the hunt...";
            for (int k = 0; k < g_dlg_n; k++) g_dlg_snd[k] = -1;
            g_gh_post = 2; g_dlg_arena = 0; g_dlg_cont = 0; g_dlg_t = 0.0f; g_dlg_open = 1; g_dlg_i = 0; dlg_voice(); return;
        }
        g_dlg[g_dlg_n++] = "Good hunter, you've done well. The night is near its end.";
        g_dlg[g_dlg_n++] = "Now, I will show you mercy.";
        g_dlg[g_dlg_n++] = "You will die, forget the dream, and awake under the morning sun.";
        g_dlg[g_dlg_n++] = "You will be freed... from this terrible hunter's dream...";
        for (int k = 0; k < g_dlg_n; k++) g_dlg_snd[k] = S_GH_1 + k;      // gehrman_voice: his four lines (snd/gh_l1_1.wav ... gh_l4_1.wav)
        g_gh_ask = 1; g_dlg_open = 1; g_dlg_i = 0; dlg_voice(); return;
    }
    if (ENS[i].type == 23 && i == g_md_slot && !strcasecmp(cur_map, "huntersdream")) { g_md_txt[0] = g_rush ? "End Boss Rush" : "Boss Rush"; g_md_txt[1] = "Randomizer (coming soon)"; g_wm_mode = 1; g_wm_n = 2; g_wm_sel = 0; g_wm_open = 1; snd_play(S_LANTERN, 0.5f); return; }      // mode_msg: his menu
    if (ENS[i].type == 23 && !strcasecmp(cur_map, "huntersdream") && hypotf(ENS[i].hx - g_ishop_x, ENS[i].hy - g_ishop_y) < 1.0f) { g_shop_ui = 1; g_ins = 1; g_shop_sel = 0; g_shop_who = i; g_gift = 0; return; }      // ins_shop
    if (ENS[i].type == 23 && !strcasecmp(cur_map, "huntersdream") && hypotf(ENS[i].hx - g_shop_x, ENS[i].hy - g_shop_y) < 1.0f) { g_shop_ui = 1; g_ins = 0; g_shop_sel = 0; g_shop_who = i; g_gift = 0; return; }      // shop_ui: in the Hunter's Dream the messengers sell things
    if (ENS[i].type == 23 && !strcasecmp(cur_map, "huntersdream") && (ENS[i].dl_mode == 1 || ENS[i].dl_mode == 2) && !g_gift_taken[ENS[i].dl_mode - 1]) { g_gift = ENS[i].dl_mode; g_ins = 0; g_shop_ui = 1; g_shop_sel = 0; g_shop_who = i; return; }      // gift_msgr: the two messengers on the stairs give one free weapon each
    if (ENS[i].type == 23) {      // note_open: a messenger's message (the notes in the game are other hunters' own words: these are stand-ins)
        static const char *NM_[14] = { "Beware of beasts ahead", "Try fire", "Visions of horror ahead", "Be wary of ambush", "Treasure ahead", "Tough enemy ahead", "Try bullets", "Time for rest", "Praise the moon", "If only I had a blade", "Be wary of left", "Didn't expect a lantern here", "Hidden path ahead", "Amazing chest ahead" };
        g_dlg_name = "Messenger"; g_note_who = i; g_dlg[g_dlg_n++] = NM_[((int)(fabsf(ENS[i].hx) * 13.0f + fabsf(ENS[i].hy) * 7.0f)) % 14];
        for (int q_ = 0; q_ < g_notes_n; q_++) if (fabsf(g_notes[q_].x - ENS[i].hx) < 0.15f && fabsf(g_notes[q_].y - ENS[i].hy) < 0.15f) { g_dlg[0] = g_notes[q_].t; break; }      // note_text: this messenger's own message for (int k = 0; k < g_dlg_n; k++) g_dlg_snd[k] = -1;
        g_dlg_open = 1; g_dlg_i = 0; return;
    }
    if (ENS[i].type == 22) {      // gehrman_npc: Gehrman (the lines come from his blueprint; speaking order is a reading of it)
        static int gh_rep = 0; g_dlg_name = "Gehrman";
        if (!g_gehr_met) { g_gehr_met = 1; g_dlg[g_dlg_n++] = "Ah-hah, you must be the new hunter."; g_dlg[g_dlg_n++] = "I am..."; g_dlg[g_dlg_n++] = "Gehrman, friend to you hunters."; g_dlg[g_dlg_n++] = "Welcome to the Hunter's Dream. This will be your home, for now,"; g_dlg[g_dlg_n++] = "You're sure to be in a fine haze about now, but don't think too hard about all of this."; g_dlg[g_dlg_n++] = "Just go out and kill a few beasts. It's for your own good."; g_dlg[g_dlg_n++] = "You know, it's just what hunters do! You'll get used to it..."; }
        else if (g_gb_dead && !g_gb_redo && !g_gehr_oedon) { g_gehr_oedon = 1; g_dlg[g_dlg_n++] = "Ascend to Oedon Chapel."; }      /* gehr_oedon: once Gilbert has fallen, the first thing he says is where to go next */
        else switch (gh_rep++ % ((g_gb_dead && !g_gb_redo) ? 5 : 4)) {
            case 4: g_dlg[g_dlg_n++] = "Ascend to Oedon Chapel."; break;
            case 0: g_dlg[g_dlg_n++] = "This was once a safe haven for hunters."; g_dlg[g_dlg_n++] = "A workshop where hunters used blood to enhance their weapons and flesh."; break;
            case 1: g_dlg[g_dlg_n++] = "We don't have as many tools as we once did, but..."; g_dlg[g_dlg_n++] = "You're welcome to use whatever you find."; g_dlg[g_dlg_n++] = "...Even the doll, should it please you..."; break;
            case 2: g_dlg[g_dlg_n++] = "Just go out and kill a few beasts. It's for your own good."; break;
            default: g_dlg[g_dlg_n++] = "You know, it's just what hunters do! You'll get used to it..."; break;
        }
        for (int k = 0; k < g_dlg_n; k++) g_dlg_snd[k] = -1;
        g_dlg_open = 1; g_dlg_i = 0; return;
    }
    if (ENS[i].type == 21 && g_doll_met && !g_doll_talk) { g_doll_ui = 1; g_doll_sel = 0; g_doll_who = i; return; }      // doll_level: her menu (talk / channel echoes / leave)
    g_doll_talk = 0;
    if (ENS[i].type == 21) {      // doll_npc: the Doll
        static int doll_rep = 0; g_dlg_name = "The Doll";
        if (!g_doll_met) { g_doll_met = 1; g_dlg[g_dlg_n++] = "Hello, good hunter."; g_dlg[g_dlg_n++] = "I am a doll, here in this dream to look after you."; g_dlg[g_dlg_n++] = "Honourable hunter, pursue the echoes of blood,"; g_dlg[g_dlg_n++] = "and I will channel them into your strength."; }
        else switch (doll_rep++ % 4) {      /* only her voiced lines */
            case 0: g_dlg[g_dlg_n++] = "Welcome home, good hunter."; break;
            case 1: g_dlg[g_dlg_n++] = "Did you speak with Gehrman?"; g_dlg[g_dlg_n++] = "He was a hunter long, long ago."; break;
            case 2: g_dlg[g_dlg_n++] = "Ahh, the little ones, inhabitants of the dream. They find hunters like yourself..."; g_dlg[g_dlg_n++] = "But still, aren't they sweet? Over time, countless hunters have visited this dream."; break;      /* doll_little: two boxes, one per voice clip (doll_9 ends after 'hunters like yourself'; doll_10 is the rest) */
            default: g_dlg[g_dlg_n++] = "May you find your worth in the waking world."; break;
        }
        { static const struct { const char *t; int s; } DV_[] = { { "Hello, good hunter.", S_DL_1 }, { "I am a doll, here", S_DL_2 }, { "Honourable hunter, pursue", S_DL_3 }, { "and I will channel", S_DL_4 }, { "Welcome home, good hunter.", S_DL_5 }, { "Did you speak with Gehrman", S_DL_6 }, { "He was a hunter long", S_DL_7 }, { "Hunters have told me", S_DL_8 }, { "Ahh, the little ones", S_DL_9 }, { "They find hunters", S_DL_14 }, { "But still, aren't they sweet", S_DL_10 },  { "Over time, countless", S_DL_15 }, { "I do love you.", S_DL_11 }, { "Of course... Isn't that", S_DL_12 }, { "May you find your worth", S_DL_13 } };      /* doll_voice: her lines (snd/doll_1_1.wav ... doll_13_1.wav, cut from the all-dialogues recording); a line with no clip on the card stays silent */
          for (int k = 0; k < g_dlg_n; k++) { g_dlg_snd[k] = -1; for (unsigned q_ = 0; q_ < sizeof DV_ / sizeof DV_[0]; q_++) if (!strncmp(g_dlg[k], DV_[q_].t, strlen(DV_[q_].t))) g_dlg_snd[k] = DV_[q_].s; } }
        g_dlg_open = 1; g_dlg_i = 0; dlg_voice(); return;
    }
    if (!strcasecmp(cur_map, "gascoignearena")) {      // arena_scene: in the arena X plays the scene (first time) or she repeats herself
        if (g_eil_state == 3 && g_hk_scene) {      // hk_fight: the talk after Henryk falls (Eileen's lines of the old arena scene, with the badge at the end if you do not have it yet)
            g_hk_scene = 0; g_dlg_name = "Eileen the Crow";
            g_dlg[g_dlg_n++] = "That's the last of him..."; g_dlg[g_dlg_n++] = "You must've killed Gascoigne as well, then?"; g_dlg[g_dlg_n++] = "..."; g_dlg[g_dlg_n++] = "He was falling apart, I'm sure it had to be done."; g_dlg[g_dlg_n++] = "But try to keep your hands clean."; g_dlg[g_dlg_n++] = "A hunter should hunt beasts."; g_dlg[g_dlg_n++] = "Leave the hunting of hunters to me... Heh heh...";
            if (!badge_have()) { g_dlg[g_dlg_n++] = "Here, to welcome the new hunter."; inv_add("CrowHunterBadge", "CROW HUNTER BADGE", 3, 1); say("Received the Crow Hunter Badge"); snd_play(S_PICKUP, 1.0f); }
            for (int k = 0; k < g_dlg_n; k++) g_dlg_snd[k] = !strncmp(g_dlg[k], "Leave the hunting", 17) ? S_E_LAUGH : (!strncmp(g_dlg[k], "Here, to welcome", 16) ? S_E_WELCOME : -1);
            g_dlg_open = 1; dlg_voice(); return;
        }
        if (g_eil_state == 3 && !badge_have()) { g_dlg[g_dlg_n++] = "Here, to welcome the new hunter."; g_dlg_snd[0] = S_E_WELCOME; inv_add("CrowHunterBadge", "CROW HUNTER BADGE", 3, 1); say("Received the Crow Hunter Badge"); snd_play(S_PICKUP, 1.0f); g_dlg_open = 1; dlg_voice(); return; }      // hk_fight: the badge, if you still have not got it
        if (!g_arena_done) { arena_scene_start(); return; }
        if (g_eil_state == 3) {      // after the Henryk talk she has said her piece: later talks give one short line each, not the same two again
            g_dlg_name = "Eileen the Crow";
            switch (g_eileen_rep++ % 4) {
                case 0: g_dlg[g_dlg_n++] = "What are you still doing here?"; break;
                case 1: g_dlg[g_dlg_n++] = "A hunter must hunt."; break;
                case 2: g_dlg[g_dlg_n++] = "Still lingering about?"; break;
                default: g_dlg[g_dlg_n++] = "Enough trembling in your boots."; break;
            }
            g_dlg_snd[0] = -1; g_dlg_open = 1; g_dlg_i = 0; dlg_voice(); return;
        }
        g_dlg[g_dlg_n++] = "Leave the hunting of hunters to me... Heh heh..."; g_dlg_snd[0] = S_E_LAUGH; g_dlg_open = 1; dlg_voice(); return;
    }
    if (!g_eileen_met) {
        g_dlg[g_dlg_n++] = "Oh, a hunter, are ya? And an outsider?";
        g_dlg[g_dlg_n++] = "What a mess you've been caught up in. And tonight, of all nights.";
        g_dlg[g_dlg_n++] = "Here, to welcome the new hunter.";
        g_dlg[g_dlg_n++] = "Prepare yourself for the worst.";
        g_dlg[g_dlg_n++] = "There are no humans left. They're all flesh-hungry beasts, now.";
        g_eileen_met = 1; inv_add("CrowHunterBadge", "CROW HUNTER BADGE", 3, 1); say("Received the Crow Hunter Badge");      // (talk to her at the Drydock and she gives it; skip her and she hands it over after the Henryk fight instead)
    } else switch (g_eileen_rep++ % 5) {
        case 0: g_dlg[g_dlg_n++] = "What are you still doing here?"; break;
        case 1: g_dlg[g_dlg_n++] = "Still lingering about?"; g_dlg[g_dlg_n++] = "Enough trembling in your boots."; break;
        case 2: g_dlg[g_dlg_n++] = "What's wrong? A hunter, unnerved by a few beasts?"; g_dlg[g_dlg_n++] = "Heh heh..."; g_dlg[g_dlg_n++] = "No matter. Without fear in our hearts, we're little different from the beasts themselves."; break;
        case 3: g_dlg[g_dlg_n++] = "A hunter must hunt."; break;
        default: g_dlg[g_dlg_n++] = "...Tell the doll I said hello..."; if (!g_doll_hi) { g_doll_hi = 1; maplog("doll secret: unlocked%s%s", "", ""); } break;      // doll_secret: only before Gascoigne falls (after that she leaves the Drydock for the arena)
    }
    for (int k = 0; k < g_dlg_n; k++) g_dlg_snd[k] = !strncmp(g_dlg[k], "Oh, a hunter", 12) ? S_E_OH : !strncmp(g_dlg[k], "What a mess", 11) ? S_E_MESS : !strncmp(g_dlg[k], "Here, to welcome", 16) ? S_E_WELCOME : !strncmp(g_dlg[k], "Heh heh", 7) ? S_E_LAUGH : -1;
    g_dlg_open = 1; g_dlg_i = 0; dlg_voice();
}
static void arena_scene_start(void) {      // arena_scene: Henryk and Eileen, after Gascoigne (speakers and order are a reading of the arena script: edit here)
    static const struct { const char *who, *txt; } L[] = {
        { "Henryk", "*Gasp* *Gasp*" },
        { "Henryk", "That wasn't necessary of you..." },
        { "Henryk", "But you have my thanks." },
        { "Henryk", "We made it, with our lives. You're not bad at all." },
        { "Eileen the Crow", "You must've killed Gascoigne as well, then?" },
        { "Eileen the Crow", "..." },
        { "Eileen the Crow", "He was falling apart, I'm sure it had to be done." },
        { "Eileen the Crow", "But try to keep your hands clean." },
        { "Eileen the Crow", "A hunter should hunt beasts." },
        { "Eileen the Crow", "Leave the hunting of hunters to me... Heh heh..." } };
    g_dlg_n = 0; g_dlg_i = 0; g_dlg_who = -1; g_dlg_name = "";
    for (int k = 0; k < (int)(sizeof L / sizeof L[0]) && k < 12; k++) { g_dlg[k] = L[k].txt; g_dlg_spk[k] = L[k].who; g_dlg_snd[k] = !strncmp(L[k].txt, "Leave the hunting", 17) ? S_E_LAUGH : -1; g_dlg_n++; }
    g_dlg_open = 1; g_arena_done = 1; g_dlg_arena = 1; dlg_voice();
}
static float g_chair_dz; static int g_chair_dz_ld;      // chairs_lower: the sickroom's loose wheelchairs float above the floor: they are put on it, plus ux0:data/bbpsx/chair_dz.txt (metres, L1 + R1 + D-pad up / down in the sickroom changes it)
static void chairs_lower(void) {
    if (strcasecmp(cur_map, "ic_firstfloorsickroom")) return;
    if (!g_chair_dz_ld) { g_chair_dz_ld = 1; FILE *f = fopen("ux0:data/bbpsx/chair_dz.txt", "r"); if (f) { if (fscanf(f, "%f", &g_chair_dz) != 1) g_chair_dz = 0.0f; fclose(f); } }
    { static int lg_; if (!lg_) { lg_ = 1; char t_[60]; snprintf(t_, sizeof t_, "chairs_lower: %d chairs", g_nwch); maplog("%s%s", t_, ""); } }
    for (int k = 0; k < g_nwch; k++) {
        if (g_wch[k] < 0 || g_wch[k] >= (int)nInst) continue;
        if (!g_wch_have[k]) { memcpy(g_wch_orig[k], insts[g_wch[k]].m, sizeof g_wch_orig[k]); g_wch_have[k] = 1; }
        float *m = insts[g_wch[k]].m; memcpy(m, g_wch_orig[k], sizeof g_wch_orig[k]);
        float gz; if (cw_floor(&world, m[12], m[13], m[14] + 1.0f, &gz) && m[14] - gz > 0.03f && m[14] - gz < 2.0f) m[14] = gz;
        m[14] += g_chair_dz;
    }
}

// gilbert_bed_gone: once Gilbert is dead the bed he was strapped to is gone too (mesh moved out of sight, its collision removed); calling him back puts it all back
static struct { int i; float v[9]; } g_gbr_bk[2500]; static int g_gbr_n = 0, g_gbr_gone = 0;
static void gb_bed_apply(void) {
    if (!gb_map() || g_nwch <= 0) { g_gbr_n = 0; g_gbr_gone = 0; return; }
    { static const void *wp_; static int wn_; if (wp_ != (const void *)world.tris || wn_ != world.ntris) { wp_ = world.tris; wn_ = world.ntris; g_gbr_gone = 0; g_gbr_n = 0; } }      // a freshly loaded map: nothing has been removed yet
    int want = !GB_ALIVE;
    for (int k = 0; k < g_nwch; k++) if (g_wch[k] >= 0 && g_wch[k] < (int)nInst && !g_wch_have[k]) { memcpy(g_wch_orig[k], insts[g_wch[k]].m, sizeof g_wch_orig[k]); g_wch_have[k] = 1; }
    if (want && !g_gbr_gone) {
        g_gbr_n = 0;
        for (int k = 0; k < g_nwch; k++) {
            if (g_wch[k] < 0 || g_wch[k] >= (int)nInst) continue;
            const float *m = g_wch_orig[k]; const Drawable *d = &draws[insts[g_wch[k]].draw];
            for (uint16_t p = 0; p < d->nparts; p++) {
                const Geom *g = &geoms[d->parts[p].geom]; if (!g->cv || !g->ci || g->nidx > 9000) continue;
                for (uint32_t t = 0; t + 2 < g->nidx; t += 3) {
                    float P_[9]; for (int j = 0; j < 3; j++) { const float *q_ = g->cv + (size_t)g->ci[t + j] * 5; P_[j*3] = m[0]*q_[0] + m[4]*q_[1] + m[8]*q_[2] + m[12]; P_[j*3+1] = m[1]*q_[0] + m[5]*q_[1] + m[9]*q_[2] + m[13]; P_[j*3+2] = m[2]*q_[0] + m[6]*q_[1] + m[10]*q_[2] + m[14]; }
                    for (int w_ = 0; w_ < world.ntris && g_gbr_n < 2500; w_++) { float *v_ = world.tris[w_].v; if (fabsf(P_[0] - v_[0]) > 0.01f || fabsf(P_[1] - v_[1]) > 0.01f || fabsf(P_[2] - v_[2]) > 0.01f) continue; float d_ = 0; for (int j = 3; j < 9; j++) d_ += fabsf(P_[j] - v_[j]); if (d_ > 0.03f) continue;
                        g_gbr_bk[g_gbr_n].i = w_; memcpy(g_gbr_bk[g_gbr_n].v, v_, sizeof g_gbr_bk[0].v); g_gbr_n++;
                        v_[0] = 0; v_[1] = 0; v_[2] = -9999; v_[3] = 0.01f; v_[4] = 0; v_[5] = -9999; v_[6] = 0; v_[7] = 0.01f; v_[8] = -9999; }
                }
            }
            insts[g_wch[k]].m[14] = -300.0f;
        }
        g_gbr_gone = 1; { char t_[80]; snprintf(t_, sizeof t_, "gilbert bed removed: %d collision triangles", g_gbr_n); maplog("%s%s", t_, ""); }
    } else if (!want && g_gbr_gone) {
        for (int i = 0; i < g_gbr_n; i++) memcpy(world.tris[g_gbr_bk[i].i].v, g_gbr_bk[i].v, sizeof g_gbr_bk[0].v);
        for (int k = 0; k < g_nwch; k++) if (g_wch[k] >= 0 && g_wch[k] < (int)nInst) memcpy(insts[g_wch[k]].m, g_wch_orig[k], sizeof g_wch_orig[k]);
        g_gbr_gone = 0; g_gbr_n = 0;
    } else if (want) { for (int k = 0; k < g_nwch; k++) if (g_wch[k] >= 0 && g_wch[k] < (int)nInst) insts[g_wch[k]].m[14] = -300.0f; }
}
