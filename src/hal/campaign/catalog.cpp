// Catalog::read and the database, over this port's own reading of the disc. The lists, their names and the round data
// follow GT4 Revisited's src/gt4r/campaign/catalog.cpp and the parts of its menu/save_editor.cpp it asks (MIT, see
// LICENSE), which run the disc's scripts; here the scripts' statics are read as they lie (disc.h).
#include "hal/campaign/catalog.h"

#include "hal/campaign/core/event_db.h"
#include "hal/campaign/core/file.h"
#include "hal/campaign/core/mods.h"
#include "hal/campaign/core/race_labels.h"
#include "hal/campaign/disc.h"
#include "hal/gt4r/compat.h"
#include "hal/gt4r/mod_cars.h"
#include "hal/gt4r/mod_makers.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <set>

namespace camp::gt4r::campaign {
namespace {

using camp::disc::Image;
using camp::disc::Module;
using camp::disc::Texts;
using camp::disc::Value;
using GameRows = ::gt4r::db::SpecDb; // the game's own table reader (hal/gt4r/compat.h)

// The course lists of EventData, whose names come from the menus' texts.
const char* const kCourseLists[] = {"RealCircuitList", "RoadTrackList", "CityCourseList", "DirtAndSnowList", "DrivingParkList",
    "PowerAndSpeedList", "PhotoStageList"};

std::string one_line(std::string s) {
    for (char& c : s)
        if (c == '\n' || c == '\r') c = ' ';
    const size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

std::string plain_apostrophes(std::string s) { // the database writes them as backticks
    std::replace(s.begin(), s.end(), '`', '\'');
    return s;
}

camp::disc::Bytes required(const Image& disc, const std::string& path) {
    auto b = disc.file(path);
    if (!b) throw FormatError("Cannot read this Gran Turismo 4 image: " + path + " is missing.");
    return std::move(*b);
}

// The tables a mod car brings rows of (as src/hal/mod_cars.cpp lists them).
std::vector<std::string> table_names() {
    std::vector<std::string> out;
    for (u32 t = 0; t < 34; t++) out.push_back(::gt4r::db::part_table_name(t));
    for (const char* t : {"COURSE", "RACE", "DEFAULT_PARTS", "DEFAULT_PARAM", "ENEMY_CARS", "ARCADEINFO_NORMAL", "ARCADEINFO_TUNED", "ALLOW_ENTRY", "TUNER_LIST"})
        out.push_back(t);
    for (const char* language : {"american", "big5", "british", "french", "german", "italian", "japanese", "korean", "spanish"})
        for (const char* t : {"CAR_NAME_", "CAR_VARIATION_", "COURSE_NAME_", "VARIATION"}) out.push_back(std::string(t) + language);
    return out;
}

GameRows::Reader reader(const std::shared_ptr<const Image>& disc) {
    return [disc](const std::string& path) { return disc->file(path).value_or(camp::disc::Bytes()); };
}

// The car's and the course's names and colours; `rows` with or without mods' rows.
struct Names {
    const ::gt4r::db::Table *table = nullptr;
    const ::gt4r::db::Strings* pool = nullptr;
    std::string of(u32 id, size_t at = 0) const {
        if (!table || !pool) return {};
        const auto row = table->row(id);
        if (row.size() < at + 4) return {};
        const u32 n = gt3r::rd32(row, at);
        return n < pool->strings.size() ? pool->strings[n] : std::string();
    }
};

std::string text_of(const Texts& texts, const std::string& group, const std::string& key) {
    const auto g = texts.find(group);
    if (g == texts.end()) return {};
    const auto t = g->second.find(key);
    return t == g->second.end() ? std::string() : one_line(t->second);
}

std::vector<std::string> strings_of(const Value& v) {
    std::vector<std::string> out;
    for (const Value& item : v.items)
        if (item.kind == Value::Text) out.push_back(item.text);
    return out;
}

// The strings anywhere in a list, in order: a course list is rows of [course, reverse].
void labels_of(const Value& v, std::vector<std::string>& out) {
    if (v.kind == Value::Text) out.push_back(v.text);
    for (const Value& item : v.items) labels_of(item, out);
}

const Module& module_of(const std::map<std::string, Module>& script, const char* name) {
    static const Module none;
    const auto it = script.find(name);
    return it == script.end() ? none : it->second;
}

std::vector<std::pair<std::string, std::vector<std::string>>> read_course_lists(const Module& data) {
    std::vector<std::pair<std::string, std::vector<std::string>>> out;
    for (const char* name : kCourseLists) {
        std::vector<std::string> labels;
        if (const Value* list = data.find(name)) {
            if (std::string(name) == "PhotoStageList") { // rows that start with the place
                for (const Value& row : list->items)
                    if (!row.items.empty() && row.items[0].kind == Value::Text) labels.push_back(row.items[0].text);
            } else
                labels_of(*list, labels);
        }
        out.emplace_back(name, std::move(labels));
    }
    return out;
}

// The menus' names of the courses ("CourseName" knows more than the lists hold: sarthe24 is one), over the database's
// (`out` by label). The photo places that are no race course say so.
void menu_course_names(const std::vector<std::pair<std::string, std::vector<std::string>>>& lists, const Texts& texts,
                       std::map<std::string, std::string>& out) {
    std::set<std::string> raced, photo;
    for (const auto& [list, labels] : lists)
        (list == "PhotoStageList" ? photo : raced).insert(labels.begin(), labels.end());
    for (auto& [label, name] : out) {
        if (const std::string menu = text_of(texts, "CourseName", label); !menu.empty()) name = menu;
        if (photo.count(label) && !raced.count(label)) name += " (photo travel)";
    }
}

// GT4 Revisited's used_week: the week's three lots as the disc lists them.
std::vector<UsedOffer> read_week(const Image& disc, const std::string& zone, int week) {
    char file[64];
    std::snprintf(file, sizeof file, "usedcar/%s_used%04d.adc", zone.c_str(), week);
    const auto bytes = disc.file(file);
    if (week < 0 || week > 99 || !bytes) throw FormatError("This disc has no used car lists for week " + std::to_string(week));
    const auto script = camp::disc::read_script(*bytes);
    const Module& data = module_of(script, "UsedCarData");
    std::vector<UsedOffer> result;
    for (int lot = 0; lot < 3; ++lot) {
        const std::string suffix = "_0" + std::to_string(lot) + "_carlist";
        const Value *cars = data.find("usedcar" + suffix), *colors = data.find("color" + suffix);
        if (!cars || !colors || cars->items.size() != colors->items.size())
            throw FormatError("Invalid used car list for week " + std::to_string(week));
        for (size_t i = 0; i < cars->items.size(); ++i) {
            UsedOffer o;
            o.car = cars->items[i].text;
            o.paint = std::atoi(colors->items[i].text.c_str());
            o.lot = lot, o.slot = lot * 80 + int(i);
            result.push_back(std::move(o));
        }
    }
    return result;
}

} // namespace

std::shared_ptr<const Catalog> Catalog::read(const std::string& disc_image, const std::string& zone) {
    const std::shared_ptr<const Image> disc = Image::open(disc_image);
    const std::string area = zone.empty() ? "US" : zone;
    GameRows rows(reader(disc), {}, disc->tuners);
    const auto *races = rows.table("RACE"), *cars = rows.table("GENERIC_CAR");
    const auto *race_ids = rows.labels("RACE"), *car_ids = rows.labels("GENERIC_CAR"), *course_ids = rows.labels("COURSE");
    const Names car_names{rows.table("CAR_NAME_american"), rows.strings("american_StrDB")};
    const Names course_table{rows.table("COURSE_NAME_american"), rows.strings("american_StrDB")};
    if (!races || !cars || !race_ids || !car_ids || !course_ids || !car_names.table || !car_names.pool)
        throw FormatError("The GT Mode database could not be read.");

    const auto menus = camp::disc::read_script(required(*disc, "projects/gtmode/gtmode.adc"));
    const auto shops = camp::disc::read_script(required(*disc, "projects/gtmode/" + area + "_carlist.adc"));
    const Texts texts = camp::disc::read_texts(required(*disc, "projects/gtmode/" + area + "/rtext.rt2"));
    const Module& data = module_of(menus, "EventData");
    const Value* all = data.find("AllEvents");
    if (!all) throw FormatError("The disc has no GT Mode event lists.");

    auto out = std::make_shared<Catalog>();
    out->disc = disc->info();
    out->used_week = [disc, area](int week) { return read_week(*disc, area, week); };

    // Courses first: the rounds are named after them.
    for (const auto& [label, id] : course_ids->entries) {
        std::string name = course_table.of(id);
        out->courses[label] = name.empty() ? label : name;
    }
    menu_course_names(read_course_lists(data), texts, out->courses);

    // The presents, which also say which event ends the game.
    {
        const Module& presents = module_of(shops, "PresentData");
        const char* const names[] = {"condition_carlist", "detail_carlist", "type_carlist", "content_carlist", "content2_carlist"};
        const Value* column[5];
        for (int k = 0; k < 5; ++k) column[k] = presents.find(names[k]);
        for (size_t i = 0; column[0] && i < column[0]->items.size(); ++i) {
            std::string field[5];
            for (int k = 0; k < 5; ++k)
                if (column[k] && i < column[k]->items.size()) field[k] = column[k]->items[i].text;
            Award award{field[0] + "." + field[1] + "." + field[2], field[0], field[1], field[2], field[3], field[4]};
            std::replace(award.id.begin(), award.id.end(), ',', '-');
            out->awards.push_back(std::move(award));
        }
    }
    const auto ends_game = [&](const std::string& code) {
        for (const Award& a : out->awards)
            if (a.kind == "win" && a.detail == code && a.extra == "ending") return true;
        return code.starts_with("pr_gtworld_");
    };

    // A race or test has a place in the save's results (GT4 Revisited's Database::race_unit).
    const auto has_unit = [&](const std::string& label) {
        for (const std::string& tried : db::race_labels(label, disc->info().region)) {
            const auto id = race_ids->id(tried);
            if (!id) continue;
            const auto at = std::lower_bound(races->keys.begin(), races->keys.end(), *id);
            return at != races->keys.end() && *at == *id && !(*id & 0x40000000u) && at - races->keys.begin() < 768;
        }
        return false;
    };

    // The halls in AllEvents' order. A list's first item is its header's key, the others its events.
    std::set<std::string> placed;
    for (const Value& entry : all->items) {
        const Value* list = entry.kind == Value::Name ? data.find(entry.text) : nullptr;
        if (!list || list->items.size() < 2) continue;
        const std::string& name = entry.text;
        Hall hall{"dealer:" + name.substr(0, name.size() - std::min<size_t>(name.size(), 6)), name, list->items[0].text, {}};
        for (int i = 0; i < int(db::ModEventHall::Dealer); ++i) {
            const std::string league = db::mod_event_league(db::ModEventHall(i));
            if (name == db::mod_event_list(league)) hall.id = i == 0 ? "beginner" : league;
        }
        const std::string page = "GTmodeProject::EventHallRoot";
        hall.title = text_of(texts, page, hall.header);
        if (hall.title.empty()) hall.title = text_of(texts, page, "INFO|" + hall.header);
        if (hall.title.empty()) hall.title = hall.header;

        bool any = false;
        for (size_t j = 1; j < list->items.size(); ++j) {
            const Value& item = list->items[j]; // EventInfo("am_sunday_0000")
            const std::string code = item.kind == Value::Call && !item.items.empty() ? item.items[0].text : std::string();
            if (code.size() < 6) continue;
            DiscEvent e;
            e.code = code, e.hall = hall.id;
            e.title = text_of(texts, "EventName", code.substr(0, code.size() - 5));
            if (e.title.empty()) e.title = code;
            // (share/race_util.ad: the code ends in the series' count and the race's index)
            const size_t n = code.size();
            e.championship = std::atoi(code.substr(n - 4, 2).c_str()) > 0 && std::atoi(code.substr(n - 2, 2).c_str()) == 0;
            std::vector<std::string> subs;
            for (int i = 1; i < 99; ++i) {
                char suffix[8];
                std::snprintf(suffix, sizeof suffix, "%02d", i);
                const std::string label = code.substr(0, n - 2) + suffix;
                if (!race_ids->id(label)) break;
                subs.push_back(label);
            }
            if (subs.empty() && race_ids->id(code)) subs.push_back(code);
            for (const std::string& label : subs) {
                if (!has_unit(label)) continue;
                DiscRound round;
                ByteSpan row;
                for (const std::string& tried : db::race_labels(label, disc->info().region))
                    if (const auto id = race_ids->id(tried); id && row.empty()) {
                        row = races->row(*id);
                        if (!row.empty()) round.code = tried;
                    }
                if (row.size() < 0x97) throw FormatError("Could not read round " + label + " of " + code);
                if (const std::string* course = course_ids->label(gt3r::rd32(row, 0))) round.course = *course;
                const auto title = out->courses.find(round.course);
                round.title = title != out->courses.end() ? title->second : round.course;
                round.laps = row[0x43], round.minutes = gt3r::rd16(row, 0x18), round.grid = row[0x3E], round.license = row[0x45];
                for (size_t p = 0; p < 6; ++p) round.prizes.push_back(gt3r::rd16(row, 0x20 + 2 * p));
                e.rounds.push_back(std::move(round));
            }
            if (e.rounds.empty()) continue;
            e.placement = code;
            if (!placed.insert(code).second) e.placement += "_" + name.substr(0, name.size() - 6);
            if (hall.id == "rally") {
                const std::string stem = code.substr(0, code.size() - 5);
                e.level = stem.ends_with("_e") ? "easy" : stem.ends_with("_n") ? "normal" : stem.ends_with("_h") ? "hard" : "";
            }
            if (ends_game(code)) out->world = code;
            out->events.push_back(std::move(e));
            any = true;
        }
        if (any) out->halls.push_back(std::move(hall));
    }

    for (const std::string page : {"new", "legendary", "complete"}) {
        std::map<std::string, std::vector<std::string>> counters; // by maker, as GT4 Revisited's modules list them
        const std::string ending = "_carlist";
        for (const auto& [key, value] : module_of(shops, page_module(page).c_str()).statics)
            if (key.ends_with(ending)) counters[key.substr(0, key.size() - ending.size())] = strings_of(value);
        for (auto& [maker, list] : counters) out->stock.push_back({maker, page, std::move(list)});
    }

    for (const auto& [label, id] : car_ids->entries) {
        const std::string name = plain_apostrophes(car_names.of(id));
        out->cars[label] = name.empty() ? label : name;
        const auto row = cars->row(id);
        out->prices[label] = row.size() > 0x10 ? gt3r::rd32(row, 8) : 0;
    }

    for (const char* category : {"l0b", "l0a", "lib", "lia", "l0s", "l0c"})
        for (int k = 1; k <= 16; ++k) {
            char label[16];
            std::snprintf(label, sizeof label, "%s%04d", category, k);
            if (has_unit(label)) out->licenses[license_id(category)].push_back(label);
        }
    for (int k = 1; k <= 99; ++k) {
        char key[24];
        std::snprintf(key, sizeof key, "TITLE_%02d", k);
        const std::string label = mission_label(k), title = text_of(texts, "MissionName", key);
        if (!has_unit(label) || title.empty()) break;
        out->missions[label] = title;
    }

    if (out->events.empty() || out->stock.empty()) throw FormatError("The disc's GT Mode lists are incomplete.");
    return out;
}

// ---- the database with the mods in it

namespace {

struct ModFile {
    int priority = 0;
    std::string mod, path, kind; // kind: the folder, "cars", "makers", "courses"
};

// The mods' files as src/hal/mod_cars.cpp gathers them: the ini files of any cars, makers or courses folder under the
// mods folder, the higher priority's last (a later file wins).
std::vector<ModFile> mod_files(const std::string& mods_dir, const camp::gt4r::DiscInfo& disc) {
    std::vector<ModFile> files;
    if (mods_dir.empty() || !gt3r::host_is_directory(mods_dir)) return files;
    std::map<std::string, gt3r::ModInfo> mods;
    for (auto& m : gt3r::scan_mods(mods_dir, disc.key, disc.serial)) mods.emplace(m.id, m);
    namespace fs = std::filesystem;
    const fs::path top = gt3r::host_path(mods_dir);
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(top, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        const std::string kind = gt3r::to_lower(gt3r::utf8_of(it->path().parent_path().filename()));
        if (kind != "cars" && kind != "makers" && kind != "courses") continue;
        if (!it->is_regular_file(ec) || gt3r::to_lower(gt3r::utf8_of(it->path().extension())) != ".ini") continue;
        const fs::path inside = it->path().lexically_relative(top);
        const std::string id = gt3r::utf8_of(*inside.begin());
        const auto mod = mods.find(id); // none: a file straight under the mods folder
        if (mod != mods.end() && !mod->second.active()) continue;
        std::string path = gt3r::utf8_of(it->path());
        std::replace(path.begin(), path.end(), '\\', '/');
        files.push_back({mod == mods.end() ? 0 : mod->second.priority, mod == mods.end() ? std::string() : id, path, kind});
    }
    std::stable_sort(files.begin(), files.end(), [](const ModFile& a, const ModFile& b) {
        if (a.priority != b.priority) return a.priority < b.priority;
        const std::string x = gt3r::to_lower(a.mod), y = gt3r::to_lower(b.mod);
        return x != y ? x < y : a.path < b.path;
    });
    return files;
}

class Database final : public GameDb {
public:
    Database(std::shared_ptr<const Image> disc, const std::string& mods_dir)
        : disc_(std::move(disc)), rows_(reader(disc_), table_names(), disc_->tuners) {
        if (!rows_.labels("GENERIC_CAR") || !rows_.table("RACE")) throw FormatError("The GT Mode database could not be read.");
        const std::vector<ModFile> files = mod_files(mods_dir, disc_->info());
        add_cars(files);
        const auto menus = camp::disc::read_script(required(*disc_, "projects/gtmode/gtmode.adc"));
        lists_ = read_course_lists(module_of(menus, "EventData"));
        texts_ = camp::disc::read_texts(required(*disc_, "projects/gtmode/US/rtext.rt2"));
        if (const auto* ids = rows_.labels("COURSE")) {
            const Names names{rows_.table("COURSE_NAME_american"), rows_.strings("american_StrDB")};
            for (const auto& [label, id] : ids->entries) {
                const std::string name = names.of(id);
                course_names_[label] = name.empty() ? label : name;
                courses_.push_back({id, label, name});
            }
        }
        menu_course_names(lists_, texts_, course_names_);
        add_courses(files);
        std::sort(courses_.begin(), courses_.end(), [](const db::CourseEntry& a, const db::CourseEntry& b) { return a.id < b.id; });
    }

