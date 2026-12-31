// From GT4 Revisited: src/gt4r/app/screen_event_creator.cpp, campaign mode only. MIT, see ../LICENSE.
//
// The event editor of the Campaign creator: an event (title, description, banner, ticket, format, car rules, prizes,
// opponents and races); a race (course, length, the drivers' skill, its own opponents or the event's, how many race
// you, the start, tire wear, fuel usage, the grid and your place on it); a lineup and a car of it (its version: as
// sold, as one of the disc's races fields it, or tuned with parts of your choice; its color and place in the list);
// the prizes; a championship's points; the car rules and the list of the cars allowed. Each subpage can undo its own
// edits. Offline rules have no rows: a file's are kept as they are.
//
// Nothing is written until Save and return, which makes one undo step (EventEdit::save).

#include "hal/campaign/editor/shim.h"

#include "hal/campaign/catalog.h"
#include "hal/campaign/core/authoring.h"
#include "hal/campaign/core/config.h"
#include "hal/campaign/core/host.h"
#include "hal/campaign/core/mod_event_format.h"
#include "hal/campaign/core/png.h"
#include "hal/campaign/core/race_events.h"
#include "hal/campaign/core/race_labels.h"
#include "hal/campaign/editor/event_art.h"
#include "hal/campaign/editor/event_tex1.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <utility>

namespace camp::gt4r {

namespace {

using gt3r::data::ModEventCar;
using gt3r::data::ModEventDef;
using gt3r::data::ModEventPrize;
using gt3r::data::ModEventRace;
using gt3r::data::ModEventTune;

constexpr size_t kMaxPool = 32;
constexpr int kMaxLaps = 99;
constexpr size_t kMaxText = 63;                       // what GT4R's keyboard takes
constexpr int kGamePoints[] = {10, 6, 4, 3, 2, 1};    // the game's championship points (0x6A6EF0)
constexpr SDL_DialogFileFilter kPngFilters[] = {{"Pictures (.png)", "png"}};

std::string money(u32 cr) {
    std::string s = std::to_string(cr);
    for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(size_t(i), ",");
    return s + " Cr.";
}
std::string ordinal(int n) {
    const char* sfx = (n % 100) / 10 == 1 ? "th" : n % 10 == 1 ? "st" : n % 10 == 2 ? "nd" : n % 10 == 3 ? "rd" : "th";
    return std::to_string(n) + sfx;
}
std::string count_of(size_t n, const char* one, const char* many) { return std::to_string(n) + " " + (n == 1 ? one : many); }
bool is_tune(const ModEventCar& c) { return c.label.rfind("tune:", 0) == 0; }

// One of an event's pictures (the banner or the ticket): its saved file, a new one not written yet, or none.
struct EventPicture {
    std::string saved;         // the host path of the saved file ("" none)
    std::optional<Bytes> png;  // a new one, written by Save and return
    bool removed = false;

    void open(const std::string& path) { saved = path, png.reset(), removed = false; }
    bool has() const { return png || (!removed && !saved.empty() && host::exists(saved)); }
    std::string state() const { return png ? "New picture" : has() ? "Chosen" : "None"; }
    // Its file's bytes: the new one, or the saved one.
    std::optional<Bytes> bytes() const {
        if (png) return png;
        return has() ? host::read(saved) : std::nullopt;
    }
    void set(Bytes b) { png = std::move(b), removed = false; }
    void remove() { png.reset(), removed = true; }
    // In the detail pane; a campaign event without its own gets the generated art.
    void draw(Ui& ui, const std::string& campaign, const std::string& title, bool ticket) const {
        if (const auto b = bytes()) return ui.detail_picture(*b);
        Ui::Detail d;
        d.t = "picture", d.src = campaign_event_art_url(campaign, title, ticket);
        ui.details.push_back(std::move(d));
    }
};

class EventCreatorScreen : public Screen {
public:
    EventCreatorScreen(App& app, campaign::EventEdit edit, bool prizes) : app_(app), campaign_(std::move(edit)), mods_seen_(app.mods_generation()) {
        if (!app.db()) throw FormatError("This disc's database is not read yet.");
        cars_ = CarCatalog::of(app);
        read_disc(app);
        if (campaign_->create) {
            new_event();
            ed_.title = "My " + campaign_->id;
            std::replace(ed_.title.begin(), ed_.title.end(), '_', ' ');
            ed_.field = {{cars_->find("civic_sir2_92") ? "civic_sir2_92" : cars_->cars().front().label, 0xFFFFFFFFu}};
        } else {
            ed_ = campaign_->opened;
            if (!campaign_->original.empty()) {
                const auto stem = campaign_->original.substr(0, campaign_->original.rfind('_'));
                disc_banner_ = "piece/event_flyer/" + stem + ".img";
                if (!app.read(disc_banner_)) disc_banner_ = "piece/event_flyer/ts_" + stem + ".img";
                if (!app.read(disc_banner_)) disc_banner_.clear();
            }
            auto picture = [&](const std::string& name) {
                if (campaign_->reference() || name.empty()) return name;
                return campaign::in_package(campaign_->draft->manifest.root, name) ? campaign_->draft->manifest.root + "/" + name : std::string();
            };
            banner_.open(picture(ed_.picture)), ticket_.open(picture(ed_.icon));
            open_now(prizes ? Page::Prizes : Page::Event);
        }
        ed_.league = campaign_->hall;
    }

    void update(App& app, double) override {
        if (mods_seen_ != app.mods_generation()) {
            mods_seen_ = app.mods_generation();
            fits_.clear();
            try {
                cars_ = CarCatalog::of(app);
            } catch (const std::exception& e) {
                note_ = e.what();
            }
        }
        if (question_.open()) return question_.update(app);
        if (field_.active()) return edit_text(app);
        take_files(app);
        PageState& p = pages_.back();
        build(p);
        const auto done = p.rows.update(app);
        if (go_) {
            const std::function<void()> go = std::exchange(go_, {});
            go();
            return;
        }
        if (!done.consumed && app.menu().pressed(PadButton::Triangle)) back();
    }

    void render(App&, Ui& ui) override {
        static constexpr const char* kPages[] = {"Event", "EventRace", "EventLineups", "EventPool", "EventEntry",
                                                 "EventPrizes", "EventPoints", "EventRules", "EventAllowed"};
        PageState& p = pages_.back();
        build(p);
        const std::string page = kPages[size_t(p.kind)];
        const bool save = pages_.size() == 1;
        ui.header(page, "EventCreator|" + campaign_->id + "|" + page + "|" + std::to_string(p.race), 3 + int(pages_.size()), title(p),
                  campaign_->draft->manifest.name);
        if (!note_.empty()) ui.message(note_, true);
        ui.list(p.rows, p.save_row);
        side(ui, p);
        field_.draw(ui);
        picture_window_.render(ui);
        question_.render(ui);
        ui.footer(p.rows.hint() + (save && dirty_ ? "   {Triangle} Save and return" : "   {Triangle} Back"));
    }

private:
    enum class Page { Event, Race, Lineups, Pool, Entry, Prizes, Points, Rules, Allowed };
    enum class Typing { None, Title, Description, Sum, Points };
    struct PageState {
        Page kind = Page::Event;
        int race = -1;  // Race, selected lineup, Pool or Entry (-1: the event's opponents)
        int entry = -1; // Entry
        PageRows rows;
        int save_row = -1, first_opponent = 0, lineup_row = -1;
        size_t prize_preview = 0;
        std::optional<db::EventDefinition> opened; // the event as an editing page found it
        explicit PageState(Page k = Page::Event, int r = -1, int e = -1) : kind(k), race(r), entry(e) {}
    };
    struct Version {
        std::string label, name; // an ENEMY_CARS label ("" as sold) and "As in Sunday Cup"
    };

