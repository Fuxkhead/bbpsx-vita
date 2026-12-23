// BBPSX Vita level viewer: loads level_junction.bin (BBL2) and lets you walk
// around it with collision.
// Controls: left stick = move, right stick = look, CROSS held = run,
//           SELECT = toggle walk / free-fly camera (free-fly: R up, L down),
//           TRIANGLE = drink a blood vial, L1 = pistol, front touch = lock on (tap) / switch target (flick), D-pad up = respawn enemies + refill, SQUARE = transform the cleaver, START = respawn (hold 1.5 s = quit).
#include <vitaGL.h>
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/touch.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/gxm.h>
#include <psp2/audioout.h>
#include <psp2/power.h>
#include <psp2/appmgr.h>
#include <psp2/io/stat.h>
#include <malloc.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/io/dirent.h>
#include "collision.h"
#include "mipgen.h"
#include "ps1shader.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <strings.h>
#include <math.h>
#include <stdint.h>
#include <stddef.h>

// The game is one translation unit: every part below is included here, once, and only here.
// The order matters: a part can use what the parts above it define. Everything is static.
#include "core/state.c"
#include "world/level.c"
#include "world/interact_state.c"
#include "cutscenes/state.c"
#include "tables/hd_intro_camera.c"
#include "gameplay/hazards_state.c"
#include "gameplay/inventory.c"
#include "gameplay/equipment.c"
#include "gameplay/inventory_rows.c"
#include "world/interact_load.c"
#include "world/props.c"
#include "actors/hunter_model.c"
#include "actors/hunter_weapons.c"
#include "actors/hunter_attire.c"
#include "actors/hunter_anim.c"
#include "actors/hunter_skin.c"
#include "ui/hud_base.c"
#include "tables/font_atlas.c"
#include "ui/text.c"
#include "tables/big_titles.c"
#include "ui/boss_hud.c"
#include "ui/icons.c"
#include "ui/menu.c"
#include "ui/hud.c"
#include "core/math_config.c"
#include "render/character_draw.c"
#include "actors/enemy_state.c"
#include "world/levers.c"
#include "actors/enemy_shared.c"
#include "fx/stains.c"
#include "audio/sound.c"
#include "fx/blood.c"
#include "fx/fire.c"
#include "render/lights.c"
#include "fx/fire_draw.c"
#include "fx/weapon_fx.c"
#include "combat/hit_tests.c"
#include "actors/enemy_anims.c"
#include "actors/enemy_combat.c"
#include "actors/npc_duel.c"
#include "actors/enemy_ai.c"
#include "bosses/state.c"
#include "world/house_fire.c"
#include "tables/map_defaults.c"
#include "bosses/moves.c"
#include "bosses/dream_amygdala.c"
#include "bosses/setup.c"
#include "bosses/limbs.c"
#include "bosses/specials.c"
#include "bosses/gehrman.c"
#include "bosses/update.c"
#include "bosses/arena_wall.c"
#include "tables/fog_texture.c"
#include "bosses/fog_gates.c"
#include "combat/lockon.c"
#include "combat/guns.c"
#include "combat/breakables.c"
#include "combat/throwables.c"
#include "world/links.c"
#include "editors/texture_editor.c"
#include "render/static_batch.c"
#include "world/floor_materials.c"
#include "audio/ambience_music.c"
#include "world/level_unload.c"
#include "actors/npc_dialogue.c"
#include "actors/enemy_spawn.c"
#include "editors/object_editor.c"
#include "editors/enemy_placer.c"
#include "actors/enemy_setup.c"
#include "save/save.c"
#include "world/doors.c"
#include "world/sky.c"
#include "world/map_load.c"
#include "ui/splash.c"
#include "ui/title.c"
#include "ui/death.c"
#include "world/loaders.c"
#include "render/post.c"
#include "cutscenes/opening.c"
#include "actors/messenger_gear.c"

int main(void) {
    sceIoMkdir("ux0:data", 0777); sceIoMkdir("ux0:data/bbpsx", 0777); sceIoMkdir("ux0:data/bbpsx/snd", 0777);      // a fresh install has no data folder yet: the saves need it
    float projM[16];
    load_config();
    vglInitExtended(0x800000, RES_W, RES_H, 0x1000000, SCE_GXM_MULTISAMPLE_NONE);
    g_crackdbg = file_exists_("ux0:data/bbpsx/crackdbg.txt");
    { FILE *cf2_ = fopen("ux0:data/bbpsx/crt.txt", "r"); if (cf2_) { int v_; if (fscanf(cf2_, "%d", &v_) == 1 && v_ >= 0 && v_ <= 31) g_crt = v_; fclose(cf2_); } }
    { FILE *rf_ = fopen("ux0:data/bbpsx/rain.txt", "r"); if (rf_) { float v_; if (fscanf(rf_, "%f", &v_) == 1 && fabsf(v_) <= 20.0f) g_rain_v = v_; fclose(rf_); } }      // rain_fall
    g_lefty = 1;      // left_hand: always on now (it matches the attack buttons); no menu row, no lefty.txt
    { FILE *sg_ = fopen("ux0:data/bbpsx/snapgrid.txt", "r"); if (sg_) { float w_ = 0, h_ = 0; if (fscanf(sg_, "%f %f", &w_, &h_) == 2 && w_ >= 160 && w_ <= 960 && h_ >= 90 && h_ <= 544) { g_snap_w = w_; g_snap_h = h_; } fclose(sg_); } }
    splash_begin();
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    if (file_exists_("ux0:data/bbpsx/dock_safe.txt")) { scePowerSetArmClockFrequency(333); scePowerSetBusClockFrequency(166); scePowerSetGpuClockFrequency(111); scePowerSetGpuXbarClockFrequency(111); maplog("dock_safe: normal clocks (333 / 166 / 111 / 111), for a dock or a weak power supply%s%s", "", ""); }      /* dock_safe: the stock Vita clocks draw much less power: a VitaDock fed from a Raspberry Pi can brown out at full clocks and the console switches off */
    else { scePowerSetArmClockFrequency(444); scePowerSetBusClockFrequency(222); scePowerSetGpuClockFrequency(222); scePowerSetGpuXbarClockFrequency(166); }      // full clocks (the Vita defaults to 333 MHz)
    { char ck_[120]; snprintf(ck_, sizeof ck_, "clocks now: cpu %d bus %d gpu %d xbar %d MHz", scePowerGetArmClockFrequency(), scePowerGetBusClockFrequency(), scePowerGetGpuClockFrequency(), scePowerGetGpuXbarClockFrequency()); maplog("%s%s", ck_, ""); }      /* clock_log: what the Vita really runs at after the game asked (an overclock plugin may override it) */
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);    // front screen: tap = lock on / off, flick left / right = switch target

    links_load();
    ui_ok = load_ui("ux0:data/bbpsx/ui.bin") || load_ui("app0:ui.bin");      // loaded first so the title menu can draw the button art
    if (title_run() == 1) g_ngp_go = 1;      // title screen: pick the hunter (3 slots), then save_load reads that slot; new game plus starts once the world is running
    save_load();
    { FILE *gk_ = fopen("ux0:data/bbpsx/givekey.txt", "r"); if (gk_) { char ln_[96]; int got_ = 0;      // givekey: a key that was lost (picked up while the bag was full): put "SewerKey" (or "SewerKey|SEWER KEY") on its own line in this file; it is added once, then the file is deleted
        while (fgets(ln_, sizeof ln_, gk_)) { ln_[strcspn(ln_, "\r\n")] = 0; if (!ln_[0]) continue; char *bar_ = strchr(ln_, '|'); char lab_[48]; if (bar_) { *bar_ = 0; snprintf(lab_, sizeof lab_, "%s", bar_ + 1); } else { size_t j_ = 0; for (const char *c_ = ln_; *c_ && j_ < sizeof lab_ - 2; c_++) { if (j_ && *c_ >= 'A' && *c_ <= 'Z' && lab_[j_ - 1] != ' ') lab_[j_++] = ' '; lab_[j_++] = (*c_ >= 'a' && *c_ <= 'z') ? *c_ - 32 : *c_; } lab_[j_] = 0; }
            inv_add(ln_, lab_, 3, 1); got_++; maplog("givekey: added %s%s", ln_, ""); }
        fclose(gk_); if (got_) remove("ux0:data/bbpsx/givekey.txt"); } }
    lastpos_load();      // lastpos: start in the map you left off in (the position is restored once the Hunter exists)
    if (!g_hd_done && !g_lamp_set && file_exists_("ux0:data/bbpsx/level_ic_firstfloorsickroom.bin")) { snprintf(start_map, sizeof start_map, "ic_firstfloorsickroom"); g_lp_set = 0; }      // new_game_start: a new game begins in the clinic's first floor sickroom
    int ok = 0;
    {   // the start map (links.txt "start = ..."); level_junction.bin is the default
        char l1[160]; snprintf(l1, sizeof l1, "ux0:data/bbpsx/level_%s.bin", start_map);
        // models must exist before the first map builds its enemy list, so only load the files here; enemies are set up below
        char l2[160]; snprintf(l2, sizeof l2, "app0:level_%s.bin", start_map);
        char i1[160], i2[160]; snprintf(i1, sizeof i1, "ux0:data/bbpsx/interact_%s.bin", start_map); snprintf(i2, sizeof i2, "app0:interact_%s.bin", start_map);
        ok = load_level(l1) || load_level(l2); if (ok) { floor_load(start_map); sky_load(start_map); notes_load(start_map); brk_load(start_map); }
        if (ok && !(load_interact(i1) || load_interact(i2)) && !strcmp(start_map, "junction")) { if (!load_interact("ux0:data/bbpsx/interact.bin")) load_interact("app0:interact.bin"); }
        if (ok) snprintf(cur_map, sizeof cur_map, "%s", start_map); if (ok) { levers_load(cur_map); doors_strip(cur_map); map_tune(cur_map); }
        { char t[200]; snprintf(t, sizeof t, "start map '%s' ok=%d, %d loaders, %d links, %d maps, %d ladders", start_map, ok, nLdrs, nLinks, nMaps, nLads); maplog("%s%s", t, ""); }
        ldr_prepare();
    }
    int hunter_ok = load_hunter("ux0:data/bbpsx/hunter.bin") || load_hunter("app0:hunter.bin");
    if (hunter_ok) { int nc = hunter_add_anims("ux0:data/bbpsx/hunter_cine.bin"); g_hd_anim = -1; for (uint32_t q_ = 0; q_ < H.nA; q_++) if (!strncmp(H.anim[q_].name, "HunterCutscene_HuntersDreamIntro", 31)) g_hd_anim = (int)q_; { char t[80]; snprintf(t, sizeof t, "hd_intro: %d cinematic anims, hd anim %d", nc, g_hd_anim); maplog("%s%s", t, ""); } }      // hd_intro
    if (hunter_ok) { int nw = hunter_add_weapons("ux0:data/bbpsx/weapons.bin"); if (!nw) nw = hunter_add_weapons("app0:weapons.bin"); { char t[60]; snprintf(t, sizeof t, "%d weapon models added (weapons.bin)", nw); maplog("%s%s", t, ""); } { int nt = hunter_add_attire("ux0:data/bbpsx/attire.bin"); if (!nt) nt = hunter_add_attire("app0:attire.bin"); if (nt) { char t[60]; snprintf(t, sizeof t, "%d attire pieces added (attire.bin)", nt); maplog("%s%s", t, ""); } } { int na = hunter_add_anims("ux0:data/bbpsx/hunter_anims.bin"); if (!na) na = hunter_add_anims("app0:hunter_anims.bin"); if (na) { char t[60]; snprintf(t, sizeof t, "%d extra Hunter animations added (hunter_anims.bin)", na); maplog("%s%s", t, ""); } { int n3 = hunter_add_anims("ux0:data/bbpsx/hunter_anims3.bin"); if (!n3) n3 = hunter_add_anims("app0:hunter_anims3.bin"); { char t[60]; snprintf(t, sizeof t, "%d WL grab anims (hunter_anims3.bin)", n3); maplog("%s%s", t, ""); } } { int n2 = hunter_add_anims("ux0:data/bbpsx/hunter_anims2.bin"); if (!n2) n2 = hunter_add_anims("app0:hunter_anims2.bin"); if (n2) { char t[60]; snprintf(t, sizeof t, "%d heavy / charged Hunter animations added (hunter_anims2.bin)", n2); maplog("%s%s", t, ""); } } hunter_layers_load("ux0:data/bbpsx/hunter_layers.txt"); if (!g_lay_ok) hunter_layers_load("app0:hunter_layers.txt"); maplog(g_lay_ok ? "legs / upper body layers loaded%s%s" : "no hunter_layers.txt: charging / gripping stops him%s", "", ""); } }
    ui_ok = ui_ok || load_ui("ux0:data/bbpsx/ui.bin") || load_ui("app0:ui.bin"); load_icons("ux0:data/bbpsx/itemicons.bin") || load_icons("app0:itemicons.bin"); load_icons("ux0:data/bbpsx/papericons.bin") || load_icons("app0:papericons.bin"); load_icons("ux0:data/bbpsx/menuart.bin") || load_icons("app0:menuart.bin");      // menu_art: slot frame + the three menu tab pictures      // item_icons
    {   // enemy models: 0 = Yharnamite (enemy.bin), 1 = rat (rat.bin), 2 = carrion crow (crow.bin); each loaded once, then copied per enemy
        static const char *files[3] = { "enemy.bin", "rat.bin", "crow.bin" };
        int have[3] = { 0, 0, 0 };
        for (int t = 0; t < 3; t++) {
            ECUR = &PROTO[t]; CUR = &ENEMY;
            char p1[64], p2[64]; snprintf(p1, sizeof p1, "ux0:data/bbpsx/%s", files[t]); snprintf(p2, sizeof p2, "app0:%s", files[t]);
            have[t] = load_hunter(p1) || load_hunter(p2);
            if (have[t]) enemy_init_anims(t);
        }
        for (int t = 0; t < 3; t++) en_have[t] = have[t];
        {   // werewolf, rabid dog, troll
            static const char *nf[21] = { "werewolf.bin", "rabiddog.bin", "troll.bin", "yh_board.bin", "yh_shield.bin", "yh_torch.bin", "yh_gun.bin", "dograt.bin", "dogcrow.bin", "crowdog.bin", "giantpig.bin", "werepig.bin", "wheelchair.bin", "trollbrick.bin", "eileen.bin", "henryk.bin", "doll.bin", "gehrman.bin", "messenger.bin", "switch.bin", "wl.bin" };
            for (int k = 0; k < 21; k++) {
                int t = 5 + k; ECUR = &PROTO[proto_of(t)]; CUR = &ENEMY;
                char p1[64], p2[64]; snprintf(p1, sizeof p1, "ux0:data/bbpsx/%s", nf[k]); snprintf(p2, sizeof p2, "app0:%s", nf[k]);
                en_have[t] = load_hunter(p1) || load_hunter(p2);
                if (en_have[t] && t == 23) msg_hat_tune();
                if (en_have[t] && t == 19 && !fopen_exists("ux0:data/bbpsx/eileen_noblades.txt")) { g_wadd_only = 1; int nb_ = hunter_add_weapons("ux0:data/bbpsx/weapons.bin"); if (!nb_) nb_ = hunter_add_weapons("app0:weapons.bin"); g_wadd_only = 0; { char t_[80]; snprintf(t_, sizeof t_, "eileen: %d Blades of Mercy meshes added (skin bones %d)", nb_, (int)ENEMY.nAt); maplog("%s%s", t_, ""); } }      // eil_bom
                if (en_have[t] && t == 20 && !fopen_exists("ux0:data/bbpsx/henryk_nobuss.txt")) { g_wadd_only = 2; int nb_ = hunter_add_weapons("ux0:data/bbpsx/weapons.bin"); if (!nb_) nb_ = hunter_add_weapons("app0:weapons.bin"); g_wadd_only = 0; { char t_[100]; snprintf(t_, sizeof t_, "henryk: %d blunderbuss meshes added (skin bones %d)", nb_, (int)ENEMY.nAt); maplog("%s%s", t_, ""); } }      /* npc_buss: the Hunter's blunderbuss in his left hand (henryk_nobuss.txt: none) */
                if (en_have[t] && t == 8 && !fopen_exists("ux0:data/bbpsx/no_sabertorch.txt")) g_yh8_torch = yh_add_part(1);      /* sabre_torch: the yh_board.bin sabre men hold a burning torch up in their empty left hand */
                if (en_have[t]) enemy_init_anims(t == 18 ? 7 : t);      // 18: the brick troll is a troll (troll_brick)
                if (en_have[t] && t >= 12 && ECUR->a_idle < 0 && ECUR->a_run < 0 && ECUR->a_walk < 0) { en_have[t] = 0; { char t_[100]; snprintf(t_, sizeof t_, "creature %d has no idle / walk / run animation: not spawned", t); maplog("%s%s", t_, ""); } }      // chimera_guard
                maplog("creature: %s %s", nf[k], en_have[t] ? "ok" : "missing");
            }
        }
        {   // Father Gascoigne: gas.bin (hunter form, axe + pistol) and gasbeast.bin
            ECUR = &PROTO[3]; CUR = &ENEMY;
            int ga = load_hunter("ux0:data/bbpsx/gas.bin") || load_hunter("app0:gas.bin"), gb = 0;
            if (ga) { CUR = &GASB; gb = load_hunter("ux0:data/bbpsx/gasbeast.bin") || load_hunter("app0:gasbeast.bin"); }
            if (ga && gb) boss_init();
            maplog("boss: gas.bin %s%s", ga ? "ok" : "missing", gb ? ", gasbeast.bin ok" : ", gasbeast.bin missing");
            CUR = &GILC; { int gl_ = load_hunter("ux0:data/bbpsx/gilb.bin") || load_hunter("app0:gilb.bin"); if (gl_) gb_init(); maplog("boss: gilb.bin %s%s", gl_ ? "ok" : "missing", ""); }      // gilbert_boss
            g_ml_now = file_exists_("ux0:data/bbpsx/moonlight_now.txt");
            if (file_exists_("ux0:data/bbpsx/burial.txt")) { g_burial_test = 1; g_burial_now = file_exists_("ux0:data/bbpsx/burial_now.txt"); maplog("burial.txt: the Burial Blade is sold after Gehrman falls (weapon 14)%s%s", "", ""); }      /* burial_weapon: weapons.bin built with --burial carries it as its own weapon */
    CUR = &GEHC; { int gh_ = load_hunter("ux0:data/bbpsx/gehr.bin") || load_hunter("app0:gehr.bin"); if (gh_) { gh_init(); gh_cane_hide(); } maplog("boss: gehr.bin %s%s", gh_ ? "ok" : "missing", ""); }      // gehrman_boss
            CUR = &CBC; { g_amyg_on = 0; int cl = load_hunter("ux0:data/bbpsx/clericbeast.bin") || load_hunter("app0:clericbeast.bin"); /* lazy_boss: the Amygdala and the Moon Presence are loaded only in their own arenas (rom_assets) */ maplog("boss: moonp1.bin %s%s", g_moon_have ? "ok (moon arena)" : "missing", ""); CUR = &CBC; if (cl) cb_init(); maplog("boss: amyg.bin %s%s", g_amg_have ? "ok (Rom arena)" : "missing", "");      /* rom_arena: both models load; the arena picks one */ maplog("boss: clericbeast.bin %s%s", cl ? "ok" : "missing", ""); }
        }
        setup_enemies();
        if (ok) { mstate_restore(); mstate_restore_enemies(); }
    }
    CUR = &HUNT;

    glViewport(0, 0, RES_W, RES_H);
    if (g_lowfb) { FILE *rf_ = fopen("ux0:data/bbpsx/res3d.txt", "r"); if (rf_) { int v_; if (fscanf(rf_, "%d", &v_) == 1 && v_ >= 0 && v_ < 5) { g_r3i = v_; g_r3_user = v_; g_r3w = LOWRES_W[v_]; g_r3h = LOWRES_H[v_]; } fclose(rf_); } lowres_make(); }      /* lowres_3d */
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glClearColor(0.07f, 0.06f, 0.09f, 1.0f);
    if (g_crackdbg) glClearColor(1.0f, 0.0f, 1.0f, 1.0f);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    {   // 70 degree vertical fov
        { FILE *tb_ = fopen("ux0:data/bbpsx/tbias.txt", "r"); if (tb_) { float v_; if (fscanf(tb_, "%f", &v_) == 1 && fabsf(v_) <= 50.0f) g_tbias = v_; fclose(tb_); } }
        { FILE *nf_ = fopen("ux0:data/bbpsx/near.txt", "r"); if (nf_) { float v_; if (fscanf(nf_, "%f", &v_) == 1 && v_ >= 0.03f && v_ <= 0.6f) g_near = v_; fclose(nf_); } }
        float n = g_near, f = 80.0f, t = n * tanf(35.0f * 3.14159265f / 180.0f);
        float r = t * ((float)RES_W / (float)RES_H);
        glFrustum(-r, r, -t, t, n, f);
        frustum_mat(projM, -r, r, -t, t, n, f);
    }
    glMatrixMode(GL_MODELVIEW);

    // dark fog helps the sewer mood and hides pop-in
    GLfloat fogc[4] = {0.07f, 0.06f, 0.09f, 1.0f};
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogf(GL_FOG_START, FOG_START);          // PS1-style: closer, heavier fog
    glFogf(GL_FOG_END, FOGV_END);
    glFogfv(GL_FOG_COLOR, fogc);
    glEnable(GL_FOG);

    // PS1 shader (vertex snapping, affine ladders, fog); falls back to fixed function if it fails to build
    static PS1Shader ps1;
    int ps1_ok = ps1_build(&ps1);
    static PS1Shader ps1o; int ps1o_ok = ps1_ok && !g_ps1_tdith && (g_ps1_dith ? ps1_build_src(&ps1o, ps1_vert_src_d, ps1_frag_src_od) : ps1_build_src(&ps1o, ps1_vert_src, ps1_frag_src_o));      // opaque_fast
    static PS1Shader ps1L, ps1oL; static GLint lit_u[2][9];      // light_shader
    int lit_ok = ps1o_ok && g_ps1_dith && lit_build(&ps1L, lit_u[0], ps1_vert_src_l, ps1_frag_src_dl) && lit_build(&ps1oL, lit_u[1], ps1_vert_src_l, ps1_frag_src_odl);
    { FILE *lf_ = fopen("ux0:data/bbpsx/light_off.txt", "rb"); if (lf_) { fclose(lf_); g_lit_user = 0; maplog("lighting: OFF (light_off.txt)%s%s", "", ""); } lf_ = fopen("ux0:data/bbpsx/light.txt", "r"); if (lf_) { int v_ = 1; if (fscanf(lf_, "%d", &v_) == 1) g_lit_user = v_ ? 1 : 0; fclose(lf_); } g_lit_okv = lit_ok; }
    { FILE *wf_ = fopen("ux0:data/bbpsx/wlg_face.txt", "r"); if (wf_) { float w_; if (fscanf(wf_, "%f", &w_) == 1) { g_wlg_face = w_; g_wlg_file = 1; } fclose(wf_); } }
    g_ares_on = !file_exists_("ux0:data/bbpsx/autores_off.txt");
    g_ob_lvl = 0; g_ob_bad = 1; remove("ux0:data/bbpsx/oblur.txt");      /* ob_removed: object blur is switched off for good (the code stays, nothing runs it; an old oblur.txt is deleted so it cannot come back) */
    { FILE *mf_ = fopen("ux0:data/bbpsx/mblur.txt", "r"); if (mf_) { int v_ = 0; if (fscanf(mf_, "%d", &v_) == 1 && v_ >= 0 && v_ <= 5) g_mb_lvl = v_; fclose(mf_); } }
    { FILE *ff_ = fopen("ux0:data/bbpsx/fps.txt", "r"); if (ff_) { int v_ = 0; if (fscanf(ff_, "%d", &v_) == 1 && (v_ == 60 || v_ == 30 || v_ == 24)) g_fps_cap = v_; else if (v_ == 45) g_fps_cap = 30;      /* (a saved 45 becomes 30) */ fclose(ff_); } }
    { float d_; FILE *df_ = fopen("ux0:data/bbpsx/dark.txt", "r"); if (df_) { if (fscanf(df_, "%f", &d_) == 1 && d_ >= 0.0f && d_ <= 0.7f) g_dark = d_; fclose(df_); } }
    { float k_; FILE *kf_ = fopen("ux0:data/bbpsx/fog_k.txt", "r"); if (kf_) { if (fscanf(kf_, "%f", &k_) == 1 && k_ >= 0.3f && k_ <= 1.0f) g_fog_k = k_; fclose(kf_); } kf_ = fopen("ux0:data/bbpsx/fog_dist.txt", "r"); if (kf_) { float d_ = 0.0f; if (fscanf(kf_, "%f", &d_) == 1 && d_ >= 8.0f && d_ <= 150.0f) g_fog_def = d_; fclose(kf_); } kf_ = fopen("ux0:data/bbpsx/stick_noy.txt", "r"); if (kf_) { int n_ = 0; if (fscanf(kf_, "%d", &n_) == 1) g_noy = n_ ? 1 : 0; fclose(kf_); } }
    { float a_; FILE *lf_ = fopen("ux0:data/bbpsx/light_amb.txt", "r"); if (lf_) { if (fscanf(lf_, "%f", &a_) == 1 && a_ >= 0.3f && a_ <= 1.3f) g_lit_amb = a_; fclose(lf_); } lf_ = fopen("ux0:data/bbpsx/light_int.txt", "r"); if (lf_) { if (fscanf(lf_, "%f", &a_) == 1 && a_ >= 0.1f && a_ <= 3.0f) g_lit_int = a_; fclose(lf_); } }
    maplog("lighting shader: %s%s", lit_ok ? "on" : "off (the compiler refused it)", "");
    maplog("ps1 opaque fast path: %s%s", ps1o_ok ? "on" : "off", "");
    maplog("ps1 fog: %s%s", g_ps1_dith ? "dithered" : "plain (the compiler refused the dither shader)", "");      maplog("ps1 texture dither: %s%s", g_ps1_tdith ? "on" : "off (plain shader)", "");      // dither_fog
    int use_ps1 = ps1_ok, snap_on = 0; remove("ux0:data/bbpsx/snap.txt");      /* snap_removed: vertex snapping is off for good and has no menu row */
    {   // grey 1x1 texture for parts that have no texture
        uint8_t grey[4] = {128, 128, 128, 255};
        glGenTextures(1, &whiteTex);
        glBindTexture(GL_TEXTURE_2D, whiteTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, grey);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }

    gem_init();

    sphere_init();
    glEnable(GL_ALPHA_TEST);                   // textures with cut-out alpha
    glAlphaFunc(GL_GREATER, 0.33f);

    Player pl = { spawnX, spawnY, spawnZ - 0.9f, 0.0f, 0 };   // feet; falls to the floor on the first frames
    float fly_x = 0, fly_y = 0, fly_z = 0;
    int flying = 0;
    int alpha_on = 1;
    unsigned prev_buttons = 0;
    float circ_hold = 0.0f; int circ_tap = 0;
    float yaw = 0.0f, pitch = 0.0f;
    float face = 0.0f, cam_dist = CAM_DIST;                     // Hunter heading, current camera distance
    if (g_lp_set && !strcasecmp(g_lp_map, cur_map)) { pl.x = g_lp_x; pl.y = g_lp_y; pl.z = g_lp_z + 0.3f; face = g_lp_yaw; yaw = g_lp_yaw; maplog("lastpos: resumed in %s%s", cur_map, ""); }      // lastpos
    int a_idle = hunter_ok ? hunter_anim_find("Hunter_Idle") : -1;
    // the Hunter's Axe in both hands uses Gascoigne's own two-handed animations (make_axeanims.sh adds them to hunter_anims.bin)
    int a_fist[3] = { hunter_ok ? hunter_anim_find("HunterHand_AtkInitR-L") : -1, hunter_ok ? hunter_anim_find("HunterHand_AtkL-R") : -1, hunter_ok ? hunter_anim_find("HunterHand_AtkR-L") : -1 }, n_fist = 0, i_fist = 0;      // bare hands: the Hunter's own punch set (make_fistanims.sh)
    { int t_[3]; for (int q = 0; q < 3; q++) if (a_fist[q] >= 0) t_[n_fist++] = a_fist[q]; for (int q = 0; q < n_fist; q++) a_fist[q] = t_[q]; }
    int a_bom[4] = { hunter_ok ? hunter_anim_find("HunterBoM_R-LInit") : -1, hunter_ok ? hunter_anim_find("HunterBoM_L-R") : -1, hunter_ok ? hunter_anim_find("HunterBoM_R-L") : -1, hunter_ok ? hunter_anim_find("HunterBoM_R-LAlt") : -1 }, n_bom = 0, i_bom = 0;      // Blades of Mercy: the right blade swings, then the left, then the right again (make_bomanims.sh)
    { int t_[4]; for (int q = 0; q < 4; q++) if (a_bom[q] >= 0) t_[n_bom++] = a_bom[q]; for (int q = 0; q < n_bom; q++) a_bom[q] = t_[q]; }
    { char t_[80]; snprintf(t_, sizeof t_, "blades of mercy: %d swing animations found (hunter_anims.bin)", n_bom); maplog("%s%s", t_, ""); }
    int a_walk2h = hunter_ok ? hunter_anim_pick("AxeTransWalkF", NULL) : -1, a_sprint2h = hunter_ok ? hunter_anim_pick("AxeTransSprint", NULL) : -1;      /* walk2h: the Hunter's own two-handed walk and sprint (the axe's opened form; the Burial Blade uses them too), from hunter_anims2.bin (make_heavyanims.sh) */
    if (a_sprint2h >= 0) H.anim[a_sprint2h].loop = 1; if (a_walk2h >= 0) H.anim[a_walk2h].loop = 1;      /* never hold the last frame while moving */
    int a_idle2h = hunter_ok ? hunter_anim_pick("Idle2H", NULL) : -1, a_run2h = hunter_ok ? hunter_anim_pick("Run2H", NULL) : -1, a_2htr = hunter_ok ? hunter_anim_pick("2HTransform", NULL) : -1, a_2hspin = hunter_ok ? hunter_anim_pick("2HSpinAttack", NULL) : -1;
    int a_2hatk[3] = { hunter_ok ? hunter_anim_pick("2HSwingHori1", NULL) : -1, hunter_ok ? hunter_anim_pick("2HHeavyHori", NULL) : -1, hunter_ok ? hunter_anim_pick("2HStab1", NULL) : -1 }, n_2hatk = 0, i_2hatk = 0;
    { int t_[3]; for (int q = 0; q < 3; q++) if (a_2hatk[q] >= 0) t_[n_2hatk++] = a_2hatk[q]; for (int q = 0; q < n_2hatk; q++) a_2hatk[q] = t_[q]; }
    int a_mlatk[5] = { hunter_ok ? hunter_anim_find("HunterAxeTrans_Slam") : -1, hunter_ok ? hunter_anim_pick("2HHeavyHori", NULL) : -1, hunter_ok ? hunter_anim_find("HunterAxeTrans_HeavySlam") : -1, hunter_ok ? hunter_anim_pick("2HSwingHori1", NULL) : -1, hunter_ok ? hunter_anim_pick("2HStab1", NULL) : -1 }, n_mlatk = 0, i_mlatk = 0;      int a_mlswp = a_mlatk[1]; static int g_ml_swp;      /* the horizontal swipe, and whether it has just been played forward (the next R plays it backwards) */
    /* the opened Moonlight Sword's own attack list (the Axe and the Burial Blade keep the three above): the Hunter's two-handed slams, where his hands stay close together on the hilt so the left arm hardly has to move, and Gascoigne's heavy horizontal swing. Gascoigne's other swing and his stab were made for a weapon with the hands up to 1.3 m apart: the left shoulder had to swing 150 degrees to reach the hilt and popped into the torso. They are only used if ux0:data/bbpsx/moon_atk_all.txt exists, or if the slams are missing (hunter_anims2.bin not on the card) */
    { int nmax_ = file_exists_("ux0:data/bbpsx/moon_atk_all.txt") ? 5 : 3; int t_[5]; for (int q = 0; q < nmax_; q++) if (a_mlatk[q] >= 0) t_[n_mlatk++] = a_mlatk[q]; if (n_mlatk == 0) for (int q = 3; q < 5; q++) if (a_mlatk[q] >= 0) t_[n_mlatk++] = a_mlatk[q]; for (int q = 0; q < n_mlatk; q++) a_mlatk[q] = t_[q]; }
    int a_run  = hunter_ok ? hunter_anim_find("Hunter_Run")  : -1;
    int a_walk   = hunter_ok ? hunter_anim_pick("WalkF", "Walk") : -1;
    int a_sprint = hunter_ok ? hunter_anim_pick("Sprint", NULL) : -1;
    int a_roll   = hunter_ok ? hunter_anim_pick("RollFront", "Roll") : -1;
    int a_attack = hunter_ok ? hunter_anim_pick("AttackInitR-L", "AttackInit") : -1;
    int a_hurt   = hunter_ok ? hunter_anim_pick("Small", "HurtSmall") : -1;
    // directional animations (used while strafing with L1); anything missing falls back to the forward one
    static const char *sfx8[8] = { "F", "FR", "R", "BR", "B", "BL", "L", "FL" };      // sector 0 = forward, clockwise
    int a_walk8[8], a_run8[8], a_dodge[4];                                           // a_dodge: 0 front, 1 back, 2 left, 3 right
    for (int k = 0; k < 8; k++) {
        char nm[24];
        snprintf(nm, sizeof nm, "Walk%s", sfx8[k]); a_walk8[k] = hunter_ok ? hunter_anim_pick(nm, NULL) : -1;
        if (k == 0) a_run8[k] = a_run; else { snprintf(nm, sizeof nm, "Run%s", sfx8[k]); a_run8[k] = hunter_ok ? hunter_anim_pick(nm, NULL) : -1; }
    }
    for (int k = 1; k <= 3; k++) { int t_ = a_walk8[k]; a_walk8[k] = a_walk8[8 - k]; a_walk8[8 - k] = t_; t_ = a_run8[k]; a_run8[k] = a_run8[8 - k]; a_run8[8 - k] = t_; }      /* strafe_swap: the left and right strafe animations are swapped (the coat tail then trails the right way in the wind) */
    a_dodge[0] = a_roll;
    a_dodge[1] = hunter_ok ? hunter_anim_pick("QuickstepBack", NULL) : -1;
    a_dodge[2] = hunter_ok ? hunter_anim_pick("QuickstepLeft", NULL) : -1;
    a_dodge[3] = hunter_ok ? hunter_anim_pick("QuickstepRight", NULL) : -1;
    float toni_t = -1.0f, toni_dur = 1.3f;
    int lay_act = -1; float t_act = 0.0f, lay_w = 0.0f; static float lay_loco[(64 + 4) * 12];
    int hv_chg[N_HVY], hv_atk[N_HVY], chg_i = -1, chg_latch = 0; float chg_t = -1.0f, chg_hold = 0.0f, atk_mult = 1.0f;
    for (int q = 0; q < N_HVY; q++) { hv_chg[q] = HVY[q].chg && hunter_ok ? hunter_anim_find(HVY[q].chg) : -1; hv_atk[q] = hunter_ok ? hunter_anim_find(HVY[q].atk) : -1; }
    int spin_on = 0, spin_left = 0, spin_latch = 0; float spin_hold = 0.0f; uint8_t spin_hit[MAX_ENEMIES]; memset(spin_hit, 0, sizeof spin_hit); int spin_seg = 0;      /* spin_rot: which turn of the spin we are in (the hit list is cleared each turn) */
    float attack_t = -1.0f, attack_dur = 0.55f, hurt_t = -1.0f, hurt_dur = 0.5f;
    float dodge_t = -1.0f, dodge_dur = 0.8f, dodge_vx = 0.0f, dodge_vy = 0.0f, atk_vx = 0.0f, atk_vy = 0.0f;
    int dodge_anim = -1;
    int a_jst = hunter_ok ? hunter_anim_pick("SprintJumpStart", NULL) : -1, a_jen = hunter_ok ? hunter_anim_pick("SprintJumpEnd", NULL) : -1; float jump_t = -1.0f, jland_t = -1.0f, spr_gap = -1.0f; int spr_was = 0, circ_eat = 0;      // player_jump: X with nothing to interact with; the Hunter's own sprint-jump start / end animations (make_jumpanims.sh)
    int a_heal = -1; const char *heal_names[] = { "Heal", "BloodVial", "Vial", "Drink", "UseItem", "Item", "Consume", "Injection" };
    for (unsigned k = 0; hunter_ok && a_heal < 0 && k < sizeof heal_names / sizeof *heal_names; k++) a_heal = hunter_anim_pick(heal_names[k], NULL);
    int a_mbox = -1; if (hunter_ok) {      /* mbox_anim: any Hunter animation with "musicbox" in its name (not a stagger); every candidate is written to the maplog once */
        for (uint32_t i_ = 0; i_ < H.nA; i_++) if (ci_has(H.anim[i_].name, "music")) { char t_[120]; snprintf(t_, sizeof t_, "hunter anim %u: %s (%d frames)", (unsigned)i_, H.anim[i_].name, (int)H.anim[i_].nf); maplog("%s%s", t_, ""); if (a_mbox < 0 && ci_has(H.anim[i_].name, "box") && !ci_has(H.anim[i_].name, "stagger")) a_mbox = (int)i_; }
        maplog(a_mbox >= 0 ? "music box animation: found%s%s" : "music box animation: none in hunter_anims%s%s", "", ""); }
    int a_heal_keep = a_heal, a_throw = -1; { const char *tn_[3] = { "ThrowQuick", "ThrowDefault", "Throw" }; for (int k = 0; hunter_ok && a_throw < 0 && k < 3; k++) a_throw = hunter_anim_pick(tn_[k], NULL); }      // throwables: the item-throw pose, if the animations have one
    int a_wlg_s = hunter_ok ? hunter_anim_pick("WLGrabbedStart", NULL) : -1, a_wlg_l = hunter_ok ? hunter_anim_pick("WLGrabbedLoop", NULL) : -1;
    int pgo_seen = 0; float pstag_t = -1.0f, pstag_dur = 2.0f; int a_vicm = hunter_ok ? hunter_anim_pick("Visceraled", NULL) : -1;
    int a_pcnt = hunter_ok ? hunter_anim_pick("Countered", NULL) : -1, a_pvis = hunter_ok ? hunter_anim_pick("1HVisceraled", NULL) : -1; float pvis_t = -1.0f;      // Gascoigne's own stagger / visceral-victim animations, if hunter.bin carries them
    { char t_[100]; snprintf(t_, sizeof t_, "player stagger anims: Countered=%d 1HVisceraled=%d Visceraled=%d", a_pcnt, a_pvis, a_vicm); maplog("%s%s", t_, ""); }
    if (a_pcnt < 0) a_pcnt = a_vicm; if (a_pvis < 0) a_pvis = a_vicm;
    if (hunter_ok && a_pcnt < 0) a_pcnt = hunter_anim_pick("Big", NULL);                 // not in hunter.bin yet: the big hurt reaction stands in
    if (hunter_ok && a_pvis < 0) a_pvis = hunter_anim_pick("Big", NULL);
    if (a_vicm < 0) a_vicm = a_pcnt;
    g_trch_anim = hunter_ok ? hunter_anim_find("HunterTrch_Atk1") : -1; if (hunter_ok && g_trch_anim < 0) g_trch_anim = hunter_anim_pick("Trch_Atk", NULL); { char t_[80]; snprintf(t_, sizeof t_, "torch swing animation: %d", g_trch_anim); maplog("%s%s", t_, ""); }      /* torch_swing */
    int a_shoot = hunter_ok ? hunter_anim_pick("ShootPistol", NULL) : -1, a_visc = hunter_ok ? hunter_anim_pick("Visceral", NULL) : -1;
    int flame_on = 0; float flame_clk = 0.0f, flame_hit_t = 0.0f; int a_flame = hunter_ok ? hunter_anim_has("SprayerShootIdle") : -1, a_fl_mv[4] = { hunter_ok ? hunter_anim_has("SprayerShootWalkF") : -1, hunter_ok ? hunter_anim_has("SprayerShootWalkB") : -1, hunter_ok ? hunter_anim_has("SprayerShootWalkL") : -1, hunter_ok ? hunter_anim_has("SprayerShootWalkR") : -1 };
    float since_gun = 99.0f, gun_t = -1.0f, gun_dur = 0.0f, gun_fire_t = 0.0f, visc_t = -1.0f, visc_dur = 1.0f, visc_hf = 0.5f, visc_tx = 0.0f, visc_ty = 0.0f; int gun_fired = 0, visc_idx = -1, visc_done = 0, bullets = g_start_bullets;
    int atk_rev = 0; float since_atk = 99.0f;
    int a_attack_open = hunter_ok ? hunter_anim_pick("AtkTransInitD-U", "AtkTransD-U") : -1, atk_anim = -1;
    int xf_cur = 0, wa_open = -1, wa_close = -1, wa_oidle = -1, wa_cidle = -1, wa_cur = -1, cl_open = 0, xform_to = 0; float wt = 0.0f, xform_t = -1.0f, xform_dur = 0.0f;
    if (hunter_ok && H.nWA) {
        wa_open = weapon_pick("Open"); wa_close = weapon_pick("Close"); wa_oidle = weapon_pick("OpenIdle"); wa_cidle = weapon_pick("CloseIdle");
        wa_cur = wa_cidle >= 0 ? wa_cidle : wa_close; wt = 999.0f;                      // start in the closed form
    }
    float heal_t = -1.0f, heal_dur = 1.3f; int heal_bt = 0, heal_bt_done = 0, heal_done = 0, heal_toni = 0, vials = g_start_vials;
    if (hunter_ok) {                                            // list the Hunter's animations so names can be checked
        FILE *lf = fopen("ux0:data/bbpsx/anims.txt", "w");
        if (lf) { for (uint32_t i = 0; i < H.nA; i++) fprintf(lf, "%s\n", H.anim[i].name); fprintf(lf, "heal anim: %d\n", a_heal); fclose(lf); }
    }
    // doors and ladders
    int a_sw = hunter_ok ? hunter_anim_pick("SwitchPull", NULL) : -1, a_door = hunter_ok ? hunter_anim_pick("OpenDoorAway", NULL) : -1, a_med = hunter_ok ? hunter_anim_pick("MedDoorsAway", NULL) : -1;
    int a_lup = hunter_ok ? hunter_anim_pick("LadderClimbUp", NULL) : -1, a_lupst = hunter_ok ? hunter_anim_pick("LadderClimbUpStart", NULL) : -1;
    int a_ldnst = hunter_ok ? hunter_anim_pick("LadderClimbDownStart", NULL) : -1, a_lidle = hunter_ok ? hunter_anim_pick("LadderIdle", NULL) : -1;
    int a_ltop = hunter_ok ? hunter_anim_pick("LadderReachTop", NULL) : -1;
    if (a_lup >= 0) { H.anim[a_lup].loop = 1; g_drift_anim = a_lup; }
    if (a_lidle >= 0) H.anim[a_lidle].loop = 1;
    int ix_dsw = -1, gate_i = -1; float gate_t = 0.0f;
    int ix_door = -1, ix_sw = -1, ix_anim = -1, ix_col = 0, ix_trav = 0; float ix_t = -1.0f, ix_dur = 1.0f, ix_sx = 0, ix_sy = 0, ix_vx = 0, ix_vy = 0, ix_face = 0;
    int lad_i = -1, lad_ph = 0, lad_dir = 0, lad_anim = -1, lad_top = 0, lad_cut = 0; float lad_t = 0.0f, lad_dur = 0.8f, lad_z = 0.0f, lad_z0 = 0.0f, lad_ztop = 0.0f, lad_dd = 0.75f, lad_sx = 0, lad_sy = 0, lad_face = 0;
    float hp = HP_MAX, stam = STAM_MAX, stam_delay = 0.0f, rally = 0.0f, rally_wait = 0.0f;
    int pending_hurt = 0, swing_hit = 0, fall_air = 0; float step_acc = 0.6f, lad_sacc = 0.0f, fall_vz = 0.0f, fall_px = 0.0f, fall_py = 0.0f, fall_pz = 0.0f;
    int a_cur = a_idle >= 0 ? a_idle : 0, a_prev = -1;
    float t_cur = 0.0f, t_prev = 0.0f, blend = 0.0f, blend_len = ANIM_BLEND;
    if (hunter_ok) pitch = -0.25f;                              // look slightly down at him
    if (en_ok) { for (int i = 0; i < NUM_ENEMIES; i++) enemy_reset(i, pl.x, pl.y, pl.z); mstate_restore_enemies(); }     // (...then lay the remembered dead back down)
    int lock_idx = -1, last_hit = 0, lock_pt = 0, lock_prev = -1, lock_pt_log = 0; float prev_ry = 0.0f; float prev_rx = 0.0f;
    float dead_t = -1.0f, dead_back = 0.0f; int a_death = hunter_ok ? hunter_anim_find("HunterDeath_Fall1") : -1; if (hunter_ok && a_death < 0) a_death = hunter_anim_pick("Fall1", "Death");     // YOU DIED: seconds since dying
    int ngp_intro = 0; int fade_st = 0, ld_armed = 0; float fade_a = 0.0f; char pend_map[40] = "", pend_ld[40] = ""; int pend_lamp = 0;      // map changes: 1 = fading out, 2 = fading in
    int ft_down = 0, ft_flicked = 0; float ft_x0 = 0, ft_y0 = 0, ft_lx = 0, ft_ly = 0, ft_t = 0;
    float start_held = 0.0f;
    int fails = 0;
    float tsec = 0.0f;
    snd_init();                                                      // sound starts once everything is loaded
    if ((g_intro_new || file_exists_("ux0:data/bbpsx/intro_test.txt")) && !g_ngp_go) { intro_play(projM, &ps1, use_ps1); }      // gi_intro: a new hunter
    uint64_t last = sceKernelGetProcessTimeWide();

    for (;;) {
        SceCtrlData pad;
        sceCtrlPeekBufferPositive(0, &pad, 1);
        if (dead_t >= 0.0f) { pad.buttons &= SCE_CTRL_START; pad.lx = pad.ly = pad.rx = pad.ry = 128; }      // dead: no control
        if (g_hd_wait && g_cut_t < 0.0f) { pad.buttons = 0; pad.lx = pad.ly = pad.rx = pad.ry = 128; }      // hd_wait: no control in the second before the Hunter's Dream intro
        if (g_da_hold) { pad.buttons = 0; pad.lx = pad.ly = pad.rx = pad.ry = 128; }      // dream_amyg: you cannot move while he holds you
        if (g_cut_t >= 0.0f) { if (pad.buttons & SCE_CTRL_START) g_cut_t = 1000.0f; pad.buttons = 0; pad.lx = pad.ly = pad.rx = pad.ry = 128; }      // night_cut: no control during the cutscene, START skips it
        unsigned wm_real = pad.buttons; int wm_mask = 0;
        if (g_shop_ui || g_up_ui || g_lamp_ui || g_store_ui) {      // storage / shop_ui / up_ui / lamp_menu: the messengers' shop, the workbench and the lantern's menu (the world keeps running and you can still move)
            unsigned p0 = pad.buttons & ~prev_buttons;
            if (g_store_ui) {
                int kd_[128], ix_[128]; int n_ = store_rows(kd_, ix_); if (g_store_sel >= n_) g_store_sel = n_ > 0 ? n_ - 1 : 0;
                if ((p0 & SCE_CTRL_UP) && g_store_sel > 0) g_store_sel--;
                if ((p0 & SCE_CTRL_DOWN) && g_store_sel < n_ - 1) g_store_sel++;
                if ((p0 & SCE_CTRL_CROSS) && n_ > 0) {
                    int k_ = kd_[g_store_sel], i_ = ix_[g_store_sel];
                    if (k_ == 3) {      // item_store: bag -> storage
                        const InvSlot *src_ = &g_inv[i_]; int d_ = -1; for (int q_ = 0; q_ < MAX_INV; q_++) if (g_istore[q_].n > 0 && !strcasecmp(g_istore[q_].key, src_->key)) { d_ = q_; break; }
                        if (d_ < 0) for (int q_ = 0; q_ < MAX_INV; q_++) if (g_istore[q_].n <= 0) { d_ = q_; break; }
                        if (d_ < 0) { snd_play(S_UIBAD, 0.8f); say("STORAGE FULL"); }
                        else { if (g_istore[d_].n <= 0) g_istore[d_] = *src_; else { g_istore[d_].n += src_->n; if (g_istore[d_].n > 99) g_istore[d_].n = 99; } g_inv[i_].n = 0; snd_play(S_PICKUP, 0.7f); save_write(0); }
                    } else if (k_ == 4) {      // item_store: storage -> bag
                        InvSlot *src_ = &g_istore[i_];
                        if (!inv_room(src_->key)) { snd_play(S_UIBAD, 0.8f); say("BAG FULL"); }
                        else { inv_add(src_->key, src_->label, src_->cat, src_->n); src_->n = 0; snd_play(S_PICKUP, 0.7f); save_write(0); }
                    } else if (k_ == 0) {
                        if (g_wstore[i_]) { g_wstore[i_] = 0; g_wown[i_] = 1; snd_play(S_PICKUP, 0.7f); save_write(0); }
                        else { int eq_ = 0; for (int q_ = 0; q_ < 4; q_++) if (g_eq[q_] == i_) eq_ = 1; if (eq_) { snd_play(S_UIBAD, 0.8f); say("UNEQUIP IT FIRST"); } else { g_wown[i_] = 0; g_wstore[i_] = 1; snd_play(S_PICKUP, 0.7f); save_write(0); } }
                    } else {
                        int sl_ = k_ - 1;
                        if (g_astore[sl_][i_]) { g_astore[sl_][i_] = 0; g_att_own[sl_][i_] = 1; snd_play(S_PICKUP, 0.7f); save_write(0); }
                        else if (g_att[sl_] == i_) { snd_play(S_UIBAD, 0.8f); say("TAKE IT OFF FIRST"); }
                        else { g_att_own[sl_][i_] = 0; g_astore[sl_][i_] = 1; snd_play(S_PICKUP, 0.7f); save_write(0); }
                    }
                }
                if (p0 & SCE_CTRL_CIRCLE) g_store_ui = 0;
                if (g_lamp_i >= 0 && g_lamp_i < nLamps && pt_dist(pl.x, pl.y, lamps_[g_lamp_i].x, lamps_[g_lamp_i].y) > 1.5f) g_store_ui = 0;
                if (g_lamp_i < 0 && !store_near_r(pl.x, pl.y, pl.z, 3.2f)) g_store_ui = 0;
            } else if (g_lamp_ui) {
                if ((p0 & SCE_CTRL_UP) && g_lamp_sel > 0) g_lamp_sel--;
                if ((p0 & SCE_CTRL_DOWN) && g_lamp_sel < (g_lamp_light ? 1 : (g_lamp_ws ? 3 : 2))) g_lamp_sel++;
                if ((p0 & SCE_CTRL_CROSS) && g_lamp_light) {      // lamp_light: the first time at a lantern: light it (or not)
                    if (g_lamp_sel == 0 && g_lamp_i >= 0 && g_lamp_i < nLamps) { lamp_light_it(cur_map, lamps_[g_lamp_i].x, lamps_[g_lamp_i].y); if (g_insight < 99) g_insight++; g_flash = 0.8f; snd_play(S_LANTERN, 1.0f); snd_play(S_REFRESH, 0.8f); say("THE LANTERN IS LIT"); save_write(0); maplog("lantern lit: %s%s", cur_map, ""); }
                    g_lamp_ui = 0; g_lamp_light = 0;
                }
                else if (p0 & SCE_CTRL_CROSS) { if (g_lamp_ws && g_lamp_sel == 2) { g_lamp_ui = 0; g_store_ui = 1; g_store_sel = 0; snd_play(S_LANTERN, 0.6f); } else if (g_lamp_sel == (g_lamp_ws ? 3 : 2)) g_lamp_ui = 0; else { g_lamp_go = g_lamp_sel + 1; g_lamp_ui = 0; } }
                if (p0 & SCE_CTRL_CIRCLE) { g_lamp_ui = 0; g_lamp_light = 0; }
                if (g_lamp_i >= 0 && g_lamp_i < nLamps && pt_dist(pl.x, pl.y, lamps_[g_lamp_i].x, lamps_[g_lamp_i].y) > 1.5f) g_lamp_ui = 0;
            } else if (g_shop_ui) {
                g_shop_held[0] = vials; g_shop_held[1] = bullets; g_shop_held[2] = inv_med("antidote"); g_shop_held[3] = inv_med("sedative"); g_shop_held[4] = inv_med("pebble"); g_shop_held[5] = inv_med("molotov"); g_shop_held[6] = inv_med("firepaper"); g_shop_held[7] = inv_med("lightningpaper"); g_shop_held[8] = inv_med("knife"); g_shop_held[9] = inv_med("huntersmark");
                int ids_[48]; int n_ = shop_items(ids_); if (g_shop_sel >= n_) g_shop_sel = n_ - 1;
                if ((p0 & SCE_CTRL_UP) && g_shop_sel > 0) g_shop_sel--;
                if ((p0 & SCE_CTRL_DOWN) && g_shop_sel < n_ - 1) g_shop_sel++;
                if (p0 & SCE_CTRL_CROSS) {
                    int id_ = ids_[g_shop_sel];
                    if (id_ >= 400) {      // ins_shop: pay with insight
                        const InsItem *ii_ = &INS_ITEMS[id_ - 400];
                        if (ii_->kind == 4) {      // messenger_hats: buy (once) and wear, or wear one you own
                            int a_ = ii_->a;
                            if (a_ == 0 || ((g_mhat_own >> a_) & 1)) { g_mhat = a_; say(a_ ? "THE MESSENGERS WEAR IT" : "THE MESSENGERS GO BARE-HEADED"); snd_play(S_PICKUP, 0.6f); save_write(0); }
                            else if (g_insight < ii_->cost) { snd_play(S_HIT, 0.3f); say("NOT ENOUGH INSIGHT"); }
                            else { g_insight -= ii_->cost; g_mhat_own |= 1 << a_; g_mhat = a_; say("BOUGHT IT - THE MESSENGERS WEAR IT"); snd_play(S_PICKUP, 0.9f); save_write(0); }
                        } else
                        if (ii_->kind != 0) {      // a weapon or attire: bought once
                            if (ins_own(id_ - 400)) { snd_play(S_HIT, 0.3f); say("YOU ALREADY OWN IT"); }
                            else if (g_insight < ii_->cost) { snd_play(S_HIT, 0.3f); say("NOT ENOUGH INSIGHT"); }
                            else { g_insight -= ii_->cost; if (ii_->kind == 1) g_wown[ii_->a] = 1; else g_att_own[ii_->kind == 3 ? 1 : 0][ii_->a] = 1; { char t_[64]; snprintf(t_, sizeof t_, "BOUGHT %s", ii_->label); say(t_); } snd_play(S_PICKUP, 0.9f); save_write(0); }
                        } else {
                        int have_ = inv_med(ci_has(ii_->key, "knife") ? "knife" : (ci_has(ii_->key, "paper") ? (ci_has(ii_->key, "fire") ? "firepaper" : "lightningpaper") : ii_->key));
                        if (g_insight < ii_->cost || have_ > 99 - ii_->amt || (ci_has(ii_->key, "blacksky") && have_ > 0)) { snd_play(S_HIT, 0.3f); if (ci_has(ii_->key, "blacksky") && have_ > 0) say("YOU ALREADY HAVE IT"); else if (g_insight < ii_->cost) say("NOT ENOUGH INSIGHT"); }
                        else { g_insight -= ii_->cost; if (ci_has(ii_->key, "knife")) { for (int q_ = 0; q_ < ii_->amt; q_++) inv_med_add("knife"); } else if (ci_has(ii_->key, "paper")) inv_med_add(ci_has(ii_->key, "fire") ? "firepaper" : "lightningpaper"); else inv_add(ii_->key, ii_->label, 2, ii_->amt);
                            if (ci_has(ii_->key, "stone") || ci_has(ii_->key, "chunk")) { for (int q_ = 0; q_ < MAX_INV; q_++) if (g_inv[q_].n > 0 && !strcasecmp(g_inv[q_].key, ii_->key)) { g_inv[q_].cat = 5; snprintf(g_inv[q_].label, sizeof g_inv[q_].label, "%s", ii_->label); } }
                            { char t_[64]; snprintf(t_, sizeof t_, "BOUGHT %s", ii_->label); say(t_); } snd_play(S_PICKUP, 0.9f); save_write(0); }
                        }
                    }
                    else if (id_ < 0) g_shop_ui = 0;
                    else if (id_ >= 200) {
                        int sl_ = id_ >= 300 ? 1 : 0, k_ = id_ % 100;
                        if (g_att_own[sl_][k_] || g_astore[sl_][k_]) snd_play(S_HIT, 0.3f);
                        else if (g_echoes >= ATT_PRICE[sl_][k_]) { g_echoes -= ATT_PRICE[sl_][k_]; g_att_own[sl_][k_] = 1; snd_play(S_PICKUP, 0.9f); { char t_[64]; snprintf(t_, sizeof t_, "BOUGHT %s", sl_ ? ATT_BODY_N[k_] : ATT_HAT_N[k_]); say(t_); } save_write(0); }
                        else snd_play(S_HIT, 0.3f);
                    }
                    else if (id_ >= 100) {
                        int w_ = id_ - 100;
                        if (g_wown[w_] || g_wstore[w_]) snd_play(S_HIT, 0.3f);
                        else if (g_gift) { g_wown[w_] = 1; g_gift_taken[g_gift - 1] = 1; { int b0_ = WPN[w_].hand ? 2 : 0; int sl_ = g_eq[b0_] < 0 ? b0_ : (g_eq[b0_ + 1] < 0 ? b0_ + 1 : -1); if (sl_ >= 0) g_eq[sl_] = w_; wpn_fix_active(); } g_gift = 0; g_shop_ui = 0; snd_play(S_PICKUP, 0.9f); { char t_[64]; snprintf(t_, sizeof t_, "RECEIVED %s", WPN[w_].name); say(t_); } save_write(0); }
                        else if (g_echoes >= WPN_PRICE[w_]) { g_echoes -= WPN_PRICE[w_]; g_wown[w_] = 1; snd_play(S_PICKUP, 0.9f); { char t_[64]; snprintf(t_, sizeof t_, "BOUGHT %s", WPN[w_].name); say(t_); } save_write(0); }
                        else snd_play(S_HIT, 0.3f);
                    }
                    else if (id_ == 9) {      // hunters_mark_shop
                        if (g_echoes >= SHOP_COST[9] && inv_med("huntersmark") <= 98) { g_echoes -= SHOP_COST[9]; inv_add("HuntersMarkBold", "HUNTERS MARK", 2, 1); snd_play(S_PICKUP, 0.9f); save_write(0); }
                        else snd_play(S_HIT, 0.3f);
                    }
                    else if (id_ >= 2 && id_ <= 8) {      // shop_meds / throwables / papers
                        const char *w_ = id_ == 2 ? "antidote" : (id_ == 3 ? "sedative" : (id_ == 4 ? "pebble" : (id_ == 5 ? "molotov" : (id_ == 6 ? "firepaper" : (id_ == 8 ? "knife" : "lightningpaper"))))); int amt_ = id_ == 4 ? 5 : 1;
                        if (g_echoes >= SHOP_COST[id_] && inv_med(w_) <= 99 - amt_) { g_echoes -= SHOP_COST[id_]; for (int q_ = 0; q_ < amt_; q_++) inv_med_add(w_); snd_play(S_PICKUP, 0.9f); save_write(0); }
                        else snd_play(S_HIT, 0.3f);
                    }
                    else if (g_echoes >= SHOP_COST[id_] && (id_ == 0 ? vials < VIALS_MAX : bullets < BULLETS_MAX)) {
                        g_echoes -= SHOP_COST[id_]; if (id_ == 0) vials++; else bullets++; g_cur_vials = vials; g_cur_bullets = bullets; snd_play(S_PICKUP, 0.9f); save_write(0);
                    } else snd_play(S_HIT, 0.3f);
                }
                if (p0 & SCE_CTRL_CIRCLE) g_shop_ui = 0;
                if (g_shop_ui && g_shop_who >= 0 && g_shop_who < n_en && hypotf(ENS[g_shop_who].p.x - pl.x, ENS[g_shop_who].p.y - pl.y) > 6.0f) g_shop_ui = 0;
            } else if (g_up_ui == 1) {
                if ((p0 & SCE_CTRL_UP) && g_up_sel > 0) g_up_sel--;
                if ((p0 & SCE_CTRL_DOWN) && g_up_sel < 2) g_up_sel++;
                if (p0 & SCE_CTRL_CROSS) {
                    if (g_up_sel == 0) { g_up_ui = 0; g_gehr_talk = 1; if (g_up_who >= 0) npc_talk(g_up_who); }
                    else if (g_up_sel == 1) { g_up_ui = 2; g_up_sel = 0; snd_play(S_LANTERN, 0.6f); }
                    else g_up_ui = 0;
                }
                if (p0 & SCE_CTRL_CIRCLE) g_up_ui = 0;
            } else {
                if ((p0 & SCE_CTRL_UP) && g_up_sel > 0) g_up_sel--;
                int ow_[13]; int on_ = up_owned(ow_); if (g_up_sel >= on_) g_up_sel = on_ > 0 ? on_ - 1 : 0;
                if ((p0 & SCE_CTRL_DOWN) && g_up_sel < on_ - 1) g_up_sel++;
                if ((p0 & SCE_CTRL_CROSS) && on_ > 0) {
                    int w = ow_[g_up_sel], lv = g_wlv[w];
                    if (lv < 10) { int t_, c_; up_need(lv, &t_, &c_); int mi = up_mat_idx(t_);
                        if (mi >= 0 && g_inv[mi].n >= c_) { g_inv[mi].n -= c_; g_wlv[w]++; snd_play(S_LANTERN, 0.9f); { char t2[64]; snprintf(t2, sizeof t2, "%s +%d", WPN[w].abbr, g_wlv[w]); say(t2); } save_write(0); }
                        else { snd_play(S_HIT, 0.3f); say("NOT ENOUGH BLOOD STONE"); } }
                }
                if (p0 & SCE_CTRL_CIRCLE) { if (g_up_who < 0) g_up_ui = 0; else { g_up_ui = 1; g_up_sel = 1; } }
            }
            if (dead_t >= 0.0f || fade_st != 0) g_shop_ui = g_up_ui = g_lamp_ui = g_store_ui = 0;
            if (g_up_ui && g_up_who >= 0 && g_up_who < n_en && hypotf(ENS[g_up_who].p.x - pl.x, ENS[g_up_who].p.y - pl.y) > 6.0f) g_up_ui = 0;
            if (g_up_ui && g_up_who < 0 && !bench_near(pl.x, pl.y, pl.z + 0.0f) && hypotf(BENCH_X - pl.x, fabsf(pl.y) - BENCH_Y) > 5.0f) g_up_ui = 0;
            pad.buttons = 0; wm_mask = 1;
        } else if (g_gh_ui) {      // gehrman_boss: D-pad up / down, X to choose
            unsigned p0 = pad.buttons & ~prev_buttons;
            if (g_gh_ui == 1) {
                if ((p0 & SCE_CTRL_UP) && g_gh_sel > 0) g_gh_sel--;
                if ((p0 & SCE_CTRL_DOWN) && g_gh_sel < 1) g_gh_sel++;
                if (p0 & SCE_CTRL_CROSS) {      /* gh_ending: he answers first; the choice is carried out when his words are closed */
                    g_gh_post = g_gh_sel + 1; g_gh_ui = 0; g_dlg_n = 0; g_dlg_name = "Gehrman"; g_dlg_arena = 0;
                    if (g_gh_sel == 0) { g_dlg[g_dlg_n++] = "Farewell, my keen hunter. Fear the blood."; }
                    else { g_dlg[g_dlg_n++] = "Dear oh dear. What was it? The hunt, the blood, or the horrible dream?"; }      /* his refusal answer ends here (the other two lines are gone, and gh_l5 is cut to this sentence) */
                    for (int k = 0; k < g_dlg_n; k++) g_dlg_snd[k] = (g_gh_sel == 1 && k == 0) ? S_GH_5 : -1; g_dlg_cont = 0; g_dlg_t = 0.0f;      /* if an old short gh_l5 is still on the Vita (7 s, only his first sentence), play the other two clips on their own pages instead of leaving the rest silent */
                    g_dlg_open = 1; g_dlg_i = 0; dlg_voice();
                }
                if (p0 & SCE_CTRL_CIRCLE) g_gh_ui = 0;
            } else if (g_gh_ui == 3) {      // gh_newgame: new game (wake in the sickroom, everything as you left it) or new game plus
                if ((p0 & SCE_CTRL_UP) && g_gh_end > 0) g_gh_end--;
                if ((p0 & SCE_CTRL_DOWN) && g_gh_end < 1) g_gh_end++;
                if (p0 & SCE_CTRL_CIRCLE) g_gh_ui = 1;
                else if ((p0 & SCE_CTRL_CROSS) && fade_st == 0) {
                    g_gh_ui = 0;
                    if (g_gh_end == 1) g_ngp_go = 1;
                    else { snprintf(pend_map, sizeof pend_map, "%s", file_exists_("ux0:data/bbpsx/level_ic_firstfloorsickroom.bin") ? "ic_firstfloorsickroom" : start_map); pend_ld[0] = 0; pend_lamp = 0; fade_st = 1; maplog("gehrman: accepted, new game in the sickroom%s%s", "", ""); }
                }
            } else if (g_gh_ui == 2) {
                g_gh_ui = 0;
                if (g_gh_sel == 0) { g_gh_ui = 3; g_gh_end = 0; }      // gh_newgame: accepted, now choose how to wake
                else if (en_ok && BS.idx >= 0 && BS.idx < n_en && ENS[BS.idx].type == 4) { Enemy *sv_ = ECUR; ECUR = &ENS[BS.idx]; BS.fight = 1; music_boss(1); BS.sub = SUB_CHASE; EN.state = E_CHASE; EN.cool = 1.2f; snd_play(S_FOG, 1.0f); ECUR = sv_; maplog("gehrman: refused, the fight begins%s%s", "", ""); }
            }
            if (dead_t >= 0.0f || fade_st != 0) g_gh_ui = 0;
            pad.buttons = 0; wm_mask = 1;
        } else if (g_doll_ui) {      // doll_level: her menu / the stat screen
            unsigned p0 = pad.buttons & ~prev_buttons;
            if (g_doll_ui == 1) {
                if ((p0 & SCE_CTRL_UP) && g_doll_sel > 0) g_doll_sel--;
                if ((p0 & SCE_CTRL_DOWN) && g_doll_sel < 2) g_doll_sel++;
                if (p0 & SCE_CTRL_CROSS) {
                    if (g_doll_sel == 0) { g_doll_ui = 0; g_doll_talk = 1; if (g_doll_who >= 0) npc_talk(g_doll_who); }
                    else if (g_doll_sel == 1) {      /* she says her two lines about the echoes (with their voice clips), then the channel screen opens when they are closed */
                        g_doll_ui = 0; g_dlg_cont = 0; g_dlg_n = 0; g_dlg_i = 0; g_dlg_who = g_doll_who; g_dlg_name = "The Doll"; memset(g_dlg_spk, 0, sizeof g_dlg_spk);
                        g_dlg[g_dlg_n++] = "Honourable hunter, pursue the echoes of blood,"; g_dlg[g_dlg_n++] = "and I will channel them into your strength."; g_dlg_snd[0] = S_DL_3; g_dlg_snd[1] = S_DL_4;
                        g_doll_post = 1; g_dlg_arena = 0; g_dlg_t = 0.0f; g_dlg_open = 1; g_dlg_i = 0; dlg_voice();
                    }
                    else {      /* she says goodbye (voiced, doll_16), and the menu closes */
                        g_doll_ui = 0; g_dlg_cont = 0; g_dlg_n = 0; g_dlg_i = 0; g_dlg_who = g_doll_who; g_dlg_name = "The Doll"; memset(g_dlg_spk, 0, sizeof g_dlg_spk);
                        g_dlg[g_dlg_n++] = "Farewell, good hunter."; g_dlg_snd[0] = S_DL_16; g_doll_post = 0; g_dlg_arena = 0; g_dlg_t = 0.0f; g_dlg_open = 1; g_dlg_i = 0; dlg_voice();
                    }
                }
                if (p0 & SCE_CTRL_CIRCLE) g_doll_ui = 0;
            } else {
                int np_ = 0, cost_ = 0; for (int i = 0; i < 6; i++) np_ += g_doll_pend[i]; { int L_ = stat_level(); for (int k = 0; k < np_; k++) cost_ += lvl_cost(L_ + k); }
                if ((p0 & SCE_CTRL_UP) && g_doll_sel > 0) g_doll_sel--;
                if ((p0 & SCE_CTRL_DOWN) && g_doll_sel < 6) g_doll_sel++;
                if (g_doll_sel < 6 && (p0 & SCE_CTRL_LEFT) && g_doll_pend[g_doll_sel] > 0) g_doll_pend[g_doll_sel]--;
                if (g_doll_sel < 6 && ((p0 & SCE_CTRL_RIGHT) || ((p0 & SCE_CTRL_CROSS))) && g_stat[g_doll_sel] + g_doll_pend[g_doll_sel] < 99) g_doll_pend[g_doll_sel]++;
                else if (g_doll_sel == 6 && (p0 & SCE_CTRL_CROSS)) {
                    if (np_ > 0 && g_echoes >= cost_) {
                        for (int i = 0; i < 6; i++) g_stat[i] += g_doll_pend[i];
                        g_echoes -= cost_; memset(g_doll_pend, 0, sizeof g_doll_pend); stats_apply(); snd_play(S_LANTERN, 0.9f); { char t_[48]; snprintf(t_, sizeof t_, "LEVEL %d", stat_level()); say(t_); }
                    } else snd_play(S_HIT, 0.3f);
                }
                if (p0 & SCE_CTRL_CIRCLE) { g_doll_ui = 1; g_doll_sel = 1; }
            }
            if (dead_t >= 0.0f || fade_st != 0) g_doll_ui = 0;
            if (g_doll_ui && g_doll_who >= 0 && g_doll_who < n_en && hypotf(ENS[g_doll_who].p.x - pl.x, ENS[g_doll_who].p.y - pl.y) > 6.0f) g_doll_ui = 0;      // talk_walk: walk 6 m away and it closes
            pad.buttons = 0; wm_mask = 1;      // talk_walk: the sticks (walking and the camera) still work; the buttons belong to the box
        } else if (g_dlg_open) {      // eileen_npc: X = next line (the last one closes), O = close
            unsigned p0 = pad.buttons & ~prev_buttons;
            if (g_dlg_cont && g_dlg_n == 3 && g_dlg_snd[0] == S_GH_5) { uint64_t nw_ = sceKernelGetProcessTimeWide(); static uint64_t lw_; float d_ = (lw_ && g_dlg_t > 0.0f) ? (float)(nw_ - lw_) / 1000000.0f : 0.001f; lw_ = nw_; if (d_ > 0.1f) d_ = 0.1f; g_dlg_t += d_; int pg_ = g_dlg_t >= 19.4f ? 2 : (g_dlg_t >= 7.65f ? 1 : 0); if (pg_ > g_dlg_i) g_dlg_i = pg_; }      // sub_sync: his refusal is one 23 s recording; the three subtitle pages follow it (page 2 at 7.65 s, page 3 at 19.4 s)
            if (GL_ASK) {      /* little_girl: X = help (she gives the Music Box and carries on), O = refuse (she says goodbye; ask her again any time) */
                if (p0 & SCE_CTRL_CROSS) { g_gl_ask = -1; inv_add("MusicBox", "MUSIC BOX", 2, 1); g_story |= 128; story_save(); say("Received Music Box"); snd_play(S_PICKUP, 1.0f); snd_stop_dlg(); if (++g_dlg_i >= g_dlg_n) dlg_close(); else dlg_voice(); }
                else if (p0 & SCE_CTRL_CIRCLE) { g_gl_ask = -1; g_dlg_n = g_dlg_i + 1; g_dlg[g_dlg_n++] = "Thanks for chatting."; g_dlg[g_dlg_n++] = "Take care, on your hunt."; snd_stop_dlg(); g_dlg_i++; dlg_voice(); }
            } else {
            if (p0 & SCE_CTRL_CROSS) { if (g_dlg_cont) { snd_stop_dlg(); dlg_close(); } else { snd_stop_dlg(); if (++g_dlg_i >= g_dlg_n) dlg_close(); else dlg_voice(); } }      // while the one long clip runs X skips the rest of it
            if (p0 & SCE_CTRL_CIRCLE) { snd_stop_dlg(); dlg_close(); g_wm_open = 0; }
            }      // tomb_circle: at the Dream's tombstone the messenger's note and the travel list open together, so O shuts both
            if (dead_t >= 0.0f || fade_st != 0) { g_dlg_open = 0; g_note_who = -1; }
            if (g_dlg_open && g_dlg_who < 0 && !g_dlg_arena && hypotf(g_win_x - pl.x, g_win_y - pl.y) > 6.0f) dlg_close();      // win_npc: walk away and it closes
            if (g_dlg_open && g_dlg_who >= 0 && g_dlg_who < n_en && !g_dlg_arena && hypotf(ENS[g_dlg_who].p.x - pl.x, ENS[g_dlg_who].p.y - pl.y) > 6.0f) dlg_close();      // talk_walk: walk 6 m away and it closes
            pad.buttons = 0; wm_mask = 1;      // talk_walk: the sticks (walking and the camera) still work; the buttons belong to the box
        } else if (g_wm_open) {      // tombstone menu: D-pad up / down, X to travel, O to close
            unsigned p0 = pad.buttons & ~prev_buttons;
            if ((p0 & SCE_CTRL_UP) && g_wm_sel > 0) g_wm_sel--;
            if ((p0 & SCE_CTRL_DOWN) && g_wm_sel < g_wm_n - 1) g_wm_sel++;
            if (p0 & SCE_CTRL_CIRCLE) g_wm_open = 0;
            else if (g_wm_mode && (p0 & SCE_CTRL_CROSS)) {      // boss_rush: the mode stone's menu
                g_wm_open = 0;
                if (g_wm_sel == 0) {
                    if (g_rush) { g_rush = 0; g_rush_clr = -1.0f; rush_unsnap(); save_write(0); say("BOSS RUSH ENDED"); }
                    else { rush_snap(); g_rush = 1; g_rush_i = 0; g_rush_time = 0.0f; g_rush_ask = 0.0f; g_rush_clr = -1.0f; g_rush_heal = 1; if (g_gas_dead) g_gas_redo = 1; if (g_cb_dead) g_cb_redo = 1; if (g_gb_dead) g_gb_redo = 1; snd_play(S_LANTERN, 1.0f); say("BOSS RUSH: PRESS X AT THE TOMBSTONE"); maplog("boss rush: started%s%s", "", ""); }
                } else { snd_play(S_UIBAD, 0.8f); say("RANDOMIZER: COMING SOON"); }
            }
            else if ((p0 & SCE_CTRL_CROSS) && g_wm_n > 0 && fade_st == 0 && g_wm[g_wm_sel].n > 0 && !strcasecmp(g_wm[g_wm_sel].map, "gascoignearena") && fight_lamp_off()) lamp_off_pop();      /* fight_lamp: it stays on the list, it just does not work */
            else if ((p0 & SCE_CTRL_CROSS) && g_wm_n > 0 && fade_st == 0) {
                WmEnt *E = &g_wm[g_wm_sel]; g_wm_open = 0;
                if (E->n > 0) { g_lamp_set = 1; snprintf(g_lamp_map, sizeof g_lamp_map, "%s", E->map); g_lamp_x = E->x; g_lamp_y = E->y; g_lamp_z = E->z; }
                snprintf(pend_map, sizeof pend_map, "%s", E->map); pend_ld[0] = 0; pend_lamp = E->n > 0; fade_st = 1; snd_play(S_LANTERN, 1.0f);
                { char t[60]; snprintf(t, sizeof t, "%s %d", E->map, E->n); maplog("tombstone: travel to lantern %s%s", t, ""); }
            }
            pad.buttons = 0; pad.lx = pad.ly = pad.rx = pad.ry = 128; wm_mask = 1;
        } else if (g_inv_open) {      // START menu: the world keeps running (no pause), you just stand still
            unsigned p0 = pad.buttons & ~prev_buttons;
            static const int NC_[4] = { 3, 4, 2, 6 };
            { int k = 0; snprintf(g_stat_l[k], 24, "HEALTH"); snprintf(g_stat_v[k++], 40, "%d / %d", (int)(hp + 0.5f), (int)HP_MAX);
              snprintf(g_stat_l[k], 24, "STAMINA"); snprintf(g_stat_v[k++], 40, "%d", (int)STAM_MAX);
              snprintf(g_stat_l[k], 24, "BLOOD ECHOES"); snprintf(g_stat_v[k++], 40, "%d", g_echoes);
              snprintf(g_stat_l[k], 24, "BLOOD VIALS"); snprintf(g_stat_v[k++], 40, "%d / %d", vials, VIALS_MAX);
              snprintf(g_stat_l[k], 24, "QUICKSILVER BULLETS"); snprintf(g_stat_v[k++], 40, g_bxtra > 0 ? "%d + %d / %d" : "%d / %d", bullets, g_bxtra > 0 ? g_bxtra : BULLETS_MAX, BULLETS_MAX);
              snprintf(g_stat_l[k], 24, "INSIGHT"); snprintf(g_stat_v[k++], 40, "%d", g_insight);
              snprintf(g_stat_l[k], 24, "LOCATION"); snprintf(g_stat_v[k++], 40, "%s", cur_map); snprintf(g_stat_pos, sizeof g_stat_pos, "X: %.1f  Y: %.1f  Z: %.1f", pl.x, pl.y, pl.z);
              if (g_doors_free < 0) g_doors_free = file_exists_("ux0:data/bbpsx/free_doors.txt") ? 1 : 0;
              snprintf(g_sys_txt[26], 32, ng_bosses() < 5 ? "NEW GAME PLUS  %d OF 5 BOSSES" : (g_ng_conf ? "NEW GAME PLUS  X AGAIN" : "NEW GAME PLUS  CYCLE %d"), ng_bosses() < 5 ? ng_bosses() : g_ng + 1); snprintf(g_sys_txt[0], 32, "RESUME"); snprintf(g_sys_txt[1], 32, "REST  REFILL AND RESPAWN"); snprintf(g_sys_txt[2], 32, "RETURN TO SPAWN");
              snprintf(g_sys_txt[3], 32, "NPC  RESET INTERACTIONS"); snprintf(g_sys_txt[4], 32, "NPC  NEXT STAGE (NOW %d)", g_gas_dead ? 2 : 1);
              { static const char *N_[7] = { "WEREWOLF", "RABID DOG", "TROLL", "DOG RAT", "CROW DOG", "GIANT PIG", "WERE PIG" }; static const int T_[7] = { 5, 6, 7, 12, 14, 15, 16 }; snprintf(g_sys_txt[25], 32, "DEBUG SPAWN  %s%s  <>", N_[g_dbg_ty], en_have[T_[g_dbg_ty]] ? "" : " (NOT LOADED)"); } snprintf(g_sys_txt[31], 32, g_rst_conf ? "PRESS X AGAIN TO RESET" : "RESET GRAPHICS TO DEFAULT"); snprintf(g_sys_txt[30], 32, "TEXTURE EDITOR  %s", g_te_on ? "ON" : "OFF"); snprintf(g_sys_txt[5], 32, "FREE DOORS  %s", g_doors_free ? "ON" : "OFF"); snprintf(g_sys_txt[6], 32, "VERTEX SNAP  %s", snap_on ? "ON" : "OFF"); snprintf(g_sys_txt[7], 32, "PS1 SHADER  %s", use_ps1 ? "ON" : "OFF"); snprintf(g_sys_txt[8], 32, "FOG  %s  DIST %d  <>", g_fog_on ? "ON" : "OFF", (int)(g_fog_end + 0.5f)); snprintf(g_sys_txt[9], 32, "DEBUG  BOSSES ALL ALIVE"); snprintf(g_sys_txt[10], 32, "DEBUG  BOSSES ALL DEAD"); snprintf(g_sys_txt[11], 32, "LEFT HANDED  %s", g_lefty ? "ON" : "OFF"); snprintf(g_sys_txt[12], 32, "DEBUG  FREE CAM  %s", flying ? "ON" : "OFF"); snprintf(g_sys_txt[13], 32, "DEBUG  DOOR TINT  %s", g_ldr_tint ? "ON" : "OFF"); { int ni_ = ldr_nearest(flying ? fly_x : pl.x, flying ? fly_y : pl.y); snprintf(g_sys_txt[14], 32, "DEBUG  NEAREST DOOR TINT  %s", ni_ < 0 ? "NONE" : (ld_dis[ni_] ? "OFF" : "ON")); } snprintf(g_sys_txt[15], 32, "PANEL EDITOR  %s", g_pe_on ? "ON" : "OFF"); snprintf(g_sys_txt[16], 32, "SCANLINES  %s", (g_crt & 1) ? "ON" : "OFF"); snprintf(g_sys_txt[18], 32, "CRT VIGNETTE AND BAND  %s", (g_crt & 2) ? "ON" : "OFF"); snprintf(g_sys_txt[36], 32, "CRT STYLE  %s  <>", g_crt == 0 ? "OFF" : (g_crt == 3 ? "BASIC" : (g_crt == 31 ? "FULL" : "CUSTOM"))); snprintf(g_sys_txt[37], 32, "ADVANCED DISPLAY SETTINGS"); snprintf(g_sys_txt[42], 32, "EDITORS"); snprintf(g_sys_txt[43], 32, "OBJECT EDITOR  %s", g_oe_on ? "ON" : "OFF"); snprintf(g_sys_txt[44], 32, "ENEMY PLACER  %s", g_ep_on ? "ON" : "OFF"); snprintf(g_sys_txt[38], 32, "PHOSPHOR MASK  %s", (g_crt & 4) ? "ON" : "OFF"); snprintf(g_sys_txt[39], 32, "SCREEN FRAME AND GLARE  %s", (g_crt & 8) ? "ON" : "OFF"); snprintf(g_sys_txt[40], 32, "SIGNAL NOISE  %s", (g_crt & 16) ? "ON" : "OFF"); snprintf(g_sys_txt[41], 32, "BACK"); snprintf(g_sys_txt[19], 32, "LIGHTING  %s", !g_lit_okv ? "UNAVAILABLE" : (g_lit_user ? "ON" : "OFF")); snprintf(g_sys_txt[10], 32, "DEBUG  GEHRMAN FIGHT"); snprintf(g_sys_txt[17], 32, g_sys_conf ? "PRESS X AGAIN TO EXIT" : "EXIT TO MAIN MENU"); if (g_lowfb) snprintf(g_sys_txt[20], 32, "3D RESOLUTION  %dX%d  <>", g_r3w, g_r3h); else snprintf(g_sys_txt[20], 32, "3D RESOLUTION  SET PS1HUD"); if (g_lit_okv) snprintf(g_sys_txt[21], 32, "AMBIENT LIGHT  %d  <>", (int)(g_lit_amb * 100.0f + 0.5f)); else snprintf(g_sys_txt[21], 32, "AMBIENT LIGHT  UNAVAILABLE"); snprintf(g_sys_txt[22], 32, "FOG CLOSENESS  %d%%  <>", (int)(g_fog_k * 100.0f + 0.5f)); snprintf(g_sys_txt[24], 32, "DARKNESS  %d%%  <>", (int)(g_dark * 100.0f + 0.5f)); snprintf(g_sys_txt[27], 32, "SOUND VOLUME  %d%%  <>", g_vlm_pc[0]); snprintf(g_sys_txt[28], 32, "BACKGROUND VOLUME  %d%%  <>", g_vlm_pc[1]); snprintf(g_sys_txt[29], 32, "VOICE VOLUME  %d%%  <>", g_vlm_pc[2]); snprintf(g_sys_txt[23], 32, "RIGHT STICK Y  %s", g_noy ? "OFF" : "ON"); snprintf(g_sys_txt[32], 32, "FPS CAP  %d  <>", g_fps_cap); snprintf(g_sys_txt[33], 32, "MOTION BLUR  %s  <>", MB_NAMES[g_mb_lvl]); snprintf(g_sys_txt[35], 32, "OBJECT BLUR  %s  <>", g_ob_bad ? "UNAVAILABLE" : OB_NAMES[g_ob_lvl]); snprintf(g_sys_txt[34], 32, "AUTO RESOLUTION  %s", g_ares_on ? "ON" : "OFF"); }
            if (p0 & SCE_CTRL_START) g_inv_open = 0;
            else if (g_mn_scr == 0) {
                if ((p0 & SCE_CTRL_LEFT) && g_mn_col > 0) g_mn_col--;
                if ((p0 & SCE_CTRL_RIGHT) && g_mn_col < NC_[g_mn_row] - 1) g_mn_col++;
                if ((p0 & SCE_CTRL_UP) && g_mn_row > 0) { g_mn_row--; if (g_mn_col > NC_[g_mn_row] - 1) g_mn_col = NC_[g_mn_row] - 1; }
                if ((p0 & SCE_CTRL_DOWN) && g_mn_row < 3) { g_mn_row++; if (g_mn_col > NC_[g_mn_row] - 1) g_mn_col = NC_[g_mn_row] - 1; }
                if (p0 & SCE_CTRL_CROSS) {
                    if (g_mn_row == 0) { g_mn_scr = g_mn_col + 1; g_mn_assign = -1; g_inv_tab = 0; g_inv_sel = 0; g_sys_sel = 0; g_sys_conf = 0; g_sys_pg = 0; }
                    else if (g_mn_row == 3) { g_mn_scr = 1; g_mn_assign = g_mn_col; g_inv_tab = 0; g_inv_sel = 0; }
                    else if (g_mn_row == 2) { g_mn_scr = 1; g_mn_assign = 20 + g_mn_col; g_inv_tab = 0; g_inv_sel = 0; }
                    else if (g_mn_row == 1) { g_mn_scr = 1; g_mn_assign = 10 + g_mn_col; g_inv_tab = 0; g_inv_sel = 0; }
                }
                if (p0 & SCE_CTRL_CIRCLE) { g_inv_open = 0; }
            } else if (g_mn_scr == 1) {
                InvRow rr[MAX_INV + 3]; int nn = inv_rows(rr, g_inv_tab, vials, bullets, g_mn_assign >= 10 ? g_mn_assign : (g_mn_assign >= 0 ? 1 : 0));
                if ((p0 & SCE_CTRL_LEFT) && g_inv_sel % INV_COLS > 0) g_inv_sel--;
                if ((p0 & SCE_CTRL_RIGHT) && g_inv_sel % INV_COLS < INV_COLS - 1 && g_inv_sel + 1 < nn) g_inv_sel++;
                if ((p0 & SCE_CTRL_UP) && g_inv_sel >= INV_COLS) g_inv_sel -= INV_COLS;
                if (p0 & SCE_CTRL_DOWN) { if (g_inv_sel + INV_COLS < nn) g_inv_sel += INV_COLS; else if (nn > 0 && g_inv_sel / INV_COLS < (nn - 1) / INV_COLS) g_inv_sel = nn - 1; }
                if (g_mn_assign < 0 && (p0 & (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER))) { g_inv_tab = (g_inv_tab + ((p0 & SCE_CTRL_RTRIGGER) ? 1 : INV_TABS - 1)) % INV_TABS; g_inv_sel = 0; }
                if ((p0 & SCE_CTRL_CROSS) && g_inv_sel < nn) {
                    if (g_mn_assign >= 20) { g_att[g_mn_assign - 20] = atoi(rr[g_inv_sel].key); g_mn_scr = 0; g_mn_assign = -1; }      // wear it
                    else if (g_mn_assign >= 10) {                                           // equip a weapon in that slot (a weapon sits in one slot of its hand only)
                        int sl = g_mn_assign - 10, oth = sl ^ 1;
                        if (rr[g_inv_sel].kind == 3) g_eq[sl] = -1;
                        else { int w = atoi(rr[g_inv_sel].key); if (g_eq[oth] == w) g_eq[oth] = -1; g_eq[sl] = w; }
                        wpn_fix_active(); g_mn_scr = 0; g_mn_assign = -1;
                    } else if (g_mn_assign >= 0) {                                     // put it in the quick slot (an item can only sit in one slot)
                        quick_ready();
                        if (rr[g_inv_sel].kind == 3) g_quick[g_mn_assign][0] = 0;
                        else { for (int i = 0; i < 6; i++) if (i != g_mn_assign && !strcasecmp(g_quick[i], rr[g_inv_sel].key)) g_quick[i][0] = 0; snprintf(g_quick[g_mn_assign], 24, "%s", rr[g_inv_sel].key); }
                        if (!g_quick[g_quick_sel][0]) quick_cycle();
                        g_mn_scr = 0; g_mn_assign = -1;
                    } else if (rr[g_inv_sel].kind == 1) { g_inv_open = 0; g_inv_use_vial = 1; }
                }
                if (p0 & SCE_CTRL_CIRCLE) { g_mn_scr = 0; g_mn_assign = -1; }
            } else if (g_mn_scr == 2) {
                if (p0 & SCE_CTRL_CIRCLE) { g_mn_scr = 0; }
            } else {
                if ((p0 & SCE_CTRL_UP) && g_sys_sel > 0) { g_sys_sel--; g_sys_conf = 0; g_rst_conf = 0; }
                if ((p0 & SCE_CTRL_DOWN) && g_sys_sel < SYS_N - 1) { g_sys_sel++; g_sys_conf = 0; g_ng_conf = 0; g_rst_conf = 0; }
                if (SYS_MAP[g_sys_sel] == 21 && g_lit_okv && (p0 & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT))) { float a_ = g_lit_amb + ((p0 & SCE_CTRL_RIGHT) ? 0.1f : -0.1f); if (a_ < 0.3f) a_ = 0.3f; if (a_ > 1.3f) a_ = 1.3f; g_lit_amb = a_; FILE *lf_ = fopen("ux0:data/bbpsx/light_amb.txt", "w"); if (lf_) { fprintf(lf_, "%.2f\n", a_); fclose(lf_); } }      /* ambient light: lower = darker shadows, lamps and fires still light up */
                if (SYS_MAP[g_sys_sel] >= 27 && SYS_MAP[g_sys_sel] <= 29 && (p0 & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT))) { int k_ = SYS_MAP[g_sys_sel] - 27; vol_set(k_, g_vlm_pc[k_] + ((p0 & SCE_CTRL_RIGHT) ? 10 : -10)); vol_save(); if (k_ == 0) snd_play(S_PICKUP, 0.8f); else if (k_ == 2) snd_play(S_PLAYER_HURT, 0.8f); }
                if (SYS_MAP[g_sys_sel] == 24 && (p0 & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT))) { float d_ = g_dark + ((p0 & SCE_CTRL_RIGHT) ? 0.05f : -0.05f); if (d_ < 0.0f) d_ = 0.0f; if (d_ > 0.7f) d_ = 0.7f; g_dark = d_; FILE *df_ = fopen("ux0:data/bbpsx/dark.txt", "w"); if (df_) { fprintf(df_, "%.2f\n", d_); fclose(df_); } }
                if (SYS_MAP[g_sys_sel] == 22 && (p0 & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT))) { float k_ = g_fog_k + ((p0 & SCE_CTRL_RIGHT) ? 0.1f : -0.1f); if (k_ < 0.3f) k_ = 0.3f; if (k_ > 1.0f) k_ = 1.0f; g_fog_k = k_; glFogf(GL_FOG_END, FOGV_END); FILE *kf_ = fopen("ux0:data/bbpsx/fog_k.txt", "w"); if (kf_) { fprintf(kf_, "%.2f\n", k_); fclose(kf_); } }
                if (SYS_MAP[g_sys_sel] == 25 && (p0 & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT))) g_dbg_ty = (g_dbg_ty + ((p0 & SCE_CTRL_RIGHT) ? 1 : 6)) % 7;      // dbg_spawn
                if (SYS_MAP[g_sys_sel] == 20 && g_lowfb && (p0 & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT))) { g_r3_auto = 0; lowres_step((p0 & SCE_CTRL_RIGHT) ? 1 : -1); }
                if (SYS_MAP[g_sys_sel] == 32 && (p0 & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT))) fps_cap_step((p0 & SCE_CTRL_RIGHT) ? 1 : -1);
                if (SYS_MAP[g_sys_sel] == 33 && (p0 & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT))) mb_step((p0 & SCE_CTRL_RIGHT) ? 1 : -1);
                if (SYS_MAP[g_sys_sel] == 35 && !g_ob_bad && (p0 & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT))) ob_step((p0 & SCE_CTRL_RIGHT) ? 1 : -1);
                if (SYS_MAP[g_sys_sel] == 34 && (p0 & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT))) ares_toggle();
                if (SYS_MAP[g_sys_sel] == 36 && (p0 & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT))) { crt_style_step((p0 & SCE_CTRL_RIGHT) ? 1 : -1); }      /* crt_style */
                if (SYS_MAP[g_sys_sel] == 8 && (p0 & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT))) {      // fog_sky: the fog distance, 4 m at a time
                    float d_ = g_fog_end + ((p0 & SCE_CTRL_RIGHT) ? 2.0f : -2.0f); if (d_ < 8.0f) d_ = 8.0f; if (d_ > 150.0f) d_ = 150.0f; g_fog_user = g_fog_def = d_; g_fog_end = d_; glFogf(GL_FOG_END, FOGV_END); { FILE *ff_ = fopen("ux0:data/bbpsx/fog_dist.txt", "w"); if (ff_) { fprintf(ff_, "%.0f\n", d_); fclose(ff_); } }      /* fog_one: one distance for all maps */
                }
                if (p0 & SCE_CTRL_CROSS) {
                    if (SYS_MAP[g_sys_sel] == 0) g_inv_open = 0;
                    else if (SYS_MAP[g_sys_sel] == 36) crt_style_step(1);
                    else if (SYS_MAP[g_sys_sel] == 37) { g_sys_pg = 1; g_sys_sel = 0; g_sys_conf = 0; g_rst_conf = 0; }
                    else if (SYS_MAP[g_sys_sel] == 41) { g_sys_sel = g_sys_pg == 2 ? 10 : 8; g_sys_pg = 0; g_sys_conf = 0; }
                    else if (SYS_MAP[g_sys_sel] == 42) { g_sys_pg = 2; g_sys_sel = 1; g_sys_conf = 0; g_rst_conf = 0; }      /* editors_page */
                    else if (SYS_MAP[g_sys_sel] >= 38 && SYS_MAP[g_sys_sel] <= 40) { g_crt ^= 4 << (SYS_MAP[g_sys_sel] - 38 == 0 ? 0 : (SYS_MAP[g_sys_sel] - 38 == 1 ? 1 : 2)); crt_save(); }
                    else if (SYS_MAP[g_sys_sel] == 1) { g_menu_rest = 1; g_inv_open = 0; snd_play(S_LANTERN, 0.8f); }
                    else if (SYS_MAP[g_sys_sel] == 2) { g_menu_spawn = 1; g_inv_open = 0; }
                    else if (SYS_MAP[g_sys_sel] == 3) {      // npc_debug: forget every NPC conversation (Eileen met, the arena scene, the Crow Hunter Badge)
                        g_eileen_met = 0; g_eileen_rep = 0; g_arena_done = 0; g_dlg_open = 0; g_eil_state = 0; g_hk_hp = g_hk_eh = 0.0f; memset(g_hk_pos, 0, sizeof g_hk_pos); g_gil_gone = 0;
                        for (int i = 0; i < MAX_INV; i++) if (g_inv[i].n > 0 && !strcasecmp(g_inv[i].key, "CrowHunterBadge")) g_inv[i].n = 0;
                        if (!strcasecmp(cur_map, "gascoignearena") && en_ok) { lock_idx = -1; setup_enemies(); }
                        say("NPC INTERACTIONS RESET");
                    }
                    else if (SYS_MAP[g_sys_sel] == 4) {      // npc_debug: step the story on, and go where the NPCs are for that stage (1 = Drydock, 2 = Gascoigne dead: Henryk and Eileen in the arena)
                        g_inv_open = 0; g_arena_done = 0; g_dlg_open = 0; g_eil_state = 0; g_hk_hp = g_hk_eh = 0.0f; memset(g_hk_pos, 0, sizeof g_hk_pos);
                        if (!g_gas_dead) { g_gas_dead = 1; snprintf(pend_map, sizeof pend_map, "gascoignearena"); say("NPC STAGE 2: ARENA"); }
                        else { g_gas_dead = 0; snprintf(pend_map, sizeof pend_map, "drydock"); say("NPC STAGE 1: DRYDOCK"); }
                        pend_ld[0] = 0; pend_lamp = 0; if (fade_st == 0) fade_st = 1;
                    }
                    else if (SYS_MAP[g_sys_sel] == 5) { g_doors_free = g_doors_free ? 0 : 1; }
                    else if (SYS_MAP[g_sys_sel] == 6) { g_menu_snap = 1; }
                    else if (SYS_MAP[g_sys_sel] == 7) { g_menu_ps1 = 1; }
                    else if (SYS_MAP[g_sys_sel] == 8) { g_fog_on = !g_fog_on; g_fog_end = g_fog_user > 0.0f ? g_fog_user : (!g_fog_on ? 100.0f : g_fog_map); glFogf(GL_FOG_END, FOGV_END); }      // fog_sky
                    else if (SYS_MAP[g_sys_sel] == 9) {      // debug_bosses: Gascoigne, Cleric Beast and Gilbert all come back (Gehrman too, if he was killed)
                        if (g_gas_dead) g_gas_redo = 1; if (g_cb_dead) g_cb_redo = 1; if (g_gb_dead) g_gb_redo = 1; if (g_gh_dead) g_gh_redo = 1;
                        mstate_forget_kills(); save_write(0); lamps_gate(); lock_idx = -1; setup_enemies(); say("ALL BOSSES RETURN"); maplog("debug: all bosses alive%s%s", "", "");
                    }
                    else if (SYS_MAP[g_sys_sel] == 10) {      // debug_bosses: the three are dead and Gehrman is ready to be fought (walk into the Hunter's Dream)
                        g_gas_dead = 1; g_gas_redo = 0; g_cb_dead = 1; g_cb_redo = 0; g_gb_dead = 1; g_gb_redo = 0; g_gh_dead = 0; g_gh_redo = 0; g_story |= 15; story_save();
                        mstate_forget_kills(); save_write(0); lamps_gate(); lock_idx = -1; setup_enemies(); say("ALL BOSSES SLAIN  GEHRMAN AWAITS"); maplog("debug: all bosses dead%s%s", "", "");
                        g_inv_open = 0; if (strcasecmp(cur_map, "huntersdream") && fade_st == 0 && file_exists_("ux0:data/bbpsx/level_huntersdream.bin")) { snprintf(pend_map, sizeof pend_map, "huntersdream"); pend_ld[0] = 0; pend_lamp = 0; fade_st = 1; }      // gehrman_debug: straight to the Dream, where the house burns and he waits
                    }
                    else if (SYS_MAP[g_sys_sel] == 11) { g_lefty = !g_lefty; FILE *lf_ = fopen("ux0:data/bbpsx/lefty.txt", "w"); if (lf_) { fprintf(lf_, "%d\n", g_lefty); fclose(lf_); } say(g_lefty ? "LEFT HANDED" : "RIGHT HANDED"); }      // left_hand
                    else if (SYS_MAP[g_sys_sel] == 12) {      // free_cam_toggle
                        flying = !flying;
                        if (flying) { fly_x = pl.x; fly_y = pl.y; fly_z = pl.z + PL_EYE; }
                        else { pl.x = fly_x; pl.y = fly_y; pl.z = fly_z - PL_EYE; pl.vz = 0; pl.grounded = 0; }
                        g_inv_open = 0; say(flying ? "FREE CAM ON" : "FREE CAM OFF");
                    }
                    else if (SYS_MAP[g_sys_sel] == 13) { g_ldr_tint = !g_ldr_tint; say(g_ldr_tint ? "DOOR TINT ON" : "DOOR TINT OFF"); }
                    else if (SYS_MAP[g_sys_sel] == 14) { int ni_ = ldr_nearest(flying ? fly_x : pl.x, flying ? fly_y : pl.y); if (ni_ >= 0) { ld_dis[ni_] = !ld_dis[ni_]; ldr_dis_save(); char t_[64]; snprintf(t_, sizeof t_, "%s %s", ldrs[ni_].name, ld_dis[ni_] ? "OFF" : "ON"); say(t_); } }
                    else if (SYS_MAP[g_sys_sel] == 43 || SYS_MAP[g_sys_sel] == 44) {      /* obj_editor / enemy_placer: on = free cam + their controls */
                        int *on_ = SYS_MAP[g_sys_sel] == 43 ? &g_oe_on : &g_ep_on; *on_ = !*on_;
                        if (*on_) { g_pe_on = 0; g_te_on = 0; if (on_ == &g_oe_on) g_ep_on = 0; else g_oe_on = 0; if (!flying) { flying = 1; fly_x = pl.x; fly_y = pl.y; fly_z = pl.z + PL_EYE; } }
                        else if (flying) { flying = 0; pl.x = fly_x; pl.y = fly_y; pl.z = fly_z - PL_EYE; pl.vz = 0; pl.grounded = 0; }
                        if (!g_oe_on && g_oe_sel >= 0) { int k_ = oe_find(g_oe_sel); if (k_ >= 0) { oe_commit(k_, 1); oe_save(cur_map); } g_oe_sel = -1; batch_free(); }
                        g_inv_open = 0; say(on_ == &g_oe_on ? (g_oe_on ? "OBJECT EDITOR ON" : "OBJECT EDITOR OFF") : (g_ep_on ? "ENEMY PLACER ON" : "ENEMY PLACER OFF"));
                    }
                    else if (SYS_MAP[g_sys_sel] == 15) {      /* panel_editor: on = free cam + the panel controls */
                        g_pe_on = !g_pe_on; if (g_pe_on) { g_te_on = 0; g_oe_on = 0; g_ep_on = 0; if (!flying) { flying = 1; fly_x = pl.x; fly_y = pl.y; fly_z = pl.z + PL_EYE; } }
                        else if (flying) { flying = 0; pl.x = fly_x; pl.y = fly_y; pl.z = fly_z - PL_EYE; pl.vz = 0; pl.grounded = 0; }
                        g_inv_open = 0; say(g_pe_on ? "PANEL EDITOR ON" : "PANEL EDITOR OFF");
                    }
                    else if (SYS_MAP[g_sys_sel] == 30) {      // texture_editor: on = free cam + the pick / flick controls
                        g_te_on = !g_te_on; if (g_te_on) { g_pe_on = 0; g_oe_on = 0; g_ep_on = 0; g_te_nl = 0; if (!flying) { flying = 1; fly_x = pl.x; fly_y = pl.y; fly_z = pl.z + PL_EYE; } }
                        else if (flying) { flying = 0; pl.x = fly_x; pl.y = fly_y; pl.z = fly_z - PL_EYE; pl.vz = 0; pl.grounded = 0; }      // switching the editor off also leaves the free cam
                        g_inv_open = 0; say(g_te_on ? "TEXTURE EDITOR ON" : "TEXTURE EDITOR OFF");
                    }
                    else if (SYS_MAP[g_sys_sel] == 25) {      // dbg_spawn: a creature of the chosen kind appears 4 m in front of you
                        static const int T_[7] = { 5, 6, 7, 12, 14, 15, 16 }; int ty_ = T_[g_dbg_ty];
                        if (!en_have[ty_]) say("THAT CREATURE IS NOT LOADED"); else if (n_en >= MAX_ENEMIES) say("NO FREE ENEMY SLOT");
                        else { float x_ = pl.x + cosf(face) * 4.0f, y_ = pl.y + sinf(face) * 4.0f, z_ = pl.z, gz_ = 0.0f; if (cw_floor(&world, x_, y_, pl.z + 1.5f, &gz_) && gz_ > pl.z - 3.0f) z_ = gz_; else { x_ = pl.x; y_ = pl.y; }
                            int i_ = n_en; memset(&ENS[i_], 0, sizeof ENS[i_]); ENS[i_].type = ty_; ENS[i_].hx = x_; ENS[i_].hy = y_; ENS[i_].hz = z_; ENS[i_].hyaw = face + 3.14159f; enemy_build(i_); n_en++; en_ok = 1; enemy_reset(i_, pl.x, pl.y, pl.z); ECUR = &ENS[0];
                            { char t_[100]; snprintf(t_, sizeof t_, "debug spawn: type %d at %.1f %.1f %.2f", ty_, x_, y_, z_); maplog("%s%s", t_, ""); } say("SPAWNED"); g_inv_open = 0; } }
                    else if (SYS_MAP[g_sys_sel] == 31) { if (!g_rst_conf) g_rst_conf = 1; else { g_rst_conf = 0; gfx_reset(); say("GRAPHICS RESET TO DEFAULT"); } }      // gfx_reset: press X twice
                    else if (SYS_MAP[g_sys_sel] == 16) { g_crt ^= 1; FILE *cf_ = fopen("ux0:data/bbpsx/crt.txt", "w"); if (cf_) { fprintf(cf_, "%d\n", g_crt); fclose(cf_); } say((g_crt & 1) ? "SCANLINES ON" : "SCANLINES OFF"); }      // screen_fx: bit 1 scanlines
                    else if (SYS_MAP[g_sys_sel] == 19) { if (g_lit_okv) { g_lit_user = !g_lit_user; FILE *lf_ = fopen("ux0:data/bbpsx/light.txt", "w"); if (lf_) { fprintf(lf_, "%d\n", g_lit_user); fclose(lf_); } say(g_lit_user ? "LIGHTING ON" : "LIGHTING OFF"); } else say("LIGHTING UNAVAILABLE"); }      // light_toggle: saved in light.txt
                    else if (SYS_MAP[g_sys_sel] == 18) { g_crt ^= 2; FILE *cf_ = fopen("ux0:data/bbpsx/crt.txt", "w"); if (cf_) { fprintf(cf_, "%d\n", g_crt); fclose(cf_); } say((g_crt & 2) ? "CRT FILTER ON" : "CRT FILTER OFF"); }      // bit 2: vignette + rolling band
                    else if (SYS_MAP[g_sys_sel] == 20) { if (g_lowfb) { g_r3_auto = 0; lowres_step(1); } }
                    else if (SYS_MAP[g_sys_sel] == 32) fps_cap_step(1);
                    else if (SYS_MAP[g_sys_sel] == 33) mb_step(1);
                    else if (SYS_MAP[g_sys_sel] == 35) { if (!g_ob_bad) ob_step(1); }
                    else if (SYS_MAP[g_sys_sel] == 34) ares_toggle();
                    else if (SYS_MAP[g_sys_sel] == 26) {      // ngplus: start the next cycle - the world starts over, you keep everything you are and carry
                        if (ng_bosses() < 5) { say("DEFEAT ALL FIVE BOSSES FIRST"); }
                        else if (!g_ng_conf) { g_ng_conf = 1; say("PRESS X AGAIN TO BEGIN NEW GAME PLUS"); }
                        else {
                            g_ng_conf = 0; g_ngp_go = 1; }
                    }
                    else if (SYS_MAP[g_sys_sel] == 21 || SYS_MAP[g_sys_sel] == 22 || SYS_MAP[g_sys_sel] == 24 || (SYS_MAP[g_sys_sel] >= 27 && SYS_MAP[g_sys_sel] <= 29)) { }
                    else if (SYS_MAP[g_sys_sel] == 23) { g_noy = !g_noy; FILE *nf_ = fopen("ux0:data/bbpsx/stick_noy.txt", "w"); if (nf_) { fprintf(nf_, "%d\n", g_noy); fclose(nf_); } say(g_noy ? "STICK Y OFF" : "STICK Y ON"); }
                    else if (g_sys_conf) g_menu_quit = 1; else g_sys_conf = 1;
                }
                if (p0 & SCE_CTRL_CIRCLE) { if (g_sys_pg) { g_sys_sel = g_sys_pg == 2 ? 10 : 8; g_sys_pg = 0; g_sys_conf = 0; } else { g_mn_scr = 0; g_sys_conf = 0; } }      /* adv_display: O leaves the advanced page first */
            }
            pad.buttons = 0; pad.lx = pad.ly = pad.rx = pad.ry = 128; wm_mask = 1;
        } else if (ok && dead_t < 0.0f && fade_st == 0 && ((pad.buttons & ~prev_buttons) & SCE_CTRL_START)) {      // START opens the menu
            quick_ready(); g_inv_open = 1; g_mn_scr = 0; g_mn_row = 0; g_mn_col = 0; g_mn_assign = -1; g_sys_conf = 0;
        }
        if (dead_t >= 0.0f || fade_st != 0) g_inv_open = 0;
        static unsigned ui_eat_ = 0; unsigned ui_old_ = ui_eat_;      /* ui_eat: a button held while a menu or box was open stays dead after it closes until it is let go (R1 tab switching must not swing, Circle closing must not roll) */
        if (wm_mask) ui_eat_ = wm_real & ~SCE_CTRL_START; else if (ui_eat_) ui_eat_ &= pad.buttons;
        if (!wm_mask && ui_eat_) pad.buttons &= ~ui_eat_;
        if (g_ngp_go && fade_st == 0 && dead_t < 0.0f) { g_ngp_go = 0;      // ngplus: from the SYSTEM menu or the title screen
                            g_ng_conf = 0; g_ng++; g_ng_wipe = 1; memset(mstate, 0, sizeof mstate);
                            g_lad_ndone = 0; { char lp_[96]; slot_file(lp_, sizeof lp_, "ladders", "txt", g_slot); FILE *lf_ = fopen(lp_, "w"); if (lf_) fclose(lf_); }      // ladders lowered, gates and switches thrown: all back as they were
                            for (int ik_ = 0; ik_ < MAX_INV; ik_++) { if (g_inv[ik_].cat == 3 && strcmp(g_inv[ik_].key, "CrowHunterBadge")) g_inv[ik_].n = 0; if (g_istore[ik_].cat == 3 && strcmp(g_istore[ik_].key, "CrowHunterBadge")) g_istore[ik_].n = 0; }      // keys are not kept: every door is locked again (the Crow Hunter Badge is the one thing that stays)
                            g_story = 0; story_save(); g_rom_seen = 0; g_rom_seen_s = 0; g_hfire = 0; g_nhf = -1; g_gas_dead = g_cb_dead = g_gb_dead = g_gh_dead = 0; g_gas_redo = g_cb_redo = g_gb_redo = g_gh_redo = 0; amg_dead_set(0); g_amg_rez = 0; g_eil_state = 0; g_hk_hp = g_hk_eh = 0.0f; memset(g_hk_pos, 0, sizeof g_hk_pos); g_arena_done = 0; g_eileen_met = 0; g_sick_open = 0; g_gil_gone = 0; g_dream_seen = 0; g_hd_done = 0; g_mbox_used = 0;      /* hd_done = 0: the Hunter's Dream wake-up plays again on the first visit of every new game plus */
                            memset(g_lit_map, 0, sizeof g_lit_map); g_lit_n = 0; g_lamp_set = 0; g_lp_set = 0; g_drop.active = 0; g_pois_t = 0.0f; g_pois_build = 0.0f;
                            hp = HP_MAX; stam = STAM_MAX; vials = VIALS_MAX; bullets = BULLETS_MAX; g_cur_vials = vials; g_cur_bullets = bullets;
                            save_write(0); g_inv_open = 0;
                            snprintf(pend_map, sizeof pend_map, "%s", file_exists_("ux0:data/bbpsx/level_ic_firstfloorsickroom.bin") ? "ic_firstfloorsickroom" : start_map); pend_ld[0] = 0; pend_lamp = 0; fade_st = 1;
                            { char t_[48]; snprintf(t_, sizeof t_, "NEW GAME PLUS  CYCLE %d", g_ng + 1); say(t_); } maplog("new game plus: started%s%s", "", ""); ngp_intro = 1; }      // gi_intro: every new game plus too: it plays once the sickroom has loaded (the room behind him is that map)

        unsigned pressed = pad.buttons & ~prev_buttons;
        int use_vial_ = g_inv_use_vial; if (use_vial_) { pressed |= SCE_CTRL_TRIANGLE; g_inv_use_vial = 0; }
        (void)use_vial_;                                                                                                       // TRIANGLE always drinks a blood vial: the vials are permanently equipped, the quick item below them is cycled with D-pad up
        if (g_menu_quit) break;
        if (!g_rush) { int u_ = g_shop_unl | (g_gas_dead && !g_gas_redo ? 1 : 0) | (g_cb_dead && !g_cb_redo ? 2 : 0) | ((g_story & 2) ? 4 : 0); { static int all_ = -1; if (all_ < 0) all_ = file_exists_("ux0:data/bbpsx/shop_unlock_all.txt") ? 1 : 0; if (all_) u_ |= 7; }      /* (shop_unlock_all.txt on the card: the messengers sell everything the boss kills open up, whatever this run has killed so far) */
          if (u_ != g_shop_unl) g_shop_unl = u_; }      /* shop_unlocks: remembered for good, so new game plus keeps the messengers' stock */
        if (g_gb_dead && !g_gb_redo && !g_rush && !(g_story & 64) && dead_t < 0.0f && fade_st == 0) { g_story |= 1 | 64; story_save(); if (!inv_have("LostHunterBadge")) inv_add("LostHunterBadge", "LOST HUNTER BADGE", 3, 1); say("Received the Lost Hunter Badge"); snd_play(S_PICKUP, 1.0f); maplog("story: Gilbert is dead - badge given%s%s", "", ""); }      /* lost_badge: Gilbert's death gives it */
        unsigned rel_ = prev_buttons & ~pad.buttons; rel_ &= ~ui_old_;      // l1_release: the pistol fires when L1 is let go, never while it is held
        static int l1_armed_ = 0; if (pressed & SCE_CTRL_LTRIGGER) l1_armed_ = (dead_t < 0.0f && !g_inv_open && fade_st == 0 && !flying); int l1_up_ = (rel_ & SCE_CTRL_LTRIGGER) && l1_armed_; if (rel_ & SCE_CTRL_LTRIGGER) l1_armed_ = 0;
        int can_gun_ = hunter_ok && !flying && dead_t < 0.0f && !g_inv_open && wpn_lgun() && wpn_l() != 8 && !(w2h_open_);
        static int aim_cancel_ = 0; if (!(pad.buttons & SCE_CTRL_LTRIGGER)) { if (aim_cancel_ && l1_up_) l1_up_ = 0; aim_cancel_ = 0; }      // aim_cancel: X while aiming drops the aim and the coming L1 release fires nothing
        if (can_gun_ && (pad.buttons & SCE_CTRL_LTRIGGER) && (pad.buttons & SCE_CTRL_SQUARE) && !aim_cancel_ && (pressed & SCE_CTRL_CROSS)) aim_cancel_ = 1;
        int gun_press = l1_up_ && can_gun_;      // the extended axe is two-handed: no firearm                 // L1: fire the pistol (on release)
        { int hold_ = can_gun_ && !aim_cancel_ && (pad.buttons & SCE_CTRL_LTRIGGER) && (pad.buttons & SCE_CTRL_SQUARE);      // free_aim: only while L1 and Square are held together
          if (hold_ || (aim_cancel_ && (pad.buttons & SCE_CTRL_LTRIGGER))) pressed &= ~(SCE_CTRL_SQUARE | SCE_CTRL_CROSS);      // (that Square is the aim, not a weapon transform)
          if (!can_gun_ || (g_mono && !g_quick_mono())) g_mono = 0;
          if (g_mono) pressed &= ~(SCE_CTRL_RTRIGGER | SCE_CTRL_CIRCLE | SCE_CTRL_TRIANGLE | SCE_CTRL_SQUARE);      // monocular: shooting only
          g_aim = hold_ || g_mono || (g_aim && (gun_press || gun_t >= 0.0f)); }      // the extended axe is two-handed: no firearm                 // L1: fire the pistol
        prev_buttons = wm_mask ? wm_real : pad.buttons;
        if (ui_eat_ && !wm_mask) prev_buttons &= ~ui_eat_;

        uint64_t now = sceKernelGetProcessTimeWide();
        float dt = (now - last) / 1000000.0f;
        uint64_t prof_f0 = now;
        g_frame_ctr++;
        { static int pos_ = -1; static float pt_ = 0.0f, lx_ = 1.0e9f, ly_ = 1.0e9f; if (pos_ < 0) pos_ = file_exists_("ux0:data/bbpsx/pos_on.txt") ? 1 : 0;      /* pos_on.txt: the maplog gets "pos: map x y z yaw" about once a second while you move (to find where a gate or a spot is) */
          if (pos_) { pt_ += dt; if (pt_ >= 1.0f) { pt_ = 0.0f; if (hypotf(pl.x - lx_, pl.y - ly_) > 0.5f) { lx_ = pl.x; ly_ = pl.y; char t_[120]; snprintf(t_, sizeof t_, "pos: %s %.2f %.2f %.2f yaw %.0f", cur_map, pl.x, pl.y, pl.z, face * 57.2958f); maplog("%s%s", t_, ""); } } } }
        if (da_update(dt, &pl, fade_st != 0 || dead_t >= 0.0f || g_dlg_open || g_shop_ui || g_up_ui || g_lamp_ui || g_store_ui || g_inv_open || g_wm_open || flying, face) && fade_st == 0) { snprintf(pend_map, sizeof pend_map, "romarena"); pend_ld[0] = 0; pend_lamp = 0; fade_st = 1; maplog("dream_amyg: carried to the arena%s%s", "", ""); }      // dream_amyg: he lifts you; fade to black and on to Byrgenwerth
        {   // CIRCLE: tap (released before 0.6 s) = roll / quickstep, hold 0.6 s = sprint
            if (pad.buttons & SCE_CTRL_CIRCLE) { circ_hold += dt; circ_tap = 0; }
            else { circ_tap = (circ_hold > 0.0f && circ_hold < 0.6f && !circ_eat); circ_hold = 0.0f; circ_eat = 0; }
        }
        last = now;
        if (dt > 0.05f) dt = 0.05f;               // avoid huge steps after a hitch
        if (dt < 0.0005f) dt = 0.0005f;
        if (g_slow_t > 0.0f) { g_slow_t -= dt; dt *= g_slow_k; if (dt < 0.0005f) dt = 0.0005f; if (g_slow_t <= 0.0f) g_slow_k = 1.0f; }      /* boss_cine: slow motion */
        if (g_cut_t >= 0.0f) { g_cut_t += dt; if (g_cut_gas) { static int lg_ = -1; if ((int)(g_cut_t / 4.0f) != lg_) { lg_ = (int)(g_cut_t / 4.0f); GILOG("gi: t %.1f", g_cut_t); } } if (g_cut_t >= (g_cut_gas ? GI_LEN : (g_cut_hd ? 29.07f : 14.7f))) cut_end(); }      // night_cut
        {       // night_cut: cut_test.txt on the Vita plays the cutscene 3 s after you arrive in the arena (to look at it without killing Gascoigne again)
            static int tf_ = -1, armed_; static float tm_; static char cm_[40];
            if (tf_ < 0) tf_ = file_exists_("ux0:data/bbpsx/cut_test.txt") ? 1 : 0;
            if (strcmp(cm_, cur_map)) { snprintf(cm_, sizeof cm_, "%s", cur_map); armed_ = 1; tm_ = 3.0f; }
            static int gf_ = -1; if (gf_ < 0) gf_ = file_exists_("ux0:data/bbpsx/gascut_test.txt") ? 1 : 0;
            if ((tf_ || gf_) && armed_ && g_cut_t < 0.0f && !strcasecmp(cur_map, "gascoignearena") && dead_t < 0.0f) { tm_ -= dt; if (tm_ <= 0.0f) { armed_ = 0; if (gf_) g_gi_req = 1; else cut_start(); } }
            {   // hd_intro: waking up in the Hunter's Dream, once (hd_test.txt plays it every time you arrive)
                static char hm_[40]; static float ht_ = 0.0f; static int hf_ = -1; if (hf_ < 0) hf_ = file_exists_("ux0:data/bbpsx/hd_test.txt") ? 1 : 0;
                if (strcmp(hm_, cur_map)) { snprintf(hm_, sizeof hm_, "%s", cur_map); ht_ = 2.0f; if (!strcasecmp(cur_map, "huntersdream")) { char t_[120]; snprintf(t_, sizeof t_, "hd_intro: arrived, done=%d test=%d anim=%d cut_t=%.1f dead_t=%.1f", g_hd_done, hf_, g_hd_anim, g_cut_t, dead_t); maplog("%s%s", t_, ""); if ((!g_hd_done || hf_) && g_hd_anim >= 0 && g_cut_t < 0.0f && dead_t < 0.0f) g_hd_wait = 1; } }      // hd_diag; hd_wait: also when the game starts in the dream
                if (!strcasecmp(cur_map, "huntersdream")) g_dream_seen = 1;
                if (g_hd_wait && !((!g_hd_done || hf_) && g_hd_anim >= 0 && g_cut_t < 0.0f && dead_t < 0.0f && !strcasecmp(cur_map, "huntersdream"))) g_hd_wait = 0;      // hd_wait ends when the intro has started (or cannot play)
                if (ht_ > 0.0f && (!g_hd_done || hf_) && g_hd_anim >= 0 && g_cut_t < 0.0f && dead_t < 0.0f && !strcasecmp(cur_map, "huntersdream")) {
                    ht_ -= dt;
                    if (ht_ <= 0.0f) { ht_ = -1.0f; hd_cfg(); g_hd_done = 1; g_hd_yaw = face + g_hd_cfg[3] * 0.0174533f; g_hd_ox = pl.x + g_hd_cfg[0]; g_hd_oy = pl.y + g_hd_cfg[1]; g_hd_oz = pl.z + g_hd_cfg[2]; g_cut_hd = 1; g_cut_gas = 0; g_cut_t = 0.0f; hd_snd_load(); music_boss(4); maplog("hd_intro: start%s%s", "", ""); }
                }
            }
        }
        if (rom_map() && !moon_map() && !rl_map() && !g_rush && (!g_rom_seen || !g_rom_seen_s) && fade_st == 0) { g_rom_seen = 1; g_rom_seen_s = 1; maplog("rom_seen: the Byrgenwerth arena is now on the travel list%s%s", "", ""); }
        {   // gehr_test: with ux0:data/bbpsx/gehr_test.txt on the card, each launch skips the game: Gascoigne, the Cleric Beast and Gilbert count as dead (nothing is saved), you go to the Dream and stand 2.4 m from Gehrman. Talk to him and choose to fight.
            static int gt_ = -1, gs_ = 0; if (gt_ < 0) gt_ = file_exists_("ux0:data/bbpsx/gehr_test.txt") ? 1 : 0;
            if (gt_ && gs_ < 3 && dead_t < 0.0f && cur_map[0] && g_frame_ctr > 240) {
                if (gs_ == 0 && fade_st == 0) {
                    g_gas_dead = 1; g_gas_redo = 0; g_cb_dead = 1; g_cb_redo = 0; g_gb_dead = 1; g_gb_redo = 0; g_gh_dead = 0; g_gh_redo = 0; g_story |= 15; story_save(); mstate_forget_kills(); lamps_gate(); lock_idx = -1;
                    if (!strcasecmp(cur_map, "huntersdream")) { setup_enemies(); gs_ = 2; }
                    else if (file_exists_("ux0:data/bbpsx/level_huntersdream.bin")) { snprintf(pend_map, sizeof pend_map, "huntersdream"); pend_ld[0] = 0; pend_lamp = 0; fade_st = 1; gs_ = 1; }
                    else gs_ = 3;
                } else if (gs_ == 1 && fade_st == 0 && !strcasecmp(cur_map, "huntersdream")) gs_ = 2;
                if (gs_ == 2) {
                    for (int k_ = 0; k_ < 8; k_++) { float a_ = k_ * 0.7854f, tx_ = GH_X + cosf(a_) * 2.4f, ty_ = GH_Y + sinf(a_) * 2.4f, fz_; if (!cw_floor(&world, tx_, ty_, GH_Z + 1.5f, &fz_) || fabsf(fz_ - GH_Z) > 0.5f) continue;
                        float o_[3] = { GH_X, GH_Y, GH_Z + 1.0f }, v_[3] = { cosf(a_), sinf(a_), 0.0f }, th_; if (cw_raycast(&world, o_, v_, 2.4f, &th_)) continue;
                        pl.x = tx_; pl.y = ty_; pl.z = fz_; pl.vz = 0.0f; face = atan2f(GH_Y - ty_, GH_X - tx_); break; }
                    maplog("gehr_test: at Gehrman%s%s", "", ""); gs_ = 3;
                }
            }
        }
        { static float up_t_ = -1.0f; if (up_t_ > 0.0f) { up_t_ -= dt; if (up_t_ <= 0.0f) { up_t_ = -1.0f; if (g_quick_mono()) { if (hunter_ok && !flying && dead_t < 0.0f) { g_mono = !g_mono; if (g_mono) lock_idx = -1; say(g_mono ? "MONOCULAR" : "MONOCULAR OFF"); } } else g_quick_use = 1; } }
          if ((pressed & SCE_CTRL_UP) && dead_t < 0.0f && !flying) { if (up_t_ > 0.0f) { if (g_mono) { g_mono = 0; say("MONOCULAR OFF"); } quick_cycle(); up_t_ = -1.0f; say(g_quick[g_quick_sel][0] ? g_quick[g_quick_sel] : "NO QUICK ITEM"); } else up_t_ = 0.3f; pressed &= ~SCE_CTRL_UP; } }      // D-pad up: tap = use the quick item (after 0.3 s; the Monocular = its first-person aim), tap twice = next quick item
        if (g_menu_rest) { pressed |= SCE_CTRL_UP; g_menu_rest = 0; }                                                          // the System menu's REST does what D-pad up used to
        GIF("world_updated");
        g_plx = pl.x; g_ply = pl.y; g_plz = pl.z; g_plface = face; amb_update(dt, pl.x, pl.y, pl.z, dead_t >= 0.0f); snd_pend_flush(); if (g_audio_fx) snd_place_update(dt, pl.x, pl.y, pl.z); blood_update(dt); fire_update(dt); house_fire_update(dt); trail_update(dt); thr_update(dt); brk_update(dt); att_migrate(); if (g_drop_bul > 0 || g_drop_vial > 0) { char t_[48]; t_[0] = 0; if (g_drop_bul > 0) { BUL_ADD(g_drop_bul); snprintf(t_, sizeof t_, "QUICKSILVER BULLET X%d", g_drop_bul); snd_play(S_BULLET, 0.9f); } if (g_drop_vial > 0) { vials += g_drop_vial; if (vials > VIALS_MAX) vials = VIALS_MAX; snprintf(t_, sizeof t_, "BLOOD VIAL X%d", g_drop_vial); snd_play(S_PICKUP, 0.9f); } g_drop_bul = g_drop_vial = 0; say(t_); } g_cur_vials = vials; g_cur_bullets = bullets; blood_gush_update(dt); if (g_shake > 0.0f) { g_shake -= dt * 2.4f; if (g_shake < 0.0f) g_shake = 0.0f; }
        tsec += dt; since_atk += dt; since_gun += dt; tsec_hud = tsec;  if (g_bt_flash > 0.0f) g_bt_flash -= dt;
        if (wm_real & SCE_CTRL_START) start_held += dt; else start_held = 0.0f;
        if (start_held > 1.5f) break;                                       // hold START 1.5 s to quit
        {   // unstick: hold L1 + R1 + SELECT for 2 s when you have clipped out of a map: back to the map's start point (R1 held keeps SELECT from stabbing yourself)
            static float us_t = 0.0f; const unsigned us_m = SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_SELECT;
            if ((pad.buttons & us_m) == us_m && dead_t < 0.0f && fade_st == 0 && !g_inv_open && !g_dlg_open) { us_t += dt; if (us_t > 2.0f) { us_t = 0.0f; g_menu_spawn = 1; say("BACK TO THE START"); } } else us_t = 0.0f;
        }
        {   // storage_pos: hold L1 + R1 + O for 2 s in the Hunter's Workshop to put the item storage where you stand (saved in storage_pos.txt)
            static float sp_t = 0.0f; const unsigned sp_m = SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_CIRCLE;
            if ((pad.buttons & sp_m) == sp_m && dead_t < 0.0f && fade_st == 0 && !g_inv_open && !g_dlg_open && !flying && !strcasecmp(cur_map, "huntersworkshop")) { sp_t += dt; if (sp_t > 2.0f) { sp_t = 0.0f; store_near_r(0, 0, 0, 0); g_store_pt[0] = pl.x; g_store_pt[1] = pl.y; g_store_pt[2] = pl.z; g_store_set = 1; FILE *sf_ = fopen("ux0:data/bbpsx/storage_pos.txt", "w"); if (sf_) { fprintf(sf_, "%.2f %.2f %.2f\n", pl.x, pl.y, pl.z); fclose(sf_); } say("ITEM STORAGE PLACED HERE"); snd_play(S_LANTERN, 0.8f); } } else sp_t = 0.0f;
        }
        {   /* chapel_note_pos: hold L1 + R1 + O for 2 s in the Oedon Chapel to put the note's table 1 m in front of you, its long side across your view (saved in chapel_note.txt) */
            static float cn_t = 0.0f; const unsigned cn_m = SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_CIRCLE;
            if ((pad.buttons & cn_m) == cn_m && dead_t < 0.0f && fade_st == 0 && !g_inv_open && !g_dlg_open && !flying && !strcasecmp(cur_map, "oedonchapel")) { cn_t += dt; if (cn_t > 2.0f) { cn_t = 0.0f;
                float ax_ = pl.x + cosf(face) * 1.0f, ay_ = pl.y + sinf(face) * 1.0f, ayw_ = face + 1.5708f; FILE *cf_ = fopen("ux0:data/bbpsx/chapel_note.txt", "w"); if (cf_) { fprintf(cf_, "%.2f %.2f %.3f\n", ax_, ay_, ayw_); fclose(cf_); }
                g_cn_map[0] = 0; g_fl_key = -1; say("CHAPEL NOTE MOVED HERE"); snd_play(S_LANTERN, 0.8f); } } else cn_t = 0.0f;
        }
        if (((pressed & SCE_CTRL_START) && dead_t >= 0.0f) || g_menu_spawn) {      // dead + START, or the System menu: back to the spawn point
            g_menu_spawn = 0;
            pl.x = spawnX; pl.y = spawnY; pl.z = spawnZ - 0.9f; pl.vz = 0; pl.grounded = 0; flying = 0; dead_t = -1.0f; hp = hp > 0.0f ? hp : HP_MAX;
            attack_t = dodge_t = hurt_t = heal_t = gun_t = visc_t = pstag_t = pvis_t = -1.0f; flame_on = 0; ix_t = -1.0f; lad_i = -1;
        }

        autores_tick(dt, fade_st != 0 || dead_t >= 0.0f || g_inv_open || g_wm_open || g_dlg_open || flying, cur_map);
        { static float cull_t = 0.0f; cull_t += dt; if (cull_t > 15.0f) { cull_t = 0.0f; char cb[96]; snprintf(cb, sizeof cb, "drew %u of %u chunks, %.0f fps", g_cull_drawn, g_cull_total, dt > 0.0f ? 1.0f / dt : 0.0f); maplog("cull: %s%s", cb, "");
            if (g_prof_n > 0) { char pb[160]; int nv_ = 0; for (int q = 0; q < n_en; q++) if (ENS[q].state != E_DEAD && (fabsf(ENS[q].p.x - pl.x) + fabsf(ENS[q].p.y - pl.y)) < FOG_END + 8.0f) nv_++;
                snprintf(pb, sizeof pb, "prof ms/frame: update %.1f (enemies %.1f) draw %.1f swap %.1f | %d enemies in view of %d", g_prof[0] / g_prof_n / 1000.0, g_prof[1] / g_prof_n / 1000.0, g_prof[2] / g_prof_n / 1000.0, g_prof[3] / g_prof_n / 1000.0, nv_, n_en); maplog("%s%s", pb, "");
                { char eb[200]; snprintf(eb, sizeof eb, "build enphys | enemy physics %.1f pose+skin %.1f ms/frame | calls/frame idle %.1f chase %.1f attack %.1f hurt %.1f dead %.1f", g_prof_e[0] / g_prof_n / 1000.0, g_prof_e[1] / g_prof_n / 1000.0, (double)g_en_st[0] / g_prof_n, (double)g_en_st[1] / g_prof_n, (double)g_en_st[2] / g_prof_n, (double)g_en_st[3] / g_prof_n, (double)g_en_st[4] / g_prof_n); maplog("%s%s", eb, ""); }
                if (rl_map()) { char rb_[120]; snprintf(rb_, sizeof rb_, "rom prof: Rom %.1f ms, her children %.1f ms (per frame)", g_prof_rm[0] / g_prof_n / 1000.0, g_prof_rm[1] / g_prof_n / 1000.0); maplog("%s%s", rb_, ""); }
                memset(g_prof_rm, 0, sizeof g_prof_rm);
                memset(g_prof_e, 0, sizeof g_prof_e); memset(g_en_st, 0, sizeof g_en_st);
                memset(g_prof, 0, sizeof g_prof); g_prof_n = 0; } } }
        if (g_arena_wait > 0.0f) { g_arena_wait -= dt; if (g_arena_wait <= 0.0f && !strcasecmp(cur_map, "gascoignearena") && en_ok) { lock_idx = -1; setup_enemies(); } }      // arena_scene: Henryk and Eileen arrive
        if (ok && !g_dlg_open && !g_rush && g_gas_dead && !g_gas_redo && !g_arena_done && !strcasecmp(cur_map, "gascoignearena") && dead_t < 0.0f && fade_st == 0 && g_arena_wait <= 0.0f) {      // arena_scene: walk up to them and the scene plays
            for (int i = 0; i < n_en; i++) if (ENS[i].type == 19 && ENS[i].placed && hypotf(ENS[i].p.x - pl.x, ENS[i].p.y - pl.y) < 9.0f && fabsf(ENS[i].p.z - pl.z) < 8.0f) { arena_scene_start(); break; }
        }
        { static float lp_t = 0.0f; lp_t += dt; if (ok && lp_t > 4.0f && dead_t < 0.0f && fade_st == 0) { lp_t = 0.0f; lastpos_write(cur_map, pl.x, pl.y, pl.z, face); } }      // lastpos: remember where you are
        { static float save_t = 0.0f; save_t += dt; if (ok && save_t > 3.0f) { save_t = 0.0f; mstate_save(); save_write(0); } }      // keep save.bin up to date
        if (ok && !strcasecmp(cur_map, "gascoignearena")) {      /* chapel_gate_guard: every frame, until Gilbert has fallen, the gate stands shut (leaves back in their closed pose, solid again) however it got opened (a saved door state, a test file, the doors that start open) */
            static int gg_seen_ = 0; static char gg_map_[40] = ""; if (strcmp(gg_map_, cur_map)) gg_seen_ = 0;
            for (int gi_ = 0; gi_ < nDoors; gi_++) { Door *G_ = &doors_[gi_]; if (!chapel_gate_door(G_)) continue;
                if (strcmp(gg_map_, cur_map) || !gg_seen_) { gg_seen_ = 1; snprintf(gg_map_, sizeof gg_map_, "%s", cur_map); char t_[200]; snprintf(t_, sizeof t_, "chapel gate door %d: leaves %d open %d st %d at %.1f %.1f z %.1f, lock %s", gi_, G_->nl, G_->open, G_->st, G_->cx, G_->cy, G_->zc, chapel_ok_() ? "off" : "on"); maplog("%s%s", t_, ""); }
                if (!chapel_ok_()) { if (G_->open) { door_close(G_); maplog("chapel gate: it was open: shut again%s%s", "", ""); } else if (G_->nl > 0) door_set(G_, 0.0f); if (G_->st != 2) G_->st = 2; } }
        } else { static int dummy_ = 0; (void)dummy_; }
        if (ok && !flying && dead_t < 0.0f) {                   // level loaders: walk into one to change maps
            if (fade_st == 0) {
                int hit = -1;
                for (int i = 0; i < nLdrs; i++) {
                    float dx = pl.x - ldrs[i].box[0], dy = pl.y - ldrs[i].box[1], hd = sqrtf(dx * dx + dy * dy), dzv = (pl.z + 0.9f) - ldrs[i].box[2];
                    if (hd < 12.0f) {                                   // log how close you got, once you walk away again
                        if (!ld_in[i]) { ld_in[i] = 1; ld_best[i] = 1e9f; }
                        if (hd < ld_best[i]) { ld_best[i] = hd; ld_bestdz[i] = dzv; }
                    } else if (ld_in[i]) {
                        ld_in[i] = 0; char t[200]; snprintf(t, sizeof t, "passed %s: closest %.1f m, height diff %.1f m", ldrs[i].name, ld_best[i], ld_bestdz[i]); maplog("%s%s", t, "");
                    }
                    if (hit < 0 && ldr_in_zone(i, pl.x, pl.y, pl.z, lad_i)) hit = i;
                }
                int fighting = 0;      // (the "enemies chasing you" block was dropped: the doorway-shaped zones make backing into a door by accident much less likely)
                if (hit >= 0 && !ld_armed && !fighting && hit == g_arr_i && sqrtf((pl.x - ldrs[hit].box[0]) * (pl.x - ldrs[hit].box[0]) + (pl.y - ldrs[hit].box[1]) * (pl.y - ldrs[hit].box[1])) < g_arr_d - 0.8f) { ld_armed = 1; g_arr_i = -1; }      // walked back up to the door you came through
                {   // say why a map change is not happening (once per approach)
                    static int ld_why = -1, ld_whyk = 0;
                    if (hit >= 0 && (fighting || !ld_armed)) { int k_ = fighting ? 1 : 2; if (ld_why != hit || ld_whyk != k_) { ld_why = hit; ld_whyk = k_; char t[160]; snprintf(t, sizeof t, "loader %s in zone but %s", ldrs[hit].name, fighting ? "enemies are chasing you (within 10 m)" : "waiting to re-arm (walk up to it, or leave and come back)"); maplog("%s%s", t, ""); } }
                    else if (hit < 0) ld_why = -1;
                    for (int i = 0; i < nLdrs; i++) if (ld_door[i] >= 0 && !doors_[ld_door[i]].open && fabsf(pl.x - ldrs[i].box[0]) < 4.0f && fabsf(pl.y - ldrs[i].box[1]) < 4.0f && ld_whyk != 3) { ld_whyk = 3; char t[160]; snprintf(t, sizeof t, "loader %s waits for door %d to be opened", ldrs[i].name, ld_door[i]); maplog("%s%s", t, ""); }
                }
                if (hit < 0) ld_armed = 1;
                else if (fighting) ld_armed = 0;       // stays disarmed until you leave the zone and come back with no one chasing you
                else if (ld_armed) {
                    int rev = 0; const Link *lk = link_find(cur_map, ldrs[hit].name, &rev);
                    ld_armed = 0;
                    { char t[200]; snprintf(t, sizeof t, "touched loader %s in %s: %s", ldrs[hit].name, cur_map, lk ? "linked" : "NO LINK"); maplog("%s%s", t, ""); }
                    if (lk && boss_locked()) maplog("loader %s blocked: Gascoigne is still alive%s", ldrs[hit].name, "");
                    else if (lk) {
                        snprintf(pend_map, sizeof pend_map, "%s", rev ? lk->fm : lk->tm); snprintf(pend_ld, sizeof pend_ld, "%s", rev ? lk->fl : lk->tl);
                        fade_st = 1;
                    } else maplog("loader %s has no link in %s", ldrs[hit].name, cur_map);
                }
            } else if (fade_st == 1) {
                fade_a += dt / (g_da_cut ? 0.06f : LD_FADE_OUT);
                if (fade_a >= 1.0f) {
                    fade_a = 1.0f;
                    char from[40]; snprintf(from, sizeof from, "%s", cur_map);
                    int r = map_load(pend_map); g_ng_wipe = 0;
                    if (r < 0) { ok = 0; ngp_intro = 0; }
                    else if (r == 0) { ngp_intro = 0; maplog("map %s not found (files level_%s.bin missing)", pend_map, pend_map); }
                    else {
                        maplog("loaded map %s", pend_map, ""); g_trace = 2;
                        if (!strcasecmp(cur_map, "huntersdream") && g_hd_anim >= 0 && g_cut_t < 0.0f && (!g_hd_done || file_exists_("ux0:data/bbpsx/hd_test.txt"))) g_hd_wait = 1;      // hd_wait: arriving for the intro: black and frozen from the first frame
                        if (ngp_intro) { ngp_intro = 0; intro_play(projM, &ps1, use_ps1); last = sceKernelGetProcessTimeWide(); }      // gi_intro (new game plus): the sickroom is loaded now
                        float ax = spawnX, ay = spawnY, az = spawnZ - 0.9f, ayaw = face; int found = 0;
                        for (int i = 0; i < nLdrs && pend_ld[0]; i++) if (!strcasecmp(ldrs[i].name, pend_ld)) {
                            float gz; ax = ldrs[i].ent[0]; ay = ldrs[i].ent[1]; az = cw_floor(&world, ax, ay, ldrs[i].ent[2] + 1.0f, &gz) ? gz : ldrs[i].ent[2]; { float g2_; if (az < ldrs[i].ent[2] - 2.5f && cw_floor(&world, ax, ay, ldrs[i].ent[2] + 4.0f, &g2_) && g2_ > az) az = g2_; }      /* arr_floor: the first floor found was a long way below (the arrival spot is inside a stair block): take the step surface found from higher up instead of falling through */ ayaw = ldrs[i].yaw; found = 1;
                            if (ldrs[i].type == 2 && ld_lad[i] >= 0 && ld_up[i]) {      // arriving at the foot of a ladder: stand 1 m in front of it (facing it), inside grab range
                                const Ladder *LA = &lads[ld_lad[i]]; float ddx = ax - LA->cx, ddy = ay - LA->cy, dd = sqrtf(ddx * ddx + ddy * ddy);
                                if (dd > 1.1f) { ax = LA->cx + ddx / dd * 1.0f; ay = LA->cy + ddy / dd * 1.0f; az = cw_floor(&world, ax, ay, ldrs[i].ent[2] + 1.0f, &gz) ? gz : az; }
                                ayaw = atan2f(LA->cy - ay, LA->cx - ax);
                            }
                            g_arr_i = i; g_arr_d = sqrtf((ax - ldrs[i].box[0]) * (ax - ldrs[i].box[0]) + (ay - ldrs[i].box[1]) * (ay - ldrs[i].box[1]));
                            break;
                        }
                        if (pend_ld[0] && !found) maplog("loader %s not found in the new map", pend_ld, "");
                        if (pend_lamp) { float lz_; for (int li = 0; li < nLamps; li++) if (fabsf(lamps_[li].x - g_lamp_x) < 0.5f && fabsf(lamps_[li].y - g_lamp_y) < 0.5f) { g_lamp_z = lamps_[li].z; break; } lamp_stand(&ax, &ay, &lz_); az = lz_; ayaw = atan2f(g_lamp_y - ay, g_lamp_x - ax); found = 1; pend_lamp = 0; }
                        if (!found && (g_rush || g_rl_wake) && !strcasecmp(cur_map, "huntersdream")) { g_rl_wake = 0; float gz_; ax = 0.877f; ay = -7.018f; az = cw_floor(&world, ax, ay, 2.0f, &gz_) ? gz_ : 0.152f; ayaw = 3.4866f; found = 1; }      // boss_rush: you wake at the tombstone
                        pl.x = ax; pl.y = ay; pl.z = az; pl.vz = 0; pl.grounded = 0;
                        if (!strcasecmp(cur_map, "romlake") && !(g_story & 4)) { pl.z = az + 26.0f; g_rl_drop = 1; g_rl_dt = -20.0f; } else g_rl_drop = 0;      /* rom_drop: the lantern drops you from the sky into her lake */
                        if (found) { face = ayaw; yaw = ayaw; pitch = -0.2f; }
                        if (!found && g_hd_wait) { face = atan2f(-12.95f - ay, 6.75f - ax) + 3.14159265f; yaw = face; pitch = -0.2f; }      // hd_aim: waking up in the Hunter's Dream always faces away from the Doll (the workshop is behind her), whichever way you were facing in the map you came from
                        if (found) for (int ei = 0; ei < nElv; ei++) {      // arriving by a door: the lift waits at whichever end you came from
                            Elevator *E = &elvs[ei]; if (E->dir) continue;
                            if (fabsf(pl.x - E->cx) > 40.0f || fabsf(pl.y - E->cy) > 40.0f) continue;
                            float tz_ = fabsf(pl.z - E->zt) < fabsf(pl.z - E->zb) ? E->zt : E->zb;
                            if (fabsf(tz_ - E->cur) > 0.01f) { elv_shift(E, tz_ - E->cur); E->cur = tz_; }
                        }
                        if (chapel_ok_() && (g_story & 16) && !strcasecmp(cur_map, "gascoignearena")) for (int gi_ = 0; gi_ < nDoors; gi_++) { Door *G_ = &doors_[gi_]; if (chapel_gate_door(G_)) { for (int k_ = 0; k_ < G_->nl; k_++) G_->lf[k_].sgn = 1.0f; G_->st = 1; G_->open = 1; door_set(G_, 1.0f); door_nocollide(G_); } }      /* chapel_gate_open: the gate you have opened once stays open: just walk in */
                        { char t_[120]; if (!strcasecmp(cur_map, "gascoignearena")) { int ng_ = 0, nl_ = 0; for (int q_ = 0; q_ < nDoors; q_++) ng_ += chapel_gate_door(&doors_[q_]); for (int q_ = 0; q_ < nLdrs; q_++) nl_ += chapel_loader_(q_); snprintf(t_, sizeof t_, "chapel gate: story %d, gilbert dead %d redo %d, badge %d, free doors %d, gate doors %d, chapel loaders %d", g_story, g_gb_dead, g_gb_redo, inv_have("LostHunterBadge"), (int)g_doors_free, ng_, nl_); maplog("%s%s", t_, ""); } }
                        if (!chapel_ok_() && !strcasecmp(cur_map, "gascoignearena")) for (int gi_ = 0; gi_ < nDoors; gi_++) { Door *G_ = &doors_[gi_]; if (chapel_gate_door(G_) && G_->open) { door_close(G_); G_->st = 2; } }      /* chapel_gate_shut: until Gilbert has fallen and you have opened it yourself, the gate is shut however the map was left (an earlier game, a test file) */
                        attack_t = dodge_t = hurt_t = heal_t = gun_t = visc_t = pstag_t = pvis_t = -1.0f; flame_on = 0; ix_t = -1.0f; lad_i = -1; lock_idx = -1; last_hit = 0;
                        if (en_ok) { for (int i = 0; i < NUM_ENEMIES; i++) enemy_reset(i, pl.x, pl.y, pl.z); mstate_restore_enemies(); }
                        ld_armed = 0;
                    }
                    fade_st = 2;
                }
            } else {
                fade_a -= dt / LD_FADE_IN;
                if (fade_a <= 0.0f) { fade_a = 0.0f; fade_st = 0; }
            }
        }

        if (!ok) {                             // red screen = file missing/bad
            glClearColor(0.6f, 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            vglSwapBuffers(GL_FALSE);
            if (++fails > 240) break;
            continue;
        }

        // --- front touch screen: a quick tap toggles lock-on, a flick left / right switches target
        int tap = 0, flick = 0, flickv = 0;
        {
            SceTouchData fd;
            if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &fd, 1) > 0 && fd.reportNum > 0) {
                float x = fd.report[0].x, y = fd.report[0].y;
                if (!ft_down) { ft_down = 1; ft_x0 = x; ft_y0 = y; ft_t = 0.0f; ft_flicked = 0; }
                else {
                    ft_t += dt;
                    float ddx = x - ft_x0, ddy = y - ft_y0;
                    if (!ft_flicked && ft_t < 0.7f && fabsf(ddx) > 140.0f && fabsf(ddx) > fabsf(ddy) * 1.3f) { flick = ddx > 0.0f ? 1 : -1; ft_flicked = 1; }
                    else if (!ft_flicked && ft_t < 0.7f && fabsf(ddy) > 120.0f && fabsf(ddy) > fabsf(ddx) * 0.5f) { flickv = ddy < 0.0f ? 1 : -1; ft_flicked = 1; }      // up / down (or diagonal): the Cleric Beast's lock-on points
                }
                ft_lx = x; ft_ly = y;
            } else if (ft_down) {
                ft_down = 0;
                float ddx = ft_lx - ft_x0, ddy = ft_ly - ft_y0;
                if (!ft_flicked && ft_t < 0.35f && ddx * ddx + ddy * ddy < 60.0f * 60.0f) tap = 1;
            }
        }
        // --- lock-on: tap the front screen to toggle it; flick left / right (or flick the right stick) to switch target
        float rxv = dz(pad.rx), ryv = dz(pad.ry);
        int locked = 0; float lock_ang = 0.0f, lock_d = 0.0f;
        if (hunter_ok && !flying && en_ok && dead_t < 0.0f) {
            int dpad_lock = (pressed & SCE_CTRL_DOWN) && lad_i < 0 && ix_t < 0.0f;     // D-pad down: lock on / off (doors, ladders and switches are on X now)
            if (g_aim) lock_idx = -1;      // free aim and lock-on never together
            if (!g_aim && (tap || dpad_lock)) {
                if (lock_idx >= 0) lock_idx = -1;
                else lock_idx = en_pick(&pl, yaw);
            }
            if (lock_idx >= 0 && !en_targetable(lock_idx, &pl, LOCK_RANGE * 1.3f)) lock_idx = en_pick(&pl, yaw);   // died / lost: next best, or off
            int sw = flick; if (!sw && fabsf(rxv) > 0.7f && fabsf(prev_rx) < 0.4f) sw = rxv > 0.0f ? 1 : -1;
            if (lock_idx != lock_prev) { lock_pt = 0; lock_prev = lock_idx; }      // the Amygdala is locked on low at his hind legs first (point 0); stick up moves to the middle of his body
            int vsw = flickv; if (!vsw && fabsf(ryv) > 0.7f && fabsf(prev_ry) < 0.4f) vsw = ryv < 0.0f ? 1 : -1;           // stick up / down: 1 = up
            if (lock_idx >= 0 && en_lp_count(lock_idx) > 1) {      // the Cleric Beast: three points - up goes legs -> body -> head, down goes back
                if (vsw > 0) lock_pt = 1;
                else if (vsw < 0) lock_pt = 0;
                if (lock_pt != lock_pt_log) { lock_pt_log = lock_pt; char t[60]; snprintf(t, sizeof t, "lock point %d", lock_pt); maplog("%s%s", t, ""); }
            } else if (lock_idx >= 0 && sw) lock_idx = en_switch(lock_idx, sw, &pl);      // otherwise a flick moves to the next enemy
            if (lock_idx >= 0) {
                float lpx, lpy, lpz; en_lockpoint(lock_idx, lock_pt, &lpx, &lpy, &lpz);
                float ldx = lpx - pl.x, ldy = lpy - pl.y;
                lock_d = sqrtf(ldx * ldx + ldy * ldy); lock_ang = atan2f(ldy, ldx); locked = 1;
            }
        } else lock_idx = -1;
        prev_rx = rxv; prev_ry = ryv;
        if (locked) {
            turn_to(&yaw, lock_ang, 6.0f * dt);
            float lpx_, lpy_, lpz_; en_lockpoint(lock_idx, lock_pt, &lpx_, &lpy_, &lpz_);
            float dp = -0.2f + 0.4f * atan2f(lpz_ - (pl.z + CAM_HEIGHT), lock_d);
            pitch += (dp - pitch) * (dt * 5.0f > 1.0f ? 1.0f : dt * 5.0f);
        } else {
            yaw   -= rxv * 2.0f * dt;
            if (!(g_noy && !(hunter_ok && g_aim))) pitch -= dz(pad.ry) * 1.6f * dt;      /* stick_noy: no camera pitch in standard play */
            if (g_noy && !(hunter_ok && g_aim) && !flying && (fabsf(dz(pad.lx)) + fabsf(dz(pad.ly))) > 0.25f) pitch += (-0.2f - pitch) * (dt * 3.0f > 1.0f ? 1.0f : dt * 3.0f);      /* stick_noy: walking and not locked on / aiming, the camera eases back to its default height */
        }
        if (hunter_ok && !flying) { if (pitch > 0.6f) pitch = 0.6f; if (pitch < -1.2f) pitch = -1.2f; }
        else { if (pitch > 1.5f) pitch = 1.5f; if (pitch < -1.5f) pitch = -1.5f; }

        float fx = cosf(pitch) * cosf(yaw), fy = cosf(pitch) * sinf(yaw), fz = sinf(pitch);
        g_noise = 0.0f; g_sneak = 0;
        float rx = sinf(yaw), ry = -cosf(yaw);                 // right (horizontal)
        float fwd = -dz(pad.ly), str = dz(pad.lx);
        float ex, ey, ez;

        if ((pad.buttons & SCE_CTRL_LTRIGGER) && (pad.buttons & SCE_CTRL_RTRIGGER) && (pressed & (SCE_CTRL_UP | SCE_CTRL_DOWN)) && !strcasecmp(cur_map, "ic_firstfloorsickroom")) {      // chair_tune: lower / raise the sickroom's wheelchairs by 5 cm, saved
            if (pressed & SCE_CTRL_DOWN) g_chair_dz -= 0.05f; if (pressed & SCE_CTRL_UP) g_chair_dz += 0.05f; g_chair_dz_ld = 1; chairs_lower();
            FILE *cf_ = fopen("ux0:data/bbpsx/chair_dz.txt", "w"); if (cf_) { fprintf(cf_, "%.2f\n", g_chair_dz); fclose(cf_); }
            char t_[48]; snprintf(t_, sizeof t_, "CHAIR HEIGHT %.2f", g_chair_dz); say(t_);
        }
        if (moon_map() && g_moon_have && (pad.buttons & SCE_CTRL_LTRIGGER) && (pad.buttons & SCE_CTRL_RTRIGGER) && (pressed & SCE_CTRL_SQUARE) && en_ok && BS.idx >= 0 && BS.idx < n_en && ENS[BS.idx].state != E_DEAD) { moon_swap_form(g_moon_form ? 0 : 1); say(g_moon_form ? "SECOND FORM" : "FIRST FORM"); pressed &= ~SCE_CTRL_SQUARE; }      /* moon_arena: L1 + R1 + SQUARE swaps his form */
        if ((pad.buttons & SCE_CTRL_LTRIGGER) && (pad.buttons & SCE_CTRL_RTRIGGER) && (pressed & (SCE_CTRL_UP | SCE_CTRL_DOWN | SCE_CTRL_LEFT | SCE_CTRL_RIGHT | SCE_CTRL_TRIANGLE | SCE_CTRL_CROSS))) {      // wch_tune: L1 + R1 + D-pad moves the wheelchair beside him (up/down = forward/back, left/right = sideways), triangle / cross turn it 15 degrees; saved to wheelchair.txt
            int any_ = 0; for (int i = 0; i < n_en; i++) if (ENS[i].type == 17 && ENS[i].wch) any_ = 1;
            if (any_) {
                g_wc_loaded = 1;
                if (pressed & SCE_CTRL_UP) g_wc_t[0] += 0.1f; if (pressed & SCE_CTRL_DOWN) g_wc_t[0] -= 0.1f;
                if (pressed & SCE_CTRL_RIGHT) g_wc_t[1] -= 0.1f; if (pressed & SCE_CTRL_LEFT) g_wc_t[1] += 0.1f;
                if (pressed & SCE_CTRL_TRIANGLE) g_wc_t[2] += 15.0f; if (pressed & SCE_CTRL_CROSS) g_wc_t[2] -= 15.0f;
                FILE *wf_ = fopen("ux0:data/bbpsx/wheelchair.txt", "w"); if (wf_) { fprintf(wf_, "%.2f %.2f %.1f\n", g_wc_t[0], g_wc_t[1], g_wc_t[2]); fclose(wf_); }
                char t_[72]; snprintf(t_, sizeof t_, "CHAIR  FWD %.1f  LEFT %.1f  TURN %.0f", g_wc_t[0], g_wc_t[1], g_wc_t[2]); say(t_);
            }
        }
        if (a_heal_keep >= 0 && heal_t < 0.0f) a_heal = a_heal_keep;      // throwables: back to the drinking pose once a throw is over
        if ((pressed & SCE_CTRL_SELECT) && !(pad.buttons & (SCE_CTRL_RTRIGGER | SCE_CTRL_DOWN)) && inv_has_trans() && hunter_ok && !flying && dead_t < 0.0f && fade_st == 0 && !g_inv_open && !g_dlg_open && hurt_t < 0.0f && heal_t < 0.0f && attack_t < 0.0f && dodge_t < 0.0f && gun_t < 0.0f && visc_t < 0.0f && chg_t < 0.0f && pstag_t < 0.0f && !flame_on) {      // bullet_trans: SELECT stabs himself (the drinking pose played backwards), pays 30% of the health and gets 5 Blood Bullets
            if (hp <= HP_MAX * 0.3f) { snd_play(S_UIBAD, 0.8f); say("NOT ENOUGH HEALTH"); }
            else { heal_dur = a_heal >= 0 ? H.anim[a_heal].nf / H.anim[a_heal].fps : 1.3f; if (heal_dur > 2.5f) heal_dur = 2.5f; if (heal_dur < 0.6f) heal_dur = 0.6f; heal_t = 0.0f; heal_done = 1; heal_toni = 0; heal_bt = 1; heal_bt_done = 0; snd_play(S_DRINK, 0.8f); }
            pressed &= ~SCE_CTRL_SELECT;
        }
        if (g_paper_t > 0.0f) { if (wpn_r() != g_paper_w || wpn_r() == 11) g_paper_t = 0.0f; else { g_paper_t -= dt; if (g_paper_t <= 0.0f) { g_paper_t = 0.0f; say("THE PAPER BURNS OUT"); } } }
        if (wpn_r() != 11) g_toni_t = 0.0f; else if (g_toni_t > 0.0f) { g_toni_t -= dt; if (g_toni_t <= 0.0f) { g_toni_t = 0.0f; snd_play(S_W_TONI_BREAK, 1.0f); } }
        if (hunter_ok && wpn_r() == 11 && (pressed & SCE_CTRL_SQUARE) && attack_t < 0.0f && hurt_t < 0.0f && heal_t < 0.0f && dodge_t < 0.0f && gun_t < 0.0f && visc_t < 0.0f) { g_toni_t = TONI_CHARGE; heal_toni = 1; heal_dur = a_heal >= 0 ? H.anim[a_heal].nf / H.anim[a_heal].fps : 1.3f; if (heal_dur > 2.5f) heal_dur = 2.5f; if (heal_dur < 0.6f) heal_dur = 0.6f; if (g_lay_ok && a_heal >= 0) { toni_t = 0.0f; toni_dur = H.anim[a_heal].nf / H.anim[a_heal].fps; } else { heal_t = 0.0f; heal_done = 1; } snd_play_lr(S_LIGHTNING, 0.22f, 0.22f, 1.35f); snd_play(S_W_TONI_ACT, 1.0f); }
        { static int last_wr = -9; if (wpn_r() != last_wr) { if (last_wr == 1 || last_wr == 15 || wr_axe_) { cl_open = 0; xform_t = -1.0f; wa_cur = wa_cidle >= 0 ? wa_cidle : wa_close; wt = 999.0f; } last_wr = wpn_r(); } }
        if (wr_axe_ && hunter_ok && ((pressed & SCE_CTRL_SQUARE) || (cl_open && (pressed & SCE_CTRL_LTRIGGER))) && xform_t < 0.0f && attack_t < 0.0f && hurt_t < 0.0f && heal_t < 0.0f && dodge_t < 0.0f && gun_t < 0.0f && visc_t < 0.0f && !flame_on) {
                                       // the Hunter's Axe: SQUARE takes it in both hands (or back to one), L1 lets go of the second hand
            snd_xform(0.6f);      // axe_grip_snd: the lever (switch) sound, as in the earlier builds
            if (a_2htr >= 0) {                                              // Gascoigne's 2HTransform plays (reversed to let go); the grip changes at the end
                xform_to = !cl_open; xform_dur = H.anim[a_2htr].nf / H.anim[a_2htr].fps / 1.3f; xform_t = 0.0f; wa_cur = -1;
                if (!g_lay_ok) { a_prev = a_cur; t_prev = t_cur; a_cur = a_2htr; t_cur = xform_to ? 0.0f : (H.anim[a_2htr].nf - 1) / H.anim[a_2htr].fps; blend = 1.0f; blend_len = 0.10f; }
            } else cl_open = !cl_open;
        }
        if (hunter_ok && H.nWA && wpn_r_xform() && (pressed & SCE_CTRL_SQUARE) && xform_t < 0.0f && hurt_t < 0.0f && heal_t < 0.0f && dodge_t < 0.0f && gun_t < 0.0f && visc_t < 0.0f) {
            xform_to = !cl_open;                                          // SQUARE: transform the cleaver      /* xform_mid_attack: allowed in the middle of a swing too (the swing carries on, only the weapon changes shape) */
            if (attack_t >= 0.0f && atk_mult < 1.19f) { atk_mult *= 1.2f; maplog("transform mid-swing: this swing hits 20 percent harder%s%s", "", ""); }      /* xform_bonus: the reward for doing it (once per swing; atk_mult starts at 1 with every new attack) */
            if (wpn_r() != 11) wxform();
            wa_cur = xform_to ? wa_open : wa_close; xform_dur = weapon_len(wa_cur); wt = 0.0f; xform_t = 0.0f;
            if (wa_cur < 0) { cl_open = xform_to; xform_t = -1.0f; }
            { char b[200]; snprintf(b, sizeof b, "square to=%d anim=%d dur=%.2f", xform_to, wa_cur, xform_dur); maplog("%s%s", b, ""); }
        }
        if (g_menu_snap) { g_menu_snap = 0; }          // System menu: vertex snapping on/off
        if (g_menu_ps1) { if (ps1_ok) use_ps1 = !use_ps1; g_menu_ps1 = 0; }      // System menu: PS1 shader / plain renderer
        if ((pressed & (g_lefty ? SCE_CTRL_LEFT : SCE_CTRL_RIGHT)) && !flying) { int w = wpn_swap(1); (void)w; }       // D-pad right: other right-hand weapon
        if ((pressed & (g_lefty ? SCE_CTRL_RIGHT : SCE_CTRL_LEFT)) && !flying) { int w = wpn_swap(0); (void)w; }         // D-pad left: other left-hand weapon
        { int want = (wpn_r() > 1 && wpn_r() < NWPN && g_xn[wpn_r()] > 0) ? wpn_r() : 0;                  // which transforming weapon's animation set is active
          if (hunter_ok && want != xf_cur && g_cl_wa) {
              xf_cur = want; H.wanim = want ? g_xa[want] : g_cl_wa; H.nWA = want ? g_xn[want] : g_cl_n; H.wset = 0;
              wa_open = weapon_pick("Open"); wa_close = weapon_pick("Close"); wa_oidle = weapon_pick("OpenIdle"); wa_cidle = weapon_pick("CloseIdle");
              cl_open = 0; xform_t = -1.0f; wa_cur = wa_cidle >= 0 ? wa_cidle : wa_close; wt = 999.0f;
              { char b[200]; snprintf(b, sizeof b, "xf switch w=%d nWA=%u open=%d close=%d oidle=%d cidle=%d", want, (unsigned)H.nWA, wa_open, wa_close, wa_oidle, wa_cidle); maplog("%s%s", b, ""); }
          } }
        { static int dbg_w = -9; if (wpn_r() != dbg_w) { dbg_w = wpn_r(); char b[200]; snprintf(b, sizeof b, "equip w=%d xn=%u xf_cur=%d xform=%d nWA=%u", dbg_w, dbg_w > 0 && dbg_w < NWPN ? (unsigned)g_xn[dbg_w] : 0u, xf_cur, wpn_r_xform(), (unsigned)H.nWA); maplog("%s%s", b, ""); } }
        g_hide_wpn = lad_i >= 0; HUNT.hide_w = !wpn_r_cleaver() || g_hide_wpn;      // ladder_hide                                      // only the cleaver has a model so far
        if (nLamps && strcmp(lamp_ovr_map, cur_map)) {                       // a saved lantern position for this map (lamp_<map>.txt, written by D-pad up)
            snprintf(lamp_ovr_map, sizeof lamp_ovr_map, "%s", cur_map);
            char pth[160]; snprintf(pth, sizeof pth, "ux0:data/bbpsx/lamp_%s.txt", cur_map);
            FILE *lf = fopen(pth, "r"); float a, b, c;
            if (lf) { if (fscanf(lf, "%f %f %f", &a, &b, &c) == 3) { lamps_[0].x = a; lamps_[0].y = b; lamps_[0].z = c; } fclose(lf); }
        }
        if ((pressed & SCE_CTRL_UP) && !flying && g_gas_dead && !strcasecmp(cur_map, "gascoignearena")) {      // D-pad up is the only thing that brings Gascoigne back
            g_gas_dead = 0; g_banner_t = 0.0f; lamps_gate(); lock_idx = -1; setup_enemies();
        }
        if ((pressed & SCE_CTRL_UP) && !flying && g_cb_dead && cb_map()) { g_cb_dead = 0; g_cb_open = 0; g_cb_shut = 0; g_banner_t = 0.0f; lamps_gate(); lock_idx = -1; setup_enemies(); }      // D-pad up brings the Cleric Beast back
        if ((pressed & SCE_CTRL_UP) && !flying && ix_t < 0.0f) {      // D-pad up also shuts every opened door again (except one you are standing in)
            int nclosed = 0;
            for (int i = 0; i < nDoors; i++) if (doors_[i].open && pt_dist(pl.x, pl.y, doors_[i].cx, doors_[i].cy) > 1.8f) { door_close(&doors_[i]); nclosed++; }
            { char t[80]; snprintf(t, sizeof t, "D-pad up: closed %d doors", nclosed); maplog("%s%s", t, ""); }
        }
        if ((pressed & SCE_CTRL_UP) && !flying) mstate_forget_kills();      // D-pad up: stands in for resting (and is the test respawn)      // D-pad up stands in for resting at a lamp on maps that have none
        if ((pressed & SCE_CTRL_UP) && en_ok) { lock_idx = -1; for (int i = 0; i < NUM_ENEMIES; i++) enemy_reset(i, pl.x, pl.y, pl.z); }   // D-pad up: respawn the enemies
        if ((pressed & SCE_CTRL_UP) && !flying) { vials = VIALS_MAX; bullets = BULLETS_MAX; hp = HP_MAX; rally = 0.0f; for (int i = 0; i < nPicks; i++) picks[i].taken = 0; }                       // ...and refill health and vials

        if (flying && gh_ok && g_gh_spear && gh_map() && ECUR) {      // gh_spear_dbg: free camera next to Gehrman: SQUARE plays / pauses his spear's transform, D-pad left / right steps it, TRIANGLE saves the pose as gh_half.txt
            static float f_ = 0.0f; static int play_ = 0, ch_ = 1;
            if (pressed & SCE_CTRL_SQUARE) { play_ = !play_; if (play_ && f_ >= 1.0f) f_ = 0.0f; ch_ = 1; }
            if (play_) { f_ += dt * 0.4f; ch_ = 1; if (f_ >= 1.0f) { f_ = 1.0f; play_ = 0; } }
            if (pressed & SCE_CTRL_RIGHT) { f_ += 0.05f; play_ = 0; ch_ = 1; }
            if (pressed & SCE_CTRL_LEFT) { f_ -= 0.05f; play_ = 0; ch_ = 1; }
            if (f_ < 0.0f) f_ = 0.0f; if (f_ > 1.0f) f_ = 1.0f;
            static int ax_ = 0, md_ = 0;      // md_: 0 = blade against the handle, 1 = the spear's place in the hand, 2 = its turn in the hand
            if (pressed & SCE_CTRL_START) { md_ = (md_ + 1) % 3; ch_ = 2; }
            if (pressed & SCE_CTRL_CIRCLE) { ax_ = (ax_ + 1) % 3; ch_ = 2; }
            if (pressed & (SCE_CTRL_UP | SCE_CTRL_DOWN)) { float st_ = md_ == 2 ? 5.0f : 0.5f, *p_ = md_ == 0 ? &g_gh_boff[ax_] : &g_wadj[(md_ == 1 ? 0 : 3) + ax_]; *p_ += (pressed & SCE_CTRL_UP) ? st_ : -st_; ch_ = 2; }
            if (ch_ == 2) { const float *p_ = md_ == 0 ? g_gh_boff : &g_wadj[md_ == 1 ? 0 : 3]; char t_[96]; snprintf(t_, sizeof t_, "%s  %c  %+.1f   (X %+.1f  Y %+.1f  Z %+.1f)", md_ == 0 ? "BLADE" : (md_ == 1 ? "GRIP SLIDE CM" : "GRIP TURN DEG"), "XYZ"[ax_], p_[ax_], p_[0], p_[1], p_[2]); say(t_); ch_ = 0; }
            if (pressed & SCE_CTRL_TRIANGLE) { g_gh_half = f_; FILE *wf_ = fopen("ux0:data/bbpsx/gh_half.txt", "w"); if (wf_) { fprintf(wf_, "%.3f %.2f %.2f %.2f %.2f %.2f %.2f %.1f %.1f %.1f\n", f_, g_gh_boff[0], g_gh_boff[1], g_gh_boff[2], g_wadj[0], g_wadj[1], g_wadj[2], g_wadj[3], g_wadj[4], g_wadj[5]); fclose(wf_); } char t_[64]; snprintf(t_, sizeof t_, "SPEAR  %.2f  SAVED", f_); say(t_); ch_ = 0; }
            else if (ch_) { char t_[64]; snprintf(t_, sizeof t_, "SPEAR  %.2f  %s", f_, play_ ? "PLAYING" : "PAUSED"); say(t_); ch_ = play_; }
            Enemy *sv_ = ECUR; if (BS.idx >= 0 && BS.idx < n_en) ECUR = &ENS[BS.idx];
            int o_ = cwpick(&GEHC, "open"); CUR = &ENEMY;
            if (ENEMY.hand >= 0 && ENEMY.nWA) { gh_blade_pose(o_, f_); hunter_pose(EN.a_cur, EN.t_cur, EN.a_prev, EN.t_prev, 0.0f); g_wadj_on = 1; hunter_skin(); g_wadj_on = 0; }
            CUR = &HUNT; ECUR = sv_;
        }
        int pe_edit = 0;
        if (g_pe_on && !flying) g_pe_on = 0;
        if (g_pe_on && flying && !g_inv_open) {      // panel_editor
            static const char *MN_[4] = { "MOVE", "SIZE", "TURN", "TEXTURE" };
            if (pressed & SCE_CTRL_SQUARE) g_pe_mode = (g_pe_mode + 1) % 4;
            if (g_npan > 0 && g_pe_mode == 3) { if (!g_te_nl) ts_list_build(); if (pressed & SCE_CTRL_UP) pan_flick(1); if (pressed & SCE_CTRL_CIRCLE) pan_flick(-1); }      // panel_texture: D-pad up = next texture, Circle = previous
            if ((pressed & SCE_CTRL_TRIANGLE) && g_npan < PAN_MAX) {
                float hl_ = sqrtf(fx * fx + fy * fy); if (hl_ < 1e-3f) hl_ = 1.0f;
                Panel *P = &g_pan[g_npan]; P->x = fly_x + fx / hl_ * 3.0f; P->y = fly_y + fy / hl_ * 3.0f; P->z = fly_z; P->w = 2.0f; P->h = 2.5f; P->yaw = atan2f(fy, fx) + 1.5708f; P->tex = -1;
                g_pan_sel = g_npan++; pan_save(cur_map); say("PANEL ADDED");
            }
            if (g_npan > 0) {
                if (pressed & SCE_CTRL_RIGHT) g_pan_sel = (g_pan_sel + 1) % g_npan;
                if (pressed & SCE_CTRL_LEFT) g_pan_sel = (g_pan_sel + g_npan - 1) % g_npan;
                if (pressed & SCE_CTRL_DOWN) { for (int i = g_pan_sel; i + 1 < g_npan; i++) g_pan[i] = g_pan[i + 1]; g_npan--; if (g_pan_sel >= g_npan) g_pan_sel = g_npan - 1; if (g_pan_sel < 0) g_pan_sel = 0; pan_save(cur_map); say("PANEL DELETED"); }
            }
            if (g_npan > 0 && g_pe_mode != 3 && (pad.buttons & SCE_CTRL_CIRCLE)) {
                pe_edit = 1; Panel *P = &g_pan[g_pan_sel]; float sp_ = ((pad.buttons & SCE_CTRL_CROSS) ? 6.0f : 1.5f) * dt, vz_ = ((pad.buttons & SCE_CTRL_RTRIGGER) ? 1.0f : 0.0f) - ((pad.buttons & SCE_CTRL_LTRIGGER) ? 1.0f : 0.0f);
                if (g_pe_mode == 0) { float hl_ = sqrtf(fx * fx + fy * fy); if (hl_ < 1e-3f) hl_ = 1.0f; P->x += (fx / hl_ * fwd + rx * str) * sp_; P->y += (fy / hl_ * fwd + ry * str) * sp_; P->z += vz_ * sp_; }
                else if (g_pe_mode == 1) { P->w += str * sp_; P->h += (fwd + vz_) * sp_; if (P->w < 0.1f) P->w = 0.1f; if (P->h < 0.1f) P->h = 0.1f; if (P->w > 60.0f) P->w = 60.0f; if (P->h > 60.0f) P->h = 60.0f; }
                else P->yaw += str * ((pad.buttons & SCE_CTRL_CROSS) ? 3.0f : 1.0f) * dt;
                fwd = 0.0f; str = 0.0f;
            }
            { static int pe_was_ = 0; if (pe_was_ && !pe_edit) pan_save(cur_map); pe_was_ = pe_edit; }
            if (g_npan > 0) { const Panel *P = &g_pan[g_pan_sel]; snprintf(g_pe_txt, sizeof g_pe_txt, g_pe_mode == 3 ? "PANEL %d/%d  TEXTURE  %s  UP NEXT  O PREVIOUS" : "PANEL %d/%d  %s  W %.1f H %.1f  Z %.1f", g_pan_sel + 1, g_npan, g_pe_mode == 3 ? ((P->tex >= 0 && P->tex < (int)nTex && texNm) ? texNm[P->tex] : "BLACK") : MN_[g_pe_mode], P->w, P->h, P->z); }
            else snprintf(g_pe_txt, sizeof g_pe_txt, "NO PANELS  TRIANGLE ADDS ONE  SQUARE: %s", MN_[g_pe_mode]);
        } else g_pe_txt[0] = 0;
        if (g_te_on && !flying) g_te_on = 0;
        if (g_te_on && flying && !g_inv_open) {      // texture_editor: TRIANGLE picks the piece in the middle of the screen, D-pad left / right flicks its texture, SQUARE: this piece / every piece of the same model, D-pad down puts it back
            if (!g_te_nl) ts_list_build();
            int chord_ = (pad.buttons & SCE_CTRL_LTRIGGER) && (pad.buttons & SCE_CTRL_RTRIGGER);      // map_delete: hold L1 + R1 (the camera does not move), then CROSS = delete the picked piece, TRIANGLE = delete every piece of that object
            if ((pressed & SCE_CTRL_TRIANGLE) && !chord_) { int pi_, pp_; if (ts_pick(fly_x, fly_y, fly_z, fx, fy, fz, &pi_, &pp_)) { g_te_inst = pi_; g_te_part = pp_; { char t_[120]; const Part *pq_ = &draws[insts[pi_].draw].parts[pp_]; snprintf(t_, sizeof t_, "tex pick: piece %d part %d tex %d at %.1f %.1f %.1f", pi_, pp_, (int)pq_->tex, insts[pi_].m[12], insts[pi_].m[13], insts[pi_].m[14]); maplog("%s%s", t_, ""); } } else { g_te_inst = g_te_part = -1; say("NOTHING THERE"); } }
            if (pressed & SCE_CTRL_SQUARE) g_te_scope ^= 1;
            if (g_te_inst >= 0) { if (pressed & SCE_CTRL_RIGHT) ts_flick(1); if (pressed & SCE_CTRL_LEFT) ts_flick(-1); if (pressed & SCE_CTRL_DOWN) ts_reset(); if (pressed & SCE_CTRL_UP) ts_copy(); if (pressed & SCE_CTRL_CIRCLE) ts_paste();
                if (chord_ && (pressed & (SCE_CTRL_CROSS | SCE_CTRL_TRIANGLE)) && g_te_inst < (int)nInst) {      // map_delete: CROSS deletes the picked piece, TRIANGLE every piece of that object (SQUARE scope: all objects of the same model); DOWN puts it back
                    const Drawable *dd_ = &draws[insts[g_te_inst].draw]; int all_ = (pressed & SCE_CTRL_TRIANGLE) != 0, key_ = g_te_scope ? -(int)insts[g_te_inst].draw - 1 : g_te_inst;
                    for (int p_ = 0; p_ < (int)dd_->nparts; p_++) if (all_ || p_ == g_te_part) { ts_set(key_, p_, DEL_TEX); if (g_te_scope) ts_del(g_te_inst, p_); }
                    g_te_dirty = 1; g_te_t = 0.45f; { char t_[100]; snprintf(t_, sizeof t_, "map delete: piece %d (%s%s)", g_te_inst, all_ ? "object" : "part", g_te_scope ? ", every copy" : ""); maplog("%s%s", t_, ""); } say("DELETED"); } }
            if (g_te_dirty) { g_te_t -= dt; if (g_te_t <= 0.0f) { g_te_dirty = 0; ts_save(cur_map); batch_free(); ts_gc(); } }      // the level is baked again a moment after the last change
            if (g_te_inst >= 0 && g_te_inst < (int)nInst) { const Drawable *d_ = &draws[insts[g_te_inst].draw]; int cur_ = (g_te_part >= 0 && g_te_part < d_->nparts) ? part_tex((uint32_t)g_te_inst, (uint16_t)g_te_part, &d_->parts[g_te_part]) : -1, at_ = 0; for (int k_ = 0; k_ < g_te_nl; k_++) { int e_ = g_te_list[k_]; if ((e_ >= 0 && e_ == cur_) || (e_ < 0 && g_cat && cur_ >= 0 && g_cat[-e_ - 1].tex == cur_)) at_ = k_ + 1; }
                snprintf(g_te_txt, sizeof g_te_txt, "TEXTURE %d OF %d  %s  %s  PIECE %d  AT %.1f %.1f %.1f\nTRI PICK  < > FLICK  UP COPY  O PASTE  SQ SCOPE  DOWN UNDO  L1+R1 + X/TRI DELETE", at_, g_te_nl, g_te_scope ? "ALL OF THIS MODEL" : "THIS PIECE", cur_ == DEL_TEX ? "DELETED" : (cur_ >= 0 && cur_ < (int)nTex && texNm) ? texNm[cur_] : "NO TEXTURE", g_te_inst, insts[g_te_inst].m[12], insts[g_te_inst].m[13], insts[g_te_inst].m[14]); }
            else snprintf(g_te_txt, sizeof g_te_txt, "TEXTURE EDITOR  AIM AND PRESS TRIANGLE TO PICK  SQUARE: %s", g_te_scope ? "ALL OF THIS MODEL" : "THIS PIECE");
        } else g_te_txt[0] = 0;
        if ((g_oe_on || g_ep_on) && !flying) { g_oe_on = g_ep_on = 0; if (g_oe_sel >= 0) { int k_ = oe_find(g_oe_sel); if (k_ >= 0) { oe_commit(k_, 1); oe_save(cur_map); } g_oe_sel = -1; batch_free(); } }
        g_oe_txt[0] = 0;
        if (g_oe_on && flying && !g_inv_open) {      /* obj_editor: TRIANGLE picks the object in the middle of the screen; hold CIRCLE + stick to move it (L1 / R1 down / up), SQUARE: move / turn */
            int chord_ = (pad.buttons & SCE_CTRL_LTRIGGER) && (pad.buttons & SCE_CTRL_RTRIGGER);
            float hl_ = sqrtf(fx * fx + fy * fy); if (hl_ < 1e-3f) hl_ = 1.0f;
            int sk_ = g_oe_sel >= 0 ? oe_find(g_oe_sel) : -1;
            if ((pressed & SCE_CTRL_TRIANGLE) && !chord_) { int pi_, pp_;
                if (!ts_pick(fly_x, fly_y, fly_z, fx, fy, fz, &pi_, &pp_)) say("NOTHING THERE");
                else if (pi_ != g_oe_sel && instDyn && instDyn[pi_] == 1) say("THAT ONE MOVES BY ITSELF (DOOR / LIFT): NOT EDITABLE");
                else if (pi_ != g_oe_sel) { if (sk_ >= 0) { oe_commit(sk_, 1); oe_save(cur_map); } int k_ = oe_find(pi_); if (k_ < 0) k_ = oe_entry(pi_);
                    if (k_ < 0) say("TOO MANY EDITED OBJECTS"); else { g_oe_sel = pi_; sk_ = k_; batch_free(); { char t_[100]; snprintf(t_, sizeof t_, "objedit: picked piece %d at %.2f %.2f %.2f", pi_, g_oe[k_].p[0], g_oe[k_].p[1], g_oe[k_].p[2]); maplog("%s%s", t_, ""); } } } }
            if (pressed & SCE_CTRL_SQUARE) g_oe_mode ^= 1;
            if (sk_ >= 0) { ObjEd *e_ = &g_oe[sk_];
                if (pad.buttons & SCE_CTRL_CIRCLE) {      /* move / turn (only drawn while held; its collision follows when you let go) */
                    pe_edit = 1; float sp_ = ((pad.buttons & SCE_CTRL_CROSS) ? 4.0f : 1.0f) * dt, p_[3] = { e_->p[0], e_->p[1], e_->p[2] }, yw_ = e_->yaw;
                    if (g_oe_mode == 0) { p_[0] += (fx / hl_ * fwd + rx * str) * sp_ * 1.5f; p_[1] += (fy / hl_ * fwd + ry * str) * sp_ * 1.5f; p_[2] += (((pad.buttons & SCE_CTRL_RTRIGGER) ? 1.0f : 0.0f) - ((pad.buttons & SCE_CTRL_LTRIGGER) ? 1.0f : 0.0f)) * sp_; }
                    else yw_ -= str * sp_ * 1.2f;
                    oe_set(sk_, p_, yw_); fwd = 0.0f; str = 0.0f;
                }
                if (pressed & SCE_CTRL_UP) { oe_drop(sk_); oe_save(cur_map); say("SET ON THE FLOOR"); }
                if (pressed & SCE_CTRL_RIGHT) {      /* a copy beside it, set on the floor and picked */
                    const Drawable *d_ = &draws[insts[e_->inst].draw]; float w_ = d_->br * 1.6f + 0.3f; if (w_ > 6.0f) w_ = 6.0f;
                    float p_[3] = { e_->p[0] + rx * w_, e_->p[1] + ry * w_, e_->p[2] }; oe_commit(sk_, 1);
                    int j_ = oe_copy((uint32_t)e_->src < g_ninst0 ? e_->src : e_->inst, p_, e_->yaw, 1);
                    if (j_ < 0) say("NO ROOM FOR MORE COPIES"); else { int k_ = oe_find(j_); g_oe_sel = j_; if (k_ >= 0) oe_drop(k_); oe_save(cur_map); batch_free(); say("COPIED"); } }
                if (pressed & SCE_CTRL_LEFT) { oe_commit(sk_, 1); oe_save(cur_map); g_oe_sel = -1; batch_free(); say("DONE"); }
                else if (pressed & SCE_CTRL_DOWN) {      /* back to how the map had it (a copy: taken away) */
                    if (e_->k == 'C') { oe_delete(e_->inst); g_oe_sel = -1; say("COPY TAKEN AWAY"); }
                    else { float o_[3] = { e_->o[0], e_->o[1], e_->o[2] }; oe_set(sk_, o_, 0.0f); oe_commit(sk_, 1); say("PUT BACK"); }
                    oe_save(cur_map); batch_free(); }
                else if (chord_ && (pressed & SCE_CTRL_CROSS)) { oe_delete(e_->inst); oe_col_rebuild(); g_oe_sel = -1; oe_save(cur_map); batch_free(); say("DELETED  (DOWN WITH NOTHING PICKED BRINGS IT BACK)"); }
            } else if ((pressed & SCE_CTRL_DOWN) && g_oe_lastdel >= 0 && g_oe_lastdel < g_noe && g_oe[g_oe_lastdel].k == 'D') { oe_undelete(g_oe_lastdel); g_oe_lastdel = -1; oe_save(cur_map); batch_free(); say("BROUGHT BACK"); }
            { static int oe_was_ = 0; if (oe_was_ && !pe_edit && sk_ >= 0 && sk_ < g_noe) { oe_commit(sk_, 1); oe_save(cur_map); } oe_was_ = pe_edit; }
            if (g_oe_sel >= 0 && (sk_ = oe_find(g_oe_sel)) >= 0) { const ObjEd *e_ = &g_oe[sk_]; glow_add_c(e_->p[0], e_->p[1], e_->p[2] + 0.6f, 0.9f, 1);
                snprintf(g_oe_txt, sizeof g_oe_txt, "OBJECT %d%s  %s  AT %.1f %.1f %.1f  TURN %d\nHOLD O + STICK %s  SQ MOVE/TURN  UP FLOOR  RIGHT COPY  DOWN PUT BACK  LEFT DONE  L1+R1+X DELETE", e_->inst, e_->k == 'C' ? " (COPY)" : "", g_oe_mode ? "TURN" : "MOVE", e_->p[0], e_->p[1], e_->p[2], (int)lroundf(e_->yaw * 57.2958f), g_oe_mode ? "TURNS IT" : "MOVES IT  L1 / R1 DOWN / UP"); }
            else snprintf(g_oe_txt, sizeof g_oe_txt, "OBJECT EDITOR  AIM AT AN OBJECT AND PRESS TRIANGLE%s", g_oe_lastdel >= 0 ? "\nDOWN BRINGS BACK THE LAST ONE DELETED" : "");
        }
        if (g_ep_on && flying && !g_inv_open) {      /* enemy_placer: TRIANGLE puts a creature where you aim; D-pad left / right picks the kind; SQUARE picks the next placed one; hold CIRCLE + stick to move it, L1 / R1 to turn it; DOWN removes it */
            float hl_ = sqrtf(fx * fx + fy * fy); if (hl_ < 1e-3f) hl_ = 1.0f; int chg_ = 0;
            if (pressed & SCE_CTRL_RIGHT) g_ep_kind = (g_ep_kind + 1) % EP_NK;
            if (pressed & SCE_CTRL_LEFT) g_ep_kind = (g_ep_kind + EP_NK - 1) % EP_NK;
            if ((pressed & SCE_CTRL_TRIANGLE) && g_nep < EP_MAX) {
                float o_[3] = { fly_x, fly_y, fly_z }, d_[3] = { fx, fy, fz }, t_ = 0.0f, gz_ = 0.0f, px_, py_, pz_;
                if (cw_raycast(&world, o_, d_, 40.0f, &t_)) { px_ = fly_x + fx * t_ - fx / hl_ * 0.4f; py_ = fly_y + fy * t_ - fy / hl_ * 0.4f; pz_ = fly_z + fz * t_ + 0.5f; }
                else { px_ = fly_x + fx / hl_ * 4.0f; py_ = fly_y + fy / hl_ * 4.0f; pz_ = fly_z; }
                if (!cw_floor(&world, px_, py_, pz_ + 0.5f, &gz_)) say("NO FLOOR THERE");
                else { EnPl *e_ = &g_ep[g_nep]; e_->type = EP_CODE[g_ep_kind]; e_->x = px_; e_->y = py_; e_->z = gz_; e_->yaw = atan2f(fly_y - py_, fly_x - px_); g_ep_sel = g_nep++; chg_ = 1; say("PLACED"); }
            }
            if ((pressed & SCE_CTRL_SQUARE) && g_nep > 0) g_ep_sel = (g_ep_sel + 1) % g_nep;
            if (g_ep_sel >= g_nep) g_ep_sel = g_nep - 1;
            if (g_ep_sel >= 0) { EnPl *e_ = &g_ep[g_ep_sel];
                if (pad.buttons & SCE_CTRL_CIRCLE) {
                    pe_edit = 1; float sp_ = ((pad.buttons & SCE_CTRL_CROSS) ? 6.0f : 2.0f) * dt, gz_;
                    float nx_ = e_->x + (fx / hl_ * fwd + rx * str) * sp_, ny_ = e_->y + (fy / hl_ * fwd + ry * str) * sp_;
                    if (cw_floor(&world, nx_, ny_, e_->z + 1.2f, &gz_) && fabsf(gz_ - e_->z) < 1.5f) { e_->x = nx_; e_->y = ny_; e_->z = gz_; }
                    e_->yaw += (((pad.buttons & SCE_CTRL_LTRIGGER) ? 1.0f : 0.0f) - ((pad.buttons & SCE_CTRL_RTRIGGER) ? 1.0f : 0.0f)) * 2.0f * dt; fwd = 0.0f; str = 0.0f;
                }
                if (pressed & SCE_CTRL_DOWN) { for (int i = g_ep_sel; i + 1 < g_nep; i++) g_ep[i] = g_ep[i + 1]; g_nep--; if (g_ep_sel >= g_nep) g_ep_sel = g_nep - 1; chg_ = 1; say("REMOVED"); }
            }
            { static int ep_was_ = 0; if (ep_was_ && !pe_edit) chg_ = 1; ep_was_ = pe_edit; }
            if (pressed & SCE_CTRL_UP) chg_ = 1;
            if (chg_) { ep_save(); setup_enemies(); }      /* they stand there straight away */
            for (int i = 0; i < g_nep; i++) glow_add_c(g_ep[i].x, g_ep[i].y, g_ep[i].z + (i == g_ep_sel ? 2.4f : 0.3f), i == g_ep_sel ? 1.0f : 0.5f, 1);
            if (g_ep_sel >= 0) { const EnPl *e_ = &g_ep[g_ep_sel]; snprintf(g_oe_txt, sizeof g_oe_txt, "CREATURE %d/%d  %s  AT %.1f %.1f %.1f  NEXT: %s\nTRI PLACE  < > KIND  SQ NEXT ONE  HOLD O + STICK MOVE  O + L1/R1 TURN  DOWN REMOVE  UP RESPAWN", g_ep_sel + 1, g_nep, ep_name(e_->type), e_->x, e_->y, e_->z, EP_NAME[g_ep_kind]); }
            else snprintf(g_oe_txt, sizeof g_oe_txt, "ENEMY PLACER  %s%s\nAIM AT THE FLOOR AND PRESS TRIANGLE   < > CHANGES THE KIND", EP_NAME[g_ep_kind], en_have[EP_CODE[g_ep_kind] == 3 ? 0 : EP_CODE[g_ep_kind]] ? "" : "  (NOT LOADED)");
        }
        if (flying) {
            float speed = (pad.buttons & SCE_CTRL_CROSS) ? 12.0f : 4.0f;
            fly_x += (fx * fwd + rx * str) * speed * dt;
            fly_y += (fy * fwd + ry * str) * speed * dt;
            fly_z += fz * fwd * speed * dt;
            if (!pe_edit && (pad.buttons & SCE_CTRL_RTRIGGER)) fly_z += speed * dt;
            if (!pe_edit && (pad.buttons & SCE_CTRL_LTRIGGER)) fly_z -= speed * dt;
            ex = fly_x; ey = fly_y; ez = fly_z;
        } else {
            float hx = cosf(yaw), hy = sinf(yaw);               // horizontal forward (camera)
            float mx = (hx * fwd + rx * str), my = (hy * fwd + ry * str);
            float ml = sqrtf(mx*mx + my*my);
            if (ml > 1.0f) { mx /= ml; my /= ml; ml = 1.0f; }
            int moving = ml > 0.25f;
            if (!moving) { mx = 0.0f; my = 0.0f; }
            int strafe = hunter_ok && (locked || g_aim);                                  // locked on: face the target, strafe / dodge sideways
            if (chg_t >= 0.0f && circ_tap) chg_t = -1.0f;
            int busy = flame_on || chg_t >= 0.0f || attack_t >= 0.0f || dodge_t >= 0.0f || hurt_t >= 0.0f || heal_t >= 0.0f || gun_t >= 0.0f || visc_t >= 0.0f || pstag_t >= 0.0f || ix_t >= 0.0f || lad_i >= 0;
            int sprinting = moving && !strafe && !busy && a_sprint >= 0 && (pad.buttons & SCE_CTRL_CIRCLE) && circ_hold >= 0.6f && stam > 0.5f;
            float speed = sprinting ? SPRINT_SPEED : (ml < 0.7f && a_walk >= 0 ? WALK_SPEED : RUN_SPEED);
            if (!hunter_ok) speed = (pad.buttons & SCE_CTRL_CROSS) ? 6.0f : 3.0f;
            { float nz_ = 0.0f; g_sneak = 0;      /* enemy_hearing: creeping is nearly silent, running carries, sprinting carries far; swings, shots and rolls are loud */
              if (moving && hunter_ok) { if (sprinting) nz_ = 14.0f; else if (ml < 0.7f && a_walk >= 0) { nz_ = 2.5f; g_sneak = 1; } else nz_ = 8.0f; }
              if (attack_t >= 0.0f) nz_ = fmaxf(nz_, 10.0f); if (gun_t >= 0.0f) nz_ = fmaxf(nz_, 22.0f); if (dodge_t >= 0.0f) nz_ = fmaxf(nz_, 6.0f);
              g_noise = nz_; }
            // stick direction relative to the Hunter's facing: lf = forward, lr = right
            float lf = mx * cosf(face) + my * sinf(face), lr = -mx * sinf(face) + my * cosf(face);

            // --- attack (R1): cleaver swing with its forward lunge; costs stamina; dodge can cancel it late
            // --- visceral attack: R1 close to a staggered enemy
            if (hunter_ok && en_ok && (pressed & SCE_CTRL_RTRIGGER) && a_visc >= 0 && !busy && xform_t < 0.0f) {
                int vi = -1; float bd = 1e9f;
                for (int i = 0; i < NUM_ENEMIES; i++) {
                    const Enemy *e = &ENS[i]; if ((e->type != 0 && e->type != 4 && e->type != 5 && !(e->type >= 8 && e->type <= 10)) || e->state != E_HURT || !e->stagger || e->visc_used) continue;
                    float ex = e->p.x - pl.x, ey = e->p.y - pl.y, d = sqrtf(ex * ex + ey * ey);
                    if (d < VISC_RANGE && d < bd && fabsf(wrap_pi(atan2f(ey, ex) - face)) < 1.3f) { bd = d; vi = i; }
                }
                if (vi >= 0) {
                    visc_idx = vi; visc_t = 0.0f; visc_done = 0; attack_t = -1.0f;
                    visc_dur = H.anim[a_visc].nf / H.anim[a_visc].fps / VISC_SPEED;
                    float ex = ENS[vi].p.x - pl.x, ey = ENS[vi].p.y - pl.y, ang = atan2f(ey, ex);
                    face = ang;
                    {   // line the blade up: find the moment the blade reaches furthest forward in the middle of the animation, and stand where it lands on him then
                        float len_a = H.anim[a_visc].nf / H.anim[a_visc].fps, bx = 1.1f, by = 0.0f, bestx = -1e9f; visc_hf = 0.5f;
                        for (int s_ = 0; s_ <= 30; s_++) {
                            float f_ = 0.35f + 0.30f * s_ / 30.0f, A_[3], B_[3];
                            hunter_sample(a_visc, len_a * f_, H.pose); char_blade(&HUNT, 0.0f, 0.0f, 0.0f, 0.0f, A_, B_);
                            float mxb = (A_[0] + B_[0]) * 0.5f, myb = (A_[1] + B_[1]) * 0.5f;
                            if (mxb > bestx) { bestx = mxb; bx = mxb; by = myb; visc_hf = f_; }
                        }
                        // stand in front of him, at the blade's reach, and turn just enough that the blade (which sits a little off the body's centre line) points at him
                        float bl_ = sqrtf(bx * bx + by * by), sd_ = bl_ < 0.55f ? 0.55f : (bl_ > 1.6f ? 1.6f : bl_);
                        float beta_ = bl_ > 1e-3f && bx > 0.0f ? atan2f(by, bx) : 0.0f;
                        if (beta_ > 0.9f) beta_ = 0.9f; if (beta_ < -0.9f) beta_ = -0.9f;
                        face = ang - beta_;
                        float ox_ = cosf(ang) * sd_, oy_ = sinf(ang) * sd_;
                        visc_tx = ENS[vi].p.x - ox_; visc_ty = ENS[vi].p.y - oy_;
                    }
                    a_prev = a_cur; t_prev = t_cur; a_cur = a_visc; t_cur = 0.0f; blend = 1.0f; blend_len = 0.12f;
                    busy = 1;
                }
            }
            // --- flamesprayer: hold L1 to spray; one bullet when it starts, then one every 0.6 s
            if (flame_on && (!(pad.buttons & SCE_CTRL_LTRIGGER) || wpn_l() != 8 || attack_t >= 0.0f || dodge_t >= 0.0f || hurt_t >= 0.0f || heal_t >= 0.0f || visc_t >= 0.0f || pstag_t >= 0.0f || ix_t >= 0.0f || lad_i >= 0 || g_hide_wpn || !hunter_ok)) { flame_on = 0; snd_play(S_HOLSTER, 0.7f); }
            if (hunter_ok && wpn_l() == 9 && g_trch_anim >= 0 && (pressed & SCE_CTRL_LTRIGGER) && !busy && attack_t < 0.0f && xform_t < 0.0f && !g_hide_wpn && !(w2h_open_) && stam >= COST_ATTACK) {      /* torch_swing: L1 with the torch: a slow swing of the flame (70 % of a cleaver blow, from the torch hand), that drives beasts back */
                atk_anim = g_trch_anim; atk_rev = 0; attack_dur = H.anim[atk_anim].nf / H.anim[atk_anim].fps / 0.8f; atk_mult = 0.7f / (wpn_rmult() > 0.01f ? wpn_rmult() : 1.0f);
                snd_play(S_SWING, 0.8f); attack_t = 0.0f; g_pl_atk_go++; swing_hit = 0; stam -= COST_ATTACK; stam_delay = STAM_DELAY; atk_vx = atk_vy = 0.0f; busy = 1; if (locked) face = lock_ang; a_prev = a_cur; t_prev = t_cur; a_cur = atk_anim; t_cur = 0.0f; blend = 1.0f; blend_len = 0.10f;
            }
            if (!flame_on && hunter_ok && wpn_l() == 8 && (pressed & SCE_CTRL_LTRIGGER) && !busy && xform_t < 0.0f && !(w2h_open_)) {
                if (bullets + g_bxtra >= 1) { flame_on = 1; flame_clk = 0.0f; flame_hit_t = 0.0f; BUL_SPEND(1); snd_play(g_snd_nv[S_W_FLAME_START] ? S_W_FLAME_START : S_GUN_DRAW, 0.8f); busy = 1; if (locked) face = lock_ang; }
                else snd_play(S_GUN_EMPTY, 0.9f);
            }
            if (flame_on) {
                sprinting = 0; if (moving) speed = WALK_SPEED; turn_to(&face, locked ? lock_ang : yaw, 10.0f * dt);          // he can walk while spraying (slowly), always facing where the camera / target is
                flame_clk += dt; while (flame_clk >= 0.6f) { flame_clk -= 0.6f; if (bullets + g_bxtra > 0) BUL_SPEND(1); }
                if (bullets + g_bxtra <= 0) { bullets = 0; flame_on = 0; snd_play(S_GUN_EMPTY, 0.9f); }
                else {
                    flame_hit_t -= dt; if (flame_hit_t <= 0.0f) { flame_hit_t += 0.15f; if (flame_burn(&pl, face, GUN_DMG * wpn_lmult() * 0.22f)) last_hit = 0; CUR = &HUNT; ECUR = &ENS[0]; }
                    float mz[3]; if (flame_muzzle(&HUNT, pl.x, pl.y, pl.z, face, mz)) for (int k = 0; k < 2; k++) if (frand() < 24.0f * dt) flame_jet(mz[0], mz[1], mz[2], face);
                }
            }
            // --- pistol (rear touch pad, left half): costs a bullet; a shot into the start of an enemy's attack staggers it
            if (hunter_ok && gun_press && a_shoot >= 0 && !busy && xform_t < 0.0f && bullets + g_bxtra < wpn_lcost()) snd_play(S_GUN_EMPTY, 0.9f);       // out of bullets: the dry click
            if (hunter_ok && en_ok && gun_press && a_shoot >= 0 && !busy && xform_t < 0.0f && bullets + g_bxtra >= wpn_lcost()) {
                float len = H.anim[a_shoot].nf / H.anim[a_shoot].fps;
                snd_play(S_GUN_DRAW, 0.8f); if (wpn_l() == 6 || wpn_l() == 7) snd_play(S_W_SHOT_LOAD, 0.8f);
                gun_t = 0.0f; g_pl_shot_go = 1; gun_fired = 0; since_gun = 0.0f; gun_dur = len * GUN_END / GUN_SPEED; gun_fire_t = len * GUN_FIRE_AT / GUN_SPEED; attack_t = -1.0f;
                if (locked) face = lock_ang; else if (g_aim) face = yaw;      // at the lock-on target; free aim: where the camera points; otherwise he fires the way he's already facing
                a_prev = a_cur; t_prev = t_cur; a_cur = a_shoot; t_cur = 0.0f; blend = 1.0f; blend_len = 0.08f;
                busy = 1;
            }
            // --- the axe's spin: hold R1 while it is extended (two-handed halberd form) for a double 360 degree sweep
            if (w2h_open_ && (pad.buttons & SCE_CTRL_RTRIGGER)) { if (!spin_latch) spin_hold += dt; } else { spin_hold = 0.0f; spin_latch = 0; }
            if (hunter_ok && spin_hold > 0.45f && !spin_on && !spin_latch && xform_t < 0.0f && dodge_t < 0.0f && hurt_t < 0.0f && heal_t < 0.0f && visc_t < 0.0f && gun_t < 0.0f && a_attack_open >= 0 && stam >= COST_ATTACK_OPEN * 1.5f) {
                atk_mult = 1.0f; spin_latch = 1; spin_hold = 0.0f; spin_on = 1; spin_left = a_2hspin >= 0 ? 0 : 1; memset(spin_hit, 0, sizeof spin_hit); spin_seg = 0;
                atk_anim = a_2hspin >= 0 ? a_2hspin : a_attack_open; atk_rev = 0; attack_dur = H.anim[atk_anim].nf / H.anim[atk_anim].fps / (a_2hspin >= 0 ? 1.0f : OPEN_SPEED * 1.1f);
                if (a_2hspin >= 0) spin_left = -1;
                snd_play(wsl(S_SWING_HEAVY, cl_open), 1.0f); attack_t = 0.0f; swing_hit = 1; stam -= COST_ATTACK_OPEN * 1.5f * wpn_stam(); stam_delay = STAM_DELAY; atk_vx = atk_vy = 0.0f;
                a_prev = a_cur; t_prev = t_cur; a_cur = atk_anim; t_cur = 0.0f; blend = 1.0f; blend_len = 0.10f; busy = 1;
            }
            // --- charged attack: hold R1 (axe in both hands: the spin takes over) to wind up, let go to strike
            {
                int hw_ = (wpn_r() < 0) ? 3 : (wpn_r() == 15 ? 1 : wpn_r()), hf_ = (cl_open && !wr_axe_) ? 1 : 0, hv = -1;
                for (int q = 0; q < N_HVY; q++) if (HVY[q].w == hw_ && HVY[q].open == hf_ && hv_atk[q] >= 0) { hv = q; break; }
                int r1_ = (pad.buttons & SCE_CTRL_RTRIGGER) != 0;
                if (r1_ && chg_t < 0.0f && !chg_latch && hv >= 0 && !(w2h_open_)) chg_hold += dt; else if (!r1_) { chg_hold = 0.0f; chg_latch = 0; }
                if (hunter_ok && chg_t < 0.0f && hv >= 0 && chg_hold > 0.22f && !chg_latch && xform_t < 0.0f && dodge_t < 0.0f && hurt_t < 0.0f && heal_t < 0.0f && visc_t < 0.0f && gun_t < 0.0f && !flame_on && stam >= COST_ATTACK * 1.5f) {
                    chg_latch = 1; chg_hold = 0.0f; chg_i = hv; chg_t = 0.0f; attack_t = -1.0f; spin_on = 0; busy = 1;
                    if (hv_chg[hv] >= 0 && !g_lay_ok) { a_prev = a_cur; t_prev = t_cur; a_cur = hv_chg[hv]; t_cur = 0.0f; blend = 1.0f; blend_len = 0.12f; }
                }
                if (chg_t >= 0.0f && (!r1_ || chg_t > 1.2f) && chg_i >= 0) {                      // released (or fully wound): strike
                    int a_ = hv_atk[chg_i]; float full = chg_t > 0.5f ? 1.0f : 0.6f; chg_t = -1.0f;
                    if (a_ >= 0 && stam >= COST_ATTACK) {
                        atk_anim = a_; atk_rev = 0; attack_dur = H.anim[a_].nf / H.anim[a_].fps / 1.1f; atk_mult = 1.0f + (HVY[chg_i].dmg - 1.0f) * full;
                        snd_play(wsl(S_SWING_HEAVY, cl_open), 1.0f); attack_t = 0.0f; swing_hit = 0; stam -= COST_ATTACK * 1.5f * wpn_stam(); stam_delay = STAM_DELAY;
                        float tx = H.anim[a_].tx, ty = H.anim[a_].ty; if (tx * tx + ty * ty < 0.01f) { tx = ATTACK_LUNGE * 1.4f; ty = 0.0f; }
                        atk_vx = (cosf(face) * tx - sinf(face) * ty) / attack_dur; atk_vy = (sinf(face) * tx + cosf(face) * ty) / attack_dur;
                        a_prev = a_cur; t_prev = t_cur; a_cur = a_; t_cur = 0.0f; blend = 1.0f; blend_len = 0.10f; busy = 1;
                    }
                }
            }
            int chain_ok = attack_t >= 0.0f && attack_t > attack_dur * (cl_open ? OPEN_CHAIN * (wpn_r() == 14 ? 0.92f : 1.0f) : ((wpn_r() < 0 || wpn_r() == 3) ? 0.45f : 0.7f)) && dodge_t < 0.0f && hurt_t < 0.0f && heal_t < 0.0f;     // spam R1: the next swing starts in the tail of this one
            int r1_atk_;      // r1_tap: a weapon that can charge swings on a short tap's release, so holding R1 to charge never does a quick swing first
            { static float r1_held_ = 0.0f; int r1_dn_ = (pad.buttons & SCE_CTRL_RTRIGGER) != 0; if (r1_dn_) r1_held_ += dt;
              int hw2_ = (wpn_r() < 0) ? 3 : (wpn_r() == 15 ? 1 : wpn_r()), hf2_ = (cl_open && !wr_axe_) ? 1 : 0, ca_ = (w2h_open_ && a_attack_open >= 0) ? 1 : 0;
              for (int q = 0; q < N_HVY; q++) if (HVY[q].w == hw2_ && HVY[q].open == hf2_ && hv_atk[q] >= 0) { ca_ = 1; break; }
              if (ca_) r1_atk_ = ((rel_ & SCE_CTRL_RTRIGGER) != 0) && r1_held_ <= ((w2h_open_) ? 0.45f : 0.22f) && chg_t < 0.0f && !chg_latch && !spin_on; else r1_atk_ = (pressed & SCE_CTRL_RTRIGGER) != 0;
              if (!r1_dn_) r1_held_ = 0.0f; }
            if (hunter_ok && r1_atk_ && (!busy || chain_ok) && xform_t < 0.0f && stam >= (cl_open ? COST_ATTACK_OPEN : COST_ATTACK) && ((cl_open && a_attack_open >= 0) || a_attack >= 0)) {
                atk_mult = 1.0f; atk_anim = (cl_open && a_attack_open >= 0) ? a_attack_open : a_attack;
                atk_rev = (attack_t >= 0.0f || since_atk < 0.45f) ? !atk_rev : 0;     // chained taps: every second swing plays backwards
                if (wpn_r() == 15 && cl_open) { g_ml_chain = (attack_t >= 0.0f || since_atk < 0.6f) ? g_ml_chain + 1 : 1; g_ml_fire = (g_ml_chain % 3) == 0; }      /* moonlight_sword: the third swing of a two-handed chain throws the wave */
                if (w2h_open_ && wpn_r() == 15 && n_mlatk > 0) { if (g_ml_swp && a_mlswp >= 0 && (attack_t >= 0.0f || since_atk < 1.5f)) { atk_anim = a_mlswp; atk_rev = 1; g_ml_swp = 0; } else { atk_anim = a_mlatk[i_mlatk++ % n_mlatk]; atk_rev = 0; g_ml_swp = (a_mlswp >= 0 && atk_anim == a_mlswp) ? 1 : 0; } }      /* moon_swipe: the horizontal swipe played forward is followed, on the next R, by the same swipe played backwards, so it cuts both ways */
                else if (w2h_open_ && n_2hatk > 0) { atk_anim = a_2hatk[i_2hatk++ % n_2hatk]; atk_rev = 0; }
                if (wpn_r() == 4 && n_bom > 0) { if (!(attack_t >= 0.0f || since_atk < 0.45f)) i_bom = 0; atk_anim = a_bom[i_bom++ % n_bom]; atk_rev = 0; }          // Blades of Mercy: right, left, right, left...
                if ((wpn_r() < 0 || wpn_r() == 3) && n_fist > 0) { atk_anim = a_fist[i_fist++ % n_fist]; atk_rev = 0; }          // nothing in the right hand: punches          // the axe in both hands: Gascoigne's two-handed swings in turn
                attack_dur = H.anim[atk_anim].nf / H.anim[atk_anim].fps / (cl_open ? OPEN_SPEED * (wpn_r() == 14 ? BB_FAST : 1.0f) : ((wpn_r() < 0 || wpn_r() == 3) ? 1.6f : 1.0f));     // the long transformed swings are sped up so spamming feels as snappy as the folded form
                snd_play(wsl(cl_open ? S_SWING_HEAVY : S_SWING, cl_open), 0.9f);
                attack_t = 0.0f; g_pl_atk_go++; swing_hit = 0; stam -= (cl_open ? COST_ATTACK_OPEN : COST_ATTACK) * wpn_stam(); stam_delay = STAM_DELAY;
                float tx = H.anim[atk_anim].tx, ty = H.anim[atk_anim].ty;
                if (tx * tx + ty * ty < 0.01f) { tx = ATTACK_LUNGE; ty = 0.0f; }
                atk_vx = (cosf(face) * tx - sinf(face) * ty) / attack_dur;
                atk_vy = (sinf(face) * tx + cosf(face) * ty) / attack_dur;
                a_prev = a_cur; t_prev = t_cur; a_cur = atk_anim; t_cur = atk_rev ? (H.anim[atk_anim].nf - 1) / H.anim[atk_anim].fps : 0.0f; blend = 1.0f; blend_len = 0.10f;
                busy = 1;
            }
            // --- blood vial (TRIANGLE): drink, the HP arrives partway through; a hit or a dodge interrupts before that (the vial is kept)
            if (g_quick_use) {      // poison_sys: D-pad up (single tap) uses the selected quick item; an antidote cures poison
                g_quick_use = 0; int ai_ = -1;
                if (hunter_ok && !busy && dead_t < 0.0f) {
                    quick_ready(); if (g_quick[g_quick_sel][0] && (ci_has(g_quick[g_quick_sel], "antidote") || ci_has(g_quick[g_quick_sel], "sedative"))) for (int i = 0; i < MAX_INV; i++) if (g_inv[i].n > 0 && !strcasecmp(g_inv[i].key, g_quick[g_quick_sel])) { ai_ = i; break; }
                    if (ai_ >= 0 && (ci_has(g_inv[ai_].key, "sedative") ? g_sed_t < 30.0f : (g_pois_t > 0.0f || g_pois_build > 0.0f))) { g_inv[ai_].n--; if (ci_has(g_inv[ai_].key, "sedative")) { g_fren = 0.0f; g_sed_t = 45.0f; say("FRENZY RESISTED FOR 45 SECONDS"); } else { g_pois_t = 0.0f; g_pois_build = 0.0f; }      // shop_meds: a sedative calms frenzy
                     heal_dur = a_heal >= 0 ? H.anim[a_heal].nf / H.anim[a_heal].fps : 1.3f; if (heal_dur > 2.5f) heal_dur = 2.5f; if (heal_dur < 0.6f) heal_dur = 0.6f; heal_t = 0.0f; heal_done = 1; heal_toni = 0; busy = 1; snd_play(S_DRINK, 1.0f); maplog("antidote used%s%s", "", ""); }
                    else if (g_quick[g_quick_sel][0] && (ci_has(g_quick[g_quick_sel], "firepaper") || ci_has(g_quick[g_quick_sel], "lightningpaper"))) {      /* fire / lightning paper: coats the right-hand weapon */
                        int pi_ = -1; for (int i = 0; i < MAX_INV; i++) if (g_inv[i].n > 0 && !strcasecmp(g_inv[i].key, g_quick[g_quick_sel])) { pi_ = i; break; }
                        int w_ = wpn_r(); int fl_ = ci_has(g_quick[g_quick_sel], "firepaper");
                        if (pi_ >= 0 && w_ >= 0 && w_ != 3 && w_ != 11 && w_ != 8 && w_ != 9) {
                            g_inv[pi_].n--; g_paper_t = PAPER_SECS; g_paper_kind = fl_ ? 1 : 2; g_paper_w = w_;
                            heal_dur = a_heal >= 0 ? H.anim[a_heal].nf / H.anim[a_heal].fps : 1.3f; if (heal_dur > 1.6f) heal_dur = 1.6f; if (heal_dur < 0.6f) heal_dur = 0.6f; heal_t = 0.0f; heal_done = 1; heal_toni = 0; busy = 1;
                            snd_play(fl_ ? S_W_FLAME_START : S_W_TONI_ACT, 1.0f); say(fl_ ? "YOUR WEAPON BURNS" : "YOUR WEAPON CRACKLES WITH LIGHTNING"); maplog("paper used%s%s", "", "");
                        } else { say(w_ == 11 ? "THE TONITRUS CANNOT TAKE IT" : "NO WEAPON TO USE IT ON"); snd_play(S_UIBAD, 0.8f); }
                    }
                    else if (g_quick[g_quick_sel][0] && ci_has(g_quick[g_quick_sel], "coldblood")) {      // coldblood: an echo consumable
                        int ci2_ = -1; for (int i = 0; i < MAX_INV; i++) if (g_inv[i].n > 0 && !strcasecmp(g_inv[i].key, g_quick[g_quick_sel])) { ci2_ = i; break; }
                        if (ci2_ >= 0) { int v_ = coldblood_echoes(g_inv[ci2_].key); g_inv[ci2_].n--; g_echoes += v_; if (g_echo_gain_t <= 0.0f) g_echo_gain = 0; g_echo_gain += v_; g_echo_gain_t = 2.5f;
                            heal_dur = a_heal >= 0 ? H.anim[a_heal].nf / H.anim[a_heal].fps : 1.3f; if (heal_dur > 1.6f) heal_dur = 1.6f; if (heal_dur < 0.6f) heal_dur = 0.6f; heal_t = 0.0f; heal_done = 1; heal_toni = 0; busy = 1;
                            snd_play(S_W_TONI_BREAK, 1.0f); snd_play(S_ECHO, 0.9f); { char t_[48]; snprintf(t_, sizeof t_, "GAINED %d BLOOD ECHOES", v_); say(t_); } maplog("coldblood used: %d echoes%s", v_ > 0 ? "" : "", ""); }
                        else snd_play(S_UIBAD, 0.8f);
                    }
                    else if (g_quick[g_quick_sel][0] && ci_has(g_quick[g_quick_sel], "huntersmark")) {      // hunters_mark: wipes your echoes and wakes you in the Hunter's Dream
                        int hm_ = -1; for (int i = 0; i < MAX_INV; i++) if (g_inv[i].n > 0 && !strcasecmp(g_inv[i].key, g_quick[g_quick_sel])) { hm_ = i; break; }
                        if (hm_ >= 0 && fade_st == 0 && strcasecmp(cur_map, "huntersdream") && file_exists_("ux0:data/bbpsx/level_huntersdream.bin")) {
                            g_inv[hm_].n--; g_echoes = 0; g_echo_gain = 0; g_echo_gain_t = 0.0f; if (!g_lamp_set) { g_lamp_set = 1; snprintf(g_lamp_map, sizeof g_lamp_map, "%s", cur_map); g_lamp_x = pl.x; g_lamp_y = pl.y; g_lamp_z = pl.z; }      // (no lantern lit yet: the mark leaves a way back, or the Dream would be a trap)
                            snprintf(pend_map, sizeof pend_map, "huntersdream"); pend_ld[0] = 0; pend_lamp = 0; fade_st = 1; g_dream_seen = 1; busy = 1;
                            say("YOU AWAKE AFRESH"); snd_play(S_W_TONI_BREAK, 1.0f); save_write(0); maplog("hunters mark used%s%s", "", ""); }
                        else if (hm_ >= 0 && fade_st == 0 && (!strcasecmp(cur_map, "huntersdream") || !strcasecmp(cur_map, "huntersworkshop"))) {      /* hm_dream: in the Dream (or the Workshop) the mark takes you back to where you wake in the Dream; nothing is used up and your echoes stay */
                            snprintf(pend_map, sizeof pend_map, "huntersdream"); pend_ld[0] = 0; pend_lamp = 0; fade_st = 1; busy = 1; snd_play(S_W_TONI_BREAK, 0.8f); maplog("hunters mark: back to the Dream's waking spot%s%s", "", ""); }
                        else snd_play(S_UIBAD, 0.8f);
                    }
                    else if (g_quick[g_quick_sel][0] && ci_has(g_quick[g_quick_sel], "blacksky")) {      // blacksky eye: reusable, costs one bullet
                        int bi_ = -1; for (int i = 0; i < MAX_INV; i++) if (g_inv[i].n > 0 && !strcasecmp(g_inv[i].key, g_quick[g_quick_sel])) { bi_ = i; break; }
                        if (g_stat[5] < 16) { say("THE BLACKSKY EYE NEEDS 16 ARCANE"); snd_play(S_UIBAD, 0.8f); }
                        else if (bi_ >= 0 && g_thr_cd <= 0.0f && !g_thr_pend && bullets + g_bxtra > 0) {
                            g_thr_kind = 3; g_thr_inv = bi_; g_thr_pend = 1;
                            if (a_throw >= 0) a_heal = a_throw; heal_dur = a_heal >= 0 ? H.anim[a_heal].nf / H.anim[a_heal].fps : 1.0f; if (heal_dur > 1.2f) heal_dur = 1.2f; if (heal_dur < 0.5f) heal_dur = 0.5f;
                            heal_t = 0.0f; heal_done = 1; heal_toni = 0; busy = 1; if (lock_idx < 0) face = atan2f(g_camfy, g_camfx);
                        } else { if (bullets + g_bxtra <= 0) say("NO QUICKSILVER BULLETS"); snd_play(S_UIBAD, 0.8f); }
                    }
                    else if (g_quick[g_quick_sel][0] && ci_has(g_quick[g_quick_sel], "music")) {      // music_box: once, on the beast Gascoigne
                        int mi_ = -1; for (int i = 0; i < MAX_INV; i++) if (g_inv[i].n > 0 && !strcasecmp(g_inv[i].key, g_quick[g_quick_sel])) { mi_ = i; break; }
                        // music_box: the tune plays anywhere, as often as you like (a new press restarts it); only the beast's freeze is once per fight (boss_musicbox decides)
                        if (mi_ >= 0) { int eff_ = boss_musicbox(); (void)eff_;
                            if (g_snd_nv[S_MUSICBOX]) { const int16_t *md_ = g_snd[S_MUSICBOX][0].d; for (int vq_ = AMB_VOICES; vq_ < NVOICE; vq_++) if (g_vo[vq_].on && g_vo[vq_].d == md_) g_vo[vq_].on = 0; snd_play_lr(S_MUSICBOX, 0.6f, 0.6f, 1.0f); }
                            else snd_play(S_LANTERN, 0.8f);
                            if (a_mbox >= 0 && heal_t < 0.0f) { a_heal = a_mbox; heal_dur = H.anim[a_mbox].nf / H.anim[a_mbox].fps; if (heal_dur > 4.0f) heal_dur = 4.0f; if (heal_dur < 0.5f) heal_dur = 0.5f; heal_t = 0.0f; heal_done = 1; heal_toni = 0; busy = 1; if (lock_idx < 0) face = atan2f(g_camfy, g_camfx); }      /* mbox_anim: the pose plays once (heal_done = 1 so it heals nothing) */
                            maplog("music box used%s%s", eff_ ? " (stagger)" : "", ""); }
                        else snd_play(S_UIBAD, 0.8f);
                    }
                    else if (g_quick[g_quick_sel][0] && (ci_has(g_quick[g_quick_sel], "pebble") || ci_has(g_quick[g_quick_sel], "molotov") || ci_has(g_quick[g_quick_sel], "knife"))) {      // throwables: D-pad up throws the selected pebble / molotov
                        int ti_ = -1; for (int i = 0; i < MAX_INV; i++) if (g_inv[i].n > 0 && !strcasecmp(g_inv[i].key, g_quick[g_quick_sel])) { ti_ = i; break; }
                        if (ti_ >= 0 && g_thr_cd <= 0.0f && !g_thr_pend) {
                            g_thr_kind = ci_has(g_quick[g_quick_sel], "molotov") ? 2 : (ci_has(g_quick[g_quick_sel], "knife") ? 5 : 1); g_thr_inv = ti_; g_thr_pend = 1;
                            if (a_throw >= 0) a_heal = a_throw; heal_dur = a_heal >= 0 ? H.anim[a_heal].nf / H.anim[a_heal].fps : 1.0f; if (heal_dur > 1.5f) heal_dur = 1.5f; if (heal_dur < 0.5f) heal_dur = 0.5f;
                            heal_t = 0.0f; heal_done = 1; heal_toni = 0; busy = 1; if (lock_idx < 0) face = atan2f(g_camfy, g_camfx);
                        } else snd_play(S_UIBAD, 0.8f);
                    }
                    else snd_play(S_UIBAD, 0.8f);
                }
            }
            if (hunter_ok && (pressed & SCE_CTRL_TRIANGLE) && !busy && vials <= 0 && dead_t < 0.0f) snd_play(S_UIBAD, 0.8f);       // no vials left: the error buzz
            if (hunter_ok && (pressed & SCE_CTRL_TRIANGLE) && !busy && vials > 0 && hp < HP_MAX) {
                heal_dur = a_heal >= 0 ? H.anim[a_heal].nf / H.anim[a_heal].fps : 1.3f;
                if (heal_dur > 2.5f) heal_dur = 2.5f; if (heal_dur < 0.6f) heal_dur = 0.6f;
                heal_t = 0.0f; heal_done = 0; heal_toni = 0; busy = 1; g_pl_heal_go = 1; snd_play(S_DRINK, 1.0f);
            }
            if (g_rl_drop || g_rl_dt > 0.0f) {      /* rom_drop: you fall from the sky with the lantern, take no harm, lie where you land and get up; then the fight is on */
                if (g_rl_drop == 1) { g_rl_dt += dt; glow_add_c(pl.x, pl.y, pl.z + 1.5f, 2.4f, 0); if (g_rl_dt > 0.0f) { g_rl_drop = 0; g_rl_dt = 3.0f; } }
                if (g_rl_drop == 1 && pl.grounded && ix_t < 0.0f && hunter_ok) { int a_ = hunter_anim_find("HunterHurt_Land"); g_rl_drop = 2; g_rl_dt = 3.0f; if (a_ >= 0) { ix_door = -2; ix_sw = -1; ix_dsw = -1; ix_col = 0; ix_t = 0.0f; ix_trav = 0; ix_anim = a_; ix_dur = H.anim[a_].nf / H.anim[a_].fps; if (ix_dur < 0.8f) ix_dur = 0.8f; if (ix_dur > 3.5f) ix_dur = 3.5f; a_prev = a_cur; t_prev = t_cur; a_cur = a_; t_cur = 0.0f; blend = 1.0f; blend_len = 0.15f; busy = 1; snd_play(S_STEP, 1.0f); g_shake = 0.3f; } else g_rl_drop = 0; }
                else if (g_rl_drop == 2 && ix_t < 0.0f) g_rl_drop = 0;      /* (the landing is the last animation: no get-up) */
                else if (g_rl_drop == 3 && ix_t < 0.0f) g_rl_drop = 0;
                if (g_rl_drop != 1 && g_rl_dt > 0.0f) g_rl_dt -= dt;
            }
            // --- interact (D-pad down): open a door, or grab a ladder
            g_prompt = 0;
            if (hunter_ok && !busy && xform_t < 0.0f && pl.grounded) {
                int di = near_door(pl.x, pl.y, pl.z), li = di >= 0 ? -1 : near_ladder(pl.x, pl.y, pl.z);
                int si = (di >= 0 || li >= 0) ? -1 : near_switch(pl.x, pl.y, pl.z);
                int ds = (di >= 0 || li >= 0 || si >= 0) ? -1 : near_devsw(pl.x, pl.y, pl.z);
                int ni = (di >= 0 || li >= 0 || si >= 0 || ds >= 0) ? -1 : near_npc(pl.x, pl.y, pl.z);
                if (ni >= 0 && ENS[ni].type == 23 && !strcasecmp(cur_map, "huntersdream") && pt_dist(pl.x, pl.y, DREAM_STONES[1][0], DREAM_STONES[1][1]) < 2.2f) ni = -1;      // tomb_msg: at the travel stone X opens only the travel list; its messenger is just there to look at
                int wi = (di >= 0 || li >= 0 || si >= 0 || ds >= 0 || ni >= 0) ? -1 : near_win(pl.x, pl.y, pl.z);      // win_npc
                int bk = (di >= 0 || li >= 0 || si >= 0 || ds >= 0 || ni >= 0 || wi >= 0) ? 0 : (!strcasecmp(cur_map, "huntersworkshop") && bench_near(pl.x, pl.y, pl.z));      // workbench
                int stk = (di >= 0 || li >= 0 || si >= 0 || ds >= 0 || ni >= 0 || wi >= 0 || bk) ? 0 : (!strcasecmp(cur_map, "huntersworkshop") && store_near_r(pl.x, pl.y, pl.z, 2.0f));      // item storage
                g_prompt = di >= 0 || li >= 0 || si >= 0 || ds >= 0 || ni >= 0 || wi >= 0 || bk || stk;
                { float nx_, ny_; if (sick2_note_pos(&nx_, &ny_)) {      /* sick2_note: a warm glow on the table; X reads its note, which opens the way to Byrgenwerth at the tombstone */
                    if (!fl_active()) glow_add_c(nx_, ny_, pl.z + 0.55f, 1.3f, 0);      /* (with the lanterns on, its lantern gives the glow) */
                    if (hypotf(nx_ - pl.x, ny_ - pl.y) < 1.7f) { g_prompt = 1;
                        if (pressed & SCE_CTRL_CROSS) { pressed &= ~SCE_CTRL_CROSS; g_dlg_cont = 0; g_dlg_n = 0; g_dlg_i = 0; g_dlg_who = -1; g_dlg_name = "A note"; memset(g_dlg_spk, 0, sizeof g_dlg_spk); g_win_x = nx_; g_win_y = ny_;
                            g_dlg[g_dlg_n++] = "You have seen things, have you not?";
                            for (int k_ = 0; k_ < g_dlg_n; k_++) g_dlg_snd[k_] = -1; g_dlg_open = 1;
                            if (!(g_story & 32)) { g_story |= 32; story_save(); say("BYRGENWERTH IS OPEN AT THE TOMBSTONE"); snd_play(S_PICKUP, 1.0f); maplog("story: the other sickroom's note is read%s%s", "", ""); } } } } }
                { float nx_, ny_; if (chapel_note_pos(&nx_, &ny_)) {      /* chapel_note: a hunter's note by the lantern; reading it opens the way to Moonside Lake */
                    if (!fl_active()) glow_add_c(nx_, ny_, pl.z + 0.25f, 0.9f, 0);      /* (with the lanterns on, its lantern on the table gives the glow) */
                    if (hypotf(nx_ - pl.x, ny_ - pl.y) < 1.7f) { g_prompt = 1;
                        if (pressed & SCE_CTRL_CROSS) { pressed &= ~SCE_CTRL_CROSS; g_dlg_cont = 0; g_dlg_n = 0; g_dlg_i = 0; g_dlg_who = -1; g_dlg_name = "A hunter's note"; memset(g_dlg_spk, 0, sizeof g_dlg_spk); g_win_x = nx_; g_win_y = ny_;
                            g_dlg[g_dlg_n++] = "To whoever carries the badge of the lost hunters,";
                            g_dlg[g_dlg_n++] = "Beyond the dream there is a lake under a white sky, and it hides what the moon is hiding.";
                            for (int k_ = 0; k_ < g_dlg_n; k_++) g_dlg_snd[k_] = -1; g_dlg_open = 1;
                            if (!(g_story & 2)) { g_story |= 2; story_save(); say("MOONSIDE LAKE IS OPEN. THE MESSENGERS SELL THE MOONLIGHT SWORD."); snd_play(S_PICKUP, 1.0f); maplog("story: the chapel note is read%s%s", "", ""); } } } } }
                if (!strcasecmp(cur_map, "huntersworkshop")) {      /* ws_note: a note that stays in the Workshop for good (never used up, no story flag): at the lit spot by the archway; ws_note.txt = "x y" moves it */
                    static float wx_ = 21.686f, wy_ = -18.582f, wz_ = 4.6f; static int wl_ = 0, rd_ = 0; if (!wl_) { wl_ = 1; FILE *wf_ = fopen("ux0:data/bbpsx/ws_note.txt", "r"); if (wf_) { float a_, b_; if (fscanf(wf_, "%f %f", &a_, &b_) == 2) { wx_ = a_; wy_ = b_; } fclose(wf_); } }
                    glow_add_c(21.6f, 18.6f, pl.z + 0.4f, 0.9f, 0);      /* (the light stays where it always was; only the note moved) */
                    if (hypotf(wx_ - pl.x, wy_ - pl.y) >= 3.0f) rd_ = 0;      /* (walking away starts the reading count again) */
                    if (hypotf(wx_ - pl.x, wy_ - pl.y) < 1.7f) { g_prompt = 1;
                        if (pressed & SCE_CTRL_CROSS) { pressed &= ~SCE_CTRL_CROSS; g_dlg_cont = 0; g_dlg_n = 0; g_dlg_i = 0; g_dlg_who = -1; g_dlg_name = "A note"; memset(g_dlg_spk, 0, sizeof g_dlg_spk); g_win_x = wx_; g_win_y = wy_;
                            rd_++; g_dlg[g_dlg_n++] = ((g_story & 4) && rd_ >= 2) ? "Return to where it all started." : "You are not the first hunter who wanted to give up.";      /* after Rom's death, reading it again straight away shows the second note (Rom's death resets with each new game plus, so every cycle starts with the single note) */
                            for (int k_ = 0; k_ < g_dlg_n; k_++) g_dlg_snd[k_] = -1; g_dlg_open = 1; snd_play(S_PICKUP, 1.0f); } } }
                if ((pressed & SCE_CTRL_CROSS) && stk) { g_store_ui = 1; g_store_sel = 0; g_lamp_i = -1; face = atan2f(g_store_pt[1] - pl.y, g_store_pt[0] - pl.x); snd_play(S_LANTERN, 0.6f); } else
                if ((pressed & SCE_CTRL_CROSS) && bk) { face = atan2f((fabsf(pl.y - BENCH_Y) < fabsf(pl.y + BENCH_Y) ? BENCH_Y : -BENCH_Y) - pl.y, BENCH_X - pl.x); g_up_ui = 2; g_up_sel = 0; g_up_who = -1; snd_play(S_LANTERN, 0.6f); } else
                if ((pressed & SCE_CTRL_CROSS) && wi >= 0) { face = atan2f(WINNPC[wi].y - pl.y, WINNPC[wi].x - pl.x); win_talk(wi); } else
                if ((pressed & SCE_CTRL_CROSS) && ni >= 0) { face = atan2f(ENS[ni].p.y - pl.y, ENS[ni].p.x - pl.x); npc_talk(ni); } else
                if ((pressed & SCE_CTRL_CROSS) && ds >= 0) {                      // pull a device switch: it opens its door
                    face = atan2f(g_lev[ds].y - pl.y, g_lev[ds].x - pl.x); lever_pull(ds);      // lever_mesh: the lever swings down
                    ix_door = -2; ix_sw = -1; ix_dsw = ds; ix_col = 0; ix_t = 0.0f; ix_trav = 0; ix_anim = a_sw; snd_play(S_SWITCH, 0.9f);
                    ix_dur = ix_anim >= 0 ? H.anim[ix_anim].nf / H.anim[ix_anim].fps : 1.2f;
                    if (ix_dur < 0.8f) ix_dur = 0.8f; if (ix_dur > 3.0f) ix_dur = 3.0f;
                    if (ix_anim >= 0) { a_prev = a_cur; t_prev = t_cur; a_cur = ix_anim; t_cur = 0.0f; blend = 1.0f; blend_len = 0.15f; }
                    busy = 1;
                } else
                if ((pressed & SCE_CTRL_CROSS) && si >= 0) {                      // pull the elevator switch
                    face = atan2f(elvs[si].sy - pl.y, elvs[si].sx - pl.x);
                    ix_door = -2; ix_sw = si; ix_dsw = -1; ix_col = 0; ix_t = 0.0f; ix_trav = 0; ix_anim = a_sw; snd_play(S_SWITCH, 0.9f);
                    ix_dur = ix_anim >= 0 ? H.anim[ix_anim].nf / H.anim[ix_anim].fps : 1.2f;
                    if (ix_dur < 0.8f) ix_dur = 0.8f; if (ix_dur > 3.0f) ix_dur = 3.0f;
                    if (ix_anim >= 0) { a_prev = a_cur; t_prev = t_cur; a_cur = ix_anim; t_cur = 0.0f; blend = 1.0f; blend_len = 0.15f; }
                    busy = 1;
                } else
                if ((pressed & SCE_CTRL_CROSS) && di >= 0 && !door_try(&doors_[di], pl.x, pl.y)) {
                    /* refused: door_try showed why (locked, wrong side ...) */
                } else
                if ((pressed & SCE_CTRL_CROSS) && di >= 0) {
                    Door *D = &doors_[di];
                    float side = (pl.x - D->cx) * D->fx + (pl.y - D->cy) * D->fy, ss = side >= 0.0f ? 1.0f : -1.0f;
                    float sx = -D->fy, sy = D->fx;                                   // along the door
                    float lat = (pl.x - D->cx) * sx + (pl.y - D->cy) * sy; if (lat > 1.0f) lat = 1.0f; if (lat < -1.0f) lat = -1.0f;
                    float dx = -ss * D->fx, dy = -ss * D->fy;                        // push direction (away from the Hunter)
                    ix_sx = D->cx + sx * lat + D->fx * ss * 0.95f; ix_sy = D->cy + sy * lat + D->fy * ss * 0.95f;
                    ix_face = atan2f(dy, dx); face = ix_face;
                    for (int k = 0; k < D->nl; k++) { DoorLeaf *l = &D->lf[k]; l->sgn = (l->ux * dy - l->uy * dx) > 0.0f ? 1.0f : -1.0f; }
                    ix_door = di; ix_col = 0; ix_t = 0.0f; D->open = 1; snd_play(D->dbl ? S_DOOR_BIG : S_DOOR, 0.9f);
                    ix_anim = D->dbl ? (a_med >= 0 ? a_med : a_door) : (a_door >= 0 ? a_door : a_med);
                    ix_dur = ix_anim >= 0 ? H.anim[ix_anim].nf / H.anim[ix_anim].fps : 1.0f;
                    if (ix_dur < 0.8f) ix_dur = 0.8f; if (ix_dur > 4.0f) ix_dur = 4.0f;
                    float tx = ix_anim >= 0 ? H.anim[ix_anim].tx : 0.0f, ty = ix_anim >= 0 ? H.anim[ix_anim].ty : 0.0f;
                    ix_trav = tx * tx + ty * ty > 0.04f;
                    ix_vx = (cosf(face) * tx - sinf(face) * ty) / ix_dur; ix_vy = (sinf(face) * tx + cosf(face) * ty) / ix_dur;
                    if (ix_anim >= 0) { a_prev = a_cur; t_prev = t_cur; a_cur = ix_anim; t_cur = 0.0f; blend = 1.0f; blend_len = 0.15f; }
                    busy = 1;
                } else if ((pressed & SCE_CTRL_CROSS) && li >= 0) {
                    Ladder *L = &lads[li];
                    float px = L->px, py = L->py;
                    if (px * px + py * py < 0.01f) { px = L->cx - pl.x; py = L->cy - pl.y; float n = sqrtf(px*px + py*py); if (n < 0.01f) { px = 1; py = 0; n = 1; } px /= n; py /= n; }
                    lad_i = li; lad_sx = L->cx - px * LAD_OFF; lad_sy = L->cy - py * LAD_OFF; lad_face = atan2f(py, px); face = lad_face;
                    float gz; int has = cw_floor(&world, lad_sx, lad_sy, pl.z + 0.2f, &gz);
                    int from_top = pl.z > L->z0 + 1.5f && (!has || pl.z - gz > 1.0f);         // standing on a ledge above the ladder: step off backwards and climb down
                    lad_top = from_top; lad_z0 = pl.z; lad_z = pl.z;
                    lad_ph = 0; lad_t = 0.0f; lad_dir = 0; lad_anim = from_top ? a_ldnst : a_lupst;
                    lad_dur = lad_anim >= 0 ? H.anim[lad_anim].nf / H.anim[lad_anim].fps : 0.6f;
                    if (lad_dur < 0.4f) lad_dur = 0.4f; if (lad_dur > 3.0f) lad_dur = 3.0f;
                    if (lad_anim >= 0) { a_prev = a_cur; t_prev = t_cur; a_cur = lad_anim; t_cur = 0.0f; blend = 1.0f; blend_len = 0.15f; }
                    attack_t = -1.0f; busy = 1;
                }
            }
            // --- hurt reaction (an enemy hit)
            int got_hit = pending_hurt; pending_hurt = 0;
            if (hunter_ok && got_hit && a_hurt >= 0 && hurt_t < 0.0f && dodge_t < 0.0f && lad_i < 0 && dead_t < 0.0f) {
                attack_t = -1.0f; chg_t = -1.0f; ix_t = -1.0f; heal_t = -1.0f; gun_t = -1.0f; if (!got_hit) { hp -= HURT_DAMAGE; rally += HURT_DAMAGE; rally_wait = RALLY_GRACE; }
                hurt_dur = H.anim[a_hurt].nf / H.anim[a_hurt].fps; hurt_t = 0.0f;
                a_prev = a_cur; t_prev = t_cur; a_cur = a_hurt; t_cur = 0.0f; blend = 1.0f; blend_len = 0.06f;
                busy = 1;
            }
            if (heal_t >= 0.0f && circ_tap) { heal_t = -1.0f; busy = dodge_t >= 0.0f || hurt_t >= 0.0f; }   // roll out of a drink
            if (gun_t >= 0.0f && circ_tap) { gun_t = -1.0f; busy = dodge_t >= 0.0f || hurt_t >= 0.0f; }
            if (attack_t >= 0.0f && circ_tap && attack_t > attack_dur * 0.6f) { attack_t = -1.0f; busy = dodge_t >= 0.0f || hurt_t >= 0.0f; }   // dodge-cancel
            // --- player_jump: only from a sprint: let go of CIRCLE and press it again quickly
            if (spr_was && !(pad.buttons & SCE_CTRL_CIRCLE)) spr_gap = 0.0f; else if (spr_gap >= 0.0f) { spr_gap += dt; if (spr_gap > 0.35f) spr_gap = -1.0f; }
            if (hunter_ok && a_jst >= 0 && (pressed & SCE_CTRL_CIRCLE) && spr_gap >= 0.0f && spr_gap < 0.35f && moving && !strafe && pl.grounded && jump_t < 0.0f && jland_t < 0.0f && !busy && dodge_t < 0.0f && hurt_t < 0.0f && attack_t < 0.0f && ix_t < 0.0f && lad_i < 0 && xform_t < 0.0f && dead_t < 0.0f && stam > 0.5f && !flying) {
                face = atan2f(my, mx); circ_eat = 1; spr_gap = -1.0f;      // player_jump: release CIRCLE while sprinting and press it again
                pl.vz = PLAYER_JUMP_V; pl.grounded = 0; jump_t = 0.0f; stam -= COST_DODGE * 0.4f; stam_delay = STAM_DELAY; snd_play(wsl(S_DODGE, 0), 0.5f);
                a_prev = a_cur; t_prev = t_cur; a_cur = a_jst; t_cur = 0.0f; blend = 1.0f; blend_len = 0.10f; busy = 1;
                { static int jl_; if (!jl_) { jl_ = 1; char t_[80]; snprintf(t_, sizeof t_, "jump: start anim %d end anim %d", a_jst, a_jen); maplog("%s%s", t_, ""); } }
            }
            spr_was = sprinting && jump_t < 0.0f;
            // --- dodge (CIRCLE). Free: roll toward the stick. Strafing: roll / quickstep by stick direction (none = back-step)
            if (hunter_ok && circ_tap && jump_t < 0.0f && jland_t < 0.0f && dodge_t < 0.0f && hurt_t < 0.0f && attack_t < 0.0f && ix_t < 0.0f && lad_i < 0 && stam > 0.5f) {
                int dir = 0;                                                   // 0 front, 1 back, 2 left, 3 right
                if (strafe) {
                    if (!moving) dir = 1;
                    else if (fabsf(lf) >= fabsf(lr)) dir = lf >= 0.0f ? 0 : 1;
                    else dir = lr > 0.0f ? 3 : 2;
                } else if (moving) face = atan2f(my, mx);
                int ad = a_dodge[dir];
                if (ad >= 0) {
                    static const float dflt[4][2] = { { DODGE_DIST, 0 }, { -2.5f, 0 }, { 0, -2.5f }, { 0, 2.5f } };
                    float tx = H.anim[ad].tx, ty = H.anim[ad].ty;
                    if (tx * tx + ty * ty < 0.04f) { tx = dflt[dir][0]; ty = dflt[dir][1]; }
                    dodge_dur = H.anim[ad].nf / H.anim[ad].fps;
                    if (dodge_dur < 0.3f) dodge_dur = 0.3f;
                    if (dodge_dur > 1.5f) dodge_dur = 1.5f;
                    dodge_vx = (cosf(face) * tx - sinf(face) * ty) / dodge_dur;
                    dodge_vy = (sinf(face) * tx + cosf(face) * ty) / dodge_dur;
                    snd_play(wsl(S_DODGE, 0), 0.8f);
                    dodge_t = 0.0f; dodge_anim = ad; stam -= COST_DODGE; stam_delay = STAM_DELAY; g_pl_roll_go = 1;
                    a_prev = a_cur; t_prev = t_cur; a_cur = ad; t_cur = 0.0f; blend = 1.0f; blend_len = 0.10f;
                    busy = 1;
                }
            }
            if (dodge_t >= 0.0f) {
                dodge_t += dt;
                speed = 1.0f; mx = dodge_vx; my = dodge_vy; ml = 1.0f;
                if (dodge_t >= dodge_dur) dodge_t = -1.0f;
            }
            if (attack_t < 0.0f) spin_on = 0;
            if (attack_t >= 0.0f) {
                attack_t += dt;
                speed = 1.0f; mx = atk_vx; my = atk_vy; ml = 1.0f;
                if (spin_on && a_2hspin < 0) face += 6.2832f / attack_dur * dt;                       // one full turn per swing, two swings
                if (attack_t >= attack_dur) {
                    if (spin_on && spin_left > 0) {                                   // the second spin
                        spin_left--; attack_t = 0.0f; swing_hit = 1; memset(spin_hit, 0, sizeof spin_hit); atk_rev = !atk_rev; snd_play(wsl(S_SWING_HEAVY, cl_open), 1.0f);
                        a_prev = a_cur; t_prev = t_cur; a_cur = atk_anim; t_cur = atk_rev ? (H.anim[atk_anim].nf - 1) / H.anim[atk_anim].fps : 0.0f; blend = 1.0f; blend_len = 0.05f;
                    } else { attack_t = -1.0f; since_atk = 0.0f; spin_on = 0; }
                }
            }
            if (hurt_t >= 0.0f) {
                hurt_t += dt; mx = my = 0.0f; moving = 0; sprinting = 0;
                if (hurt_t >= hurt_dur) hurt_t = -1.0f;
            }
            if (gun_t >= 0.0f) {
                gun_t += dt; mx = my = 0.0f; moving = 0; sprinting = 0;
                if (locked) turn_to(&face, lock_ang, 12.0f * dt);
                if (!gun_fired && gun_t >= gun_fire_t) {
                    gun_fired = 1; BUL_SPEND(wpn_lcost()); g_flash = 1.0f; snd_play(wsl(S_GUN, 0), 1.0f);
                    { float cf_ = cosf(face), sf_ = sinf(face), mx_ = pl.x + cf_ * 0.75f, my_ = pl.y + sf_ * 0.75f, mz_ = pl.z + 1.3f;      // gun_fx: muzzle flash, a puff of smoke and a tiny tracer
                      glow_add(mx_, my_, mz_, 1.5f); for (int k = 0; k < 3; k++) fire_spawn_short(mx_ + cf_ * 0.1f * k, my_ + sf_ * 0.1f * k, mz_, 0.16f); for (int k = 0; k < 6; k++) ember_spawn(mx_ + (frand() - 0.5f) * 0.2f, my_ + (frand() - 0.5f) * 0.2f, mz_ + (frand() - 0.5f) * 0.2f, 0.07f);
                      for (int k = 0; k < 3; k++) smoke_puff(mx_ + cf_ * 0.2f * k, my_ + sf_ * 0.2f * k, mz_, 0.25f);
                      thr_launch(4, &pl, face, locked ? lock_idx : -1); }
                    int parry = 0; int hit = g_aim ? gun_fire_free(&pl, &parry) : gun_fire(&pl, face, locked ? lock_idx : -1, &parry);
                    if (hit >= 0) last_hit = hit; else if (g_nbrk) brk_ray(pl.x, pl.y, pl.z + 1.2f, cosf(face), sinf(face), 0.0f, 14.0f);      // a shot that hit nobody breaks the first barrel in its line
                    if (parry) { g_flash = 1.0f; snd_play(S_PARRY, 1.6f); }
                }
                since_gun = 0.0f;
                if (gun_t >= gun_dur) { gun_t = -1.0f; snd_play(S_HOLSTER, 0.9f); }
            }
            if (g_pstag_cd > 0.0f) g_pstag_cd -= dt; if (g_rally_cd > 0.0f) g_rally_cd -= dt; if (g_aggro_cd > 0.0f) g_aggro_cd -= dt;
            if (pstag_t >= 0.0f) {
                pstag_t += dt; mx = my = 0.0f; moving = 0; sprinting = 0; if (pvis_t >= 0.0f) pvis_t += dt;
                if (g_pvisc_go && !pgo_seen) { pgo_seen = 1; pstag_dur = pstag_t + 2.2f; }          // he's winding up for the blow: the reeling plays out around it
                if (g_pvisc_abort) { g_pvisc_abort = 0; if (pstag_dur > pstag_t + 0.3f) pstag_dur = pstag_t + 0.3f; }
                if (g_wl_hold && pstag_t < pstag_dur) { pl.x = g_wlx + cosf(g_wlf) * WLG_DIST; pl.y = g_wly + sinf(g_wlf) * WLG_DIST; if (g_wlg_file) face = g_wlf + WLG_FACE; else if (a_wlg_s >= 0) { float sl_ = H.anim[a_wlg_s].nf / H.anim[a_wlg_s].fps; int aw_ = (pstag_t < sl_ || a_wlg_l < 0) ? a_wlg_s : a_wlg_l; float tw_ = aw_ == a_wlg_s ? pstag_t : pstag_t - sl_; face = g_wlf + 3.14159265f - wlg_root_yaw(aw_, tw_); } }      // held: you stand in front of him
                if (pstag_t >= pstag_dur) { if (g_wl_hold) { g_wl_hold = 0; pl.x = g_wlx + cosf(g_wlf) * 2.0f; pl.y = g_wly + sinf(g_wlf) * 2.0f; } pstag_t = pvis_t = -1.0f; }
            }
            if (visc_t >= 0.0f) {
                visc_t += dt; mx = my = 0.0f; moving = 0; sprinting = 0;
                float k = dt * 14.0f > 1.0f ? 1.0f : dt * 14.0f; pl.x += (visc_tx - pl.x) * k; pl.y += (visc_ty - pl.y) * k;
                if (!visc_done && visc_t >= visc_dur * visc_hf) {
                    visc_done = 1; ECUR = &ENS[visc_idx]; last_hit = visc_idx; {
                        int old_d = EN.a_death; float vd = VISC_DMG * (1.0f + g_kb);      // doll_level: skill raises visceral damage
                        
                        if (EN.type == 5) { if (g_were_vdeath >= 0) EN.a_death = g_were_vdeath; if (EN.hp_max * 0.55f > vd) vd = EN.hp_max * 0.55f; }      // the werewolf takes a heavy visceral
                        g_visc_kill = 1; enemy_hurt(EN.type == 4 ? BOSS_VISC_DMG : vd); g_visc_kill = 0;
                        if (EN.type == 5) { if (EN.state != E_DEAD) EN.a_death = old_d; if (EN.state != E_DEAD && g_were_vsurv >= 0) { EN.stagger = 1; EN.st = 0.0f; EN.sdur = en_len(g_were_vsurv) + 0.2f; en_play(g_were_vsurv, 0.1f, 1); } }
                    }
                    if (EN.type == 4) boss_visc(); EN.visc_used = 1; rally_ping(rally); hp += rally * 0.6f; rally = 0.0f; if (hp > HP_MAX) hp = HP_MAX; g_flash = 1.0f; blood_visc(&EN, pl.x, pl.y);
                }
                if (visc_t >= visc_dur) visc_t = -1.0f;
            }
            if (g_flash > 0.0f) { g_flash -= dt * 7.0f; if (g_flash < 0.0f) g_flash = 0.0f; }
            if (toni_t >= 0.0f) { toni_t += dt; if (toni_t >= toni_dur) toni_t = -1.0f; }          // the Tonitrus charge: the drinking pose on the upper body only
            { static int cfx_ = 0; if (chg_t < 0.0f) cfx_ = 0; else if (chg_t >= 0.5f && !cfx_) { cfx_ = 1; g_cfx_t = 0.45f; snd_play(S_W_BLD_GLEAM, 0.8f); } }      // charge_fx: fully wound: a gleam and a white sparkle
            if (chg_t >= 0.0f) { chg_t += dt; sprinting = 0; if (!g_lay_ok) { mx = my = 0.0f; moving = 0; } if (locked) turn_to(&face, lock_ang, 10.0f * dt); }
            if (heal_t >= 0.0f) {
                heal_t += dt; sprinting = 0; if (!g_lay_ok) { mx = my = 0.0f; moving = 0; }
                if (g_thr_pend && heal_t >= heal_dur * 0.45f && g_thr_kind == 3) { g_thr_pend = 0; if (bullets + g_bxtra > 0) { BUL_SPEND(1); thr_launch(3, &pl, face, lock_idx); g_thr_cd = 0.6f; snd_play(S_W_TONI_ACT, 0.5f); maplog("thrown: blacksky eye%s%s", "", ""); } }      // blacksky_eye: a silent arcane bolt
                if (g_thr_pend && heal_t >= heal_dur * 0.45f) { g_thr_pend = 0; if (g_thr_inv >= 0 && g_thr_inv < MAX_INV && g_inv[g_thr_inv].n > 0) { g_inv[g_thr_inv].n--; thr_launch(g_thr_kind, &pl, face, lock_idx); g_thr_cd = 0.5f; snd_play(S_SWING, 0.5f); maplog(g_thr_kind == 2 ? "thrown: molotov%s%s" : "thrown: pebble%s%s", "", ""); } }      // throwables: the item leaves the hand      // walk_heal: you can keep walking while you drink (the drinking pose is layered over the legs, like the Tonitrus charge)
                if (!heal_done && heal_t >= heal_dur * HEAL_APPLY) { heal_done = 1; if (vials > 0) { vials--; hp += HEAL_AMT; if (hp > HP_MAX) hp = HP_MAX; } }
                if (heal_bt && !heal_bt_done && heal_t >= heal_dur * 0.5f) { heal_bt_done = 1; float cost_ = HP_MAX * 0.3f; if (hp > cost_) { hp -= cost_; rally = 0.0f; g_bxtra = BX_MAX; float cf_ = cosf(face), sf_ = sinf(face); blood_burst(pl.x + cf_ * 0.25f, pl.y + sf_ * 0.25f, pl.z + 1.0f, cf_, sf_, 26, 3.0f); blood_burst(pl.x + cf_ * 0.2f, pl.y + sf_ * 0.2f, pl.z + 0.9f, cf_ * 0.5f - sf_ * 0.6f, sf_ * 0.5f + cf_ * 0.6f, 12, 2.2f); snd_play(S_BULLET, 0.9f); snd_play(S_PLAYER_HURT, 0.6f); say("BLOOD BULLETS +5"); g_bt_flash = 0.8f; } }
                if (heal_t >= heal_dur) heal_t = -1.0f;
            } else { heal_bt = 0; g_thr_pend = 0; }
            if (ix_t >= 0.0f) {                                                // door opening
                Door *D = ix_door >= 0 ? &doors_[ix_door] : NULL;
                ix_t += dt; mx = my = 0.0f; moving = 0; sprinting = 0;
                if (!D && ix_dsw >= 0) {                                       // device switch: the door starts swinging partway through the pull
                    if (!ix_col && ix_t > ix_dur * 0.5f) {
                        int ld_ = lev_ladder(ix_dsw); int pt_ = lev_ptc(ix_dsw); int di2 = ld_ >= 0 ? ladder_door() : (pt_ >= 0 ? -1 : devsw_door(ix_dsw)); ix_col = 1; if (pt_ >= 0) { ptcs[pt_].tgt = 1; ptc_done(pt_); snd_play(S_DOOR_BIG, 0.8f); maplog("portcullis raised%s%s", "", ""); }      // ptc_lift
                         if (ld_ >= 0) { lad_lock[ld_] = 0; ladder_done(); snd_play(S_DOOR_BIG, 0.8f); maplog("ladder lowered%s%s", "", ""); }      // lever_ladder
                        if (di2 >= 0) { Door *G = &doors_[di2]; for (int k = 0; k < G->nl; k++) { DoorLeaf *l = &G->lf[k]; l->sgn = (l->ux * G->fy - l->uy * G->fx) > 0.0f ? 1.0f : -1.0f; } G->st = 1; G->open = 1; gate_i = di2; gate_t = 0.0f; snd_play(S_DOOR_BIG, 0.9f); gate_pair_opened(G); }
                    }
                    if (ix_t >= ix_dur) ix_t = -1.0f;
                } else
                if (!D) {                                                      // elevator switch: the car starts moving partway through the pull
                    if (!ix_col && ix_t > ix_dur * 0.5f && ix_sw >= 0 && ix_sw < nElv) { Elevator *E = &elvs[ix_sw]; ix_col = 1; if (!E->dir) E->dir = E->cur < 0.5f * (E->zb + E->zt) ? 1 : -1; snd_play(S_LIFT, 0.8f); }
                    if (ix_t >= ix_dur) ix_t = -1.0f;
                } else {
                if (ix_t < 0.3f) { float k = dt * 10.0f > 1.0f ? 1.0f : dt * 10.0f; pl.x += (ix_sx - pl.x) * k; pl.y += (ix_sy - pl.y) * k; }
                else if (ix_trav) { speed = 1.0f; mx = ix_vx; my = ix_vy; ml = 1.0f; }
                door_set(D, smooth01((ix_t / ix_dur - 0.15f) / 0.45f));
                if (!ix_col && ix_t > ix_dur * 0.30f) { door_nocollide(D); ix_col = 1; }
                if (ix_t >= ix_dur) { door_set(D, 1.0f); if (!ix_col) door_nocollide(D); ix_t = -1.0f; }
                }
            }
            if (gate_i >= 0) {                                                 // the gate a device switch opened swings open by itself
                Door *G = &doors_[gate_i]; gate_t += dt;
                door_set(G, smooth01(gate_t / 3.0f));
                if (gate_t > 1.0f && !G->lf[0].bk) door_nocollide(G);
                if (gate_t >= 3.0f) { door_set(G, 1.0f); door_nocollide(G); gate_i = -1; }
            }
            if (lad_i >= 0) {                                                  // ladder
                Ladder *L = &lads[lad_i];
                float cf = cosf(lad_face), sf = sinf(lad_face);
                mx = my = 0.0f; moving = 0; sprinting = 0; lad_t += dt; lad_dir = 0;
                if (lad_ph == 0) {                                             // grab on (from the bottom) / step off the ledge backwards (from the top)
                    if (lad_top) {
                        float ax = lad_sx + cf * 0.62f, ay = lad_sy + sf * 0.62f;
                        if (lad_t < 0.25f) { float k = dt * 12.0f > 1.0f ? 1.0f : dt * 12.0f; pl.x += (ax - pl.x) * k; pl.y += (ay - pl.y) * k; }
                        else { float k = (lad_t - 0.25f) / (lad_dur - 0.25f); if (k > 1.0f) k = 1.0f; pl.x = ax + (lad_sx - ax) * k; pl.y = ay + (lad_sy - ay) * k; }
                    } else { float k = dt * 10.0f > 1.0f ? 1.0f : dt * 10.0f; pl.x += (lad_sx - pl.x) * k; pl.y += (lad_sy - pl.y) * k; }
                    if (lad_t >= lad_dur) {
                        lad_ph = 1; pl.x = lad_sx; pl.y = lad_sy;
                        if (lad_top) { lad_z = lad_z0 - LAD_REACH; lad_cut = 1; }       // the animation dropped the pose by LAD_REACH: move the Hunter down to match
                    }
                } else if (lad_ph == 1) {                                      // climb
                    float st = fwd; float sp = LAD_SPEED * (((pad.buttons & SCE_CTRL_CIRCLE) && st < -0.3f) ? 2.0f : 1.0f);       // hold Circle to slide down twice as fast
                    if (st > 0.3f) { lad_dir = 1; lad_z += sp * dt; } else if (st < -0.3f) { lad_dir = -1; lad_z -= sp * dt; }
                    if (lad_dir) { lad_sacc += sp * dt; if (lad_sacc >= 0.45f) { lad_sacc = 0.0f; snd_play(S_LADDER, 0.7f); } }
                    int reach = 0, pend_ = 0;
                    if (lad_dir > 0) {                                             // a ledge LAD_REACH above the hands: that's the top
                        static const float probe[4] = { 0.62f, 0.9f, 0.4f, 1.2f };
                        for (int q = 0; q < 4 && !reach; q++) {
                            float fz;
                            float qx = lad_sx + cf * probe[q], qy = lad_sy + sf * probe[q];
                            if (cw_floor(&world, qx, qy, lad_z + LAD_REACH + 0.12f, &fz) && fz >= lad_z + LAD_REACH - 0.18f && fz >= L->z1 - 2.2f && fz <= L->z1 - 0.8f && !surf_between(&world, qx, qy, fz + 0.12f, fz + 1.7f)) { reach = 1; lad_ztop = fz; lad_dd = probe[q]; }     // a real ledge has room to stand above it (an underside doesn't)
                        }
                        if (!reach && lad_i >= 0 && lad_i < MAX_LADS && lad_nmv[lad_i] > 0) {      /* dropped ladders: find the real ledge above from just over the ladder top, and wait until the hands reach it (the old 'ladder top' test fired too early and set you down in the floor) */
                            static const float pr2[4] = { 0.62f, 0.9f, 0.4f, 1.2f };
                            for (int q = 0; q < 4 && !pend_; q++) { float fz2, qx2 = lad_sx + cf * pr2[q], qy2 = lad_sy + sf * pr2[q];
                                if (cw_floor(&world, qx2, qy2, L->z1 + 0.8f, &fz2) && fz2 > lad_z + 0.6f && fz2 >= L->z1 - 2.4f && fz2 <= L->z1 + 0.8f && !surf_between(&world, qx2, qy2, fz2 + 0.12f, fz2 + 1.7f)) { pend_ = 1; if (lad_z + LAD_REACH >= fz2 - 0.04f) { reach = 1; lad_ztop = fz2; lad_dd = pr2[q]; } } }
                        }
                        if (!reach && !pend_ && lad_z >= L->z1 - 1.5f - LAD_REACH) { reach = 1; lad_ztop = lad_z + LAD_REACH; lad_dd = 0.62f; }      // no ledge found: use the ladder's own height
                    }
                    float gz;
                    int on_floor = lad_dir < 0 && cw_floor(&world, lad_sx - cf * 0.5f, lad_sy - sf * 0.5f, lad_z + 0.3f, &gz) && lad_z <= gz + 0.1f;
                    if (on_floor) { pl.x = lad_sx - cf * 0.4f; pl.y = lad_sy - sf * 0.4f; pl.z = gz; lad_i = -1; pl.vz = 0; pl.grounded = 0; }
                    else if (reach) {
                        { static float dm_ = 0.0f; static int dm_got; if (!dm_got) { dm_got = 1; FILE *df_ = fopen("ux0:data/bbpsx/lad_dismount.txt", "r"); if (df_) { float v_; if (fscanf(df_, "%f", &v_) == 1) dm_ = v_; fclose(df_); } }
                          int drop_ = lad_i >= 0 && lad_i < MAX_LADS && lad_nmv[lad_i] > 0; char t_[140]; snprintf(t_, sizeof t_, "ladder dismount: %s ladder, ztop %.2f, ladder top %.2f, offset %.2f", drop_ ? "dropped" : "fixed", lad_ztop, L->z1, drop_ ? dm_ : 0.0f); maplog("%s%s", t_, ""); if (drop_) lad_ztop += dm_; }      /* lad_dismount.txt: metres added to where you stand when you step off the top of a dropped ladder */
                        lad_z = lad_ztop - LAD_REACH; lad_ph = 2; lad_t = 0.0f; lad_dir = 0;
                        lad_dur = a_ltop >= 0 ? H.anim[a_ltop].nf / H.anim[a_ltop].fps : 1.5f; if (lad_dur < 0.5f) lad_dur = 0.5f; if (lad_dur > 3.0f) lad_dur = 3.0f;
                    }
                    else if (lad_z <= L->z0 + 0.05f && lad_dir < 0) { pl.x = lad_sx - cf * 0.4f; pl.y = lad_sy - sf * 0.4f; pl.z = L->z0; lad_i = -1; pl.vz = 0; pl.grounded = 0; }
                } else {                                                       // reach the top: the animation lifts the pose by LAD_REACH; we only slide him forward and set him down at the end
                    float k = smooth01((lad_t / lad_dur - 0.2f) / 0.7f);
                    pl.x = lad_sx + cf * lad_dd * k; pl.y = lad_sy + sf * lad_dd * k;
                    if (lad_t >= lad_dur) { pl.x = lad_sx + cf * lad_dd; pl.y = lad_sy + sf * lad_dd; pl.z = lad_ztop; lad_i = -1; pl.vz = 0; pl.grounded = 0; lad_cut = 1; }
                }
                if (lad_i >= 0) { pl.z = (lad_ph == 0 && lad_top) ? lad_z0 : lad_z; pl.vz = 0; pl.grounded = 1; }
            }
            g_prompt_x = 0;
            if (g_drop.active && !strcasecmp(g_drop.map, cur_map) && dead_t < 0.0f && pt_dist(pl.x, pl.y, g_drop.x, g_drop.y) < 1.4f && fabsf(pl.z - g_drop.z) < 1.6f) g_prompt_x = 1;
            if (g_prompt_x && (pressed & SCE_CTRL_CROSS)) {      // get your echoes back
                g_echoes += g_drop.amt; g_echo_gain = g_drop.amt; g_echo_gain_t = 3.0f; g_drop.active = 0; g_flash = 0.6f; snd_play(S_ECHO, 1.0f);
            }
            if (!flying && dead_t < 0.0f && fade_st == 0 && !g_wm_open && !g_lamp_ui && !strcasecmp(cur_map, "huntersdream")) {      // rematch_grave: the gravestone where bosses are called back (X twice: spends a bloodstone chunk)
                static const float gp_x = 24.25f, gp_y = -13.34f; static float gp_t = 0.0f;
                if (gp_t > 0.0f) gp_t -= dt;
                if (pt_dist(pl.x, pl.y, gp_x, gp_y) < 2.5f && fabsf(pl.z - 4.5f) < 3.0f) {
                    g_prompt_x = 1;
                    if (pressed & SCE_CTRL_CROSS) {
                        int mi_ = up_mat_idx(2);
                        if (!(g_gas_dead && !g_gas_redo) && !(g_cb_dead && !g_cb_redo) && !(g_gh_dead && !g_gh_redo) && !(g_gb_dead && !g_gb_redo) && !amg_dead_get()) { snd_play(S_UIBAD, 0.8f); say("NO FALLEN BOSS TO CALL BACK"); }
                        else if (mi_ < 0 || g_inv[mi_].n < 1) { snd_play(S_UIBAD, 0.8f); say("YOU HAVE NO BLOODSTONE CHUNK"); }
                        else if (gp_t <= 0.0f) { gp_t = 4.0f; snd_play(S_LANTERN, 0.6f); say("PRESS X AGAIN TO OFFER A BLOODSTONE CHUNK"); }
                        else { g_inv[mi_].n--; if (amg_dead_get()) g_amg_rez = 1; if (g_gas_dead) g_gas_redo = 1; if (g_cb_dead) g_cb_redo = 1; if (g_gh_dead) { if (!g_gh_redo && g_ghn_slot >= 0 && g_ghn_slot < n_en && ENS[g_ghn_slot].type == 22) { ENS[g_ghn_slot].hx = g_ghn_pos[0]; ENS[g_ghn_slot].hy = g_ghn_pos[1]; ENS[g_ghn_slot].hz = g_ghn_pos[2]; ENS[g_ghn_slot].p.x = g_ghn_pos[0]; ENS[g_ghn_slot].p.y = g_ghn_pos[1]; ENS[g_ghn_slot].p.z = g_ghn_pos[2]; for (int sm_ = 0; sm_ < 14; sm_++) smoke_puff(g_ghn_pos[0] + (frand() - 0.5f) * 0.8f, g_ghn_pos[1] + (frand() - 0.5f) * 0.8f, g_ghn_pos[2] + 0.1f + frand() * 1.5f, 1.6f); snd_play(S_FOG, 0.9f); } g_gh_redo = 1; } if (g_gb_dead) g_gb_redo = 1; gp_t = 0.0f; g_flash = 0.8f; snd_play(S_LANTERN, 1.0f); say("THE BOSSES STIR ONCE MORE"); save_write(0); maplog("rematch: bosses called back%s%s", "", ""); }
                    }
                }
            }
            if (!flying && dead_t < 0.0f && fade_st == 0 && !g_wm_open && !strcasecmp(cur_map, "huntersdream"))      // the Dream's tombstones: X opens the list of lanterns to travel to
                for (int k = 1; k < 2; k++) if (pt_dist(pl.x, pl.y, DREAM_STONES[k][0], DREAM_STONES[k][1]) < 2.2f) {      // gehrman_stone: only the tombstone away from his gate is the lantern travel stone; the one by his gate (BP_GravestoneLevelLoader3, DREAM_STONES[0]) has no function yet
                    g_prompt_x = 1;
                    if (pressed & SCE_CTRL_CROSS) {
                        if (g_rush) {      // boss_rush: no list, the tombstone only leads to the next boss
                            if (g_rush_i == 5) { snd_play(S_UIBAD, 0.8f); say("GEHRMAN WAITS IN THE DREAM: TALK TO HIM"); }
                            else if (g_rush_i >= 6) { snd_play(S_UIBAD, 0.8f); say("THE RUSH IS OVER"); }
                            else if (g_rush_ask <= 0.0f) { g_rush_ask = 4.0f; snd_play(S_LANTERN, 0.6f); say("PRESS X AGAIN FOR NEXT BOSS"); }
                            else {
                                char dp_[96]; snprintf(dp_, sizeof dp_, "ux0:data/bbpsx/level_%s.bin", RUSH_MAPS[g_rush_i]);
                                if (!file_exists_(dp_)) { snd_play(S_UIBAD, 0.8f); say("THE ARENA IS MISSING"); g_rush_ask = 0.0f; }
                                else { g_rush_ask = 0.0f; g_rush_heal = 1; if (g_rush_i == 0 && g_cb_dead) g_cb_redo = 1; if (g_rush_i == 1 && g_gas_dead) g_gas_redo = 1; if (g_rush_i == 2 && g_gb_dead) g_gb_redo = 1; snprintf(pend_map, sizeof pend_map, "%s", RUSH_MAPS[g_rush_i]); pend_ld[0] = 0; pend_lamp = 0; fade_st = 1; snd_play(S_LANTERN, 1.0f); maplog("boss rush: to %s%s", RUSH_MAPS[g_rush_i], ""); }
                            }
                        }
                        else { g_wm_mode = 0; wm_build(); if (g_wm_n > 0) { g_wm_open = 1; g_wm_sel = 0; } }
                    }
                    break;
                }
            if (g_rush && nLamps && strcasecmp(cur_map, "huntersdream")) lamps_gate();      /* boss_rush: if a lantern turned up late, it is taken away again at once (no lighting one early) */
            if (g_rush) {      // boss_rush: the run: a boss falls -> after a few seconds you wake in the Dream; the last one is Gehrman
                if (g_rush_ask > 0.0f) g_rush_ask -= dt;
                if (dead_t < 0.0f && g_cut_t < 0.0f) g_rush_time += dt;
                if (g_rush_heal) { g_rush_heal = 0; hp = HP_MAX; rally = 0.0f; stam = STAM_MAX; if (vials < 10) vials = 10; if (bullets < 10) bullets = 10; g_cur_vials = vials; g_cur_bullets = bullets; }
                int clr_ = (g_rush_i == 0 && cb_map() && !rom_map() && g_cb_dead && !g_cb_redo) || (g_rush_i == 1 && !strcasecmp(cur_map, "gascoignearena") && g_gas_dead && !g_gas_redo) || (g_rush_i == 2 && gb_map() && g_gb_dead && !g_gb_redo) || (g_rush_i == 3 && rl_map() && BS.dead_done) || (g_rush_i == 4 && rom_map() && !rl_map() && !moon_map() && BS.dead_done) || (g_rush_i == 5 && !strcasecmp(cur_map, "huntersdream") && g_gh_dead && !g_gh_redo);      // (the fourth: the Amygdala is down)
                if (clr_ && g_rush_clr < 0.0f) g_rush_clr = 7.0f;
                if (g_rush_clr >= 0.0f) { g_rush_clr -= dt; if (g_rush_clr < 0.0f) g_rush_clr = 0.0f; }
                if (g_rush_clr == 0.0f && fade_st == 0 && dead_t < 0.0f) {
                    g_rush_clr = -1.0f;
                    if (g_rush_i >= 5) { char t_[80]; int sec_ = (int)g_rush_time; snprintf(t_, sizeof t_, "BOSS RUSH COMPLETE  %d:%02d", sec_ / 60, sec_ % 60); g_rush = 0; rush_unsnap(); save_write(0); say(t_); maplog("boss rush: complete%s%s", "", ""); snprintf(pend_map, sizeof pend_map, "huntersdream"); pend_ld[0] = 0; pend_lamp = 0; fade_st = 1; }      // (after the Amygdala: the run is over and you wake in the Dream)
                    else { g_rush_i++; g_rush_heal = 1; if (g_rush_i == 5) { g_gh_redo = 1; g_gh_dead = 0; } snprintf(pend_map, sizeof pend_map, "huntersdream"); pend_ld[0] = 0; pend_lamp = 0; fade_st = 1; maplog("boss rush: back to the Dream%s%s", "", ""); }
                }
            }
            for (int i = 0; i < nLamps && dead_t < 0.0f && !flying; i++) {      // press X at a lantern to rest: refill, bring the enemies back, make it your respawn point
                if (!lamp_gone(i) && !(rom_map() && BS.fight && BS.idx >= 0 && BS.idx < n_en && ENS[BS.idx].state != E_DEAD) && pt_dist(pl.x, pl.y, lamps_[i].x, lamps_[i].y) < 1.6f && fabsf(pl.z - lamps_[i].z) < 1.8f) {      // rom_lamp: the Byrgenwerth lantern works only while the Amygdala has not noticed you
                    g_prompt_x = 1;
                    if ((pressed & SCE_CTRL_CROSS) && !g_lamp_ui && !g_lamp_go && fight_lamp_off() && !strcasecmp(cur_map, "gascoignearena")) lamp_off_pop();
                    else if ((pressed & SCE_CTRL_CROSS) && !g_lamp_ui && !g_lamp_go) { g_lamp_light = !lamp_lit(i); g_lamp_ui = 1; g_lamp_sel = 0; g_lamp_i = i; g_lamp_dream = !strcasecmp(cur_map, "huntersdream"); store_near_r(0, 0, 0, 0); g_lamp_ws = !strcasecmp(cur_map, "huntersworkshop") && !g_store_set; snd_play(S_LANTERN, 0.5f); }      // (until a spot is chosen for the storage it is reached from this menu)
                    if (g_lamp_go && g_lamp_i == i) {
                        int go_ = g_lamp_go; g_lamp_go = 0;
                        int in_dream = !strcasecmp(cur_map, "huntersdream");
                        if (!in_dream) { g_lamp_set = 1; snprintf(g_lamp_map, sizeof g_lamp_map, "%s", cur_map); g_lamp_x = lamps_[i].x; g_lamp_y = lamps_[i].y; g_lamp_z = lamps_[i].z; }      // (the Dream's own lantern doesn't replace the one you came from)
                        hp = HP_MAX; rally = 0.0f; stam = STAM_MAX; picks_refresh();
                        if (vials < 10) vials = 10; if (bullets < 10) bullets = 10; g_cur_vials = vials; g_cur_bullets = bullets;      // rest_min: resting leaves you with at least 10 vials and 10 bullets
                        mstate_forget_kills();
                        if (en_ok) { lock_idx = -1; for (int k = 0; k < NUM_ENEMIES; k++) enemy_reset(k, pl.x, pl.y, pl.z); }
                        g_flash = 0.8f; mstate_save(); save_write(0); snd_play(S_LANTERN, 1.0f); snd_play(S_REFRESH, 0.8f);
                        if (fade_st == 0 && go_ == 2) {      // resting at a lantern takes you to the Hunter's Dream; resting at the Dream's lantern takes you back to the one you came from
                            char dp_[160]; snprintf(dp_, sizeof dp_, "ux0:data/bbpsx/level_huntersdream.bin");
                            if (in_dream) { if (g_lamp_set && strcasecmp(g_lamp_map, cur_map)) { snprintf(pend_map, sizeof pend_map, "%s", g_lamp_map); pend_ld[0] = 0; pend_lamp = 1; fade_st = 1; maplog("lantern: back to %s%s", g_lamp_map, ""); }
                                else if (!g_lamp_set) { const char *fb_ = file_exists_("ux0:data/bbpsx/level_ic_firstfloorsickroom.bin") ? "ic_firstfloorsickroom" : start_map; snprintf(pend_map, sizeof pend_map, "%s", fb_); pend_ld[0] = 0; pend_lamp = 0; fade_st = 1; maplog("lantern: no lantern lit, back to %s%s", fb_, ""); } }
                            else if (file_exists_(dp_)) { snprintf(pend_map, sizeof pend_map, "huntersdream"); pend_ld[0] = 0; pend_lamp = 0; fade_st = 1; maplog("lantern: to the Hunter's Dream%s", "", ""); }
                        }
                    }
                }
            }
            g_lamp_go = 0;      // lamp_menu: an unused choice (you stepped away) is dropped
            for (int i = 0; i < nPicks; i++) {                                 // press X next to a pickup to collect it
                Pickup *pk = &picks[i]; if (pk->taken) continue;
                if (dead_t < 0.0f && pt_dist(pl.x, pl.y, pk->x, pk->y) < 1.3f && fabsf(pl.z - pk->z) < 1.6f) {
                    g_prompt_x = 1; if (!(pressed & SCE_CTRL_CROSS)) continue;
                    if (pk->ni > 0) { int full_ = 0; for (int k = 0; k < pk->ni; k++) { const PItem *it = &pk->it[k]; int as_, ak_; if (it->cat == 0 || it->cat == 1 || it->cat == 7) continue; if (it->cat != 3 && wpn_from_item(it->key, it->label) >= 0) continue; if (it->cat >= 4 && att_from_item(it->key, it->label, &as_, &ak_)) continue; if (!inv_room(it->key)) full_ = 1; }
                        if (full_) { snd_play(S_UIBAD, 0.8f); say("BAG FULL: STORE ITEMS AT THE WORKSHOP"); continue; } }      // bag_full: the pickup stays where it is
                    pk->taken = 1; g_flash = 0.5f;
                    if (pk->ni > 0) {                                                // the game's own list: vials / bullets as before, anything else goes in the bag
                        char msg[72]; msg[0] = 0; int got = 0, snd_b = 0, wpn = 0;
                        for (int k = 0; k < pk->ni; k++) {
                            PItem *it = &pk->it[k]; char one[48];
                            if (it->cat == 1) { BUL_ADD(it->count); snd_b = 1; }
                            else if (it->cat == 0) { vials += it->count; if (vials > VIALS_MAX) vials = VIALS_MAX; }
                            else if (it->cat == 7 || (it->cat != 3 && wpn_from_item(it->key, it->label) >= 0)) { wpn = 1; int w_ = wpn_from_item(it->key, it->label); if (w_ >= 0) { g_wown[w_] = 1; maplog("weapon found: %s%s", WPN[w_].name, ""); } else { char pk_[160]; snprintf(pk_, sizeof pk_, "weapon pickup not recognised: key '%s' label '%s' cat %d", it->key, it->label, it->cat); maplog("%s%s", pk_, ""); } }      // weapon_found
                            else { int as_, ak_; if (it->cat >= 4 && it->cat != 7 && att_from_item(it->key, it->label, &as_, &ak_)) { g_att_own[as_][ak_] = 1; maplog("attire found: %s%s", it->label, ""); } else { { char pk_[160]; snprintf(pk_, sizeof pk_, "picked up item: key '%s' label '%s' cat %d", it->key, it->label, it->cat); maplog("%s%s", pk_, ""); } inv_add(it->key, it->label, it->cat, it->count); } }      // att_pickup
                            if (it->cat != 7 && it->count > 1) snprintf(one, sizeof one, "%s X%d", it->label, it->count); else snprintf(one, sizeof one, "%s", it->label);
                            if (strlen(msg) + strlen(one) + 2 < 52) { if (got) strcat(msg, ", "); strcat(msg, one); got++; }
                        }
                        snd_play(snd_b ? S_BULLET : S_PICKUP, 1.0f);
                        { char t[80]; if (wpn && pk->ni == 1) snprintf(t, sizeof t, "%s", msg); else snprintf(t, sizeof t, "OBTAINED %s", msg); say(t); maplog("pickup: %s%s", t, ""); }
                        g_cur_vials = vials; g_cur_bullets = bullets; mstate_save(); save_write(0);
                    } else {
                        snd_play(pk->kind == 1 ? S_BULLET : S_PICKUP, 1.0f);
                        if (pk->kind == 1) { BUL_ADD(pk->count); }
                        else { vials += pk->count; if (vials > VIALS_MAX) vials = VIALS_MAX; }
                    }
                }
            }
            if (nBsp > 0 && dead_t < 0.0f) {                                   // rolling boulders: spawn, roll along the bridge, flatten the Hunter
                boul_t -= dt;
                if (boul_t <= 0.0f) {
                    boul_t = BOULDER_PERIOD; BoulderSp *sp = &bsp[boul_next++ % nBsp];
                    for (int i = 0; i < MAX_BOUL; i++) if (!boul[i].on) {
                        Boulder *b = &boul[i]; memset(b, 0, sizeof *b); b->on = 1; b->x = sp->x; b->y = sp->y; b->z = sp->z + BOULDER_R; b->dx = cosf(sp->yaw); b->dy = sinf(sp->yaw); b->snd = 0.0f;
                        float fz; if (cw_floor(&world, b->x, b->y, sp->z + 0.6f, &fz) && fabsf(fz - sp->z) < 1.5f) b->z = fz + BOULDER_R;
                        break;
                    }
                }
                int bn_invuln = hurt_t >= 0.0f || visc_t >= 0.0f || ix_t >= 0.0f || (dodge_t >= 0.0f && dodge_t < dodge_dur * 0.65f);
                for (int i = 0; i < MAX_BOUL; i++) {
                    Boulder *b = &boul[i]; if (!b->on) continue;
                    float fz, step = BOULDER_SPEED * dt, fl = b->z - BOULDER_R;        // fl = the ground level under it now
                    b->x += b->dx * step; b->y += b->dy * step; b->run += step; b->ang += step / BOULDER_R;     // (the original just rolls on: no wall checks)
                    if (cw_floor(&world, b->x, b->y, fl + 0.35f, &fz) && fz >= fl - 0.8f && b->vz <= 0.0f) { b->z = fz + BOULDER_R; b->vz = 0.0f; }     // follows steps down, ignores low clutter above it
                    else { b->vz -= 20.0f * dt; b->z += b->vz * dt; }                                                                                      // off the edge: it falls
                    if (b->run > BOULDER_RANGE || b->z < -200.0f) { b->on = 0; continue; }
                    b->snd -= dt; if (b->snd <= 0.0f) { b->snd = 1.7f; snd_play_at(S_BOULDER, b->x, b->y, 1.6f); }       // the rumble of it rolling
                    if (!bn_invuln && pt_dist(pl.x, pl.y, b->x, b->y) < BOULDER_HITR && fabsf((pl.z + 0.9f) - b->z) < BOULDER_R + 0.9f) { hp = 0.0f; pending_hurt = 1; snd_play(S_BOULDER_HIT, 1.2f); }
                }
            }
            // --- stamina: sprinting drains it, otherwise it refills after a short delay
            if (sprinting) { stam -= COST_SPRINT * dt; stam_delay = STAM_DELAY; }
            else if (stam_delay > 0.0f) stam_delay -= dt;
            else stam += STAM_REGEN * dt;
            if (rally > 0.0f) { if (rally_wait > 0.0f) rally_wait -= dt; else rally -= RALLY_DRAIN * dt; if (hp <= 0.0f || rally < 0.0f) rally = 0.0f; if (hp + rally > HP_MAX) rally = HP_MAX - hp; }
            g_rallyf = (hp + rally) / HP_MAX;
            if (stam > STAM_MAX) stam = STAM_MAX;
            if (stam < 0.0f) stam = 0.0f;
            {       // poison_sys: standing in the purple water builds the poison meter; a full meter poisons you (hp drains for a while); an antidote cures it
                int in_ = 0; float dps_ = 0.0f; static int pz_log;
                for (int i = 0; i < g_npbox; i++) { const PBox *b = &g_pbox[i];
                    if (fabsf(pl.x - b->cx) < b->hx && fabsf(pl.y - b->cy) < b->hy) {
                        if (pl.z > b->cz - b->hz - 1.0f && pl.z < b->cz + b->hz + g_pcfg[5]) { in_ = 1; if (b->dps > dps_) dps_ = b->dps; { static float lg_; lg_ -= dt; if (lg_ <= 0.0f) { lg_ = 2.0f; char t_[120]; snprintf(t_, sizeof t_, "poison building: feet z %.2f, zone %d top %.2f (margin %.2f), meter %.0f", pl.z, i, b->cz + b->hz, g_pcfg[5], g_pois_build); maplog("%s%s", t_, ""); } } }      // feet from a metre under the box to g_pcfg[5] m over it: standing on something higher than that stays dry
                        else if (!pz_log) { pz_log = 1; char t_[120]; snprintf(t_, sizeof t_, "poison zone %d: over it in x/y but feet z %.2f outside %.2f..%.2f", i, pl.z, b->cz - b->hz, b->cz + b->hz); maplog("%s%s", t_, ""); } } }
                if (dead_t >= 0.0f || flying) { g_pois_build = 0.0f; g_pois_t = 0.0f; }
                else if (g_pois_t > 0.0f) { g_pois_t -= dt; hp -= g_pcfg[4] * dt; if (hp < 0.0f) hp = 0.0f; if (g_pois_t <= 0.0f) { g_pois_t = 0.0f; g_pois_build = 0.0f; } }
                else if (in_) { g_pois_build += dps_ * g_pcfg[1] * dt; if (g_pois_build >= g_pcfg[0]) { g_pois_build = g_pcfg[0]; g_pois_t = g_pcfg[3]; snd_play(S_PLAYER_HURT, 0.7f); maplog("poisoned%s%s", "", ""); } }
                else if (g_pois_build > 0.0f) { g_pois_build -= g_pcfg[2] * dt; if (g_pois_build < 0.0f) g_pois_build = 0.0f; }
            }
            if (g_nvol && !g_vol_off && dead_t < 0.0f && !flying) {      // map_volumes: fall-to-death / level title / burning ground, from the map's own invisible actors
                float cz_ = pl.z + 0.9f; int vi_;
                if (g_nvolF && (vi_ = vol_in('F', pl.x, pl.y, cz_))) { hp = 0.0f; say(g_vol[vi_ - 1].w ? "YOU DROWNED" : "YOU FELL"); { char t_[120]; snprintf(t_, sizeof t_, "fall volume %d killed you at %.1f %.1f %.1f (map %s)", vi_ - 1, pl.x, pl.y, pl.z, cur_map); maplog("%s%s", t_, ""); } }
                if (g_vt_arrive && g_nvolT) { g_vt_arrive = 0; float bd_ = 1e9f; int bi_ = -1;      // on arrival: the title of the nearest title volume (within 40 m) is shown once, so the area name appears when a level starts
                    for (int q_ = 0; q_ < g_nvol; q_++) if (g_vol[q_].k == 'T') { float dx_ = pl.x - g_vol[q_].cx, dy_ = pl.y - g_vol[q_].cy, d_ = dx_ * dx_ + dy_ * dy_; if (d_ < bd_) { bd_ = d_; bi_ = q_; } }
                    if (bi_ >= 0 && bd_ < 1600.0f) { snprintf(g_vt_last, sizeof g_vt_last, "%s", g_vol[bi_].txt); snprintf(g_vt_txt, sizeof g_vt_txt, "%s", g_vol[bi_].txt); g_vt_t = 5.0f; } }
                if (g_nvolT && (vi_ = vol_in('T', pl.x, pl.y, cz_)) && strcmp(g_vol[vi_ - 1].txt, g_vt_last)) { snprintf(g_vt_last, sizeof g_vt_last, "%s", g_vol[vi_ - 1].txt); snprintf(g_vt_txt, sizeof g_vt_txt, "%s", g_vol[vi_ - 1].txt); g_vt_t = 5.0f; }
                if (g_nvolD && (vi_ = vol_in('D', pl.x, pl.y, pl.z + 0.4f))) {
                    static float dtk_; dtk_ -= dt; const Vol *dv_ = &g_vol[vi_ - 1];
                    if (dtk_ <= 0.0f) { dtk_ = dv_->b; hp -= dv_->a * dv_->b; if (hp < 0.0f) hp = 0.0f; snd_play(S_PLAYER_HURT, 0.6f); g_shake = 0.2f; }
                }
            }
            if (g_sed_t > 0.0f && dead_t < 0.0f) g_sed_t -= dt; if (dead_t >= 0.0f) g_sed_t = 0.0f;
            {       // frenzy_sys: the meter only grows when something calls frenzy_add(); it fades when left alone; a full meter is death
                static int ft_; if (!ft_) { ft_ = 1 + (file_exists_("ux0:data/bbpsx/frenzy_test.txt") ? 1 : 0); }
                if (ft_ == 2 && dead_t < 0.0f && !flying) frenzy_add(8.0f * dt);      // frenzy_test.txt on the Vita: the meter fills by itself (delete the file after testing)
                if (dead_t >= 0.0f || flying) { g_fren = 0.0f; }
                else if (g_fren > 0.0f) {
                    g_fren_idle += dt;
                    if (g_fren_idle > 3.0f) { g_fren -= 6.0f * dt; if (g_fren < 0.0f) g_fren = 0.0f; }
                    if (g_fren >= 100.0f) { g_fren = 0.0f; hp = 0.0f; maplog("frenzy: full, you die%s%s", "", ""); }
                }
            }
            if (hp <= 0.0f && dead_t < 0.0f) {                                 // died: YOU DIED screen, then back to the spawn
                if (BS.fight) cine_slow(1.1f, 0.4f);      /* boss_cine: you fall slowly in front of him */
                dead_t = 0.0f; hp = 0.0f; rally = 0.0f; lock_idx = -1; snd_play(S_PLAYER_DEATH, 1.0f); snd_play(S_YOUDIED, 1.0f); music_boss(0);
                g_drop.active = 0;                                             // an unrecovered drop from before is lost for good
                if (g_echoes > 0) { g_drop.active = 1; g_drop.amt = g_echoes; snprintf(g_drop.map, sizeof g_drop.map, "%s", cur_map); g_drop.x = pl.x; g_drop.y = pl.y; g_drop.z = pl.z; }
                g_echoes = 0; g_echo_gain_t = 0.0f;
                attack_t = dodge_t = hurt_t = heal_t = gun_t = visc_t = pstag_t = pvis_t = -1.0f; flame_on = 0; ix_t = -1.0f; lad_i = -1; xform_t = -1.0f;
            }
            if (dead_t >= 0.0f) {
                dead_t += dt; mx = my = 0.0f; moving = 0; sprinting = 0;
                if (dead_t >= DEATH_TOTAL) {                                   // respawn: map spawn point, everything refilled and reset
                    dead_t = -1.0f; dead_back = 1.0f;
                    pl.x = spawnX; pl.y = spawnY; pl.z = spawnZ - 0.9f; pl.vz = 0; pl.grounded = 0;
                    hp = HP_MAX; rally = 0.0f; stam = STAM_MAX; picks_refresh(); mstate_forget_kills();
                    if (vials < 10) vials = 10; if (bullets < 10) bullets = 10; g_cur_vials = vials; g_cur_bullets = bullets;      // rest_min: dying leaves you with at least 10 vials and 10 bullets
                    if (en_ok) { lock_idx = -1; for (int i = 0; i < NUM_ENEMIES; i++) enemy_reset(i, spawnX, spawnY, spawnZ - 0.9f); }
                    if (rl_map() && !(g_story & 4) && !g_rush) {      /* rom_death: no lantern waits in her lake, so you wake at the Dream's tombstone and must travel back (and fall) again */
                        if (fade_st == 0 && file_exists_("ux0:data/bbpsx/level_huntersdream.bin")) { g_rl_wake = 1; snprintf(pend_map, sizeof pend_map, "huntersdream"); pend_ld[0] = 0; pend_lamp = 0; fade_st = 1; g_dream_seen = 1; save_write(0); maplog("respawn: Rom's lake - back to the Dream's tombstone%s%s", "", ""); }
                    } else
                    if (g_rush) {      // boss_rush: dying wakes you at the Dream's tombstone, the same boss is next
                        if (strcasecmp(cur_map, "huntersdream")) { if (fade_st == 0 && file_exists_("ux0:data/bbpsx/level_huntersdream.bin")) { snprintf(pend_map, sizeof pend_map, "huntersdream"); pend_ld[0] = 0; pend_lamp = 0; fade_st = 1; } }
                        else { float gz_; pl.x = 0.877f; pl.y = -7.018f; pl.z = cw_floor(&world, 0.877f, -7.018f, 2.0f, &gz_) ? gz_ : 0.152f; pl.vz = 0; pl.grounded = 0; face = 3.4866f; yaw = face; pitch = -0.2f; }
                    }
                    else if (g_lamp_set && !((g_gas_redo && !strcasecmp(g_lamp_map, "gascoignearena")) || (g_cb_redo && !strcasecmp(g_lamp_map, "clericbeastarena")) || (g_gb_redo && !strcasecmp(g_lamp_map, "ge_bossarena")))) {                                           // ...or at the last lantern you lit (rematch_lamp: not one in the arena of a boss that is back)
                        if (!strcasecmp(g_lamp_map, cur_map)) {
                            float lx_, ly_, lz_; lamp_stand(&lx_, &ly_, &lz_); pl.x = lx_; pl.y = ly_; pl.z = lz_; pl.vz = 0; pl.grounded = 0;
                            face = atan2f(g_lamp_y - ly_, g_lamp_x - lx_); yaw = face; pitch = -0.2f;
                            if (en_ok) for (int i = 0; i < NUM_ENEMIES; i++) enemy_reset(i, pl.x, pl.y, pl.z);
                        } else if (fade_st == 0) { snprintf(pend_map, sizeof pend_map, "%s", g_lamp_map); pend_ld[0] = 0; pend_lamp = 1; fade_st = 1; }
                    }
                    else if (strcasecmp(cur_map, "huntersdream") && fade_st == 0 && file_exists_("ux0:data/bbpsx/level_huntersdream.bin")) { snprintf(pend_map, sizeof pend_map, "huntersdream"); pend_ld[0] = 0; pend_lamp = 0; fade_st = 1; g_sick_open = 1; g_dream_seen = 1; save_write(0); maplog("respawn: no lantern rested yet, to the Hunter's Dream%s", "", ""); }      // death_dream: no lantern rested yet: you wake in the Dream and the sickroom's lantern is lit as your way back
                }
            } else if (dead_back > 0.0f) { if (fade_st == 0) { dead_back -= dt / 0.9f; if (dead_back < 0.0f) dead_back = 0.0f; } }      // stays black while the lamp's map is still loading
            lad_slide_update(dt);
            ptc_update(dt);
            for (int ei = 0; ei < nElv; ei++) {                                // elevators: move the car, carry whoever stands on it
                Elevator *E = &elvs[ei]; if (!E->dir) continue;
                float nc = E->cur + E->dir * ELV_SPEED * dt;
                if (nc >= E->zt) { nc = E->zt; E->dir = 0; } else if (nc <= E->zb) { nc = E->zb; E->dir = 0; }
                float dz = nc - E->cur;
                if (fabsf(pl.x - E->cx) < E->hx && fabsf(pl.y - E->cy) < E->hy && pl.z >= E->cur - 0.3f && pl.z <= E->cur + 0.5f && lad_i < 0) { pl.z += dz; pl.vz = 0; pl.grounded = 1; }
                elv_shift(E, dz); E->cur = nc;
            }
            g_pl_step = PL_STEP;
            for (int ei = 0; ei < nElv; ei++) { const Elevator *E = &elvs[ei];      // a parked lift: allow a slightly taller step onto the car
                if (!E->dir && fabsf(pl.x - E->cx) < E->hx + 1.2f && fabsf(pl.y - E->cy) < E->hy + 1.2f && E->cur - pl.z > -0.3f && E->cur - pl.z < 1.1f) g_pl_step = 1.1f; }
            g_pl_pend[0] += g_pl_pull[0]; g_pl_pend[1] += g_pl_pull[1]; g_pl_pull[0] = g_pl_pull[1] = 0.0f;
            if (g_pl_pend[0] != 0.0f || g_pl_pend[1] != 0.0f) { float k_ = dt * 7.0f; if (k_ > 1.0f) k_ = 1.0f; float sx_ = g_pl_pend[0] * k_, sy_ = g_pl_pend[1] * k_; g_pl_pend[0] -= sx_; g_pl_pend[1] -= sy_; if (fabsf(g_pl_pend[0]) + fabsf(g_pl_pend[1]) < 0.003f) g_pl_pend[0] = g_pl_pend[1] = 0.0f; if (lad_i < 0 && hp > 0.0f) { float ox_ = pl.x, oy_ = pl.y; pl_update(&world, &pl, sx_, sy_, dt); g_cam_lag[0] -= (pl.x - ox_) * 0.8f; g_cam_lag[1] -= (pl.y - oy_) * 0.8f; } else g_pl_pend[0] = g_pl_pend[1] = 0.0f; }      /* gh_redo: dragged / shoved by Gehrman */
            if (lad_i < 0) pl_update(&world, &pl, mx * speed * dt, my * speed * dt, dt);
            fl_table_push(&pl);      /* chapel_table */
            {   // fall damage: from the speed he was falling at when he lands (a drop of more than FALL_SAFE metres hurts)
                float jx_ = pl.x - fall_px, jy_ = pl.y - fall_py;
                if (jx_ * jx_ + jy_ * jy_ > 2.25f || pl.z - fall_pz > 1.0f || dead_t >= 0.0f || hp <= 0.0f || flying) { fall_air = 0; fall_vz = 0.0f; }      // teleported (respawn, lamp, map): not a fall
                if (g_nftri) { static int lfc_; int fc2_ = floor_class_at(pl.x, pl.y, pl.z); if (fc2_ == 2 && lfc_ != 2 && pl.grounded && !flying && dead_t < 0.0f && g_snd_nv[S_SPLASH]) snd_play_lr(S_SPLASH, 0.7f, 0.7f, 0.95f + frand() * 0.1f); lfc_ = fc2_; }       // wading in
                {   // footsteps: one for every stride of ground covered (not while attacking, rolling, climbing, etc.)
                    float md_ = sqrtf(jx_ * jx_ + jy_ * jy_), stride = speed < 3.0f ? 1.0f : (speed < 5.5f ? 1.5f : 2.0f);
                    if (md_ < 0.6f && md_ > 0.003f && pl.grounded && dodge_t < 0.0f && attack_t < 0.0f && visc_t < 0.0f && ix_t < 0.0f && lad_i < 0 && gun_t < 0.0f && heal_t < 0.0f && hurt_t < 0.0f && !flying) {
                        step_acc += md_;
                        if (step_acc >= stride) { step_acc -= stride; float v_ = speed < 3.0f ? 0.4f : (speed < 5.5f ? 0.65f : 0.85f); int fc_ = g_nftri ? floor_class_at(pl.x, pl.y, pl.z) : 0; snd_play_lr(fc_ == 2 && g_snd_nv[S_STEP_WATER] ? S_STEP_WATER : (fc_ == 1 && g_snd_nv[S_STEP_WOOD] ? S_STEP_WOOD : S_STEP), v_, v_, 0.9f + frand() * 0.2f); }
                    } else if (md_ <= 0.003f) step_acc = stride * 0.6f;
                }
                fall_px = pl.x; fall_py = pl.y; fall_pz = pl.z;
                if (!pl.grounded && lad_i < 0 && !flying) { if (pl.vz < fall_vz) fall_vz = pl.vz; if (pl.vz < -2.0f) fall_air = 1; }
                else {
                    if (fall_air && pl.grounded && lad_i < 0 && fall_vz < -1.0f && g_rl_drop != 1 && g_rl_dt <= 0.0f) {
                        float h_ = fall_vz * fall_vz / (2.0f * PL_GRAVITY);
                        if (fall_vz < -8.5f) { float v_ = -fall_vz / 16.0f; if (v_ > 1.0f) v_ = 1.0f; { int fcl_ = g_nftri ? floor_class_at(pl.x, pl.y, pl.z) : 0; if (fcl_ == 2 && g_snd_nv[S_SPLASH]) snd_play_lr(S_SPLASH, v_ + 0.3f, v_ + 0.3f, 0.95f); else snd_play_lr(fcl_ == 1 && g_snd_nv[S_STEP_WOOD] ? S_STEP_WOOD : S_STEP, v_, v_, 0.72f); } }       // landing
                        if (h_ > FALL_SAFE) { float d_ = h_ > FALL_LETHAL ? HP_MAX * 10.0f : HP_MAX * 0.999f * FALL_SCALE * fminf(1.0f, (h_ - FALL_SAFE) / (FALL_MAXNL - FALL_SAFE)) * fall_weight(); hp -= d_; rally += d_; rally_wait = RALLY_GRACE; g_shake = 0.35f + d_ * 0.01f; pending_hurt = 1; snd_play(S_PLAYER_HURT, 1.0f); }
                    }
                    fall_air = 0; fall_vz = 0.0f;
                }
            }
            if ((!strcasecmp(cur_map, "deepsewers") || !strcasecmp(cur_map, "poisonchannel")) && dead_t < 0.0f && !flying && pl.z < world.minz - 2.5f) { hp = 0.0f; say("YOU FELL"); }      // kill_plane: falling off the walkway into the void is a death, not a long fall
            {   // floor_rescue: no floor under you for a moment, or a long way below the last place you stood safely: back to that place (not in the sewers, where falling is a death)
                static float sf_x, sf_y, sf_z, sg_t, void_t; static int sf_ok; static char sf_map[40];
                if (strcmp(sf_map, cur_map)) { snprintf(sf_map, sizeof sf_map, "%s", cur_map); sf_ok = 0; sg_t = 0.0f; void_t = 0.0f; }
                if (pl.grounded && lad_i < 0 && !flying && dead_t < 0.0f && fade_st == 0) { sg_t += dt; if (sg_t > 0.5f) { sf_x = pl.x; sf_y = pl.y; sf_z = pl.z; sf_ok = 1; } } else sg_t = 0.0f;
                if (sf_ok && !pl.grounded && lad_i < 0 && !flying && dead_t < 0.0f && fade_st == 0 && strcasecmp(cur_map, "deepsewers") && strcasecmp(cur_map, "poisonchannel")) {
                    float fz_; int below_ = cw_floor(&world, pl.x, pl.y, pl.z + 0.3f, &fz_);
                    if (!below_ || pl.z < sf_z - 12.0f) void_t += dt; else void_t = 0.0f;
                    if (void_t > 0.4f) { char t_[120]; snprintf(t_, sizeof t_, "floor rescue in %s: fell from %.1f %.1f %.1f, put back", cur_map, pl.x, pl.y, pl.z); maplog("%s%s", t_, ""); pl.x = sf_x; pl.y = sf_y; pl.z = sf_z + 0.1f; pl.vz = 0; pl.grounded = 0; void_t = 0.0f; fall_air = 0; fall_vz = 0.0f; say("BACK ON THE FLOOR"); }
                } else void_t = 0.0f;
            }
            if (pl.z < world.minz - 30.0f) {                     // fell out of the world
                pl.x = spawnX; pl.y = spawnY; pl.z = spawnZ - 0.9f; pl.vz = 0; pl.grounded = 0;
            }
            if (jump_t >= 0.0f) { jump_t += dt; if (dead_t >= 0.0f || hurt_t >= 0.0f || lad_i >= 0 || flying) jump_t = -1.0f; else if (pl.grounded && jump_t > 0.12f) { jump_t = -1.0f; if (a_jen >= 0) { jland_t = 0.0f; snd_play_lr(S_STEP, 0.7f, 0.7f, 0.9f); } } }      // player_jump: landed
            if (jland_t >= 0.0f) { jland_t += dt; if (a_jen < 0 || jland_t >= H.anim[a_jen].nf / H.anim[a_jen].fps * 0.85f || dead_t >= 0.0f || hurt_t >= 0.0f || dodge_t >= 0.0f || attack_t >= 0.0f) jland_t = -1.0f; }
            if (hunter_ok) {
                // --- Hunter: turn toward travel (or the camera while strafing), pick the animation, crossfade
                if (dodge_t < 0.0f && attack_t < 0.0f && hurt_t < 0.0f && gun_t < 0.0f && !flame_on && visc_t < 0.0f && ix_t < 0.0f && lad_i < 0 && (strafe || moving)) {
                    float target = strafe ? (locked ? lock_ang : yaw) : atan2f(my, mx), dlt = target - face;
                    while (dlt >  3.14159265f) dlt -= 6.28318531f;
                    while (dlt < -3.14159265f) dlt += 6.28318531f;
                    float step = TURN_SPEED * dt;
                    face += dlt > step ? step : (dlt < -step ? -step : dlt);
                }
                int want = a_cur; float ref = 0.0f;
                if (dodge_t < 0.0f && attack_t < 0.0f && hurt_t < 0.0f) {
                    if (!moving) want = (w2h_open_ && a_idle2h >= 0) ? a_idle2h : (a_idle >= 0 ? a_idle : a_cur);
                    else if (sprinting) { want = a_sprint; ref = SPRINT_SPEED; if (w2h_open_ && a_sprint2h >= 0) want = a_sprint2h; }
                    else {
                        int walk = speed == WALK_SPEED;
                        int sec = 0;
                        if (strafe) sec = ((int)floorf(atan2f(lr, lf) / 0.78539816f + 0.5f) + 8) % 8;
                        want = walk ? a_walk8[sec] : a_run8[sec];
                        if (want < 0) want = walk ? a_walk : a_run;           // missing directional anim: use the forward one
                        if (want < 0) want = a_run >= 0 ? a_run : a_cur;
                        ref = walk ? WALK_SPEED : RUN_SPEED;
                        if (w2h_open_ && a_run2h >= 0) want = a_run2h;
                        if (w2h_open_ && walk && a_walk2h >= 0) want = a_walk2h;      /* walking with the opened two-hander: its own walk, not the run played slowly */
                    }
                }
                if (!g_lay_ok && wr_axe_ && xform_t >= 0.0f && a_2htr >= 0) { want = a_2htr; ref = 0.0f; }
                if (!g_lay_ok && chg_t >= 0.0f && chg_i >= 0 && hv_chg[chg_i] >= 0 && dodge_t < 0.0f && hurt_t < 0.0f) { want = hv_chg[chg_i]; ref = 0.0f; }
                if (!g_lay_ok && heal_t >= 0.0f && a_heal >= 0 && dodge_t < 0.0f && attack_t < 0.0f && hurt_t < 0.0f) { want = a_heal; ref = 0.0f; }
                if (gun_t >= 0.0f && a_shoot >= 0) { want = a_shoot; ref = 0.0f; }
                if (flame_on && (a_flame >= 0 || a_shoot >= 0)) {
                    want = a_flame >= 0 ? a_flame : a_shoot; ref = 0.0f;
                    if (moving && a_flame >= 0) {                                    // walking while spraying: the sprayer's own walk set (F B L R relative to where he faces)
                        float rel = atan2f(my, mx) - face; while (rel > 3.14159265f) rel -= 6.28318531f; while (rel < -3.14159265f) rel += 6.28318531f;
                        int d_ = fabsf(rel) < 0.785f ? 0 : (fabsf(rel) > 2.356f ? 1 : (rel > 0.0f ? 2 : 3));
                        if (a_fl_mv[d_] >= 0) { want = a_fl_mv[d_]; ref = WALK_SPEED; }
                    }
                }
                if (visc_t >= 0.0f && a_visc >= 0) { want = a_visc; ref = 0.0f; }
                if (pstag_t >= 0.0f && a_pcnt >= 0) { want = (pvis_t >= 0.0f && a_pvis >= 0) ? a_pvis : a_pcnt; ref = 0.0f; }
                if (g_wl_hold && pstag_t >= 0.0f && a_wlg_s >= 0) { want = (pstag_t < H.anim[a_wlg_s].nf / H.anim[a_wlg_s].fps || a_wlg_l < 0) ? a_wlg_s : a_wlg_l; ref = 0.0f; }
                if (ix_t >= 0.0f && ix_anim >= 0) { want = ix_anim; ref = 0.0f; }
                if (jump_t >= 0.0f && a_jst >= 0) { want = a_jst; ref = 0.0f; } else if (jland_t >= 0.0f && a_jen >= 0) { want = a_jen; ref = 0.0f; }      // player_jump
                if (lad_i >= 0) {
                    int la = lad_ph == 0 ? lad_anim : (lad_ph == 2 ? a_ltop : (lad_dir != 0 ? a_lup : (a_lidle >= 0 ? a_lidle : a_lup)));
                    if (la >= 0) { want = la; ref = 0.0f; }
                }
                if (dead_t >= 0.0f && a_death >= 0) { want = a_death; ref = 0.0f; }
                if (want != a_cur) {
                    blend_len = H.anim[a_cur].loop ? ANIM_BLEND : 0.30f;      // ease out of a one-shot (attack / roll / hurt) more gently
                    a_prev = a_cur; t_prev = t_cur; a_cur = want; t_cur = 0.0f; blend = 1.0f; if (want == a_heal && heal_bt && a_heal >= 0) t_cur = H.anim[a_heal].nf / H.anim[a_heal].fps * 0.97f;
                }
                if (lad_cut) { blend = 0.0f; lad_cut = 0; }          // the pose height changed under him: no crossfade from the old pose
                float rate = 1.0f;                                          // stride follows ground speed
                if (ref > 0.0f) rate = speed / ref;
                else if (wr_axe_ && xform_t >= 0.0f && a_cur == a_2htr && a_2htr >= 0) rate = xform_to ? 1.3f : -1.3f;
                else if (a_cur == atk_anim && atk_anim >= 0) { rate = (H.anim[atk_anim].nf / H.anim[atk_anim].fps) / attack_dur; if (atk_rev) rate = -rate; }
                else if (a_cur == a_heal && a_heal >= 0 && heal_t >= 0.0f) rate = (H.anim[a_heal].nf / H.anim[a_heal].fps) / heal_dur * (heal_bt ? -1.0f : 1.0f);
                else if (flame_on && a_cur == a_shoot && a_flame < 0) { float ln_ = H.anim[a_shoot].nf / H.anim[a_shoot].fps; rate = t_cur < ln_ * GUN_FIRE_AT ? GUN_SPEED : 0.0f; }      // no sprayer animations yet: hold the pistol's firing pose
                else if (a_cur == a_shoot && gun_t >= 0.0f) rate = GUN_SPEED;
                else if (a_cur == a_visc && visc_t >= 0.0f) rate = VISC_SPEED;
                else if (pvis_t >= 0.0f && a_cur == a_pvis && pstag_t >= 0.0f) rate = 1.0f;
                else if (a_cur == a_pcnt && a_pcnt >= 0 && pstag_t >= 0.0f && !g_pvisc_go) rate = 0.6f;       // reeling plays forward, a little slower, until he arrives (no rocking back)
                else if (lad_i >= 0 && a_cur == a_lup) rate = (float)lad_dir * (((pad.buttons & SCE_CTRL_CIRCLE) && lad_dir < 0) ? 2.0f : 1.0f);
                else if (a_cur == dodge_anim && dodge_anim >= 0) rate = (H.anim[dodge_anim].nf / H.anim[dodge_anim].fps) / dodge_dur;
                t_cur += dt * rate; t_prev += dt;
                if (jump_t >= 0.0f && a_cur == a_jst && a_jst >= 0) { float jl_ = H.anim[a_jst].nf / H.anim[a_jst].fps - 0.03f; if (t_cur > jl_) t_cur = jl_; }      // player_jump: hold the last pose while airborne
                if (dead_t >= 0.0f && a_death >= 0 && a_cur == a_death) { float dd = H.anim[a_death].nf / H.anim[a_death].fps - 0.03f; if (t_cur > dd) t_cur = dd; }     // stay on the floor
                if (blend > 0.0f) { blend -= dt / blend_len; if (blend < 0.0f) blend = 0.0f; }
                // --- third-person camera: orbit around his head, pulled in front of walls
                { float kd_ = dt * 5.0f; if (kd_ > 1.0f) kd_ = 1.0f; g_cam_lag[0] -= g_cam_lag[0] * kd_; g_cam_lag[1] -= g_cam_lag[1] * kd_; if (fabsf(g_cam_lag[0]) > 1.5f) g_cam_lag[0] = g_cam_lag[0] > 0 ? 1.5f : -1.5f; if (fabsf(g_cam_lag[1]) > 1.5f) g_cam_lag[1] = g_cam_lag[1] > 0 ? 1.5f : -1.5f; }
                float tgt[3] = { pl.x + g_cam_lag[0], pl.y + g_cam_lag[1], pl.z + CAM_HEIGHT };
                float dir[3] = { -fx, -fy, -fz }, th;
                static float az_ = -1.0f; if (az_ < 0.0f) { az_ = 0.38f; FILE *zf_ = fopen("ux0:data/bbpsx/aimzoom.txt", "r"); if (zf_) { float v_; if (fscanf(zf_, "%f", &v_) == 1 && v_ >= 0.15f && v_ <= 1.0f) az_ = v_; fclose(zf_); } }      // aimzoom.txt: free-aim camera distance as a fraction of the normal one (default 0.38)
                float cd_ = g_aim ? CAM_DIST * az_ : CAM_DIST;      // free_aim: closer, over the right shoulder
                if (g_aim) { float sh_ = g_lefty ? -0.38f : 0.38f; tgt[0] += (sinf(yaw)) * sh_; tgt[1] += (-cosf(yaw)) * sh_; tgt[2] += 0.1f; }
                float want_d = cd_;
                if (cw_raycast(&world, tgt, dir, cd_ + 0.3f, &th)) { want_d = th - 0.3f; if (want_d < 0.4f) want_d = 0.4f; }
                if (want_d < cam_dist) cam_dist = want_d;                  // snap in
                else cam_dist += (want_d - cam_dist) * (dt * 6.0f > 1.0f ? 1.0f : dt * 6.0f);   // ease out
                ex = tgt[0] + dir[0] * cam_dist; ey = tgt[1] + dir[1] * cam_dist; ez = tgt[2] + dir[2] * cam_dist;
                g_cam_e[0] = ex; g_cam_e[1] = ey; g_cam_e[2] = ez; g_cam_f[0] = fx; g_cam_f[1] = fy; g_cam_f[2] = fz;
            } else {
                ex = pl.x; ey = pl.y; ez = pl.z + PL_EYE;
            }
            if (g_mono) { ex = pl.x + fx * 0.15f; ey = pl.y + fy * 0.15f; ez = pl.z + PL_EYE; g_cam_e[0] = ex; g_cam_e[1] = ey; g_cam_e[2] = ez; g_cam_f[0] = fx; g_cam_f[1] = fy; g_cam_f[2] = fz; }      // monocular: first person
        }
        if (g_cut_t >= 0.0f) cut_cam(&ex, &ey, &ez, &fx, &fy, &fz);      // night_cut
        {   // hd_intro: the sequence's camera is a 35.6 degree (horizontal) lens, the game's is 70 vertical
            static float fov_cur_ = 35.0f; float want_ = (g_cut_t >= 0.0f && g_cut_hd) ? atanf(tanf(17.8f * 0.0174533f) * (float)RES_H / (float)RES_W) * 57.29578f : 35.0f;
            if (fabsf(want_ - fov_cur_) > 0.001f) {
                fov_cur_ = want_; float n_ = g_near, f_ = 80.0f, t_ = n_ * tanf(want_ * 3.14159265f / 180.0f), r_ = t_ * ((float)RES_W / (float)RES_H);
                glMatrixMode(GL_PROJECTION); glLoadIdentity(); glFrustum(-r_, r_, -t_, t_, n_, f_); frustum_mat(projM, -r_, r_, -t_, t_, n_, f_); glMatrixMode(GL_MODELVIEW);
            }
        }
        if (g_shake > 0.0f) { float a_ = g_shake * (g_vshake ? 0.06f : g_shake * 0.075f); ex += (frand() - 0.5f) * 2.0f * a_; ey += (frand() - 0.5f) * 2.0f * a_; ez += (frand() - 0.5f) * 2.0f * a_; }

        uint64_t prof_t1 = sceKernelGetProcessTimeWide(); g_prof[0] += (double)(prof_t1 - prof_f0);
        GIF("before_draw");
        if (g_lowfb) { glBindFramebuffer(GL_FRAMEBUFFER, g_fbo); glViewport(0, 0, g_r3w, g_r3h); }
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        if (hunter_ok) {
            CUR = &HUNT;
            H.show_pistol = 1;                                          // the pistol is always in his left hand (like the cleaver in the right)
            if (H.nWA) {                                                // the cleaver's own animation (transform / idle)
                wt += dt;
                if (xform_t >= 0.0f) {
                    xform_t += dt;
                    if (xform_t >= xform_dur) { xform_t = -1.0f; cl_open = xform_to; int idl = cl_open ? wa_oidle : wa_cidle; if (idl >= 0) { wa_cur = idl; wt = 0.0f; } else wt = 999.0f; }
                }
                if (wr_axe_) H.wset = 0; else weapon_sample(wa_cur, wt);
                if (g_va_tr >= 0) {                                              // whip form with its own baked animation: shown for the whole transform
                    g_cane_open = xform_t >= 0.0f || cl_open;
                    if (g_cane_open && wpn_r() == 10) {
                        if (xform_t >= 0.0f) cane_vanim_blend(xform_to ? xform_t / xform_dur : 1.0f - xform_t / xform_dur);
                        else cane_vanim_blend(1.0f);
                        if (xform_t < 0.0f) { static float wclk = 0.0f; wclk += dt; float ph = attack_t >= 0.0f ? attack_t / attack_dur : 0.0f; float env = attack_t >= 0.0f ? sinf(3.1416f * (ph > 1.0f ? 1.0f : ph)) : 0.0f; cane_whip_wave(ph, 0.45f * env, 0.03f, wclk); }
                    }
                } else g_cane_open = xform_t >= 0.0f ? (xform_to ? xform_t >= 0.5f * xform_dur : xform_t < 0.5f * xform_dur) : cl_open;
            }
            if (g_cut_t >= 0.0f && g_cut_hd && g_hd_anim >= 0) { a_prev = -1; a_cur = g_hd_anim; t_cur = g_cut_t; blend = 0.0f; pl.x = g_hd_ox; pl.y = g_hd_oy; pl.z = g_hd_oz; face = g_hd_yaw; }      // hd_intro: you lie there and get up, in step with the camera
            else if (g_hd_rel) { g_hd_rel = 0; a_prev = -1; a_cur = a_idle >= 0 ? a_idle : 0; t_cur = 0.0f; blend = 0.0f; }
            { int ml_sway_ = 0, ml_run_ = 0;   // the upper-body action layer (charge wind-up, the axe's grip): keeps the legs on walk / run
                int act = -1;
                if (chg_t >= 0.0f && chg_i >= 0 && hv_chg[chg_i] >= 0) act = hv_chg[chg_i]; else if (wr_axe_ && xform_t >= 0.0f && a_2htr >= 0) act = a_2htr; else if ((toni_t >= 0.0f || heal_t >= 0.0f) && a_heal >= 0) act = a_heal;
                ml_sway_ = 0; ml_run_ = 0;
                if (g_lay_ok && act >= 0) {
                    if (act != lay_act) { lay_act = act; t_act = ((act == a_2htr && !xform_to) || (act == a_heal && heal_bt)) ? (H.anim[act].nf - 1) / H.anim[act].fps : 0.0f; }
                    else { t_act += dt * (act == a_2htr ? (xform_to ? 1.3f : -1.3f) : ((act == a_heal && heal_bt) ? -1.0f : 1.0f)); if (ml_sway_) { float ln_ = H.anim[act].nf / H.anim[act].fps; t_act = (0.45f + 0.12f * sinf(g_glow_t * 2.2f)) * ln_; } }
                    if (t_act < 0.0f) t_act = 0.0f; lay_w += dt * 8.0f; if (lay_w > 1.0f) lay_w = 1.0f;
                } else if (lay_w > 0.0f) { lay_w -= dt * 8.0f; if (lay_w <= 0.0f) { lay_w = 0.0f; lay_act = -1; } }
                if (g_lay_ok && lay_act >= 0 && lay_w > 0.0f) {
                    size_t per_ = (size_t)(H.nB + H.nAt) * 12;
                    hunter_pose(a_cur, t_cur, a_prev, t_prev, blend); memcpy(lay_loco, H.pose, per_ * sizeof(float));
                    hunter_pose(lay_act, t_act, a_cur, t_cur, 1.0f - lay_w);
                    hunter_layer_mix(lay_loco);
                } else hunter_pose(a_cur, t_cur, a_prev, t_prev, blend);
            }
            {   /* moon_hold: the Moonlight Sword is held the way he holds it when walking, whatever he is doing between swings: the hand is turned about the palm so the blade points where it does in the walk (a little below level, a touch out to the right) */
                static float mg_ = 0.0f, mh_[3] = { 14.0f, 0.0f, 1.0f }; static int mh_on_, mh_ld_;
                if (!mh_ld_) { mh_ld_ = 1; FILE *f_ = fopen("ux0:data/bbpsx/moon_hold.txt", "r"); if (f_) { float a1_, a2_, a3_; if (fscanf(f_, "%f %f %f", &a1_, &a2_, &a3_) == 3) { mh_[0] = a1_; mh_[1] = a2_; mh_[2] = a3_; mh_on_ = 1; } fclose(f_); } { char t_[100]; snprintf(t_, sizeof t_, "moon_hold: %s, pitch %.0f yaw %.0f sway %.1f", mh_on_ ? "on" : "off (no moon_hold.txt)", mh_[0], mh_[1], mh_[2]); maplog("%s%s", t_, ""); } }      /* (off unless moon_hold.txt is on the card: the sword's own angle in the hand comes from weapons.bin) */
                int mok_ = mh_on_ && hunter_ok && wpn_r() == 15 && !g_hide_wpn && !w2h_open_ && attack_t < 0.0f && hurt_t < 0.0f && dodge_t < 0.0f && xform_t < 0.0f && heal_t < 0.0f && toni_t < 0.0f && gun_t < 0.0f && visc_t < 0.0f && ix_t < 0.0f && dead_t < 0.0f && lad_i < 0 && pstag_t < 0.0f && chg_t < 0.0f && !flame_on;
                { int rn_ = (a_cur == a_run); for (int k_ = 0; k_ < 8; k_++) if (a_cur == a_run8[k_]) rn_ = 1; if (rn_ && a_cur >= 0) mok_ = 0; }      /* (the run is left as it is) */
                mg_ += ((mok_ ? 1.0f : 0.0f) - mg_) * fminf(1.0f, dt * 8.0f);
                if (mg_ > 0.002f && H.wbone >= 0 && (uint32_t)H.wbone < H.nB) {
                    float *M_ = H.pose + (size_t)H.wbone * 12;
                    float hp_ = (mh_[0] + 7.0f * mh_[2] * sinf(g_glow_t * 3.4f)) * 0.0174533f, hy_ = (mh_[1] + 9.0f * mh_[2] * sinf(g_glow_t * 2.5f + 1.0f)) * 0.0174533f;
                    const float tg_[3] = { cosf(hp_) * cosf(hy_), cosf(hp_) * sinf(hy_), sinf(hp_) };
                    const float ab_[3] = { 0.98425f, -0.00953f, 0.17651f }, pr_[3] = { 0.08f, 0.46f, 0.975f };
                    float cu_[3] = { M_[0]*ab_[0] + M_[1]*ab_[1] + M_[2]*ab_[2], M_[4]*ab_[0] + M_[5]*ab_[1] + M_[6]*ab_[2], M_[8]*ab_[0] + M_[9]*ab_[1] + M_[10]*ab_[2] };
                    float kx_ = cu_[1]*tg_[2] - cu_[2]*tg_[1], ky_ = cu_[2]*tg_[0] - cu_[0]*tg_[2], kz_ = cu_[0]*tg_[1] - cu_[1]*tg_[0], ks_ = sqrtf(kx_*kx_ + ky_*ky_ + kz_*kz_), kc_ = cu_[0]*tg_[0] + cu_[1]*tg_[1] + cu_[2]*tg_[2];
                    if (ks_ > 1e-4f) {
                        float th_ = atan2f(ks_, kc_) * mg_, c_ = cosf(th_), sn_ = sinf(th_), nx_ = kx_ / ks_, ny_ = ky_ / ks_, nz_ = kz_ / ks_, v_ = 1.0f - c_;
                        float Q_[9] = { c_ + nx_*nx_*v_, nx_*ny_*v_ - nz_*sn_, nx_*nz_*v_ + ny_*sn_,  ny_*nx_*v_ + nz_*sn_, c_ + ny_*ny_*v_, ny_*nz_*v_ - nx_*sn_,  nz_*nx_*v_ - ny_*sn_, nz_*ny_*v_ + nx_*sn_, c_ + nz_*nz_*v_ };
                        float A_[9] = { M_[0], M_[1], M_[2], M_[4], M_[5], M_[6], M_[8], M_[9], M_[10] }, R_[9], t_[3] = { M_[3], M_[7], M_[11] };
                        float p0_[3] = { A_[0]*pr_[0] + A_[1]*pr_[1] + A_[2]*pr_[2] + t_[0], A_[3]*pr_[0] + A_[4]*pr_[1] + A_[5]*pr_[2] + t_[1], A_[6]*pr_[0] + A_[7]*pr_[1] + A_[8]*pr_[2] + t_[2] };
                        for (int r_ = 0; r_ < 3; r_++) for (int q_ = 0; q_ < 3; q_++) R_[r_*3+q_] = Q_[r_*3]*A_[q_] + Q_[r_*3+1]*A_[3+q_] + Q_[r_*3+2]*A_[6+q_];
                        for (int r_ = 0; r_ < 3; r_++) { M_[r_*4] = R_[r_*3]; M_[r_*4+1] = R_[r_*3+1]; M_[r_*4+2] = R_[r_*3+2]; M_[r_*4+3] = p0_[r_] - (R_[r_*3]*pr_[0] + R_[r_*3+1]*pr_[1] + R_[r_*3+2]*pr_[2]); }
                    }
                }
            }
            g_axe2h = w2h_open_;
            if (wpn_r() == 15 && hunter_ok && !g_hide_wpn) {      /* moonlight_sword: the blade glows (brighter in both hands), and the wave leaves it part way through the swing */
                float A_[3], B_[3]; { static const float qa_[2][3] = { { 0.35f, 0.442f, 1.005f }, { 0.35f, 0.442f, 1.005f } }, qb_[2][3] = { { 1.10f, 0.435f, 1.120f }, { 1.25f, 0.436f, 1.145f } }; char_pt(&HUNT, pl.x, pl.y, pl.z, face, qa_[cl_open ? 1 : 0], A_); char_pt(&HUNT, pl.x, pl.y, pl.z, face, qb_[cl_open ? 1 : 0], B_); }      /* (the glow sits on the sword's own blade: the blade ends the rest of the code uses belong to another weapon) */
                static float gt_[2] = { 0.6f, 0.6f }; static int gt_ld_; if (!gt_ld_) { gt_ld_ = 1; FILE *gf_ = fopen("ux0:data/bbpsx/moon_glow.txt", "r"); if (gf_) { float a1_, a2_; if (fscanf(gf_, "%f %f", &a1_, &a2_) == 2) { gt_[0] = a1_; gt_[1] = a2_; } fclose(gf_); } }      /* (moon_glow.txt: where along the blade the glow sits, 0 = guard, 1 = tip: one-handed, then two-handed) */
                { float t_ = gt_[cl_open ? 1 : 0]; glow_add_w(A_[0] * (1.0f - t_) + B_[0] * t_, A_[1] * (1.0f - t_) + B_[1] * t_, A_[2] * (1.0f - t_) + B_[2] * t_, cl_open ? 1.1f + 0.1f * sinf(g_glow_t * 6.0f) : 0.5f, 1); }
                if (g_ml_fire && cl_open && attack_t >= 0.0f && attack_t > attack_dur * 0.38f) { g_ml_fire = 0; g_ml_dmg = CLEAVER_DMG_OPEN * wpn_rmult() * 0.9f; thr_launch(6, &pl, face, lock_idx); snd_play_lr(S_W_TONI_ACT, 0.7f, 0.7f, 1.45f); g_nx_dly = (int)(SND_RATE * 0.05f); snd_play_lr(S_SWING_HEAVY, 0.6f, 0.6f, 0.7f);      /* own_sounds: a bright ring over a slow, heavy sweep */ maplog("moonlight: wave thrown%s%s", "", ""); }
            }
            if (attack_t < 0.0f && since_atk > 0.6f) g_ml_fire = 0;
            axe_slide(dt);
            { float tg_ = (wpn_r() == 15 && w2h_open_ && hunter_ok && heal_t < 0.0f) ? 1.0f : 0.0f; g_ik2h_w += (tg_ - g_ik2h_w) * fminf(1.0f, dt * 9.0f); if (g_ik2h_w < 0.01f) g_ik2h_w = 0.0f; if (tg_ > 0.5f && g_ik2h_w > 0.99f) g_ik2h_w = 1.0f; g_ik2h = g_ik2h_w > 0.0f ? 1 : 0; }      /* moon_heal: drinking a vial, the left hand lets go of the hilt (the normal heal animation plays) and takes it again after, a fade in each direction */      /* two-handed Moonlight Sword: the left hand goes to the hilt */
            hunter_skin(); g_ik2h = 0;
            if (!flying) { cb_gate_update(&pl, dt); cb_gate_wall(&pl); gb_gate_update(&pl, dt); gb_gate_wall(&pl); gh_gate_update(&pl, dt); gh_gate_wall(&pl); }      // the Cleric Beast's fog gate (this map has no enemies yet, so it can't live in the enemy block)
            if (g_nbrk && !flying && dead_t < 0.0f) {      // breakables: a swing, a roll or a punch breaks barrels
                if (attack_t >= 0.0f) { float f_ = attack_t / attack_dur; if (f_ > 0.2f && f_ < 0.75f) { if (wpn_r() < 0 || wpn_r() == 3) brk_point(pl.x + cosf(face) * 0.9f, pl.y + sinf(face) * 0.9f, pl.z + 0.9f, 0.35f, pl.x, pl.y); else { float A_[3], B_[3]; char_blade(&HUNT, pl.x, pl.y, pl.z, face, A_, B_); brk_swing(A_, B_, pl.x, pl.y); } } }
                if (dodge_t >= 0.0f && dodge_t < dodge_dur * 0.85f) brk_point(pl.x, pl.y, pl.z + 0.7f, 0.5f, pl.x - cosf(face), pl.y - sinf(face));
                if (spin_on && attack_t >= 0.0f) brk_point(pl.x, pl.y, pl.z + 0.8f, 2.2f, pl.x, pl.y);      // the axe's spin
            }
            if (en_ok && !flying) {
                boss_wall(&pl);
                int invuln = hurt_t >= 0.0f || visc_t >= 0.0f || ix_t >= 0.0f || (dodge_t >= 0.0f && dodge_t < dodge_dur * 0.65f);      // ix_t: opening a door / pulling a switch plays out in full, nothing can interrupt it
                if (spin_on && attack_t >= 0.0f && a_2hspin >= 0) { int rots_ = (int)(attack_dur / 0.6f + 0.5f); if (rots_ < 1) rots_ = 1; int seg_ = (int)(attack_t / attack_dur * rots_); if (seg_ >= rots_) seg_ = rots_ - 1; if (seg_ != spin_seg) { spin_seg = seg_; memset(spin_hit, 0, sizeof spin_hit); } }      /* spin_rot: the hunter's own spin animation turns several times: every turn hits again (about one per 0.6 s of the animation) */
                g_hit_break = (atk_mult > 1.05f || spin_on) ? 1 : 0;      /* guard_break: charged, heavy, spin and mid-swing transform attacks (atk_mult above 1) knock a board aside */
                for (int i = 0; i < NUM_ENEMIES; i++) {
                    ECUR = &ENS[i];
                    if (spin_on && attack_t >= 0.0f && !spin_hit[i] && EN.state != E_DEAD) {          // the axe's spin: everything within reach all the way round
                        float f = attack_t / attack_dur, ex = EN.p.x - pl.x, ey = EN.p.y - pl.y, dd = sqrtf(ex * ex + ey * ey);
                        int sp_in_ = 0; if ((a_2hspin >= 0) ? (f > 0.04f && f < 0.97f) : (f > 0.15f && f < 0.85f)) { float SA_[3], SB_[3]; char_blade(&HUNT, pl.x, pl.y, pl.z, face, SA_, SB_); sp_in_ = blade_hits_h(SA_, SB_, EN.p.x, EN.p.y, EN.p.z, EN.hrad, EN.zlo, EN.zhi) || blade_hits_lockpts(SA_, SB_, i) || moon_blade_hit(SA_, SB_); }      /* spin_blade: only what the blade itself passes through is hit (it used to be everything within 2.9 m all the way round) */
                        if (sp_in_) {
                            spin_hit[i] = 1; last_hit = i;
                            float dmg_ = CLEAVER_DMG_OPEN * (wpn_r() == 15 ? 1.5f : 1.2f) * wpn_rmult(); enemy_hurt(dmg_); paper_bonus(dmg_);      /* (each enemy can only be hit once a turn, so each hit lands harder: 0.8 -> 1.2, the Moonlight Sword 1.5) */
                            { float g_ = dmg_ * RALLY_RATIO; if (g_ > rally) g_ = rally; hp += g_; rally -= g_; rally_ping_v(g_, 0.25f); }
                            if (EN.type != 4 && EN.state != E_DEAD && dd > 0.01f) { EN.vx = ex / dd * 7.0f; EN.vy = ey / dd * 7.0f; EN.state = E_HURT; EN.st = 0.0f; }     // smaller enemies are knocked back
                        }
                    }
                    // the cleaver against this enemy: the real blade (from the animated pose) must touch it during the swing
                    if (attack_t >= 0.0f && !swing_hit && EN.state != E_DEAD) {
                        float f = attack_t / attack_dur;
                        if (f > 0.2f && f < 0.75f) {
                            float A[3], B[3];
                            int trch_ = g_trch_anim >= 0 && atk_anim == g_trch_anim, fist_ = (wpn_r() < 0 || wpn_r() == 3 || trch_); int fist_hit = 0;      /* (torch_swing: the torch hits like a fist, in front of you) */
                            if (fist_) { float ex_ = EN.p.x - pl.x, ey_ = EN.p.y - pl.y, dd_ = sqrtf(ex_ * ex_ + ey_ * ey_); fist_hit = dd_ < 1.5f + EN.hrad && fabsf(wrap_pi(atan2f(ey_, ex_) - face)) < 1.0f && EN.p.z + EN.zhi > pl.z - 0.2f && EN.p.z + EN.zlo < pl.z + 2.0f; }
                            else char_blade(&HUNT, pl.x, pl.y, pl.z, face, A, B);
                            if (fist_ ? fist_hit : (blade_hits_h(A, B, EN.p.x, EN.p.y, EN.p.z, EN.hrad, EN.zlo, EN.zhi) || blade_hits_lockpts(A, B, i) || moon_blade_hit(A, B))) { swing_hit = 1; last_hit = i; if (trch_) torch_hit_fx(); if (!fist_) { g_lb_pt[0] = A[0] * 0.3f + B[0] * 0.7f; g_lb_pt[1] = A[1] * 0.3f + B[1] * 0.7f; g_lb_pt[2] = A[2] * 0.3f + B[2] * 0.7f; g_lb_pt_ok = 1; } /* limb_break: where the blade was */ enemy_hurt((cl_open && (wpn_r_xform() || wpn_r() == 1) ? CLEAVER_DMG_OPEN : CLEAVER_DMG) * wpn_rmult() * atk_mult); paper_bonus((cl_open && (wpn_r_xform() || wpn_r() == 1) ? CLEAVER_DMG_OPEN : CLEAVER_DMG) * wpn_rmult() * atk_mult); if (atk_mult > 1.2f) { g_shake = 0.3f; if (EN.type != 4 && !EN_NPC(EN.type) && EN.state != E_DEAD && EN.hp > 0.0f && fabsf(wrap_pi(EN.face - atan2f(pl.y - EN.p.y, pl.x - EN.p.x))) > 2.0f) { enemy_stagger(); snd_play(S_PARRY, 0.7f); g_shake = 0.4f; } } { float g_ = (cl_open && (wpn_r_xform() || wpn_r() == 1) ? CLEAVER_DMG_OPEN : CLEAVER_DMG) * wpn_rmult() * atk_mult * RALLY_RATIO; if (g_ > rally) g_ = rally; hp += g_; rally -= g_; rally_ping_v(g_, 0.25f); /* quiet rally: hitting back wins health back */ } }
                        }
                    }
                    g_pl_windup = (attack_t >= 0.0f && attack_t < attack_dur * 0.85f);       // swinging only: he can't stagger you while you drink g_pl_stagged = pstag_t >= 0.0f;
                    uint64_t pe0_ = sceKernelGetProcessTimeWide();
                    float d = enemy_update(dt, &pl, invuln) * (g_ng > 0 && !EN_NPC(EN.type) ? ng_dmm() : 1.0f); if (i == BS.idx && EN.type == 4) { bs_elem_tick(dt); d *= bs_elem_dmg(); } if (EN.type == 17 && EN.wch) wch_follow(); if (EN.type == 4 && gb_map() && i == BS.idx) { gb_bounce(dt, &pl); gb_table_follow(); }
                    if (EN_NPC(EN.type) && EN.type != 24 && !EN.hostile && EN.leave != 3 && !(EN.type == 23 && EN.leave == 0) && fabsf(pl.z - EN.p.z) < 1.5f) { float ex_ = pl.x - EN.p.x, ey_ = pl.y - EN.p.y, d_ = hypotf(ex_, ey_); if (d_ < 0.6f && d_ > 0.001f) { pl.x = EN.p.x + ex_ / d_ * 0.6f; pl.y = EN.p.y + ey_ / d_ * 0.6f; } }      // eileen_npc: solid, you cannot walk through her
                    { double dd_ = (double)(sceKernelGetProcessTimeWide() - pe0_); g_prof[1] += dd_; if (rl_map()) g_prof_rm[(i == BS.idx) ? 0 : 1] += dd_; }
                    { static float sk_t[MAX_ENEMIES], sk_x[MAX_ENEMIES], sk_y[MAX_ENEMIES];      /* stuck_brk: a creature chasing you that stops getting anywhere because a barrel / crate is in the way smashes it */
                      if (i < MAX_ENEMIES && g_nbrk && EN.state == E_CHASE && !EN_NPC(EN.type) && EN.type != 4) {
                        sk_t[i] += dt;
                        if (sk_t[i] >= 0.7f) { float mv_ = hypotf(EN.p.x - sk_x[i], EN.p.y - sk_y[i]), pd_ = hypotf(pl.x - EN.p.x, pl.y - EN.p.y); sk_x[i] = EN.p.x; sk_y[i] = EN.p.y; sk_t[i] = 0.0f;
                            if (mv_ < 0.3f && pd_ > 1.8f) brk_point(EN.p.x + cosf(EN.face) * 0.9f, EN.p.y + sinf(EN.face) * 0.9f, EN.p.z + 0.7f, 1.3f, EN.p.x, EN.p.y); }
                      } else if (i < MAX_ENEMIES) { sk_t[i] = 0.0f; sk_x[i] = EN.p.x; sk_y[i] = EN.p.y; } }
                    if (g_mp_drain_req) { g_mp_drain_req = 0; if (hp > 1.0f) { cine_slow(0.7f, 0.4f); rally += hp - 1.0f; hp = 1.0f; rally_wait = 8.0f; g_flash = 1.0f; snd_play(S_PLAYER_HURT, 0.8f); } }      /* real_feel: the blood drain leaves 1 health; the rest stays winnable back for 8 s */
                    if (g_burn_dmg > 0.0f) { hp -= g_burn_dmg; rally += g_burn_dmg; rally_wait = RALLY_GRACE; snd_play(S_PLAYER_HURT, 0.5f); g_burn_dmg = 0.0f; }      // burning ground: no flinch
                    if (d >= 40.0f && BS.fight) { cine_slow(0.16f, 0.18f); if (g_shake < 0.7f) g_shake = 0.7f; }      /* boss_cine: a heavy blow from a boss stops the world for a moment */
                    if (d > 0.0f) { hp -= d; pending_hurt = 1; rally += d; rally_wait = RALLY_GRACE; blood_hit(pl.x, pl.y, pl.z + 1.0f, EN.p.x, EN.p.y, d, 1.1f); stain_add(4, 0.4f, 1.45f); snd_play(S_PLAYER_HURT, 1.0f);
                        if (g_pl_stag_req) {                           // his shot caught him mid-swing: he's staggered
                            g_pl_stag_req = 0; pending_hurt = 0; g_pstag_cd = PSTAG_COOLDOWN; attack_t = gun_t = heal_t = -1.0f; swing_hit = 1;
                            pstag_dur = 1.5f; pstag_t = 0.0f; pvis_t = -1.0f; g_pvisc_n = 0; g_pvisc_go = 0; pgo_seen = 0; g_pvisc_abort = 0;       // reeling until he arrives and strikes (7 s at most)
                             snd_play(S_PARRY, 1.2f); g_flash = 1.0f;
                        }
                        if (g_wl_grab_req) {                           // wl_grab: his grab holds you (no moving or attacking) while his gaze pours frenzy into you
                            g_wl_grab_req = 0; pending_hurt = 0; attack_t = gun_t = heal_t = -1.0f; swing_hit = 1;
                            pstag_dur = 2.6f; pstag_t = 0.0f; pvis_t = -1.0f; g_pvisc_n = 0; g_pvisc_go = 0; pgo_seen = 0; g_pvisc_abort = 0;
                            if (a_wlg_s >= 0) { g_wl_hold = 1; /* wlg_noflip: keep your facing (no flip); : face him once, then the animation turns you; no re-aiming every frame */ float sl_ = H.anim[a_wlg_s].nf / H.anim[a_wlg_s].fps; pstag_dur = sl_ + 1.8f; }      // wl_hold: the real grabbed animations (hunter_anims3.bin)
                            frenzy_add(25.0f); g_shake = 1.0f; g_flash = 0.6f;
                        }
                        if (g_pl_visc_hit) {                           // ...and he's caught him open: the visceral
                            g_pl_visc_hit = 0; pending_hurt = 0;
                            if (g_pvisc_n >= 2 && pstag_t >= 0.0f) { pstag_dur = pstag_t + 0.8f; EN.cool = EN.cool > 1.6f ? EN.cool : 1.6f; }       // his second blow is the last: you recover
                            else if (pstag_t >= 0.0f && a_pvis >= 0 && pvis_t < 0.0f) { float vl_ = H.anim[a_pvis].nf / H.anim[a_pvis].fps; if (vl_ > 2.4f) vl_ = 2.4f; EN.cool = EN.cool > 2.0f ? EN.cool : 2.0f; pvis_t = 0.0f; pstag_dur = pstag_t + vl_ + 0.05f; a_prev = a_cur; t_prev = t_cur; a_cur = a_pvis; t_cur = 0.0f; blend = 1.0f; blend_len = 0.12f; }       // the blow plays his visceral on you from the start
                            else if (pstag_t >= 0.0f && a_pvis < 0) pstag_dur = pstag_t + 0.9f; g_shake = 1.0f; g_vshake = 0; snd_play(S_VISC, 1.0f);
                            blood_explode(pl.x, pl.y, pl.z + 1.1f, EN.p.x, EN.p.y, 120, 5.2f, 0.5f);
                        } }
                    if (EN.type == 0 && !EN.fixed && EN.state == E_DEAD && EN.st > 6.0f) enemy_reset(i, pl.x, pl.y, pl.z);       // creatures stay dead until D-pad up
                    if (EN.state != E_DEAD) {                       // solid bodies: push the two apart (the level's walls fix any overlap next frame)
                        float bx = pl.x - EN.p.x, by = pl.y - EN.p.y, bd = sqrtf(bx * bx + by * by);
                        if (moon_shape_on()) { float ox_ = pl.x, oy_ = pl.y; moon_push(&pl.x, &pl.y, pl.z); g_cam_lag[0] -= (pl.x - ox_) * 0.8f; g_cam_lag[1] -= (pl.y - oy_) * 0.8f; }      /* moon_shape */
                        else if (bd < EN.bod && fabsf(pl.z - EN.p.z) < 1.5f) {
                            if (bd < 1e-3f) { bx = 1.0f; by = 0.0f; bd = 1.0f; }
                            float push = (EN.bod - bd) * 0.5f / bd;
                            pl.x += bx * push; pl.y += by * push; EN.p.x -= bx * push; EN.p.y -= by * push;
                        }
                        for (int j = 0; j < i; j++) {               // enemies don't stack on each other either
                            Enemy *o = &ENS[j]; if (o->state == E_DEAD) continue;
                            float ox = o->p.x - EN.p.x, oy = o->p.y - EN.p.y, od = sqrtf(ox * ox + oy * oy);
                            float br = EN.bod > o->bod ? EN.bod : o->bod;
                            if (od < br && fabsf(o->p.z - EN.p.z) < 1.5f) {
                                if (od < 1e-3f) { ox = 1.0f; oy = 0.0f; od = 1.0f; }
                                float push = (br - od) * 0.5f / od;
                                o->p.x += ox * push; o->p.y += oy * push; EN.p.x -= ox * push; EN.p.y -= oy * push;
                            }
                        }
                    }
                }
            }
        }

        TR("draw start");
        if (use_ps1) {
            float viewM[16], pv[16], wvp[16];
            look_at_mat(viewM, ex, ey, ez, fx, fy, fz);
            mat_mul(pv, projM, viewM);
            glUseProgram(ps1.prog);
            glUniform1i(ps1.tex, 0);
            glUniform4f(ps1.fogColor, FOGC(0), FOGC(1), FOGC(2), (g_sky_n > 0 && g_fog_on && !g_ps1_dith) ? 1.0f : 0.0f);      // fog_sky: with a sky, distant things fade out into it
            if (g_sky_n > 0 && g_fog_on && !g_ps1_dith) { glEnable(GL_BLEND);      /* fog_noblend: the dithered fog never needs blending (it was the cost of fog + shader on a sky map) */ glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); } else glDisable(GL_BLEND);
            glUniform2f(ps1.fogRange, (g_fog_on && !g_nohaze) ? FOG_START : 0.0f, (g_fog_on && !g_nohaze) ? 1.0f / (FOGV_END - FOG_START) : 0.0f);
            glUniform2f(ps1.snapHalf, snap_on ? SNAP_W * 0.5f : 0.0f, snap_on ? SNAP_H * 0.5f : 0.0f);
            glUniform1f(ps1.alphaCut, alpha_on ? 0.33f : -1.0f);
            glEnableVertexAttribArray(0);
            glEnableVertexAttribArray(1);
            if (!g_crackdbg) {      /* sky_export; also entered with no sky parts, so every map gets the moon (the walls hide it as they should) */
                static float skyP[16]; static int skyP_ok = 0;
                if (!skyP_ok) { float n_ = 0.5f, t_ = n_ * tanf(35.0f * 3.14159265f / 180.0f), r_ = t_ * ((float)RES_W / (float)RES_H); frustum_mat(skyP, -r_, r_, -t_, t_, n_, 60000.0f); skyP_ok = 1; }
                float sw[16]; mat_mul(sw, skyP, viewM);
                glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);
                glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, sw);
                glUniform2f(ps1.fogRange, 0.0f, 0.0f); glUniform2f(ps1.snapHalf, 0.0f, 0.0f); glUniform1f(ps1.alphaCut, -1.0f); glUniform2f(ps1.uvOffset, 0.0f, 0.0f); glUniform1f(ps1.affineAmt, 0.0f);
                for (int si = 0; si < g_sky_n; si++) {
                    glBindTexture(GL_TEXTURE_2D, (g_sky[si].tex2 && g_dream_day > 0.5f) ? g_sky[si].tex2 : g_sky[si].tex); glBindBuffer(GL_ARRAY_BUFFER, g_sky[si].vbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_sky[si].ibo);
                    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
                    { float tm_[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, ex - g_sky[si].cx, ey - g_sky[si].cy, ez - g_sky[si].cz, 1 }, sw2_[16]; mat_mul(sw2_, sw, tm_); glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, sw2_); }      /* sky_lock: the sky follows the eye, so it only turns with the view (like the moon) */
                    glDrawElements(GL_TRIANGLES, g_sky[si].ni, GL_UNSIGNED_SHORT, 0);
                }
                glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, sw);
                { { static float sa_ = -1000.0f; if (sa_ < -999.0f) { sa_ = 270.0f; FILE *sf_ = fopen("ux0:data/bbpsx/moon_blood_az.txt", "r"); if (sf_) { float v_; if (fscanf(sf_, "%f", &v_) == 1) sa_ = v_; fclose(sf_); } } g_moon_az = sa_; } }      /* every stage, the Gascoigne arena included: directly south (270 degrees = down the map's -y axis; moon_blood_az.txt on the card sets another bearing) */
                moon_draw(ex, ey, ez, (g_sky_n > 0 && g_fog_on && !g_ps1_dith));      /* moon: one fixed place in every sky */
                for (int si = 0; si < g_sky_n; si++) if (g_sky[si].sil) {      /* sky_sil: the building shapes again, over the moon, so it shows behind them */
                    glBindTexture(GL_TEXTURE_2D, g_sky[si].sil); glBindBuffer(GL_ARRAY_BUFFER, g_sky[si].vbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_sky[si].ibo);
                    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
                    { float tm_[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, ex - g_sky[si].cx, ey - g_sky[si].cy, ez - g_sky[si].cz, 1 }, sw2_[16]; mat_mul(sw2_, sw, tm_); glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, sw2_); }
                    glUniform1f(ps1.alphaCut, 0.5f); glDrawElements(GL_TRIANGLES, g_sky[si].ni, GL_UNSIGNED_SHORT, 0); glUniform1f(ps1.alphaCut, -1.0f);
                }
                glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, sw);
                glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE);
                glUniform2f(ps1.fogRange, (g_fog_on && !g_nohaze) ? FOG_START : 0.0f, (g_fog_on && !g_nohaze) ? 1.0f / (FOGV_END - FOG_START) : 0.0f);
                glUniform2f(ps1.snapHalf, snap_on ? SNAP_W * 0.5f : 0.0f, snap_on ? SNAP_H * 0.5f : 0.0f);
                glUniform1f(ps1.alphaCut, alpha_on ? 0.33f : -1.0f);
            }
            float fpl[6][4]; frustum_planes(pv, fpl); memcpy(g_fpl_prev, fpl, sizeof fpl); g_fpl_ok = 1; g_cull_drawn = 0; g_cull_total = (uint32_t)nChunks;
            TR("before bake"); if (!batched) bake_static(); TR("after bake");
            if (nChunks) {                                                        // baked static world: one draw per visible (cell, texture) chunk
                int lit_on = 0; if (lit_ok && g_lit_user) lit_on = lit_gather(ex, ey, ez) > 0 || g_lit_amb != 1.0f;      /* lit_steady: with the ambient changed the lit look must stay even when no light is near */ const PS1Shader *PA = &ps1, *PO = &ps1o;
                if (lit_on) for (int k_ = 0; k_ < 2; k_++) {      // light_shader: the lit programs get this frame's uniforms and lights
                    const PS1Shader *P_ = k_ ? &ps1oL : &ps1L; glUseProgram(P_->prog); glUniform1i(P_->tex, 0); glUniformMatrix4fv(P_->wvp, 1, GL_FALSE, pv);
                    glUniform4f(P_->fogColor, FOGC(0), FOGC(1), FOGC(2), 0.0f);      // the lit world fades into the same fog colour as the doors and people
                    glUniform2f(P_->fogRange, (g_fog_on && !g_nohaze) ? FOG_START : 0.0f, (g_fog_on && !g_nohaze) ? 1.0f / (FOGV_END - FOG_START) : 0.0f);
                    glUniform2f(P_->snapHalf, snap_on ? SNAP_W * 0.5f : 0.0f, snap_on ? SNAP_H * 0.5f : 0.0f);
                    if (!k_) glUniform1f(P_->alphaCut, alpha_on ? 0.33f : -1.0f);
                    for (int i_ = 0; i_ < 4; i_++) { glUniform4f(lit_u[k_][i_], g_Lp[i_][0], g_Lp[i_][1], g_Lp[i_][2], g_Lp[i_][3]); glUniform3f(lit_u[k_][4 + i_], g_Lc[i_][0], g_Lc[i_][1], g_Lc[i_][2]); }
                    glUniform1f(lit_u[k_][8], g_lit_amb);
                    glUseProgram(ps1.prog);
                }
                glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, pv);
                if (ps1o_ok) {      // opaque_fast: the cheap program gets the same per-frame uniforms
                    glUseProgram(ps1o.prog); glUniform1i(ps1o.tex, 0); glUniformMatrix4fv(ps1o.wvp, 1, GL_FALSE, pv);
                    glUniform4f(ps1o.fogColor, FOGC(0), FOGC(1), FOGC(2), (g_sky_n > 0 && g_fog_on && !g_ps1_dith) ? 1.0f : 0.0f);
                    glUniform2f(ps1o.fogRange, (g_fog_on && !g_nohaze) ? FOG_START : 0.0f, (g_fog_on && !g_nohaze) ? 1.0f / (FOGV_END - FOG_START) : 0.0f);
                    glUniform2f(ps1o.snapHalf, snap_on ? SNAP_W * 0.5f : 0.0f, snap_on ? SNAP_H * 0.5f : 0.0f);
                    glUseProgram(ps1.prog);
                }
                if (g_tbias != 0.0f) glEnable(GL_POLYGON_OFFSET_FILL); int lastTex = -2, lastClamp = -1, curO = 0, curL = 0;
                PA = &ps1; PO = &ps1o;
                for (int ci = 0; ci < nChunks; ci++) {
                    const Chunk *C = &chunks[ci];
                    if (!sph_visible(C->bc[0], C->bc[1], C->bc[2], C->br, fpl, ex, ey, ez, fx, fy, fz)) continue;
                    g_cull_drawn++;
                    int wantO = ps1o_ok && !chunk_slow(C), wantL = 0;
                    if (lit_on) {
                        if (g_lit_amb != 1.0f) wantL = 1;
                        else for (int k_ = 0; k_ < 4; k_++) if (g_Lp[k_][3] > 0.0f) { float dx_ = C->bc[0] - g_Lp[k_][0], dy_ = C->bc[1] - g_Lp[k_][1], dz_ = C->bc[2] - g_Lp[k_][2], R_ = g_Lp[k_][3] + C->br; if (dx_ * dx_ + dy_ * dy_ + dz_ * dz_ < R_ * R_) { wantL = 1; break; } }      // lit_fps: a chunk no light reaches looks the same with the plain, cheaper program
                    }
                    if (wantO != curO || wantL != curL) { curO = wantO; curL = wantL; const PS1Shader *Q_ = wantL ? (wantO ? &ps1oL : &ps1L) : (wantO ? &ps1o : &ps1); PA = wantL ? &ps1L : &ps1; PO = wantL ? &ps1oL : &ps1o; glUseProgram(Q_->prog); lastTex = -2; }
                    if (C->tex != lastTex || C->clamp != lastClamp) {
                        lastTex = C->tex; lastClamp = C->clamp; int has = C->tex >= 0;
                        if (g_tbias != 0.0f) glPolygonOffset(0.0f, has ? -g_tbias * (float)(2 + (C->tex % 61) * 2) : 0.0f);      // tex_bias
                        glBindTexture(GL_TEXTURE_2D, has ? texs[C->tex] : whiteTex);
                        if (has && texClampNow && texClampNow[C->tex] != C->clamp) { texClampNow[C->tex] = C->clamp; glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, C->clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, C->clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT); }      // wrap_fix
                        glUniform2f(curO ? PO->uvOffset : PA->uvOffset, 0.0f, (has && texPan[C->tex]) ? PAN_V(texPan[C->tex], tsec) : 0.0f);
                        if (!curO) glUniform1f(PA->affineAmt, has ? texAff[C->tex] : 0.0f);
                    }
                    glBindBuffer(GL_ARRAY_BUFFER, C->vbo);
                    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, C->ibo);
                    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0);
                    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
                    glDrawElements(GL_TRIANGLES, C->nidx, GL_UNSIGNED_SHORT, 0);
                }
                glUseProgram(ps1.prog);      // opaque_fast / light_shader: back to the plain full program for everything else
            }
            glDisable(GL_POLYGON_OFFSET_FILL);
            if (texClampNow) for (int t_ = 0; t_ < (int)nTex; t_++) if (texClampNow[t_]) { texClampNow[t_] = 0; glBindTexture(GL_TEXTURE_2D, texs[t_]); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT); }      // wrap_fix: the pieces drawn one by one below (doors...) tile as before
            TR("chunks drawn");
            for (uint32_t i = 0; i < nInst; i++) {
                if (!instDyn || (instDyn[i] != 1 && instDyn[i] != 3)) continue;                            // doors and lift cars (moving) are still drawn one by one (2 = a broken barrel: gone, 3 = a barrel that is still there)
                if (instDyn[i] == 3) { float bx_ = insts[i].m[12] - ex, by_ = insts[i].m[13] - ey, bz_ = insts[i].m[14] - ez, fr_ = (g_fog_on && !g_nohaze ? FOG_END : 70.0f) + 4.0f; if (bx_ * bx_ + by_ * by_ + bz_ * bz_ > fr_ * fr_) continue; }      // brk_far: a barrel past the fog is not drawn
                if (!inst_visible(&insts[i], &draws[insts[i].draw], fpl, ex, ey, ez, fx, fy, fz)) continue;
                g_cull_drawn++;
                mat_mul(wvp, pv, insts[i].m);
                glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, wvp);
                Drawable *d = &draws[insts[i].draw];
                for (uint16_t p = 0; p < d->nparts; p++) {
                    Part *pt = &d->parts[p]; int ptx_ = part_tex(i, p, pt); if (ptx_ == DEL_TEX) continue;      // map_delete
                    int has = ptx_ != NO_TEX;
                    glBindTexture(GL_TEXTURE_2D, has ? texs[ptx_] : whiteTex);
                    glUniform2f(ps1.uvOffset, 0.0f, (has && texPan[ptx_]) ? PAN_V(texPan[ptx_], tsec) : 0.0f);
                    glUniform1f(ps1.affineAmt, has ? texAff[ptx_] : 0.0f);
                    Geom *g = &geoms[pt->geom];
                    glBindBuffer(GL_ARRAY_BUFFER, g->vbo);
                    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g->ibo);
                    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0);
                    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
                    glDrawElements(GL_TRIANGLES, g->nidx, GL_UNSIGNED_SHORT, 0);
                }
            }
            if (g_te_on && g_te_inst >= 0 && g_te_inst < (int)nInst && ((int)(tsec * 4.0f) & 1)) {      // texture_editor: the picked piece flashes (its own texture drawn on top, added)
                const Drawable *d_ = &draws[insts[g_te_inst].draw];
                if (g_te_part >= 0 && g_te_part < d_->nparts) {
                    const Part *pt_ = &d_->parts[g_te_part]; int tx_ = part_tex((uint32_t)g_te_inst, (uint16_t)g_te_part, pt_); if (tx_ == DEL_TEX) tx_ = NO_TEX; const Geom *g_ = &geoms[pt_->geom];
                    GLboolean bl2_ = glIsEnabled(GL_BLEND); glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE); glDepthMask(GL_FALSE); glDepthFunc(GL_LEQUAL); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-2.0f, -2.0f);
                    mat_mul(wvp, pv, insts[g_te_inst].m); glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, wvp);
                    glBindTexture(GL_TEXTURE_2D, tx_ != NO_TEX ? texs[tx_] : whiteTex); glUniform2f(ps1.uvOffset, 0.0f, 0.0f); glUniform1f(ps1.affineAmt, tx_ != NO_TEX ? texAff[tx_] : 0.0f);
                    glBindBuffer(GL_ARRAY_BUFFER, g_->vbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_->ibo);
                    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
                    glDrawElements(GL_TRIANGLES, g_->nidx, GL_UNSIGNED_SHORT, 0);
                    glDisable(GL_POLYGON_OFFSET_FILL); glDepthFunc(GL_LESS); glDepthMask(GL_TRUE); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); if (!bl2_) glDisable(GL_BLEND);
                }
            }
            if (0 && nPicks) {                                                    // item pickups (the gems: replaced by white souls, see fire_draw)
                glBindTexture(GL_TEXTURE_2D, gemTex); glUniform2f(ps1.uvOffset, 0.0f, 0.0f); glUniform1f(ps1.affineAmt, 0.0f);
                glBindBuffer(GL_ARRAY_BUFFER, gemVbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
                glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
                for (int i = 0; i < nPicks; i++) {
                    if (picks[i].taken) continue;
                    glBindTexture(GL_TEXTURE_2D, picks[i].ni ? gemCat[picks[i].it[0].cat & 7] : gemTex);
                    float gm[16]; gem_matrix(gm, &picks[i], tsec); mat_mul(wvp, pv, gm);
                    glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 24);
                }
            }
            if (nBsp) {                                                           // rolling boulders
                glBindTexture(GL_TEXTURE_2D, sphTex); glUniform2f(ps1.uvOffset, 0.0f, 0.0f); glUniform1f(ps1.affineAmt, 0.0f);
                glBindBuffer(GL_ARRAY_BUFFER, sphVbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
                glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
                for (int i = 0; i < MAX_BOUL; i++) if (boul[i].on) { float bm[16]; boulder_matrix(bm, &boul[i]); mat_mul(wvp, pv, bm); glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, sphN); }
            }
            if (nLamps && lampTex) {                                              // lanterns: a camera-facing sprite with a pulsing gleam
                if (!lampVbo) lamp_init();
                glBindBuffer(GL_ARRAY_BUFFER, lampVbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
                glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
                glUniform2f(ps1.uvOffset, 0.0f, 0.0f); glUniform1f(ps1.affineAmt, 0.0f);
                for (int i = 0; i < nLamps; i++) {
                    if (lamp_gone(i)) continue;
                    float lm[16], hz = lamps_[i].z + 1.16f;
                    float hl0 = sqrtf(fx * fx + fy * fy), rx0 = hl0 > 1e-4f ? fy / hl0 : 1.0f, ry0 = hl0 > 1e-4f ? -fx / hl0 : 0.0f;
                    float sh_ = sqrtf((lamps_[i].x - spawnX) * (lamps_[i].x - spawnX) + (lamps_[i].y - spawnY) * (lamps_[i].y - spawnY));
                    float r0x = sh_ > 1e-3f ? (lamps_[i].y - spawnY) / sh_ : 1.0f, r0y = sh_ > 1e-3f ? -(lamps_[i].x - spawnX) / sh_ : 0.0f;
                    float pox = lamps_[i].x + r0x * 0.218f, poy = lamps_[i].y + r0y * 0.218f;      // the post stands here (fixed); the lantern hangs beside it and swings round it as the view turns
                    float lax = pox - rx0 * 0.218f, lay = poy - ry0 * 0.218f;
                    if (beamTex) {                                                  // the original post-and-hook sprite: it stands 0.22 m to the right of the lantern, which hangs from its hook
                        float hl = sqrtf(fx * fx + fy * fy), rx = hl > 1e-4f ? fy / hl : 1.0f, ry = hl > 1e-4f ? -fx / hl : 0.0f;
                        glBindTexture(GL_TEXTURE_2D, beamTex);
                        lamp_matrix(lm, pox + fx * 0.03f, poy + fy * 0.03f, lamps_[i].z + 0.60f, 0.43f, 1.20f, fx, fy); mat_mul(wvp, pv, lm);
                        glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6);
                    } else {                                                        // no beam texture in the file: a plain dark post
                        glBindTexture(GL_TEXTURE_2D, lampPostTex);
                        lamp_matrix(lm, lamps_[i].x, lamps_[i].y, lamps_[i].z + 0.45f, 0.10f, 0.90f, fx, fy); mat_mul(wvp, pv, lm);
                        glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6);
                    }
                    glBindTexture(GL_TEXTURE_2D, lampTex);
                    lamp_matrix(lm, lax, lay, hz, 0.31f, 0.55f, fx, fy); mat_mul(wvp, pv, lm);
                    glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6);
                    if (gleamTex && lamp_lit(i)) {
                        float gs = 0.55f + 0.12f * sinf(tsec * 2.5f);
                        glBindTexture(GL_TEXTURE_2D, gleamTex);
                        lamp_matrix(lm, lax - fx * 0.08f, lay - fy * 0.08f, hz + 0.03f, gs, gs, fx, fy); mat_mul(wvp, pv, lm);
                        glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6);
                    }
                }
            }
            if (fl_active()) {      /* floor_lamps: the lanterns under the Dream's and the Workshop's glow spots, drawn from the same fixed point as their glow; no_floorlamps.txt switches them off */
                fl_prep(); GLuint ft_ = fl_tex();
                if (!lampVbo) lamp_init();
                glBindBuffer(GL_ARRAY_BUFFER, lampVbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
                glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
                glUniform2f(ps1.uvOffset, 0.0f, 0.0f); glUniform1f(ps1.affineAmt, 0.0f);
                for (int k = 0; k < g_fl_n; k++) { if (fabsf(g_fl[k][0] - g_plx) + fabsf(g_fl[k][1] - g_ply) > 30.0f) continue;
                    float lm_[16];
                    { float ya_ = 0.6f + g_fl[k][0] * 1.7f + g_fl[k][1] * 2.3f, ca_ = cosf(ya_), sa_ = sinf(ya_); GLboolean cf_ = glIsEnabled(GL_CULL_FACE); glDisable(GL_CULL_FACE); glBindTexture(GL_TEXTURE_2D, ft_);      /* lamp_cross: two panels crossed at right angles and fixed in the world (they no longer turn with the camera), so the lantern has depth */
                      lamp_matrix(lm_, g_fl[k][0], g_fl[k][1], g_fl[k][2] + 0.28f, 0.31f, 0.55f, ca_, sa_); mat_mul(wvp, pv, lm_); glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6);
                      lamp_matrix(lm_, g_fl[k][0], g_fl[k][1], g_fl[k][2] + 0.28f, 0.31f, 0.55f, -sa_, ca_); mat_mul(wvp, pv, lm_); glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6);
                      if (cf_) glEnable(GL_CULL_FACE); }
                    if (gleamTex) { float gs_ = 0.50f + 0.10f * sinf(tsec * 2.5f + g_fl[k][0]); glBindTexture(GL_TEXTURE_2D, gleamTex); lamp_matrix(lm_, g_fl[k][0] - fx * 0.08f, g_fl[k][1] - fy * 0.08f, g_fl[k][2] + 0.31f, gs_, gs_, fx, fy); mat_mul(wvp, pv, lm_); glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 6); }
                }
                {      /* lamp_box: a small dark grey base and lid on each lantern (a box each, turned with the panels; every face takes a different shade of the iron texture so the box reads as solid) */
                    static GLuint bvbo_; if (!bvbo_) {      /* lamp_oct: an eight-sided slab, 1 across, 0..1 high: top light, bottom dark, the eight sides in two alternating shades */
                        static float v_[96 * 5]; int n_ = 0;
                        for (int i_ = 0; i_ < 8; i_++) { float a0_ = 0.3927f + 0.7854f * (float)i_, a1_ = a0_ + 0.7854f, r_ = 0.5f / cosf(0.3927f);      /* 1 across the flats */
                            float x0_ = cosf(a0_) * r_, y0_ = sinf(a0_) * r_, x1_ = cosf(a1_) * r_, y1_ = sinf(a1_) * r_, su_ = 0.25f, sv_ = (i_ & 1) ? 0.75f : 0.25f;
                            const float Q_[6][3] = { { x0_, y0_, 0 }, { x1_, y1_, 0 }, { x1_, y1_, 1 }, { x0_, y0_, 0 }, { x1_, y1_, 1 }, { x0_, y0_, 1 } };
                            for (int t_ = 0; t_ < 6; t_++) { float *o_ = v_ + n_ * 5; o_[0] = Q_[t_][0]; o_[1] = Q_[t_][1]; o_[2] = Q_[t_][2]; o_[3] = su_; o_[4] = sv_; n_++; }
                            const float C_[6][3] = { { 0, 0, 1 }, { x0_, y0_, 1 }, { x1_, y1_, 1 }, { 0, 0, 0 }, { x1_, y1_, 0 }, { x0_, y0_, 0 } };
                            for (int t_ = 0; t_ < 6; t_++) { float *o_ = v_ + n_ * 5; o_[0] = C_[t_][0]; o_[1] = C_[t_][1]; o_[2] = C_[t_][2]; o_[3] = 0.75f; o_[4] = t_ < 3 ? 0.25f : 0.75f; n_++; } }
                        glGenBuffers(1, &bvbo_); glBindBuffer(GL_ARRAY_BUFFER, bvbo_); glBufferData(GL_ARRAY_BUFFER, sizeof v_, v_, GL_STATIC_DRAW); }
                    GLboolean cf_ = glIsEnabled(GL_CULL_FACE); glDisable(GL_CULL_FACE);
                    glBindBuffer(GL_ARRAY_BUFFER, bvbo_); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12); glBindTexture(GL_TEXTURE_2D, lampPostTex);
                    for (int k = 0; k < g_fl_n; k++) { if (fabsf(g_fl[k][0] - g_plx) + fabsf(g_fl[k][1] - g_ply) > 30.0f) continue;
                        float ya_ = 0.6f + g_fl[k][0] * 1.7f + g_fl[k][1] * 2.3f, ca_ = cosf(ya_), sa_ = sinf(ya_);
                        for (int b_ = 0; b_ < 2; b_++) { float w_ = b_ ? 0.30f : 0.34f, h_ = b_ ? 0.05f : 0.06f, z_ = g_fl[k][2] + (b_ ? 0.53f : 0.0f), bm_[16];
                            memset(bm_, 0, sizeof bm_); bm_[0] = ca_ * w_; bm_[1] = sa_ * w_; bm_[4] = -sa_ * w_; bm_[5] = ca_ * w_; bm_[10] = h_; bm_[12] = g_fl[k][0]; bm_[13] = g_fl[k][1]; bm_[14] = z_; bm_[15] = 1.0f;
                            mat_mul(wvp, pv, bm_); glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 96); }
                        { float ux_ = ca_, uy_ = sa_, R_ = 0.12f, zc_ = g_fl[k][2] + 0.58f;      /* lamp_handle: a thin bail over the lid, in the plane of the first panel: five straight bars */
                          static const float HP_[6][2] = { { 0.9239f, 0.0f }, { 0.9239f, 0.3827f }, { 0.3827f, 0.9239f }, { -0.3827f, 0.9239f }, { -0.9239f, 0.3827f }, { -0.9239f, 0.0f } };      /* handle_oct: the top half of an octagon (upright sides, two slopes, a flat top) so it matches the lantern */
                          for (int sg_ = 0; sg_ < 5; sg_++) {
                            float p0_[3] = { g_fl[k][0] + ux_ * HP_[sg_][0] * R_, g_fl[k][1] + uy_ * HP_[sg_][0] * R_, zc_ + HP_[sg_][1] * R_ }, p1_[3] = { g_fl[k][0] + ux_ * HP_[sg_ + 1][0] * R_, g_fl[k][1] + uy_ * HP_[sg_ + 1][0] * R_, zc_ + HP_[sg_ + 1][1] * R_ };
                            float tx_ = p1_[0] - p0_[0], ty_ = p1_[1] - p0_[1], tz_ = p1_[2] - p0_[2], tl_ = sqrtf(tx_ * tx_ + ty_ * ty_ + tz_ * tz_); if (tl_ < 1e-4f) continue;
                            float nx_ = tx_ / tl_, ny_ = ty_ / tl_, nz_ = tz_ / tl_, ax_ = -uy_, ay_ = ux_, az_ = 0.0f, bx_ = ny_ * az_ - nz_ * ay_, by_ = nz_ * ax_ - nx_ * az_, bz_ = nx_ * ay_ - ny_ * ax_, th_ = 0.022f, hm_[16];
                            memset(hm_, 0, sizeof hm_); hm_[0] = ax_ * th_; hm_[1] = ay_ * th_; hm_[2] = az_ * th_; hm_[4] = bx_ * th_; hm_[5] = by_ * th_; hm_[6] = bz_ * th_; hm_[8] = tx_ * 1.08f; hm_[9] = ty_ * 1.08f; hm_[10] = tz_ * 1.08f; hm_[12] = p0_[0]; hm_[13] = p0_[1]; hm_[14] = p0_[2]; hm_[15] = 1.0f;
                            mat_mul(wvp, pv, hm_); glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 96); } } }
                    if (g_tb_on && g_tbl_np > 0 && !strcasecmp(cur_map, "oedonchapel") && !strcmp(g_fl_map, cur_map)) {      /* sick_table: the sickroom's own table, turned so its long side runs the way the plain table's would */
                        float ya_ = g_tb[3] - (g_tbl_e[0] >= g_tbl_e[1] ? 0.0f : 1.5708f), c_ = cosf(ya_), s_ = sinf(ya_), tm_[16]; memset(tm_, 0, sizeof tm_);
                        tm_[0] = c_; tm_[1] = s_; tm_[4] = -s_; tm_[5] = c_; tm_[10] = 1.0f; tm_[12] = g_tb[0]; tm_[13] = g_tb[1]; tm_[14] = g_tb[2]; tm_[15] = 1.0f; mat_mul(wvp, pv, tm_); glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, wvp);
                        for (int q_ = 0; q_ < g_tbl_np; q_++) { TblPart *T = &g_tblp[q_]; glBindTexture(GL_TEXTURE_2D, T->tex); glBindBuffer(GL_ARRAY_BUFFER, T->vbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, T->ibo);
                            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12); glDrawElements(GL_TRIANGLES, (GLsizei)T->ni, GL_UNSIGNED_SHORT, 0); }
                        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
                    }
                    else if (g_tb_on && !strcasecmp(cur_map, "oedonchapel") && !strcmp(g_fl_map, cur_map)) {      /* chapel_table: a plain wooden table (top 0.9 x 0.6 m at 0.78 m, four legs), until a sickroom has given its table */
                        static GLuint cvbo_, woodTex_; if (!cvbo_) {
                            static const float U_[6][2] = { { 0.75f, 0.25f }, { 0.25f, 0.75f }, { 0.25f, 0.25f }, { 0.75f, 0.75f }, { 0.25f, 0.25f }, { 0.25f, 0.75f } };
                            static const float P_[6][4][3] = { { {-0.5f,-0.5f,1}, {0.5f,-0.5f,1}, {0.5f,0.5f,1}, {-0.5f,0.5f,1} }, { {-0.5f,-0.5f,0}, {-0.5f,0.5f,0}, {0.5f,0.5f,0}, {0.5f,-0.5f,0} },
                                { {-0.5f,-0.5f,0}, {0.5f,-0.5f,0}, {0.5f,-0.5f,1}, {-0.5f,-0.5f,1} }, { {0.5f,-0.5f,0}, {0.5f,0.5f,0}, {0.5f,0.5f,1}, {0.5f,-0.5f,1} },
                                { {0.5f,0.5f,0}, {-0.5f,0.5f,0}, {-0.5f,0.5f,1}, {0.5f,0.5f,1} }, { {-0.5f,0.5f,0}, {-0.5f,-0.5f,0}, {-0.5f,-0.5f,1}, {-0.5f,0.5f,1} } };
                            static float v_[36 * 5]; int n_ = 0; static const int T_[6] = { 0, 1, 2, 0, 2, 3 };
                            for (int f_ = 0; f_ < 6; f_++) for (int t_ = 0; t_ < 6; t_++) { const float *q_ = P_[f_][T_[t_]]; float *o_ = v_ + n_ * 5; o_[0] = q_[0]; o_[1] = q_[1]; o_[2] = q_[2]; o_[3] = U_[f_][0]; o_[4] = U_[f_][1]; n_++; }
                            glGenBuffers(1, &cvbo_); glBindBuffer(GL_ARRAY_BUFFER, cvbo_); glBufferData(GL_ARRAY_BUFFER, sizeof v_, v_, GL_STATIC_DRAW);
                            static const uint8_t wp_[2 * 2 * 4] = { 74,50,32,255, 104,72,44,255, 62,42,27,255, 50,33,21,255 };      /* dark old wood: top lightest, underside darkest */
                            glGenTextures(1, &woodTex_); glBindTexture(GL_TEXTURE_2D, woodTex_); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, wp_);
                            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); }
                        glBindBuffer(GL_ARRAY_BUFFER, cvbo_); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12); glBindTexture(GL_TEXTURE_2D, woodTex_);
                        static const float TB_[5][6] = { { 0, 0, 0.74f, 0.90f, 0.60f, 0.05f }, { -0.39f, -0.24f, 0, 0.06f, 0.06f, 0.74f }, { 0.39f, -0.24f, 0, 0.06f, 0.06f, 0.74f }, { -0.39f, 0.24f, 0, 0.06f, 0.06f, 0.74f }, { 0.39f, 0.24f, 0, 0.06f, 0.06f, 0.74f } };      /* centre x, y, base z, size x, y, z */
                        float tc_ = cosf(g_tb[3]), ts_ = sinf(g_tb[3]); for (int q_ = 0; q_ < 5; q_++) { float tm_[16]; memset(tm_, 0, sizeof tm_); tm_[0] = tc_ * TB_[q_][3]; tm_[1] = ts_ * TB_[q_][3]; tm_[4] = -ts_ * TB_[q_][4]; tm_[5] = tc_ * TB_[q_][4]; tm_[10] = TB_[q_][5]; tm_[12] = g_tb[0] + TB_[q_][0] * tc_ - TB_[q_][1] * ts_; tm_[13] = g_tb[1] + TB_[q_][0] * ts_ + TB_[q_][1] * tc_; tm_[14] = g_tb[2] + TB_[q_][2]; tm_[15] = 1.0f; mat_mul(wvp, pv, tm_); glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 36); }
                    }
                    if (cf_) glEnable(GL_CULL_FACE);
                    glBindBuffer(GL_ARRAY_BUFFER, lampVbo); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
                }
            }
            if (BS.fog > 0.02f) { g_fogsheet_h = BOSS_WALL_H; boss_fog_draw(&ps1, pv, tsec); g_fogsheet_h = 3.4f; }                     // the boss's fog gate
            if (g_cb_fog > 0.02f) { g_fogsheet_h = g_cb_dh; fog_sheet_draw(&ps1, pv, tsec, g_cb_fog, CB_WALL_X, CB_WALL_Y, CB_WALL_HW, g_cb_z); g_fogsheet_h = 3.4f; }      // the Cleric Beast's fog gate
            if (g_gb_fog > 0.02f) { g_fogsheet_h = g_gb_dh; fog_sheet_draw(&ps1, pv, tsec, g_gb_fog, GB_WALL_X, GB_WALL_Y, g_gb_dhw, g_gb_z); g_fogsheet_h = 3.4f; }      // gilbert_fog
            romfog_draw(&ps1, pv, tsec, ex, ey, (g_sky_n > 0 && g_fog_on && !g_ps1_dith) ? 1.0f : 0.0f);      // rom_fog: the mist in the Rom arena
            thr_draw(&ps1, pv, fx, fy);      // thrown pebbles / molotovs
            brk_draw(&ps1, pv, fx, fy);      // wood chips from broken barrels
            if (g_ldr_tint) { if (flying) ldr_tint_draw(&ps1, pv, fly_x, fly_y, fly_z - PL_EYE); else ldr_tint_draw(&ps1, pv, pl.x, pl.y, pl.z); }      // door_tint
            if (g_gh_fog > 0.02f && g_ghg_ok) fog_sheet_draw_y(&ps1, pv, tsec, g_gh_fog, g_ghg[0], g_ghg[1], GH_GATE_HW, g_ghg[4], atan2f(g_ghg[2], -g_ghg[3]));      // gehrman_fog: the wall's width runs along the door's tangent
            if (0 && g_drop.active && !strcasecmp(g_drop.map, cur_map)) {              // dropped blood echoes (now a red soul, see fire_draw)
                glBindTexture(GL_TEXTURE_2D, echoTex); glUniform2f(ps1.uvOffset, 0.0f, 0.0f); glUniform1f(ps1.affineAmt, 0.0f);
                glBindBuffer(GL_ARRAY_BUFFER, gemVbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
                glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
                float gm[16]; echo_matrix(gm, tsec); mat_mul(wvp, pv, gm);
                glUniformMatrix4fv(ps1.wvp, 1, GL_FALSE, wvp); glDrawArrays(GL_TRIANGLES, 0, 24);
            }
            g_camfx = fx; g_camfy = fy;
            blood_draw(&ps1, pv, fx, fy);
            g_ob_n = 0; g_ob_rec = (g_ob_lvl > 0 && g_lowfb && !g_ob_bad);      /* object_blur: note every character drawn from here to the end of the character pass */
            if (hunter_ok && !g_mono) { draw_hunter_ps1(&ps1, pv, pl.x, pl.y, pl.z, face); stain_draw_model(&ps1, pv, pl.x, pl.y, pl.z, face, alpha_on ? 0.33f : -1.0f); }      // blood sticks to his model
            if (g_cfx_t > 0.0f) { g_cfx_t -= g_fire_dt; if (hunter_ok && dead_t < 0.0f && !g_hide_wpn) { float A_[3], B_[3]; char_blade(&HUNT, pl.x, pl.y, pl.z, face, A_, B_);
                glow_add_w((A_[0] + B_[0]) * 0.5f, (A_[1] + B_[1]) * 0.5f, (A_[2] + B_[2]) * 0.5f, 1.5f, 2);
                for (int k_ = 0; k_ < 3; k_++) { float u_ = frand(); soul_ember(A_[0] + (B_[0] - A_[0]) * u_, A_[1] + (B_[1] - A_[1]) * u_, A_[2] + (B_[2] - A_[2]) * u_); } } }      // charge_fx
            if (hunter_ok && dead_t < 0.0f && !g_hide_wpn && g_toni_t > 0.0f && wpn_r() == 11) { for (uint32_t si = 0; si < HUNT.nS; si++) if (HUNT.sec[si].flag == 27) { spark_char_emit(&HUNT, (int)si, pl.x, pl.y, pl.z, face); break; } }      // lightning crackles around the charged mace
            if (hunter_ok && dead_t < 0.0f && !g_hide_wpn && g_paper_t > 0.0f && wpn_r() == g_paper_w) {      /* paper: the blade throws fire / sparks while it swings, and only a little in between */
                float A_[3], B_[3]; char_blade(&HUNT, pl.x, pl.y, pl.z, face, A_, B_); int sw_ = attack_t >= 0.0f; float rt_ = sw_ ? 70.0f : 7.0f;
                if (g_paper_w == 4) paper_both(&HUNT, pl.x, pl.y, pl.z, face, g_paper_kind, sw_);      // both Blades of Mercy
                else if (frand() < rt_ * g_fire_dt) { float u_ = frand(); float px_ = A_[0] + (B_[0] - A_[0]) * u_, py_ = A_[1] + (B_[1] - A_[1]) * u_, pz_ = A_[2] + (B_[2] - A_[2]) * u_;
                    if (g_paper_kind == 1) { fire_spawn_short(px_, py_, pz_, 0.22f); if (frand() < 0.4f) ember_spawn(px_, py_, pz_, 0.12f); if (sw_) glow_add_w(px_, py_, pz_, 1.2f, 0); }
                    else { spark_spawn(px_, py_, pz_, 0.2f); if (sw_) glow_add_w(px_, py_, pz_, 1.2f, 1); } } }
            { static int tl_w = -1; if (tl_w != wpn_l()) { HUNT.tipL = 0; tl_w = wpn_l(); } }
            g_pl_torch = hunter_ok && dead_t < 0.0f && wpn_l() == 9 && lad_i < 0 && !g_hide_wpn;      /* torch_fear */
            if (hunter_ok && dead_t < 0.0f && wpn_l() == 9 && lad_i < 0 && !g_hide_wpn) { for (uint32_t si = 0; si < HUNT.nS; si++) if (HUNT.sec[si].flag == 25) { fire_char_emit(&HUNT, (int)si, 1, pl.x, pl.y, pl.z, face); break; } }      // the torch in his hand burns
            if (en_ok) for (int i = 0; i < NUM_ENEMIES; i++) { ECUR = &ENS[i]; CUR = &ENEMY; if (EN.type == 4 && i == BS.idx && BS.gone) { CUR = &HUNT; continue; } if (!(EN.type == 20 && EN.leave == 3) && !(EN.type == 23 && EN.leave == 0) && !(EN.type == 13 && EN.state == E_DEAD && EN.st > 2.3f && rl_map()) && !(g_cb_hide && cb_map() && EN.type == 4 && i == BS.idx) && (fabsf(EN.p.x - pl.x) + fabsf(EN.p.y - pl.y)) < FOG_END + 8.0f && (en_in_view(EN.p.x, EN.p.y, EN.p.z) || (fabsf(EN.p.x - pl.x) + fabsf(EN.p.y - pl.y)) < 6.0f)) draw_hunter_ps1_part(&ps1, pv, EN.p.x, EN.p.y, EN.p.z, EN.face + EN.yaw_off, (EN.type == 4 && i == BS.idx && BS.sub == SUB_DEAD) ? BS.vis : ((EN.type == 4 && i == BS.idx && g_rm_vis < 0.999f) ? g_rm_vis : (EN.type == 20 ? EN.lv_vis : ((EN.type == 13 && EN.state == E_DEAD && rl_map()) ? (EN.st < 1.0f ? 1.0f : (EN.st > 2.3f ? 0.0f : 1.0f - (EN.st - 1.0f) / 1.3f)) : 1.0f)))); if (EN.type == 4 && i == BS.idx && g_ast_n + g_ast_want > 0 && rom_map() && !moon_map() && !rl_map()) ast_draw(&ps1, pv, EN.p.x, EN.p.y, EN.p.z, EN.face + EN.yaw_off, alpha_on ? 0.33f : -1.0f); if (EN.type == 4 && i == BS.idx && gh_map() && g_gh_torch && EN.state != E_DEAD) { int bs_ = -1; uint32_t bc_ = 0; for (uint32_t si = 0; si < ENEMY.nS; si++) { const HSection *S_ = &ENEMY.sec[si]; if (S_->count > bc_ && S_->flag < 2 && ENEMY.vb[ENEMY.idx[S_->start] * 4 + 3] == 1) { bs_ = (int)si; bc_ = S_->count; } } if (bs_ >= 0) { g_fce_axe = 1; fire_char_emit(&ENEMY, bs_, 0, EN.p.x, EN.p.y, EN.p.z, EN.face + EN.yaw_off); g_fce_axe = 0; } }      // gh_axefire: from half health the head of his axe burns (the biggest piece of the axe that moves when it unfolds)
                        if (EN.state != E_DEAD && EN.type == 10 && ENEMY.wsec_i >= 0) fire_char_emit(&ENEMY, ENEMY.wsec_i, 0, EN.p.x, EN.p.y, EN.p.z, EN.face + EN.yaw_off); else if (EN.state != E_DEAD && EN.type == 8 && g_yh8_torch >= 0 && g_yh8_torch < (int)ENEMY.nS) fire_char_emit(&ENEMY, g_yh8_torch, 1, EN.p.x, EN.p.y, EN.p.z, EN.face + EN.yaw_off);      /* sabre_torch: its flame */ else if (EN.state != E_DEAD && EN.type == 9) { for (uint32_t si = 0; si < ENEMY.nS; si++) if (ENEMY.sec[si].flag == 2) { fire_char_emit(&ENEMY, (int)si, 1, EN.p.x, EN.p.y, EN.p.z, EN.face + EN.yaw_off); break; } } CUR = &HUNT; }
            da_draw(&ps1, pv, pl.x, pl.y);      // dream_amyg: the Amygdala on the Dream's roof
            g_ob_rec = 0; TR("characters drawn");
            panels_draw(&ps1, pv);      // panels_last: drawn after the player and the enemies so the dimming covers them too (depth-tested, so anything in front of a panel stays bright)
            if (g_dark >= 0.01f || g_dream_day > 0.01f) { glDisableVertexAttribArray(0); glDisableVertexAttribArray(1); glUseProgram(0); dark_overlay(); g_dark_done = 1; glDisable(GL_BLEND); glEnable(GL_DEPTH_TEST); glUseProgram(ps1.prog); glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); }      /* dark_lights: dim the world first, then draw flames and glows at full brightness */
            fire_draw(&ps1, pv, fx, fy);                                // flames last: depth-tested against the characters (hidden when behind them, drawn over them when in front)
            glDisableVertexAttribArray(0);
            glDisableVertexAttribArray(1);
            glUseProgram(0);
        } else {
            look_at(ex, ey, ez, fx, fy, fz);

            glEnableClientState(GL_VERTEX_ARRAY);
            glEnableClientState(GL_TEXTURE_COORD_ARRAY);
            float fpl[6][4]; { float vm2[16], pv2[16]; look_at_mat(vm2, ex, ey, ez, fx, fy, fz); mat_mul(pv2, projM, vm2); frustum_planes(pv2, fpl); }
            if (!batched) bake_static();
            for (int ci = 0; ci < nChunks; ci++) {
                const Chunk *C = &chunks[ci];
                if (!sph_visible(C->bc[0], C->bc[1], C->bc[2], C->br, fpl, ex, ey, ez, fx, fy, fz)) continue;
                int panning = C->tex >= 0 && texPan[C->tex];
                if (panning) { glMatrixMode(GL_TEXTURE); glLoadIdentity(); glTranslatef(0.0f, PAN_V(texPan[C->tex], tsec), 0.0f); glMatrixMode(GL_MODELVIEW); }
                if (C->tex >= 0) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, texs[C->tex]); glColor4f(1, 1, 1, 1); }
                else { glDisable(GL_TEXTURE_2D); glColor4f(0.5f, 0.5f, 0.5f, 1); }
                glBindBuffer(GL_ARRAY_BUFFER, C->vbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, C->ibo);
                glVertexPointer(3, GL_FLOAT, 20, (void *)0); glTexCoordPointer(2, GL_FLOAT, 20, (void *)12);
                glDrawElements(GL_TRIANGLES, C->nidx, GL_UNSIGNED_SHORT, 0);
                if (panning) { glMatrixMode(GL_TEXTURE); glLoadIdentity(); glMatrixMode(GL_MODELVIEW); }
            }
            for (uint32_t i = 0; i < nInst; i++) {
                if (!instDyn || (instDyn[i] != 1 && instDyn[i] != 3)) continue;
                if (!inst_visible(&insts[i], &draws[insts[i].draw], fpl, ex, ey, ez, fx, fy, fz)) continue;
                glPushMatrix();
                glMultMatrixf(insts[i].m);
                Drawable *d = &draws[insts[i].draw];
                for (uint16_t p = 0; p < d->nparts; p++) {
                    Part *pt = &d->parts[p]; int ptx_ = part_tex(i, p, pt); if (ptx_ == DEL_TEX) continue;      // map_delete
                    int panning = ptx_ != NO_TEX && texPan[ptx_];
                    if (panning) {                                  // scroll the water
                        glMatrixMode(GL_TEXTURE);
                        glLoadIdentity();
                        glTranslatef(0.0f, PAN_V(texPan[ptx_], tsec), 0.0f);
                        glMatrixMode(GL_MODELVIEW);
                    }
                    if (ptx_ != NO_TEX) {
                        glEnable(GL_TEXTURE_2D);
                        glBindTexture(GL_TEXTURE_2D, texs[ptx_]);
                        glColor4f(1, 1, 1, 1);
                    } else {
                        glDisable(GL_TEXTURE_2D);
                        glColor4f(0.5f, 0.5f, 0.5f, 1);
                    }
                    Geom *g = &geoms[pt->geom];
                    glBindBuffer(GL_ARRAY_BUFFER, g->vbo);
                    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g->ibo);
                    glVertexPointer(3, GL_FLOAT, 20, (void *)0);
                    glTexCoordPointer(2, GL_FLOAT, 20, (void *)12);
                    glDrawElements(GL_TRIANGLES, g->nidx, GL_UNSIGNED_SHORT, 0);
                    if (panning) {
                        glMatrixMode(GL_TEXTURE);
                        glLoadIdentity();
                        glMatrixMode(GL_MODELVIEW);
                    }
                }
                glPopMatrix();
            }
            for (int i = 0; i < nPicks && 0; i++) {                               // item pickups (the gems: replaced by white souls)
                if (picks[i].taken) continue;
                float gm[16]; gem_matrix(gm, &picks[i], tsec);
                glPushMatrix(); glMultMatrixf(gm);
                glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, picks[i].ni ? gemCat[picks[i].it[0].cat & 7] : gemTex); glColor4f(1, 1, 1, 1);
                glBindBuffer(GL_ARRAY_BUFFER, gemVbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
                glVertexPointer(3, GL_FLOAT, 20, (void *)0); glTexCoordPointer(2, GL_FLOAT, 20, (void *)12);
                glDrawArrays(GL_TRIANGLES, 0, 24);
                glPopMatrix();
            }
            if (nBsp) for (int i = 0; i < MAX_BOUL; i++) if (boul[i].on) {      // rolling boulders
                float bm[16]; boulder_matrix(bm, &boul[i]);
                glPushMatrix(); glMultMatrixf(bm);
                glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, sphTex); glColor4f(1, 1, 1, 1);
                glBindBuffer(GL_ARRAY_BUFFER, sphVbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
                glVertexPointer(3, GL_FLOAT, 20, (void *)0); glTexCoordPointer(2, GL_FLOAT, 20, (void *)12);
                glDrawArrays(GL_TRIANGLES, 0, sphN);
                glPopMatrix();
            }
            if (0 && g_drop.active && !strcasecmp(g_drop.map, cur_map)) {
                float gm[16]; echo_matrix(gm, tsec);
                glPushMatrix(); glMultMatrixf(gm);
                glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, echoTex); glColor4f(1, 1, 1, 1);
                glBindBuffer(GL_ARRAY_BUFFER, gemVbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
                glVertexPointer(3, GL_FLOAT, 20, (void *)0); glTexCoordPointer(2, GL_FLOAT, 20, (void *)12);
                glDrawArrays(GL_TRIANGLES, 0, 24);
                glPopMatrix();
            }
            if (hunter_ok) draw_hunter_ffp(pl.x, pl.y, pl.z, face);
            if (en_ok) for (int i = 0; i < NUM_ENEMIES; i++) { ECUR = &ENS[i]; CUR = &ENEMY; if ((fabsf(EN.p.x - pl.x) + fabsf(EN.p.y - pl.y)) < FOG_END + 8.0f) draw_hunter_ffp(EN.p.x, EN.p.y, EN.p.z, EN.face + EN.yaw_off); CUR = &HUNT; }
        }
        if (!g_dark_done) dark_overlay();
        g_dark_done = 0;
        if (g_lowfb) { ob_apply(snap_on, alpha_on ? 0.33f : -1.0f); mb_apply(fade_st != 0); lowres_present(); }      /* motion_blur, then lowres_3d: everything above was the 3D scene; from here on it is the HUD at full resolution */
        if (hunter_ok && !flying) {
            float ehpf = -1.0f;
            int fi = lock_idx >= 0 ? lock_idx : last_hit; if (fi < 0 || fi >= NUM_ENEMIES) fi = 0;
            ECUR = &ENS[fi];
            if (en_ok && EN.type != 4 && (EN.state != E_IDLE || lock_idx >= 0) && !(EN.state == E_DEAD && EN.st > 3.0f)) ehpf = (EN.hp > 0.0f ? EN.hp : 0.0f) / EN.hp_max;
            g_boss_hpf = -1.0f; g_en_name = (en_ok && EN.hostile && !EN.ally) ? (EN.type == 19 ? "Eileen the Crow" : (EN.type == 20 ? "Henryk" : "")) : "";
            if (en_ok && BS.idx >= 0 && BS.idx < n_en && ENS[BS.idx].type == 4 && BS.fight && !(ENS[BS.idx].state == E_DEAD && ENS[BS.idx].st > 2.0f)) { g_boss_hpf = (ENS[BS.idx].hp > 0.0f ? ENS[BS.idx].hp : 0.0f) / ENS[BS.idx].hp_max; { static const char *last_ = NULL; static int lidx_ = -1; static char lmap_[40]; if (ENS[BS.idx].state != E_DEAD || !last_ || lidx_ != BS.idx || strcmp(lmap_, cur_map)) { last_ = gh_map() ? "Gehrman" : gb_map() ? "Gilbert" : (cb_map() ? (rom_map() ? (moon_map() ? "Moon Presence" : (rl_map() ? "Rom, the Vacuous Spider" : "Amygdala")) : "Cleric Beast") : "Father Gascoigne"); if (ENS[BS.idx].state != E_DEAD) { lidx_ = BS.idx; snprintf(lmap_, sizeof lmap_, "%s", cur_map); } } g_boss_name = last_; }      /* boss_names_mc: written as the game writes them, in the dialogue font; boss_name_keep: the name is fixed while the boss is alive and kept through his death (Gehrman and the Amygdala are built on Gascoigne and the Cleric Beast: once dead, the checks that pick their names no longer hold, and the bar showed the boss they are made from) */ }
            float lsx = -1.0f, lsy = -1.0f;
            if (locked) {                                   // project the enemy's chest to the screen
                float viewM[16], pv[16];
                look_at_mat(viewM, ex, ey, ez, fx, fy, fz);
                mat_mul(pv, projM, viewM);
                float wx, wy, wz; en_lockpoint(lock_idx, lock_pt, &wx, &wy, &wz);
                float cx = pv[0]*wx + pv[4]*wy + pv[8]*wz + pv[12], cy = pv[1]*wx + pv[5]*wy + pv[9]*wz + pv[13], cw = pv[3]*wx + pv[7]*wy + pv[11]*wz + pv[15];
                if (cw > 0.1f) { lsx = (cx / cw * 0.5f + 0.5f) * RES_W; lsy = (1.0f - (cy / cw * 0.5f + 0.5f)) * RES_H; }
            }
            GIF("before_hud");
            draw_hud(hp / HP_MAX, stam / STAM_MAX, dt, vials, bullets, g_echoes, ehpf, en_ok ? EN.dmg_sum : 0, lsx, lsy);
        } else if (flying && (g_inv_open || g_pe_on || g_te_on || g_oe_on || g_ep_on)) draw_hud(hp / HP_MAX, stam / STAM_MAX, dt, vials, bullets, g_echoes, -1.0f, 0, -1.0f, -1.0f);      // free cam: the System menu still has to show
        if (fade_a > 0.0f) draw_fade(fade_a);
        if (dead_t >= 0.0f || dead_back > 0.0f) draw_death(dead_t, dead_t >= 0.0f ? 0.0f : dead_back);
        { uint64_t t2_ = sceKernelGetProcessTimeWide(); g_prof[2] += (double)(t2_ - prof_t1);
          GIF("before_swap");
          { static char am_[40]; if (strcmp(am_, cur_map)) { snprintf(am_, sizeof am_, "%s", cur_map); g_aim = 0; g_mono = 0; } if (dead_t >= 0.0f || flying || !hunter_ok) { g_aim = 0; g_mono = 0; } if (g_mono) crosshair_draw(); }      // free_aim
          crt_overlay(); splash_overlay();
          TR("swap"); if (g_trace > 0) g_trace--; vglSwapBuffers(GL_FALSE); fps_limit();
          g_prof[3] += (double)(sceKernelGetProcessTimeWide() - t2_); g_prof_n++; }
    }

    if (ok) { mstate_save(); save_write(1); lastpos_write(cur_map, pl.x, pl.y, pl.z, face); }
    snd_quit();
    if (g_menu_quit) sceAppMgrLoadExec("app0:eboot.bin", NULL, NULL);      // exit to main menu: the game starts over at the title screen (progress was saved just above)
    sceKernelExitProcess(0);
    return 0;
}
__attribute__((used)) static const unsigned char g_elf_pad[6000] = { 1 };      // elf_pad: nudges the segment layout so vita-elf-create has room for its SCE data (if it fails again, change 6000)