    const db::Table* table(const std::string& name) override {
        auto [it, fresh] = tables_.try_emplace(name);
        if (fresh)
            if (const auto* t = rows_.table(name)) {
                ::gt4r::db::Table all = *t;
                cars_.extend(name, all);
                if (name == "COURSE") all.add_rows(course_rows_);
                it->second = std::make_unique<db::Table>(db::Table{all.width, std::move(all.keys), std::move(all.bytes)});
            }
        return it->second.get();
    }
    const db::Labels* labels(const std::string& name) override {
        auto [it, fresh] = labels_.try_emplace(name);
        if (fresh)
            if (const auto* l = rows_.labels(name)) {
                ::gt4r::db::Labels all = *l;
                cars_.extend(name, all);
                if (name == "COURSE")
                    for (const db::ModCourse& c : mod_course_list_) all.entries.emplace_back(c.label, c.id);
                it->second = std::make_unique<db::Labels>(db::Labels{std::move(all.entries)});
            }
        return it->second.get();
    }

    std::vector<db::CarEntry> cars() override { return entries_; }
    std::vector<db::CourseEntry> courses() override { return courses_; }
    std::optional<Bytes> car_file(camp::gt4r::u64 code) override {
        if (auto f = cars_.car_file(code)) return f;
        return rows_.car_file(code);
    }
    // The disc's pools only: a campaign does not take what mods put into them.
    std::optional<Bytes> race_file(u32 race_row) override { return rows_.race_file(race_row); }
    const db::ModMakers& mod_makers() override { return maker_list_; }
    const db::ModCars& mod_cars() override { return car_list_; }
    const std::vector<db::ModCourse>& mod_courses() override { return mod_course_list_; }

