// From GT4 Revisited: src/gt4r/formats/db/mod_events.cpp (without the rows it adds to the database), shop_parts.h
// and mod_row_id of mod_cars.cpp. MIT, see ../LICENSE.
#include "hal/campaign/core/event_db.h"

#include "hal/campaign/core/config.h"
#include "hal/campaign/core/file.h"
#include "hal/campaign/core/mod_event_format.h"
#include "hal/campaign/core/png.h"
#include "hal/campaign/core/zip.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <iterator>
#include <set>

namespace camp::gt4r::db {

namespace {

constexpr size_t kMaxSeriesStem = 26; // `suspended_racecode` is 0x20 bytes (`<stem>_CCRR\0` <= 32)

u32 get32(ByteSpan b, size_t o) { return o + 4 <= b.size() ? u32(b[o] | b[o + 1] << 8 | b[o + 2] << 16 | u32(b[o + 3]) << 24) : 0; }

// A tune's parts (the tune shops' items of GT3 Revisited's files, "sus_semi_racing", "nat_2", "tir_soft") as parts types and
// categories of this game (a part's code is its type << 32 | its row; a type's categories count from 1 in the tune shop's
// order, the tires' from 0: Comfort N1 .. N3, Sports S1 .. S3, Racing R1 .. R5, dirt, snow). Its tires are front and rear.
struct TunePart {
    const char* item;
    int type, category;
};
inline constexpr TunePart kTuneParts[] = {
    {"bkt_racing", 1, 1}, {"bbl_on", 2, 1}, {"sus_sports", 3, 1}, {"sus_semi_racing", 3, 2}, {"sus_racing", 3, 3},
    {"sms_on", 4, 1}, {"tcs_on", 5, 1}, {"wtr_1", 8, 1}, {"wtr_2", 8, 2}, {"wtr_3", 8, 3}, {"tms_close", 11, 1},
    {"tms_super_close", 11, 2}, {"tms_variable", 11, 3}, {"nat_1", 13, 1}, {"nat_2", 13, 2}, {"nat_3", 13, 3},
    {"tbk_1", 14, 1}, {"tbk_2", 14, 2}, {"tbk_3", 14, 3}, {"tbk_4", 14, 4}, {"ptp_on", 15, 1}, {"egb_on", 16, 1},
    {"dsp_on", 17, 1}, {"cpu_on", 18, 1}, {"icl_sports", 19, 1}, {"icl_racing_big", 19, 2}, {"muf_sports", 20, 1},
    {"muf_semi_racing", 20, 2}, {"muf_racing", 20, 3}, {"clt_high", 21, 1}, {"clt_twin", 21, 2}, {"clt_triple", 21, 3},
    {"fly_light", 22, 1}, {"fly_cr_mo", 22, 2}, {"fly_light_cr_mo", 22, 3}, {"prp_on", 23, 1}, {"lsd_1", 24, 1},
    {"lsd_15", 24, 2}, {"lsd_2", 24, 3}, {"lsd_variable", 24, 4},
    // Tires: GT3 Revisited's names, then this game's grades.
    {"tir_sports", 25, 4}, {"tir_super_hard", 25, 6}, {"tir_hard", 25, 7}, {"tir_medium_hard", 25, 7}, {"tir_medium", 25, 8},
    {"tir_medium_soft", 25, 8}, {"tir_soft", 25, 9}, {"tir_super_soft", 25, 10}, {"tir_dirt", 25, 11}, {"tir_n1", 25, 0},
    {"tir_n2", 25, 1}, {"tir_n3", 25, 2}, {"tir_s1", 25, 3}, {"tir_s2", 25, 4}, {"tir_s3", 25, 5}, {"tir_r1", 25, 6},
    {"tir_r2", 25, 7}, {"tir_r3", 25, 8}, {"tir_r4", 25, 9}, {"tir_r5", 25, 10}, {"tir_snow", 25, 12},
};
inline const TunePart* tune_part(const std::string& item) {
    for (const TunePart& k : kTuneParts)
        if (item == k.item) return &k;
    return nullptr;
}

// The part of `type` and `category` a car's CARS file lists (u64 count, then {u64 code = type << 32 | row, u8 category} each).
std::optional<u32> fitting_part(const std::optional<Bytes>& fits, int type, int category) {
    if (!fits || fits->size() < 8) return std::nullopt;
    const u32 n = get32(*fits, 0);
    for (size_t i = 0; i < n && 8 + (i + 1) * 16 <= fits->size(); ++i) {
        const size_t o = 8 + i * 16;
        if (int(get32(*fits, o + 4)) == type && (*fits)[o + 8] == category) return get32(*fits, o);
    }
    return std::nullopt;
}

std::string slug(std::string s) {
    for (char& c : s) c = std::isalnum(static_cast<unsigned char>(c)) ? char(std::tolower(static_cast<unsigned char>(c))) : '_';
    return s;
}

// EventCourseRoot chooses the layout by prefix, not the dealer's nationality.
struct Hall {
    const char *league, *title, *list, *prefix;
};
constexpr Hall halls[] = {
    {"r/beginner/beginner", "Beginner Hall", "BeginnerHallEvents", "am"},
    {"professional", "Professional Hall", "ProfessionalHallEvents", "pr"},
    {"extreme", "Extreme Hall", "ExtremeHallEvents", "ex"},
    {"japanese", "Japanese Events", "JapaneseRaceEvents", "jp"},
    {"american", "American Events", "AmericanRaceEvents", "us"},
    {"european", "European Events", "EuropeanRaceEvents", "eu"},
    {"endurance", "Endurance", "EnduranceEvents", "en"},
    {"rally", "Rally", "RallyEvents", "rh"},
    {"dealer:", "One-make", "", "jp"},
};
static_assert(std::size(halls) == size_t(ModEventHall::Dealer) + 1);

std::string dealer_key(const std::string& league) {
    std::string key = league.substr(7);
    for (char& c : key) c = char(std::tolower(static_cast<unsigned char>(c)));
    return key;
}

const char* level_suffix(const std::string& level) {
    if (level == "easy") return "_e";
    if (level == "normal") return "_n";
    if (level == "hard") return "_h";
    return "";
}

} // namespace

u32 mod_row_id(std::string_view car_label, std::string_view table, u32 n) {
    // FNV-1a over the label, the table and the number.
    u32 h = 2166136261u;
    auto add = [&h](u8 c) { h = (h ^ c) * 16777619u; };
    for (char c : car_label) add(u8(c));
    add(0);
    for (char c : table) add(u8(c));
    add(0);
    for (int i = 0; i < 4; ++i) add(u8(n >> (8 * i)));
    return 0x40000000u | (h & 0x3FFFFFFFu);
}

std::string series_stem(const std::string& league, const std::string& mod, const std::string& id, const std::string& level) {
    std::string s = std::string(halls[size_t(mod_event_hall(league))].prefix) + "_x_" + slug(mod) + "_" + slug(id);
    if (level.empty()) {
        if (s.size() > kMaxSeriesStem) {
            char tail[16];
            std::snprintf(tail, sizeof tail, "_%07x", mod_row_id(s, "SERIES", 0) & 0x0FFFFFFFu);
            s = s.substr(0, kMaxSeriesStem - 8) + tail;
        }
        // Avoid trailing "_e", "_n", "_h" which getEventNameByRaceCodeForTitle strips.
        if (s.size() >= 2 && s[s.size() - 2] == '_' && (s.back() == 'e' || s.back() == 'n' || s.back() == 'h')) s.back() = 'x';
        return s;
    }
    const char* suffix = level_suffix(level);
    if (!*suffix) return series_stem(league, mod, id);
    if (s.size() >= 2 && s[s.size() - 2] == '_' && (s.back() == 'e' || s.back() == 'n' || s.back() == 'h')) s.resize(s.size() - 2);
    constexpr size_t kMaxBase = kMaxSeriesStem - 2;
    if (s.size() > kMaxBase) {
        char tail[16];
        std::snprintf(tail, sizeof tail, "_%07x", mod_row_id(s, "SERIES", 0) & 0x0FFFFFFFu);
        s = s.substr(0, kMaxBase - 8) + tail;
    }
    return s + suffix;
}

int mod_race_opponent_room(bool championship) { (void)championship; return kMaxOpponents; }
int mod_race_opponent_count(const gt3r::data::ModEventRace& r, bool championship) {
    const int room = mod_race_opponent_room(championship);
    return r.cars < 0 ? std::min(room, gt3r::data::ModEventDef::kDefaultOpponents) : std::clamp(r.cars, 0, room);
}

ModEventHall mod_event_hall(const std::string& league) {
    std::string l = league;
    for (char& c : l) c = char(std::tolower(static_cast<unsigned char>(c)));
    if (l.rfind("dealer:", 0) == 0) return ModEventHall::Dealer;
    for (size_t i = 0; i < std::size(halls); ++i)
        if (l == halls[i].league) return ModEventHall(i);
    if (l.find("extreme") != std::string::npos) return ModEventHall::Extreme;
    if (l.find("pro") != std::string::npos) return ModEventHall::Professional; // "professional", or a GT3 file's "r/pro/pro"
    return ModEventHall::Beginner;
}

const char* mod_event_league(ModEventHall h) {
    return halls[size_t(h)].league;
}

std::string mod_event_destination(const std::string& league, const std::string& maker) {
    const auto h = mod_event_hall(league);
    return h == ModEventHall::Dealer ? "One-make: " + (maker.empty() ? dealer_key(league) : maker) : halls[size_t(h)].title;
}

std::string mod_event_dealer(const std::string& league) {
    return mod_event_hall(league) == ModEventHall::Dealer ? dealer_key(league) : std::string();
}

std::string mod_event_list(const std::string& league) {
    const auto h = mod_event_hall(league);
    return h == ModEventHall::Dealer ? dealer_key(league) + "Events" : halls[size_t(h)].list;
}

std::string mod_event_id(const std::string& title) {
    std::string id;
    for (char c : title) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 0x80 && std::isalnum(u)) id += char(std::tolower(u));
        else if (!id.empty() && id.back() != '_') id += '_';
    }
    if (id.size() > 32) id.resize(32);
    while (!id.empty() && id.back() == '_') id.pop_back();
    return id.empty() ? "event" : id;
}

