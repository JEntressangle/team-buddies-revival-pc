// story_colours.cpp - the story's missions with other teams' colours drawn for every mission (random_colours).
//
// What the game does: as the story starts (MNU 800C4E24) the match setup gets the teams' colours, a u16 each at
// +42 (player 1's team: the save's colour), +44 (8, yellow), +46 (4) and +48 (2); the first of the other three
// that has the player's colour gets 0 (blue) instead. Nothing changes them from one mission to the next. As every
// level loads, ENG 800A44C0 copies the four into the teams (800BAC58, 228 bytes a team, +0 the colour), and the
// bases, pads, houses, flag poles, units and radar take them from there.
//
// With random_colours on, at that function's entry in a story mission (the setup's +28), teams 2 to 4 get three
// colours drawn from the ones left: 0 to 8 but 3 (the grey of a team that is off, as six_colour) and player 1's.
// Every load draws again, a mission started over too. The draw is an integer hash and a Fisher-Yates shuffle of
// its own (a library's shuffle is not the same on Windows, Linux and the Mac).
// Test harness, hidden runs only (TB_HIDDEN): TB_COLOURS=<number> draws with that seed.
#include "rec.h"
#include "region.h"
#include "psx.h"
#include "settings.h"
#include "platform_common.h"
#include <cstdlib>
#include <random>

namespace {

const u32 CFG = ra(0x8004B394u);   // match setup: u32 +28 a story mission, u16 +42 +44 +46 +48 the teams' colours
const int GREY = 3, COLOURS = 9;

u32 mix(u32 x) {   // an integer hash (lowbias32), as six.cpp's
    x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16;
    return x;
}

u32 seed() {
    static const char* const e = hidden_run() ? getenv("TB_COLOURS") : nullptr;
    static u32 n = 0;   // a hidden run's draws: one seed for the run, a new draw for every load
    if (e && *e) return mix((u32)strtoul(e, nullptr, 10) + 0x9E3779B9u * ++n);
    return mix((u32)std::random_device{}());
}

} // namespace

// a story mission is set up (or loading): the match setup's +28
bool story_mission() { return mem_read32(CFG + 28) != 0; }

// ENG 800A44C0, a level's teams from the match setup
void story_colours(CPU*) {
    if (!g_settings.random_colours || !mem_read32(CFG + 28)) return;
    const int own = mem_read16(CFG + 42);
    int left[COLOURS], n = 0;
    for (int k = 0; k < COLOURS; k++)
        if (k != GREY && k != own) left[n++] = k;
    u32 s = seed();
    for (int i = 0; i < 3 && i < n; i++) {   // the first three of a shuffle
        s = mix(s + 0x6D2B79F5u);
        const int j = i + (int)(s % (u32)(n - i)), v = left[i];
        left[i] = left[j]; left[j] = v;
        mem_write16(CFG + 44 + 2 * i, (u16)left[i]);
    }
    plog("colours: %d %u %u %u\n", own, mem_read16(CFG + 44), mem_read16(CFG + 46), mem_read16(CFG + 48));
}
