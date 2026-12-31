// From GT4 Revisited: the parts of src/gt4r/app (app.h, page.h, text_field.h, car_picker.h, course_picker.h,
// campaign_session.h) that the campaign creator and the event creator use. MIT, see ../LICENSE.
#pragma once

// GT4R's screens run here without drawing: render() writes rows, dialogs and the detail pane into a Ui, and the
// server (server.h) turns that into JSON and feeds one Input back. Names are GT4R's so its code ports unchanged.

#include "hal/campaign/core/campaign.h"
#include "hal/campaign/core/edit_event.h"
#include "hal/campaign/core/event_db.h"
#include "hal/campaign/core/mods.h"
#include "hal/campaign/core/specdb.h"

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace camp::gt3r {

struct PickerCourse {
    std::string label, name;
    int grid = 0; // optional capacity, including the player
};

enum class PadButton { Cross, Square, Triangle, Circle };

} // namespace camp::gt3r

namespace camp::gt4r {

using gt3r::PadButton;
class App;
class Screen;
class Ui;

struct SDL_DialogFileFilter {
    const char* name;
    const char* pattern; // "png", "zip;gz"
};

// What the launcher asked of the top screen. Taken once: the first widget it fits uses it up.
struct Input {
    enum class Kind { None, Focus, Press, Other, Choose, Slide, Back, Text, Answer, File };
    Kind kind = Kind::None;
    int row = -1, option = 0;
    float value = 0;
    std::optional<std::string> text; // Text and File; nullopt: cancelled
    bool yes = false;                // Answer
};

struct MenuInput {
    bool triangle = false;
    bool pressed(PadButton b) const { return triangle && b == PadButton::Triangle; }
};
struct PointerAction {}; // there is no pointer: pointer() is always empty

// --- cars ---

struct PickedCar {
    std::string label; // the car's label in the database ("ka_01")
    int paint = 0;     // its color by index, or -1 for a random color on entry
};

class CarCatalog {
public:
    struct Paint {
        std::string name;
        std::array<gt3r::u8, 3> rgb{};
        int pick = 0;
        bool custom = false;
    };
    struct Car {
        std::string label, name, maker; // the maker as the menus name it ("Toyota"); "" when the disc names none
        std::string maker_key;          // its key ("toyota")
        int year = 0;
        u32 price = 0;
    };
    using Paints = std::function<std::vector<Paint>(const std::string& label)>;

    CarCatalog(std::vector<Car> cars, Paints paints) : cars_(std::move(cars)), read_(std::move(paints)) {}
    static std::shared_ptr<CarCatalog> of(App& app);

    const std::vector<Car>& cars() const { return cars_; } // the disc's order
    const Car* find(const std::string& label) const;
    std::string name(const std::string& label) const; // the label itself when there is no such car
    const std::vector<Paint>& paints(const std::string& label); // read when first asked; at least one
    int pick(const std::string& label, int place);
    int place(const std::string& label, int pick); // -1 if not listed

private:
    std::vector<Car> cars_;
    std::map<std::string, std::vector<Paint>> paints_;
    Paints read_;
};

struct CarPickerOptions {
    std::string title = "Choose a car";
    PickedCar now; // pinned above Makers
    std::function<bool(const CarCatalog::Car&)> allowed; // null: all
    bool colors = true;
    std::function<bool(App&)> keep_open;
    bool factory_only = false;
};

std::unique_ptr<Screen> make_car_picker(App& app, std::shared_ptr<CarCatalog> cars, CarPickerOptions options,
                                        std::function<void(const PickedCar&)> chosen);
std::unique_ptr<Screen> make_course_picker(App& app, std::string origin, std::vector<gt3r::PickerCourse> courses,
                                           const std::string& current, std::function<void(const std::string&)> chosen);

// --- rows and dialogs ---

struct PageRow {
    enum class Kind { Action, Choice, Slider, Info, Heading };
    Kind kind = Kind::Info;
    std::string label, value;
    bool enabled = true, bad = false; // bad: the value in red
    float fraction = 0;               // a slider's
    std::function<void(int)> change;  // a choice's or slider's step, -1 or 1
    std::function<void(float)> slide; // a slider's place, 0 .. 1
    std::function<void()> press;      // Cross
    std::function<void()> other;      // Square
    std::vector<std::string> options;
    size_t current = 0;
    std::function<void(size_t)> choose;
    std::string press_hint, other_hint;
    bool selectable() const { return kind != Kind::Info && kind != Kind::Heading && enabled; }
};

// The rows of one page. Built anew each time (clear(), then what is there now); the selection stays.
class PageRows {
public:
    std::vector<PageRow> rows;

