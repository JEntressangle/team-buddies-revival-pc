// region_sces01923.inc - the recompiler's patch tables for the European build of the game (SCES-01923): the USA tables
// (region_usa.inc) with every address and immediate carried over to that build by tools/region_pal.py, from the
// matcher's maps of the two builds. Lines marked CHECK were not confirmed instruction by instruction.

// Runtime hooks called when a game function returns (declared in runtime/rec.h), for port options that change
// what the game computes. ENG 800AAA14 builds the view frustum's planes; the widescreen hack opens the side ones.
static const RetHook k_return_hooks[] = {
    {"ENG", 0x800ACD28u, "rt_hook_frustum_planes"},
};

// More than four players (runtime/six.cpp, switch g_six). The game's tables hold four, so its code is patched
// here: with g_six off every patched statement computes what the game's own code does (offline: also the two
// bases_online lines, which act only online).
// A patch changes the C emitted for one instruction: `from` (once in it) becomes `to`; without `from`, `to` runs
// after the instruction.
static Patch k_patches[] = {
    // neutral teams start at 6 instead of 4
    {"ENG", 0x8006F454u, "+ 4u", "+ (g_six ? 6u : 4u)"},
    {"ENG", 0x8006F5DCu, "+ 4u", "+ (g_six ? 6u : 4u)"},
    {"ENG", 0x8006F860u, "+ 4u", "+ (g_six ? 6u : 4u)"},
    {"ENG", 0x8006F8A0u, "+ 4u", "+ (g_six ? 6u : 4u)"},
    {"ENG", 0x8006F608u, "- 11524u", "- (g_six ? 11068u : 11524u)"},
    {"ENG", 0x8006F694u, "- 11524u", "- (g_six ? 11068u : 11524u)"},
    {"ENG", 0x8006F60Cu, "- 912u", "- (g_six ? 1368u : 912u)"},
    // CAPTURE: two neutral groups (six.cpp six_groups): the count the teams are set up with, the loop over the groups,
    // the units of the level kept (groups below this number), and the other kinds' entries of the groups left out
    {"ENG", 0x8006F44Cu, "(u32)mem_read16(c->r[22])", "(g_six ? six_groups(mem_read16(c->r[22])) : (u32)mem_read16(c->r[22]))"},
    {"ENG", 0x8006F664u, "(u32)mem_read16(c->r[22])", "(g_six ? six_groups(mem_read16(c->r[22])) : (u32)mem_read16(c->r[22]))"},
    {"ENG", 0x8006F6F4u, "mem_read32((c->r[2] - 6604u))", "(g_six ? six_groups(mem_read32((c->r[2] - 6604u))) : mem_read32((c->r[2] - 6604u)))"},
    {"ENG", 0x8006F84Cu, nullptr, "if (g_six && six_dropped(mem_read8(c->r[17] + 2u))) goto L_8006F8A8;"},
    // and the zones of the groups: the team a unit is checked with (s2, team +52), as with four players
    {"GAME", 0x800EC7DCu, nullptr, "if (g_six) c->r[18] = six_zone_team(c->r[18]);"},
    // BATTLE SELECT's list of maps is in: online with 3-6 players Battle Hill too (six.cpp)
    {"MNU", 0x800CE3F8u, nullptr, "six_menu_maps();"},
    // the map's bases and the teams' first units: copies with a base and a row for every team (also on Battle Hill
    // online with 3 or 4 teams: six_hill, set at the level's objects by six_hill_level)
    {"GAME", 0x800E5244u, nullptr, "if (g_six || six_hill()) six_bases(c);"},
    {"ENG", 0x80070F5Cu, nullptr, "if (g_six) six_perm(c);"},
    // online, every battle: the order in which the teams get the bases (six.cpp: bases_online); 8006EC18 is on the way
    // of every battle type, 8006ED48 after the loop over the teams
    {"ENG", 0x80070F64u, nullptr, "if (netplay_active()) bases_online(c);"},
    {"ENG", 0x80071094u, nullptr, "if (netplay_active()) bases_online_end(c);"},
    // the ground's animation records: room for the pads of 6 added bases (4 records of 16 bytes each)
    {"ENG", 0x800A844Cu, nullptr, "if (g_six || six_hill()) c->r[4] = c->r[4] + 384u;"},
    // the level's objects: a house and a flag pole for every added base
    {"ENG", 0x800A7ED4u, nullptr, "if (g_six || six_hill_level()) six_objects(c);"},
    {"ENG", 0x800A7FCCu, "c->r[16] =", "if (g_six || six_hill()) six_record(c); c->r[16] ="},
    {"ENG", 0x800A8108u, "c->r[4] =", "if (g_six || six_hill()) six_records_end(c); c->r[4] ="},
    {"ENG", 0x800A8510u, nullptr, "if (g_six || six_hill()) six_ground();"},
    {"GAME", 0x800E5500u, nullptr, "if (g_six || six_hill()) six_house(c);"},
    // the level's crate drop zones: one for every added base, where the map gives each of its own one
    {"GAME", 0x800E4318u, nullptr, "if (g_six) c->r[18] = six_zones(c->r[2]);"},
    // the count of player teams at a battle's start
    {"ENG", 0x800A47D8u, "0x2u", "(g_six ? 0x6u : 0x2u)"},
    {"ENG", 0x800A47F0u, "mem_write32(", "if (!g_six) mem_write32("},
    // loops over players, cameras, views and kill rows
    {"ENG", 0x8009F4B0u, "0x4u", "(g_six ? 0x6u : 0x4u)"},
    {"ENG", 0x800A097Cu, "0x3u", "(g_six ? 0x5u : 0x3u)"},
    {"ENG", 0x800A1AB0u, "0x4u", "(g_six ? 0x6u : 0x4u)"},
    {"ENG", 0x800ACAF8u, "0x2Du", "(g_six ? 0x3Fu : 0x2Du)"},
    {"ENG", 0x800A7098u, "0x4u", "(g_six ? 0x6u : 0x4u)"},
    {"ENG", 0x8007A714u, "< 4)", "< (g_six ? 6 : 4))"},
    {"ENG", 0x8007A790u, "< 4)", "< (g_six ? 6 : 4))"},
    {"ENG", 0x8007A88Cu, "< 4)", "< (g_six ? 6 : 4))"},
    {"ENG", 0x8007B168u, "< 4)", "< (g_six ? 6 : 4))"},
    // a kill row holds four victims: teams 5 and 6 as victims have a table of their own
    {"ENG", 0x8007A7C0u, "c->r[2] =", "if (g_six) six_kill(c); c->r[2] ="},
    {"ENG", 0x800A6558u, "(u32)mem_read16(c->r[17])", "(g_six ? six_kills(c) : (u32)mem_read16(c->r[17]))"},
    // the awards: the game's hold four teams, six.cpp's six
    {"ENG", 0x8007A9B4u, "c->r[29] = c->r[29] - 224u;", "if (g_six) { six_awards(c->r[4]); return; } c->r[29] = c->r[29] - 224u;"},
    // pads
    {"SYS", 0x800417A4u, "c->r[2] =", "if (g_six) six_pads(); c->r[2] ="},
    // the options of a player (button layout, vibration, cameras): players 5 and 6 have their own copy
    {"SYS", 0x80043708u, "c->r[2] + 12u", "c->r[2] + 12u + (g_six ? six_options(c->r[4]) : 0u)"},
    {"SYS", 0x80043568u, nullptr, "if (g_six) six_options_init();"},
    {"SYS", 0x80043AA0u, "< 0x4u", "< (g_six ? 6u : 4u)"},
    {"SYS", 0x80043AB4u, "c->r[2] + c->r[5]", "c->r[2] + c->r[5] + (g_six ? six_options(c->r[5]) : 0u)"},
    {"SYS", 0x80043AC0u, nullptr, "if (g_six) six_camera_all(c->r[4]);"},
    // a battle's start puts every player's camera back to normal (ENG 800A1FD4 loop): players 5 and 6 too, or
    // they keep the results' end camera (letterbox, no HUD) for the whole next battle
    {"ENG", 0x800A44DCu, "(s32)c->r[17] < 4", "(s32)c->r[17] < (g_six ? 6 : 4)"},
    {"ENG", 0x8009FEACu, "c->r[3] + c->r[2]", "c->r[3] + c->r[2] + (g_six ? six_options(c->r[2] >> 2) : 0u)"},
    {"ENG", 0x800A08E4u, "c->r[3] + c->r[2]", "c->r[3] + c->r[2] + (g_six ? six_options(c->r[2]) : 0u)"},
    {"ENG", 0x800A0928u, "c->r[2] + c->r[3]", "c->r[2] + c->r[3] + (g_six ? six_options(c->r[3]) : 0u)"},
    {"ENG", 0x800AF1E4u, "c->r[30] + c->r[2]", "c->r[30] + c->r[2] + (g_six ? six_options(c->r[30]) : 0u)"},
    {"ENG", 0x800AF320u, "c->r[30] + c->r[2]", "c->r[30] + c->r[2] + (g_six ? six_options(c->r[30]) : 0u)"},
    {"ENG", 0x800AF354u, "c->r[2] + c->r[30]", "c->r[2] + c->r[30] + (g_six ? six_options(c->r[30]) : 0u)"},
    {"ENG", 0x800AF37Cu, "c->r[2] + c->r[30]", "c->r[2] + c->r[30] + (g_six ? six_options(c->r[30]) : 0u)"},
    {"ENG", 0x800AFAC4u, "c->r[30] << 2", "(c->r[30] << 2) + (g_six ? six_options(c->r[30]) : 0u)"},
    // the end of a battle and its set-up stop the motors of four pads
    {"GAME", 0x800F0A28u, nullptr, "if (g_six) six_motors_off();"},
    {"ENG", 0x800A4A0Cu, nullptr, "if (g_six) six_motors_off();"},
    // a crate with a buddy: the 24 places for units (below) are shared by five or six teams
    {"ENG", 0x80073710u, nullptr, "if (g_six && !six_room(c->r[17])) c->r[3] = 0;"},
    // a team filled up (BOMB-BALL: 3 at the start and after a goal) gets its share of the 24 places at most, and no unit
    // comes out of an object (ENG 80064B18) when no place is left
    {"ENG", 0x80079D9Cu, "c->r[5] + 0u", "(g_six ? six_fill(c) : c->r[5] + 0u)"},
    {"ENG", 0x80067054u, nullptr, "if (g_six && six_full()) goto L_800670A0;"},
    {"ENG", 0x80067090u, nullptr, "if (g_six && six_full()) goto L_800670A0;"},
    // Four Fords, a 47th map (file 46) in BATTLE SELECT (runtime/cdrom.cpp: built at start from the disc): the map list
    // wraps after it for death match (the other types' lists end at 45 as before), and wherever the menu looks a map
    // up (its levels, whether it is open, its name) file 46 is Quarry's (file 6), death match only; picking it stores
    // file 6 and has Quarry's level read from the built one
    {"MNU", 0x800CB580u, "0x2Du", "extra_last_menu()"},
    {"MNU", 0x800CBC0Cu, "0x2Du", "extra_last_menu()"},
    {"MNU", 0x800CBCA8u, "0x2Du", "extra_last_menu()"},
    {"MNU", 0x800CE4A0u, "0x2Du", "extra_last(c->r[5])"},   // 800CC158 / 800CC280: the next / previous map of type a1
    {"MNU", 0x800CE57Cu, "0x2Du", "extra_last(c->r[5])"},
    {"MNU", 0x800CE5CCu, "0x2Du", "extra_last(c->r[5])"},
    {"MNU", 0x800CE574u, "0x2Eu", "(extra_last(c->r[5]) + 1u)"},
    {"MNU", 0x800CE698u, "0x2Eu", "(extra_last(c->r[5]) + 1u)"},
    {"MNU", 0x800CE4B0u, "c->r[7] << 2", "extra_file(c->r[7]) << 2"},
    {"MNU", 0x800CE5D4u, "c->r[7] << 2", "extra_file(c->r[7]) << 2"},
    {"MNU", 0x800CE4BCu, "c->r[7] + c->r[17]", "extra_file(c->r[7]) + c->r[17]"},
    {"MNU", 0x800CE5E0u, "c->r[7] + c->r[17]", "extra_file(c->r[7]) + c->r[17]"},
    {"MNU", 0x800CE500u, "(u32)mem_read8((c->r[3] + 1u))", "extra_type(c->r[7], (u32)mem_read8((c->r[3] + 1u)))"},
    {"MNU", 0x800CE624u, "(u32)mem_read8((c->r[3] + 1u))", "extra_type(c->r[7], (u32)mem_read8((c->r[3] + 1u)))"},
    {"MNU", 0x800CE410u, "c->r[4] << 2", "extra_file(c->r[4]) << 2"},
    {"MNU", 0x800CB758u, "(u32)mem_read16((c->r[30] + 5798u))", "extra_file((u32)mem_read16((c->r[30] + 5798u)))"},
    {"MNU", 0x800CB804u, "mem_write16(", "if (g_extra) extra_pick(c); mem_write16("},
    {"MNU", 0x800CC158u, nullptr, "if (g_extra) extra_label(c);"},
    {"EXE", 0x8001A234u, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"SYS", 0x800432DCu, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"MNU", 0x800C5974u, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"MNU", 0x800C71ECu, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"MNU", 0x800CD720u, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"ROT", 0x800C4A10u, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"ROT", 0x800C4A64u, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"ROT", 0x800C4B40u, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"ROT", 0x800CAB44u, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    // the units (buddies and ghosts): the game has 16 places at 80110058 and no RAM after them, so with g_six they live
    // at SIX_UNITS (runtime/rec.h), 24 places: six teams of four. Every function that finds a unit from its place number
    // (unit = 80110058 + place * 932) gets the new address; the list gets 24 places, the units 8 more colour tables
    // (CLUTs), and the loops that make and unmake them at the start and end of the game run over 24.
    {"ENG", 0x8008B910u, "c->r[2] + 8972u", "(g_six ? SIX_UNITS : c->r[2] + 8972u)"},
    {"ENG", 0x8008C06Cu, "c->r[2] + 8972u", "(g_six ? SIX_UNITS : c->r[2] + 8972u)"},
    {"GAME", 0x800E3294u, "c->r[2] + 8972u", "(g_six ? SIX_UNITS : c->r[2] + 8972u)"},
    {"GAME", 0x800E3490u, "c->r[4] + 8972u", "(g_six ? SIX_UNITS : c->r[4] + 8972u)"},
    {"GAME", 0x800E3740u, "c->r[3] + 8972u", "(g_six ? SIX_UNITS : c->r[3] + 8972u)"},
    {"GAME", 0x800E3804u, "c->r[2] + 8972u", "(g_six ? SIX_UNITS : c->r[2] + 8972u)"},
    {"GAME", 0x800E3BF8u, "c->r[3] + 8972u", "(g_six ? SIX_UNITS : c->r[3] + 8972u)"},
    {"GAME", 0x800E3EDCu, "c->r[2] + 8972u", "(g_six ? SIX_UNITS : c->r[2] + 8972u)"},
    {"GAME", 0x800E4100u, "c->r[2] + 8972u", "(g_six ? SIX_UNITS : c->r[2] + 8972u)"},
    {"GAME", 0x800E4154u, "c->r[2] + 8972u", "(g_six ? SIX_UNITS : c->r[2] + 8972u)"},
    {"TUTO", 0x8011C160u, "c->r[2] + 8972u", "(g_six ? SIX_UNITS : c->r[2] + 8972u)"},
    {"TUTO", 0x8011C30Cu, "c->r[2] + 8972u", "(g_six ? SIX_UNITS : c->r[2] + 8972u)"},
    {"TUTO", 0x8011D17Cu, "c->r[2] + 8972u", "(g_six ? SIX_UNITS : c->r[2] + 8972u)"},
    {"TUTO", 0x8011D49Cu, "c->r[2] + 8972u", "(g_six ? SIX_UNITS : c->r[2] + 8972u)"},
    {"GAME", 0x800E3234u, "0x10u", "(g_six ? SIX_UNIT_PLACES : 0x10u)"},
    {"GAME", 0x800E3284u, "0x21u", "(g_six ? SIX_UNIT_PLACES + 17u : 0x21u)"},
    {"GAME", 0x800E328Cu, "0xFu", "(g_six ? SIX_UNIT_PLACES - 1u : 0xFu)"},
    {"GAME", 0x800E4104u, "0xFu", "(g_six ? SIX_UNIT_PLACES - 1u : 0xFu)"},
    {"GAME", 0x800E4160u, "14912u", "(g_six ? SIX_UNIT_PLACES * 932u : 14912u)"},
    // a hit on a unit: its team's strength divides the damage (by strength + 1), a u16 at 8004B394 + 50 for each of
    // four teams; teams 5 and 6 get team 1's (six_strength)
    {"ENG", 0x8005B3C0u, "mem_read16((c->r[3] + 50u))", "six_strength(c->r[3] + 50u)"},
    // your own BATTLE TOYS presets after BIKES (runtime/battle_toys_game.cpp; without any, each call gives what the
    // instruction does): BATTLE SELECT's list length (stepping right and left), whether an index is open, the index
    // kept from the last battle, the name and the icons; then the crate contents the battle loads with
    {"MNU", 0x800CBFF0u, "< 25)", "< (s32)bt_count(25u))"},
    {"MNU", 0x800CC040u, "0x19u", "bt_count(0x19u)"},
    {"MNU", 0x800CC010u, "(u32)mem_read8(c->r[2])", "bt_open(c->r[2])"},
    {"MNU", 0x800CC07Cu, "(u32)mem_read8(c->r[2])", "bt_open(c->r[2])"},
    {"MNU", 0x800CB500u, "(u16)c->r[3]", "(u16)bt_clamp(c->r[3])"},
    {"MNU", 0x800CC6C4u, "mem_read32((c->r[2] + 660u))", "bt_name(c->r[2] + 660u)"},
    {"MNU", 0x800CC7B8u, "mem_read32(c->r[2])", "bt_icons(c->r[2])"},
    {"ENG", 0x800832B0u, "mem_read32((c->r[4] + 440u))", "bt_crates(c->r[16], c->r[4] + 440u)"},
    // BATTLE SELECT's BATTLE LIMIT (s16 at 800CF394): 0 is INFINITE (the text before SHORT; START gives the battle no
    // time and no score limit), but the game steps through 1..3 (Death Match) or 1..6 only. INFINITE comes after the
    // last one: right past it gives 0, not 1 (and from 0, right gives 1 as it is); left keeps 0 from 1 and goes to the
    // last one from 0 (the bgtz after this sll then tests the new value + 1). As BATTLE SELECT opens, a kept 0 is
    // INFINITE when a battle was kept (SETTINGS + 108, s0 = SETTINGS), else SHORT as before (both are 0 at start)
    {"MNU", 0x800CBDCCu, "0x1u", "0x0u"},
    {"MNU", 0x800CBE14u, "c->r[3] << 16", "(c->r[3] + 1u) << 16"},
    {"MNU", 0x800CB564u, "(u16)c->r[17]", "(u16)(mem_read32(c->r[16] + 108u) ? 0u : c->r[17])"},
    // online: the radar's mark functions (entry hooks below) before they return
    {"ENG", 0x8008B32Cu, nullptr, "online_radar_mark_end();"},
    {"ENG", 0x8008B5F4u, nullptr, "online_radar_mark_end();"},
    // co-op (runtime/coop.cpp): a team whose player plays in another team gets no player when its units are made
    // (the level's units: s4 below the views, s4 below the players; the battle types' units: s5 human, s0 a player's)
    {"ENG", 0x80070920u, nullptr, "if (g_coop && coop_freed(c->r[20])) c->r[2] = 0;"},
    {"ENG", 0x80070AB0u, nullptr, "if (g_coop && coop_freed(c->r[20])) c->r[2] = 0;"},
    {"ENG", 0x80079EF8u, nullptr, "if (g_coop && coop_freed_team(c->r[18])) c->r[21] = c->r[16] = 0;"},
    // the switch (triangle): past the units the team's other players steer; a player without a unit gets a free one of
    // its team in this match, which is its team (+52)
    {"ENG", 0x800A0304u, nullptr, "if (g_coop && coop_taken(c->r[16], c->r[18])) c->r[2] = 0x300u;"},
    {"ENG", 0x800A034Cu, nullptr, "if (g_coop) c->r[16] = coop_free(c->r[18], c->r[16]);"},
    {"ENG", 0x800A0360u, nullptr, "if (g_coop) c->r[3] = coop_owner(c->r[2], c->r[18], c->r[3]);"},
    // a player's unit died: the next one is one no other player steers (or none)
    {"ENG", 0x8009FFE4u, nullptr, "if (g_coop) c->r[17] = coop_next(c->r[20], c->r[17], c->r[19]);"},
    // the HUD's capsules (ENG 80079A14): the arrow under the view's player's unit (v0 just loaded, s1 the capsule's
    // unit) goes under the units the team's other players steer too, half its size once its quad is written (a3)
    {"ENG", 0x8007C204u, nullptr, "if (g_coop) coop_hud_mate(c);"},
    {"ENG", 0x8007C3ACu, nullptr, "if (g_coop) coop_hud_small(c);"},
    // the sounds: with two views or more the game plays them all at full volume wherever they are (0x80048104, set at
    // ENG 800A2160); in co-op each view's camera is kept once it is drawn (the last view here, the others at the call
    // hook 800A0A48) and a sound has the nearest view's volume (coop.cpp)
    {"ENG", 0x800A3154u, nullptr, "if (g_coop) coop_view_camera(c->r[18]);"},
    {"SYS", 0x8003DF90u, nullptr, "if (g_coop && coop_sound(c)) goto L_8003E0A8;"},
    // the teams' first units (ENG 8006E230): with one human player a story mission makes all the level says (how many
    // at 8006E3B0, then in ENG 8006E444 each one's type at 8006E494, its weapon and what it carries at 8006E7CC: the
    // commando, the bus, the generals, the boss), with more one plain buddy a team; a co-op mission is one player's
    {"ENG", 0x800706FCu, nullptr, "if (coop_story()) c->r[3] = 1;"},
    {"ENG", 0x800707E0u, nullptr, "if (coop_story()) c->r[2] = 1;"},
    {"ENG", 0x80070B18u, nullptr, "if (coop_story()) c->r[3] = 1;"},
    // the record ENG 8006E444 makes a team's unit from: player 1's team's first one is kept; once all are made (the
    // loop's test at 8006E400 fails), a unit more for each other player when the team's base is destroyed from the
    // start (coop.cpp)
    {"ENG", 0x80070724u, nullptr, "if (coop_story()) coop_first_unit(c);"},
    {"ENG", 0x8007074Cu, nullptr, "if (coop_story() && !c->r[2]) coop_first_units_made(c);"},
    // the scene that shows a new kind of buddy (camera mode 8, ENG 8009FA04): in a story battle (the setup's +18 is 0)
    // a player's first unit (8006E6A4) or a unit a player's unit makes (80071530, the maker's player then steers it)
    // whose kind has it (kind +68 bit 0); never in co-op, where the scene's camera got stuck once a teammate took a unit
    {"ENG", 0x800709F0u, nullptr, "if (coop_story()) c->r[3] = 1;"},
    {"ENG", 0x8007387Cu, nullptr, "if (coop_story()) c->r[2] = 1;"},
    // an enemy group's target, team 1's +28 (the unit its player steers): in co-op the nearest player's (coop.cpp)
    {"GAME", 0x80102D88u, nullptr, "if (coop_story()) coop_target(c);"},
    // a weapon without a target of its own takes team 1's first unit (BOSS A NOVA's ray): the nearest player's
    {"GAME", 0x8010CF8Cu, nullptr, "if (coop_story()) coop_ray_target(c);"},
    // a mission script gives a unit its target (a0 the unit, a1 the target; command 92 keeps the nearest unit it
    // found at the time): a player's unit becomes the nearest player's, picked again as the players move (coop.cpp)
    {"GAME", 0x800DF904u, nullptr, "if (coop_story()) coop_script_target(c);"},
    // TEAM SELECT, a player's slot (a1 1 to 3, s0 the slot, v1 its state, s2 its pad's buttons): R1 joins a team
    {"MNU", 0x800CA1A4u, nullptr, "coop_menu_slot(c);"},
    // a Death Match ends when the players' teams (teams below the human count, a0) have no unit left: a team left
    // to the computer is not one of them (v1 = its lost flag: as if lost)
    {"GAME", 0x800F20E0u, nullptr, "if (g_coop && coop_freed(c->r[4])) c->r[3] = 1;"},
    // START pauses for a player with a unit (v0): a co-op player waiting for a buddy too
    {"ENG", 0x800A5094u, nullptr, "if (g_coop && !c->r[2]) c->r[2] = 1;"},
};
// code run at a function's entry, and after the call (jal) at an address
static Hook k_entry_hooks[] = {
    {"ENG", 0x8007039Cu, "if (g_six) six_crates(c);"},
    {"ENG", 0x8007057Cu, "if (g_six) six_before_spawn(c);"},
    {"ENG", 0x8007B0C0u, "if (g_six) six_kill_reset();"},
    {"ENG", 0x800A4388u, "if (g_six) six_humans(c);"},
    {"ENG", 0x800A4388u, "coop_match(c);"},   // co-op (runtime/coop.cpp): who plays in which team
    {"ENG", 0x800A0274u, "if (g_coop) coop_frame(c);"}, // co-op: a player without a unit takes a free one
    {"ENG", 0x800A4B0Cu, "if (g_six) six_pad_index(c);"},
    // a level's teams take their colours from the match setup (+42 to +48): in a story mission with random_colours
    // on, teams 2 to 4 get colours drawn first (runtime/story_colours.cpp)
    {"ENG", 0x800A67F0u, "story_colours(c);"},
    {"GAME", 0x800E3470u, "if (g_six) six_unit();"},
    {"GAME", 0x800F0800u, "if (g_six && six_not_over(c)) return;"}, // a Death Match ends with one team left
    // online TEAM SELECT: no strength stars (full strength for all); with 5 or 6 players the screen's panels and
    // arrows make way for the port's six (online_menu.cpp: flow_draw)
    {"MNU", 0x800CAE28u, "if (online_no_stars()) return;"},
    {"MNU", 0x800CCE8Cu, "if (online_ts_hide(c->r[31])) return;"},
    {"MNU", 0x800CD7CCu, "if (online_ts_hide(c->r[31])) return;"},
    // online: a mark on the radar (2 players, 3 or more); the other players' units are left out (online_view.cpp)
    {"ENG", 0x8008ADE8u, "online_radar_mark(c->r[31], c->r[7]);"},
    {"ENG", 0x8008B338u, "online_radar_mark(c->r[31], c->r[5]);"},
};
static Hook k_call_hooks[] = {
    {"ENG", 0x800705C0u, "if (g_six || six_hill()) six_spawn(c);"},
    // more land (six.cpp, Chocks Wahay! only, g_six or a hidden run's TB_MORE_LAND=1): after the zone map, the cliffs at
    // the map's edge become ground; the heights' bounds and the light are worked out again
    {"ENG", 0x800A7D9Cu, "six_more_land(c);"},
    // co-op: after the teams' first units, every co-op player asks for a buddy of its team
    {"ENG", 0x800A4D50u, "if (g_coop) coop_start(c);"},
    // co-op: at the end of a battle, after the winners' YOU WIN (GAME 800EEA7C); the losers' came before
    {"GAME", 0x800F0D14u, "if (g_coop) coop_results();"},
    // co-op: a view but the last is drawn, its camera is kept for the sounds (coop.cpp; the last one at ENG 800A0DA0)
    {"ENG", 0x800A2E00u, "if (g_coop) coop_view_camera(c->r[18]);"},
};
// Tables with room for four, moved to free RAM (layout: runtime/six.cpp): in every function that holds one of `at`,
// "register + imm" (the table's address, its upper half in the register) becomes the new address.
static const MoveImm k_move_imm[] = {
    {0, -13704, 0x8000A400u}, {0, -13534, 0x8000A4AAu}, {0, -13684, 0x8000A414u},              // players
    {1, 96, 0x8000AC00u},                                                                    // cameras
    {2, 828, 0x8000AF00u},                                                                    // views
    {3, -10608, 0x8000B000u}, {3, -10604, 0x8000B004u}, {3, -10600, 0x8000B008u},              // view, camera, player
    {4, -16768, 0x8000B080u}, {4, -16760, 0x8000B088u}, {4, -16748, 0x8000B094u}, {4, -16730, 0x8000B0A6u}, // kill rows
};
static Move k_moves[] = {
    {"ENG", 0, {0x80070060u, 0x8007094Cu, 0x80079F6Cu, 0x8009F460u, 0x8009FF6Cu, 0x800A0288u, 0x800A0978u, 0x800A4BC0u, 0x800A5070u}},
    {"MNU", 0, {0x800C9E6Cu, 0x800CB6BCu}},
    {"SYS", 0, {0x8003A9ECu, 0x8003A9F8u, 0x8003AA20u, 0x8003AAFCu}},
    {"TUTO", 0, {0x8011AFF4u, 0x8011B78Cu, 0x8011C2A0u}},
    {"ENG", 1, {0x800A1A6Cu, 0x800A1AF0u}},
    {"ENG", 2, {0x800ACAF0u, 0x800ACB40u}},
    {"ENG", 3, {0x80063D18u, 0x80063F88u, 0x800721F0u, 0x800726E4u, 0x800A2DA0u, 0x800A4994u, 0x800A4B60u, 0x800A7094u}},
    {"GAME", 3, {0x800F0DB4u, 0x800F0FA4u, 0x800F13A0u, 0x800F144Cu}},
    {"SYS", 3, {0x80041C4Cu}},
    {"ENG", 4, {0x8007A728u, 0x8007A79Cu, 0x8007A8A4u, 0x8007A8E8u, 0x8007AA0Cu, 0x8007AAA0u, 0x8007AC84u, 0x8007AF68u,
                0x8007AFA4u, 0x8007B0C8u, 0x800A5F0Cu, 0x800A61D0u, 0x800A6424u, 0x800A64E0u}},
    {"GAME", 4, {0x800F1EFCu, 0x800F1F10u, 0x800F1F74u, 0x800F1FB4u}},
};
// ENG code with the same numbers for other tables: must not share a function with a moved one
static const u32 k_move_keep[] = {0x8006F578u, 0x8006F8F0u, 0x8006F984u, 0x8006F9B0u, 0x8006FA24u, 0x80090D9Cu, 0x800922ACu, 0x8009CEACu};
