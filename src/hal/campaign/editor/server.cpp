#include "hal/campaign/editor/server.h"

#include <algorithm>
#include <cstdio>

namespace camp::gt4r {
namespace {

using json::Value;

struct Refused {
    std::string why;
};

double number(const Value& request, const char* key) {
    const auto* v = request.get(key);
    if (!v || v->type != Value::Type::Number) throw Refused{std::string("\"") + key + "\" is missing."};
    return v->n;
}

int whole(const Value& request, const char* key) {
    const double n = number(request, key);
    if (n < -1000000000 || n > 1000000000) throw Refused{std::string("\"") + key + "\" is out of range."};
    return int(n);
}

// A string or null.
std::optional<std::string> optional_text(const Value& request, const char* key) {
    const auto* v = request.get(key);
    if (!v || v->type == Value::Type::Null) return std::nullopt;
    if (v->type != Value::Type::String) throw Refused{std::string("\"") + key + "\" must be text."};
    return v->s;
}

// Action rows that change something in place have no chevron.
bool goes(const PageRow& r) {
    for (const char* stays : {"Undo", "Reset", "Clear", "Restore original", "Restore disc", "Remove", "Check again",
                              "Add required mods", "Test campaign", "Export ZIP"})
        if (r.label.starts_with(stays)) return false;
    return true;
}

const char* kind_name(PageRow::Kind k) {
    switch (k) {
    case PageRow::Kind::Action: return "action";
    case PageRow::Kind::Choice: return "choice";
    case PageRow::Kind::Slider: return "slider";
    case PageRow::Kind::Heading: return "heading";
    default: return "info";
    }
}

Value row_json(const PageRow& r, bool submit) {
    Value o = Value::object();
    o.add("kind", kind_name(r.kind)).add("label", r.label);
    switch (r.kind) {
    case PageRow::Kind::Heading: break;
    case PageRow::Kind::Info: o.add("value", r.value).add("bad", r.bad); break;
    case PageRow::Kind::Action:
        o.add("value", r.value).add("hint", r.press_hint).add("other", r.other ? r.other_hint : std::string())
            .add("enabled", r.enabled).add("bad", r.bad).add("go", !submit && goes(r));
        break;
    case PageRow::Kind::Choice: {
        Value options = Value::array();
        for (const auto& name : r.options) options.push(name);
        o.add("options", std::move(options)).add("current", int(r.current)).add("hint", r.press_hint).add("enabled", r.enabled);
        break;
    }
    case PageRow::Kind::Slider: o.add("value", r.value).add("fraction", double(r.fraction)).add("hint", r.press_hint); break;
    }
    return o;
}

} // namespace

Value Server::details() const {
    Value list = Value::array();
    for (const auto& d : view_.details) {
        Value o = Value::object();
        o.add("t", d.t);
        if (d.t == "title" || d.t == "heading" || d.t == "note") o.add("text", d.text);
        else if (d.t == "text") o.add("text", d.text).add("bad", d.bad);
        else if (d.t == "fact") o.add("label", d.label).add("value", d.value);
        else if (d.t == "course") o.add("id", d.id).add("name", d.name);
        else if (d.t == "car") o.add("id", d.id).add("name", d.name).add("paint", d.paint).add("color", d.color);
        else if (d.t == "picture") o.add("src", d.src);
        list.push(std::move(o));
    }
    return list;
}

Value Server::view() const {
    Value v = Value::object();
    Value note;
    if (!view_.note.empty()) note = Value::object().add("text", view_.note).add("bad", view_.note_bad);
    Value rows = Value::array();
    for (size_t i = 0; i < view_.rows.size(); ++i) rows.push(row_json(view_.rows[i], int(i) == view_.submit));
    Value field, question, file, launch;
    if (view_.field) field = Value::object().add("label", view_.field->label).add("text", view_.field->text).add("numeric", view_.field->numeric);
    if (view_.question) {
        Value lines = Value::array();
        for (const auto& line : view_.question->lines) lines.push(line);
        question = Value::object().add("title", view_.question->title).add("lines", std::move(lines))
                       .add("yes", view_.question->yes).add("no", view_.question->no);
    }
    if (view_.file) {
        Value filters = Value::array();
        for (const auto& [name, pattern] : view_.file->filters) filters.push(Value::array().push(name).push(pattern));
        file = Value::object().add("mode", view_.file->mode).add("name", view_.file->name).add("filters", std::move(filters));
    }
    if (app_.launching) launch = Value::object().add("campaign", app_.launching->campaign).add("folder", app_.launching->folder);
    v.add("rev", rev_).add("page", view_.page).add("key", view_.key).add("depth", view_.depth).add("title", view_.title)
        .add("parent", view_.parent).add("name", view_.name).add("note", std::move(note)).add("rows", std::move(rows))
        .add("selected", view_.selected).add("submit", view_.submit).add("hint", view_.hint).add("details", details())
        .add("field", std::move(field)).add("question", std::move(question)).add("file", std::move(file))
        .add("launch", std::move(launch)).add("closed", closed_);
    return v;
}

void Server::open() {
    if (app_.top()) return;
    app_.close_all();
    app_.push(make_campaign_creator_screen(app_));
    app_.apply_screens();
    closed_ = false;
}

void Server::tick(Input input) {
    app_.input = std::move(input);
    if (auto* top = app_.top()) top->update(app_, 0);
    app_.apply_screens();
    // Once more with nothing asked: the page below a closed one reads again.
    app_.input = {};
    if (auto* top = app_.top()) top->update(app_, 0);
    app_.apply_screens();
    app_.input = {};
    if (!app_.top()) closed_ = true, app_.launching.reset();
}

void Server::render() {
    Ui ui;
    if (auto* top = app_.top()) top->render(app_, ui);
    else ui = view_, ui.rows.clear(), ui.details.clear(), ui.field.reset(), ui.question.reset(), ui.file.reset(), ui.note.clear(), ui.selected = -1, ui.submit = -1;
    view_ = std::move(ui);
    // The revision changes with what a command can name, not with the selection or the pane beside it.
    Value v = view();
    std::erase_if(v.members, [](const auto& m) { return m.first == "rev" || m.first == "selected" || m.first == "details" || m.first == "hint"; });
    if (auto now = v.dump(); now != last_) last_ = std::move(now), ++rev_;
}

Value Server::campaigns() {
    Value list = Value::array();
    for (const auto& m : app_.campaigns().installed()) {
        std::string error = m.problem;
        bool playable = false;
        if (error.empty()) try {
                const auto c = app_.campaigns().read(m);
                playable = c->playable();
                error = c->error();
            } catch (const std::exception& e) {
                error = e.what();
            }
        list.push(Value::object().add("id", m.id).add("name", m.name).add("author", m.author).add("version", m.version)
                      .add("description", m.description).add("mod", m.mod).add("disc", m.requirement()).add("problem", m.problem)
                      .add("playable", playable).add("error", error));
    }
    return list;
}

Value Server::dispatch(const Value& request, const std::string& cmd) {
    Value reply = Value::object();
    const auto with_view = [&] {
        render();
        reply.add("view", view());
        return reply;
    };
    if (cmd == "quit") {
        done_ = true;
        return reply;
    }
    if (cmd == "campaigns") {
        reply.add("campaigns", campaigns());
        return reply;
    }
    if (cmd == "reload") {
        app_.rescan_mods();
        open();
        tick({});
        return with_view();
    }
    const bool first = !app_.top();
    if (cmd == "view") {
        open();
        return with_view();
    }
    static const std::string kCommands[] = {"focus", "press", "other", "choose", "slide", "text", "answer", "file", "launched", "back"};
    if (std::find(std::begin(kCommands), std::end(kCommands), cmd) == std::end(kCommands)) throw Refused{"Unknown command."};
    open();
    if (first) return with_view(); // (nothing the request names is on screen any more)
    render();
    Input in;
    const bool field = view_.field.has_value(), question = view_.question.has_value(), file = view_.file.has_value(),
               launch = app_.launching.has_value(), dialog = field || question || file || launch;
    if (cmd == "focus" || cmd == "press" || cmd == "other" || cmd == "choose" || cmd == "slide") {
        const int rev = whole(request, "rev"), row = whole(request, "row");
        if (rev != rev_ || dialog || row < 0 || size_t(row) >= view_.rows.size() || !view_.rows[size_t(row)].selectable()) {
            reply.add("view", view());
            return reply;
        }
        in.row = row;
        in.kind = cmd == "focus" ? Input::Kind::Focus : cmd == "press" ? Input::Kind::Press : cmd == "other" ? Input::Kind::Other
                  : cmd == "choose" ? Input::Kind::Choose : Input::Kind::Slide;
        if (cmd == "choose") in.option = whole(request, "option");
        if (cmd == "slide") in.value = float(number(request, "value"));
    } else if (cmd == "text") {
        if (!field) throw Refused{"Nothing is waiting for text."};
        in.kind = Input::Kind::Text, in.text = optional_text(request, "value");
    } else if (cmd == "answer") {
        if (!question) throw Refused{"No question is open."};
        const auto* yes = request.get("yes");
        if (!yes || yes->type != Value::Type::Bool) throw Refused{"\"yes\" is missing."};
        in.kind = Input::Kind::Answer, in.yes = yes->b;
    } else if (cmd == "file") {
        if (!file) throw Refused{"No file is being chosen."};
        in.kind = Input::Kind::File, in.text = optional_text(request, "path");
    } else if (cmd == "launched") {
        if (!launch) throw Refused{"No game is being started."};
        const auto error = optional_text(request, "error");
        const auto done = std::move(app_.launching->done);
        app_.launching.reset();
        if (done) done(error.value_or(""));
    } else if (cmd == "back") {
        if (launch) throw Refused{"The game is starting."};
        in.kind = Input::Kind::Back;
    }
    if (cmd == "focus") {
        app_.input = std::move(in);
        if (auto* top = app_.top()) top->update(app_, 0);
        app_.apply_screens();
        app_.input = {};
        render();
        reply.add("details", details()).add("hint", view_.hint);
        return reply;
    }
    tick(std::move(in));
    return with_view();
}

std::string Server::handle(const std::string& line) {
    Value reply = Value::object(), id;
    try {
        const auto request = line.size() > 1u << 20 ? std::nullopt : json::parse(line);
        if (!request || request->type != Value::Type::Object) throw Refused{"That is not a request."};
        if (const auto* v = request->get("id"); v && (v->type == Value::Type::Number || v->type == Value::Type::String)) id = *v;
        const auto* cmd = request->get("cmd");
        if (!cmd || cmd->type != Value::Type::String) throw Refused{"\"cmd\" is missing."};
        Value body = dispatch(*request, cmd->s);
        reply.add("id", id).add("ok", true);
        for (auto& m : body.members) reply.members.push_back(std::move(m));
    } catch (const Refused& e) {
        reply = Value::object().add("id", id).add("ok", false).add("error", e.why);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "campaign editor: %s\n", e.what());
        reply = Value::object().add("id", id).add("ok", false).add("error", e.what());
    }
    return reply.dump();
}

} // namespace camp::gt4r
