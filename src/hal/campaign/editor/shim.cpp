// From GT4 Revisited: the parts of src/gt4r/app (page.cpp, car_picker.cpp, course_picker.cpp, campaign_session.cpp) the
// editors use, without their drawing. MIT, see ../LICENSE.
#include "hal/campaign/editor/shim.h"

#include "hal/campaign/core/config.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace camp::gt4r {

// --- rows ---

PageRow& PageRows::heading(std::string label) {
    PageRow r;
    r.kind = PageRow::Kind::Heading, r.label = std::move(label);
    return rows.emplace_back(std::move(r));
}

PageRow& PageRows::info(std::string label, std::string value) {
    PageRow r;
    r.label = std::move(label), r.value = std::move(value);
    return rows.emplace_back(std::move(r));
}

PageRow& PageRows::action(std::string label, std::string value, std::string hint, std::function<void()> press) {
    PageRow r;
    r.kind = PageRow::Kind::Action, r.label = std::move(label), r.value = std::move(value);
    r.press = std::move(press), r.press_hint = std::move(hint);
    return rows.emplace_back(std::move(r));
}

PageRow& PageRows::choice(std::string label, const std::vector<std::string>& names, size_t now, std::function<void(size_t)> set) {
    PageRow r;
    r.kind = PageRow::Kind::Choice, r.label = std::move(label);
    const size_t n = names.size();
    now = n ? std::min(now, n - 1) : 0;
    r.value = n ? names[now] : std::string();
    r.options = names;
    r.current = now;
    r.choose = set;
    r.change = [n, now, set = std::move(set)](int d) {
        if (n > 1) set(size_t((long(now) + d + long(n)) % long(n)));
    };
    return rows.emplace_back(std::move(r));
}

PageRow& PageRows::pick(std::string label, const std::vector<std::pair<std::string, std::string>>& options, const std::string& now,
                        std::function<void(const std::string&)> set) {
    std::vector<std::string> names, values;
    size_t at = 0;
    for (const auto& [value, name] : options) {
        if (value == now) at = names.size();
        names.push_back(name), values.push_back(value);
    }
    return choice(std::move(label), names, at, [values, set = std::move(set)](size_t i) { set(values[i]); });
}

PageRow& PageRows::slider(std::string label, float now, float lo, float hi, float step, const std::function<std::string(float)>& text,
                          std::function<void(float)> set) {
    PageRow r;
    r.kind = PageRow::Kind::Slider, r.label = std::move(label), r.value = text(now);
    r.fraction = hi > lo ? std::clamp((now - lo) / (hi - lo), 0.0f, 1.0f) : 0.0f;
    const auto stepped = [lo, hi, step](float v) { return std::clamp(lo + float(int((v - lo) / step + 0.5f)) * step, lo, hi); };
    r.change = [now, step, stepped, set](int d) { set(stepped(now + float(d) * step)); };
    r.slide = [now, lo, hi, stepped, set](float f) {
        if (const float v = stepped(lo + (hi - lo) * std::clamp(f, 0.0f, 1.0f)); v != now) set(v);
    };
    return rows.emplace_back(std::move(r));
}

void PageRows::normalize() {
    const int count = int(rows.size());
    selected = std::min(selected, count - 1);
    if (selected >= 0 && rows[size_t(selected)].selectable()) return;
    const int was = std::max(0, selected);
    selected = -1;
    for (int i = was; i < count && selected < 0; ++i)
        if (rows[size_t(i)].selectable()) selected = i;
    for (int i = std::min(was, count) - 1; i >= 0 && selected < 0; --i)
        if (rows[size_t(i)].selectable()) selected = i;
}

