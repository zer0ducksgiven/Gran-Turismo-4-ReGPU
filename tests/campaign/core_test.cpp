// The campaign library without a disc: the cases of GT4 Revisited's tests/test_campaigns.cpp (MIT) that need none,
// and those that needed one only for its lists, over a small catalog made by hand. Its menu flows are the runtime's.
#include "hal/campaign/core/authoring.h"
#include "hal/campaign/core/edit_event.h"
#include "hal/campaign/core/event_db.h"
#include "hal/campaign/core/gzip.h"
#include "hal/campaign/core/host.h"
#include "hal/campaign/core/mod_event_format.h"
#include "hal/campaign/core/mods.h"
#include "hal/campaign/core/png.h"
#include "hal/campaign/core/progress.h"
#include "hal/campaign/core/race_events.h"
#include "hal/campaign/core/sha256.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>

using namespace camp;
using namespace camp::gt4r;
using namespace camp::gt4r::campaign;

namespace {

int failures = 0, checks = 0;
#define CHECK(x) (++checks, (x) ? (void)0 : (void)(++failures, std::printf("  FAIL line %d: %s\n", __LINE__, #x)))
#define SHOW(c) for (const auto& problem : (c)->notices) std::printf("  note: %s\n", problem.text().c_str())

struct FakeDb : db::SpecDb {
    std::map<std::string, db::Table> tables;
    std::map<std::string, db::Labels> names;
    std::vector<db::CarEntry> car_list;
    std::vector<db::CourseEntry> course_list;
    std::map<u32, Bytes> pools;
    db::ModCars cars_of_mods;
    std::vector<db::ModCourse> courses_of_mods;
    const db::Table* table(const std::string& n) override { return tables.count(n) ? &tables.at(n) : nullptr; }
    const db::Labels* labels(const std::string& n) override { return names.count(n) ? &names.at(n) : nullptr; }
    std::vector<db::CarEntry> cars() override { return car_list; }
    std::vector<db::CourseEntry> courses() override { return course_list; }
    std::optional<Bytes> car_file(u64) override { return std::nullopt; }
    std::optional<Bytes> race_file(u32 row) override { return pools.count(row) ? std::optional<Bytes>(pools.at(row)) : std::nullopt; }
    const db::ModCars& mod_cars() override { return cars_of_mods; }
    const std::vector<db::ModCourse>& mod_courses() override { return courses_of_mods; }

