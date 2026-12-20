// coop.cpp - co-op: two or more players in one team, sharing its buddies, each with their own view (the game's split
// screen). Offline MULTIPLAYER, the USA build and the European En/Fr/De one (the patches are in recomp/region_usa.inc
// and region_sces01923.inc; SCES-02986's table predates them, so co-op never turns on there).
//
// The game ties player n to team n everywhere a match is set up: team n +52 holds n, the team's first unit becomes
// player n's (+0 the unit it steers; unit +612 the player, +768 1 steered by a player, 2 by the computer, team +28
// the unit its player steers). A co-op player keeps its own player record, view and pad, but plays in another
// player's team; its own team is left to the computer:
//   - when the teams are made (ENG 8006E230), a team whose player plays elsewhere (freed) gets no player: its units
//     are the computer's (patches in the level's units, ENG 8006E444, and the battle types that make them, ENG
//     800779AC);
//   - after that every co-op player asks for another buddy (player +16, what triangle sets); the game's switch (ENG
//     8009DEC0) takes for a player without a unit the first free one of its team (coop_free) and checks the team is
//     the player's (coop_owner), then sets it up as for a switch: camera, steered by the player;
//   - a switch skips the units the team's other players steer (coop_taken), and when a player's unit dies (ENG
//     8009DB9C) the next unit is one no other player steers (coop_next); with none left the player has no unit.
// Without co-op (g_coop off) none of this is called and the game runs as written. Never online (each machine's
// player is one team there) and never with more than four players (six.cpp moves the players' table).
//
// The menu: in TEAM SELECT, players 2 to 4 press R1 to join another player's team (no team of their own needed:
// R1 in an empty or computer slot works, and in their own team it frees it), again for the next player's, and
// once more for none (circle then takes their own team, as in the game). Their own slot stays free (none, or the
// computer's as player 1 picks), and the joined team's panel shows +P2 (online_menu.cpp). At the match's setup the co-op players
// come after the game's players, with their own pad and view; their player numbers' teams, if any, are computer
// teams, left to the computer as above.
//
// The match's rules go by teams, but where the game takes a player's number for its team's they are set right: the
// end of a Death Match when no player's team has a unit left (a team left to the computer is not one of them), the
// end of battle message of each player (coop_results), and the pause a player without a unit can open too.
//
// Story mode (the setup's +28, set by the map's overlay ROT): a mission is one player's. On the map and its screens
// (ROT), players 2 to 4 press R1 on their pad to join player 1's team for the missions to come, R1 again to leave
// (without the multitap setting the game sees two controllers: player 2 only, its pad in port 2, game_pad);
// HOME forgets them, and a pad taken out leaves. The map shows R1's key right of BACK, COOP under it or who joined
// (online_menu.cpp). At a mission's setup the joined pads' players are added in player 1's team, with the split
// screen for them; the rest is as above. The mission's first units are the ones it has for one player; when its base
// is destroyed from the start (nothing can be made), each of players 2 to 4 gets a unit of its own, a copy of the
// team's first one, made beside it (story_buddies). Test harness: TB_COOP_CAMPAIGN=1 adds pad 2 (=3: pad 3).
//
// Test harness: TB_COOP=1 puts player 2 in player 1's team; TB_COOP="0,0,2,2" gives each player's team (players 3
// and 4 in team 3 here). Only teams of players who keep their own can be joined. TB_COOP wins over the menu.
// TB_COOP_KILL="1:300,2:200": every 300 steps a unit of team 1 dies, every 200 one of team 2 (TB_COOP_KILL_FROM: from
// that step on); the teams' units and the players' are logged as they change.
// TB_COOP_BUDDY=n: at step n player 1's unit opens a crate with a buddy; TB_COOP_TRACE=1 logs who steers which unit
// of team 1 as it changes (from the start; with TB_COOP_BUDDY, from step n).
// TB_COOP_SOUND=1 logs each sound as it starts: its place and its volume for each view (coop_sound).
#include "rec.h"
#include "region.h"
#include "psx.h"
#include "settings.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>

bool g_coop;