PageRows::Done PageRows::update(App& app) {
    Done done;
    normalize();
    using K = Input::Kind;
    Input& in = app.input;
    if (in.kind != K::Focus && in.kind != K::Press && in.kind != K::Other && in.kind != K::Choose && in.kind != K::Slide) return done;
    const Input taken = std::exchange(in, {});
    if (taken.row < 0 || taken.row >= int(rows.size()) || !rows[size_t(taken.row)].selectable()) return done;
    selected = taken.row;
    // The callback may rebuild the rows: work on a copy.
    const PageRow r = rows[size_t(selected)];
    switch (taken.kind) {
    case K::Press:
        if (r.press) r.press();
        else if (r.change) r.change(1); // a switch; the launcher sends Choose for a list
        else return done;
        break;
    case K::Other:
        if (!r.other) return done;
        r.other();
        break;
    case K::Choose:
        if (!r.choose || taken.option < 0 || size_t(taken.option) >= r.options.size() || size_t(taken.option) == r.current) return done;
        r.choose(size_t(taken.option));
        break;
    case K::Slide:
        if (!r.slide) return done;
        r.slide(taken.value);
        break;
    default: return done;
    }
    done.changed = true;
    return done;
}

std::string PageRows::hint() const {
    if (selected < 0 || selected >= int(rows.size())) return {};
    const PageRow& r = rows[size_t(selected)];
    std::string out;
    if (r.change) out = r.slide ? "{Left/Right} Adjust" : "{Left/Right} Change";
    if (r.press && !r.press_hint.empty()) out += (out.empty() ? "" : "  ") + ("{Cross} " + r.press_hint);
    if (r.other && !r.other_hint.empty()) out += (out.empty() ? "" : "  ") + ("{Square} " + r.other_hint);
    return out;
}

// --- a question ---

void PageQuestion::ask(std::string title, std::vector<std::string> lines, std::string yes, std::string no,
                       std::function<void()> on_yes, std::function<void()> on_no) {
    open_ = true;
    title_ = std::move(title), lines_ = std::move(lines), yes_ = std::move(yes), no_ = std::move(no);
    yes_action_ = std::move(on_yes), no_action_ = std::move(on_no);
}

void PageQuestion::update(App& app) {
    if (!open_ || (app.input.kind != Input::Kind::Answer && app.input.kind != Input::Kind::Back)) return;
    const Input in = std::exchange(app.input, {});
    open_ = false;
    auto yes = std::exchange(yes_action_, {}), no = std::exchange(no_action_, {});
    if (in.kind == Input::Kind::Back) return;
    if (in.yes && yes) yes();
    if (!in.yes && no) no();
}

void PageQuestion::render(Ui& ui) const {
    if (open_) ui.question = Ui::Question{title_, yes_, no_, lines_};
}

// --- the system's windows ---

void FileWindow::wait(const SDL_DialogFileFilter* filters, int count, bool save, const std::string& name) {
    if (waiting_) return;
    waiting_ = true, save_ = save, name_ = name;
    filters_.clear();
    for (int i = 0; i < count; ++i) filters_.emplace_back(filters[i].name, filters[i].pattern);
}

void FileWindow::open_file(App& app, const SDL_DialogFileFilter* filters, int count) {
    app_ = &app;
    wait(filters, count, false, {});
}

void FileWindow::save_file(App& app, const SDL_DialogFileFilter* filters, int count, const std::string& name) {
    app_ = &app;
    wait(filters, count, true, name);
}

bool FileWindow::take(std::string& path, std::string& error) {
    if (!waiting_ || !app_ || (app_->input.kind != Input::Kind::File && app_->input.kind != Input::Kind::Back)) return false;
    const Input in = std::exchange(app_->input, {});
    path = in.kind == Input::Kind::File ? in.text.value_or("") : "";
    error.clear();
    waiting_ = false;
    return true;
}

void FileWindow::render(Ui& ui) const {
    if (waiting_) ui.file = Ui::File{save_ ? "save" : "open", name_, filters_};
}

// --- a text field ---

void TextField::open(const App&, std::string title, std::string, std::string now, bool, Layout layout) {
    title_ = std::move(title), text = std::move(now), layout_ = layout, active_ = true;
}

TextField::Result TextField::update(App& app) {
    if (!active_ || (app.input.kind != Input::Kind::Text && app.input.kind != Input::Kind::Back)) return Result::None;
    const Input in = std::exchange(app.input, {});
    active_ = false;
    if (in.kind != Input::Kind::Text || !in.text) return Result::Cancel;
    text = *in.text;
    if (layout_ == Layout::Number) std::erase_if(text, [](char c) { return !std::isdigit(static_cast<unsigned char>(c)); });
    return Result::Done;
}

