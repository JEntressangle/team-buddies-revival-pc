// battle_toys_game.cpp - your own BATTLE TOYS presets in the game (the launcher's Battle Toys page makes them; the
// file and its rules are battle_toys.cpp's). USA build (SLUS-00869) only.
//
// The game's 25 presets are 28-byte tables in two BINDs of BUDDIES.DAT: u16 6, u16 0, then crates / super crates
// toy numbers for the 6 crate shapes. BATTLE SELECT (MNU) steps its BATTLE TOYS index (BS_TOYS) through 0..24,
// skipping those not open yet (a byte each at OPENED), shows the name (the menu text 165 + index) and the icons (a
// pointer per preset to the menu BIND's table + 4), and START keeps index + 41 in SETTINGS + 12; as the battle
// loads, ENG 80080EFC hands the engine BIND's entry SETTINGS + 12 + 10 to GAME 800E7E10, which turns the toys into
// the crates' contents (read once, not kept). The recompiler's patches (recomp/region_usa.inc) call the functions
// below at those spots: index 25 and up are your presets, always open, their name and table written to RAM the
// kernel area leaves free (BT_RAM) just before the game reads them. With no preset (or on a European build) every
// function returns what the game's own instruction gives.
// What a preset may hold is what the battle can load (bt::k_shape_type, no Kung Fu buddies): the crates' 2 stacked
// are the buddies every team starts with (ENG 8006E4AC), and the toys share what memory the map leaves: the game's
// presets have one vehicle a column, and with eight the load already never ends on most maps.
//
// Online every machine must show the same list, or the games go out of step (the menu's index, BT_RAM). The host's
// presets go to every player in its WELCOME (bt_net_blob); each machine reads them with its own disc (bt_net_take)
// and a client says in READY what it got: the blob's fingerprint, 0 when it could not read them. Everyone plays
// with the host's presets if every client got them, else nobody has any (the host's START says which). The soft
// reset that begins the session puts them in (bt_net_session); the one that gives this machine its own memory cards
// back gives it its own presets back too (bt_net_end).
#include "battle_toys.h"
#include "psx.h"
#include "region.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>

static bt::Catalogue s_cat;                    // the disc's toys (read at start; not ok: no presets)
static std::vector<bt::Preset> s_presets;      // read at start: the file's valid ones
static std::vector<bt::Preset> s_net_pending;  // the host's, as the waiting room got them (its thread writes)
static std::vector<bt::Preset> s_net;          // the session's: the host's, or none
static bool s_in_session = false;              // s_net, not s_presets, is the list

static const std::vector<bt::Preset>& presets() { return s_in_session ? s_net : s_presets; }

void bt_game_init() {
    s_presets.clear();
    s_cat = bt::Catalogue();
#if !TB_REGION_PAL // the European builds keep the game's presets: the patches are the USA build's
    if (strcmp(game_code(), "SLUS-00869") != 0) return;
    const std::string path = bt::file_path(g_ini_path);
    std::string err;
    if (!bt::load_catalogue([](int n, std::vector<uint8_t>& out) { return cd_dat_entry((u32)n, out); }, s_cat, err)) {
        plog("battle toys: %s: the game's presets only\n", err.c_str());
        return;
    }
    const bt::Loaded l = bt::load_file(s_cat, path);
    for (const std::string& d : l.dropped) plog("battle toys: left out of %s: %s\n", path.c_str(), d.c_str());
    s_presets = l.presets;
    if (l.exists) plog("battle toys: %zu of your presets after BIKES (%s)\n", s_presets.size(), path.c_str());
#endif
}

// ---------------------------------------------------------------- online
// The blob: u8 1 (the format), u8 count, then each preset: u8 the name's length, its Latin-1 bytes, the 6 crates'
// toys and the 6 super crates' (u8 each). At most 2 + 10 * (1 + 63 + 12) = 762 bytes.
static const size_t NET_NAME_MAX = 63;

std::vector<u8> bt_net_blob() {
    std::vector<u8> b = {1, 0};
    for (const bt::Preset& p : s_presets) {
        if (p.name.size() > NET_NAME_MAX) { // no name the menu can draw is this long
            plog("battle toys: %s: name too long to send\n", bt::latin1_to_utf8(p.name).c_str());
            continue;
        }
        b[1]++;
        b.push_back((u8)p.name.size());
        b.insert(b.end(), p.name.begin(), p.name.end());
        for (int k = 0; k < 2; k++)
            for (int s = 0; s < bt::kShapes; s++) b.push_back((u8)p.toy[k][s]);
    }
    return b;
}

