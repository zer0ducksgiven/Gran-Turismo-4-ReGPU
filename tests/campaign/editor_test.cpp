// The campaign editor helper without a disc: protocol lines in, views and written INI files checked, over the
// hand-made catalog of core_test.cpp. With a folder argument, the folder is kept.
#include "hal/campaign/core/host.h"
#include "hal/campaign/editor/server.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>

using namespace camp;
using namespace camp::gt4r;
using namespace camp::gt4r::campaign;
using camp::json::Value;

namespace {

int failures = 0, checks = 0;
#define CHECK(x) (++checks, (x) ? (void)0 : (void)(++failures, std::printf("  FAIL line %d: %s\n", __LINE__, #x)))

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

// What the launcher does: requests, and the view it last got.
struct Client {
    std::string dir;
    std::unique_ptr<Server> server;
    Value view;
    int id = 0;
    std::string last;

    explicit Client(const std::string& name) {
        dir = gt3r::utf8_of(std::filesystem::temp_directory_path() / ("gt4_editor_test_" + name));
        std::replace(dir.begin(), dir.end(), '\\', '/');
        host::remove_all(dir);
        host::make_dirs(dir + "/mods");
        restart();
    }
    ~Client() { host::remove_all(dir); }
    void restart() {
        server = std::make_unique<Server>(dir + "/mods", [](const std::string& mods) {
            DiscData d;
            auto c = catalogue();
            d.catalog = c;
            d.mods = gt3r::scan_mods(mods, c->disc.key, c->disc.serial);
            auto db = std::make_shared<FakeDb>(database());
            d.db = db;
            d.cars = {{"civic_sir2_92", "Honda CIVIC SiR \xC2\xB7 '92", "Honda", "honda", 1992, 18000},
                      {"crx_sir_90", "Honda CR-X SiR", "Honda", "honda", 1990, 16000},
                      {"a112_abarth_79", "Autobianchi A112", "Autobianchi", "autobianchi", 1979, 9000},
                      {"ka_01", "Ford Ka", "Ford", "ford", 2001, 8000},
                      {"focus_rs_02", "Ford Focus RS", "Ford", "ford", 2002, 30000}};
            d.paints = [](const std::string&) {
                return std::vector<CarCatalog::Paint>{{"White", {255, 255, 255}, 0, false}, {"Red", {200, 0, 0}, 1, false}};
            };
            return d;
        });
    }

    Value send(const std::string& line) {
        last = server->handle(line);
        auto reply = json::parse(last);
        CHECK(reply && reply->type == Value::Type::Object);
        if (!reply) return {};
        if (const auto* v = reply->get("view")) view = *v;
        return *reply;
    }
    Value cmd(const std::string& name, Value args = Value::object()) {
        Value r = Value::object().add("id", ++id).add("cmd", name);
        for (auto& m : args.members) r.members.push_back(m);
        return send(r.dump());
    }
    bool ok(const Value& r) { return r.get("ok") && r.get("ok")->b; }