const std::vector<ModTuneCategory>& mod_tune_categories() {
    static const std::vector<ModTuneCategory> cats = [] {
        // The shops' categories (a part type each; the tires' front and rear as one), in the order the reader's table has them.
        static const std::pair<int, const char*> kNames[] = {
            {1, "Brakes"}, {2, "Brake controller"}, {3, "Suspension"}, {4, "ASM"}, {5, "Traction control"},
            {8, "Weight reduction"}, {11, "Transmission"}, {13, "NA tuning"}, {14, "Turbo kit"}, {15, "Port polishing"},
            {16, "Engine balancing"}, {17, "Displacement"}, {18, "Computer"}, {19, "Intercooler"}, {20, "Muffler"},
            {21, "Clutch"}, {22, "Flywheel"}, {23, "Propeller shaft"}, {24, "Limited slip"}, {25, "Tires"}};
        static const char* const kTires[] = {"Comfort N1", "Comfort N2", "Comfort N3", "Sports S1", "Sports S2", "Sports S3",
                                             "Racing R1", "Racing R2", "Racing R3", "Racing R4", "Racing R5", "Dirt", "Snow"};
        static const std::pair<const char*, const char*> kStages[] = {
            {"on", "Fitted"}, {"racing", "Racing"}, {"sports", "Sports"}, {"semi_racing", "Semi-racing"}, {"close", "Close"},
            {"super_close", "Super close"}, {"variable", "Full custom"}, {"racing_big", "Racing"}, {"high", "Single"},
            {"twin", "Twin"}, {"triple", "Triple"}, {"light", "Lightweight"}, {"cr_mo", "Cr-Mo"}, {"light_cr_mo", "Lightweight Cr-Mo"},
            {"1", "1-way"}, {"15", "1.5-way"}, {"2", "2-way"}};
        std::vector<ModTuneCategory> out;
        for (const auto& [type, name] : kNames) {
            ModTuneCategory c{name, {}};
            for (const TunePart& p : kTuneParts) {
                if (p.type != type) continue;
                const std::string item = p.item, rest = item.substr(item.find('_') + 1);
                std::string stage;
                if (type == 25) {
                    if (rest.size() != 2 && rest != "snow" && rest != "dirt") continue; // (GT3 Revisited's grade names: read, not offered)
                    stage = kTires[p.category];
                } else if (type == 8 || type == 13 || type == 14) {
                    stage = "Stage " + rest;
                } else {
                    for (const auto& [k, v] : kStages)
                        if (rest == k) stage = v;
                }
                c.items.emplace_back(item, stage.empty() ? rest : stage);
            }
            if (type == 25) // (the grades in order: Comfort N1 .. Racing R5, dirt, snow)
                std::stable_sort(c.items.begin(), c.items.end(), [](const auto& a, const auto& b) {
                    const auto at = [](const std::string& s) { return size_t(std::find(std::begin(kTires), std::end(kTires), s) - std::begin(kTires)); };
                    return at(a.second) < at(b.second);
                });
            out.push_back(std::move(c));
        }
        return out;
    }();
    return cats;
}

