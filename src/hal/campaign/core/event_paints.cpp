// From GT4 Revisited: src/gt4r/formats/db/event_paints.cpp. MIT, see ../LICENSE.
// This port has no custom liveries: a lineup's livery keeps its factory paint, the [liveries] lines are read and
// written back, and the campaign check reports them.
#include "hal/campaign/core/event_paints.h"

#include "hal/campaign/core/config.h"
#include "hal/campaign/core/mod_event_format.h"

#include <algorithm>
#include <set>

namespace camp::gt4r::db {
namespace {

constexpr u32 kFirstHandle = 0x80000000u;

template<class F>
void each_lineup(EventDefinition& d, F visit) {
    visit("field", d.field);
    if (!d.championship)
        for (size_t i = 0; i < d.races.size(); ++i) visit("race" + std::to_string(i + 1), d.races[i].opponents);
}

} // namespace

int EventPaint::pick() const { return -1; }

std::optional<EventPaint> installed_event_paint(const std::string&, int) { return std::nullopt; }

u32 EventDefinition::remember(EventPaint ref) {
    auto i = std::find(liveries.begin(), liveries.end(), ref);
    if (i != liveries.end()) return kFirstHandle + u32(i - liveries.begin());
    liveries.push_back(std::move(ref));
    return kFirstHandle + u32(liveries.size() - 1);
}

u32 EventDefinition::select_paint(const std::string& car, int pick) {
    if (auto ref = installed_event_paint(car, pick)) return remember(std::move(*ref));
    return u32(pick);
}

const EventPaint* EventDefinition::paint(u32 color) const {
    return color >= kFirstHandle && color - kFirstHandle < liveries.size() ? &liveries[color - kFirstHandle] : nullptr;
}

int EventDefinition::pick(u32 color) const {
    if (const auto* ref = paint(color)) {
        const int index = ref->pick();
        return index < 0 ? ref->finish : index;
    }
    return color == 0xFFFFFFFFu ? -1 : int(color);
}

std::optional<EventDefinition> parse_event(std::string_view text, const std::string& id, std::string* error, std::vector<std::string>* warnings) {
    // Read GT Mode's longer championships with the same per-round validation as ordinary events.
    auto base = gt3r::data::parse_mod_event(text, id, error, warnings, 99);
    if (!base) return std::nullopt;
    EventDefinition d(std::move(*base));
    auto ini = gt3r::IniDocument::parse(text);
    ini.drop_value_comments();
    std::string bad;
    std::set<std::string> seen;
    each_lineup(d, [&](const std::string& section, auto& entries) {
        for (size_t i = 0; i < entries.size(); ++i) {
            auto& c = entries[i];
            const std::string key = section + "." + std::to_string(i + 1);
            const auto value = ini.get("liveries", key);
            if (c.color >= kFirstHandle && c.color != 0xFFFFFFFFu) bad = key + " has an invalid paint number";
            if (!value) continue;
            seen.insert(key);
            const auto split = value->find(',');
            const std::string car(gt3r::trim(value->substr(0, split)));
            const std::string name(gt3r::trim(value->substr(split + 1)));
            if (split == std::string::npos || car.empty() || name.find('/') == std::string::npos ||
                name.front() == '/' || name.back() == '/' || name.find(',') != name.npos || c.color >= 255) {
                bad = "[liveries] " + key + " needs a car, mod/livery and a factory paint in the lineup";
                continue;
            }
            c.color = d.remember({car, name, int(c.color)});
        }
    });
    if (const auto* refs = ini.find("liveries"))
        for (const auto& [key, value] : refs->entries)
            if (!seen.erase(key)) bad = "[liveries] " + key + " needs one corresponding opponent";
    if (!bad.empty()) {
        if (error) *error = bad;
        return std::nullopt;
    }
    return d;
}

std::string format_event(const EventDefinition& def) {
    EventDefinition d = def;
    gt3r::IniDocument refs;
    each_lineup(d, [&](const std::string& section, auto& entries) {
        for (size_t i = 0; i < entries.size(); ++i)
            if (const auto* p = d.paint(entries[i].color)) {
                refs.set("liveries", section + "." + std::to_string(i + 1), p->car + ", " + p->id);
                entries[i].color = u32(p->finish);
            }
    });
    std::string text = gt3r::data::format_mod_event(d);
    if (!refs.sections().empty()) text += "\n" + refs.serialize();
    return text;
}

} // namespace camp::gt4r::db