void TextField::draw(Ui& ui) const {
    if (active_) ui.field = Ui::Field{title_, text, layout_ == Layout::Number};
}

// --- the view ---

void Ui::header(std::string p, std::string k, int d, std::string t, std::string n, std::string up) {
    page = std::move(p), key = std::move(k), depth = d, title = std::move(t), name = std::move(n), parent = std::move(up);
}
void Ui::message(std::string text, bool bad) { note = std::move(text), note_bad = bad; }
void Ui::list(PageRows& r, int pinned) {
    r.normalize();
    rows = r.rows, selected = r.selected, submit = pinned;
}
void Ui::footer(std::string text) { hint = std::move(text); }

namespace {
Ui::Detail item(std::string t, const std::string& text = {}) {
    Ui::Detail d;
    d.t = std::move(t), d.text = text;
    return d;
}
} // namespace

void Ui::detail_title(const std::string& text) { details.push_back(item("title", text)); }
void Ui::detail_heading(const std::string& text) { details.push_back(item("heading", text)); }
void Ui::detail_note(const std::string& text) { details.push_back(item("note", text)); }
void Ui::detail_text(const std::string& text, bool bad) {
    details.push_back(item("text", text));
    details.back().bad = bad;
}
void Ui::detail_fact(const std::string& label, const std::string& value) {
    details.push_back(item("fact"));
    details.back().label = label, details.back().value = value;
}
void Ui::detail_rule() { details.push_back(item("rule")); }
void Ui::detail_course(const std::string& id, const std::string& course) {
    if (id.empty()) return;
    details.push_back(item("course"));
    details.back().id = id, details.back().name = course;
}
void Ui::detail_car(CarCatalog& cars, const std::string& label, int paint) {
    if (!cars.find(label)) return;
    auto d = item("car");
    d.id = label, d.name = cars.name(label), d.paint = std::max(0, paint);
    const auto& paints = cars.paints(label);
    const int place = cars.place(label, d.paint);
    const auto& rgb = paints[size_t(std::max(0, place))].rgb;
    char color[8];
    std::snprintf(color, sizeof color, "#%02x%02x%02x", rgb[0], rgb[1], rgb[2]);
    d.color = color;
    details.push_back(std::move(d));
}
void Ui::detail_picture(ByteSpan png) {
    static constexpr char k[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out = "data:image/png;base64,";
    for (size_t i = 0; i < png.size(); i += 3) {
        const u32 n = u32(png[i]) << 16 | (i + 1 < png.size() ? u32(png[i + 1]) << 8 : 0) | (i + 2 < png.size() ? u32(png[i + 2]) : 0);
        out += k[n >> 18], out += k[n >> 12 & 63];
        out += i + 1 < png.size() ? k[n >> 6 & 63] : '=';
        out += i + 2 < png.size() ? k[n & 63] : '=';
    }
    details.push_back(item("picture"));
    details.back().src = std::move(out);
}

// --- cars ---

const CarCatalog::Car* CarCatalog::find(const std::string& label) const {
    for (const Car& c : cars_)
        if (c.label == label) return &c;
    return nullptr;
}

std::string CarCatalog::name(const std::string& label) const {
    const Car* c = find(label);
    return c ? c->name : label;
}

const std::vector<CarCatalog::Paint>& CarCatalog::paints(const std::string& label) {
    auto& list = paints_[label];
    if (!list.empty()) return list;
    if (read_ && find(label)) list = read_(label);
    if (list.empty()) list = {{"Color 1", {}, 0, false}};
    for (size_t k = 0; k < list.size(); ++k) {
        if (list[k].name.empty()) list[k].name = "Color " + std::to_string(k + 1);
        list[k].pick = int(k); // this port installs no liveries after a car's own paints
    }
    return list;
}

int CarCatalog::pick(const std::string& label, int place) {
    const auto& list = paints(label);
    return place >= 0 && size_t(place) < list.size() ? list[size_t(place)].pick : place;
}

int CarCatalog::place(const std::string& label, int pick) {
    const auto& list = paints(label);
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].pick == pick) return int(i);
    return -1;
}