namespace {

const u32 CFG = ra(0x8004B394u);       // match setup: u16 +0 views, +2 human players, +4 teams, u32 +8 split layout,
                                       // u32 +28 story mode (ROT 800C2040 sets it, the menus' MULTIPLAYER 800C7718 clears it)
const u32 TEAMS = ra(0x800BAC58u), TEAM_SIZE = 228; // +28 the unit its player steers, +52 its player,
                                       // +56 its units (u32 each), +88 first in the list, +92 -> next (u16 each)
const u32 PLAYERS = ra(0x800BA764u), PLAYER_SIZE = 316; // +0 the unit steered, +16 asks for another, +20 not yet
const u32 UNIT_TEAM = 792, UNIT_BUSY = 264, BUSY_BITS = 0x300; // a unit busy with something cannot be switched to
const u32 NONE = 0xFFFF;
const int MAX = 4;
const u32 TS_SLOTS = ra(0x800CF320u);  // TEAM SELECT, 24 bytes a slot: +4 its row, +14 0 none, 1 computer, 2 player
const u32 MNU_STATE = ra(0x800CF3C0u); // the menus' screen: 0 HOME, 1 TEAM SELECT
const u32 B_R1 = 0x08000000u;   // a pad's button that went down (high half; TEAM SELECT has no use of its own for R1)

int s_team[MAX] = {0, 1, 2, 3}; // each player's team
int s_players;                  // the match's views (players with a record)
int s_join[MAX] = {-1, -1, -1, -1}; // TEAM SELECT: slot i's player plays in slot s_join[i]'s team (-1: its own)
int s_menu_seen;                    // TEAM SELECT ran coop_menu_slot lately: a pad of players 2 to 4 is in
bool s_story[MAX];                  // story mode: pad i (2 to 4) plays in player 1's team (R1 on the map)
u16 s_story_was[MAX];               // the pads' buttons at the map's last frame


u32 team_at(int t) { return TEAMS + TEAM_SIZE * (u32)t; }
u32 player_at(int p) { return PLAYERS + PLAYER_SIZE * (u32)p; }
inline bool in_ram(u32 a) { return a >= 0x80000000u && a < 0x80200000u; }

int team_index(u32 team) {
    if (team < TEAMS || (team - TEAMS) % TEAM_SIZE) return -1;
    const u32 t = (team - TEAMS) / TEAM_SIZE;
    return t < 8 ? (int)t : -1;
}

// the players playing in team t
int team_players(int t) {
    int n = 0;
    for (int p = 0; p < s_players; p++) n += s_team[p] == t;
    return n;
}

// team t's own player plays in another team: the team is the computer's
bool freed(int t) { return t >= 0 && t < s_players && s_team[t] != t; }

// unit u is steered by a player other than `me`: the unit a player has (+0), or a unit that is a player's (+612).
// They differ in the tutorial's scenes (TUTO): when a super buddy is made, player 1's +0 is the new unit for the
// camera while its own unit stays its own, and the scene gives it back at its end (a co-op player taking it there
// left player 1 in the scene for good).
bool taken(u32 u, int me) {
    const u32 owner = mem_read32(u + 612);
    for (int p = 0; p < s_players; p++)
        if (p != me && (mem_read32(player_at(p)) == u || owner == player_at(p))) return true;
    return false;
}

// the team's units in the game's order, from the one after `from` (from the first without it), round to `from`
template <class F> u32 each_unit(u32 team, u32 from, F want) {
    const u32 first = mem_read32(team + 88), next = mem_read32(team + 92); // next: a physical address (0017AD08)
    if (first == NONE || !next || (next & 0x1FFFFFFF) >= 0x200000) return 0;
    u32 start = first;
    if (from)
        for (u32 i = first, guard = 0; i != NONE && guard < 32; i = mem_read16(next + 2 * i), guard++)
            if (mem_read32(team + 56 + 4 * i) == from) {
                start = mem_read16(next + 2 * i);
                if (start == NONE) start = first;
                break;
            }
    for (u32 i = start, guard = 0; guard < 32; guard++) {
        const u32 u = mem_read32(team + 56 + 4 * i);
        if (in_ram(u) && want(u)) return u;
        if (u == from && from) return 0;
        i = mem_read16(next + 2 * i);
        if (i == NONE) i = first;
        if (i == start) return 0;
    }
    return 0;
}

int slot_state(int i) { return (s16)mem_read16(TS_SLOTS + 24 * (u32)i + 14); }
int slot_pad(int i) { return (s8)mem_read8(CFG + 120 + (u32)i); } // the pad of slot i's player (8 and more: none)
int player_pad(int p) { return (s16)mem_read16(player_at(p) + 14); }
int player_of_pad(int pad, int n) {
    for (int p = 0; p < n; p++) if (player_pad(p) == pad) return p;
    return -1;
}

// The menu's co-op players at the match's setup: each after the game's players (or where an earlier setup put it,
// the battle played again), its team the one of the player it joined. Returns the players.
int menu_teams(int* team, int humans) {
    for (int p = 0; p < MAX; p++) team[p] = p;
    int n = humans;
    for (int i = 1; i < MAX; i++) {
        const int j = s_join[i], pad = slot_pad(i);
        if (j < 0 || pad < 0 || pad >= 8) continue;
        const int to = player_of_pad(slot_pad(j), humans);
        if (to < 0) continue;
        int me = player_of_pad(pad, n);
        if (me < 0) {
            if (n >= MAX) continue;
            me = n++;
            mem_write16(player_at(me) + 14, (u16)pad);
        }
        if (me != to) team[me] = to;
    }
    return n;
}

bool story() { return mem_read32(CFG + 28) != 0; }

// story mode: the pads that play in player 1's team, as R1 on the map chose them; the test harness TB_COOP_CAMPAIGN=1
// adds pad 2 (TB_COOP_CAMPAIGN=3: pad 3)
// The game's number for controller i (g_pads): with a multitap in port 1 its slots 0 to 3; without one the
// controller in port 2 (the second) is slot 4, and the third and fourth are not seen at all (-1). See bios.cpp.
int game_pad(int i) { return g_settings.multitap ? i : i == 1 ? 4 : i == 0 ? 0 : -1; }

int story_pads(int* pad) {
    int n = 0;
    const char* e = getenv("TB_COOP_CAMPAIGN");
    const int env = e && *e && strcmp(e, "0") ? (atoi(e) >= 2 && atoi(e) <= MAX ? atoi(e) - 1 : 1) : -1;
    for (int i = 1; i < MAX; i++)
        if ((s_story[i] || i == env) && game_pad(i) >= 0) pad[n++] = game_pad(i);
    return n;
}

int env_teams(int* team) {
    const char* e = getenv("TB_COOP");
    if (!e || !*e || !strcmp(e, "0")) return 0;
    for (int p = 0; p < MAX; p++) team[p] = p;
    if (!strcmp(e, "1")) { team[1] = 0; return 1; }
    int p = 0;
    for (const char* s = e; *s && p < MAX; s++)
        if (*s >= '0' && *s <= '7') team[p++] = *s - '0';
    return 1;
}

// test harness, TB_COOP_KILL="t:n,...": every n steps a unit of team t (1 and up) dies, from step `from` (TB_COOP_KILL_FROM);
// every change of the teams' units, lost flags and the players' units is logged
void test_kill() {
    static const char* e = getenv("TB_COOP_KILL");
    if (!e || !*e) return;
    const u32 now = mem_read32(ra(0x800BDF98u));
    if (now >= (u32)atoi(getenv("TB_COOP_KILL_FROM") ? getenv("TB_COOP_KILL_FROM") : "0")) {
        static u32 was;
        if (now != was) {
            was = now;
            for (const char* s = e; s && *s; s = strchr(s, ','), s += s ? 1 : 0) {
                int t = 0, n = 0;
                if (sscanf(s, "%d:%d", &t, &n) != 2 || t < 1 || t > 8 || n < 1 || now % (u32)n) continue;
                const u32 team = team_at(t - 1), u = each_unit(team, 0, [](u32 v) { return mem_read16(v + 178) < mem_read16(v + 176); });
                if (u) { mem_write16(u + 178, mem_read16(u + 176)); plog("coop test: a unit of team %d dies: %08X (step %u)\n", t, u, now); }
            }
        }
    }
    static char last[256];
    char s[256];
    int n = snprintf(s, sizeof s, "teams");
    for (int t = 0; t < mem_read16(CFG + 4) && t < 8; t++)
        n += snprintf(s + n, sizeof s - n, " %d:%u%s", t + 1, mem_read32(team_at(t) + 84), mem_read32(team_at(t) + 16) ? "L" : "");
    n += snprintf(s + n, sizeof s - n, ", players");
    for (int p = 0; p < s_players; p++) n += snprintf(s + n, sizeof s - n, " %08X", mem_read32(player_at(p)));
    if (strcmp(s, last)) { strcpy(last, s); plog("coop test: %s (step %u)\n", s, now); }
}

// test harness, TB_COOP_BUDDY=n: at step n player 1's unit opens a crate with a buddy in it (as six.cpp's
// TB_SIX_BUDDIES); from then on (or from the start with TB_COOP_TRACE=1) the players' units, their teams' and the
// units' players are logged as they change, with the overlays loaded
void test_buddy(CPU* c) {
    static const int at = getenv("TB_COOP_BUDDY") ? atoi(getenv("TB_COOP_BUDDY")) : 0;
    static const bool trace = getenv("TB_COOP_TRACE") && atoi(getenv("TB_COOP_TRACE"));
    if (!at && !trace) return;
    const u32 now = mem_read32(ra(0x800BDF98u));
    static u32 was;
    if (now == (u32)at && was != now) {
        const u32 items = mem_read32(ra(0x800BC328u)), item = mem_read32(ra(0x800BC32Cu));
        const u32 who = mem_read32(player_at(0));
        u32 k = 0;
        while (k < items && mem_read32(item + k * 24 + 4) != 3) k++;
        RecFn open = rec_lookup(ra(0x800704B4u));
        if (who && k < items && open) {
            const CPU keep = *c;
            c->r[4] = item + k * 24; c->r[5] = who | 0x80000000u; c->r[6] = (who | 0x80000000u) + 8;
            c->r[29] -= 64;
            open(c);
            *c = keep;
            plog("coop test: player 1's unit %08X opens a buddy crate (step %u)\n", who, now);
        } else plog("coop test: no buddy crate to open (items %u)\n", items);
    }
    was = now;
    if (!trace && now < (u32)at) return;
    static char last[512];
    char s[512];
    int n = snprintf(s, sizeof s, "players");
    for (int p = 0; p < s_players; p++) {
        const u32 pl = player_at(p);
        n += snprintf(s + n, sizeof s - n, " %08X/%u/%u", mem_read32(pl), mem_read32(pl + 16), mem_read32(pl + 20));
    }
    const u32 team = team_at(0);
    n += snprintf(s + n, sizeof s - n, ", team 1 +28 %08X units", mem_read32(team + 28));
    each_unit(team, 0, [&](u32 v) { n += snprintf(s + n, sizeof s - n, " %08X:%08X/%u/%X", v, mem_read32(v + 612), mem_read32(v + 768), mem_read32(v + UNIT_BUSY)); return false; });
    if (strcmp(s, last)) { strcpy(last, s); plog("coop test: %s (step %u, %s)\n", s, now, rec_loaded_overlays().c_str()); }
}

} // namespace