    void car(const std::string& label, u32 paints) {
        const u32 id = u32(names["GENERIC_CAR"].entries.size() + 1);
        names["GENERIC_CAR"].entries.emplace_back(label, id);
        car_list.push_back({id, label, label, label, paints});
    }
    void course(const std::string& label) {
        const u32 id = u32(names["COURSE"].entries.size() + 1);
        names["COURSE"].entries.emplace_back(label, id);
        course_list.push_back({id, label, label});
    }
    // A RACE row and its pool of one Civic
    void race(const std::string& label, const std::string& course_name, int laps, int grid, int prize) {
        const u32 id = u32(names["RACE"].entries.size() + 100);
        names["RACE"].entries.emplace_back(label, id);
        Bytes row(151, 0);
        const u32 c = *names["COURSE"].id(course_name);
        std::memcpy(row.data(), &c, 4);
        row[0x3E] = u8(grid), row[0x43] = u8(laps), row[0x20] = u8(prize / 100), row[0x21] = u8(prize / 100 >> 8);
        std::memset(&row[0x08], 0xFF, 8);
        tables["RACE"].width = 151;
        tables["RACE"].add(id, row);
        const u32 pool[] = {1, 0, 1, 38, 1, 0}; // count, pad, {ENEMY_CARS row, table 38, paint + 1, pad}
        pools[id] = Bytes(reinterpret_cast<const u8*>(pool), reinterpret_cast<const u8*>(pool) + sizeof pool);
    }
};

FakeDb database() {
    FakeDb d;
    for (const char* c : {"civic_sir2_92", "crx_sir_90", "a112_abarth_79", "ka_01", "focus_rs_02"}) d.car(c, 3);
    d.course("tsukuba"), d.course("mini");
    d.names["ENEMY_CARS"].entries.emplace_back("rival", 1);
    d.tables["ENEMY_CARS"].width = 0x18;
    Bytes enemy(0x18, 0);
    enemy[0] = 1; // the Civic
    d.tables["ENEMY_CARS"].add(1, enemy);
    d.tables["ALLOW_ENTRY"].width = 8 * 16;
    for (int i = 1; i <= 2; ++i) d.race("am_sunday_000" + std::to_string(i), "tsukuba", 2, 6, 600);
    for (int i = 1; i <= 2; ++i) d.race("pr_gtworld_100" + std::to_string(i), "mini", 3, 6, 5000);
    d.race("en_long_0001", "mini", 50, 6, 9000);
    return d;
}

std::shared_ptr<Catalog> catalogue() {
    auto c = std::make_shared<Catalog>();
    c->disc.serial = "SCUS_973.28", c->disc.version = "1.01", c->disc.key = "SCUS-97328", c->disc.digest = "0123456789abcdef";
    c->halls = {{"beginner", "BeginnerHallEvents", "", "Beginner Hall"}, {"professional", "ProfessionalHallEvents", "", "Professional Hall"},
                {"extreme", "ExtremeHallEvents", "", "Extreme Hall"}, {"endurance", "EnduranceEvents", "", "Endurance"}};
    const auto event = [&](const std::string& code, const std::string& hall, bool champ, int laps, std::vector<std::string> races) {
        DiscEvent e;
        e.code = e.placement = code, e.title = "Title of " + code, e.hall = hall, e.championship = champ;
        for (const auto& r : races) e.rounds.push_back({r, "tsukuba", r, laps, 0, 0, 6, {6}});
        c->events.push_back(e);
    };
    event("am_sunday_0000", "beginner", false, 2, {"am_sunday_0001", "am_sunday_0002"});
    event("pr_gtworld_1000", "professional", true, 3, {"pr_gtworld_1001", "pr_gtworld_1002"});
    event("en_long_0000", "endurance", false, 50, {"en_long_0001"});
    c->stock = {{"honda", "new", {"civic_sir2_92", "crx_sir_90"}}, {"alfaromeo", "legendary", {"a112_abarth_79"}}};
    for (const char* car : {"civic_sir2_92", "crx_sir_90", "a112_abarth_79", "ka_01", "focus_rs_02"}) c->cars[car] = car, c->prices[car] = 1000;
    c->courses = {{"tsukuba", "Tsukuba"}, {"mini", "Mini"}};
    c->missions = {{"l0m0001", "One"}, {"l0m0002", "Two"}, {"l0m0004", "Four"}};
    c->licenses = {{"b", {"l0b0001", "l0b0002"}}, {"a", {"l0a0001"}}};
    c->awards = {{"win.am_sunday_0000.car", "win", "am_sunday_0000", "car", "crx_sir_90", "1"}};
    c->world = "pr_gtworld_1000";
    c->used_week = [](int) { return std::vector<UsedOffer>{{0, "civic_sir2_92", 0, 0, {}, {}, {}}, {1, "ka_01", 0, 1, {}, {}, {}}}; };
    return c;
}

struct Folder {
    std::string dir;
    FakeDb db = database();
    std::shared_ptr<Catalog> catalog = catalogue();
    std::string why;
    explicit Folder(const std::string& id) : dir(gt3r::utf8_of(std::filesystem::temp_directory_path() / ("gt4_campaign_test_" + id))) {
        for (char& c : dir)
            if (c == '\\') c = '/';
        host::remove_all(dir);
        host::make_dirs(dir + "/mods");
    }
    ~Folder() { host::remove_all(dir); }
    void put(const std::string& file, const std::string& text) {
        CHECK(host::make_dirs(file.substr(0, file.rfind('/'))));
        CHECK(put_text(file, text));
    }
    std::vector<gt3r::ModInfo> mods() const { return gt3r::scan_mods(dir + "/mods", catalog->disc.key, catalog->disc.serial); }
    Manifest make(const std::string& name, Template kind, const Resolved* parent = nullptr) {
        auto m = create(dir + "/mods", name, name, *catalog, kind, parent, why);
        if (!m) std::printf("  create %s: %s\n", name.c_str(), why.c_str());
        CHECK(m);
        return m.value_or(Manifest{});
    }
    std::shared_ptr<const Resolved> read(const Manifest& m, bool good = true) {
        auto out = resolve(m, catalog, mods(), db);
        if (good && !out->playable()) SHOW(out);
        CHECK(out->playable() == good);
        return out;
    }
};

// What is inside a ZIP write_zip made (deflate or stored, no comments)
std::map<std::string, Bytes> unzip(const Bytes& z) {
    std::map<std::string, Bytes> out;
    const auto le16 = [&](size_t o) { return u32(z[o] | z[o + 1] << 8); };
    size_t at = 0;
    while (at + 30 <= z.size() && rd32(z, at) == 0x04034b50u) {
        const u32 method = le16(at + 8), packed = rd32(z, at + 18), size = rd32(z, at + 22), name = le16(at + 26), extra = le16(at + 28);
        const std::string path(reinterpret_cast<const char*>(&z[at + 30]), name);
        const ByteSpan body = ByteSpan(z).subspan(at + 30 + name + extra, packed);
        out[path] = method == 8 ? gt3r::inflate_raw(body, size) : Bytes(body.begin(), body.end());
        at += 30 + name + extra + packed;
    }
    return out;
}

void manifest_disc_keys_and_paths() {
    Folder f("manifest");
    gt3r::ModInfo mod;
    mod.id = "team", mod.root = f.dir + "/mods/team";
    DiscInfo d;
    d.serial = "SCUS_974.36", d.key = "SCUS-97436", d.version = "1.00";
    const auto root = mod.root + "/campaigns/cup";
    f.put(root + "/campaign.ini", "[campaign]\nformat = 1\nid = team.cup\nname = Test\ndiscs = scus-97436, SCUS-97328@1.01\n");
    auto m = read_manifest(root, mod, d);
    CHECK(m.problem.empty() && m.matches(d));
    d.mod = DiscMod::SpecII, d.key += "-SPEC-II";
    CHECK(!m.matches(d));
    auto list = discover({mod}, d);
    CHECK(list.size() == 1 && !list[0].problem.empty());
    Manifest spec = m;
    spec.discs = {d.key};
    CHECK(spec.matches(d));
    d.key = "SCUS-97436", d.mod = DiscMod::None;
    CHECK(!spec.matches(d));
    d.key = "SCUS-97328";
    CHECK(!m.matches(d));
    d.version = "1.01";
    CHECK(m.matches(d));
    d.game = Game::Prologue;
    CHECK(!m.matches(d));
    d.game = Game::GT4;
    CHECK(!valid_id("../bad") && !valid_id("bad/name") && !valid_id("Name") && valid_id("a.test-1"));
    CHECK(!relative_asset("pictures/../../my.ini") && !relative_asset("/tmp/a.png") && !relative_asset("C:\\test"));
    CHECK(relative_asset("pictures/grey car.png"));
    const std::string header = "[campaign]\nformat = 1\nid = team.cup\ndiscs = SCUS-97328";
    f.put(mod.root + "/campaigns/clone/campaign.ini", header);
    list = discover({mod}, d);
    CHECK(list.size() == 2 && list[0].problem.starts_with("Duplicate") && list[1].problem.starts_with("Duplicate"));
    f.put(root + "/campaign.ini", header + ", *");
    CHECK(!read_manifest(root, mod, d).problem.empty());
    f.put(root + "/campaign.ini", header + ", SCUS-97328@");
    CHECK(!read_manifest(root, mod, d).problem.empty());
    f.put(root + "/campaign.ini", "[campaign]\nformat = 2\nid = team.cup\ndiscs = SCUS-97328\n");
    CHECK(!read_manifest(root, mod, d).problem.empty());
    f.put(root + "/campaign.ini", "[campaign]\nformat = 1\nid = ../club\ndiscs = SCUS-97328\n");
    CHECK(!read_manifest(root, mod, d).problem.empty());
    f.put(root + "/campaign.ini", "[campaign]\nformat = 1\nid = club\n");
    CHECK(!read_manifest(root, mod, d).problem.empty());
}

void event_prizes_are_separate_from_milestones() {
    auto catalog = std::make_shared<Catalog>();
    catalog->awards = {
        {"win.cup_0000.car", "win", "cup_0000", "car", "first", "3"},
        {"license.l0b.car", "license", "l0b", "car", "second", "-"},
        {"license.l0b.paper", "license", "l0b", "paper", "certificate", "-"},
        {"mission_1st.1-2.car", "mission_1st", "1,2", "car", "third", "-"},
        {"achievement.50.car", "achievement", "50", "car", "fourth", "-"},
    };
    Resolved c;
    c.catalog = catalog;
    auto& rules = c.rules;
    const auto& rows = catalog->awards;
    CHECK(!rows[0].milestone() && rows[1].milestone() && !rows[2].milestone() && rows[3].milestone() && rows[4].milestone());
    CHECK(!rules.includes(rows[1]) && !rules.includes(rows[3]) && !rules.includes(rows[4]));
    rules.licenses["b"] = {};
    rules.missions[mission_label(1)] = {};
    CHECK(rules.includes(rows[1]) && !rules.includes(rows[3]));
    rules.missions[mission_label(2)] = {};
    rules.disc = true;
    CHECK(rules.includes(rows[3]) && rules.includes(rows[4]));

    Event e;
    e.original = "cup_0001"; // the ticket names race 01, the win prize names group 00
    const auto original = c.prize_cars(e);
    CHECK(original.size() == 1 && original[0].car == "first" && original[0].paint == 2);
    rules.award_changes[rows[0].id] = "substitute";
    const auto changed = c.prize_cars(e);
    CHECK(changed.size() == 1 && changed[0].car == "substitute" && changed[0].paint == -1);
    CHECK(c.milestone_counts().changed == 0 && c.milestone_counts().active == 3);
    rules.award_changes[rows[1].id] = "none";
    rules.award_changes[rows[2].id] = "none";
    CHECK(c.milestone_counts().changed == 1 && c.milestone_counts().active == 2);
    rules.award_changes[rows[0].id] = "none";
    CHECK(c.prize_cars(e).empty());
    e.changes.set("event", "prize_car", "local");
    e.def.prize_cars = {{"local", 4}};
    CHECK(!e.inherits_prize(rows[0]));
    CHECK(c.prize_cars(e).front().car == "local");
    CHECK(rows[0].content == "first" && rows[0].paint() == 2);

    e.id = "cup";
    c.events.push_back(e);
    auto& bonus = rules.rewards.emplace_back();
    bonus.gate.conditions.push_back({Goal::Win, e.id});
    CHECK(c.bonus_event(bonus) == &c.events.front());
    CHECK(c.milestone_counts().custom == 0 && c.milestone_counts().active == 2);
    bonus.gate.conditions.push_back({Goal::License, "b"});
    CHECK(!c.bonus_event(bonus));
    CHECK(c.milestone_counts().custom == 1 && c.milestone_counts().active == 3);
    bonus.gate.conditions = {{Goal::Win, "missing"}};
    CHECK(!c.bonus_event(bonus) && c.milestone_counts().custom == 1);
}

void progress_counts_and_reachability() {
    Resolved c;
    c.catalog = std::make_shared<Catalog>();
    c.rules.ending = true;
    for (std::string id : {"a", "b", "show"}) {
        Event e;
        e.id = id, e.file = id + ".ini", e.hall = "beginner";
        e.optional = id == "show";
        e.rounds.push_back({"r", {}, id + ".race"});
        c.events.push_back(e);
    }
    c.events[1].gate.conditions = {{Goal::Win, "a"}};
    std::map<std::string, u32> results;
    auto now = [&]() { return progress(c, [&](const auto& label) { return results[label]; }); };
    CHECK(now().permille() == 0 && !now().allows(c.events[1].gate));
    results["a.race"] = 0x0014FF02;
    CHECK(now().permille() == 500 && now().allows(c.events[1].gate));
    results["show.race"] = 0x000AFF02;
    CHECK(now().permille() == 500 && now().points == 30);
    results["b.race"] = 0xFF02;
    CHECK(now().permille() == 1000 && now().finished(c.rules));
    c.events[0].gate.conditions = {{Goal::Win, "b"}};
    check_progression(c);
    CHECK(!c.playable() && c.error().find("Unreachable") != std::string::npos);
    c.notices.clear();
    c.events[0].gate.any = true;
    c.events[0].gate.conditions.push_back({Goal::Win, "show"});
    check_progression(c);
    CHECK(c.playable());
    c.events[0].gate.conditions.push_back({Goal::Win, "removed"});
    check_progression(c);
    CHECK(!c.playable() && c.error().find("removed") != std::string::npos);
    c.events.clear();
    CHECK(now().permille() == 0 && !now().finished(c.rules));
}

// The guide's worked example (docs/design/campaigns.md), word for word.
void worked_example() {
    Folder f("example");
    f.db.course("crx_unused"); // (rows beside the ones used)
    const std::string mod = f.dir + "/mods/club.grassroots", root = mod + "/campaigns/club.grassroots";
    f.put(mod + "/mod.ini", "[mod]\nname = Grassroots Racing\nversion = 1.0\n");
    f.put(root + "/campaign.ini", "[campaign]\nformat = 1\nid = club.grassroots\nname = Grassroots Racing\nauthor = Club Racing\n"
          "description = Buy a Civic at Honda in Japan. Win the Sunday Cup to unlock Track Tour.\nversion = 1.0\nsave_version = 1\ndiscs = SCUS-97328\n");
    f.put(root + "/progression.ini", "[progression]\npreset = open\nstarting_credits = 5200\ngarage = empty\nlicenses = none\nmissions = none\nused = none\n");
    f.put(root + "/dealers/starter.ini", "[dealer]\nid = starter\nmaker = honda\npage = new\nsource = none\ncars = civic_sir2_92, crx_sir_90\n\n"
          "[offer:civic_sir2_92]\nprice = 1600\n\n[offer:crx_sir_90]\nprice = 2500\nrequires_win = opener\n");
    f.put(root + "/events/opener.ini", "[event]\nid = opener\nsource = disc:am_sunday_0000\nhall = beginner\norder = 10\n\n[race:am_sunday_0001]\nlaps = 1\n");
    f.put(root + "/events/final.ini", "[event]\nid = final\nsource = local:tour\nhall = beginner\norder = 20\nrequires_win = opener\n");
    f.put(root + "/definitions/tour.ini", "[event]\ntitle = Track Tour\ndescription = Two short races for the club championship.\nchampionship = yes\n"
          "prizes = 2000, 1000\nbonus = 5000\nprize_cars = a112_abarth_79:0\n\n[field]\nopponents = civic_sir2_92:1, civic_sir2_92:0, civic_sir2_92:2\n\n"
          "[race1]\nid = east\ncourse = tsukuba\nlaps = 1\ncars = 3\ngrid = listed\n\n[race2]\nid = west\ncourse = mini\nlaps = 2\ncars = 3\n");

    const auto found = discover(f.mods(), f.catalog->disc);
    CHECK(found.size() == 1 && found[0].problem.empty() && found[0].name == "Grassroots Racing");
    if (found.size() != 1) return;
    const auto c = f.read(found[0]);
    if (!c->playable()) return;
    CHECK(std::all_of(c->notices.begin(), c->notices.end(), [](const auto& n) { return n.warning; })); // (what the game cannot do yet)
    CHECK(c->notices.size() == 2);
    SHOW(c);
    CHECK(c->events.size() == 2 && c->events[0].id == "opener" && c->events[1].id == "final");
    CHECK(c->rules.credits == 5200 && !c->rules.disc_garage && !c->rules.used && c->rules.ending);
    const auto& opener = c->events[0];
    const auto& final_ = c->events[1];
    CHECK(opener.rounds.size() == 2 && opener.def.races[0].laps == 1 && opener.overrides("race1", "laps") && !opener.overrides("race2", "laps"));
    CHECK(!opener.uses_original_codes() && opener.series.starts_with("am_x_c_") && opener.series.size() == 21);
    CHECK(opener.item == opener.series + "_0000" && opener.rounds[1].code == opener.series + "_0002");
    CHECK(final_.def.championship && final_.item == final_.series + "_0200" && final_.rounds[0].code == final_.series + "_0201");
    CHECK(c->record(final_.item) == "title:final" && c->record(final_.rounds[1].code) == "round:final/west");
    CHECK(final_.def.prizes[0] == 2000 && final_.def.bonus == 5000);
    const auto* dealer = c->dealer("starter");
    CHECK(dealer && dealer->cars.size() == 2 && dealer->cars[0].price == 1600 && dealer->cars[0].gate.empty() && !dealer->cars[1].gate.empty());
    const auto prize = c->prize_cars(opener);
    CHECK(prize.size() == 1 && prize[0].car == "crx_sir_90" && prize[0].paint == 0);
    // every race won once: the opening credits, the car bought, the Sunday Cup's races, the Tour and its bonus
    std::map<std::string, u32> results;
    for (const auto& [code, key] : c->records) results[key] = 0xFF02;
    const auto p = progress(*c, [&](const auto& code) { const auto key = c->record(code); return results.count(key) ? results.at(key) : 0u; });
    CHECK(p.permille() == 1000 && p.finished(c->rules));
    const long long credits = *c->rules.credits - *dealer->cars[0].price + 5 * 600 /* the disc's Sunday Cup has five races */ +
                              2 * final_.def.prizes[0] + final_.def.bonus;
    CHECK(credits == 15600);

    // the ZIP: the same campaign again from it
    std::string why;
    const auto zip = export_zip(*c, why);
    CHECK(!zip.empty() && why.empty() && export_zip(*c, why) == zip);
    const auto files = unzip(zip);
    CHECK(files.size() == 7 && files.count("club.grassroots/campaigns/club.grassroots/definitions/tour.ini"));
    CHECK(host::remove_all(f.dir + "/mods"));
    for (const auto& [name, data] : files) {
        const std::string path = f.dir + "/mods/" + name;
        CHECK(host::make_dirs(path.substr(0, path.rfind('/'))) && host::write(path, data));
    }
    const auto again = discover(f.mods(), f.catalog->disc);
    CHECK(again.size() == 1);
    if (again.size() != 1) return;
    CHECK(f.read(again[0])->fingerprint == c->fingerprint);

    // the definition's writer and reader agree
    std::string error;
    const auto def = db::parse_event(host::read_text(root + "/definitions/tour.ini").value_or(""), "tour", &error);
    CHECK(def);
    if (def) {
        const std::string text = db::format_event(*def);
        const auto back = db::parse_event(text, "tour", &error);
        CHECK(back && db::format_event(*back) == text && back->races.size() == 2 && back->field.size() == 3 && back->races[0].grid == 1);
    }
    // a child campaign inherits it
    const auto child = f.make("derived", Template::Campaign, f.read(again[0]).get());
    const auto derived = f.read(child);
    CHECK(derived->events.size() == 2 && derived->dealers.size() == 1 && derived->rules.credits == 5200);
}

void templates_and_references() {
    Folder f("template");
    const auto m = f.make("copy", Template::Disc);
    const auto c = f.read(m);
    if (!c->playable()) return;
    CHECK(c->events.size() == 3 && c->dealers.size() == 2 && c->rules.missions.size() == 3 && c->rules.licenses.size() == 2 && c->rules.transfer);
    for (const auto& e : c->events) {
        const auto* original = f.catalog->event(e.original);
        CHECK(original && e.uses_original_codes() && e.item == original->code && e.hall == original->hall);
        CHECK(host::size(m.root + "/" + e.file).value_or(10000) < 220);
    }
    CHECK(host::read_text(m.root + "/events/am_sunday_0000.ini") == event_reference("am_sunday_0000", "disc:am_sunday_0000", "beginner", 10));
    const auto zip = export_zip(*c, f.why);
    CHECK(unzip(zip).size() == 3 + 2 + 3);
    CHECK(!create(f.dir + "/mods", "copy", "Again", *f.catalog, Template::Empty, nullptr, f.why) && f.why == "A mod already uses copy.");
    CHECK(!create(f.dir + "/mods", "Bad Name", "x", *f.catalog, Template::Empty, nullptr, f.why) &&
          f.why == "Choose a name and a lower-case campaign ID.");
    const auto child = f.make("child", Template::Campaign, c.get());
    CHECK(f.read(child)->events.size() == 3 && f.read(child)->dealers.size() == 2);
    CHECK(host::remove_all(m.mod_root));
    CHECK(f.read(child, false)->error().find("copy") != std::string::npos);
}

void duplicate_cups_and_record_owners() {
    Folder f("duplicates");
    const auto m = f.make("cup", Template::Empty);
    f.put(m.root + "/events/first.ini", event_reference("am_sunday_0000", "disc:am_sunday_0000", "beginner", 1));
    f.put(m.root + "/events/copy.ini", event_reference("again", "disc:am_sunday_0000", "beginner", 2) +
          "title = Return Visit\nprize_cars = none\nrequires_win = am_sunday_0000\n[race:am_sunday_0001]\nlaps = 7\nprizes = 7400, 200\n");
    const auto c = f.read(m);
    if (!c->playable()) return;
    CHECK(c->events.size() == 2);
    const auto& one = c->events.front();
    const auto& two = c->events.back();
    CHECK(one.uses_original_codes() && !two.uses_original_codes() && two.def.title == "Return Visit");
    CHECK(two.def.races[0].laps == 7 && two.changes.get("race1", "prizes") == "7400, 200");
    CHECK(c->record(one.rounds[0].code) == "round:am_sunday_0000/am_sunday_0001");
    CHECK(c->record(two.rounds[0].code) == "round:again/am_sunday_0001");
    CHECK(c->record("usam_sunday_0001") == c->record("am_sunday_0001"));
    CHECK(c->prize_cars(two).empty() && c->prize_cars(one).size() == 1);
    CHECK(c->originals.at(two.rounds[0].code) == "am_sunday_0001");
}

void dealers_and_used_weeks() {
    Folder f("sales");
    const auto m = f.make("sales", Template::Empty);
    f.put(m.root + "/progression.ini", "[progression]\npreset = open\nused = none\nstarting_credits = 20000\n");
    f.put(m.root + "/events/opener.ini", event_reference("opener", "disc:am_sunday_0000", "beginner", 1));
    f.put(m.root + "/dealers/start.ini", dealer_reference("start", "none", "honda", "new") +
          "cars = civic_sir2_92, a112_abarth_79\n[offer:civic_sir2_92]\nprice = 1600\n[offer:a112_abarth_79]\nprice = 2500\nrequires_win = opener\n");
    f.put(m.root + "/dealers/later.ini", dealer_reference("later", "disc:alfaromeo.legendary", "alfaromeo", "legendary") + "requires_win = opener\n");
    f.put(m.root + "/used/0.ini", "[week]\nsource = none\n[offer:67]\nlot = 0\ncar = civic_sir2_92\npaint = 0\nmileage = 765\nprice = 3456\n");
    f.put(m.root + "/used/1.ini", "[week]\nsource = disc\n[offer:0]\nremove = yes\n");
    const auto c = f.read(m);
    if (!c->playable()) return;
    CHECK(c->dealer("start")->cars[0].price == 1600 && !c->dealer("start")->cars[1].gate.empty());
    CHECK(c->dealer("later")->cars.size() == 1 && !c->dealer("later")->gate.empty());
    const auto& zero = c->rules.weeks.at(0).offers;
    CHECK(zero.size() == 1 && zero[0].slot == 67 && zero[0].km == 765 && zero[0].price == 3456);
    const auto& one = c->rules.weeks.at(1).offers;
    CHECK(one.size() == 1 && one[0].slot == 1 && one[0].car == "ka_01");
    f.put(m.root + "/used/0.ini", "[week]\nsource = none\n[offer:67]\nlot = 0\ncar = civic_sir2_92\n");
    CHECK(f.read(m, false)->error().find("needs car, lot and price") != std::string::npos);
}

void private_events_and_gates() {
    Folder f("private");
    const auto m = f.make("short", Template::Empty);
    f.put(m.root + "/progression.ini", "[progression]\npreset = open\nmissions = 2\nrequired_missions = none\nlicenses = b\nstarting_credits = 3000\n"
                                       "[ending]\nrequires_win = first\n[reward:extra]\ncar = civic_sir2_92\nrequires_win = last\nrepeat = yes\n");
    f.put(m.root + "/definitions/race.ini", "[event]\ntitle = Test Cup\nprizes = 2500\nprize_cars = a112_abarth_79:0\n"
                                            "[field]\nopponents = civic_sir2_92\n[race1]\nid = race_day\ncourse = tsukuba\nlaps = 1\n");
    f.put(m.root + "/events/first.ini", event_reference("first", "local:race", "beginner", 1) + "[prize]\nrequires_win = last\n");
    f.put(m.root + "/events/last.ini", event_reference("last", "local:race", "beginner", 2) + "title = Finale\nrequires_completion = 50\nprize_cars = none\n");
    f.put(m.root + "/events/show.ini", event_reference("show", "local:race", "professional", 3) + "optional = yes\nprize_cars = none\n");
    const auto c = f.read(m);
    if (!c->playable()) return;
    std::map<std::string, u32> results;
    const auto now = [&] { return progress(*c, [&](const auto& code) { const auto k = c->record(code); return results.count(k) ? results[k] : 0u; }); };
    const auto& last = *c->event("last");
    CHECK(now().goals == 2 && now().explain(last.gate, *c) == "Reach 50%");
    results["round:first/race_day"] = 0xFF02;
    CHECK(now().permille() == 500 && now().allows(last.gate) && now().finished(c->rules));
    results["round:last/race_day"] = 0xFF02;
    CHECK(now().permille() == 1000 && now().allows(c->event("first")->prize_gate));
    CHECK(c->rules.rewards.size() == 1 && c->rules.rewards[0].repeat && c->bonus_event(c->rules.rewards[0]) == &*c->event("last"));
}

void editor_existing_win_awards() {
    Folder f("editor_prizes");
    const auto m = f.make("prizes", Template::Empty);
    const auto draft = std::make_shared<Draft>(m);
    const auto file = std::string("events/opener.ini");
    f.put(m.root + "/" + file, event_reference("opener", "disc:am_sunday_0000", "beginner", 1));
    f.put(m.root + "/events/copy.ini", event_reference("copy", "disc:am_sunday_0000", "beginner", 2));
    const std::string settings = "[progression]\npreset = open\nlicenses = none\nmissions = none\n[awards]\nwin.am_sunday_0000.car = ";
    f.put(m.root + "/progression.ini", settings + "none\n");
    auto c = f.read(m);
    if (!c->playable()) return;
    const auto open = [&] { return EventEdit::existing(draft, *c->event("opener"), *c, f.db, false); };
    auto edit = open();
    CHECK(edit.opened.prize_cars.empty());
    auto view = edit.opened;
    view.races.front().laps = 8;
    CHECK(edit.save(view, {}, {}, f.why));
    CHECK(!draft->open(file).get("event", "prize_cars"));
    CHECK(draft->undo(f.why));

    f.put(m.root + "/progression.ini", settings + "civic_sir2_92\n");
    c = f.read(m);
    edit = open();
    view = edit.opened;
    CHECK(view.prize_cars.size() == 1 && view.prize_cars[0].car == "civic_sir2_92" && view.prize_cars[0].paint == -1);
    view.prize_cars.clear();
    CHECK(edit.save(view, {}, {}, f.why));
    c = f.read(m);
    CHECK(draft->open(file).get("event", "prize_cars") == "none");
    CHECK(open().opened.prize_cars.empty());
    const auto copy = c->prize_cars(*c->event("copy"));
    CHECK(copy.size() == 1 && copy.front().car == "civic_sir2_92");
    CHECK(host::read_text(m.root + "/progression.ini") == settings + "civic_sir2_92\n");
    CHECK(c->milestone_counts().changed == 0);
    const auto child = f.make("inherited", Template::Campaign, c.get());
    const auto inherited = f.read(child);
    CHECK(inherited->prize_cars(*inherited->event("opener")).empty());
    const auto inherited_copy = inherited->prize_cars(*inherited->event("copy"));
    CHECK(inherited_copy.size() == 1 && inherited_copy.front().car == "civic_sir2_92");
}

void editor_references_and_round_ids() {
    Folder f("edit");
    const auto m = f.make("career", Template::Empty);
    const auto draft = std::make_shared<Draft>(m);
    const auto file = std::string("events/opener.ini");
    const auto original = event_reference("opener", "disc:am_sunday_0000", "beginner", 10);
    f.put(m.root + "/" + file, original);
    auto c = f.read(m);
    if (!c->playable()) return;
    auto edit = EventEdit::existing(draft, *c->event("opener"), *c, f.db, false);
    CHECK(edit.reference() && edit.original == "am_sunday_0000");
    auto view = edit.opened;
    CHECK(!view.races.front().opponents.empty() && view.races.front().laps == f.catalog->event("am_sunday_0000")->rounds.front().laps);
    CHECK(!view.title.empty() && view.prizes[0] > 0);
    view.races.front().laps = 8;
    CHECK(edit.save(view, {}, {}, f.why));
    const auto saved = host::read_text(m.root + "/" + file).value_or("");
    CHECK(saved.find("laps = 8") != saved.npos && saved.find("race:am_sunday_0001") != saved.npos);
    CHECK(saved.find("opponents") == saved.npos && saved.find("course") == saved.npos && saved.find("title") == saved.npos && saved.find("prize") == saved.npos);
    CHECK(f.read(m)->events.front().def.races.front().laps == 8);
    CHECK(draft->undo(f.why) && host::read_text(m.root + "/" + file) == original);
    auto make = EventEdit::fresh(draft, "professional", 10);
    const auto event = db::parse_event("[event]\ntitle = Circuit\n[field]\nopponents = civic_sir2_92\n"
                                       "[race1]\ncourse = tsukuba\nlaps = 1\n[race2]\ncourse = mini\nlaps = 4\n", "circuit");
    CHECK(event);
    if (!event) return;
    CHECK(make.save(*event, {}, {}, f.why));
    auto definition = draft->open(make.definition);
    definition.set("race1", "prizes", "2200, 1000");
    definition.set("race2", "prizes", "5500, 2000");
    f.put(m.root + "/" + make.definition, definition.serialize());
    c = f.read(m);
    const auto* made = c->event(make.id);
    CHECK(made && made->rounds.size() == 2 && made->hall == "professional");
    if (!made) return;
    auto again = EventEdit::existing(draft, *made, *c, f.db, true);
    CHECK(!again.reference() && again.original.empty());
    auto edited = again.opened;
    edited.races.erase(edited.races.begin());
    again.rounds.erase(again.rounds.begin());
    CHECK(again.save(edited, {}, {}, f.why));
    const auto after = f.read(m);
    const auto* changed = after->event(make.id);
    CHECK(changed && changed->rounds.size() == 1 && changed->rounds.front().id == "round2" && changed->def.races.front().course == "mini");
    CHECK(changed && changed->changes.get("race1", "prizes") == "5500, 2000");
    CHECK(draft->undo(f.why) && f.read(m)->event(make.id)->rounds.size() == 2);
    CHECK(draft->undo(f.why) && !host::exists(m.root + "/" + make.definition) && !host::exists(m.root + "/" + make.placement));
}

void editor_gates_and_stock() {
    Folder f("inheritance");
    const auto m = f.make("base", Template::Empty);
    f.put(m.root + "/events/open.ini", event_reference("open", "disc:am_sunday_0000", "beginner", 10));
    f.put(m.root + "/progression.ini", "[progression]\npreset = open\nused = none\nmissions = 1\nlicenses = b\n"
                                       "[ending]\nrequires_win = open\nrequires_license = b\n"
                                       "[reward:first]\ncar = civic_sir2_92\nrequires_win = open\n");
    f.put(m.root + "/dealers/shop.ini", dealer_reference("shop", "none", "honda", "new") +
          "cars = civic_sir2_92, a112_abarth_79\n[offer:civic_sir2_92]\nprice = 0\nrequires_win = open\n");
    f.put(m.root + "/used/0.ini", "[week]\nsource = none\n[offer:98]\nlot = 1\ncar = civic_sir2_92\nprice = 5500\nmileage = 345\nrequires_win = open\n");
    const auto c = f.read(m);
    if (!c->playable()) return;
    const auto derived = f.make("derived", Template::Campaign, c.get());
    Draft draft(derived);
    auto doc = draft.open("progression.ini");
    Gate any{true, {{Goal::Mission, mission_label(1)}, {Goal::Completion, {}, 625}, {Goal::Hall, "beginner", 1}}};
    set_gate(doc, "ending", &any);
    doc.set("reward:first", "remove", "yes");
    CHECK(draft.put("progression.ini", doc, f.why));
    auto dealer = draft.open("dealers/shop.ini");
    const auto first = f.read(derived);
    const auto* original = first->dealer("shop");
    CHECK(original);
    if (!original) return;
    set_stock(dealer, *original, {"a112_abarth_79", "ka_01"});
    CHECK(!dealer.get("dealer", "cars") && dealer.get("dealer", "remove") == "civic_sir2_92" && dealer.get("dealer", "add") == "ka_01");
    CHECK(draft.put("dealers/shop.ini", dealer, f.why));
    const auto selection = f.read(derived);
    const auto* selected = selection->dealer("shop");
    CHECK(selected && selected->cars.size() == 2 && selected->cars[1].car == "ka_01");
    if (!selected) return;
    set_stock(dealer, *selected, {"a112_abarth_79", "civic_sir2_92"});
    CHECK(!dealer.get("dealer", "cars") && !dealer.get("dealer", "remove") && !dealer.get("dealer", "add"));
    CHECK(draft.put("dealers/shop.ini", dealer, f.why));
    CHECK(f.read(derived)->dealer("shop")->cars.front().price == 0);
    set_stock(dealer, *original, {"a112_abarth_79", "civic_sir2_92"});
    CHECK(dealer.get("dealer", "cars") == "a112_abarth_79, civic_sir2_92");
    CHECK(draft.put("dealers/shop.ini", dealer, f.why));
    f.put(derived.root + "/used/0.ini", "[week]\nsource = parent\n[offer:98]\nprice = 200\n");
    auto child = f.read(derived);
    if (!child->playable()) return;
    const auto& finish = child->rules.finish;
    CHECK(finish.any && finish.conditions.size() == 3);
    Progress p;
    p.goals = 8, p.achieved = 4;
    CHECK(!p.allows(finish));
    p.achieved = 5;
    CHECK(p.allows(finish));
    CHECK(child->rules.rewards.empty());
    const auto* page = child->dealer("shop");
    CHECK(page && page->cars.size() == 2);
    if (page && page->cars.size() == 2) {
        CHECK(page->cars[0].car == "a112_abarth_79" && !page->cars[0].price);
        CHECK(page->cars[1].car == "civic_sir2_92" && page->cars[1].price == 0 && !page->cars[1].gate.empty());
    }
    const auto& rows = child->rules.weeks.at(0).offers;
    CHECK(rows.size() == 1);
    if (!rows.empty()) CHECK(rows[0].slot == 98 && rows[0].lot == 1 && rows[0].price == 200 && rows[0].km == 345 && !rows[0].gate.empty());
    Gate none;
    set_gate(doc, "ending", &none);
    CHECK(draft.put("progression.ini", doc, f.why));
    CHECK(f.read(derived)->rules.finish.empty());
    set_gate(doc, "ending", nullptr);
    CHECK(draft.put("progression.ini", doc, f.why));
    CHECK(f.read(derived)->rules.finish.conditions.size() == 2);
    CHECK(draft.undo(f.why));
    CHECK(f.read(derived)->rules.finish.empty());
    CHECK(c->rules.weeks.at(0).offers.front().price == 5500 && !c->rules.rewards.empty());
    CHECK(host::remove_all(derived.root));
    CHECK(!draft.put("progression.ini", doc, f.why) && !host::exists(derived.root));
}

void editor_paints_with_lineups() {
    Folder f("paints");
    auto m = f.make("drivers", Template::Empty);
    f.put(m.root + "/definitions/race.ini",
          "[event]\ntitle = Teams\n[field]\nopponents = civic_sir2_92:0, civic_sir2_92:1\n"
          "[race1]\nid = opening\ncourse = tsukuba\nlaps = 2\n"
          "[race2]\nid = final.heat\ncourse = tsukuba\nlaps = 1\ntime_limit = 7\nopponents = civic_sir2_92:1\n"
          "[liveries]\nfield.1 = civic_sir2_92, club/red\nfield.2 = civic_sir2_92, club/blue\nrace2.1 = civic_sir2_92, club/red\n");
    f.put(m.root + "/events/ticket.ini", event_reference("ticket", "local:race", "beginner", 10));
    auto c = f.read(m);
    if (!c->playable()) return;
    auto draft = std::make_shared<Draft>(m);
    auto edit = EventEdit::existing(draft, c->events.front(), *c, f.db, false);
    auto view = edit.opened;
    CHECK(view.field.size() == 2 && view.races.size() == 2 && view.limits.time_limit(1) == 7);
    CHECK(view.liveries.size() == 3 && !c->notices.empty()); // (this port has no liveries: each is a warning)
    view.field[0].color = 0;
    view.races[1].opponents[0].color = view.remember({"civic_sir2_92", "club/yellow", 1});
    view.limits.time_limits[1] = 0;
    CHECK(edit.save(view, {}, {}, f.why));
    auto doc = draft->open(edit.placement);
    CHECK(!doc.get("liveries", "field.1"));
    CHECK(doc.get("liveries", "field.2") == "civic_sir2_92, club/blue");
    CHECK(doc.get("liveries", "race:final.heat.1") == "civic_sir2_92, club/yellow");
    CHECK(doc.get("race:final.heat", "laps") == "1");
    auto changed = f.read(m);
    if (!changed->playable()) return;
    const auto& d = changed->events.front().def;
    CHECK(!d.paint(d.field[0].color) && d.field[0].color == 0);
    const auto* blue = d.paint(d.field[1].color);
    const auto* yellow = d.paint(d.races[1].opponents[0].color);
    CHECK(blue && blue->id == "club/blue" && yellow && yellow->id == "club/yellow");
    CHECK(d.limits.time_limit(1) == 0);
    m.liveries = {"club/yellow"};
    CHECK(f.read(m, false)->error().find("club/yellow") != std::string::npos);
}

void dependencies_and_private_export() {
    Folder f("assets");
    const auto m = f.make("club", Template::Empty);
    f.db.car("club_car", 1), f.db.course("club_track");
    f.db.cars_of_mods.list.push_back({"club_car", "cars"});
    f.db.courses_of_mods.push_back({"club_track", "Club Track", "tracks", 99});
    host::make_dirs(f.dir + "/mods/cars"), host::make_dirs(f.dir + "/mods/tracks");
    f.put(f.dir + "/mods/events/events/club_cup.ini", "[event]\ntitle = Club Cup\n[field]\nopponents = club_car:0\n"
          "[race1]\ncourse = club_track\nlaps = 2\n");
    f.put(m.root + "/definitions/unused.ini", "[event]\ntitle = Unpublished\n");
    f.put(m.root + "/pictures/test.png", "Do not export unused pictures");
    Draft draft(m);
    CHECK(draft.apply({{"events/club.ini", event_reference("cup", "mod:events/club_cup", "beginner", 10)}}, f.why));
    const auto preview = f.read(m, false);
    const std::set<std::string> required{"cars", "tracks", "events"};
    if (preview->undeclared != required) SHOW(preview);
    CHECK(preview->undeclared == required);
    CHECK(draft.link_mods(*preview, f.why));
    const auto installed = discover(f.mods(), f.catalog->disc);
    CHECK(installed.size() == 1);
    if (installed.empty()) return;
    const auto c = f.read(installed.front());
    if (!c->playable()) return;
    CHECK(c->providers == required && c->events.size() == 1);
    CHECK(c->events.front().def.races.front().course == "club_track" && c->events.front().def.field.front().label == "club_car");
    const auto files = unzip(export_zip(*c, f.why));
    CHECK(files.size() == 4);
    for (const auto& [name, data] : files) CHECK(name.ends_with(".ini") && name.find("/definitions/") == name.npos && name.find("club_cup") == name.npos);
    const auto child = f.make("child", Template::Campaign, c.get());
    CHECK(f.read(child)->undeclared.empty());
    CHECK(host::remove_all(f.dir + "/mods/tracks"));
    CHECK(f.read(installed.front(), false)->error().find("tracks") != std::string::npos);
    CHECK(draft.undo(f.why));
    CHECK(!host::exists(m.root + "/events/club.ini") && !draft.open("campaign.ini").get("campaign", "requires_mods"));
}

void rejects_bad_edits() {
    Folder f("broken");
    const auto m = f.make("broken", Template::Empty);
    CHECK(!f.read(m, false)->rules.transfer);
    const auto settings = m.root + "/progression.ini";
    const auto defaults = host::read_text(settings).value_or("");
    f.put(settings, defaults + "transfer = always\n");
    CHECK(f.read(m, false)->error().find("transfer") != std::string::npos);
    f.put(settings, defaults);
    const auto local = m.root + "/definitions/foreign.ini";
    f.put(m.root + "/events/start.ini", event_reference("start", "local:foreign", "beginner", 1));
    f.put(local, "[event]\ngame=tt\ntitle=Sprint\n[race1]\ncourse=tsukuba\nlaps=2\n");
    CHECK(f.read(m, false)->error().find("for tt") != std::string::npos);
    f.put(local, "[event]\ntitle=Tour\n[race1]\ncourse=tsukuba\nlaps=2\n[race1.car2]\nballast_kg=500\n");
    CHECK(f.read(m, false)->error().find("ballast_kg") != std::string::npos);
    const auto good = event_reference("start", "disc:am_sunday_0000", "beginner", 1);
    const auto path = m.root + "/events/start.ini";
    const auto reject = [&](const std::string& text, const std::string& field) {
        f.put(path, good + text);
        auto c = f.read(m, false);
        const bool diagnosed = std::any_of(c->notices.begin(), c->notices.end(), [&](const auto& n) {
            return !n.warning && n.file == "events/start.ini" && n.text().find(field) != std::string::npos;
        });
        if (!diagnosed) std::printf("  Expected diagnostic for %s, got %s\n", field.c_str(), c->error().c_str());
        CHECK(diagnosed);
        CHECK(export_zip(*c, f.why).empty() && !f.why.empty());
    };
    reject("requires_wn = start\n", "requires_wn");
    reject("requires_win start\n", "line ");
    reject("[prize\n", "line ");
    f.put(m.root + "/pictures/bad.png", "\x89PNG\r\n\x1a\n");
    reject("picture = pictures/bad.png\n", "Invalid PNG");
    reject("requires_win = missing\n", "missing");
    reject("requires_win = start\n", "Unreachable");
    reject("optional = never\n", "optional");
    reject("order = 2\n", "order");
    reject("prizes = 101\n", "prizes");
    reject("prize_cars = civic_sir2_92:230\n", "prize_cars");
    reject("prize_cars = civic_sir2_92\nprize_car = focus_rs_02\n", "prize_cars");
    reject("[race:no_such_round]\nlaps = 2\n", "no_such_round");
    reject("[race:am_sunday_0001]\nlaps = 100\n", "laps");
    reject("[race:am_sunday_0001]\ncourse = nowhere\n", "nowhere");
    reject("[field]\nopponents = civic_sir2_92:abc\n", "opponents");
    reject("[liveries]\nfield.1 = civic_sir2_92, team/unknown\n", "field.1");
    reject("icon = ../../outside.png\n", "icon");
    f.put(path, good);
    f.put(m.root + "/events/copy.ini", good);
    CHECK(f.read(m, false)->error().find("duplicate") != std::string::npos);
    CHECK(host::remove(m.root + "/events/copy.ini"));
    const auto parent = f.read(m);
    if (!parent->playable()) return;
    const auto child = f.make("child", Template::Campaign, parent.get());
    auto recursive = m;
    recursive.parents = {child.id};
    CHECK(f.read(recursive, false)->error().find("cycle") != std::string::npos);
}

void world_gate_and_presets() {
    Folder f("gate");
    // (a ticket in the Extreme hall too: its hall is shut only where the disc has one)
    DiscEvent extreme = f.catalog->events.back();
    extreme.code = extreme.placement = "ex_max_0000", extreme.hall = "extreme";
    extreme.rounds[0].code = extreme.rounds[0].title = "ex_max_0001";
    f.db.race("ex_max_0001", "mini", 5, 6, 9000);
    f.catalog->events.push_back(extreme);
    const auto m = f.make("world", Template::Disc);
    const auto c = f.read(m);
    const auto* world = c->event(c->rules.world);
    CHECK(world && !world->gate.empty());
    if (!world) return;
    Progress p;
    p.achieved = 25, p.goals = 100;
    CHECK(c->rules.halls.count("endurance") && p.allows(c->rules.halls.at("endurance")));
    p.achieved = 24;
    CHECK(!p.allows(c->rules.halls.at("endurance")));
    CHECK(c->rules.halls.count("extreme") && !p.allows(c->rules.halls.at("extreme")));
    p.wins.insert(c->rules.world);
    CHECK(p.allows(c->rules.halls.at("extreme")));
    Draft draft(m);
    auto doc = draft.open(world->file);
    Gate none;
    set_gate(doc, "event", &none);
    CHECK(draft.put(world->file, doc, f.why));
    auto cleared = f.read(m);
    CHECK(cleared->event(world->id) && cleared->event(world->id)->gate.empty());
    CHECK(draft.remove(world->file, f.why));
    CHECK(f.read(m, false)->error().find(world->id) != std::string::npos);
    auto rules = draft.open("progression.ini");
    rules.set("progression", "world", "am_sunday_0000");
    CHECK(draft.put("progression.ini", rules, f.why));
    CHECK(f.read(m)->rules.world == "am_sunday_0000");
}

void long_championship() {
    Folder f("long");
    const auto m = f.make("marathon", Template::Empty);
    std::string def = "[event]\ngame = gt4\ntitle = Marathon\nchampionship = yes\n";
    for (int i = 1; i <= 99; ++i) def += "[race" + std::to_string(i) + "]\ncourse = mini\nlaps = 1\n";
    def += "[race99.rules]\nspeed_pct = 96\n[race99.corner1]\nfrom_m = 40\nto_m = 150\nspeed_pct = 90\n";
    f.put(m.root + "/definitions/tour.ini", def);
    f.put(m.root + "/events/tour.ini", event_reference("tour", "local:tour", "beginner", 1));
    const auto c = f.read(m);
    if (!c->playable()) return;
    const auto* e = c->event("tour");
    CHECK(e && e->rounds.size() == 99 && e->def.races.size() == 99);
    if (!e || e->def.races.size() != 99) return;
    const auto& last = e->def.races.back().rules;
    CHECK(!e->def.races[97].rules && last && last->profile(1, 20, 0).speed == 96 && last->profile(1, 70, 0).speed == 90);
    CHECK(e->item == e->series + "_9900" && e->rounds.back().code == e->series + "_9999" && e->rounds.back().code.size() <= 31);
}

// [races] in progression.ini. GT4R checks the rows its database writes over; here the resolved values the game is told.
void race_settings() {
    Folder f("race_settings");
    const auto m = f.make("settings", Template::Empty);
    const std::string open = "[progression]\npreset = open\nmissions = none\nlicenses = disc\n";
    f.put(m.root + "/events/cup.ini", event_reference("am_sunday_0000", "disc:am_sunday_0000", "beginner", 10));
    f.put(m.root + "/events/again.ini", event_reference("again", "disc:am_sunday_0000", "beginner", 20) + "[race:am_sunday_0001]\ncars = 3\nlaps = 4\n");
    f.put(m.root + "/events/series.ini", event_reference("pr_gtworld_1000", "disc:pr_gtworld_1000", "professional", 30));
    f.put(m.root + "/events/endurance.ini", event_reference("en_long_0000", "disc:en_long_0000", "endurance", 40));
    f.put(m.root + "/events/solo.ini", event_reference("solo", "local:solo", "beginner", 50));
    f.put(m.root + "/definitions/solo.ini", "[event]\ntitle = Alone\n[field]\nopponents = civic_sir2_92\n"
                                            "[race1]\ncourse = tsukuba\nlaps = 2\ncars = 0\n"
                                            "[race2]\ncourse = tsukuba\nlaps = 3\ncars = 2\nplace = last\ntire_wear = off\n");
    f.put(m.root + "/progression.ini", open + "[races]\ncars = default\nlaps_scale = default\n");
    const auto plain = f.read(m);
    if (!plain->playable()) return;
    for (const char* id : {"am_sunday_0000", "pr_gtworld_1000", "en_long_0000"})
        CHECK(plain->event(id) && plain->event(id)->uses_original_codes() && plain->event(id)->defaults.sections().empty());

    f.put(m.root + "/progression.ini", open + "[races]\ncars = 15\nplace = 1\nlaps_scale = 2x\ntire_wear_scale = 2x\nfuel_usage_scale = 2x\n");
    const auto c = f.read(m);
    if (!c->playable()) return;
    const auto value = [](const std::shared_ptr<const Resolved>& r, const char* id, int race, const char* key) {
        return r->event(id)->defaults.get("race" + std::to_string(race), key).value_or("-");
    };
    CHECK(!c->event("am_sunday_0000")->uses_original_codes());
    for (int i : {1, 2}) {
        CHECK(value(c, "am_sunday_0000", i, "cars") == "15" && value(c, "am_sunday_0000", i, "place") == "1");
        CHECK(value(c, "am_sunday_0000", i, "laps") == "4" && value(c, "am_sunday_0000", i, "tire_wear_scale") == "2x");
    }
    CHECK(value(c, "again", 1, "cars") == "-" && c->event("again")->def.races[0].cars == 3 && c->event("again")->def.races[0].laps == 4);
    CHECK(c->event("pr_gtworld_1000")->def.races[0].laps == 6 && c->event("pr_gtworld_1000")->def.races[0].cars == 15);
    CHECK(value(c, "en_long_0000", 1, "laps") == "-" && value(c, "en_long_0000", 1, "fuel_usage_scale") == "2x");
    const auto& solo = c->event("solo")->def.races;
    CHECK(solo[0].cars == 0 && solo[0].laps == 4 && solo[0].place == 0 && solo[0].tire_wear_scale == 2);
    CHECK(solo[1].cars == 15 && solo[1].laps == 6 && solo[1].place == 1 && solo[1].wear != 0);

    const auto child = f.make("child", Template::Campaign, c.get());
    const auto inherited = f.read(child);
    if (!inherited->playable()) return;
    CHECK(inherited->event("am_sunday_0000")->def.races[0].laps == 4 && inherited->event("solo")->def.races[1].laps == 6);
    const auto progression = host::read_text(child.root + "/progression.ini").value_or("");
    f.put(child.root + "/progression.ini", progression + "\n[races]\nlaps_scale = default\n");
    const auto shorter = f.read(child);
    if (!shorter->playable()) return;
    CHECK(shorter->event("am_sunday_0000")->def.races[0].laps != 4 && shorter->event("solo")->def.races[1].laps == 3);
    CHECK(shorter->event("am_sunday_0000")->def.races[0].cars == 15);

    f.put(m.root + "/progression.ini", open + "[races]\ncars = 40\nlaps_scale = 9x\ntire_wear_scale = 3x\n");
    CHECK(f.read(m, false)->error().find("races cars") != std::string::npos);
}

// The same lists under the Online Public Test's key and Spec II's: each opens its halls its own way.
void disc_presets() {
    Folder f("presets");
    f.catalog->licenses["ib"] = {"l1b0001"};
    DiscEvent extreme = f.catalog->events.back();
    extreme.code = extreme.placement = "ex_max_0000", extreme.hall = "extreme";
    extreme.rounds[0].code = extreme.rounds[0].title = "ex_max_0001";
    f.db.race("ex_max_0001", "mini", 5, 6, 9000);
    f.catalog->events.push_back(extreme);
    auto online = std::make_shared<Catalog>(*f.catalog);
    online->disc.serial = "SCUS_974.36", online->disc.key = "SCUS-97436";
    auto spec = std::make_shared<Catalog>(*online);
    spec->disc.mod = DiscMod::SpecII, spec->disc.key = "SCUS-97436-SPEC-II";
    f.catalog = online;
    const auto beta = f.make("beta", Template::Disc);
    const auto opt = f.read(beta);
    f.catalog = spec;
    CHECK(!f.read(beta, false)->playable());
    const auto patched = f.make("spec", Template::Disc);
    const auto ii = f.read(patched);
    CHECK(!patched.matches(online->disc) && !beta.matches(spec->disc));
    if (!opt->playable() || !ii->playable()) return;
    const auto open = [](const Resolved& c, const std::string& hall, const Progress& p) {
        const auto found = c.rules.halls.find(hall);
        return found != c.rules.halls.end() && p.allows(found->second);
    };
    Progress p;
    p.achieved = 20, p.goals = 100;
    CHECK(open(*ii, "endurance", p) && !open(*opt, "endurance", p));
    p.achieved = 25;
    CHECK(open(*opt, "endurance", p));
    CHECK(!open(*ii, "extreme", p) && !open(*opt, "extreme", p));
    p.licenses.insert("ib");
    CHECK(open(*ii, "extreme", p) && !open(*opt, "extreme", p));
    p.licenses.clear();
    p.wins.insert(opt->rules.world);
    CHECK(!open(*ii, "extreme", p) && open(*opt, "extreme", p));
}

// Missions and licences chosen by number and class, with their own gates (the school's menus are the runtime's).
void missions_and_licences() {
    Folder f("school");
    const auto m = f.make("school", Template::Empty);
    f.put(m.root + "/progression.ini", "[progression]\npreset = open\nmissions = 2, 4\nlicenses = a\nrequired_licenses = all\n"
                                       "[mission:4]\nrequires_mission = 2\n[license:a]\nrequires_mission = 2\n");
    const auto c = f.read(m);
    if (!c->playable()) return;
    CHECK(c->rules.missions.size() == 2 && c->rules.missions.count("l0m0002") && c->rules.missions.count("l0m0004"));
    CHECK(c->rules.licenses.size() == 1 && c->rules.licenses.count("a") && c->rules.required_licenses.count("a"));
    std::map<std::string, u32> results;
    const auto now = [&] { return progress(*c, [&](const auto& code) { return results.count(code) ? results[code] : 0u; }); };
    CHECK(now().goals == 3 && !now().allows(c->rules.licenses.at("a")) && !now().allows(c->rules.missions.at("l0m0004")));
    results["l0m0002"] = 0xFF02;
    CHECK(now().permille() == 333 && now().allows(c->rules.licenses.at("a")) && now().allows(c->rules.missions.at("l0m0004")));
}

// What the editor imports: a picture scaled to the ticket's size and read back; SHA-256's known answer.
void pictures_and_hashes() {
    std::string error;
    const auto png = gt3r::encode_png(64, 64, std::vector<u32>(64 * 64, 0xff0000ffu));
    const auto ticket = db::mod_event_picture(png, db::kModEventIconW, db::kModEventIconH, &error);
    CHECK(ticket);
    if (ticket) {
        const auto image = gt3r::decode_png(*ticket);
        CHECK(image.width == 296 && image.height == 132 && image.rgba.front() == 0xff0000ffu);
        CHECK(gt3r::png_size(*ticket) == std::make_pair(u32(296), u32(132)));
    }
    CHECK(hash_text("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(db::mod_event_id("Sunday Cup! (mine)") == "sunday_cup_mine");
    CHECK(list_name("beginner") == "BeginnerHallEvents" && list_name("dealer:honda") == "hondaEvents" && list_name("nowhere").empty());
}

} // namespace

int main() {
    const std::pair<const char*, void (*)()> tests[] = {
#define T(name) {#name, name}
        T(manifest_disc_keys_and_paths), T(event_prizes_are_separate_from_milestones), T(progress_counts_and_reachability),
        T(worked_example), T(templates_and_references), T(duplicate_cups_and_record_owners), T(dealers_and_used_weeks),
        T(private_events_and_gates), T(editor_existing_win_awards), T(editor_references_and_round_ids), T(editor_gates_and_stock),
        T(editor_paints_with_lineups), T(dependencies_and_private_export), T(rejects_bad_edits), T(world_gate_and_presets),
        T(long_championship), T(race_settings), T(disc_presets), T(missions_and_licences), T(pictures_and_hashes),
    };
    for (const auto& [name, test] : tests) {
        const int before = failures;
        std::printf("%s\n", name);
        try {
            test();
        } catch (const std::exception& e) {
            ++failures;
            std::printf("  threw: %s\n", e.what());
        }
        std::printf("%s  %s\n", failures == before ? "PASS" : "FAIL", name);
    }
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
