// battle_toys.cpp - custom BATTLE TOYS presets: the disc's toy catalogue, the name rules, battletoys.ini.
#include "battle_toys.h"
#include "files.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

namespace bt {
const char* const k_shape_names[kShapes] = {"1 crate", "2 side by side", "2 stacked", "4 flat", "4 on 2 levels", "8 crates"};
const uint8_t k_shape_type[kShapes] = {TOY_WEAPON, TOY_WEAPON, TOY_BUDDY, TOY_WEAPON, TOY_BUDDY, TOY_VEHICLE};
const char* type_name(int type) {
    return type == TOY_WEAPON ? "weapon" : type == TOY_BUDDY ? "buddy" : type == TOY_VEHICLE ? "vehicle" : "power-up";
}

static uint16_t u16(const std::vector<uint8_t>& d, size_t o) { return (uint16_t)(d[o] | d[o + 1] << 8); }
static uint32_t u32(const std::vector<uint8_t>& d, size_t o) {
    return d[o] | d[o + 1] << 8 | d[o + 2] << 16 | (uint32_t)d[o + 3] << 24;
}
static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
static std::string lower(std::string s) {
    for (char& ch : s) ch = (char)tolower((unsigned char)ch);
    return s;
}

// ---------------------------------------------------------------- the disc
// a BIND container: "BIND", a count, then 40-byte entries (32-byte name, offset, size)
struct BindEntry { std::string name; uint32_t off, size; };
static bool read_bind(const std::vector<uint8_t>& d, std::vector<BindEntry>& out) {
    out.clear();
    if (d.size() < 8 || memcmp(d.data(), "BIND", 4) != 0) return false;
    const uint32_t n = u32(d, 4);
    if (n > 4096 || 8 + 40ull * n > d.size()) return false;
    for (uint32_t i = 0; i < n; i++) {
        const size_t e = 8 + 40 * (size_t)i;
        BindEntry b;
        b.name.assign((const char*)&d[e], strnlen((const char*)&d[e], 32));
        b.off = u32(d, e + 32);
        b.size = u32(d, e + 36);
        if (b.off > d.size() || b.size > d.size() - b.off) return false;
        out.push_back(b);
    }
    return true;
}

static std::string title_case(const std::string& s) { // "UZI 9MM" -> "Uzi 9mm", "4-PACK" -> "4-Pack"
    std::string o = s;
    for (size_t i = 0; i < o.size(); i++) {
        const bool start = i == 0 || !isalnum((unsigned char)o[i - 1]);
        o[i] = (char)(start ? toupper((unsigned char)o[i]) : tolower((unsigned char)o[i]));
    }
    return o;
}

// a PlayStation TIM picture (4 or 8 bits with a colour table, or 16 bits) as 0xAARRGGBB: colour 0 is see-through,
// as the PlayStation draws it. False for anything else (24 bits, a cut-short file)
static bool decode_tim(const uint8_t* t, size_t size, Picture& out) {
    out = Picture();
    if (size < 8 || t[0] != 0x10) return false;
    auto rd16 = [&](size_t o) { return (uint16_t)(t[o] | t[o + 1] << 8); };
    auto rd32 = [&](size_t o) { return t[o] | t[o + 1] << 8 | t[o + 2] << 16 | (uint32_t)t[o + 3] << 24; };
    const uint32_t flag = rd32(4), mode = flag & 7;
    if (mode > 2) return false;
    size_t o = 8;
    std::vector<uint16_t> clut;
    if (flag & 8) {
        if (o + 12 > size) return false;
        const uint32_t len = rd32(o);
        const size_t n = (size_t)rd16(o + 8) * rd16(o + 10);
        if (len < 12 || len > size - o || 12 + 2 * n > len) return false;
        for (size_t i = 0; i < n; i++) clut.push_back(rd16(o + 12 + 2 * i));
        o += len;
    }
    if (o + 12 > size) return false;
    const int words = rd16(o + 8), h = rd16(o + 10); // the image's width in 16-bit words
    const int w = mode == 0 ? words * 4 : mode == 1 ? words * 2 : words;
    const size_t row = (size_t)words * 2;
    o += 12;
    if (w <= 0 || h <= 0 || w > 256 || h > 256 || row * h > size - o) return false;
    if (mode < 2 && clut.size() < (mode == 0 ? 16u : 256u)) return false;
    out.w = w;
    out.h = h;
    out.px.resize((size_t)w * h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const uint8_t* r = t + o + row * y;
            const uint16_t c = mode == 0 ? clut[(r[x / 2] >> (4 * (x & 1))) & 15] : mode == 1 ? clut[r[x]] : (uint16_t)(r[2 * x] | r[2 * x + 1] << 8);
            if (c == 0) continue; // see-through
            auto ch = [&](int s) { const uint32_t v = (c >> s) & 31; return v << 3 | v >> 2; };
            out.px[(size_t)y * w + x] = 0xFF000000u | ch(0) << 16 | ch(5) << 8 | ch(10);
        }
    return true;
}

// BUDDIES.DAT entries the catalogue is read from, by disc: the toys' names (in English), the engine's BIND (TOYS.BIN
// and the presets), the toys' menu pictures and the menu font. The last three are the same bytes on both discs; the
// European one has its texts in three languages, so they sit further on. The disc is the one whose names entry is
// the list of toy names
struct DatLayout { int names, engine, icons, font; };
static const DatLayout k_layouts[] = {
    {10, 452, 391, 398},   // USA, SLUS-00869
    {16, 914, 761, 768},   // Europe (En/Fr/De), SCES-01923: French at 17, German at 18
};

bool load_catalogue(const ReadEntry& read, Catalogue& c, std::string& error) {
    c = Catalogue();
    std::vector<uint8_t> names, eng, icons, font;
    const DatLayout* lay = nullptr;
    for (const DatLayout& l : k_layouts) {
        static const char head[] = "## Toy Names";
        if (read(l.names, names) && names.size() > sizeof head && !memcmp(names.data(), head, sizeof head - 1)) { lay = &l; break; }
    }
    if (!lay) {
        error = "the disc has no list of toy names where the USA disc (SLUS-00869) or the European En/Fr/De one "
                "(SCES-01923) has it";
        return false;
    }
    if (!read(lay->engine, eng) || !read(lay->icons, icons) || !read(lay->font, font)) {
        error = "the disc's BUDDIES.DAT could not be read";
        return false;
    }
    // the toys' names: "## Toy Names 180", then one per line, each after a "_C" (centred) code
    {
        std::string all(names.begin(), names.end()), line;
        std::istringstream in(all);
        int n = -1;
        while (std::getline(in, line) && n < kToys) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (n < 0) {
                if (line.rfind("## Toy Names", 0) != 0) break;
                n = 0;
                continue;
            }
            while (line.size() >= 2 && line[0] == '_') line.erase(0, 2);
            c.name[n++] = trim(line);
        }
        if (n < kToys) { error = "the disc has no list of toy names"; return false; }
    }
    // the engine's BIND: TOYS.BIN (type, sub-index, battle icon of each toy), then the presets
    std::vector<BindEntry> eb, ib;
    if (!read_bind(eng, eb) || eb.size() < 51 + (size_t)kGamePresets || lower(eb[0].name) != "toys.bin" || eb[0].size < 4 + 12 * kToys ||
        u32(eng, eb[0].off) < (uint32_t)kToys) {
        error = "the disc has no toy table";
        return false;
    }
    if (!read_bind(icons, ib) || ib.size() < (size_t)kToys) { error = "the disc has no toy pictures"; return false; }
    for (int i = 0; i < kToys; i++) {
        const size_t r = eb[0].off + 4 + 12 * (size_t)i;
        const uint32_t type = u32(eng, r);
        const int32_t icon = (int32_t)u32(eng, r + 8);
        c.type[i] = (uint8_t)std::min<uint32_t>(type, 255);
        // a battle toy: a vehicle, weapon or buddy with a picture for the menu (no NONE.TIM) and a battle icon
        // (-1: the turrets, the bus, the bosses...), but the Kung Fu buddies
        c.offer[i] = (type == TOY_VEHICLE || type == TOY_WEAPON || type == TOY_BUDDY) && icon != -1 &&
                     lower(ib[i].name) != "none.tim" && !c.name[i].empty() && i != TOY_KUNG_FU && i != TOY_SUPER_KUNG_FU;
        if (c.offer[i]) {
            c.menu.push_back((uint16_t)i);
            decode_tim(&icons[ib[i].off], ib[i].size, c.picture[i]); // none when it can't be read: the name alone
        }
    }
    auto rank = [&](int id) { return c.type[id] == TOY_WEAPON ? 0 : c.type[id] == TOY_BUDDY ? 1 : 2; };
    std::stable_sort(c.menu.begin(), c.menu.end(), [&](uint16_t a, uint16_t b) {
        return rank(a) != rank(b) ? rank(a) < rank(b) : c.name[a] < c.name[b];
    });
    // the first game preset (WORLD1): u16 6, u16 0, then crates/super crates of each row
    const BindEntry& w1 = eb[51];
    if (w1.size < 4 + 4 * kShapes || u16(eng, w1.off) != kShapes) { error = "the disc's presets are not where expected"; return false; }
    for (int s = 0; s < kShapes; s++)
        for (int k = 0; k < 2; k++) {
            c.world1[k][s] = u16(eng, w1.off + 4 + 4 * s + 2 * k);
            if (c.world1[k][s] >= kToys || !c.offer[c.world1[k][s]]) { error = "the disc's presets hold unknown toys"; return false; }
            if (c.type[c.world1[k][s]] != k_shape_type[s]) { error = "the disc's presets are not laid out as expected"; return false; }
        }
    // the menu font (FONT12): a glyph number per character, then 8 bytes a glyph (u, v, width, height...).
    // Lowercase letters are left out (f, h, r and y are pictures there), so are '_' (a code) and controls
    if (font.size() < 256) { error = "the disc has no menu font"; return false; }
    for (int ch = 0x20; ch < 0x100; ch++) {
        if ((ch >= 'a' && ch <= 'z') || ch == '_' || (ch >= 0x7F && ch < 0xA0)) continue;
        const size_t g = 256 + 8 * (size_t)font[ch];
        if (font[ch] && g + 4 <= font.size()) c.glyph_w[ch] = font[g + 2];
    }
    if (!c.glyph_w['A'] || !c.glyph_w[' ']) { error = "the disc's menu font is not the one expected"; return false; }
    c.ok = true;
    return true;
}

