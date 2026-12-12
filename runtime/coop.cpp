// coop.cpp - co-op: two or more players in one team, sharing its buddies, each with their own view (the game's split
// screen). Offline MULTIPLAYER, USA build (the patches are in recomp/region_usa.inc only).
//
// The game ties player n to team n everywhere a match is set up: team n +52 holds n, the team's first unit becomes
// player n's (+0 the unit it steers; unit +612 the player, +768 1 steered by a player, 2 by the computer, team +28
// the unit its player steers). A co-op player keeps its own player record, view and pad, but plays in another
// player's team; its own team is left to the computer:
//   - when the teams are made (ENG 8006E230), a team whose player plays elsewhere (freed) gets no player: its units
//     are the computer's (patches in the level's units, ENG 8006E444, and the battle types that make them, ENG
//     800779AC);
//   - after that every co-op player asks for another buddy (player +16, what L2/R2 set); the game's switch (ENG
//     8009DEC0) takes for a player without a unit the first free one of its team (coop_free) and checks the team is
//     the player's (coop_owner), then sets it up as for a switch: camera, steered by the player;
//   - a switch skips the units the team's other players steer (coop_taken), and when a player's unit dies (ENG
//     8009DB9C) the next unit is one no other player steers (coop_next); with none left the player has no unit.
// Without co-op (g_coop off) none of this is called and the game runs as written. Never online (each machine's
// player is one team there) and never with more than four players (six.cpp moves the players' table).
//
// The match's rules go by teams, but where the game takes a player's number for its team's they are set right: the
// end of a Death Match when no player's team has a unit left (a team left to the computer is not one of them), the
// end of battle message of each player (coop_results), and the pause a player without a unit can open too.
//
// Test harness: TB_COOP=1 puts player 2 in player 1's team; TB_COOP="0,0,2,2" gives each player's team (players 3
// and 4 in team 3 here). Only teams of players who keep their own can be joined.
// TB_COOP_KILL="1:300,2:200": every 300 steps a unit of team 1 dies, every 200 one of team 2 (TB_COOP_KILL_FROM: from
// that step on); the teams' units and the players' are logged as they change.
#include "rec.h"
#include "region.h"
#include "psx.h"
#include <cstdlib>
#include <cstring>

bool g_coop;

namespace {

const u32 CFG = ra(0x8004B394u);       // match setup: u16 +0 views, +2 human players, +4 teams
const u32 TEAMS = ra(0x800BAC58u), TEAM_SIZE = 228; // +28 the unit its player steers, +52 its player,
                                       // +56 its units (u32 each), +88 first in the list, +92 -> next (u16 each)
const u32 PLAYERS = ra(0x800BA764u), PLAYER_SIZE = 316; // +0 the unit steered, +16 asks for another, +20 not yet
const u32 UNIT_TEAM = 792, UNIT_BUSY = 264, BUSY_BITS = 0x300; // a unit busy with something cannot be switched to
const u32 NONE = 0xFFFF;
const int MAX = 4;

int s_team[MAX] = {0, 1, 2, 3}; // each player's team
int s_players;                  // the match's views (players with a record)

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

// unit u is steered by a player other than `me`
bool taken(u32 u, int me) {
    for (int p = 0; p < s_players; p++)
        if (p != me && mem_read32(player_at(p)) == u) return true;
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

} // namespace

// ENG 800A1FD4, the match's setup (before anything is built for it): is it a co-op match, and who plays where
void coop_match(CPU*) {
    const bool was = g_coop;
    g_coop = false;
    int team[MAX];
    s_players = mem_read16(CFG);
    const int humans = mem_read16(CFG + 2);
    if (netplay_active() || g_six || humans < 2 || s_players < humans || s_players > MAX || !env_teams(team)) {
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
    if (!any || !ok) { plog("coop: the teams asked for do not work, a team each\n"); return; }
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
void coop_frame() {
    test_kill();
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

// team t (index) or team (address) has no player of its own in this match
bool coop_freed(u32 t) { return freed((int)t); }
bool coop_freed_team(u32 team) { return freed(team_index(team)); }

// the switch (ENG 8009DEC0) goes past a unit another player steers
bool coop_taken(u32 unit, u32 player) { return taken(unit, (int)player); }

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