u64 bt_net_take(const u8* b, size_t n) {
    s_net_pending.clear();
    // TB_NET_TOYS_BAD=1 (test harness): this machine cannot read the host's presets
    static const bool bad = getenv("TB_NET_TOYS_BAD") && atoi(getenv("TB_NET_TOYS_BAD"));
    std::vector<bt::Preset> got;
    std::string why;
    size_t o = 2;
    if (bad) {
        why = "TB_NET_TOYS_BAD";
    } else if (n < 2 || b[0] != 1 || b[1] > bt::kMaxPresets) {
        why = "not in a form this build reads";
    } else if (b[1] && !s_cat.ok) {
        why = "this copy has no presets of its own (the game's only)";
    } else {
        for (int i = 0; i < b[1] && why.empty(); i++) {
            bt::Preset p;
            const size_t len = o < n ? b[o] : 0;
            if (!len || o + 1 + len + 2 * bt::kShapes > n) { why = "cut short"; break; }
            p.name.assign((const char*)b + o + 1, len);
            o += 1 + len;
            for (int k = 0; k < 2; k++)
                for (int s = 0; s < bt::kShapes; s++) p.toy[k][s] = b[o++];
            std::string w;
            if (!bt::name_ok(s_cat, p.name, &w) || !bt::toys_ok(s_cat, p, &w)) why = "preset " + std::to_string(i + 1) + ": " + w;
            got.push_back(p);
        }
        if (why.empty() && o != n) why = "more than the presets";
    }
    if (!why.empty()) {
        plog("battle toys: the host's presets can't be read here: %s\n", why.c_str());
        return 0;
    }
    s_net_pending = got;
    u64 h = 1469598103934665603ull; // FNV-1a of the blob; never 0 (0: not read)
    for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211ull;
    return h | 1;
}

void bt_net_session(bool on) {
    s_net = on ? s_net_pending : std::vector<bt::Preset>();
    s_in_session = true;
    if (on && !s_net.empty()) plog("battle toys: the host's %zu presets for this session\n", s_net.size());
    else if (on) plog("battle toys: the host has no presets of its own: none for this session\n");
    else plog("battle toys: not every player could read the host's presets: none for this session\n");
}

void bt_net_end() {
    if (!s_in_session) return;
    s_in_session = false;
    s_net.clear();
    if (!s_presets.empty()) plog("battle toys: your own %zu presets again\n", s_presets.size());
}

// ---------------------------------------------------------------- the recompiler's patches
#if TB_REGION_PAL
u32 bt_count(u32 game) { return game; }
u32 bt_open(u32 addr) { return mem_read8(addr); }
u32 bt_clamp(u32 index) { return index; }
u32 bt_name(u32 addr) { return mem_read32(addr); }
u32 bt_icons(u32 addr) { return mem_read32(addr); }
u32 bt_crates(u32, u32 addr) { return mem_read32(addr); }
#else
static const u32 BS_TOYS = 0x800CF398u;        // s16: BATTLE SELECT's BATTLE TOYS index
static const u32 TOYS_SETTING = 0x8004B3A0u;   // SETTINGS + 12: the crate contents a battle starts with (-1: the level's)
static const u32 FIRST = 41;                   // ... is the BATTLE TOYS index + 41 (WORLD1: engine BIND entry 51)
static const u32 BT_RAM = 0x8000D000u;         // a preset's table (28 bytes), then its name (BT_NAME, 64 bytes)
static const u32 BT_NAME = BT_RAM + 0x20u;     // free: six.cpp ends at 0x8000CE80, the exception stack is at 0x8000FF00

// the preset of a BATTLE TOYS index, nullptr: one of the game's
static const bt::Preset* preset(s32 index) {
    const std::vector<bt::Preset>& l = presets();
    if (index >= bt::kGamePresets && index - bt::kGamePresets < (s32)l.size()) return &l[(size_t)(index - bt::kGamePresets)];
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

// MNU 800C9CDC / 800C9D2C: the list's length (the game's 25), past which the index wraps
u32 bt_count(u32 game) { return game + (u32)presets().size(); }

// MNU 800C9CFC / 800C9D68: the OPENED byte of the index (addr: OPENED + index); yours are always open, the index
// just past the list never (the game's byte there is 0 too: stepping left from WORLD1 skips it)
u32 bt_open(u32 addr) {
    const s32 i = (s16)mem_read16(BS_TOYS);
    if (!presets().empty() && i >= bt::kGamePresets) return preset(i) ? 1u : 0u;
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