std::string toy_name(const Catalogue& c, int id) { return id < 0 || id >= kToys ? "?" : title_case(c.name[id]); }

std::string toy_label(const Catalogue& c, int id) {
    if (id < 0 || id >= kToys) return "?";
    const char* kind = c.type[id] == TOY_WEAPON ? "Weapon" : c.type[id] == TOY_BUDDY ? "Buddy" : c.type[id] == TOY_VEHICLE ? "Vehicle" : "Toy";
    return std::string(kind) + " \xC2\xB7 " + title_case(c.name[id]);
}

// ---------------------------------------------------------------- names
uint8_t name_char(const Catalogue& c, uint32_t cp) {
    if (cp == 0x2018 || cp == 0x2019) cp = '\''; // typographic quotes and dashes, as the font has them
    else if (cp == 0x2013 || cp == 0x2014) cp = '-';
    if (cp >= 'a' && cp <= 'z') cp -= 32;
    else if (cp >= 0xE0 && cp <= 0xFE && cp != 0xF7) cp -= 32; // à..þ -> À..Þ
    if (cp > 0xFF) return 0;
    return c.glyph_w[cp] ? (uint8_t)cp : 0;
}

int name_width(const Catalogue& c, const std::string& s) {
    int w = 0;
    for (unsigned char ch : s) {
        if (!c.glyph_w[ch]) return -1;
        w += c.glyph_w[ch] + kNameGap;
    }
    return s.empty() ? 0 : w - kNameGap;
}