    PageRow& heading(std::string label);
    PageRow& info(std::string label, std::string value);
    PageRow& action(std::string label, std::string value, std::string hint, std::function<void()> press);
    PageRow& choice(std::string label, const std::vector<std::string>& names, size_t now, std::function<void(size_t)> set);
    PageRow& pick(std::string label, const std::vector<std::pair<std::string, std::string>>& options, const std::string& now,
                  std::function<void(const std::string&)> set);
    PageRow& slider(std::string label, float now, float lo, float hi, float step, const std::function<std::string(float)>& text,
                    std::function<void(float)> set);

    struct Done {
        bool changed = false, above = false, consumed = false;
    };
    Done update(App& app);
    void normalize(); // the selection on a row that can be selected
    bool choosing() const { return false; } // the launcher draws a choice's list itself
    void close_choices() {}
    void reveal() {}
    std::string hint() const; // the selected row's keys

    int selected = -1;
};

class PageQuestion {
public:
    void ask(std::string title, std::vector<std::string> lines, std::string yes, std::string no,
             std::function<void()> on_yes, std::function<void()> on_no = {});
    bool open() const { return open_; }
    void update(App& app);
    void render(Ui& ui) const;

private:
    bool open_ = false;
    std::string title_, yes_, no_;
    std::vector<std::string> lines_;
    std::function<void()> yes_action_, no_action_;
};

class FileWindow {
public:
    void open_file(App& app, const SDL_DialogFileFilter* filters, int count);
    void save_file(App& app, const SDL_DialogFileFilter* filters, int count, const std::string& name);
    bool waiting() const { return waiting_; }
    // True once, when the player has answered: `path` empty when they chose none.
    bool take(std::string& path, std::string& error);
    void render(Ui& ui) const; // records itself while waiting

private:
    void wait(const SDL_DialogFileFilter* filters, int count, bool save, const std::string& name);
    App* app_ = nullptr;
    bool waiting_ = false, save_ = false;
    std::string name_;
    std::vector<std::pair<std::string, std::string>> filters_;
};

class TextField {
public:
    enum class Result { None, Done, Cancel };
    enum class Layout { Text, Number };

    std::string text;

    void open(const App& app, std::string title, std::string done, std::string now, bool upper = false, Layout layout = Layout::Text);
    bool active() const { return active_; }
    bool keyboard_open() const { return false; }
    Result update(App& app);
    void draw(Ui& ui) const; // records itself while active

private:
    std::string title_;
    Layout layout_ = Layout::Text;
    bool active_ = false;
};

// --- what render() writes ---

class Ui {
public:
    struct Detail {
        std::string t, text, label, value, id, name, color, src;
        int paint = 0;
        bool bad = false;
    };
    struct Field {
        std::string label, text;
        bool numeric = false;
    };
    struct Question {
        std::string title, yes, no;
        std::vector<std::string> lines;
    };
    struct File {
        std::string mode, name;
        std::vector<std::pair<std::string, std::string>> filters;
    };

    std::string page = "", key, title, parent, name, note, hint;
    int depth = 1, submit = -1;
    bool note_bad = false;
    std::vector<PageRow> rows; // a copy: labels and values only are read
    int selected = -1;
    std::optional<Field> field;
    std::optional<Question> question;
    std::optional<File> file;
    std::vector<Detail> details;

    // `page`: the kind of page; `key`: the same while the same page is up (scroll and selection are kept by it).
    void header(std::string page, std::string key, int depth, std::string title, std::string name, std::string parent = {});
    void message(std::string text, bool bad = false);
    void list(PageRows& rows, int submit = -1); // `submit`: the row pinned as the primary button
    void footer(std::string text);

