// battle_toys.h - custom BATTLE TOYS presets (battletoys.ini, next to teambuddies.ini): the toys the disc offers,
// the rules a preset meets, and the file. Shared by the launcher and the game (no other runtime dependencies).
// The USA disc (SLUS-00869) and the European En/Fr/De one (SCES-01923): their toys are the same (the same toy
// numbers, so a file serves both), read from other entries of their archives (battle_toys.cpp: k_layouts).
#pragma once
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace bt {
const int kMaxPresets = 10;
const int kShapes = 6;        // crate shapes, the menu's rows top to bottom
const int kToys = 180;        // toy numbers 0..179 (TOYS.BIN)
const int kGamePresets = 25;  // WORLD1 .. BIKES
const int kNameRoom = 172;    // menu pixels a name may take: between the two arrows (176), a little margin
const int kNameGap = 2;       // the menu font's pixels between two letters

enum ToyType { TOY_POWERUP = 0, TOY_VEHICLE = 1, TOY_WEAPON = 2, TOY_BUDDY = 3 };
// the Kung Fu buddies, left out: in none of the disc's crate tables (story and BATTLE TOYS). As the teams' buddies
// Kung Fu's animations are read from memory that doesn't exist (ENG 800939B0 as the battle starts: a crash on a
// PS1), and Super Kung Fu is invisible
const int TOY_KUNG_FU = 31, TOY_SUPER_KUNG_FU = 111;
extern const char* const k_shape_names[kShapes]; // "1 crate", "2 side by side", ...
// what each crate shape holds, in both columns, as in all 25 of the game's presets: weapons, buddies (2 stacked:
// the buddies every team starts the battle with) and one vehicle. The battle needs it: a weapon where the teams'
// buddies come from stops the load, and so does one vehicle too many for the map's memory
extern const uint8_t k_shape_type[kShapes];
const char* type_name(int type); // "weapon", "buddy", "vehicle"

// a toy's menu picture, as the disc has it: about 48x24 pixels, 0xAARRGGBB (alpha 0 or 255)
struct Picture {
    int w = 0, h = 0;             // 0 when the disc's picture couldn't be read
    std::vector<uint32_t> px;
};

struct Catalogue {
    std::string name[kToys];      // the disc's names, uppercase ("UZI 9MM")
    Picture picture[kToys];       // the BATTLE TOYS menu's picture of each toy
    uint8_t type[kToys] = {};     // ToyType
    bool offer[kToys] = {};       // may be in a preset: a vehicle, weapon or buddy with a battle icon
    std::vector<uint16_t> menu;   // the offered toys as a list shows them: weapons, buddies, vehicles, by name
    uint8_t glyph_w[256] = {};    // the menu font's width of each Latin-1 character a name may hold, 0 = none
    uint16_t world1[2][kShapes] = {}; // the first game preset's toys: where a new preset starts
    bool ok = false;
};

struct Preset {
    std::string name;             // Latin-1, as the menu draws it
    uint16_t toy[2][kShapes];     // [0] crates, [1] super crates; menu rows top to bottom
};

// read(n, out): BUDDIES.DAT entry n
using ReadEntry = std::function<bool(int n, std::vector<uint8_t>& out)>;
// false (and why) when the disc lacks what the presets need
bool load_catalogue(const ReadEntry& read, Catalogue& c, std::string& error);

// "Weapon · Uzi 9mm" (UTF-8)
std::string toy_label(const Catalogue& c, int id);
// "Uzi 9mm"
std::string toy_name(const Catalogue& c, int id);

// names: a typed character as the menu has it (lowercase to capitals), 0 when the menu font cannot draw it
uint8_t name_char(const Catalogue& c, uint32_t code_point);
int name_width(const Catalogue& c, const std::string& latin1); // menu pixels; -1 with a character it can't draw
bool name_ok(const Catalogue& c, const std::string& latin1, std::string* why = nullptr);
std::string latin1_to_utf8(const std::string& s);
bool utf8_to_latin1(const std::string& s, std::string& out); // false: not UTF-8, or past U+00FF

// a preset's toys are all ones the catalogue offers, each of the type its crate shape holds
bool toys_ok(const Catalogue& c, const Preset& p, std::string* why = nullptr);

// battletoys.ini, in the folder of teambuddies.ini
std::string file_path(const std::string& ini_path);
struct Loaded {
    std::vector<Preset> presets;        // the valid ones, at most kMaxPresets, in the file's order
    std::vector<std::string> dropped;   // why each other one was left out (UTF-8, one line each)
    bool exists = false;
};
Loaded load_file(const Catalogue& c, const std::string& path);
Loaded parse(const Catalogue& c, const std::string& text);
std::string serialize(const Catalogue& c, const std::vector<Preset>& presets);
bool save_file(const Catalogue& c, const std::string& path, const std::vector<Preset>& presets); // temp file, then swap

// BUDDIES.DAT read straight from a disc image's track file (raw 2352-byte sectors, or a 2048-byte ISO)
struct DiscImage {
    FILE* f = nullptr;
    long long sector_size = 2352, data_offset = 24;
    uint32_t dat_lba = 0, dat_size = 0;
    std::vector<uint8_t> index;
    bool open(FILE* file, std::string& error); // takes the file (closed with this)
    bool entry(int n, std::vector<uint8_t>& out);
    ~DiscImage();
};
} // namespace bt