bool name_ok(const Catalogue& c, const std::string& s, std::string* why) {
    auto fail = [&](const std::string& w) { if (why) *why = w; return false; };
    if (trim(s).empty()) return fail("it has no name");
    for (unsigned char ch : s)
        if (!c.glyph_w[ch]) return fail("the menu can't draw \"" + latin1_to_utf8(std::string(1, (char)ch)) + "\" in its name");
    if (name_width(c, s) > kNameRoom) return fail("its name is too long for the menu");
    return true;
}

std::string latin1_to_utf8(const std::string& s) {
    std::string o;
    for (unsigned char ch : s) {
        if (ch < 0x80) o += (char)ch;
        else { o += (char)(0xC0 | ch >> 6); o += (char)(0x80 | (ch & 0x3F)); }
    }
    return o;
}

bool utf8_to_latin1(const std::string& s, std::string& out) {
    out.clear();
    for (size_t i = 0; i < s.size();) {
        const unsigned char a = (unsigned char)s[i];
        if (a < 0x80) { out += (char)a; i++; continue; }
        // two bytes reach U+07FF; past U+00FF (or longer sequences) there is no Latin-1 character
        if ((a & 0xE0) != 0xC0 || i + 1 >= s.size() || ((unsigned char)s[i + 1] & 0xC0) != 0x80) return false;
        const unsigned cp = (a & 0x1Fu) << 6 | ((unsigned char)s[i + 1] & 0x3Fu);
        if (cp < 0x80 || cp > 0xFF) return false;
        out += (char)cp;
        i += 2;
    }
    return true;
}