// ENG 800A1FD4, the match's setup (before anything is built for it): is it a co-op match, and who plays where
void coop_cameras_forget();
void coop_match(CPU*) {
    const bool was = g_coop;
    coop_cameras_forget();
    g_coop = false;
    int team[MAX] = {0, 1, 2, 3};
    s_players = mem_read16(CFG);
    int humans = mem_read16(CFG + 2);
    const bool menu = !env_teams(team);
    if (menu && story() && !netplay_active() && !g_six && humans == 1 && s_players == 1) {
        int pad[MAX], n = 1; // a mission of the story: the joined pads' players in player 1's team, the split screen
        const int k = story_pads(pad);
        for (int i = 0; i < k && n < MAX; i++)
            if (pad[i] != player_pad(0)) {
                mem_write16(player_at(n) + 14, (u16)pad[i]);
                team[n++] = 0;
            }
        if (n > 1) {
            if (mem_read32(CFG + 8) == 0) mem_write32(CFG + 8, (u32)(n - 1));
            mem_write16(CFG, (u16)n);
            mem_write16(CFG + 2, (u16)n);
            s_players = humans = n;
        }
    } else if (menu && !story() && !netplay_active() && !g_six && humans >= 1 && humans <= MAX && s_players == humans) {
        const int n = menu_teams(team, humans);
        if (n > humans) { // the co-op players' views: the game's split screen for n (+8, views - 1, as the menus set it)
            if (mem_read32(CFG + 8) == (u32)(humans - 1)) mem_write32(CFG + 8, (u32)(n - 1));
            mem_write16(CFG, (u16)n);
            mem_write16(CFG + 2, (u16)n);
            s_players = humans = n;
        }
    }
    if (netplay_active() || g_six || humans < 2 || s_players < humans || s_players > MAX) {
        if (was) plog("coop: off\n");
        return;
    }
    bool any = false, ok = true;
    for (int p = humans; p < MAX; p++) team[p] = p;   // players not in this match keep their own
    for (int p = 0; p < humans; p++) {
        const int t = team[p];
        if (t != p) any = true;
        if (t < 0 || t >= humans || team[t] != t) ok = false; // only a team whose player keeps it can be joined
    }
    if (!any) { if (was) plog("coop: off\n"); return; }
    if (!ok) { plog("coop: the teams asked for do not work, a team each\n"); return; }
    memcpy(s_team, team, sizeof s_team);
    g_coop = true;
    char s[64];
    int n = 0;
    for (int p = 0; p < humans; p++) n += snprintf(s + n, sizeof s - n, " %d:%d", p + 1, s_team[p] + 1);
    plog("coop: %d players, player:team%s\n", humans, s);
}