    // ---- The disc ------------------------------------------------------------------------------------------------------
    void read_disc(App& app) {
        const auto catalog = app.catalog();
        const db::RaceEvents rows(*app.db(), {});
        const std::string region = app.disc_info().region;
        // The menus' course lists (photo places left out), then the database's courses that have a track.
        std::set<std::string> seen;
        auto* game = dynamic_cast<campaign::GameDb*>(app.db());
        if (game)
            for (const auto& [list, labels] : game->course_lists()) {
                if (list == "PhotoStageList") continue;
                for (const std::string& label : labels)
                    if (seen.insert(label).second) courses_.push_back({label, game->course_name(label)});
            }
        for (const db::CourseEntry& c : app.db()->courses())
            if (!seen.count(c.label) && !c.name.empty() && c.label.rfind("l_", 0) != 0 && (!game || app.read("crs/" + c.label)))
                seen.insert(c.label), courses_.push_back({c.label, c.name});
        if (courses_.empty() || cars_->cars().empty()) throw FormatError("This disc has no courses or cars to race.");
        // The versions of each car the disc's Gran Turismo mode races field (their ENEMY_CARS rows), named after a race.
        for (const campaign::DiscEvent& e : catalog->events)
            for (const campaign::DiscRound& r : e.rounds)
                for (const std::string& label : db::race_labels(r.code, region))
                    if (std::optional<db::RaceEvent> ev = rows.event(label)) {
                        for (const db::Opponent& o : rows.pool(*ev)) {
                            if (o.enemy.empty() || !cars_->find(o.car) || enemy_car_.count(o.enemy)) continue;
                            enemy_car_[o.enemy] = o.car;
                            versions_[o.car].push_back({o.enemy, "As in " + (e.title.empty() ? e.code : e.title)});
                        }
                        break;
                    }
        // What the disc's races pay at most (the limit for an event's prizes).
        for (const std::string& label : rows.labels())
            if (std::optional<db::RaceEvent> e = rows.event(label)) {
                for (size_t k = 0; k < 6; ++k) max_prize_ = std::max<u32>(max_prize_, u32(e->prize[k]) * 100);
                max_bonus_ = std::max<u32>(max_bonus_, u32(std::max<s16>(e->prize_x2c, 0)) * 100);
            }
        if (!max_prize_) max_prize_ = 100000;
        if (!max_bonus_) max_bonus_ = 100000;
        // The Beginner hall's first race: a new event's opponents.
        if (std::optional<db::RaceEvent> e = rows.event("am_sunday_0001"))
            for (const db::Opponent& o : rows.pool(*e))
                if (!o.enemy.empty() && cars_->find(o.car)) new_field_.push_back({o.enemy, o.paint < 0 ? 0xFFFFFFFFu : u32(o.paint)});
        if (const db::Table* t = app.db()->table("ALLOW_ENTRY")) list_room_ = t->row_size() / 8;
    }

    static int game_points(int place) { return place < int(std::size(kGamePoints)) ? kGamePoints[place] : 0; }

    std::string course_name(const std::string& label) const {
        for (const auto& [l, n, grid] : courses_)
            if (l == label) return n;
        return label;
    }
    const ModEventTune* tune(const std::string& name) const {
        for (const ModEventTune& t : ed_.tunes)
            if (t.name == name) return &t;
        return nullptr;
    }
    ModEventTune* tune(const std::string& name) { return const_cast<ModEventTune*>(std::as_const(*this).tune(name)); }
    std::string entry_car(const ModEventCar& c) const {
        if (is_tune(c)) {
            const ModEventTune* t = tune(c.label.substr(5));
            return t ? t->car : std::string();
        }
        if (const auto it = enemy_car_.find(c.label); it != enemy_car_.end()) return it->second;
        return c.label;
    }
    std::vector<Version> versions(const std::string& car) const {
        std::vector<Version> out = {{"", "As sold"}};
        if (const auto it = versions_.find(car); it != versions_.end()) out.insert(out.end(), it->second.begin(), it->second.end());
        out.push_back({"tune:", "Your tune"});
        return out;
    }
    std::string entry_name(const ModEventCar& c) const {
        std::string out = cars_->name(entry_car(c));
        if (is_tune(c)) return out + ", tuned";
        if (enemy_car_.count(c.label))
            for (const Version& v : versions(entry_car(c)))
                if (v.label == c.label && v.name.substr(6) != ed_.title) return out + ", " + v.name.substr(6);
        return out;
    }
    std::string paint_name(const std::string& car, u32 paint) {
        if (paint == 0xFFFFFFFFu) return "Random at race start";
        if (const auto* ref = ed_.paint(paint); ref && (car != ref->car || ref->pick() < 0))
            return "Missing " + ref->id + " (color " + std::to_string(ref->finish + 1) + ")";
        const int pick = ed_.pick(paint);
        const int place = cars_->place(car, pick);
        return place >= 0 ? cars_->paints(car)[size_t(place)].name : "Color " + std::to_string(pick + 1);
    }

    // The lineup a Pool or Entry page edits: the event's opponents (race -1) or a race's own.
    std::vector<ModEventCar>& pool(int race) { return race < 0 || race >= int(ed_.races.size()) ? ed_.field : ed_.races[size_t(race)].opponents; }
    const std::vector<ModEventCar>& race_pool(const ModEventRace& r) const { return !ed_.championship && !r.opponents.empty() ? r.opponents : ed_.field; }
    size_t race_lineups() const {
        if (ed_.championship) return 0;
        return size_t(std::count_if(ed_.races.begin(), ed_.races.end(), [](const auto& race) { return !race.opponents.empty(); }));
    }
    int racing_you(const ModEventRace& r) {
        const int most = db::mod_race_opponent_room(ed_.championship);
        const int n = r.cars >= 0 ? r.cars : gt3r::data::ModEventDef::kDefaultOpponents; // ReGPU: what the race gets, not the lineup's size
        return std::clamp(n, 0, most);
    }
    // Whether a race draws opponents from an empty lineup (a race with none needs no cars).
    bool lacks_opponents() const {
        return std::any_of(ed_.races.begin(), ed_.races.end(), [this](const ModEventRace& r) { return r.cars != 0 && race_pool(r).empty(); });
    }