bool toys_ok(const Catalogue& c, const Preset& p, std::string* why) {
    for (int k = 0; k < 2; k++)
        for (int s = 0; s < kShapes; s++)
            if (p.toy[k][s] >= kToys || !c.offer[p.toy[k][s]]) {
                if (why)
                    *why = "toy " + std::to_string(p.toy[k][s]) +
                           (p.toy[k][s] < kToys && !c.name[p.toy[k][s]].empty() ? " (" + toy_label(c, p.toy[k][s]) + ")" : "") +
                           " is not one a preset can hold";
                return false;
            } else if (c.type[p.toy[k][s]] != k_shape_type[s]) {
                if (why)
                    *why = std::string(k ? "super crates, " : "crates, ") + k_shape_names[s] + ": a " +
                           type_name(c.type[p.toy[k][s]]) + " where the game needs a " + type_name(k_shape_type[s]);
                return false;
            }
    return true;
}

// ---------------------------------------------------------------- battletoys.ini
std::string file_path(const std::string& ini) {
    const size_t s = ini.find_last_of("\\/");
    return (s == std::string::npos ? std::string() : ini.substr(0, s + 1)) + "battletoys.ini";
}

static bool parse_ids(const std::string& v, uint16_t (&out)[kShapes]) {
    int n = 0;
    std::string item;
    std::istringstream in(v);
    while (std::getline(in, item, ',')) {
        item = trim(item);
        if (item.empty() || item.size() > 5 || item.find_first_not_of("0123456789") != std::string::npos || n >= kShapes) return false;
        out[n++] = (uint16_t)atoi(item.c_str());
    }
    return n == kShapes;
}

