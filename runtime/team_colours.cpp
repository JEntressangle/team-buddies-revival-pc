// team_colours.cpp - clearer team colours (team_colours_contrast): green and pink further from yellow and red.
//
// What the game does: a team's colour (0 blue, 1 brown, 2 green, 3 grey, 4 orange, 5 pink, 6 purple, 7 red, 8 yellow)
// is not a table of RGB values but a CLUT row: every texture in team colours has nine 16-colour CLUTs one under the
// other, one per colour, and the game adds colour * 64 to the CLUT id it draws with (ENG 80096150, ENG 8009B230).
// The nine rows come from the disc as they are and reach VRAM in uploads 16 wide and 9 or more rows high (the
// buddies, the bases, the flags...). Green (19,24,10 in 5-bit RGB on a buddy) is as light as yellow and pink
// (31,10,10) a lighter red.
//
// With team_colours_contrast on, every upload 16 wide is searched for such groups of nine rows, and in each one the
// entries that change from colour to colour get a new hue in rows 2 and 5, each keeping its own lightness, so a
// palette's shades and highlights stay where they were: green becomes the deeper green of Team Select's picture
// (hue 91), pink a pale pink (hue 345, towards white). The upload's data is changed before the shared VRAM gets
// it, so what the game reads back from VRAM (ENG 8005C444: a far unit's faded CLUT) has the new colours too. Online
// that read lands in RAM the lockstep check covers: every machine takes the host's setting (netplay.cpp, Welcome:
// contrast), and the sums are integers, the same on every machine and compiler.
//
// A group is nine rows where, for every entry that is not the same in rows 1 to 8: row 3 is grey, row 1 brown, row
// 4 orange, row 6 purple, row 7 red, row 8 yellow, row 2 has more green than red or blue and row 5 more red than
// green or blue, and at least one entry differs between green and yellow. Row 0 (blue) is left out: some palettes
// have a grey there. On the VRAM of a mission this finds the nine palettes in team colours and nothing else.
#include "psx.h"
#include "settings.h"
#include <algorithm>
#include <cstdlib>

namespace {

struct Hue { int h, s, l, w; };          // hue in degrees; saturation and lightness x s/100, l/100; w/100 to white
const Hue GREEN = {91, 110, 85, 0};      // Team Select's green team: less yellow, darker
const Hue PINK = {345, 85, 100, 42};     // "pale pink": a pink with white in it

int R(u16 c) { return c & 31; }
int G(u16 c) { return (c >> 5) & 31; }
int B(u16 c) { return (c >> 10) & 31; }

bool team_group(const u16* p) {   // p: nine rows of 16
    auto at = [&](int row, int i) { return (u16)(p[row * 16 + i] & 0x7FFF); };
    bool any = false, green_yellow = false;
    for (int i = 0; i < 16; i++) {
        bool same = true;
        for (int k = 2; k <= 8; k++) same = same && at(k, i) == at(1, i);
        if (same) continue;
        any = true;
        const u16 br = at(1, i), g = at(2, i), gr = at(3, i), o = at(4, i), p5 = at(5, i), pu = at(6, i), r = at(7, i),
                  y = at(8, i);
        const int gmax = std::max({R(gr), G(gr), B(gr)}), gmin = std::min({R(gr), G(gr), B(gr)});
        if (gmax - gmin > 3) return false;
        if (!(R(r) >= G(r) + 2 && R(r) >= B(r) + 2)) return false;
        if (!(R(y) >= B(y) + 2 && G(y) >= B(y) + 2)) return false;
        if (!(G(g) >= R(g) && G(g) >= B(g))) return false;
        if (!(R(p5) >= G(p5) && R(p5) >= B(p5))) return false;
        if (!(R(br) >= G(br) && G(br) >= B(br))) return false;
        if (!(R(o) >= G(o) && G(o) >= B(o) && R(o) >= B(o) + 2)) return false;
        if (!(B(pu) >= G(pu) + 2 && R(pu) >= G(pu) + 2)) return false;
        if (g != y) green_yellow = true;
    }
    return any && green_yellow;
}

// c with hue v.h, its HSL saturation and lightness scaled; fixed point, FP = 1.0
u16 recolour(u16 c, const Hue& v) {
    const s64 FP = 1 << 16;
    const int r = R(c), g = G(c), b = B(c);
    const int mx = std::max({r, g, b}), mn = std::min({r, g, b}), sum = mx + mn, den = 31 - std::abs(sum - 31);
    const s64 l0 = sum * FP / 62, s0 = den > 0 ? (mx - mn) * FP / den : 0;
    s64 l = std::min(FP, l0 * v.l / 100);
    l += (FP - l) * v.w / 100;
    const s64 s = std::min(FP, s0 * v.s / 100);
    const s64 ch = (FP - std::abs(2 * l - FP)) * s / FP;
    const int hp = v.h % 120;
    const s64 x = ch * (60 - std::abs(hp - 60)) / 60, m = l - ch / 2;
    s64 rgb[3];
    switch (v.h / 60 % 6) {
    case 0: rgb[0] = ch, rgb[1] = x, rgb[2] = 0; break;
    case 1: rgb[0] = x, rgb[1] = ch, rgb[2] = 0; break;
    case 2: rgb[0] = 0, rgb[1] = ch, rgb[2] = x; break;
    case 3: rgb[0] = 0, rgb[1] = x, rgb[2] = ch; break;
    case 4: rgb[0] = x, rgb[1] = 0, rgb[2] = ch; break;
    default: rgb[0] = ch, rgb[1] = 0, rgb[2] = x; break;
    }
    int out[3];
    for (int k = 0; k < 3; k++) {
        const s64 q = ((rgb[k] + m) * 31 + FP / 2) / FP;
        out[k] = (int)std::min<s64>(31, std::max<s64>(0, q));
    }
    return (u16)((c & 0x8000) | out[0] | out[1] << 5 | out[2] << 10);
}

} // namespace

// gpu.cpp, an upload to VRAM (CPU to VRAM) before the shared VRAM and the renderer get it
void team_colours_upload(int w, int h, u16* data) {
    if (!g_settings.team_colours_contrast || w != 16 || h < 9) return;
    for (int y = 0; y + 9 <= h;) {
        u16* p = data + y * 16;
        if (!team_group(p)) { y++; continue; }
        for (int i = 0; i < 16; i++) {
            bool same = true;
            for (int k = 2; k <= 8; k++) same = same && (p[k * 16 + i] & 0x7FFF) == (p[16 + i] & 0x7FFF);
            if (same) continue;
            p[2 * 16 + i] = recolour(p[2 * 16 + i], GREEN);
            p[5 * 16 + i] = recolour(p[5 * 16 + i], PINK);
        }
        y += 9;
    }
}