// ENG 800A299C, after the teams and their first units were made (ENG 8006E230): every co-op player asks for a buddy
// of its team, which the switch gives it at the match's first step (coop_free)
void coop_start(CPU*) {
    for (int p = 0; p < s_players; p++)
        if (s_team[p] != p) {
            mem_write32(player_at(p) + 16, 1);
            mem_write32(player_at(p) + 20, 0);
        }
}

// ENG 8009DEC0, the switch, every step of the match: a player without a unit cannot ask for one (the unit it steers
// reads its pad), so a co-op player without one asks as soon as its team has a free unit (a buddy just made on the
// base's pad, or one another player left)
// Story mode, the mission's first units (ENG 8006E230): the record ENG 8006E444 makes player 1's team's first unit
// from (patch at 8006E3D8: a0 the record, 16 bytes: +0 its type, +4 its weapon, +8 what it carries, -1 none; s1 the
// team, s0 the unit) is kept, in RAM no one else uses in story mode (six.cpp's and the online bases' are above), as
// the game's table is freed once the units are made (8006E400). A mission can destroy the team's base at its first
// step (GAME 800E73E0 from the house's ENG 8008E280): then nothing can be made, and each player without a unit gets
// one made from that record, in place 1 to 3 around the team's start (place 0 is player 1's unit); it is the
// computer's until the player takes it (coop_frame, as any free unit). Not before the mission's READY... GO!! is
// over (player 1's camera follows its unit, player +156): a unit made during it leaves player 1's view on the
// opening shot, without its counters. The base is watched from then on for STORY_WATCH steps (a mission may destroy
// it a little later, or have none: team +216 not set); what is seen is logged.
namespace {
const u32 FIRST_UNIT = 0x8000A1E0u;
const u32 BASE_DESTROYED = 308; // a team's base (team +216), +308: destroyed (GAME 800E73E0)
const u32 PLAYER_CAMERA_UNIT = 156;
const u32 STORY_WATCH = 300;    // steps after READY... GO!! in which a base destroyed (or none) still gives the units
bool s_first_units;             // made, the base is yet to be looked at
}