    // ---- Pages ---------------------------------------------------------------------------------------------------------
    std::string title(const PageState& p) const {
        const std::string t = ed_.title;
        switch (p.kind) {
        case Page::Event:
            return (campaign_->create ? "New event" : campaign_->reference() ? "Edit event" : "Edit shared event") + ("  /  " + t);
        case Page::Race: return t + "  /  Race " + std::to_string(p.race + 1);
        case Page::Lineups: return t + "  /  Opponents";
        case Page::Pool:
        case Page::Entry:
            if (p.kind == Page::Pool && p.race < 0 && race_lineups()) return t + "  /  Default lineup";
            return t + (p.race < 0 ? "" : "  /  Race " + std::to_string(p.race + 1)) +
                (p.kind == Page::Pool ? "  /  Opponents" : "  /  Opponent " + std::to_string(p.entry + 1));
        case Page::Prizes: return t + "  /  Prizes";
        case Page::Points: return t + "  /  Points";
        case Page::Rules: return t + "  /  Entry rules";
        case Page::Allowed: return t + "  /  Allowed cars";
        }
        return t;
    }

    void build(PageState& p) {
        PageRows& r = p.rows;
        r.rows.clear();
        switch (p.kind) {
        case Page::Event: return build_event(r);
        case Page::Race: return build_race(r, p.race);
        case Page::Lineups: return build_lineups(p);
        case Page::Pool: return build_pool(r, p.race);
        case Page::Entry: return build_entry(r, p.race, p.entry);
        case Page::Prizes: return build_prizes(r);
        case Page::Points: return build_points(r);
        case Page::Rules: return build_rules(r);
        case Page::Allowed: return build_allowed(r);
        }
    }

    // The maker a dealer's league names, as the disc names it ("dealer:ford": "Ford"); "" for other leagues or a key no car has.
    std::string league_maker(const std::string& league) const {
        const std::string key = db::mod_event_dealer(league);
        if (key.empty()) return {};
        for (const auto& car : cars_->cars())
            if (car.maker_key == key && !car.maker.empty()) return car.maker;
        return {};
    }
    std::string destination(const std::string& league) const { return db::mod_event_destination(league, league_maker(league)); }

    void build_event(PageRows& r) {
        r.heading("Event details");
        r.action("Title", ed_.title, "Edit title", [this] { type(Typing::Title, "Title", ed_.title); });
        r.action("Description", ed_.description.empty() ? std::string("None") : ed_.description, "Edit description",
                 [this] { type(Typing::Description, "Description", ed_.description); });
        const auto artwork = [&](const EventPicture& picture) {
            if (!picture.has()) return std::string(disc_banner_.empty() ? "Automatic" : "Disc artwork");
            return picture.state();
        };
        PageRow& banner = r.action("Banner", artwork(banner_), "Choose a PNG (640 x 285)", [this] { picking_icon_ = false, picture_window_.open_file(app_, kPngFilters, 1); });
        if (banner_.has()) banner.other = [this] {
            question_.ask("Remove banner?", {ed_.title, "The event's banner file will be removed."}, "Remove", "Cancel",
                          [this] { banner_.remove(), dirty_ = true; });
        }, banner.other_hint = "Remove banner";
        PageRow& ticket = r.action("Menu ticket", artwork(ticket_), "Choose a PNG (296 x 132)", [this] { picking_icon_ = true, picture_window_.open_file(app_, kPngFilters, 1); });
        if (ticket_.has()) ticket.other = [this] {
            question_.ask("Remove ticket?", {ed_.title, "The event's ticket file will be removed."}, "Remove", "Cancel",
                          [this] { ticket_.remove(), dirty_ = true; });
        }, ticket.other_hint = "Remove ticket";
        r.info("Hall", destination(ed_.league));
        if (campaign_->reference()) r.info("Format", ed_.championship ? "Championship" : "Single races");
        else r.choice("Format", {"Single races", "Championship"}, ed_.championship ? 1 : 0, [this](size_t i) { ed_.championship = i == 1, dirty_ = true; });
        build_event_settings(r);
    }

    void campaign_actions(PageRows& r) {
        pages_.back().save_row = int(r.rows.size());
        r.action("Save and return", "", "Save to this campaign", [this] { go_ = [this] { back(); }; });
        if (!dirty_) return;
        r.action("Discard changes", "", "Leave the campaign unchanged", [this] {
            question_.ask("Discard changes?", {ed_.title}, "Discard", "Cancel", [this] { dirty_ = false, app_.pop(); });
        });
    }

    void build_event_settings(PageRows& r) {
        r.heading("Race settings");
        r.action("Car rules", rules_summary(), "Choose which cars may enter", [this] { open(Page::Rules); });
        r.action("Prizes", money(ed_.prizes[0]) + " for 1st", "Edit prize money and prize cars", [this] { open(Page::Prizes); });
        const auto separate = race_lineups();
        pages_.back().lineup_row = int(r.rows.size());
        r.action("Opponents", separate ? "Set per race" : count_of(ed_.field.size(), "car", "cars"),
                 separate ? "Choose a lineup to edit" : "Edit opponents and liveries",
                 [this, separate] { open(separate ? Page::Lineups : Page::Pool); });
        r.heading("Races");
        for (size_t k = 0; k < ed_.races.size(); ++k) {
            const ModEventRace& race = ed_.races[k];
            const bool own = !ed_.championship && !race.opponents.empty();
            const auto minutes = ed_.limits.time_limit(k);
            const auto length = minutes ? std::to_string(minutes) + " min" : count_of(size_t(race.laps), "lap", "laps");
            r.action("Race " + std::to_string(k + 1), course_name(race.course) + ", " + length + (own ? ", custom lineup" : ""),
                     "Edit track, race length and opponents", [this, k] { open(Page::Race, int(k)); });
        }
        if (!campaign_->reference() && int(ed_.races.size()) < 99)
            r.action("Add a race", "", "up to 99", [this] {
                go_ = [this] {
                    ModEventRace race;
                    race.course = ed_.races.empty() ? courses_.front().label : ed_.races.back().course;
                    race.laps = ed_.races.empty() ? 3 : ed_.races.back().laps;
                    open_now(Page::Race, int(ed_.races.size()));
                    ed_.races.push_back(race), dirty_ = true;
                };
            });
        campaign_actions(r);
    }

