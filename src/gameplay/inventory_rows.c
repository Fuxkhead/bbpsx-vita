// gameplay/inventory_rows.c: inventory rows and item descriptions
static int inv_rows(InvRow *out, int tab, int vials, int bullets, int assign) {
    int n = 0; if (assign) tab = 0;
    if (assign && assign < 20) { memset(&out[n], 0, sizeof out[n]); snprintf(out[n].label, sizeof out[n].label, "EMPTY THE SLOT"); out[n].kind = 3; n++; }
    if (assign >= 20) {                                                   // attire: every piece that was converted (option 0 = the Hunter's own)
        int slot = assign - 20, cnt = slot ? 8 : 10;
        for (int k = 0; k < cnt; k++) if (k == 0 ? g_att_own[slot][0] : (g_att_has[slot][k] && g_att_own[slot][k])) { memset(&out[n], 0, sizeof out[n]); snprintf(out[n].key, 24, "%d", k); snprintf(out[n].label, sizeof out[n].label, "%s", slot ? ATT_BODY_N[k] : ATT_HAT_N[k]); out[n].kind = 5; n++; }
        return n;
    }
    if (assign >= 10) {                                                   // a weapon list for slot assign-10: right hand slots 0 1, left hand slots 2 3
        int hand = (assign - 10) >= 2;
        for (int w = 0; w < NWPN; w++) if (WPN[w].hand == hand && w != 3 && g_wown[w]) { memset(&out[n], 0, sizeof out[n]); snprintf(out[n].key, 24, "%d", w); snprintf(out[n].label, sizeof out[n].label, "%s", WPN[w].name); out[n].kind = 4; n++; }
        return n;
    }
    if (tab == 0 && !assign) {
        memset(&out[n], 0, sizeof out[n]); snprintf(out[n].key, 24, "bloodvial"); snprintf(out[n].label, sizeof out[n].label, "BLOOD VIAL"); out[n].cat = 0; out[n].n = vials; out[n].kind = 1; n++;
        memset(&out[n], 0, sizeof out[n]); snprintf(out[n].key, 24, "quicksilverbullet"); snprintf(out[n].label, sizeof out[n].label, "QUICKSILVER BULLET"); out[n].cat = 1; out[n].n = bullets; out[n].kind = 2; n++;
    }
    if (!assign && (tab == 3 || tab == 4)) {      /* inv_categories: the weapons you own, by hand (to look at: they are equipped from the equipment screen) */
        for (int w = 0; w < NWPN; w++) if (WPN[w].name[0] && WPN[w].hand == (tab == 4) && w != 3 && g_wown[w]) { memset(&out[n], 0, sizeof out[n]); snprintf(out[n].key, 24, "%d", w); snprintf(out[n].label, sizeof out[n].label, "%s", WPN[w].name); out[n].kind = 4; n++; }
        return n;
    }
    if (!assign && tab == 5) {      /* the attire you own: hats first (cat 20), then garbs (cat 21) */
        for (int slot = 0; slot < 2; slot++) { int cnt = slot ? 8 : 10;
            for (int k = 0; k < cnt; k++) if (k == 0 ? g_att_own[slot][0] : (g_att_has[slot][k] && g_att_own[slot][k])) { memset(&out[n], 0, sizeof out[n]); snprintf(out[n].key, 24, "%d", k); snprintf(out[n].label, sizeof out[n].label, "%s", slot ? ATT_BODY_N[k] : ATT_HAT_N[k]); out[n].kind = 5; out[n].cat = 20 + slot; n++; } }
        return n;
    }
    for (int i = 0; i < MAX_INV; i++) {
        if (g_inv[i].n <= 0) continue;
        if (trans_name(g_inv[i].key) || trans_name(g_inv[i].label)) {      /* bt_shown: the Bullet Transfuser is listed with the key items now (it used to be hidden) */
            if (tab != 1 || assign) continue;
            memset(&out[n], 0, sizeof out[n]); snprintf(out[n].key, 24, "%s", g_inv[i].key); snprintf(out[n].label, sizeof out[n].label, "%s", "BULLET TRANSFUSER"); out[n].cat = 3; out[n].n = g_inv[i].n; out[n].kind = 0; n++; continue;
        }
        if (g_inv[i].cat == 4) continue;      // attire_hidden: garbs and hats are worn from the attire menu, never listed as items
        { int sl_, k_; if (att_from_item(g_inv[i].key, g_inv[i].label, &sl_, &k_) && g_inv[i].cat >= 4) { g_att_own[sl_][k_] = 1; g_inv[i].n = 0; continue; } }      // a garb filed under another category is converted into wearable attire
        int c = inv_cat_fix(g_inv[i].key, g_inv[i].cat), t = c == 3 ? 1 : (c >= 4 && c <= 6) ? 2 : 0;
        if (t != tab) continue;
        memset(&out[n], 0, sizeof out[n]); snprintf(out[n].key, 24, "%s", g_inv[i].key); snprintf(out[n].label, sizeof out[n].label, "%s", !strcasecmp(g_inv[i].key, "LightningPaper") ? "BOLT PAPER" : (g_inv[i].label[0] ? g_inv[i].label : g_inv[i].key)); out[n].cat = c; out[n].n = g_inv[i].n; out[n].kind = 0; n++;
    }
    return n;
}
static const char *inv_desc(const InvRow *r) {         // item text in the dialogue font: lowercase, punctuation, {BUTTON} icons
    if (r->kind == 1) return "Special blood used in ministration. Restores HP.\nAlways equipped. Press {TRIANGLE} to drink one.";
    if (r->kind == 2) return "Special bullets used with hunter firearms.\nTheir strength depends on your bloodtinge.\nAlways equipped. Fire with {L1}.";
    if (r->kind == 3) return "Takes what is in this slot out.";
    if (r->kind == 4) return WPN[atoi(r->key)].desc;
    if (r->kind == 5) return r->cat >= 20 ? "An article of attire.\nWorn from the attire slots of the equipment screen." : "An article of attire.\nPress {X} to wear it.";
    if (r->kind == 0 && (trans_name(r->key) || trans_name(r->label))) return "A hunter tool that turns your own blood into bullets.\nPress SELECT: you give up 30% of your full health and get\n5 blood bullets. They are spent before your quicksilver\nbullets and come on top of them, even past the usual limit.\nYou need more health than it costs. The red +5 under the\nbullet counter shows the blood bullets you hold.";
    if (ci_has(r->key, "firepaper")) return "Coarse paper that applies fire to weapons when rubbed.\nLasts 90 seconds. Not for the Tonitrus.";
    if (ci_has(r->key, "knife")) return "Throwing knife with a finely serrated blade.\nOne of the old hunter Henryk's favorite weapons.\n12 damage. Use it from a quick slot.";
    if (ci_has(r->key, "blacksky")) return "Soft eye blessed by a phantasm. Rub the orb and the rock\nwill tumble and soar. Costs one quicksilver bullet and no\nstamina. Needs 16 arcane. Silent, and scales with arcane.";
    if (ci_has(r->key, "coldblood")) { int e_ = coldblood_echoes(r->key); static char cb_[160]; snprintf(cb_, sizeof cb_, ci_has(r->key, "thick") ? "Can be consumed to acquire a large amount of blood echoes.\nGives %d blood echoes. Use it from a quick slot." : "Droplet of coldblood containing blood echoes.\nGives %d blood echoes. Use it from a quick slot.", e_); return cb_; }
    if (ci_has(r->key, "lightningpaper")) return "Coarse paper that applies bolt to weapons when rubbed.\nLasts 90 seconds. Not for the Tonitrus.";
    if (ci_has(r->key, "antidote")) return "Small medicinal tablets that counteract poison.\nUse it from a quick slot.";
    if (ci_has(r->key, "sedative")) return "Liquid medicine concocted at Byrgenwerth. Calms the nerves.\nFrenzy builds at a fifth of the rate for 45 seconds.\nUse it from a quick slot.";
    if (ci_has(r->key, "pebble")) return "Small pebbles found throughout Yharnam. Can be thrown\nat foes. Quite thrilling. Lures creatures to where it lands.\nUse it from a quick slot.";
    if (ci_has(r->key, "molotov")) return "Explodes in raging flames when thrown against an object.\nLeaves a burning patch and breaks barrels.\nScales with arcane.";
    if (ci_has(r->key, "musicbox") || ci_has(r->key, "music box")) return "A small music box received from a young Yharnam girl.\nTwo names can be made out. Play it at the beast Gascoigne\nin the second phase of his fight, once per fight.";
    if (ci_has(r->key, "monocular")) return "Monocular used to view things up close. Not a hunter's\ntool, but a simple antique. Use it from a quick slot for a\nfirst-person shooting view.";
    if (ci_has(r->key, "brooch")) return "A woman's bright-red brooch, engraved with the name Viola.\nA keepsake. It has no use yet.";
    if (ci_has(r->key, "huntersmark")) return "A dangling, upside-down rune etched in one's mind.\nThe mark of a hunter. Use it from a quick slot to clear your\nblood echoes and wake in the Hunter's Dream.\nRecommend to keep at least one on hand in case you end up where you shouldn't be.";
    if (ci_has(r->key, "losthunter")) return "A badge left to a hunter who hunts the lost. Earned\nwhen Gilbert fell. It opens the way to the Oedon Chapel,\nwhere a note tells of a lake under a white sky and the\nlantern that falls there. Reading it opens Moonside Lake\nand the Holy Moonlight Sword in the Dream.";
    if (ci_has(r->key, "badge")) return "Badge of a hunter of hunters, who hunts those addled\nwith blood. Opens the insight shop to the Blades of Mercy\nand Eileen's clothes.";
    if (ci_has(r->key, "twin")) return "Two solid shards that form in coldblood.\nEmbedded in weapons at the workshop to fortify them.";
    if (ci_has(r->key, "chunk")) return "A large piece of blood stone, embedded in weapons at the\nworkshop. Offer it at the Dream's lantern to bring the\nfallen bosses back.";
    if (ci_has(r->key, "shard")) return "A solid shard that forms in coldblood.\nEmbedded in weapons at the workshop to fortify them.";
    switch (r->cat) {
        case 2: return "A hunter's tool.\nYou carry it but cannot use it yet.";
        case 3: return "A key.\nWalk up to its door and press {X} to unlock it.";
        case 4: return "An article of attire.";
        case 5: return "A material for the workshop.\nKeep it safe.";
        default: return "A curious thing found in Yharnam.";
    }
}
typedef struct { float x, y, z, yaw; int type; } Spawn;        // creature placements from the map: type 1 = rat, 2 = carrion crow
