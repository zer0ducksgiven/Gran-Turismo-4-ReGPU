// The disc's catalog and database against the user's own US disc: GT4_DISC, else the path given; skipped without one.
// The expected figures are GT4 Revisited's for that disc. `catalog_test <disc> <file>` also writes the lists there.
#include "hal/campaign/catalog.h"

#include "hal/campaign/core/authoring.h"
#include "hal/campaign/core/event_db.h"
#include "hal/campaign/core/file.h"
#include "hal/campaign/core/host.h"
#include "hal/campaign/core/mods.h"
#include "hal/campaign/core/progress.h"
#include "hal/campaign/core/race_events.h"
#include "disc/iso9660.h"
#include "host/log.h"

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>

// The game's log, and libchdr's reader, which the test does without (it reads .iso only).
void Log(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    std::vfprintf(stderr, fmt, a);
    std::fputc('\n', stderr);
    va_end(a);
}
bool IsoImage::OpenChd(void*) { return false; }
bool IsoImage::ReadChd(uint64_t, void*, size_t) { return false; }
void IsoImage::ChdClose::operator()(Chd*) const {}

using namespace camp::gt4r;
using namespace camp::gt4r::campaign;
using camp::gt4r::u32;
namespace gt3r = camp::gt3r;

static int checks, failures;
#define CHECK(x) (++checks, (x) ? (void)0 : (void)(++failures, std::printf("  FAIL line %d: %s\n", __LINE__, #x)))
#define EQ(a, b) (++checks, (long long)(a) == (long long)(b) ? (void)0 : (void)(++failures, std::printf("  FAIL line %d: %s = %lld, not %lld\n", __LINE__, #a, (long long)(a), (long long)(b))))

static double since(std::chrono::steady_clock::time_point t) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
}

static void dump(const Catalog& c, GameDb& db, const char* path) {
    FILE* f = std::fopen(path, "w");
    if (!f) return;
    std::fprintf(f, "disc %s %s %s %s\nworld %s\n", c.disc.serial.c_str(), c.disc.version.c_str(), c.disc.key.c_str(), c.disc.digest.c_str(), c.world.c_str());
    for (const Hall& h : c.halls) std::fprintf(f, "hall %s %s %s [%s]\n", h.id.c_str(), h.list.c_str(), h.header.c_str(), h.title.c_str());
    for (const DiscEvent& e : c.events) {
        std::fprintf(f, "event %s %s %s [%s] %s%s\n", e.placement.c_str(), e.code.c_str(), e.hall.c_str(), e.title.c_str(), e.championship ? "championship " : "", e.level.c_str());
        for (const DiscRound& r : e.rounds) {
            std::fprintf(f, "  %s %s [%s] laps %d min %d grid %d licence %d prizes", r.code.c_str(), r.course.c_str(), r.title.c_str(), r.laps, r.minutes, r.grid, r.license);
            for (u32 p : r.prizes) std::fprintf(f, " %u", p);
            std::fputc('\n', f);
        }
    }
    for (const Stock& s : c.stock) std::fprintf(f, "stock %s %zu\n", s.id().c_str(), s.cars.size());
    for (const Award& a : c.awards) std::fprintf(f, "award %s | %s | %s | %s%s\n", a.id.c_str(), a.content.c_str(), a.extra.c_str(), a.kind.c_str(), a.milestone() ? " milestone" : "");
    for (const auto& [id, tests] : c.licenses) std::fprintf(f, "licence %s %zu\n", id.c_str(), tests.size());
    for (const auto& [id, name] : c.missions) std::fprintf(f, "mission %s %s\n", id.c_str(), name.c_str());
    for (const auto& [id, name] : c.courses) std::fprintf(f, "course %s %s\n", id.c_str(), name.c_str());
    for (const CarInfo& car : db.car_info()) {
        std::fprintf(f, "car %s | %s | %s (%s) %s %d Cr %u%s |", car.label.c_str(), car.name.c_str(), car.maker.c_str(), car.maker_key.c_str(), car.country.c_str(), car.year, car.price, car.for_sale ? "" : " not for sale");
        for (const CarPaint& p : db.paints(car.label)) std::fprintf(f, " %s #%02x%02x%02x;", p.name.c_str(), p.rgb[0], p.rgb[1], p.rgb[2]);
        std::fputc('\n', f);
    }
    for (const auto& [name, labels] : db.course_lists()) std::fprintf(f, "list %s %zu\n", name.c_str(), labels.size());
    for (int week : {0, 50, 99}) {
        const auto offers = c.used_week(week);
        std::fprintf(f, "week %d %zu:", week, offers.size());
        for (const auto& o : offers) std::fprintf(f, " %d:%s/%d", o.slot, o.car.c_str(), o.paint);
        std::fputc('\n', f);
    }
    std::fclose(f);
}