    void build_race(PageRows& r, int k) {
        if (k < 0 || k >= int(ed_.races.size())) return;
        ModEventRace& race = ed_.races[size_t(k)];
        r.action("Course", course_name(race.course), "Choose a track", [this, k] {
            go_ = [this, k] {
                app_.push(make_course_picker(app_, "Event creator", courses_, ed_.races[size_t(k)].course,
                    [this, k](const std::string& course) {
                        if (k >= 0 && k < int(ed_.races.size()) && ed_.races[size_t(k)].course != course) {
                            ed_.races[size_t(k)].course = course;
                            dirty_ = true;
                        }
                    }));
            };
        });
        {
            // Its length: a number of laps, or a time limit (the race then runs until the time is over, as the disc's timed
            // endurance races).
            const int now = ed_.limits.time_limit(size_t(k));
            const std::vector<int> minutes = gt3r::data::mod_event_time_limit_choices(gt3r::data::kModEventMaxTimeLimit, now);
            std::vector<std::string> names;
            for (int m : minutes) names.push_back(gt3r::data::mod_event_time_limit_name(m));
            r.choice("Time limit", names, size_t(std::find(minutes.begin(), minutes.end(), now) - minutes.begin()), [this, k, minutes](size_t i) {
                std::vector<int>& t = ed_.limits.time_limits;
                if (t.size() <= size_t(k)) t.resize(size_t(k) + 1);
                t[size_t(k)] = minutes[i], dirty_ = true;
            });
            if (now == 0) {
                std::vector<std::string> laps;
                for (int n = 1; n <= kMaxLaps; ++n) laps.push_back(std::to_string(n));
                r.choice("Laps", laps, size_t(std::clamp(race.laps, 1, kMaxLaps) - 1), [&race, this](size_t i) { race.laps = int(i) + 1, dirty_ = true; });
            }
        }
        r.choice("Opponent skill", {"Hall default", "Easy", "Normal", "Hard"}, size_t(std::clamp(race.skill, -1, 2) + 1),
                 [&race, this](size_t i) { race.skill = int(i) - 1, dirty_ = true; });
        if (!ed_.championship) {
            r.choice("Lineup", {"Event default", "Custom for this race"}, race.opponents.empty() ? 0 : 1, [&race, this](size_t i) {
                if (i == 1 && race.opponents.empty()) race.opponents = ed_.field;
                if (i == 0) race.opponents.clear();
                dirty_ = true;
            });
            if (!race.opponents.empty())
                r.action("Race opponents", count_of(race.opponents.size(), "car", "cars"), "Edit the lineup for this race", [this, k] { open(Page::Pool, k); });
        }
        {
            const int most = db::mod_race_opponent_room(ed_.championship), now = racing_you(race);
            std::vector<std::string> counts{"None"};
            for (int n = 1; n <= most; ++n) counts.push_back(count_of(size_t(n), "car", "cars"));
            r.choice("Opponents per race", counts, size_t(now), [&race, this](size_t i) { race.cars = int(i), dirty_ = true; });
        }
        r.choice("Start", {"Track default", "Standing", "Rolling"}, size_t(std::clamp(race.start, -1, 1) + 1),
                 [&race, this](size_t i) { race.start = int(i) - 1, dirty_ = true; });
        {
            // (choosing a tire wear scale clears the race's tire_wear key)
            const auto choice = [&](const char* label, const auto& choices, int& scale, auto name, auto of, bool wear) {
                std::vector<std::string> labels;
                size_t at = 0;
                for (size_t i = 0; i < std::size(choices); ++i) {
                    labels.push_back(name(choices[i]));
                    if (of(choices[i]) == scale) at = i;
                }
                r.choice(label, labels, at, [this, &race, &scale, &choices, of, wear](size_t i) {
                    scale = of(choices[i]), dirty_ = true;
                    if (wear) race.wear = -1;
                });
            };
            choice("Tire wear", kTireWearChoices, race.tire_wear_scale, tire_wear_label, tire_wear_scale_of, true);
            choice("Fuel usage", kFuelUsageChoices, race.fuel_usage_scale, fuel_usage_label, fuel_usage_scale_of, false);
        }
        if (const int opponents = racing_you(race); opponents > 0) {
            r.choice("Grid order", {"Game default", "As listed"}, race.grid == 1 ? 1 : 0, [&race, this](size_t i) { race.grid = int(i), dirty_ = true; });
            std::vector<std::string> places{"Last", "1st (pole)"};
            for (int n = 2; n <= opponents; ++n) places.push_back(ordinal(n));
            r.choice("Player start position", places, race.place > 0 && race.place <= opponents ? size_t(race.place) : 0,
                     [&race, this](size_t i) { race.place = int(i), dirty_ = true; });
        }
        r.heading("");
        put_back_row(r);
        if (campaign_->reference()) return;
        r.action("Remove race", "", "remove", [this, k] {
            if (ed_.races.size() <= 1) return void(note_ = "An event needs at least one race.");
            question_.ask("Remove race?", {ed_.title, course_name(ed_.races[size_t(k)].course)}, "Remove", "Cancel", [this, k] {
                ed_.races.erase(ed_.races.begin() + k), dirty_ = true;
                if (size_t(k) < campaign_->rounds.size()) campaign_->rounds.erase(campaign_->rounds.begin() + k);
                if (size_t(k) < ed_.limits.time_limits.size()) ed_.limits.time_limits.erase(ed_.limits.time_limits.begin() + k);
                pages_.pop_back();
            });
        });
    }

    void build_lineups(PageState& p) {
        auto& rows = p.rows;
        p.race = -1;
        rows.heading("Race lineups");
        for (size_t i = 0; i < ed_.races.size(); ++i) {
            const auto& race = ed_.races[i];
            if (race.opponents.empty()) continue;
            rows.action("Race " + std::to_string(i + 1) + "  /  " + course_name(race.course),
                        count_of(race.opponents.size(), "car", "cars"), "Edit opponents and liveries for this race",
                        [this, i] { open(Page::Pool, int(i)); });
            if (rows.selected == int(rows.rows.size()) - 1) p.race = int(i);
        }
        const size_t shared = ed_.races.size() - race_lineups();
        rows.heading("Event default");
        rows.action("Default lineup", shared ? count_of(shared, "race", "races") : "Unused",
                    "Edit opponents for races that use the event default", [this] { open(Page::Pool); });
    }

    void build_pool(PageRows& r, int race) {
        std::vector<ModEventCar>& p = pool(race);
        if (p.size() < kMaxPool)
            r.action("Add opponent", "", "Choose a car and livery", [this, race] {
                go_ = [this, race] {
                    CarPickerOptions o;
                    o.title = "Opponent";
                    app_.push(make_car_picker(app_, cars_, o, [this, race](const PickedCar& c) {
                        std::vector<ModEventCar>& q = pool(race);
                        if (q.size() >= kMaxPool) return;
                        q.push_back({c.label, ed_.select_paint(c.label, c.paint)}), dirty_ = true;
                        open_now(Page::Entry, race, int(q.size()) - 1);
                    }));
                };
            });
        r.heading(race >= 0 ? "Race lineup" : ed_.championship ? "Championship lineup" : "Default lineup");
        pages_.back().first_opponent = int(r.rows.size());
        if (!p.empty() && r.selected < 0) r.selected = pages_.back().first_opponent;
        for (size_t i = 0; i < p.size(); ++i)
            r.action(std::to_string(i + 1) + ".", entry_name(p[i]) + (p[i].color == 0xFFFFFFFFu ? "" : ", " + paint_name(entry_car(p[i]), p[i].color)), "Edit car, livery and position", [this, race, i] { open(Page::Entry, race, int(i)); });
        r.heading("");
        put_back_row(r);
    }