void coop_first_unit(CPU* c) {
    if (c->r[17] != 0 || c->r[16] != 0) return;
    for (u32 k = 0; k < 16; k += 4) mem_write32(FIRST_UNIT + k, mem_read32(c->r[4] + k));
}

void coop_first_units_made(CPU*) { s_first_units = true; }

namespace {
void story_buddies(CPU* c) {
    static u32 since;   // the step READY... GO!! was over at
    if (!s_first_units || !story() || !mem_read32(player_at(0) + PLAYER_CAMERA_UNIT)) { since = 0; return; }
    const u32 now = mem_read32(ra(0x800BDF98u)), team = team_at(0), base = mem_read32(team + 216);
    const bool none = base < 0x80000000u, destroyed = none || mem_read32(base + BASE_DESTROYED);
    if (!since) {
        since = now ? now : 1;
        plog("coop: story, step %u: team 1's base %08X%s\n", now, base,
             none ? " (none)" : destroyed ? " destroyed" : mem_read32(base + 312) ? "" : " without a house");
    }
    if (!destroyed) {
        if (now - since >= STORY_WATCH) s_first_units = false;
        return;
    }
    s_first_units = false;
    RecFn make = rec_lookup(ra(0x8006E444u));
    if (!make) return;
    for (int p = 1, place = 1; p < s_players && place < 4; p++) {
        if (s_team[p] != 0 || mem_read32(player_at(p))) continue;
        const CPU keep = *c;
        c->r[4] = FIRST_UNIT; c->r[5] = 0; c->r[6] = (u32)place++;
        c->r[29] -= 64;
        make(c);
        *c = keep;
        plog("coop: story, the base is destroyed: a unit for player %d (step %u)\n", p + 1, mem_read32(ra(0x800BDF98u)));
    }
}
}

// The unit of the players of team 1 nearest to unit me (x and z), 0 if none of them has one. A dying unit (+668 set,
// or +264 & 0x300, as the game's own search ENG 8007802C skips it) stays its player's for a while: it does not count.
static u32 nearest_player_unit(u32 me) {
    u32 best = 0;
    long long best_d = 0;
    for (int p = 0; p < s_players; p++) {
        const u32 u = mem_read32(player_at(p));
        if (s_team[p] != 0 || u < 0x80000000u) continue;
        if (mem_read16(u + 668) || (mem_read32(u + 264) & 0x300u)) continue;
        const long long dx = (s16)mem_read16(u + 8) - (s16)mem_read16(me + 8);
        const long long dz = (s16)mem_read16(u + 12) - (s16)mem_read16(me + 12);
        const long long d = dx * dx + dz * dz;
        if (!best || d < best_d) { best = u; best_d = d; }
    }
    return best;
}

// Story mode, an enemy's target (GAME 80100AB0, patch at 80100AD0): the game gives the first unit of a group that no
// player steers (t0, from 80100A58) team 1's +28 as the unit to go for (a3, its position at +8: s16 x, y, z), the
// one its player steers; in co-op that is whichever player of the team took a unit last, so a boss went for one
// player until that one's unit died. In co-op it goes for the nearest of the players' units.
void coop_target(CPU* c) {
    const u32 me = c->r[8];
    if (!me || s_players < 2) return;
    const u32 best = nearest_player_unit(me);
    if (!best) return;
    static u32 last_me, last;
    if (best != c->r[7] && (me != last_me || best != last))
        plog("coop: story, %08X goes for %08X, the nearest player's unit, not %08X\n", me, best, c->r[7]);
    last_me = me; last = best;
    c->r[7] = best;
}

// Story mode, the target of a weapon that finds none of its own (GAME 80106098 -> 8010ACCC, patch at 8010ACD8: BOSS A
// NOVA's ray): the game takes team 1's first unit (+56, s1), the first player's, and fires if it is in range and in
// front; in co-op the ray went for player 1 wherever the boss was. It takes the nearest of the players' units.
void coop_ray_target(CPU* c) {
    if (s_players < 2) return;
    const u32 best = nearest_player_unit(c->r[4]);
    if (!best) return;
    static u32 last;
    if (best != c->r[17] && best != last)
        plog("coop: story, %08X fires at %08X, the nearest player's unit, not %08X\n", c->r[4], best, c->r[17]);
    last = best;
    c->r[17] = best;
}