static void put(const std::string& file, const std::string& text) {
    host::make_dirs(file.substr(0, file.rfind('/')));
    CHECK(put_text(file, text));
}

int main(int argc, char** argv) {
    const char* env = std::getenv("GT4_DISC");
    const std::string disc = argc > 1 && *argv[1] ? argv[1] : env ? env : "";
    if (disc.empty() || !gt3r::host_path_exists(disc)) {
        std::printf("catalog: no disc image, skipped\n");
        return 0;
    }
    auto start = std::chrono::steady_clock::now();
    const auto c = Catalog::read(disc);
    const double read_time = since(start);
    start = std::chrono::steady_clock::now();
    auto db = GameDb::open(disc, "");
    const double open_time = since(start);
    std::printf("Catalog::read %.2f s, GameDb::open %.2f s\n", read_time, open_time);
    CHECK(read_time + open_time < 3.0);

    EQ(c->disc.key == "SCUS-97328", 1);
    CHECK(c->disc.version == "1.01" && c->disc.serial == "SCUS_973.28" && c->disc.region == "us");
    CHECK(c->disc.digest == "878407142121eb90"); // GT4 Revisited's for this release: the same bytes are hashed

    EQ(c->events.size(), 143);
    size_t races = 0;
    for (const auto& e : c->events) races += e.rounds.size();
    EQ(races, 522);
    EQ(c->stock.size(), 118);
    size_t milestones = 0;
    for (const auto& a : c->awards) milestones += a.milestone();
    EQ(milestones, 23);
    EQ(c->missions.size(), 34);
    EQ(c->licenses.size(), 6);
    std::map<std::string, int> per;
    for (const auto& e : c->events) ++per[e.hall.starts_with("dealer:") ? "one-make" : e.hall];
    EQ(per["beginner"], 8);
    EQ(per["professional"], 9);
    EQ(per["extreme"], 7);
    EQ(per["japanese"], 6);
    EQ(per["american"], 4);
    EQ(per["european"], 11);
    EQ(per["rally"], 33);
    EQ(per["endurance"], 16);
    EQ(per["one-make"], 49);
    CHECK(c->world.starts_with("pr_gtworld_"));
    CHECK(c->courses.at("sarthe24") == "Circuit de la Sarthe I" && c->courses.at("tsukuba") == "Tsukuba Circuit");
    for (const auto& h : c->halls) CHECK(!h.title.empty() && !list_name(h.id).empty() && list_name(h.id) == h.list);
    for (const auto& e : c->events) {
        CHECK(c->hall(e.hall) && e.title != e.code);
        for (const auto& r : e.rounds) CHECK(c->courses.count(r.course) && r.grid > 0 && r.title != r.course && (r.laps > 0 || r.minutes > 0) && r.prizes.size() == 6);
    }
    for (const auto& s : c->stock)
        for (const auto& car : s.cars) CHECK(c->cars.count(car));
    for (const auto& a : c->awards)
        if (a.type == "car" && !a.removed()) CHECK(c->cars.count(a.content));
    int offers = 0;
    for (int week = 0; week < 100; ++week) {
        const auto stock = c->used_week(week);
        offers += int(stock.size());
        for (const auto& o : stock) CHECK(c->cars.count(o.car) && o.slot >= 0 && o.slot < 240);
    }
    CHECK(offers > 0);
    std::printf("cars %zu, courses %zu, awards %zu, used offers in 100 weeks %d\n", c->cars.size(), c->courses.size(), c->awards.size(), offers);

    // The database
    CHECK(db->table("RACE") && db->table("ENEMY_CARS") && db->table("COURSE") && db->table("ALLOW_ENTRY"));
    for (const char* name : {"RACE", "ENEMY_CARS", "COURSE", "GENERIC_CAR", "DEFAULT_PARTS", "DEFAULT_PARAM"}) CHECK(db->labels(name) && !db->labels(name)->entries.empty());
    EQ(db->cars().size(), c->cars.size());
    EQ(db->car_info().size(), c->cars.size());
    CHECK(!db->courses().empty() && db->problems().empty());
    {
        const db::RaceEvents events(*db);
        const auto race = db::find_event(events, c->events.front().rounds.front().code, "us");
        CHECK(race && !events.pool(*race).empty() && !events.pool(*race).front().car.empty());
        const auto car = db->cars().front();
        CHECK(car.paints > 0 && !car.model.empty());
        CHECK(db->car_file(car.id).has_value());
    }
    int colours = 0, unnamed = 0, makerless = 0;
    for (const auto& car : db->car_info()) {
        for (const auto& p : db->paints(car.label)) ++colours, unnamed += p.name.starts_with("Color ");
        makerless += car.maker.empty();
    }
    std::printf("colours %d (unnamed %d), cars without a maker %d\n", colours, unnamed, makerless);
    CHECK(unnamed * 10 < colours && makerless == 0);

    // The disc as a campaign: resolves, and its goals are counted
    std::string dir = gt3r::utf8_of(std::filesystem::temp_directory_path() / "gt4_catalog_test");
    for (char& ch : dir)
        if (ch == '\\') ch = '/';
    host::remove_all(dir);
    host::make_dirs(dir + "/mods");
    std::string why;
    const auto made = create(dir + "/mods", "whole_disc", "Whole disc", *c, Template::Disc, nullptr, why);
    CHECK(made);
    if (made) {
        const auto mods = gt3r::scan_mods(dir + "/mods", c->disc.key, c->disc.serial);
        const auto r = resolve(*made, c, mods, *db);
        if (!r->playable()) std::printf("  %s\n", r->error().c_str());
        for (const auto& n : r->notices) std::printf("  notice: %s\n", n.text().c_str());
        CHECK(r->playable());
        const Progress p = progress(*r, [](const std::string&) { return 0u; });
        EQ(p.goals, 589);
    }

    // With mods: a car, a maker and a track in the database and the pickers' lists, not in the disc's
    const std::string mods = dir + "/mods2";
    const std::string donor = c->stock.front().cars.front();
    put(mods + "/mine/mod.ini", "[mod]\nname = Mine\nversion = 1\n");
    put(mods + "/mine/makers/testworks.ini", "[maker]\nname = Testworks\ncountry = US\n");
    put(mods + "/mine/cars/test_car.ini", "[car]\nlabel = test_car\nname = Testworks One\ndonor = " + donor + "\nmaker = testworks\nprice = 1234\n");
    put(mods + "/mine/courses/test_track.ini", "[course]\nname = Test Track\nbase = tsukuba\n");
    start = std::chrono::steady_clock::now();
    auto with = GameDb::open(disc, mods);
    std::printf("GameDb::open with mods %.2f s\n", since(start));
    for (const auto& p : with->problems()) std::printf("  problem: %s\n", p.c_str());
    EQ(with->cars().size(), c->cars.size() + 1);
    CHECK(with->mod_cars().def("test_car") && with->mod_cars().def("test_car")->mod == "mine");
    CHECK(with->mod_makers().by_key("testworks"));
    CHECK(with->labels("GENERIC_CAR")->id("test_car"));
    CHECK(with->mod_courses().size() == 1 && with->course_name("test_track") == "Test Track");
    CHECK(with->labels("COURSE")->id("test_track") && !with->table("COURSE")->row(with->mod_courses().front().id).empty());
    bool found = false;
    for (const auto& car : with->car_info())
        if (car.label == "test_car") {
            found = true;
            CHECK(car.name == "Testworks One" && car.maker == "Testworks" && car.mod == "mine");
            std::printf("mod car: %s, %s, Cr %u, %zu colours\n", car.name.c_str(), car.maker.c_str(), car.price, with->paints(car.label).size());
        }
    CHECK(found);
    CHECK(!Catalog::read(disc)->cars.count("test_car"));
    host::remove_all(dir);

    if (argc > 2) dump(*c, *db, argv[2]);
    std::printf("catalog: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