    void build_entry(PageRows& r, int race, int i) {
        std::vector<ModEventCar>& p = pool(race);
        if (i < 0 || i >= int(p.size())) return;
        ModEventCar& c = p[size_t(i)];
        const std::string car = entry_car(c);
        r.action("Car", cars_->name(car), "choose another (as sold)", [this, race, i, car, color = c.color] {
            go_ = [this, race, i, car, color] {
                CarPickerOptions o;
                o.title = "Opponent";
                o.now = {car, ed_.pick(color)};
                app_.push(make_car_picker(app_, cars_, o, [this, race, i](const PickedCar& pc) {
                    if (i < int(pool(race).size())) pool(race)[size_t(i)] = {pc.label, ed_.select_paint(pc.label, pc.paint)}, dirty_ = true;
                }));
            };
        });
        const std::vector<Version> vs = versions(car);
        size_t vi = 0;
        for (size_t k = 0; k < vs.size(); ++k)
            if (is_tune(c) ? vs[k].label == "tune:" : vs[k].label == c.label) vi = k;
        std::vector<std::string> names;
        for (const Version& v : vs) names.push_back(v.name);
        r.choice("Car setup", names, vi, [this, &c, vs, car](size_t k) {
            const std::string& l = vs[k].label;
            c.label = l.empty() ? car : l == "tune:" ? "tune:" + new_tune(car) : l;
            dirty_ = true;
        });
        {
            const std::vector<CarCatalog::Paint>& paints = cars_->paints(car);
            std::vector<std::string> pn = {"Random at race start"};
            for (const CarCatalog::Paint& pt : paints) pn.push_back(pt.name);
            const auto* ref = ed_.paint(c.color);
            const int place = ref && (ref->car != car || ref->pick() < 0) ? -1 : cars_->place(car, ed_.pick(c.color));
            size_t now = size_t(place + 1);
            if (!now && c.color != 0xFFFFFFFFu) now = pn.size(), pn.push_back(paint_name(car, c.color));
            r.choice("Color / livery", pn, now, [this, &c, car, count = paints.size()](size_t k) {
                if (k <= count) c.color = ed_.select_paint(car, cars_->pick(car, int(k) - 1)), dirty_ = true;
            });
        }
        if (p.size() > 1) {
            std::vector<std::string> places;
            for (size_t k = 1; k <= p.size(); ++k) places.push_back(std::to_string(k) + " of " + std::to_string(p.size()));
            r.choice("List position", places, size_t(i), [this, race, i](size_t to) {
                std::vector<ModEventCar>& q = pool(race);
                const ModEventCar moved = q[size_t(i)];
                q.erase(q.begin() + i), q.insert(q.begin() + long(to), moved);
                pages_.back().entry = int(to), dirty_ = true;
            });
        }
        if (is_tune(c))
            if (ModEventTune* t = tune(c.label.substr(5))) {
                r.heading("Tuning parts");
                db::SpecDb* sdb = app_.db();
                for (const db::ModTuneCategory& cat : db::mod_tune_categories()) {
                    std::vector<std::pair<std::string, std::string>> offered;
                    for (const auto& it : cat.items)
                        if (sdb && fits(car, it.first)) offered.push_back(it);
                    if (offered.empty()) continue;
                    std::vector<std::string> stages = {"Stock"};
                    size_t now = 0;
                    for (size_t k = 0; k < offered.size(); ++k) {
                        stages.push_back(offered[k].second);
                        if (std::find(t->parts.begin(), t->parts.end(), offered[k].first) != t->parts.end()) now = k + 1;
                    }
                    r.choice(cat.name, stages, now, [this, t, offered](size_t k) {
                        for (const auto& it : offered) std::erase(t->parts, it.first);
                        if (k > 0) t->parts.push_back(offered[k - 1].first);
                        dirty_ = true;
                    });
                }
            }
        r.heading("");
        put_back_row(r);
        r.action("Remove opponent", "", "remove", [this, race, i] {
            question_.ask("Remove opponent?", {entry_name(pool(race)[size_t(i)])}, "Remove", "Cancel", [this, race, i] {
                auto& q = pool(race);
                if (i < int(q.size())) q.erase(q.begin() + i), dirty_ = true;
                pages_.pop_back();
            });
        });
    }
    bool fits(const std::string& car, const std::string& item) {
        const std::string key = car + "|" + item;
        if (const auto it = fits_.find(key); it != fits_.end()) return it->second;
        return fits_[key] = db::mod_tune_item_fits(*app_.db(), car, item);
    }
    // A new tune of `car` (its name: the car's and a number), stock until parts are chosen.
    std::string new_tune(const std::string& car) {
        std::string name;
        for (int n = 1; name.empty() || tune(name); ++n) name = car + "_" + std::to_string(n);
        ed_.tunes.push_back({name, car, {}});
        return name;
    }

    void sum_row(PageRows& r, std::string label, u32& v, u32 cap) {
        r.action(std::move(label), money(v), "Enter an amount", [this, &v, cap] { type_sum(&v, cap); });
    }

    void build_prizes(PageRows& r) {
        r.heading(ed_.races.size() > 1 ? "Prize money per race" : "Prize money");
        for (size_t k = 0; k < 6; ++k) sum_row(r, ordinal(int(k) + 1) + " place", ed_.prizes[k], max_prize_);
        if (ed_.championship) {
            sum_row(r, "Champion's bonus", ed_.bonus, max_bonus_);
            r.action("Points system", points_summary(), "the points each place scores", [this] { open(Page::Points); });
        }
        const std::string won = ed_.championship ? "winning the championship" : ed_.races.size() == 1 ? "winning the race" : "winning every race";
        r.heading(ed_.championship ? "Win the championship" : ed_.races.size() == 1 ? "Win the race" : "Win every race");
        // Two to four cars go to the roulette (menu/prize_roulette.h), which draws one at every win; single races of more than
        // one race give one car.
        const size_t room = ed_.prize_room();
        auto choose = [this](size_t at) {
            go_ = [this, at] {
                CarPickerOptions o;
                o.title = "Prize car", o.factory_only = true;
                if (at < ed_.prize_cars.size()) o.now = {ed_.prize_cars[at].car, ed_.prize_cars[at].paint};
                app_.push(make_car_picker(app_, cars_, o, [this, at](const PickedCar& c) {
                    if (at < ed_.prize_cars.size()) ed_.prize_cars[at] = {c.label, c.paint};
                    else ed_.prize_cars.push_back({c.label, c.paint});
                    dirty_ = true;
                }));
            };
        };
        const bool several = ed_.prize_cars.size() > 1 && room > 1;
        pages_.back().prize_preview = 0;
        for (size_t i = 0; i < std::min(ed_.prize_cars.size(), room); ++i) {
            const auto row = int(r.rows.size());
            if (r.selected == row || r.selected == row + 1) pages_.back().prize_preview = i;
            const ModEventPrize& prize = ed_.prize_cars[i];
            PageRow& car = r.action(several ? "Prize car " + std::to_string(i + 1) : "Prize car", cars_->name(prize.car),
                                    several ? "Change prize car" : "Choose a car for " + won, [choose, i] { choose(i); });
            car.other = [this, i] {
                ed_.prize_cars.erase(ed_.prize_cars.begin() + s64(i));
                dirty_ = true;
            };
            car.other_hint = "Remove prize car";
            std::vector<std::string> pn = {"Random"};
            for (const CarCatalog::Paint& pt : cars_->paints(prize.car))
                if (!pt.custom) pn.push_back(pt.name);
            size_t selected = size_t(cars_->place(prize.car, prize.paint) + 1);
            const size_t choices = pn.size();
            if (prize.paint >= 0 && (!selected || selected >= choices)) {
                selected = choices;
                pn.push_back("Color " + std::to_string(prize.paint + 1));
            }
            r.choice("Prize car color", pn, selected, [this, i, choices](size_t k) {
                if (k < choices) ed_.prize_cars[i].paint = cars_->pick(ed_.prize_cars[i].car, int(k) - 1), dirty_ = true;
            });
        }
        if (ed_.prize_cars.empty()) r.action("Prize car", "None", "Choose a car for " + won, [choose] { choose(0); });
        else if (ed_.prize_cars.size() < room)
            r.action("Add a car for the roulette", "", "Draw one prize car per win",
                     [choose, at = ed_.prize_cars.size()] { choose(at); });
        if (pages_.size() == 1) return campaign_actions(r);
        r.heading("");
        put_back_row(r);
    }