namespace {
// The units a mission script gave a player's unit as their target (see coop_script_target), checked every
// CHASE_EVERY steps.
constexpr int CHASE_MAX = 16;
constexpr u32 CHASE_EVERY = 60;
u32 s_chasers[CHASE_MAX];

bool is_player_unit(u32 u) {
    if (u < 0x80000000u) return false;
    for (int p = 0; p < s_players; p++)
        if (s_team[p] == 0 && mem_read32(player_at(p)) == u) return true;
    return false;
}

long long dist2(u32 a, u32 b) {
    const long long dx = (s16)mem_read16(a + 8) - (s16)mem_read16(b + 8);
    const long long dz = (s16)mem_read16(a + 12) - (s16)mem_read16(b + 12);
    return dx * dx + dz * dz;
}

// Unit me's target becomes t, as a script sets it: +208 (GAME 800CB3E4) and +232 (800CB624), with their links.
void set_target(CPU* c, u32 me, u32 t) {
    RecFn first = rec_lookup(ra(0x800CB3E4u)), second = rec_lookup(ra(0x800CB624u));
    if (!first || !second) return;
    const CPU keep = *c;
    c->r[4] = me; c->r[5] = t; c->r[29] -= 64;
    first(c);
    *c = keep;
    c->r[4] = me; c->r[5] = t; c->r[29] -= 64;
    second(c);
    *c = keep;
}

// Every CHASE_EVERY steps, a chaser whose target is still a player's unit goes for another player's unit that is
// at least a quarter nearer (so that it does not hesitate between two players about as near).
void story_chasers(CPU* c) {
    static u32 last;
    if (!story() || s_players < 2) { for (u32& s : s_chasers) s = 0; return; }
    const u32 now = mem_read32(ra(0x800BDF98u));
    if (now - last < CHASE_EVERY && now >= last) return;
    last = now;
    for (u32& me : s_chasers) {
        if (!me) continue;
        const u32 t = mem_read32(me + 208);
        if (!is_player_unit(t)) { me = 0; continue; }
        const u32 best = nearest_player_unit(me);
        if (!best || best == t || dist2(me, best) * 16 >= dist2(me, t) * 9) continue;
        plog("coop: story, step %u: %08X now goes for %08X, the nearest player's unit, not %08X\n", now, me, best, t);
        set_target(c, me, best);
    }
}
}

// Story mode, a mission script gives a unit its target (GAME 800DD2C0, the commands that go on at 800DD61C: patch at
// 800DD620, a0 the unit, a1 the target, then 800CB3E4 and 800CB624 set +208 and +232). Command 92 asks for a unit of
// the enemy teams (ENG 80077EFC), and for BOSS A NOVA's Megamech it gave player 1's unit each time until it died,
// wherever the other players were. In co-op a player's unit as a target becomes the nearest player's unit, and the
// unit is a chaser: story_chasers picks again as the players move, for a script that does not ask again.
void coop_script_target(CPU* c) {
    const u32 me = c->r[4], t = c->r[5];
    if (s_players < 2 || !me || !is_player_unit(t)) return;
    const u32 best = nearest_player_unit(me);
    static u32 last_me, last;
    if (best && best != t) {
        if (me != last_me || best != last)
            plog("coop: story, a script sends %08X for %08X, the nearest player's unit, not %08X\n", me, best, t);
        c->r[5] = best;
    }
    last_me = me; last = best;
    u32* slot = nullptr;
    for (u32& s : s_chasers) {
        if (s == me) return;
        if (!s && !slot) slot = &s;
    }
    if (slot) *slot = me;
}

void coop_frame(CPU* c) {
    story_buddies(c);
    story_chasers(c);
    test_kill();
    test_buddy(c);
    for (int p = 0; p < s_players; p++) {
        const u32 pl = player_at(p);
        if (mem_read32(pl) || team_players(s_team[p]) < 2 || mem_read32(pl + 20)) continue;
        if (each_unit(team_at(s_team[p]), 0, [&](u32 v) { return !taken(v, p) && !(mem_read32(v + UNIT_BUSY) & BUSY_BITS); }))
            mem_write32(pl + 16, 1);
    }
}

// The end of a battle (GAME 800EE6E0) gives each team that lost and each that won its message, YOU LOSE or YOU WIN
// (ENG 800A3994: player +304 to +313), on the view of the player whose number is the team's (800EEC84, 800EEA7C).
// After that (call hook at GAME 800EEA30): a co-op player gets the message of the team it played in, not the one of
// its own number's team, the computer's.
void coop_results() {
    for (int p = 0; p < s_players; p++) {
        const int t = s_team[p];
        if (t == p) continue;
        for (u32 o = 304; o < 314; o++) mem_write8(player_at(p) + o, mem_read8(player_at(t) + o));
        plog("coop: player %d gets the end of battle message of team %d\n", p + 1, t + 1);
    }
}

// a co-op mission of the story: its first units are made as for one player (region_usa.inc, ENG 8006E230)
bool coop_story() { return g_coop && story(); }

// team t (index) or team (address) has no player of its own in this match
bool coop_freed(u32 t) { return freed((int)t); }
bool coop_freed_team(u32 team) { return freed(team_index(team)); }

// the switch (ENG 8009DEC0) goes past a unit another player steers
bool coop_taken(u32 unit, u32 player) { return taken(unit, (int)player); }

// The HUD's capsules (ENG 80079510, one per unit of the view's team; the HUD's state is the view's player +284): ENG
// 80079A14 puts the arrow under a capsule when its unit (s1) is the one the HUD's state holds (+8, loaded in v0).
// In co-op the arrow goes under the units the team's other players steer too, half its size (coop_hud_small), so
// each player still tells their own.
static bool s_hud_mate; // the arrow drawn now is a teammate's
void coop_hud_mate(CPU* c) {
    s_hud_mate = false;
    const u32 unit = c->r[17], me = c->r[16] - 284;
    if (!in_ram(unit) || unit == c->r[2] || me < PLAYERS || (me - PLAYERS) % PLAYER_SIZE) return;
    for (int p = 0; p < s_players; p++)
        if (player_at(p) != me && mem_read32(player_at(p)) == unit) {
            c->r[2] = unit; // the game's test passes: the arrow is drawn
            s_hud_mate = true;
            return;
        }
}