Loaded parse(const Catalogue& c, const std::string& text_in) {
    Loaded r;
    std::string text = text_in;
    if (text.rfind("\xEF\xBB\xBF", 0) == 0) text.erase(0, 3); // a UTF-8 BOM (some editors write one)
    struct Raw { std::string name, crates, super_crates; bool has_name = false, has_crates = false, has_super = false; };
    std::vector<Raw> raws;
    bool in_preset = false;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line[0] == '[') {
            in_preset = lower(line) == "[preset]";
            if (in_preset) raws.emplace_back();
            continue;
        }
        const size_t eq = line.find('=');
        if (!in_preset || eq == std::string::npos) continue;
        const std::string k = lower(trim(line.substr(0, eq))), v = trim(line.substr(eq + 1));
        Raw& p = raws.back();
        if (k == "name") { p.name = v; p.has_name = true; }
        else if (k == "crates") { p.crates = v; p.has_crates = true; }
        else if (k == "super_crates") { p.super_crates = v; p.has_super = true; }
    }
    for (size_t i = 0; i < raws.size(); i++) {
        const Raw& w = raws[i];
        std::string who = "Preset " + std::to_string(i + 1) + (w.name.empty() ? "" : " (" + w.name + ")");
        auto drop = [&](const std::string& why) { r.dropped.push_back(who + ": " + why); };
        Preset p;
        // the name as typed in the launcher would have become: capitals, the font's characters
        std::string l1, name;
        if (!utf8_to_latin1(w.name, l1)) { drop("the menu can't draw its name"); continue; }
        bool drawable = true;
        for (unsigned char ch : l1) {
            const uint8_t m = name_char(c, ch);
            if (!m) { drawable = false; break; }
            name += (char)m;
        }
        p.name = trim(name);
        std::string why;
        if (!w.has_name || w.name.empty()) { drop("it has no name"); continue; }
        if (!drawable || !name_ok(c, p.name, &why)) { drop(drawable ? why : "the menu can't draw its name"); continue; }
        if (!w.has_crates || !parse_ids(w.crates, p.toy[0])) { drop("crates needs 6 toy numbers"); continue; }
        if (!w.has_super || !parse_ids(w.super_crates, p.toy[1])) { drop("super_crates needs 6 toy numbers"); continue; }
        if (!toys_ok(c, p, &why)) { drop(why); continue; }
        if ((int)r.presets.size() >= kMaxPresets) { drop("only " + std::to_string(kMaxPresets) + " presets fit"); continue; }
        r.presets.push_back(p);
    }
    return r;
}

Loaded load_file(const Catalogue& c, const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return Loaded();
    const size_t kMax = 64 * 1024; // ten presets take under 2 KB
    std::string text(kMax + 1, '\0');
    f.read(&text[0], (std::streamsize)text.size());
    text.resize((size_t)f.gcount());
    Loaded r;
    if (text.size() > kMax) r.dropped.push_back("battletoys.ini is too big to be a presets file (over 64 KB)");
    else r = parse(c, text);
    r.exists = true;
    return r;
}

std::string serialize(const Catalogue& c, const std::vector<Preset>& presets) {
    std::ostringstream o;
    o << "; Team Buddies: your own BATTLE TOYS presets, after BIKES in the game's list (USA or European En/Fr/De disc).\n";
    o << "; Made with the launcher's Battle Toys page. Each [preset] has a name, as the menu shows it (capitals,\n";
    o << "; accented capitals, digits, spaces and ! & ' ( ) , - . / : ; ?, as much as fits between the menu's arrows),\n";
    o << "; then the toy number of each crate shape, top to bottom (1 crate, 2 side by side, 2 stacked, 4 flat,\n";
    o << "; 4 on 2 levels, 8 crates), for crates and for super crates: weapons, weapons, buddies, weapons, buddies,\n";
    o << "; a vehicle, as in the game's own presets. A preset the menu can't show or the battle can't load is left out;\n";
    o << "; " << kMaxPresets << " presets at most.\n";
    for (const Preset& p : presets) {
        o << "\n[preset]\nname = " << latin1_to_utf8(p.name) << "\n";
        for (int k = 0; k < 2; k++) {
            o << "; ";
            for (int s = 0; s < kShapes; s++) o << (s ? ", " : "") << (p.toy[k][s] < kToys ? title_case(c.name[p.toy[k][s]]) : "?");
            o << "\n" << (k ? "super_crates = " : "crates = ");
            for (int s = 0; s < kShapes; s++) o << (s ? ", " : "") << p.toy[k][s];
            o << "\n";
        }
    }
    return o.str();
}

bool save_file(const Catalogue& c, const std::string& path, const std::vector<Preset>& presets) {
    // a temp file swapped in, so a crash mid-write never leaves half a file
    const std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary);
        f << serialize(c, presets);
        f.flush();
        if (!f) { f.close(); file_delete(tmp); return false; }
    }
    return file_move(tmp, path, MOVE_DURABLE);
}