    std::string points_summary() const {
        if (ed_.points.empty()) return "Original";
        return ed_.points == db::kTopTenPoints ? "Top 10" : "Custom";
    }
    void build_points(PageRows& r) {
        r.action("Original", "10, 6, 4, 3, 2, 1", "Use the game's points on any grid", [this] {
            ed_.points.clear();
            dirty_ = true;
        });
        r.action("Top 10", "25, 18, 15, 12, 10, 8, 6, 4, 2, 1", "Award points to the first ten places", [this] {
            ed_.points = db::kTopTenPoints;
            dirty_ = true;
        });
        r.heading("Custom");
        for (int p = 0; p < ModEventDef::kMaxPoints; ++p) {
            const int v = ed_.points.empty() ? game_points(p) : p < int(ed_.points.size()) ? ed_.points[size_t(p)] : 0;
            r.action(ordinal(p + 1), count_of(size_t(v), "point", "points"), "Enter a number", [this, p, v] {
                place_ = p;
                type(Typing::Points, "Points for " + ordinal(p + 1), std::to_string(v));
            });
        }
        put_back_row(r);
    }

    std::string rules_summary() const {
        static const char* const kDrives[] = {"", "FF", "FR", "4WD", "MR", "RR"};
        std::string out;
        const auto add = [&](const std::string& t) { out += (out.empty() ? "" : ", ") + t; };
        if (ed_.license) add(std::string(kLicenses[std::clamp(ed_.license, 0, 5)]) + " license");
        if (ed_.car_class == 1) add("race cars");
        if (ed_.car_class == 3) add("production cars");
        if (ed_.drivetrain) add(kDrives[std::clamp(ed_.drivetrain, 0, 5)]);
        if (ed_.aspiration) add(ed_.aspiration == 1 ? "NA" : "turbo");
        for (const std::string& t : gt3r::data::mod_event_limits_summary(ed_.limits)) add(t);
        if (!ed_.allowed.empty()) add(count_of(ed_.allowed.size(), "car", "cars"));
        return out.empty() ? "Any car" : out;
    }
    static constexpr const char* kLicenses[] = {"None", "B", "A", "International B", "International A", "S"};
    void build_rules(PageRows& r) {
        r.choice("License", {kLicenses, kLicenses + 6}, size_t(std::clamp(ed_.license, 0, 5)), [this](size_t i) { ed_.license = int(i), dirty_ = true; });
        r.choice("Car type", {"Any", "Race cars", "Production cars"}, ed_.car_class == 1 ? 1 : ed_.car_class == 3 ? 2 : 0,
                 [this](size_t i) { ed_.car_class = i == 1 ? 1 : i == 2 ? 3 : 0, dirty_ = true; });
        r.choice("Drivetrain", {"Any", "FF", "FR", "4WD", "MR", "RR"}, size_t(std::clamp(ed_.drivetrain, 0, 5)), [this](size_t i) { ed_.drivetrain = int(i), dirty_ = true; });
        r.choice("Engine", {"Any", "NA", "Turbo"}, size_t(std::clamp(ed_.aspiration, 0, 2)), [this](size_t i) { ed_.aspiration = int(i), dirty_ = true; });
        gt3r::data::ModEventLimits& l = ed_.limits;
        r.choice("Tires", {"Track default", "Any", "Standard", "Standard or sports", "Dirt", "Snow"}, size_t(std::clamp(l.tires, -1, 4) + 1),
                 [this](size_t i) { ed_.limits.tires = int(i) - 1, dirty_ = true; });
        r.choice("Country", {"Any", "Japan", "USA", "UK", "Italy", "France", "Germany", "Europe"}, size_t(std::clamp(l.country, 0, 7)),
                 [this](size_t i) { ed_.limits.country = int(i), dirty_ = true; });
        // A limit chosen from steps of the row's unit, "Any" first.
        auto steps = [&](const char* label, int& value, int from, int to, int step, const char* unit, const char* hint) {
            std::vector<std::string> names{"Any"};
            std::vector<int> values{0};
            for (int v = from; v <= to; v += step) names.push_back(std::string(hint) + " " + std::to_string(v) + " " + unit), values.push_back(v);
            if (value && std::find(values.begin(), values.end(), value) == values.end())
                names.push_back(std::string(hint) + " " + std::to_string(value) + " " + unit), values.push_back(value);
            r.choice(label, names, size_t(std::find(values.begin(), values.end(), value) - values.begin()), [this, &value, values](size_t i) { value = values[i], dirty_ = true; });
        };
        steps("Power", l.min_power, 100, 1000, 50, "PS", "at least");
        steps("Weight", l.max_weight, 600, 2000, 50, "kg", "at most");
        steps("Length", l.max_length, 3000, 5500, 100, "mm", "at most");
        {
            std::vector<std::string> names{"Any"};
            std::vector<int> values{0};
            for (int y = 1950; y <= 2010; y += 5) names.push_back(std::to_string(y)), values.push_back(y);
            for (int* v : {&l.year_from, &l.year_to})
                if (*v && std::find(values.begin(), values.end(), *v) == values.end()) names.push_back(std::to_string(*v)), values.push_back(*v);
            auto at = [&](int v) { return size_t(std::find(values.begin(), values.end(), v) - values.begin()); };
            r.choice("Model years from", names, at(l.year_from), [this, values](size_t i) { ed_.limits.year_from = values[i], dirty_ = true; });
            r.choice("Model years to", names, at(l.year_to), [this, values](size_t i) { ed_.limits.year_to = values[i], dirty_ = true; });
        }
        r.action("Cars allowed", ed_.allowed.empty() ? std::string("Any") : count_of(ed_.allowed.size(), "car", "cars"), "the list of the cars that may enter",
                 [this] { open(Page::Allowed); });
        r.heading("");
        r.action("Any car", "", "clear every rule above", [this] {
            ed_.license = ed_.car_class = ed_.drivetrain = ed_.aspiration = 0;
            const std::vector<int> times = std::move(ed_.limits.time_limits);
            ed_.limits = {}, ed_.limits.time_limits = times;
            ed_.allowed.clear(), dirty_ = true;
        });
        put_back_row(r);
    }