std::shared_ptr<CarCatalog> CarCatalog::of(App& app) { return app.cars(); }

// --- the pickers, as pages ---

namespace {

std::string price_of(u32 price) {
    std::string n = std::to_string(price);
    for (int i = int(n.size()) - 3; i > 0; i -= 3) n.insert(size_t(i), ",");
    return "Cr. " + n;
}

bool matches(const std::string& text, const std::string& query) {
    return query.empty() || gt3r::to_lower(text).find(gt3r::to_lower(query)) != std::string::npos;
}

// The shared part of the two pickers: rows, a Search field, Back a page at a time.
class PickerScreen : public Screen {
public:
    void update(App& app, double) override {
        if (keep_open_ && !keep_open_(app)) return app.pop();
        if (field_.active()) {
            if (field_.update(app) == TextField::Result::Done) search(std::string(gt3r::trim(field_.text)));
            return;
        }
        build(app);
        const auto done = rows_.update(app);
        if (go_) return std::exchange(go_, {})();
        if (!done.consumed && app.menu().pressed(PadButton::Triangle)) back(app);
    }

protected:
    virtual void build(App& app) = 0;
    virtual void back(App& app) { app.pop(); }
    virtual void search(std::string query) = 0;

    void search_row(App& app, const std::string& filter) {
        rows_.action("Search", filter.empty() ? "All" : filter, "filter by name or ID", [this, &app, filter] {
            field_.open(app, "Search", "Done", filter);
        });
    }
    void button(const std::string& label, const std::string& value, const std::string& hint, std::function<void()> action) {
        rows_.action(label, value, hint, [this, action = std::move(action)] { go_ = action; });
    }

    PageRows rows_;
    TextField field_;
    std::function<void()> go_;
    std::function<bool(App&)> keep_open_;
};

class CarPickerScreen final : public PickerScreen {
public:
    CarPickerScreen(std::shared_ptr<CarCatalog> cars, CarPickerOptions options, std::function<void(const PickedCar&)> chosen)
        : cars_(std::move(cars)), options_(std::move(options)), chosen_(std::move(chosen)) {
        keep_open_ = options_.keep_open;
        if (options_.colors && !options_.now.label.empty()) options_.now.paint = cars_->place(options_.now.label, options_.now.paint);
    }

    void render(App& app, Ui& ui) override {
        build(app);
        const char* level = level_ == 0 ? "Makers" : level_ == 1 ? "Models" : "Paints";
        const std::string group = level_ == 2 ? cars_->name(label_) : maker_.empty() ? std::string("All cars") : maker_name_;
        ui.header("CarPicker", std::string("CarPicker|") + level + "|" + maker_ + "|" + (level_ == 2 ? label_ : ""), 1 + level_,
                  level_ == 0 ? options_.title : group, options_.title, level_ == 0 ? "" : options_.title);
        ui.list(rows_);
        field_.draw(ui);
        ui.footer(rows_.hint() + "   {Triangle} Back");
        const int at = rows_.selected - first_;
        if (at >= 0 && at < int(shown_.size())) {
            const std::string& label = shown_[size_t(at)];
            const int paint = level_ == 2 ? cars_->pick(label, at) : label == options_.now.label ? std::max(0, options_.now.paint) : 0;
            ui.detail_car(*cars_, label, paint);
            ui.detail_title(cars_->name(label));
            if (level_ == 2) ui.detail_note(cars_->paints(label)[size_t(at)].name);
            if (const auto* car = cars_->find(label); car && car->price) ui.detail_fact("Price", price_of(car->price));
        }
    }

private:
    bool allowed(const CarCatalog::Car& c) const { return !options_.allowed || options_.allowed(c); }