bool mod_tune_item_kind(const std::string& item, int& type, int& category) {
    const TunePart* p = tune_part(item);
    if (p) type = p->type, category = p->category;
    return p != nullptr;
}

bool mod_tune_item_fits(SpecDb& db, const std::string& car, const std::string& item) {
    const TunePart* p = tune_part(item);
    const Labels* cars = db.labels("GENERIC_CAR");
    const std::optional<u32> id = cars ? cars->id(car) : std::nullopt;
    if (!p || !id) return false;
    const std::optional<Bytes> fits = db.car_file(*id);
    for (int type = p->type; type <= (p->type == 25 ? 26 : p->type); ++type)
        if (!fitting_part(fits, type, p->category)) return false;
    return true;
}

std::optional<Bytes> mod_event_picture(ByteSpan png, int w, int h, std::string* error) {
    gt3r::PngImage src;
    try {
        src = gt3r::decode_png(png, 8192);
    } catch (const std::exception& e) {
        if (error) *error = e.what();
        return std::nullopt;
    }
    if (src.width < 16 || src.height < 16) {
        if (error) *error = "too small";
        return std::nullopt;
    }
    std::vector<u32> out(size_t(w) * size_t(h));
    const double sa = double(src.width) / double(src.height), da = double(w) / double(h);
    double cw = src.width, ch = src.height;
    if (sa > da) cw = ch * da;
    else ch = cw / da;
    const double x0 = (src.width - cw) * 0.5, y0 = (src.height - ch) * 0.5, sx = cw / w, sy = ch / h;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) { // (box filtered)
            const int ax = int(x0 + x * sx), bx = std::max(ax + 1, int(x0 + (x + 1) * sx));
            const int ay = int(y0 + y * sy), by = std::max(ay + 1, int(y0 + (y + 1) * sy));
            u32 sum[4] = {0, 0, 0, 0}, n = 0;
            for (int yy = ay; yy < by && yy < int(src.height); ++yy)
                for (int xx = ax; xx < bx && xx < int(src.width); ++xx) {
                    const u32 px = src.rgba[size_t(yy) * src.width + size_t(xx)];
                    for (int c = 0; c < 4; ++c) sum[c] += (px >> (8 * c)) & 0xFF;
                    ++n;
                }
            u32 px = 0;
            for (int c = 0; c < 4; ++c) px |= (n ? sum[c] / n : 0) << (8 * c);
            out[size_t(y) * size_t(w) + size_t(x)] = px;
        }
    return gt3r::encode_png(u32(w), u32(h), out);
}

