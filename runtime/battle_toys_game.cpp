// battle_toys_game.cpp - your own BATTLE TOYS presets in the game (the launcher's Battle Toys page makes them; the
// file and its rules are battle_toys.cpp's). USA build (SLUS-00869) only, offline only for now.
//
// The game's 25 presets are 28-byte tables in two BINDs of BUDDIES.DAT: u16 6, u16 0, then crates / super crates
// toy numbers for the 6 crate shapes. BATTLE SELECT (MNU) steps its BATTLE TOYS index (BS_TOYS) through 0..24,
// skipping those not open yet (a byte each at OPENED), shows the name (the menu text 165 + index) and the icons (a
// pointer per preset to the menu BIND's table + 4), and START keeps index + 41 in SETTINGS + 12; as the battle
// loads, ENG 80080EFC hands the engine BIND's entry SETTINGS + 12 + 10 to GAME 800E7E10, which turns the toys into
// the crates' contents (read once, not kept). The recompiler's patches (recomp/region_usa.inc) call the functions
// below at those spots: index 25 and up are your presets, always open, their name and table written to RAM the
// kernel area leaves free (BT_RAM) just before the game reads them. With no preset loaded (or online, or on a
// European build) every function returns what the game's own instruction gives.
// What a preset may hold is what the battle can load (bt::k_shape_type, no Kung Fu buddies): the crates' 2 stacked are the
// buddies every team starts with (ENG 8006E4AC), and the toys share what memory the map leaves: the game's presets
// have one vehicle a column, and with eight the load already never ends on most maps.
#include "battle_toys.h"
#include "psx.h"
#include "region.h"

#if TB_REGION_PAL
// the European builds keep the game's presets: the patches are the USA build's
void bt_game_init() {}
u32 bt_count(u32 game) { return game; }
u32 bt_open(u32 addr) { return mem_read8(addr); }
u32 bt_clamp(u32 index) { return index; }
u32 bt_name(u32 addr) { return mem_read32(addr); }
u32 bt_icons(u32 addr) { return mem_read32(addr); }
u32 bt_crates(u32, u32 addr) { return mem_read32(addr); }
#else
#include <algorithm>
#include <cstring>

static std::vector<bt::Preset> s_presets; // read at start: the file's valid ones

static const u32 BS_TOYS = 0x800CF398u;        // s16: BATTLE SELECT's BATTLE TOYS index
static const u32 TOYS_SETTING = 0x8004B3A0u;   // SETTINGS + 12: the crate contents a battle starts with (-1: the level's)
static const u32 FIRST = 41;                   // ... is the BATTLE TOYS index + 41 (WORLD1: engine BIND entry 51)
static const u32 BT_RAM = 0x8000D000u;         // a preset's table (28 bytes), then its name (BT_NAME, 64 bytes)
static const u32 BT_NAME = BT_RAM + 0x20u;     // free: six.cpp ends at 0x8000CE80, the exception stack is at 0x8000FF00

// presets to show (none online: every machine must have the same list)
static bool on() { return !s_presets.empty() && !netplay_active(); }

// the preset of a BATTLE TOYS index, nullptr: one of the game's
static const bt::Preset* preset(s32 index) {
    if (on() && index >= bt::kGamePresets && index - bt::kGamePresets < (s32)s_presets.size())
        return &s_presets[(size_t)(index - bt::kGamePresets)];
    return nullptr;
}
static const bt::Preset* shown() { return preset((s16)mem_read16(BS_TOYS)); }

// the table the game reads (u16 6, u16 0, then crates and super crates of each shape) at BT_RAM
static void put_table(const bt::Preset& p) {
    mem_write16(BT_RAM, (u16)bt::kShapes);
    mem_write16(BT_RAM + 2, 0);
    for (int s = 0; s < bt::kShapes; s++)
        for (int k = 0; k < 2; k++) mem_write16(BT_RAM + 4 + 4 * s + 2 * k, p.toy[k][s]);
}

void bt_game_init() {
    s_presets.clear();
    if (strcmp(game_code(), "SLUS-00869") != 0) return;
    const std::string path = bt::file_path(g_ini_path);
    bt::Catalogue cat;
    std::string err;
    if (!bt::load_catalogue([](int n, std::vector<uint8_t>& out) { return cd_dat_entry((u32)n, out); }, cat, err)) {
        plog("battle toys: %s: the game's presets only\n", err.c_str());
        return;
    }
    const bt::Loaded l = bt::load_file(cat, path);
    for (const std::string& d : l.dropped) plog("battle toys: left out of %s: %s\n", path.c_str(), d.c_str());
    s_presets = l.presets;
    if (l.exists) plog("battle toys: %zu of your presets after BIKES (%s)\n", s_presets.size(), path.c_str());
}

// MNU 800C9CDC / 800C9D2C: the list's length (the game's 25), past which the index wraps
u32 bt_count(u32 game) { return on() ? game + (u32)s_presets.size() : game; }

// MNU 800C9CFC / 800C9D68: the OPENED byte of the index (addr: OPENED + index); yours are always open, the index
// just past the list never (the game's byte there is 0 too: stepping left from WORLD1 skips it)
u32 bt_open(u32 addr) {
    const s32 i = (s16)mem_read16(BS_TOYS);
    if (on() && i >= bt::kGamePresets) return preset(i) ? 1u : 0u;
    return mem_read8(addr);
}

// MNU 800C91EC: the index kept from the last battle (SETTINGS + 104) as BATTLE SELECT opens: one of yours that is
// not in the list now is WORLD1
u32 bt_clamp(u32 index) {
    const s32 i = (s16)(u16)index;
    return i >= bt::kGamePresets && !preset(i) ? 0 : index;
}

// MNU 800CA3B0: the name's text (addr: the text table's entry 165 + index)
u32 bt_name(u32 addr) {
    const bt::Preset* p = shown();
    if (!p) return mem_read32(addr);
    const size_t n = std::min<size_t>(p->name.size(), 63);
    for (size_t k = 0; k < n; k++) mem_write8(BT_NAME + (u32)k, (u8)p->name[k]);
    mem_write8(BT_NAME + (u32)n, 0);
    return BT_NAME;
}

// MNU 800CA4A4: the icons' toys (addr: the index's pointer to its table + 4)
u32 bt_icons(u32 addr) {
    const bt::Preset* p = shown();
    if (!p) return mem_read32(addr);
    put_table(*p);
    return BT_RAM + 4;
}

// ENG 80080EFC: the offset in the engine BIND (at bind) of the crate contents a battle starts with (addr: the
// offset's place). Yours: BT_RAM's table, as an offset from the BIND; one of yours not in the list now is WORLD1's
// (entry 51)
u32 bt_crates(u32 bind, u32 addr) {
    const s32 v = (s32)mem_read32(TOYS_SETTING);
    if (v < (s32)(FIRST + bt::kGamePresets)) return mem_read32(addr);
    if (const bt::Preset* p = preset(v - (s32)FIRST)) {
        put_table(*p);
        plog("battle toys: the battle starts with %s\n", bt::latin1_to_utf8(p->name).c_str());
        return BT_RAM - bind;
    }
    plog("battle toys: preset %d is not in the list: WORLD1's toys\n", v - (s32)FIRST - bt::kGamePresets + 1);
    return mem_read32(bind + 8 + 40 * (FIRST + 10) + 32);
}
#endif