    void build(App& app) override {
        rows_.rows.clear();
        shown_.clear();
        if (level_ == 2) {
            const auto& paints = cars_->paints(label_);
            rows_.heading(cars_->name(label_));
            first_ = int(rows_.rows.size());
            for (size_t i = 0; i < paints.size(); ++i) {
                shown_.push_back(label_);
                button(paints[i].name, "", "choose", [this, &app, i] { done(app, label_, cars_->pick(label_, int(i))); });
            }
            if (rows_.selected < 0) rows_.selected = first_ + (label_ == options_.now.label ? std::max(0, options_.now.paint) : 0);
            return;
        }
        if (level_ == 0) {
            const auto* now = cars_->find(options_.now.label);
            if (now && allowed(*now)) button("Current: " + now->name, now->price ? price_of(now->price) : "", "choose", [this, &app, l = now->label] { choose(app, l); });
            search_row(app, {});
            std::map<std::string, std::pair<std::string, int>> makers; // by name shown
            int total = 0;
            for (const auto& c : cars_->cars()) {
                if (!allowed(c)) continue;
                ++total;
                if (c.maker.empty()) continue;
                auto& m = makers[c.maker];
                m.first = c.maker_key, ++m.second;
            }
            button("All cars", std::to_string(total), "list every car", [this] { group({}, {}); });
            rows_.heading("Makers");
            for (const auto& [name, m] : makers)
                button(name, std::to_string(m.second), "list the maker's cars", [this, key = m.first, name = name] { group(key, name); });
            first_ = 0;
            return;
        }
        search_row(app, filter_);
        first_ = int(rows_.rows.size());
        std::vector<const CarCatalog::Car*> list;
        for (const auto& c : cars_->cars())
            if (allowed(c) && (maker_.empty() || c.maker_key == maker_) && matches(c.name + " " + c.label, filter_)) list.push_back(&c);
        std::stable_sort(list.begin(), list.end(), [](const auto* a, const auto* b) { return a->name < b->name; });
        for (const auto* c : list) {
            shown_.push_back(c->label);
            button(c->name, c->price ? price_of(c->price) : c->year ? std::to_string(c->year) : "", "choose", [this, &app, l = c->label] { choose(app, l); });
        }
        if (list.empty()) rows_.info("No matches", "Clear the search to see everything.");
        else if (rows_.selected < 0) rows_.selected = first_;
    }

    void group(const std::string& key, const std::string& name) {
        level_ = 1, maker_ = key, maker_name_ = name, filter_.clear(), rows_.selected = -1;
    }
    void choose(App& app, const std::string& label) {
        if (!options_.colors) return done(app, label, label == options_.now.label ? std::max(0, options_.now.paint) : 0);
        from_ = level_, back_row_ = rows_.selected;
        level_ = 2, label_ = label, rows_.selected = -1;
    }
    void done(App& app, const std::string& label, int paint) {
        chosen_({label, paint});
        app.pop();
    }
    void back(App& app) override {
        if (level_ == 2) level_ = from_, rows_.selected = back_row_;
        else if (level_ == 1) level_ = 0, maker_.clear(), filter_.clear(), rows_.selected = -1;
        else app.pop();
    }
    void search(std::string query) override {
        if (level_ == 0) group({}, {});
        filter_ = std::move(query), rows_.selected = -1;
    }

    std::shared_ptr<CarCatalog> cars_;
    CarPickerOptions options_;
    std::function<void(const PickedCar&)> chosen_;
    int level_ = 0, from_ = 0, back_row_ = -1, first_ = 0;
    std::string maker_, maker_name_, label_, filter_;
    std::vector<std::string> shown_; // the car of each row from first_
};

class CoursePickerScreen final : public PickerScreen {
public:
    CoursePickerScreen(std::string origin, std::vector<gt3r::PickerCourse> courses, std::string current,
                       std::function<void(const std::string&)> chosen)
        : origin_(std::move(origin)), current_(std::move(current)), courses_(std::move(courses)), chosen_(std::move(chosen)) {}