std::vector<std::string> mod_event_prize_paints(std::string_view ini) {
    std::vector<std::string> out;
    gt3r::IniDocument doc = gt3r::IniDocument::parse(ini);
    doc.drop_value_comments();
    const std::string cars = doc.get("event", "prize_cars").value_or("");
    for (std::string_view part : gt3r::split(cars, ',')) {
        const std::vector<std::string_view> f = gt3r::split(gt3r::trim(part), ':');
        if (f.empty() || gt3r::trim(f[0]).empty()) continue;
        std::string name = f.size() > 1 ? std::string(gt3r::trim(f[1])) : std::string();
        if (name.find_first_not_of("+-0123456789") == std::string::npos) name.clear();
        out.push_back(std::move(name));
    }
    return out;
}

std::string mod_event_text(EventDefinition def, const PaintName& name) {
    if (name)
        for (gt3r::data::ModEventPrize& p : def.prize_cars)
            if (const std::string n = p.paint >= 0 ? name(p.car, p.paint) : std::string(); !n.empty()) p.car += ":" + n, p.paint = -1;
    return format_event(def);
}

Bytes mod_event_zip(EventDefinition def, const std::string& id, const std::optional<Bytes>& picture,
                    const std::optional<Bytes>& icon, const PaintName& name) {
    std::vector<std::pair<std::string, Bytes>> files;
    const auto text = [](const std::string& s) { return Bytes(s.begin(), s.end()); };
    def.picture = picture ? "pictures/" + id + ".png" : std::string();
    def.icon = icon ? "pictures/" + id + "_icon.png" : std::string();
    if (picture) files.emplace_back(id + "/" + def.picture, *picture);
    if (icon) files.emplace_back(id + "/" + def.icon, *icon);
    std::string mod = "[mod]\nname = " + (def.title.empty() ? id : def.title) + "\n";
    if (!def.description.empty()) mod += "description = " + def.description + "\n";
    files.emplace_back(id + "/mod.ini", text(mod));
    files.emplace_back(id + "/events/" + id + ".ini", text(mod_event_text(def, name)));
    return gt3r::write_zip(files);
}