    const std::vector<CarInfo>& car_info() override { return info_; }
    std::vector<CarPaint> paints(const std::string& label) override {
        std::vector<CarPaint> out;
        const auto id = car_ids_.find(label);
        if (id != car_ids_.end() && paint_of_car_ && paint_rows_) {
            const auto group = paint_of_car_->row(id->second);
            if (group.size() >= 4) {
                size_t first = 0;
                const size_t n = paint_rows_->rows(gt3r::rd32(group, 0), first);
                out.resize(n);
                for (size_t i = 0; i < n; ++i) {
                    const auto row = paint_rows_->row_at(first + i);
                    if (row.size() < 0x27) continue;
                    const u32 at = gt3r::rd32(row, 4), text = gt3r::rd32(row, 0x0C);
                    CarPaint& p = out[at >= 1 && at <= n ? at - 1 : i];
                    if (paint_names_ && text < paint_names_->strings.size()) p.name = paint_names_->strings[text];
                    p.rgb = {row[0x24], row[0x25], row[0x26]};
                }
                // getColorNum: the last one is left out when the car's row hides it.
                const auto car = car_rows_.row(id->second);
                if (n > 1 && car.size() > 0x12 && (car[0x12] & 2)) out.pop_back();
            }
        }
        if (out.empty()) out.resize(1);
        for (size_t k = 0; k < out.size(); ++k)
            if (out[k].name.empty()) out[k].name = "Color " + std::to_string(k + 1);
        return out;
    }
    std::string course_name(const std::string& label) override {
        const auto it = course_names_.find(label);
        return it == course_names_.end() ? label : it->second;
    }
    const std::vector<std::pair<std::string, std::vector<std::string>>>& course_lists() override { return lists_; }
    const std::vector<std::string>& problems() const override { return problems_; }

private:
    std::shared_ptr<const Image> disc_;
    GameRows rows_;
    ::gt4r::db::ModMakers new_makers_;
    ::gt4r::db::ModCars cars_;
    db::ModMakers maker_list_;
    db::ModCars car_list_;
    std::vector<db::ModCourse> mod_course_list_;
    std::vector<std::pair<u32, Bytes>> course_rows_;
    std::map<std::string, std::unique_ptr<db::Table>> tables_;
    std::map<std::string, std::unique_ptr<db::Labels>> labels_;
    std::vector<db::CarEntry> entries_;
    std::vector<db::CourseEntry> courses_;
    std::vector<CarInfo> info_;
    std::map<std::string, u32> car_ids_;
    ::gt4r::db::Table car_rows_;
    const ::gt4r::db::Table *paint_of_car_ = nullptr, *paint_rows_ = nullptr;
    ::gt4r::db::Table mod_paint_of_car_, mod_paint_rows_;
    ::gt4r::db::Strings mod_paint_names_;
    const ::gt4r::db::Strings* paint_names_ = nullptr;
    std::map<std::string, std::string> course_names_;
    std::vector<std::pair<std::string, std::vector<std::string>>> lists_;
    Texts texts_;
    std::vector<std::string> problems_;