// The arrow's quad is written (a3 the packet, its corners at +8, +16, +24, +32; its texture stays whole): a teammate's
// is half as wide and half as high, under the middle of its capsule, its top edge where the game has it.
void coop_hud_small(CPU* c) {
    if (!s_hud_mate) return;
    const u32 q = c->r[7];
    int x0 = 0x7FFF, x1 = -0x8000, y0 = 0x7FFF, y1 = -0x8000;
    for (u32 k = 0; k < 4; k++) {
        const u32 v = mem_read32(q + 8 + 8 * k);
        const int x = (s16)v, y = (s16)(v >> 16);
        x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
    }
    const int mid = (x0 + x1) / 2, hw = (x1 - x0 + 2) / 4, h = std::max(1, (y1 - y0 + 1) / 2);
    for (u32 k = 0; k < 4; k++) {
        const u32 a = q + 8 + 8 * k, v = mem_read32(a);
        const int x = (s16)v < mid ? mid - hw : mid + hw, y = (s16)(v >> 16) == y0 ? y0 : y0 + h;
        mem_write32(a, (u32)(u16)(s16)x | (u32)(u16)(s16)y << 16);
    }
}

// the switch, for a player without a unit: the first unit of its team that no other player steers and that is free
u32 coop_free(u32 player, u32 unit) {
    const int p = (int)player;
    if (p < 0 || p >= s_players) return unit;
    const u32 u = each_unit(team_at(s_team[p]), 0, [&](u32 v) { return !taken(v, p) && !(mem_read32(v + UNIT_BUSY) & BUSY_BITS); });
    plog("coop: player %d without a unit asks for one: %s %08X\n", p + 1, u ? "gets" : "none free", u);
    return u;
}

// the switch checks that the unit's team (+52) is the player's: in co-op, its team in this match
u32 coop_owner(u32 team, u32 player, u32 owner) {
    const int t = team_index(team), p = (int)player;
    return p >= 0 && p < s_players && t == s_team[p] ? player : owner;
}

// a player's unit died (ENG 8009DB9C): in a team of several players, the next unit is one no other player steers;
// none (0): the player has no unit until there is a free one
u32 coop_next(u32 dying, u32 next, u32 player) {
    const int p = (int)player;
    if (!in_ram(dying) || p < 0 || p >= s_players) return next;
    const u32 team = mem_read32(dying + UNIT_TEAM);
    if (team_players(team_index(team)) < 2) return next;
    const u32 u = each_unit(team, dying, [&](u32 v) { return v != dying && !taken(v, p); });
    plog("coop: player %d's unit %08X is gone: %s %08X\n", p + 1, dying, u ? "next" : "none free", u);
    return u;
}

// TEAM SELECT (MNU 800C76A0), slot i of players 2 to 4 with a pad (the slot's pad is known whatever its state),
// before the game reads its buttons (s2): R1 joins the first other player's team, from an empty or computer slot
// as from the player's own team (which is freed); in a joined team, the next one's; after the last, none. A co-op
// player who takes its own team (circle) or whose joined team was left is out.
void coop_menu_slot(CPU* c) {
    const int i = (int)c->r[5];
    if (netplay_active() || g_six || i < 1 || i >= MAX) return;
    s_menu_seen = 2;
    const u32 slot = TS_SLOTS + 24 * (u32)i;
    const int state = slot_state(i);
    if (s_join[i] >= 0 && (state == 2 || slot_state(s_join[i]) != 2)) s_join[i] = -1;
    if (!(c->r[18] & B_R1)) return;
    int to = -1;
    for (int j = s_join[i] + 1; j < MAX && to < 0; j++)
        if (j != i && slot_state(j) == 2) to = j;
    if (to >= 0) {
        if (state == 2) { // its own team is free now
            mem_write16(slot + 14, 0);
            mem_write16(slot + 4, 1);
            c->r[3] = 0;
        }
        s_join[i] = to;
        plog("coop: TEAM SELECT, player %d joins player %d's team\n", i + 1, to + 1);
    } else if (s_join[i] >= 0) {
        s_join[i] = -1;
        plog("coop: TEAM SELECT, player %d leaves the co-op\n", i + 1);
    }
}

// the menus' frame: HOME forgets the co-op players (Team Select's and the story's)
void coop_menu() {
    if (mem_read32(MNU_STATE) == 0) {
        for (int& j : s_join) j = -1;
        for (bool& b : s_story) b = false;
    }
    if (s_menu_seen > 0) s_menu_seen--;
}

// TEAM SELECT can take a co-op player now (a build with the menu's patch, offline, a pad of players 2 to 4 in): the
// screen shows what R1 does (online_menu.cpp)
bool coop_menu_legend() { return s_menu_seen > 0 && !netplay_active() && !g_six; }