std::vector<EventDefinition> read_mod_event_folder(const std::string& dir, std::vector<std::string>* failed, const PaintNamed& named) {
    std::vector<EventDefinition> out;
    for (const gt3r::HostDirEntry& e : gt3r::host_dir_entries(dir + "/events")) {
        const std::string& name = e.name;
        if (e.dir || name.size() < 5) continue;
        std::string ext = name.substr(name.size() - 4);
        for (char& c : ext) c = char(std::tolower(static_cast<unsigned char>(c)));
        if (ext != ".ini") continue;
        const std::optional<Bytes> b = gt3r::read_host_file(dir + "/events/" + name);
        if (!b) continue;
        std::string error;
        std::optional<EventDefinition> def = parse_event(
            std::string_view(reinterpret_cast<const char*>(b->data()), b->size()), name.substr(0, name.size() - 4), &error);
        if (def && named) {
            const std::vector<std::string> names = mod_event_prize_paints(std::string_view(reinterpret_cast<const char*>(b->data()), b->size()));
            for (size_t i = 0; i < std::min(names.size(), def->prize_cars.size()); ++i)
                if (!names[i].empty()) def->prize_cars[i].paint = named(def->prize_cars[i].car, names[i]);
        }
        if (def && !def->game.empty() && def->game != "gt4") continue;
        if (def) out.push_back(std::move(*def));
        else if (failed) failed->push_back(name + ": " + error);
    }
    std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.title < b.title; });
    return out;
}

} // namespace camp::gt4r::db