    void build_allowed(PageRows& r) {
        if (ed_.allowed.size() < list_room_)
            r.action("Add a car", "", "choose a car", [this] {
                go_ = [this] {
                    CarPickerOptions o;
                    o.title = "Allowed car";
                    o.colors = false;
                    app_.push(make_car_picker(app_, cars_, o, [this](const PickedCar& c) {
                        if (std::find(ed_.allowed.begin(), ed_.allowed.end(), c.label) == ed_.allowed.end() && ed_.allowed.size() < list_room_)
                            ed_.allowed.push_back(c.label), dirty_ = true;
                    }));
                };
            });
        for (size_t i = 0; i < ed_.allowed.size(); ++i)
            r.action(cars_->name(ed_.allowed[i]), "", "take it off the list", [this, i] {
                go_ = [this, i] {
                    if (i < ed_.allowed.size()) ed_.allowed.erase(ed_.allowed.begin() + long(i)), dirty_ = true;
                };
            });
        r.heading("");
        if (!ed_.allowed.empty()) r.action("Clear the list", "", "any car may enter", [this] { ed_.allowed.clear(), dirty_ = true; });
        put_back_row(r);
    }

    void put_back_row(PageRows& r) {
        r.action("Undo changes on this page", "", "Restore settings and go back", [this] {
            go_ = [this] {
                if (pages_.back().opened) ed_ = *pages_.back().opened, dirty_ = true;
                pages_.pop_back();
            };
        });
    }

    // ---- The right side ------------------------------------------------------------------------------------------------
    // The disc's own flyer, as a PNG (nullopt: none this reads).
    const std::optional<Bytes>& disc_picture() {
        if (disc_picture_) return *disc_picture_;
        disc_picture_.emplace();
        try {
            const std::optional<Bytes> data = app_.read(disc_banner_);
            if (data && gt3r::Tex1::is_tex1(*data)) {
                const gt3r::Tex1 set = gt3r::Tex1::parse(*data);
                if (!set.textures.empty()) {
                    gt3r::GsMemory gs;
                    set.upload(*data, gs);
                    const gt3r::Tex1::Image img = set.decode(gs, 0);
                    *disc_picture_ = gt3r::encode_png(img.width, img.height, img.rgba);
                }
            }
        } catch (const std::exception&) {} // (no picture)
        return *disc_picture_;
    }

    void side(Ui& ui, const PageState& p) {
        // GT4R's accent lines are headings and its dim ones notes.
        const auto heading = [&](const std::string& t) { ui.detail_heading(t); };
        const auto dim = [&](const std::string& t) { ui.detail_note(t); };
        const auto line = [&](const std::string& t) { ui.detail_text(t); };
        if (p.kind == Page::Event) {
            const auto name = campaign_->draft->manifest.name;
            const bool automatic = disc_banner_.empty();
            if (!automatic && !banner_.has()) {
                if (const auto& flyer = disc_picture()) ui.detail_picture(*flyer);
            } else banner_.draw(ui, name, ed_.title, false);
            if (ticket_.has() || automatic) ticket_.draw(ui, name, ed_.title, true);
            if (p.rows.selected == p.lineup_row) {
                const auto own = race_lineups();
                heading(own ? "Race lineups" : ed_.championship ? "Championship lineup" : "Default lineup");
                if (own) dim("Choose a race to edit its opponents and liveries.");
                else dim("All races in this event use the same opponents and liveries.");
            } else {
                heading(campaign_->create ? "New event" : campaign_->reference() ? "This event only" : "Shared event");
                if (campaign_->create) dim("Save to add this event to " + destination(ed_.league) + ".");
                else if (campaign_->reference()) dim("The original event stays unchanged.");
                else dim("Saving updates every use of this event in the campaign.");
            }
            if (!ed_.description.empty()) line(ed_.description);
            if (lacks_opponents()) ui.detail_text("No opponents yet.", true);
        } else if (p.kind == Page::Lineups && p.race < 0) {
            heading("Default lineup");
            const auto shared = ed_.races.size() - race_lineups();
            if (!shared) dim("Every race has its own opponents. To use these cars, set Lineup to Event default in a race.");
            else dim(count_of(shared, "race uses these cars.", "races use these cars."));
            for (const auto& car : ed_.field) line(entry_name(car));
        } else if ((p.kind == Page::Race || p.kind == Page::Lineups) && p.race >= 0 && p.race < int(ed_.races.size())) {
            const ModEventRace& r = ed_.races[size_t(p.race)];
            ui.detail_course(r.course, course_name(r.course)); // (names it)
            const auto& opponents = race_pool(r);
            dim(count_of(size_t(racing_you(r)), "opponent", "opponents") + " per race");
            const std::string lineup = ed_.championship ? "Championship lineup" : r.opponents.empty() ? "Default lineup" : "Race lineup";
            heading(lineup + "  /  " + count_of(opponents.size(), "car", "cars"));
            for (const ModEventCar& c : opponents) {
                const auto car = entry_car(c);
                std::string label = cars_->name(car);
                if (c.color != 0xFFFFFFFFu) label += ", " + paint_name(car, c.color);
                line(label);
            }
        } else if (p.kind == Page::Pool || p.kind == Page::Entry) {
            const auto& field = pool(p.race);
            const int index = p.kind == Page::Entry ? p.entry : p.rows.selected - p.first_opponent;
            if (index >= 0 && index < int(field.size())) {
                const auto& opponent = field[size_t(index)];
                const std::string car = entry_car(opponent);
                const auto* ref = ed_.paint(opponent.color);
                const bool missing = ref && (car != ref->car || ref->pick() < 0);
                const int pick = missing ? ref->finish : ed_.pick(opponent.color);
                ui.detail_car(*cars_, car, pick); // (names the car)
                heading(missing ? "Missing livery" : paint_name(car, opponent.color));
                if (ref) {
                    dim(ref->id);
                    const auto fallback = paint_name(car, u32(ref->finish));
                    if (missing) dim("Using " + fallback + ". Install or enable the livery to restore it.");
                    else dim("If the livery is missing, the car uses " + fallback + ".");
                } else {
                    if (pick < 0) dim("The preview shows one possible paint.");
                    dim("Installed liveries for this model follow its factory colors.");
                }
            }
            if (p.kind == Page::Pool) {
                heading(count_of(field.size(), "car in lineup", "cars in lineup"));
                if (p.race >= 0 && size_t(p.race) < ed_.races.size()) {
                    const auto& race = ed_.races[size_t(p.race)];
                    dim(course_name(race.course));
                    dim(count_of(size_t(racing_you(race)), "opponent", "opponents") + " per race");
                } else dim("A fixed grid follows the order on the left.");
            } else if (p.rows.selected == 1) {
                heading("Car setup");
                dim("Choose the stock car, a setup from a disc race or a custom tune.");
            }
        } else if (p.kind == Page::Prizes) {
            if (p.prize_preview < ed_.prize_cars.size()) {
                const auto& prize = ed_.prize_cars[p.prize_preview];
                ui.detail_car(*cars_, prize.car, prize.paint);
                if (ed_.prize_cars.size() > 1) dim("One car is drawn from the list for each prize.");
            }
            dim("Each place pays up to " + money(max_prize_));
            if (campaign_->reference() && ed_.races.size() > 1)
                dim("To set a different payout for one race, select that race on the event page.");
            if (!campaign_->reference()) dim("Each use of this event has its own prize requirements and frequency.");
        } else if (p.kind == Page::Points) {
            heading(points_summary());
            dim("Choose a preset or adjust individual places. The same points apply in every round.");
        } else if (p.kind == Page::Rules || p.kind == Page::Allowed) {
            dim("The rules Gran Turismo mode checks before you enter: the license, the car's type, drivetrain and engine, and "
                 "the list of the cars allowed.");
            if (p.kind == Page::Allowed) dim(std::to_string(ed_.allowed.size()) + " of at most " + std::to_string(list_room_) + " cars.");
        }
    }