// the team slot i's player joined in TEAM SELECT (-1: its own)
int coop_menu_join(int i) { return i >= 0 && i < MAX && !netplay_active() ? s_join[i] : -1; }

// Story mode's map and briefings (the overlay ROT), every frame: R1 on pad 2 to 4 joins player 1's team for the
// missions to come, R1 again leaves it; a pad taken out leaves too. Returns whether the screen shows the legend (a
// pad of players 2 to 4 is in), and in `joined` the pads that joined (bit i: pad i).
bool coop_story_frame(u32* joined) {
    *joined = 0;
    if (netplay_active() || g_six) return false;
    bool any = false;
    for (int i = 1; i < MAX; i++) {
        const PadState& d = g_pads[i];
        const bool in = d.connected && game_pad(i) >= 0; // a controller the game does not see cannot join
        const u16 b = in ? d.buttons : 0, was = s_story_was[i];
        s_story_was[i] = b;
        if (!in) {
            if (s_story[i]) plog("coop: story, pad %d is out: leaves player 1's team\n", i + 1);
            s_story[i] = false;
            continue;
        }
        any = true;
        if ((b & PAD_R1) && !(was & PAD_R1)) {
            s_story[i] = !s_story[i];
            plog("coop: story, pad %d %s player 1's team\n", i + 1, s_story[i] ? "joins" : "leaves");
        }
        if (s_story[i]) *joined |= 1u << i;
    }
    return any;
}

// The sounds' volume. With two views or more the game plays every sound at full volume, in the middle, wherever it
// is: the match's setup (ENG 800A2148) sets 0x80048104, and the sounds' mixer (SYS 8003D170, every frame) tests it at
// 8003D23C. Without it the mixer puts each sound (channel of 16 bytes at 0x800468A8: +4 its position, three s16) in
// the camera's space with the matrix in the scratchpad (0x1F800384: rotation, then translation), and its volume is
// 0x2FFF000 / max(4096, d²/16384 + 2048), d its distance to the camera; but that matrix is the last view's drawn.
// In co-op each view's matrix is kept once the view is drawn (ENG 800A0958: 800A0A48 for the views but the last,
// 800A0DA0 for it), and a sound has the volume of the view nearest to it, in the middle (the screen is shared).
namespace {
const u32 CAMERA = 0x1F800384u, SOUNDS = ra(0x800468A8u);
s32 s_cam[MAX][8];
bool s_cam_set[MAX];

s32 sound_volume(const s32* m, s16 x, s16 y, s16 z) {
    s32 v[3];
    for (int i = 0; i < 3; i++) { // GTE MVMVA (rotation × position + translation), sf on: the mixer's 8003D260
        const auto r = [&](int k) { const int w = (3 * i + k) / 2; return (s16)((3 * i + k) & 1 ? m[w] >> 16 : m[w]); };
        const long long mac = ((long long)m[5 + i] << 12) + (long long)r(0) * x + (long long)r(1) * y + (long long)r(2) * z;
        v[i] = (s32)(mac >> 12);
    }
    s32 d = (s32)((u32)v[0] * (u32)v[0] + (u32)v[1] * (u32)v[1] + (u32)v[2] * (u32)v[2]); // as the game, in 32 bits
    if (d < 0) d += 16383;
    s32 a = (d >> 14) + 2048;
    if (a < 4096) a = 4096;
    return 0x2FFF000 / a;
}
}

void coop_cameras_forget() { memset(s_cam_set, 0, sizeof s_cam_set); }

// ENG 800A0A48 / 800A0DA0: view `v` is drawn, the scratchpad holds its camera
void coop_view_camera(u32 v) {
    if (v >= (u32)MAX) return;
    for (int k = 0; k < 8; k++) s_cam[v][k] = (s32)mem_read32(CAMERA + 4 * (u32)k);
    s_cam_set[v] = true;
}

// SYS 8003D23C, sound channel `ch` (s2): its volume left and right (s0, s1) from the nearest view; false: the game's
bool coop_sound(CPU* c) {
    const int views = mem_read16(CFG);
    if (views < 2 || views > MAX) return false;
    const u32 ch = c->r[18];
    const s16 x = (s16)mem_read16(ch + 4), y = (s16)mem_read16(ch + 6), z = (s16)mem_read16(ch + 8);
    s32 best = -1, each[MAX] = {-1, -1, -1, -1};
    for (int v = 0; v < views; v++)
        if (s_cam_set[v]) best = std::max(best, each[v] = sound_volume(s_cam[v], x, y, z));
    if (best < 0) return false;
    static const bool trace = getenv("TB_COOP_SOUND") && atoi(getenv("TB_COOP_SOUND"));
    if (trace && mem_read16(ch + 12) != 0xFFFF) // a sound starting now
        plog("coop sound: %d at %d,%d,%d, volume for each view %d %d %d %d\n", (s16)mem_read16(ch + 12), x, y, z,
             each[0], each[1], each[2], each[3]);
    c->r[16] = c->r[17] = (u32)best;
    return true;
}