    void add_cars(const std::vector<ModFile>& files) {
        std::string list;
        for (const ModFile& f : files)
            if (f.kind != "courses") list += f.mod + "\t" + f.path + "\n";
        if (!list.empty()) try {
                new_makers_ = ::gt4r::db::ModMakers::read(list, disc_->makers, disc_->tuners, disc_->countries);
                rows_.use(&new_makers_);
                cars_ = ::gt4r::db::ModCars::build(rows_, list, disc_->makers);
            } catch (const std::exception& e) {
                problems_.push_back(std::string("Mod cars: ") + e.what());
                cars_ = {};
                new_makers_ = {};
            }
        rows_.use(&new_makers_);
        for (const auto& s : new_makers_.statuses())
            if (!s.error.empty()) problems_.push_back("Mod maker " + s.key + ": " + s.error);
        for (const auto& s : cars_.statuses())
            if (!s.loaded()) problems_.push_back("Mod car " + s.label + ": " + s.error);
        for (const auto& m : new_makers_.makers()) maker_list_.list.push_back({m.key, m.name, m.mod});
        for (const std::string& label : cars_.labels()) car_list_.list.push_back({label, cars_.def(label)->mod});

        car_rows_ = *rows_.table("GENERIC_CAR");
        cars_.extend("GENERIC_CAR", car_rows_);
        ::gt4r::db::Labels ids = *rows_.labels("GENERIC_CAR");
        cars_.extend("GENERIC_CAR", ids);
        ::gt4r::db::Table names_table;
        ::gt4r::db::Strings pool;
        if (const auto* t = rows_.table("CAR_NAME_american")) names_table = *t, cars_.extend("CAR_NAME_american", names_table);
        if (const auto* s = rows_.strings("american_StrDB")) pool = *s, cars_.extend("american_StrDB", pool);
        if (const auto* t = rows_.table("CAR_VARIATION_american")) mod_paint_of_car_ = *t, cars_.extend("CAR_VARIATION_american", mod_paint_of_car_), paint_of_car_ = &mod_paint_of_car_;
        if (const auto* t = rows_.table("VARIATIONamerican")) mod_paint_rows_ = *t, cars_.extend("VARIATIONamerican", mod_paint_rows_), paint_rows_ = &mod_paint_rows_;
        mod_paint_names_ = pool, paint_names_ = &mod_paint_names_;
        const auto* paint_ids = rows_.labels("VARIATIONamerican");
        const Names names{&names_table, &pool};

        // Every maker's key by its tuner number, and the name the dealers write.
        std::map<int, std::pair<std::string, std::string>> makers;
        const Texts dealer = camp::disc::read_texts(required(*disc_, "projects/gtmode/US/rtext.rt2"));
        for (const auto& [number, key] : disc_->tuners) {
            const std::string name = text_of(dealer, "TunerName", key);
            makers[number] = {key, name.empty() ? key : name};
        }
        for (const auto& m : new_makers_.makers()) makers[m.tuner] = {m.key, m.name};

        for (const auto& [label, id] : ids.entries) {
            car_ids_[label] = id;
            db::CarEntry e{id, label, names.of(id), {}, 0};
            if (paint_of_car_ && paint_rows_)
                if (const auto row = paint_of_car_->row(id); row.size() >= 4) {
                    size_t first = 0;
                    const u32 group = gt3r::rd32(row, 0);
                    e.paints = u32(paint_rows_->rows(group, first));
                    // The model's name: the group's label, less the paint's number where it has one.
                    if (const std::string* l = paint_ids ? paint_ids->label(group) : nullptr) {
                        const std::string first_name = e.paints ? Names{paint_rows_, &pool}.of(group) : std::string();
                        e.model = first_name == *l ? *l : l->substr(0, l->rfind('_'));
                    }
                }
            const auto row = car_rows_.row(id);
            CarInfo c;
            c.label = label;
            c.name = e.name.empty() ? label : plain_apostrophes(e.name);
            if (const auto* d = cars_.def(label)) c.mod = d->mod;
            if (row.size() > 0x12) {
                c.price = gt3r::rd32(row, 8);
                c.year = camp::gt3r::s16(gt3r::rd16(row, 0x0C));
                c.for_sale = !(row[0x12] & 1);
                if (const auto m = makers.find(row[0x10]); m != makers.end()) c.maker_key = m->second.first, c.maker = m->second.second;
                if (const auto n = disc_->countries.find(row[0x0E]); n != disc_->countries.end()) c.country = n->second;
            }
            info_.push_back(std::move(c));
            entries_.push_back(std::move(e));
        }
        std::sort(entries_.begin(), entries_.end(), [](const db::CarEntry& a, const db::CarEntry& b) { return a.name != b.name ? a.name < b.name : a.id < b.id; });
    }