    void render(App& app, Ui& ui) override {
        build(app);
        ui.header("CoursePicker", "CoursePicker||", 1, "Choose a course", origin_);
        ui.list(rows_);
        field_.draw(ui);
        ui.footer(rows_.hint() + "   {Triangle} Back");
        const int at = rows_.selected - 1;
        if (at < 0 || at >= int(shown_.size())) return;
        const auto& c = courses_[shown_[size_t(at)]];
        ui.detail_course(c.label, c.name);
        ui.detail_title(c.name);
        if (c.grid) ui.detail_fact("Grid limit", std::to_string(c.grid));
    }

private:
    void build(App& app) override {
        rows_.rows.clear();
        shown_.clear();
        search_row(app, filter_);
        for (size_t i = 0; i < courses_.size(); ++i) {
            const auto& c = courses_[i];
            if (!matches(c.name + " " + c.label, filter_)) continue;
            shown_.push_back(i);
            button(c.name, "", "choose", [this, &app, label = c.label] {
                chosen_(label);
                app.pop();
            });
            if (rows_.selected < 0 && c.label == current_) rows_.selected = int(rows_.rows.size()) - 1;
        }
        if (shown_.empty()) rows_.info("No matches", "Clear the search to see everything.");
        else if (rows_.selected < 0) rows_.selected = 1;
    }
    void search(std::string query) override { filter_ = std::move(query), rows_.selected = -1; }

    std::string origin_, current_, filter_;
    std::vector<gt3r::PickerCourse> courses_;
    std::vector<size_t> shown_;
    std::function<void(const std::string&)> chosen_;
};

} // namespace

std::unique_ptr<Screen> make_car_picker(App& app, std::shared_ptr<CarCatalog> cars, CarPickerOptions options,
                                        std::function<void(const PickedCar&)> chosen) {
    // A mod change can change what a paint number means: the page below reads again first.
    if (!options.keep_open) options.keep_open = [seen = app.mods_generation()](App& a) { return a.mods_generation() == seen; };
    return std::make_unique<CarPickerScreen>(std::move(cars), std::move(options), std::move(chosen));
}

std::unique_ptr<Screen> make_course_picker(App&, std::string origin, std::vector<gt3r::PickerCourse> courses, const std::string& current,
                                           std::function<void(const std::string&)> chosen) {
    return std::make_unique<CoursePickerScreen>(std::move(origin), std::move(courses), current, std::move(chosen));
}

// --- the app ---

void App::apply_screens() {
    for (; pops_ > 0; --pops_)
        if (!screens_.empty()) screens_.pop_back();
    for (auto& s : pending_) screens_.push_back(std::move(s));
    pending_.clear();
}

DiscData& App::data() {
    if (!data_) data_ = loader_(mods_dir_);
    return *data_;
}

void App::rescan_mods() {
    ++generation_;
    cars_.reset();
    data_ = loader_(mods_dir_);
}

std::shared_ptr<CarCatalog> App::cars() {
    if (!cars_) cars_ = std::make_shared<CarCatalog>(data().cars, data().paints);
    return cars_;
}

std::optional<Bytes> App::read(const std::string& path) {
    const auto& read = data().read;
    return read ? read(path) : std::nullopt;
}

campaign::Session& App::campaigns() {
    if (!campaigns_) campaigns_ = std::make_unique<campaign::Session>(*this);
    return *campaigns_;
}

namespace campaign {

std::vector<Manifest> Session::installed() {
    if (app.disc_info().game != Game::GT4) return {};
    return discover(app.mods(), app.disc_info());
}

std::shared_ptr<const Catalog> Session::catalog() { return app.catalog(); }

std::shared_ptr<const Resolved> Session::read(const Manifest& m) {
    auto* db = app.db();
    if (!db) throw FormatError("The car database could not be read.");
    return resolve(m, catalog(), app.mods(), *db);
}

std::shared_ptr<const Resolved> Session::find(const std::string& id, std::string& error) try {
    error.clear();
    if (id.empty()) return {};
    std::string why;
    for (const auto& m : installed()) {
        if (m.id != id) continue;
        if (!m.problem.empty()) {
            why = m.problem;
            continue;
        }
        auto c = read(m);
        error = c->error();
        return c->playable() ? c : nullptr;
    }
    error = why.empty() ? "Install or enable campaign " + id + " in Mods to open this save." : why;
    return {};
} catch (const std::exception& ex) {
    error = ex.what();
    return {};
}

} // namespace campaign

} // namespace camp::gt4r