    // ---- Moving between pages ------------------------------------------------------------------------------------------
    void open(Page kind, int race = -1, int entry = -1) {
        go_ = [this, kind, race, entry] { open_now(kind, race, entry); };
    }
    void open_now(Page kind, int race = -1, int entry = -1) {
        PageState p(kind, race, entry);
        if (kind != Page::Event && kind != Page::Lineups) p.opened = ed_;
        pages_.push_back(std::move(p));
        note_.clear();
    }
    void back() {
        note_.clear();
        if (pages_.size() > 1) return pages_.pop_back();
        if (dirty_) {
            auto change = [](const EventPicture& img) -> std::optional<Bytes> {
                return img.removed ? std::optional<Bytes>(Bytes{}) : img.png;
            };
            if (!campaign_->save(ed_, change(banner_), change(ticket_), note_)) {
                question_.ask("Could not save this event", {note_}, "Discard changes", "Keep editing", [this] { app_.pop(); });
                return;
            }
            dirty_ = false;
        }
        app_.pop();
    }

    ModEventRace first_race() const {
        ModEventRace r;
        r.course = courses_.front().label, r.laps = 3;
        return r;
    }
    void new_event() {
        ed_ = db::EventDefinition{};
        ed_.title = "My event 1";
        ed_.league = db::mod_event_league(db::ModEventHall::Beginner);
        ed_.prizes = {5000, 3000, 2000, 1000, 500, 200u};
        for (u32& p : ed_.prizes) p = std::min(p, max_prize_);
        ed_.bonus = std::min<u32>(10000, max_bonus_);
        ed_.races.push_back(first_race());
        ed_.field = new_field_;
        if (ed_.field.empty()) ed_.field.push_back({cars_->cars().front().label, 0xFFFFFFFFu});
        banner_.open({}), ticket_.open({});
        dirty_ = true;
        open_now(Page::Event);
    }
    // The file window's answer: a picture chosen.
    void take_files(App&) {
        std::string path, error;
        if (!picture_window_.take(path, error)) return;
        if (!error.empty()) note_ = error;
        if (path.empty()) return;
        const std::optional<Bytes> b = host::read(path);
        std::string why = "it could not be read";
        const std::optional<Bytes> png = b ? db::mod_event_picture(*b, picking_icon_ ? db::kModEventIconW : db::kModEventPictureW,
                                                                   picking_icon_ ? db::kModEventIconH : db::kModEventPictureH, &why)
                                           : std::nullopt;
        if (!png) return void(note_ = "That is not a PNG picture the launcher can read (" + why + ").");
        (picking_icon_ ? ticket_ : banner_).set(*png), dirty_ = true;
    }

    // ---- Typing --------------------------------------------------------------------------------------------------------
    void type(Typing what, std::string label, std::string now) {
        go_ = [this, what, label, now] {
            typing_ = what;
            field_.open(app_, label, "Done", now, false,
                        what == Typing::Sum || what == Typing::Points ? TextField::Layout::Number : TextField::Layout::Text);
        };
    }
    void type_sum(u32* v, u32 cap) {
        sum_ = v, sum_cap_ = cap;
        type(Typing::Sum, "A sum (credits)", std::to_string(*v));
    }
    void edit_text(App& app) {
        const TextField::Result r = field_.update(app);
        if (r == TextField::Result::None) return;
        const Typing what = std::exchange(typing_, Typing::None);
        note_.clear();
        if (r != TextField::Result::Done) return;
        // (GT4R's keyboard types the game's letters only, so many at most)
        std::string typed;
        for (const char c : field_.text)
            if (c >= 0x20 && c < 0x7F && typed.size() < kMaxText) typed += c;
        const std::string t(gt3r::trim(typed));
        if (what == Typing::Title && !t.empty()) ed_.title = t;
        if (what == Typing::Description) ed_.description = t;
        if (what == Typing::Sum && sum_ && !t.empty()) {
            const unsigned long long v = std::strtoull(t.substr(0, 10).c_str(), nullptr, 10);
            if (v % 100) {
                note_ = "Choose a multiple of 100 credits.";
                return;
            }
            if (v > sum_cap_) note_ = "At most " + money(sum_cap_) + ", what this disc's races pay.";
            *sum_ = u32(std::min<unsigned long long>(v, sum_cap_));
        }
        if (what == Typing::Points && !t.empty()) set_points(place_, int(std::min<unsigned long long>(std::strtoull(t.substr(0, 10).c_str(), nullptr, 10), ModEventDef::kMaxPointsValue)));
        dirty_ = true;
    }
    // The first change takes over the game's table; trailing zeros go.
    void set_points(int p, int value) {
        if (ed_.points.empty())
            for (int k = 0; k < ModEventDef::kMaxPoints; ++k) ed_.points.push_back(game_points(k));
        if (int(ed_.points.size()) <= p) ed_.points.resize(size_t(p) + 1, 0);
        ed_.points[size_t(p)] = value;
        while (ed_.points.size() > 1 && ed_.points.back() == 0) ed_.points.pop_back();
    }

    App& app_;
    std::optional<campaign::EventEdit> campaign_;
    u32 mods_seen_;
    std::shared_ptr<CarCatalog> cars_;
    std::string disc_banner_;
    std::optional<std::optional<Bytes>> disc_picture_;
    std::vector<gt3r::PickerCourse> courses_;
    std::map<std::string, std::vector<Version>> versions_;    // per car: the disc's versions of it
    std::map<std::string, std::string> enemy_car_;            // an ENEMY_CARS label's car
    std::vector<ModEventCar> new_field_;                      // the Beginner hall's first race's opponents
    std::map<std::string, bool> fits_;
    u32 max_prize_ = 0, max_bonus_ = 0;
    size_t list_room_ = 0;

    std::vector<PageState> pages_;
    std::function<void()> go_;
    db::EventDefinition ed_;
    bool dirty_ = false;
    PageQuestion question_;
    std::string note_;
    EventPicture banner_, ticket_;
    bool picking_icon_ = false;
    FileWindow picture_window_;

    Typing typing_ = Typing::None;
    TextField field_;
    u32* sum_ = nullptr;
    u32 sum_cap_ = 0;
    int place_ = 0; // the place whose points are typed
};

} // namespace

std::unique_ptr<Screen> make_campaign_event_screen(App& app, campaign::EventEdit edit, bool prizes) {
    return std::make_unique<EventCreatorScreen>(app, std::move(edit), prizes);
}

} // namespace camp::gt4r