// ---------------------------------------------------------------- the disc image
DiscImage::~DiscImage() { if (f) fclose(f); }

bool DiscImage::open(FILE* file, std::string& error) {
    if (f) fclose(f);
    f = file;
    if (!f) { error = "the disc image could not be opened"; return false; }
    // raw sectors begin with a sync pattern, then the header (byte 15: mode 1 or 2)
    static const uint8_t sync[12] = {0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0};
    uint8_t head[16];
    if (fseek(f, 16 * 2352L, SEEK_SET) == 0 && fread(head, 1, 16, f) == 16 && memcmp(head, sync, 12) == 0) {
        sector_size = 2352;
        data_offset = head[15] == 2 ? 24 : 16;
    } else {
        sector_size = 2048;
        data_offset = 0;
    }
    auto sectors = [&](uint32_t lba, uint32_t count, std::vector<uint8_t>& out) {
        std::vector<uint8_t> raw((size_t)count * (size_t)sector_size);
        out.resize((size_t)count * 2048);
        if (fseek(f, (long)(lba * sector_size), SEEK_SET) != 0 || fread(raw.data(), 1, raw.size(), f) != raw.size()) return false;
        for (uint32_t i = 0; i < count; i++) memcpy(&out[i * 2048], &raw[i * sector_size + data_offset], 2048);
        return true;
    };
    std::vector<uint8_t> pvd, dir;
    if (!sectors(16, 1, pvd) || pvd[0] != 1 || memcmp(&pvd[1], "CD001", 5) != 0) { error = "not a CD image"; return false; }
    const uint32_t root = u32(pvd, 156 + 2), root_size = u32(pvd, 156 + 10);
    if (root_size == 0 || root_size > (1u << 20) || !sectors(root, (root_size + 2047) / 2048, dir)) { error = "the disc's folders can't be read"; return false; }
    for (size_t p = 0; p + 33 < dir.size();) {
        const uint8_t len = dir[p];
        if (len == 0) { p = (p / 2048 + 1) * 2048; continue; } // the rest of this sector is empty
        if (p + len > dir.size() || len < 34) break;
        const uint8_t nl = dir[p + 32];
        std::string name((const char*)&dir[p + 33], std::min<size_t>(nl, len - 33));
        name = lower(name.substr(0, name.find(';')));
        if (name == "buddies.dat") { dat_lba = u32(dir, p + 2); dat_size = u32(dir, p + 10); break; }
        p += len;
    }
    if (!dat_lba || dat_size < 6 * 2048) { error = "the disc has no BUDDIES.DAT"; return false; }
    // the index: "BD", the entry count, then each entry's first sector (from the file's start) and size
    if (!sectors(dat_lba, 6, index) || index[0] != 'B' || index[1] != 'D' || 4 + 8u * u16(index, 2) > index.size()) {
        error = "the disc's BUDDIES.DAT has no index";
        return false;
    }
    return true;
}

bool DiscImage::entry(int n, std::vector<uint8_t>& out) {
    out.clear();
    if (!f || index.size() < 4 || n < 0 || n >= u16(index, 2)) return false;
    const uint32_t start = u32(index, 4 + 8 * (size_t)n), size = u32(index, 8 + 8 * (size_t)n);
    if (size > (16u << 20) || (unsigned long long)start * 2048 + size > dat_size) return false;
    const uint32_t count = (size + 2047) / 2048;
    std::vector<uint8_t> raw((size_t)count * (size_t)sector_size);
    if (fseek(f, (long)((dat_lba + start) * sector_size), SEEK_SET) != 0 || fread(raw.data(), 1, raw.size(), f) != raw.size()) return false;
    out.resize((size_t)count * 2048);
    for (uint32_t i = 0; i < count; i++) memcpy(&out[i * 2048], &raw[i * sector_size + data_offset], 2048);
    out.resize(size);
    return true;
}
} // namespace bt