    // The detail pane.
    void detail_title(const std::string& text);
    void detail_heading(const std::string& text);
    void detail_note(const std::string& text);
    void detail_text(const std::string& text, bool bad = false);
    void detail_fact(const std::string& label, const std::string& value);
    void detail_rule();
    void detail_course(const std::string& id, const std::string& name);
    void detail_car(CarCatalog& cars, const std::string& label, int paint); // nothing for an unknown car
    void detail_picture(ByteSpan png);
};

class Screen {
public:
    virtual ~Screen() = default;
    virtual void update(App& app, double dt) = 0;
    virtual void render(App& app, Ui& ui) = 0;
};

namespace campaign {

struct Session {
    explicit Session(App& a) : app(a) {}
    App& app;
    std::vector<Manifest> installed();
    std::shared_ptr<const Catalog> catalog();
    std::shared_ptr<const Resolved> read(const Manifest& m);
    // The playable campaign with this id; null with *error otherwise.
    std::shared_ptr<const Resolved> find(const std::string& id, std::string& error);
};

} // namespace campaign

// What the disc and the enabled mods give the editor (disc_data.cpp over the catalog reader; a test's by hand).
struct DiscData {
    std::shared_ptr<const campaign::Catalog> catalog;
    std::vector<gt3r::ModInfo> mods; // every folder of the mods folder
    std::shared_ptr<db::SpecDb> db; // with the mods' cars and courses
    std::vector<CarCatalog::Car> cars;
    CarCatalog::Paints paints;
    // A file of the disc's volume; null when the loader reads none.
    std::function<std::optional<Bytes>(const std::string& path)> read;
};
using DiscLoader = std::function<DiscData(const std::string& mods_dir)>;
// Over the disc image (shim_disc.cpp).
DiscLoader disc_loader(std::string image);

class App {
public:
    App(std::string mods_dir, DiscLoader loader) : mods_dir_(std::move(mods_dir)), loader_(std::move(loader)) {}

    // Screens (applied after the update that asked, as GT4R's).
    void push(std::unique_ptr<Screen> s) { pending_.push_back(std::move(s)); }
    void pop() { ++pops_; }
    void apply_screens();
    Screen* top() { return screens_.empty() ? nullptr : screens_.back().get(); }
    void close_all() { screens_.clear(), pending_.clear(), pops_ = 0; }

    const std::string& mods_dir() const { return mods_dir_; }
    u32 mods_generation() const { return generation_; }
    void rescan_mods(); // the mods folder read again, and the database with it
    const std::vector<gt3r::ModInfo>& mods() { return data().mods; }

    std::shared_ptr<const campaign::Catalog> catalog() { return data().catalog; }
    db::SpecDb* db() { return data().db.get(); }
    std::shared_ptr<CarCatalog> cars();
    const DiscInfo& disc_info() { return catalog()->disc; }
    std::optional<Bytes> read(const std::string& path);
    campaign::Session& campaigns();

    Input input;
    MenuInput menu() const { return {input.kind == Input::Kind::Back}; }
    std::vector<PointerAction> pointer() const { return {}; }
    double menu_dt() const { return 0; }

    // Test campaign: the launcher starts the game in `folder`, then says how it went.
    struct Launch {
        std::string campaign, folder;
        std::function<void(const std::string& error)> done;
    };
    void launch(std::string campaign, std::string folder, std::function<void(const std::string&)> done) {
        launching = Launch{std::move(campaign), std::move(folder), std::move(done)};
    }
    std::optional<Launch> launching;

private:
    DiscData& data(); // loaded on first use; throws FormatError
    std::string mods_dir_;
    DiscLoader loader_;
    std::optional<DiscData> data_;
    std::shared_ptr<CarCatalog> cars_;
    std::unique_ptr<campaign::Session> campaigns_;
    std::vector<std::unique_ptr<Screen>> screens_, pending_;
    int pops_ = 0;
    u32 generation_ = 0;
};

std::unique_ptr<Screen> make_campaign_creator_screen(App& app);
// The event creator in campaign mode (event_creator.cpp). `prizes`: the Prizes page is its first.
std::unique_ptr<Screen> make_campaign_event_screen(App& app, campaign::EventEdit edit, bool prizes = false);

} // namespace camp::gt4r