    static std::string text_of(const Value& o, const char* key) {
        const auto* v = o.get(key);
        return v && v->type == Value::Type::String ? v->s : std::string();
    }
    std::string page() const { return text_of(view, "page"); }
    std::string title() const { return text_of(view, "title"); }
    std::string note() const {
        const auto* n = view.get("note");
        return n && n->type == Value::Type::Object ? text_of(*n, "text") : std::string();
    }
    int rev() const { return int(view.get("rev")->n); }
    const std::vector<Value>& rows() const { return view.get("rows")->items; }
    // The first row whose label is `label` (or starts with it).
    int row(const std::string& label) const {
        for (size_t i = 0; i < rows().size(); ++i)
            if (text_of(rows()[i], "label") == label && text_of(rows()[i], "kind") != "heading") return int(i);
        for (size_t i = 0; i < rows().size(); ++i)
            if (text_of(rows()[i], "label").starts_with(label) && text_of(rows()[i], "kind") != "heading") return int(i);
        return -1;
    }
    std::string value(const std::string& label) const {
        const int i = row(label);
        return i < 0 ? "(no row)" : text_of(rows()[size_t(i)], "value");
    }
    Value on(const std::string& name, const std::string& label, Value extra = Value::object()) {
        const int i = row(label);
        if (i < 0) {
            ++failures;
            std::printf("  no row \"%s\" on %s \"%s\": %s\n", label.c_str(), page().c_str(), title().c_str(), view.dump().c_str());
            return {};
        }
        Value args = Value::object().add("rev", rev()).add("row", i);
        for (auto& m : extra.members) args.members.push_back(m);
        return cmd(name, std::move(args));
    }
    void press(const std::string& label) { CHECK(ok(on("press", label))); }
    void choose(const std::string& label, const std::string& option) {
        const int i = row(label);
        int at = -1;
        if (i >= 0)
            if (const auto* options = rows()[size_t(i)].get("options"))
                for (size_t k = 0; k < options->items.size(); ++k)
                    if (options->items[k].s == option) at = int(k);
        if (at < 0) {
            ++failures;
            std::printf("  no option \"%s\" of \"%s\" on %s\n", option.c_str(), label.c_str(), page().c_str());
            return;
        }
        CHECK(ok(on("choose", label, Value::object().add("option", at))));
    }
    void text(const std::string& value) { CHECK(ok(cmd("text", Value::object().add("value", value)))); }
    void answer(bool yes) { CHECK(ok(cmd("answer", Value::object().add("yes", yes)))); }
    void back() { CHECK(ok(cmd("back"))); }
    // Back to a page of this kind.
    void to(const std::string& kind) {
        for (int i = 0; i < 12 && page() != kind; ++i) back();
        CHECK(page() == kind);
    }
    void expect(const std::string& kind, int line) {
        ++checks;
        if (page() != kind) ++failures, std::printf("  FAIL line %d: page %s \"%s\" (%s), not %s\n", line, page().c_str(), title().c_str(), note().c_str(), kind.c_str());
    }