    // Mod tracks (src/hal/mod_courses.cpp): only what the pickers and the resolver need of them, not their files.
    void add_courses(const std::vector<ModFile>& files) {
        std::map<std::string, std::pair<std::string, const ModFile*>> found; // label: name; base
        std::map<std::string, std::string> bases;
        const auto* ids = rows_.labels("COURSE");
        const auto* rows = rows_.table("COURSE");
        if (!ids || !rows) return;
        for (const ModFile& f : files) {
            if (f.kind != "courses") continue;
            const std::string label = gt3r::utf8_of(gt3r::host_path(f.path).stem());
            const auto text = gt3r::read_host_file(f.path);
            std::string name = label, base = "autumn", cars;
            if (text) {
                const auto ini = ::gt3r::IniDocument::parse(std::string_view(reinterpret_cast<const char*>(text->data()), text->size()));
                for (const auto& s : ini.sections())
                    for (const auto& [key, raw] : s.entries) {
                        const std::string v(::gt3r::trim(std::string_view(raw).substr(0, raw.find(" ;"))));
                        if (s.name == "course" && key == "name" && !v.empty()) name = v;
                        if (s.name == "course" && key == "base" && v.find('/') == std::string::npos && v.find('.') == std::string::npos && !v.empty()) base = v;
                    }
            }
            std::string error;
            if (!text) error = "it can't be read";
            else if (!::gt3r::valid_wheel_label(label)) error = "its file's name is 1 to 32 of a-z, 0-9 and _";
            else if (ids->id(label)) error = "the disc has a track of that label";
            else if (!ids->id(base)) error = "there is no track \"" + base + "\" on the disc";
            if (!error.empty()) {
                problems_.push_back("Mod track " + label + ": " + error);
                continue;
            }
            found[label] = {name, &f};
            bases[label] = base;
        }
        std::set<u32> used;
        for (const auto& e : ids->entries) used.insert(e.second);
        std::vector<std::string> shown;
        for (const auto& [label, c] : found) {
            u32 id = db::mod_row_id(label, "COURSE", 0);
            while (!used.insert(id).second) id = 0x40000000u | ((id + 1) & 0x3FFFFFFFu);
            const auto base = rows->row(*ids->id(bases[label]));
            course_rows_.emplace_back(id, Bytes(base.begin(), base.end()));
            mod_course_list_.push_back({label, c.first, c.second->mod, id});
            courses_.push_back({id, label, c.first});
            course_names_[label] = c.first;
            shown.push_back(label);
        }
        if (!shown.empty()) lists_.emplace_back("Mods", std::move(shown));
    }
};

} // namespace

std::unique_ptr<GameDb> GameDb::open(const std::string& disc_image, const std::string& mods_dir) {
    return std::make_unique<Database>(Image::open(disc_image), mods_dir);
}

} // namespace camp::gt4r::campaign
