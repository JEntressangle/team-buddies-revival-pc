// region_usa.inc - the recompiler's patch tables for the USA build of the game (SLUS-00869): the addresses of
// the code they change and the immediates they look for are this build's. Included by recomp.cpp (namespace
// usa); region_pal.inc is the same for the European build, made from this file by tools/region_pal.py.

// Runtime hooks called when a game function returns (declared in runtime/rec.h), for port options that change
// what the game computes. ENG 800AAA14 builds the view frustum's planes; the widescreen hack opens the side ones.
static const RetHook k_return_hooks[] = {
    {"ENG", 0x800AAA14u, "rt_hook_frustum_planes"},
};

// More than four players (runtime/six.cpp, switch g_six). The game's tables hold four, so its code is patched
// here: with g_six off every patched statement computes what the game's own code does (offline: also the two
// bases_online lines, which act only online).
// A patch changes the C emitted for one instruction: `from` (once in it) becomes `to`; without `from`, `to` runs
// after the instruction.
static Patch k_patches[] = {
    // neutral teams start at 6 instead of 4
    {"ENG", 0x8006D108u, "+ 4u", "+ (g_six ? 6u : 4u)"},
    {"ENG", 0x8006D290u, "+ 4u", "+ (g_six ? 6u : 4u)"},
    {"ENG", 0x8006D514u, "+ 4u", "+ (g_six ? 6u : 4u)"},
    {"ENG", 0x8006D554u, "+ 4u", "+ (g_six ? 6u : 4u)"},
    {"ENG", 0x8006D2BCu, "- 20504u", "- (g_six ? 20048u : 20504u)"},
    {"ENG", 0x8006D348u, "- 20504u", "- (g_six ? 20048u : 20504u)"},
    {"ENG", 0x8006D2C0u, "- 912u", "- (g_six ? 1368u : 912u)"},
    // CAPTURE: two neutral groups (six.cpp six_groups): the count the teams are set up with, the loop over the groups,
    // the units of the level kept (groups below this number), and the other kinds' entries of the groups left out
    {"ENG", 0x8006D100u, "(u32)mem_read16(c->r[22])", "(g_six ? six_groups(mem_read16(c->r[22])) : (u32)mem_read16(c->r[22]))"},
    {"ENG", 0x8006D318u, "(u32)mem_read16(c->r[22])", "(g_six ? six_groups(mem_read16(c->r[22])) : (u32)mem_read16(c->r[22]))"},
    {"ENG", 0x8006D3A8u, "mem_read32((c->r[2] - 15584u))", "(g_six ? six_groups(mem_read32((c->r[2] - 15584u))) : mem_read32((c->r[2] - 15584u)))"},
    {"ENG", 0x8006D500u, nullptr, "if (g_six && six_dropped(mem_read8(c->r[17] + 2u))) goto L_8006D55C;"},
    // and the zones of the groups: the team a unit is checked with (s2, team +52), as with four players
    {"GAME", 0x800EA4F0u, nullptr, "if (g_six) c->r[18] = six_zone_team(c->r[18]);"},
    // BATTLE SELECT's list of maps is in: online with 3-6 players Battle Hill too (six.cpp)
    {"MNU", 0x800CC0E4u, nullptr, "six_menu_maps();"},
    // the map's bases and the teams' first units: copies with a base and a row for every team (also on Battle Hill
    // online with 3 or 4 teams: six_hill, set at the level's objects by six_hill_level)
    {"GAME", 0x800E2F58u, nullptr, "if (g_six || six_hill()) six_bases(c);"},
    {"ENG", 0x8006EC10u, nullptr, "if (g_six) six_perm(c);"},
    // online, every battle: the order in which the teams get the bases (six.cpp: bases_online); 8006EC18 is on the way
    // of every battle type, 8006ED48 after the loop over the teams
    {"ENG", 0x8006EC18u, nullptr, "if (netplay_active()) bases_online(c);"},
    {"ENG", 0x8006ED48u, nullptr, "if (netplay_active()) bases_online_end(c);"},
    // the ground's animation records: room for the pads of 6 added bases (4 records of 16 bytes each)
    {"ENG", 0x800A6138u, nullptr, "if (g_six || six_hill()) c->r[4] = c->r[4] + 384u;"},
    // the level's objects: a house and a flag pole for every added base
    {"ENG", 0x800A5BC0u, nullptr, "if (g_six || six_hill_level()) six_objects(c);"},
    {"ENG", 0x800A5CB8u, "c->r[16] =", "if (g_six || six_hill()) six_record(c); c->r[16] ="},
    {"ENG", 0x800A5DF4u, "c->r[4] =", "if (g_six || six_hill()) six_records_end(c); c->r[4] ="},
    {"ENG", 0x800A61FCu, nullptr, "if (g_six || six_hill()) six_ground();"},
    {"GAME", 0x800E3214u, nullptr, "if (g_six || six_hill()) six_house(c);"},
    // the level's crate drop zones: one for every added base, where the map gives each of its own one
    {"GAME", 0x800E2034u, nullptr, "if (g_six) c->r[18] = six_zones(c->r[2]);"},
    // the count of player teams at a battle's start
    {"ENG", 0x800A2424u, "0x2u", "(g_six ? 0x6u : 0x2u)"},
    {"ENG", 0x800A243Cu, "mem_write32(", "if (!g_six) mem_write32("},
    // loops over players, cameras, views and kill rows
    {"ENG", 0x8009D0FCu, "0x4u", "(g_six ? 0x6u : 0x4u)"},
    {"ENG", 0x8009E5C8u, "0x3u", "(g_six ? 0x5u : 0x3u)"},
    {"ENG", 0x8009F6FCu, "0x4u", "(g_six ? 0x6u : 0x4u)"},
    {"ENG", 0x800AA7E4u, "0x2Du", "(g_six ? 0x3Fu : 0x2Du)"},
    {"ENG", 0x800A4D68u, "0x4u", "(g_six ? 0x6u : 0x4u)"},
    {"ENG", 0x80078360u, "< 4)", "< (g_six ? 6 : 4))"},
    {"ENG", 0x800783DCu, "< 4)", "< (g_six ? 6 : 4))"},
    {"ENG", 0x800784D8u, "< 4)", "< (g_six ? 6 : 4))"},
    {"ENG", 0x80078DB4u, "< 4)", "< (g_six ? 6 : 4))"},
    // a kill row holds four victims: teams 5 and 6 as victims have a table of their own
    {"ENG", 0x8007840Cu, "c->r[2] =", "if (g_six) six_kill(c); c->r[2] ="},
    {"ENG", 0x800A4228u, "(u32)mem_read16(c->r[17])", "(g_six ? six_kills(c) : (u32)mem_read16(c->r[17]))"},
    // the awards: the game's hold four teams, six.cpp's six
    {"ENG", 0x80078600u, "c->r[29] = c->r[29] - 224u;", "if (g_six) { six_awards(c->r[4]); return; } c->r[29] = c->r[29] - 224u;"},
    // pads
    {"SYS", 0x80040A04u, "c->r[2] =", "if (g_six) six_pads(); c->r[2] ="},
    // the options of a player (button layout, vibration, cameras): players 5 and 6 have their own copy
    {"SYS", 0x80042968u, "c->r[2] + 12u", "c->r[2] + 12u + (g_six ? six_options(c->r[4]) : 0u)"},
    {"SYS", 0x800427C8u, nullptr, "if (g_six) six_options_init();"},
    {"SYS", 0x80042CF4u, "< 0x4u", "< (g_six ? 6u : 4u)"},
    {"SYS", 0x80042D08u, "c->r[2] + c->r[5]", "c->r[2] + c->r[5] + (g_six ? six_options(c->r[5]) : 0u)"},
    {"SYS", 0x80042D14u, nullptr, "if (g_six) six_camera_all(c->r[4]);"},
    // a battle's start puts every player's camera back to normal (ENG 800A1FD4 loop): players 5 and 6 too, or
    // they keep the results' end camera (letterbox, no HUD) for the whole next battle
    {"ENG", 0x800A2128u, "(s32)c->r[17] < 4", "(s32)c->r[17] < (g_six ? 6 : 4)"},
    {"ENG", 0x8009DAF8u, "c->r[3] + c->r[2]", "c->r[3] + c->r[2] + (g_six ? six_options(c->r[2] >> 2) : 0u)"},
    {"ENG", 0x8009E530u, "c->r[3] + c->r[2]", "c->r[3] + c->r[2] + (g_six ? six_options(c->r[2]) : 0u)"},
    {"ENG", 0x8009E574u, "c->r[2] + c->r[3]", "c->r[2] + c->r[3] + (g_six ? six_options(c->r[3]) : 0u)"},
    {"ENG", 0x800ACED0u, "c->r[30] + c->r[2]", "c->r[30] + c->r[2] + (g_six ? six_options(c->r[30]) : 0u)"},
    {"ENG", 0x800AD00Cu, "c->r[30] + c->r[2]", "c->r[30] + c->r[2] + (g_six ? six_options(c->r[30]) : 0u)"},
    {"ENG", 0x800AD040u, "c->r[2] + c->r[30]", "c->r[2] + c->r[30] + (g_six ? six_options(c->r[30]) : 0u)"},
    {"ENG", 0x800AD068u, "c->r[2] + c->r[30]", "c->r[2] + c->r[30] + (g_six ? six_options(c->r[30]) : 0u)"},
    {"ENG", 0x800AD7B0u, "c->r[30] << 2", "(c->r[30] << 2) + (g_six ? six_options(c->r[30]) : 0u)"},
    // the end of a battle and its set-up stop the motors of four pads
    {"GAME", 0x800EE744u, nullptr, "if (g_six) six_motors_off();"},
    {"ENG", 0x800A2658u, nullptr, "if (g_six) six_motors_off();"},
    // a crate with a buddy: the 24 places for units (below) are shared by five or six teams
    {"ENG", 0x800713C4u, nullptr, "if (g_six && !six_room(c->r[17])) c->r[3] = 0;"},
    // a team filled up (BOMB-BALL: 3 at the start and after a goal) gets its share of the 24 places at most, and no unit
    // comes out of an object (ENG 80064B18) when no place is left
    {"ENG", 0x800779E8u, "c->r[5] + 0u", "(g_six ? six_fill(c) : c->r[5] + 0u)"},
    {"ENG", 0x80064D08u, nullptr, "if (g_six && six_full()) goto L_80064D54;"},
    {"ENG", 0x80064D44u, nullptr, "if (g_six && six_full()) goto L_80064D54;"},
    // Four Fords, a 47th map (file 46) in BATTLE SELECT (runtime/cdrom.cpp: built at start from the disc): the map list
    // wraps after it for death match (the other types' lists end at 45 as before), and wherever the menu looks a map
    // up (its levels, whether it is open, its name) file 46 is Quarry's (file 6), death match only; picking it stores
    // file 6 and has Quarry's level read from the built one
    {"MNU", 0x800C926Cu, "0x2Du", "extra_last_menu()"},
    {"MNU", 0x800C98F8u, "0x2Du", "extra_last_menu()"},
    {"MNU", 0x800C9994u, "0x2Du", "extra_last_menu()"},
    {"MNU", 0x800CC18Cu, "0x2Du", "extra_last(c->r[5])"},   // 800CC158 / 800CC280: the next / previous map of type a1
    {"MNU", 0x800CC268u, "0x2Du", "extra_last(c->r[5])"},
    {"MNU", 0x800CC2B8u, "0x2Du", "extra_last(c->r[5])"},
    {"MNU", 0x800CC260u, "0x2Eu", "(extra_last(c->r[5]) + 1u)"},
    {"MNU", 0x800CC384u, "0x2Eu", "(extra_last(c->r[5]) + 1u)"},
    {"MNU", 0x800CC19Cu, "c->r[7] << 2", "extra_file(c->r[7]) << 2"},
    {"MNU", 0x800CC2C0u, "c->r[7] << 2", "extra_file(c->r[7]) << 2"},
    {"MNU", 0x800CC1A8u, "c->r[7] + c->r[17]", "extra_file(c->r[7]) + c->r[17]"},
    {"MNU", 0x800CC2CCu, "c->r[7] + c->r[17]", "extra_file(c->r[7]) + c->r[17]"},
    {"MNU", 0x800CC1ECu, "(u32)mem_read8((c->r[3] + 1u))", "extra_type(c->r[7], (u32)mem_read8((c->r[3] + 1u)))"},
    {"MNU", 0x800CC310u, "(u32)mem_read8((c->r[3] + 1u))", "extra_type(c->r[7], (u32)mem_read8((c->r[3] + 1u)))"},
    {"MNU", 0x800CC0FCu, "c->r[4] << 2", "extra_file(c->r[4]) << 2"},
    {"MNU", 0x800C9444u, "(u32)mem_read16((c->r[30] - 3182u))", "extra_file((u32)mem_read16((c->r[30] - 3182u)))"},
    {"MNU", 0x800C94F0u, "mem_write16(", "if (g_extra) extra_pick(c); mem_write16("},
    {"MNU", 0x800C9E44u, nullptr, "if (g_extra) extra_label(c);"},
    {"EXE", 0x8001A1DCu, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"SYS", 0x8004253Cu, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"MNU", 0x800C3660u, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"MNU", 0x800C4ED8u, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"MNU", 0x800CB40Cu, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"ROT", 0x800C26FCu, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"ROT", 0x800C2750u, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"ROT", 0x800C282Cu, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    {"ROT", 0x800C87D0u, "mem_write16(", "if (g_extra) extra_off(); mem_write16("},
    // the units (buddies and ghosts): the game has 16 places at 80110058 and no RAM after them, so with g_six they live
    // at SIX_UNITS (runtime/rec.h), 24 places: six teams of four. Every function that finds a unit from its place number
    // (unit = 80110058 + place * 932) gets the new address; the list gets 24 places, the units 8 more colour tables
    // (CLUTs), and the loops that make and unmake them at the start and end of the game run over 24.
    {"ENG", 0x80089550u, "c->r[2] + 88u", "(g_six ? SIX_UNITS : c->r[2] + 88u)"},
    {"ENG", 0x80089CACu, "c->r[2] + 88u", "(g_six ? SIX_UNITS : c->r[2] + 88u)"},
    {"GAME", 0x800E0FB0u, "c->r[2] + 88u", "(g_six ? SIX_UNITS : c->r[2] + 88u)"},
    {"GAME", 0x800E11ACu, "c->r[4] + 88u", "(g_six ? SIX_UNITS : c->r[4] + 88u)"},
    {"GAME", 0x800E145Cu, "c->r[3] + 88u", "(g_six ? SIX_UNITS : c->r[3] + 88u)"},
    {"GAME", 0x800E1520u, "c->r[2] + 88u", "(g_six ? SIX_UNITS : c->r[2] + 88u)"},
    {"GAME", 0x800E1914u, "c->r[3] + 88u", "(g_six ? SIX_UNITS : c->r[3] + 88u)"},
    {"GAME", 0x800E1BF8u, "c->r[2] + 88u", "(g_six ? SIX_UNITS : c->r[2] + 88u)"},
    {"GAME", 0x800E1E1Cu, "c->r[2] + 88u", "(g_six ? SIX_UNITS : c->r[2] + 88u)"},
    {"GAME", 0x800E1E70u, "c->r[2] + 88u", "(g_six ? SIX_UNITS : c->r[2] + 88u)"},
    {"TUTO", 0x80119EA0u, "c->r[2] + 88u", "(g_six ? SIX_UNITS : c->r[2] + 88u)"},
    {"TUTO", 0x8011A04Cu, "c->r[2] + 88u", "(g_six ? SIX_UNITS : c->r[2] + 88u)"},
    {"TUTO", 0x8011AEBCu, "c->r[2] + 88u", "(g_six ? SIX_UNITS : c->r[2] + 88u)"},
    {"TUTO", 0x8011B1DCu, "c->r[2] + 88u", "(g_six ? SIX_UNITS : c->r[2] + 88u)"},
    {"GAME", 0x800E0F50u, "0x10u", "(g_six ? SIX_UNIT_PLACES : 0x10u)"},
    {"GAME", 0x800E0FA0u, "0x21u", "(g_six ? SIX_UNIT_PLACES + 17u : 0x21u)"},
    {"GAME", 0x800E0FA8u, "0xFu", "(g_six ? SIX_UNIT_PLACES - 1u : 0xFu)"},
    {"GAME", 0x800E1E20u, "0xFu", "(g_six ? SIX_UNIT_PLACES - 1u : 0xFu)"},
    {"GAME", 0x800E1E7Cu, "14912u", "(g_six ? SIX_UNIT_PLACES * 932u : 14912u)"},
    // a hit on a unit: its team's strength divides the damage (by strength + 1), a u16 at 8004B394 + 50 for each of
    // four teams; teams 5 and 6 get team 1's (six_strength)
    {"ENG", 0x80059084u, "mem_read16((c->r[3] + 50u))", "six_strength(c->r[3] + 50u)"},
    // your own BATTLE TOYS presets after BIKES (runtime/battle_toys_game.cpp; without any, each call gives what the
    // instruction does): BATTLE SELECT's list length (stepping right and left), whether an index is open, the index
    // kept from the last battle, the name and the icons; then the crate contents the battle loads with
    {"MNU", 0x800C9CDCu, "< 25)", "< (s32)bt_count(25u))"},
    {"MNU", 0x800C9D2Cu, "0x19u", "bt_count(0x19u)"},
    {"MNU", 0x800C9CFCu, "(u32)mem_read8(c->r[2])", "bt_open(c->r[2])"},
    {"MNU", 0x800C9D68u, "(u32)mem_read8(c->r[2])", "bt_open(c->r[2])"},
    {"MNU", 0x800C91ECu, "(u16)c->r[3]", "(u16)bt_clamp(c->r[3])"},
    {"MNU", 0x800CA3B0u, "mem_read32((c->r[2] + 660u))", "bt_name(c->r[2] + 660u)"},
    {"MNU", 0x800CA4A4u, "mem_read32(c->r[2])", "bt_icons(c->r[2])"},
    {"ENG", 0x80080EFCu, "mem_read32((c->r[4] + 440u))", "bt_crates(c->r[16], c->r[4] + 440u)"},
    // BATTLE SELECT's BATTLE LIMIT (s16 at 800CF394): 0 is INFINITE (the text before SHORT; START gives the battle no
    // time and no score limit), but the game steps through 1..3 (Death Match) or 1..6 only. INFINITE comes after the
    // last one: right past it gives 0, not 1 (and from 0, right gives 1 as it is); left keeps 0 from 1 and goes to the
    // last one from 0 (the bgtz after this sll then tests the new value + 1). As BATTLE SELECT opens, a kept 0 is
    // INFINITE when a battle was kept (SETTINGS + 108, s0 = SETTINGS), else SHORT as before (both are 0 at start)
    {"MNU", 0x800C9AB8u, "0x1u", "0x0u"},
    {"MNU", 0x800C9B00u, "c->r[3] << 16", "(c->r[3] + 1u) << 16"},
    {"MNU", 0x800C9250u, "(u16)c->r[17]", "(u16)(mem_read32(c->r[16] + 108u) ? 0u : c->r[17])"},
    // online: the radar's mark functions (entry hooks below) before they return
    {"ENG", 0x80088F6Cu, nullptr, "online_radar_mark_end();"},
    {"ENG", 0x80089234u, nullptr, "online_radar_mark_end();"},
    // co-op (runtime/coop.cpp): a team whose player plays in another team gets no player when its units are made
    // (the level's units: s4 below the views, s4 below the players; the battle types' units: s5 human, s0 a player's)
    {"ENG", 0x8006E5D4u, nullptr, "if (g_coop && coop_freed(c->r[20])) c->r[2] = 0;"},
    {"ENG", 0x8006E764u, nullptr, "if (g_coop && coop_freed(c->r[20])) c->r[2] = 0;"},
    {"ENG", 0x80077B44u, nullptr, "if (g_coop && coop_freed_team(c->r[18])) c->r[21] = c->r[16] = 0;"},
    // the switch (triangle): past the units the team's other players steer; a player without a unit gets a free one of
    // its team in this match, which is its team (+52)
    {"ENG", 0x8009DF50u, nullptr, "if (g_coop && coop_taken(c->r[16], c->r[18])) c->r[2] = 0x300u;"},
    {"ENG", 0x8009DF98u, nullptr, "if (g_coop) c->r[16] = coop_free(c->r[18], c->r[16]);"},
    {"ENG", 0x8009DFACu, nullptr, "if (g_coop) c->r[3] = coop_owner(c->r[2], c->r[18], c->r[3]);"},
    // a player's unit died: the next one is one no other player steers (or none)
    {"ENG", 0x8009DC30u, nullptr, "if (g_coop) c->r[17] = coop_next(c->r[20], c->r[17], c->r[19]);"},
    // the HUD's capsules (ENG 80079A14): the arrow under the view's player's unit (v0 just loaded, s1 the capsule's
    // unit) goes under the units the team's other players steer too, half its size once its quad is written (a3)
    {"ENG", 0x80079E50u, nullptr, "if (g_coop) coop_hud_mate(c);"},
    {"ENG", 0x80079FF8u, nullptr, "if (g_coop) coop_hud_small(c);"},
    // the sounds: with two views or more the game plays them all at full volume wherever they are (0x80048104, set at
    // ENG 800A2160); in co-op each view's camera is kept once it is drawn (the last view here, the others at the call
    // hook 800A0A48) and a sound has the nearest view's volume (coop.cpp)
    {"ENG", 0x800A0DA0u, nullptr, "if (g_coop) coop_view_camera(c->r[18]);"},
    {"SYS", 0x8003D23Cu, nullptr, "if (g_coop && coop_sound(c)) goto L_8003D354;"},
    // the teams' first units (ENG 8006E230): with one human player a story mission makes all the level says (how many
    // at 8006E3B0, then in ENG 8006E444 each one's type at 8006E494, its weapon and what it carries at 8006E7CC: the
    // commando, the bus, the generals, the boss), with more one plain buddy a team; a co-op mission is one player's
    {"ENG", 0x8006E3B0u, nullptr, "if (coop_story()) c->r[3] = 1;"},
    {"ENG", 0x8006E494u, nullptr, "if (coop_story()) c->r[2] = 1;"},
    {"ENG", 0x8006E7CCu, nullptr, "if (coop_story()) c->r[3] = 1;"},
    // the record ENG 8006E444 makes a team's unit from: player 1's team's first one is kept; once all are made (the
    // loop's test at 8006E400 fails), a unit more for each other player when the team's base is destroyed from the
    // start (coop.cpp)
    {"ENG", 0x8006E3D8u, nullptr, "if (coop_story()) coop_first_unit(c);"},
    {"ENG", 0x8006E400u, nullptr, "if (coop_story() && !c->r[2]) coop_first_units_made(c);"},
    // the scene that shows a new kind of buddy (camera mode 8, ENG 8009FA04): in a story battle (the setup's +18 is 0)
    // a player's first unit (8006E6A4) or a unit a player's unit makes (80071530, the maker's player then steers it)
    // whose kind has it (kind +68 bit 0); never in co-op, where the scene's camera got stuck once a teammate took a unit
    {"ENG", 0x8006E6A4u, nullptr, "if (coop_story()) c->r[3] = 1;"},
    {"ENG", 0x80071530u, nullptr, "if (coop_story()) c->r[2] = 1;"},
    // an enemy group's target, team 1's +28 (the unit its player steers): in co-op the nearest player's (coop.cpp)
    {"GAME", 0x80100AD0u, nullptr, "if (coop_story()) coop_target(c);"},
    // a weapon without a target of its own takes team 1's first unit (BOSS A NOVA's ray): the nearest player's
    {"GAME", 0x8010ACD8u, nullptr, "if (coop_story()) coop_ray_target(c);"},
    // a mission script gives a unit its target (a0 the unit, a1 the target; command 92 keeps the nearest unit it
    // found at the time): a player's unit becomes the nearest player's, picked again as the players move (coop.cpp)
    {"GAME", 0x800DD620u, nullptr, "if (coop_story()) coop_script_target(c);"},
    // TEAM SELECT, a player's slot (a1 1 to 3, s0 the slot, v1 its state, s2 its pad's buttons): R1 joins a team
    {"MNU", 0x800C7E90u, nullptr, "coop_menu_slot(c);"},
    // a Death Match ends when the players' teams (teams below the human count, a0) have no unit left: a team left
    // to the computer is not one of them (v1 = its lost flag: as if lost)
    {"GAME", 0x800EFE2Cu, nullptr, "if (g_coop && coop_freed(c->r[4])) c->r[3] = 1;"},
    // START pauses for a player with a unit (v0): a co-op player waiting for a buddy too
    {"ENG", 0x800A2CE0u, nullptr, "if (g_coop && !c->r[2]) c->r[2] = 1;"},
};
// code run at a function's entry, and after the call (jal) at an address
static Hook k_entry_hooks[] = {
    {"ENG", 0x8006E050u, "if (g_six) six_crates(c);"},
    {"ENG", 0x8006E230u, "if (g_six) six_before_spawn(c);"},
    {"ENG", 0x80078D0Cu, "if (g_six) six_kill_reset();"},
    {"ENG", 0x800A1FD4u, "if (g_six) six_humans(c);"},
    {"ENG", 0x800A1FD4u, "coop_match(c);"},   // co-op (runtime/coop.cpp): who plays in which team
    {"ENG", 0x8009DEC0u, "if (g_coop) coop_frame(c);"}, // co-op: a player without a unit takes a free one
    {"ENG", 0x800A2758u, "if (g_six) six_pad_index(c);"},
    // a level's teams take their colours from the match setup (+42 to +48): in a story mission with random_colours
    // on, teams 2 to 4 get colours drawn first (runtime/story_colours.cpp)
    {"ENG", 0x800A44C0u, "story_colours(c);"},
    {"GAME", 0x800E118Cu, "if (g_six) six_unit();"},
    {"GAME", 0x800EE51Cu, "if (g_six && six_not_over(c)) return;"}, // a Death Match ends with one team left
    // online TEAM SELECT: no strength stars (full strength for all); with 5 or 6 players the screen's panels and
    // arrows make way for the port's six (online_menu.cpp: flow_draw)
    {"MNU", 0x800C8B14u, "if (online_no_stars()) return;"},
    {"MNU", 0x800CAB78u, "if (online_ts_hide(c->r[31])) return;"},
    {"MNU", 0x800CB4B8u, "if (online_ts_hide(c->r[31])) return;"},
    // online: a mark on the radar (2 players, 3 or more); the other players' units are left out (online_view.cpp)
    {"ENG", 0x80088A28u, "online_radar_mark(c->r[31], c->r[7]);"},
    {"ENG", 0x80088F78u, "online_radar_mark(c->r[31], c->r[5]);"},
};
static Hook k_call_hooks[] = {
    {"ENG", 0x8006E274u, "if (g_six || six_hill()) six_spawn(c);"},
    // more land (six.cpp, Chocks Wahay! only, g_six or a hidden run's TB_MORE_LAND=1): after the zone map, the cliffs at
    // the map's edge become ground; the heights' bounds and the light are worked out again
    {"ENG", 0x800A5A88u, "six_more_land(c);"},
    // co-op: after the teams' first units, every co-op player asks for a buddy of its team
    {"ENG", 0x800A299Cu, "if (g_coop) coop_start(c);"},
    // co-op: at the end of a battle, after the winners' YOU WIN (GAME 800EEA7C); the losers' came before
    {"GAME", 0x800EEA30u, "if (g_coop) coop_results();"},
    // co-op: a view but the last is drawn, its camera is kept for the sounds (coop.cpp; the last one at ENG 800A0DA0)
    {"ENG", 0x800A0A48u, "if (g_coop) coop_view_camera(c->r[18]);"},
};
// Tables with room for four, moved to free RAM (layout: runtime/six.cpp): in every function that holds one of `at`,
// "register + imm" (the table's address, its upper half in the register) becomes the new address.
static const MoveImm k_move_imm[] = {
    {0, -22684, 0x8000A400u}, {0, -22514, 0x8000A4AAu}, {0, -22664, 0x8000A414u},              // players
    {1, -8884, 0x8000AC00u},                                                                    // cameras
    {2, -8152, 0x8000AF00u},                                                                    // views
    {3, -19588, 0x8000B000u}, {3, -19584, 0x8000B004u}, {3, -19580, 0x8000B008u},              // view, camera, player
    {4, -25748, 0x8000B080u}, {4, -25740, 0x8000B088u}, {4, -25728, 0x8000B094u}, {4, -25710, 0x8000B0A6u}, // kill rows
};
static Move k_moves[] = {
    {"ENG", 0, {0x8006DD14u, 0x8006E600u, 0x80077BB8u, 0x8009D0ACu, 0x8009DBB8u, 0x8009DED4u, 0x8009E5C4u, 0x800A280Cu, 0x800A2CBCu}},
    {"MNU", 0, {0x800C7B58u, 0x800C93A8u}},
    {"SYS", 0, {0x80039DB4u, 0x80039DC0u, 0x80039DE8u, 0x80039EC4u}},
    {"TUTO", 0, {0x80118D40u, 0x801194CCu, 0x80119FE0u}},
    {"ENG", 1, {0x8009F6B8u, 0x8009F73Cu}},
    {"ENG", 2, {0x800AA7DCu, 0x800AA82Cu}},
    {"ENG", 3, {0x800619CCu, 0x80061C3Cu, 0x8006FEA4u, 0x80070398u, 0x800A09E8u, 0x800A25E0u, 0x800A27ACu, 0x800A4D64u}},
    {"GAME", 3, {0x800EEAD0u, 0x800EECC0u, 0x800EF0BCu, 0x800EF168u}},
    {"SYS", 3, {0x80040EACu}},
    {"ENG", 4, {0x80078374u, 0x800783E8u, 0x800784F0u, 0x80078534u, 0x80078658u, 0x800786ECu, 0x800788D0u, 0x80078BB4u,
                0x80078BF0u, 0x80078D14u, 0x800A3BDCu, 0x800A3EA0u, 0x800A40F4u, 0x800A41B0u}},
    {"GAME", 4, {0x800EFC48u, 0x800EFC5Cu, 0x800EFCC0u, 0x800EFD00u}},
};
// ENG code with the same numbers for other tables: must not share a function with a moved one
static const u32 k_move_keep[] = {0x8006D22Cu, 0x8006D5A4u, 0x8006D638u, 0x8006D664u, 0x8006D6D8u, 0x8008E9DCu, 0x8008FEECu, 0x8009AAF4u};