    std::string root(const std::string& campaign = "my_campaign") const { return dir + "/mods/" + campaign + "/campaigns/" + campaign; }
    std::string file(const std::string& rel, const std::string& campaign = "my_campaign") const {
        return host::read_text(root(campaign) + "/" + rel).value_or("(none)");
    }
    bool has(const std::string& rel, const std::string& line, const std::string& campaign = "my_campaign") const {
        const std::string text = file(rel, campaign);
        const bool found = text.find(line) != std::string::npos;
        if (!found) std::printf("  %s:\n%s\n", rel.c_str(), text.c_str());
        return found;
    }
};
#define PAGE(c, kind) (c).expect(kind, __LINE__)

void create_and_protocol() {
    Client c("protocol");
    // Refusals first: each line gets exactly one reply.
    CHECK(c.server->handle("nonsense").starts_with("{\"id\":null,\"ok\":false"));
    CHECK(c.server->handle("[1]").starts_with("{\"id\":null,\"ok\":false"));
    CHECK(c.server->handle(std::string(100, '[')).starts_with("{\"id\":null,\"ok\":false"));
    CHECK(c.server->handle("{\"id\":\"a\",\"cmd\":\"dance\"}") == "{\"id\":\"a\",\"ok\":false,\"error\":\"Unknown command.\"}");
    CHECK(c.server->handle("{\"id\":3}").starts_with("{\"id\":3,\"ok\":false"));
    CHECK(c.ok(c.cmd("view")));
    PAGE(c, "Create"); // no campaigns: New campaign at once
    CHECK(c.title() == "New campaign" && c.view.get("submit")->n == double(c.row("Create and edit campaign")));
    CHECK(c.value("Required disc") == "SCUS-97328" && c.value("Mod folder") == "mods/my_campaign");
    CHECK(c.view.get("details")->items.size() > 3);
    const int rev = c.rev();
    CHECK(c.ok(c.cmd("view")) && c.rev() == rev);
    CHECK(!c.ok(c.cmd("text", Value::object().add("value", "x"))));
    CHECK(!c.ok(c.cmd("answer", Value::object().add("yes", true))));
    CHECK(!c.ok(c.cmd("press", Value::object().add("rev", rev))));
    // A stale revision does nothing.
    CHECK(c.ok(c.cmd("press", Value::object().add("rev", rev - 1).add("row", c.row("Name")))));
    CHECK(c.view.get("field")->type == Value::Type::Null);
    const auto focus = c.on("focus", "Name");
    CHECK(c.ok(focus) && focus.get("details") && focus.get("hint") && !focus.get("view") && c.rev() == rev);
    c.press("Name");
    CHECK(c.view.get("field")->type == Value::Type::Object && c.text_of(*c.view.get("field"), "text") == "My campaign");
    // Rows wait while a field is up.
    CHECK(c.ok(c.cmd("press", Value::object().add("rev", c.rev()).add("row", c.row("Campaign ID")))));
    CHECK(c.text_of(*c.view.get("field"), "label") == "Campaign name");
    c.text("Caf\xC3\xA9 \"Cup\" \\ 1");
    CHECK(c.value("Name") == "Caf\xC3\xA9 \"Cup\" \\ 1" && c.value("Campaign ID") == "caf_cup_1");
    c.press("Campaign ID");
    c.text("Bad Name");
    CHECK(c.note() == "Use lower-case letters, numbers, dots, underscores or hyphens.");
    // \u escapes, a surrogate pair and a cancelled field
    c.press("Name");
    CHECK(c.ok(c.send("{\"id\":9,\"cmd\":\"text\",\"value\":\"A \\u00e9 \\ud83d\\ude97\"}")));
    CHECK(c.value("Name") == "A \xC3\xA9 \xF0\x9F\x9A\x97");
    c.press("Name");
    CHECK(c.ok(c.cmd("text", Value::object().add("value", Value()))));
    CHECK(c.value("Name") == "A \xC3\xA9 \xF0\x9F\x9A\x97");
    c.press("Name");
    c.text("");
    CHECK(c.note() == "Choose a campaign name.");
    // Triangle on the first page leaves; the next view starts again.
    c.back();
    CHECK(c.view.get("closed")->b);
    CHECK(c.ok(c.cmd("view")) && !c.view.get("closed")->b);
    PAGE(c, "Create");
}

void events_and_races() {
    Client c("events");
    c.cmd("view");
    c.press("Create and edit campaign");
    PAGE(c, "Overview");
    CHECK(c.title() == "Edit campaign" && c.note().empty());
    CHECK(c.value("Events") == "3 events" && c.value("Dealers") == "2 stock lists" && c.value("Progression") == "Disc rules");
    CHECK(c.value("Check campaign") == "Ready" || c.value("Check campaign") == "Warnings");
    CHECK(c.row("Undo last change") < 0);
    CHECK(c.has("campaign.ini", "id = my_campaign") && c.has("events/am_sunday_0000.ini", "source = disc:am_sunday_0000"));
    CHECK(host::exists(c.dir + "/mods/my_campaign/mod.ini"));

    c.press("Events");
    PAGE(c, "Halls");
    CHECK(c.value("Beginner Hall") == "1 event" && c.value("Extreme Hall") == "Empty");
    c.press("Beginner Hall");
    PAGE(c, "Hall");
    c.press("1. Title of am_sunday_0000");
    PAGE(c, "Event");
    CHECK(c.value("Prizes") == "Honda CR-X SiR");
    CHECK(c.text_of(c.rows()[size_t(c.row("Prizes"))], "other") == "Add bonus car");
    c.press("Race 1");
    PAGE(c, "Round");
    c.press("Laps");
    CHECK(c.view.get("field")->get("numeric")->b);
    c.text("100");
    CHECK(c.note() == "Enter a number from 1 to 99.");
    c.press("Laps");
    c.text("7");
    CHECK(c.note() == "Saved" && c.value("Laps") == "7");
    CHECK(c.has("events/am_sunday_0000.ini", "laps = 7"));
    c.press("2nd place");
    c.text("150");
    CHECK(c.note() == "Choose a multiple of 100 credits.");
    c.press("1st place");
    c.text("12300");
    CHECK(c.value("1st place") == "12,300 Cr." && c.has("events/am_sunday_0000.ini", "prizes = 12300, "));
    c.press("Reset this race");
    CHECK(c.value("Laps") == "2" && c.file("events/am_sunday_0000.ini").find("laps") == std::string::npos);
    c.back();
    PAGE(c, "Event");
    CHECK(c.row("Undo last change") >= 0);
    c.press("Undo last change");
    CHECK(c.note() == "Previous change undone." && c.has("events/am_sunday_0000.ini", "laps = 7"));
    c.choose("Completion", "Optional");
    CHECK(c.has("events/am_sunday_0000.ini", "optional = yes"));
    c.choose("Prize car frequency", "Every win");
    CHECK(c.has("events/am_sunday_0000.ini", "repeat = yes"));
    c.press("Review and reset changes");
    PAGE(c, "Overrides");
    CHECK(c.row("Reset all event settings") >= 0);
    c.press("Reset all event settings");
    CHECK(c.file("events/am_sunday_0000.ini").find("laps") == std::string::npos);
    c.back();

    // Duplicate, move, remove
    c.press("Duplicate event");
    CHECK(c.note() == "Editing the duplicate. Results and awards are separate.");
    CHECK(c.has("events/am_sunday_0000_copy.ini", "id = am_sunday_0000_copy"));
    CHECK(c.row("Position in hall") >= 0);
    c.choose("Position in hall", "1");
    CHECK(c.has("events/am_sunday_0000_copy.ini", "order = 10") && c.has("events/am_sunday_0000.ini", "order = 20"));
    c.press("Hall");
    PAGE(c, "Pick");
    CHECK(c.title() == "Move to hall" && c.view.get("selected")->n == 1);
    c.press("Search");
    c.text("extreme");
    c.press("Extreme Hall");
    PAGE(c, "Hall");
    CHECK(c.has("events/am_sunday_0000_copy.ini", "hall = extreme"));
    c.to("Halls");
    CHECK(c.value("Extreme Hall") == "1 event");
    c.press("Extreme Hall");
    c.press("1. Title of am_sunday_0000");
    c.press("Remove from campaign");
    CHECK(c.view.get("question")->type == Value::Type::Object);
    CHECK(c.text_of(*c.view.get("question"), "title") == "Remove event?" && c.text_of(*c.view.get("question"), "yes") == "Remove");
    c.answer(false);
    CHECK(host::exists(c.root() + "/events/am_sunday_0000_copy.ini"));
    c.press("Remove from campaign");
    c.answer(true);
    PAGE(c, "Hall");
    CHECK(!host::exists(c.root() + "/events/am_sunday_0000_copy.ini") && c.row("Empty hall") >= 0);

    // Add one from the disc
    c.press("Add existing event");
    PAGE(c, "Sources");
    c.press("From this disc");
    PAGE(c, "Pick");
    CHECK(c.title() == "Disc events");
    c.press("Title of en_long_0000");
    PAGE(c, "Hall");
    CHECK(c.note() == "Event added to Extreme Hall." && c.row("1. Title of en_long_0000") >= 0);
    CHECK(c.view.get("selected")->n == double(c.row("1. Title of en_long_0000")));

    // Race settings for all events
    c.to("Halls");
    c.choose("Laps", "3x");
    CHECK(c.has("progression.ini", "laps_scale = 3x"));
    c.choose("Starting place", "Pole");
    CHECK(c.has("progression.ini", "place = 1"));
    c.choose("Starting place", "Event's own");
    CHECK(c.file("progression.ini").find("place") == std::string::npos);

    // Gates
    c.press("Beginner Hall");
    c.press("Hall requirements");
    PAGE(c, "Gate");
    c.press("Earn a license");
    c.press("License B");
    PAGE(c, "Gate");
    CHECK(c.has("progression.ini", "[hall:beginner]") && c.has("progression.ini", "requires_license = b"));
    c.press("Completion");
    CHECK(c.text_of(*c.view.get("field"), "text") == "50");
    c.text("101");
    CHECK(c.note() == "Use 0 to 100 and at most one decimal place.");
    c.press("Completion");
    c.text("12.5");
    CHECK(c.has("progression.ini", "requires_completion = 12.5"));
    c.choose("Match", "Any condition");
    CHECK(c.has("progression.ini", "require = any"));
    c.back();
    CHECK(c.value("Hall requirements") == "Either condition");
}

void dealers_used_progression() {
    Client c("dealers");
    c.cmd("view");
    c.press("Create and edit campaign");
    c.press("Dealers");
    PAGE(c, "Dealers");
    c.press("Honda  /  New cars");
    PAGE(c, "Dealer");
    CHECK(c.value("Honda CR-X SiR") == "16,000 Cr. (list)");
    c.press("Add car");
    PAGE(c, "CarPicker");
    CHECK(c.title() == "Add car");
    c.press("Ford");
    c.press("Ford Ka");
    PAGE(c, "Dealer");
    CHECK(c.note() == "Saved" && c.has("dealers/honda_new.ini", "add = ka_01"));
    c.press("Add car");
    c.press("All cars");
    c.press("Ford Ka");
    CHECK(c.note() == "That car is on this list.");
    c.press("Ford Ka");
    PAGE(c, "Offer");
    c.press("Price");
    c.text("4200");
    CHECK(c.value("Price") == "4,200 Cr." && c.has("dealers/honda_new.ini", "price = 4200"));
    c.choose("Position", "1");
    CHECK(c.has("dealers/honda_new.ini", "cars = ka_01, "));
    c.press("Remove from stock");
    PAGE(c, "Dealer");
    CHECK(c.row("Ford Ka") < 0);
    c.press("Remove stock list");
    c.answer(true);
    PAGE(c, "Dealers");
    CHECK(c.row("Honda  /  New cars") < 0);
    c.press("Add stock list");
    c.press("Honda  /  New cars");
    PAGE(c, "Dealer");

    c.to("Dealers");
    c.press("Weekly used cars");
    PAGE(c, "Used");
    CHECK(c.value("Week 1 ") == "Disc" && c.rows().size() > 100);
    c.press("Week 1    Days 1 to 7");
    PAGE(c, "Week");
    c.press("Add used car");
    c.press("Early 1990s");
    PAGE(c, "CarPicker");
    c.press("Ford");
    c.press("Ford Focus RS");
    CHECK(c.page() == "CarPicker"); // its colours
    c.press("Red");
    PAGE(c, "UsedOffer");
    CHECK(c.has("used/0.ini", "car = focus_rs_02") && c.has("used/0.ini", "paint = 1") && c.has("used/0.ini", "price = 30000") &&
          c.has("used/0.ini", "lot = 1") && c.has("used/0.ini", "[offer:80]") && c.has("used/0.ini", "source = disc"));
    c.press("Mileage");
    c.text("45000");
    CHECK(c.has("used/0.ini", "mileage = 45000"));
    c.press("Remove offer");
    PAGE(c, "Week");
    CHECK(c.file("used/0.ini").find("focus") == std::string::npos);
    c.press("Replace week");
    c.press("Empty all three lots");
    CHECK(c.value("Starting stock") == "Empty" && c.has("used/0.ini", "source = none"));

    c.to("Overview");
    c.press("Progression");
    PAGE(c, "Progression");
    c.press("Starting credits");
    c.text("25000");
    CHECK(c.value("Starting credits") == "25,000 Cr." && c.has("progression.ini", "starting_credits = 25000"));
    c.choose("Starting garage", "Empty");
    CHECK(c.has("progression.ini", "garage = empty"));
    c.choose("Show ending", "Off");
    CHECK(c.has("progression.ini", "ending = no") && c.row("Finish campaign") < 0);
    c.press("Licenses");
    PAGE(c, "Licenses");
    c.choose("License B", "Required");
    CHECK(c.has("progression.ini", "required_licenses = b"));
    c.press("    Requirements");
    PAGE(c, "Gate");
    c.to("Progression");
    c.press("Driving missions");
    c.press("Set all");
    c.press("Off");
    CHECK(c.has("progression.ini", "missions = none"));
    c.to("Progression");
    c.press("Milestone rewards");
    PAGE(c, "Milestones");
    c.press("Add milestone reward");
    c.press("Ford");
    c.press("Ford Focus RS");
    c.press("White");
    PAGE(c, "Reward");
    CHECK(c.has("progression.ini", "[reward:reward_1]") && c.has("progression.ini", "car = focus_rs_02"));
    c.choose("Color", "Red");
    CHECK(c.has("progression.ini", "paint = 1"));
    c.choose("Frequency", "Repeat");
    CHECK(c.has("progression.ini", "repeat = yes"));
    c.press("Requirements");
    c.press("Win an event");
    c.press("Title of am_sunday_0000");
    CHECK(c.has("progression.ini", "requires_win = am_sunday_0000"));
}

void check_export_templates() {
    Client c("export");
    c.cmd("view");
    c.press("Create and edit campaign");
    c.press("Campaign details");
    PAGE(c, "Settings");
    c.press("Author");
    c.text("Somebody");
    CHECK(c.has("campaign.ini", "author = Somebody"));
    c.press("Save version");
    c.text("2");
    CHECK(c.view.get("question")->type == Value::Type::Object);
    c.answer(true);
    CHECK(c.has("campaign.ini", "save_version = 2"));
    c.press("Supported discs");
    c.text("SCUS-97436");
    CHECK(c.note() == "Keep the current disc in the list while editing.");
    c.back();
    c.press("Review changes");
    PAGE(c, "Summary");
    CHECK(c.row("Disc events") >= 0);
    c.back();
    c.press("Check campaign");
    PAGE(c, "Check");
    CHECK(c.value("Status") == "Ready to play");
    c.back();
    c.press("Export ZIP");
    const auto* file = c.view.get("file");
    CHECK(file && c.text_of(*file, "mode") == "save" && c.text_of(*file, "name") == "my_campaign.zip");
    CHECK(c.note() == "Choose where to save the ZIP.");
    CHECK(c.ok(c.cmd("file", Value::object().add("path", c.dir + "/out.zip"))));
    CHECK(c.note() == "Exported. Install the ZIP from Mods." && host::size(c.dir + "/out.zip").value_or(0) > 200);
    c.press("Export ZIP");
    CHECK(c.ok(c.cmd("file", Value::object().add("path", Value()))));
    CHECK(c.view.get("file")->type == Value::Type::Null);

    // Test campaign: a temporary folder, and what the launcher says of the game.
    c.press("Test campaign");
    const auto* launch = c.view.get("launch");
    CHECK(launch && c.text_of(*launch, "campaign") == "my_campaign");
    const std::string folder = launch ? c.text_of(*launch, "folder") : "";
    CHECK(host::is_dir(folder));
    CHECK(!c.ok(c.cmd("back")));
    CHECK(c.ok(c.cmd("launched", Value::object().add("error", "The game did not start."))));
    CHECK(c.note() == "The game did not start." && c.view.get("launch")->type == Value::Type::Null);
    c.press("Test campaign");
    CHECK(c.ok(c.cmd("launched", Value::object().add("error", Value()))));
    CHECK(c.view.get("launch")->type == Value::Type::Null);
    host::remove_all(folder);

    // A second campaign on the first, and an empty one
    c.to("List");
    CHECK(c.row("My campaign") >= 0);
    c.press("New campaign");
    CHECK(c.value("Name") == "My campaign 2" && c.value("Campaign ID") == "my_campaign_2");
    c.choose("Starting point", "Another campaign");
    CHECK(c.row("Base campaign") >= 0);
    c.press("Create and edit campaign");
    PAGE(c, "Overview");
    CHECK(c.value("Events") == "3 events");
    CHECK(c.has("events/am_sunday_0000.ini", "source = campaign:my_campaign/am_sunday_0000", "my_campaign_2"));
    CHECK(c.has("campaign.ini", "requires_campaigns = my_campaign", "my_campaign_2"));
    c.to("List");
    c.press("New campaign");
    c.choose("Starting point", "Empty campaign");
    c.press("Create and edit campaign");
    PAGE(c, "Overview");
    CHECK(c.value("Events") == "0 events" && c.value("Progression") == "Open" && c.value("Check campaign") == "Needs attention");
    CHECK(c.has("progression.ini", "preset = open", "my_campaign_3"));
    CHECK(!c.note().size() || c.view.get("note")->get("bad")->b);
    c.press("Export ZIP");
    PAGE(c, "Check"); // not playable
    CHECK(c.value("Status") == "Fix the issues below");

    // The Play page's list, from a fresh helper
    c.restart();
    const auto reply = c.cmd("campaigns");
    const auto* list = reply.get("campaigns");
    CHECK(c.ok(reply) && list && list->items.size() == 3);
    if (list && list->items.size() == 3) {
        CHECK(c.text_of(list->items[0], "id") == "my_campaign" && list->items[0].get("playable")->b);
        CHECK(!list->items[2].get("playable")->b && !c.text_of(list->items[2], "error").empty());
    }
    CHECK(c.ok(c.cmd("reload")));
    PAGE(c, "List");
}

// The event creator's pages, reached the campaign's own way.
void event_creator_pages() {
    Client c("creator");
    c.cmd("view");
    c.press("Create and edit campaign");
    c.press("Events");
    c.press("Extreme Hall");
    c.press("Create new event");
    PAGE(c, "Event");
    CHECK(c.row("Save and return") >= 0 && c.view.get("submit")->n == double(c.row("Save and return")));
    CHECK(c.title() == "New event  /  My event");
    c.press("Title");
    c.text("Night Cup");
    CHECK(c.value("Title") == "Night Cup");
    CHECK(!host::exists(c.root() + "/definitions/event.ini")); // nothing until it is saved
    c.press("Save and return");
    PAGE(c, "Hall");
    CHECK(c.has("definitions/event.ini", "title = Night Cup") && c.has("events/event.ini", "source = local:event"));
    CHECK(c.row("1. Night Cup") >= 0);
    c.press("1. Night Cup");
    PAGE(c, "Event");
    c.press("Edit shared event");
    c.press("Prizes");
    CHECK(c.row("1st place") >= 0);
    c.press("1st place");
    c.text("12300"); // more than any of this disc's races pays
    CHECK(c.value("1st place") == "9,000 Cr." && c.note() == "At most 9,000 Cr., what this disc's races pay.");
    c.press("1st place");
    c.text("1200");
    CHECK(c.value("1st place") == "1,200 Cr.");
    c.back();
    c.back();
    PAGE(c, "Event");
    CHECK(c.has("definitions/event.ini", "prizes = 1200, "));
    c.press("Undo last change");
    CHECK(c.file("definitions/event.ini").find("prizes = 1200, ") == std::string::npos);
}

} // namespace

int main() {
    for (const auto& [name, test] : std::vector<std::pair<const char*, void (*)()>>{
             {"create_and_protocol", create_and_protocol}, {"events_and_races", events_and_races},
             {"dealers_used_progression", dealers_used_progression}, {"check_export_templates", check_export_templates},
             {"event_creator_pages", event_creator_pages}}) {
        const int before = failures;
        try {
            test();
        } catch (const std::exception& e) {
            ++failures;
            std::printf("  threw: %s\n", e.what());
        }
        std::printf("%s %s\n", failures == before ? "PASS" : "FAIL", name);
    }
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
