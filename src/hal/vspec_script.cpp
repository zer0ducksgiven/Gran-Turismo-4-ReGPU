// Vspec's changes to the game's menu scripts and layouts, made as the game reads them (hFileIO__read's override, by way
// of src/hal/regpu_menu.cpp). The scripts are GT4's own .adc files (tools/adc_dump.py describes the format):
//   "ADCH005", 0, code;  code = name, names, u32, u32, u32 count, instructions;  instruction = s32 line, u8 op, operands
// An edit names the function it is in and what it expects to find there: a file that differs is left as it is.
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "hal/disc_volume.h"
#include "hal/mod_events.h"
#include "hal/vspec.h"
#include "host/log.h"

namespace
{
enum Op : uint8_t { kArrayPush = 0, kAssign = 1, kAttributePush = 3, kBinaryOperator = 5, kCall = 6, kEval = 8, kFloatConst = 9, kFunctionDefine = 10, kIntConst = 12, kJump = 13, kJumpNotZero = 14, kJumpZero = 15, kLogicalAnd = 18, kLogicalOr = 19, kMethodDefine = 20, kModuleDefine = 21, kNop = 23, kPop = 24, kSetState = 27, kStaticDefine = 28, kStringConst = 29, kTryCatch = 32, kVariablePush = 36 };

// the operands of ops 0..36: u u32, s string, p a u32 count of strings, c code, b u8
const char* const kOperands[37] = { "u", "", "s", "s", "s", "s", "u", "sp", "", "u", "sc", "ps", "u", "u", "u", "u", "u", "s", "u", "u", "sc", "p", "", "", "", "u", "", "b",
    "s", "s", "u", "", "u", "s", "s", "p", "pu" };

struct Reader
{
    const std::string& d;
    size_t at;
    bool ok = true;

    uint32_t Number(uint32_t bytes)
    {
        uint32_t v = 0;
        if (at + bytes > d.size())
            ok = false;
        for (uint32_t i = 0; ok && i < bytes; i++)
            v |= uint32_t(uint8_t(d[at + i])) << (8 * i);
        at += bytes;
        return v;
    }
    std::string String()
    {
        const uint32_t n = Number(2);
        if (!ok || at + n > d.size())
            return ok = false, std::string();
        at += n;
        return d.substr(at - n, n);
    }
};

struct Instruction
{
    uint8_t op;
    size_t operands;
};
struct Function
{
    size_t count = 0, body = 0, end = 0; // where its instruction count, first instruction and end are
    std::vector<Instruction> list;
};

// the code at r; the functions (and methods) called want go to found
void Code(Reader& r, const std::string& self, const std::string& want, std::vector<Function>& found, int depth = 0)
{
    r.String();
    for (uint32_t n = r.Number(4); r.ok && n; n--)
        r.String();
    r.at += 8;
    const size_t countAt = r.at;
    const uint32_t count = r.Number(4);
    const bool mine = self == want;
    Function f{ countAt, r.at, 0, {} };
    for (uint32_t i = 0; r.ok && i < count; i++)
    {
        r.at += 4;
        const uint32_t op = r.Number(1);
        if (op >= 37 || depth > 16)
        {
            r.ok = false;
            return;
        }
        if (mine)
            f.list.push_back({ uint8_t(op), r.at });
        std::string name;
        for (const char* k = kOperands[op]; *k && r.ok; k++)
            switch (*k)
            {
            case 'u': r.at += 4; break;
            case 'b': r.at += 1; break;
            case 's': name = r.String(); break;
            case 'p':
                for (uint32_t n = r.Number(4); r.ok && n; n--)
                    r.String();
                break;
            case 'c': Code(r, name, want, found, depth + 1); break;
            }
    }
    f.end = r.at;
    if (mine && r.ok)
        found.push_back(std::move(f));
}

std::string Word(uint32_t v) { return std::string(reinterpret_cast<const char*>(&v), 4); }
std::string Text(const std::string& s) { return std::string{ char(s.size()), char(s.size() >> 8) } + s; }
std::string Line(Op op, const std::string& operands = {}) { return Word(0) + char(op) + operands; }

// the one function of that name that has known (a string or a name path's last part) in it
bool Find(const std::string& d, const char* name, const char* known, Function& f)
{
    if (d.size() < 8 || memcmp(d.data(), "ADCH005", 8))
        return false;
    Reader r{ d, 8 };
    std::vector<Function> all;
    Code(r, "", name, all);
    const std::string k = Text(known);
    std::erase_if(all, [&](const Function& a) { return d.find(k, a.body) >= a.end; });
    if (!r.ok || all.size() != 1)
        return false;
    f = std::move(all[0]);
    return true;
}

// a constant in a function: was -> now, where exactly that many instructions of that kind have it
bool SetConstant(std::string& d, const char* function, const char* known, Op op, uint32_t was, uint32_t now, size_t count = 1)
{
    Function f;
    if (!Find(d, function, known, f))
        return false;
    std::erase_if(f.list, [&](const Instruction& i) { return i.op != op || memcmp(&d[i.operands], &was, 4); });
    if (f.list.size() != count)
        return false;
    for (const Instruction& i : f.list)
        memcpy(&d[i.operands], &now, 4);
    return true;
}

// a string the script has once: a message's key, or (the game shows a key it has no text for as it is) the message itself
bool SetString(std::string& d, const char* was, const char* now)
{
    const std::string s = char(kStringConst) + Text(was);
    const size_t at = d.find(s);
    if (at == std::string::npos || d.find(s, at + 1) != std::string::npos)
        return false;
    d.replace(at, s.size(), char(kStringConst) + Text(now));
    return true;
}

// (a function returns the value its last Pop took, at SetState 1)
// a function's whole body, where it holds the string it is known by
bool SetBody(std::string& d, const char* function, const char* known, const std::vector<std::string>& body)
{
    Function f;
    if (!Find(d, function, known, f))
        return false;
    std::string code;
    for (const std::string& i : body)
        code += i;
    d.replace(f.body, f.end - f.body, code);
    const uint32_t n = uint32_t(body.size());
    memcpy(&d[f.count], &n, 4);
    return true;
}

// in a function, its one constant was becomes the instructions now(its index); jumps past it are moved along
bool SetCode(std::string& d, const char* function, const char* known, Op op, uint32_t was, std::vector<std::string> (*now)(uint32_t index))
{
    Function f;
    if (!Find(d, function, known, f))
        return false;
    size_t index = f.list.size();
    for (size_t i = 0; i < f.list.size(); i++)
        if (f.list[i].op == op && !memcmp(&d[f.list[i].operands], &was, 4))
        {
            if (index != f.list.size())
                return false;
            index = i;
        }
    if (index == f.list.size())
        return false;
    const std::vector<std::string> lines = now(uint32_t(index));
    for (const Instruction& i : f.list)
        if (i.op == kJump || i.op == kJumpNotZero || i.op == kJumpZero || i.op == kLogicalAnd || i.op == kLogicalOr || i.op == kTryCatch)
        {
            uint32_t to;
            memcpy(&to, &d[i.operands], 4);
            if (to > index)
                to += uint32_t(lines.size()) - 1, memcpy(&d[i.operands], &to, 4);
        }
    std::string code;
    for (const std::string& l : lines)
        code += l;
    d.replace(f.list[index].operands - 5, 9, code);
    const uint32_t n = uint32_t(f.list.size() + lines.size()) - 1;
    memcpy(&d[f.count], &n, 4);
    return true;
}

// lines put in a function before its instruction at, jumps moved to match; with slot, *slot is a variable slot of its own
// for them (a function's u32 before the one before its instruction count says how many it has), and lines() gets it
bool Insert(std::string& d, const Function& f, size_t at, std::vector<std::string> (*lines)(uint32_t slot, uint32_t at))
{
    if (at > f.list.size())
        return false;
    uint32_t slots;
    memcpy(&slots, &d[f.count - 8], 4);
    const std::vector<std::string> code = lines(slots, uint32_t(at));
    const uint32_t n = uint32_t(code.size());
    for (const Instruction& i : f.list)
        if (i.op == kJump || i.op == kJumpNotZero || i.op == kJumpZero || i.op == kLogicalAnd || i.op == kLogicalOr || i.op == kTryCatch)
        {
            uint32_t to;
            memcpy(&to, &d[i.operands], 4);
            if (to >= at)
                to += n, memcpy(&d[i.operands], &to, 4);
        }
    std::string bytes;
    for (const std::string& l : code)
        bytes += l;
    d.insert(at < f.list.size() ? f.list[at].operands - 5 : f.end, bytes);
    const uint32_t count = uint32_t(f.list.size()) + n, more = slots + 1;
    memcpy(&d[f.count], &count, 4);
    memcpy(&d[f.count - 8], &more, 4);
    return true;
}
bool Prepend(std::string& d, const char* function, const char* known, std::vector<std::string> (*now)(uint32_t slot, uint32_t at))
{
    Function f;
    return Find(d, function, known, f) && Insert(d, f, 0, now);
}
// the instruction after the first one of that op with operand text, then the first of op after it
size_t After(const std::string& d, const Function& f, Op op, const std::string& operands, Op then)
{
    size_t i = 0;
    while (i < f.list.size() && !(f.list[i].op == op && !d.compare(f.list[i].operands, operands.size(), operands)))
        i++;
    while (++i < f.list.size() && f.list[i - 1].op != then)
        ;
    return i;
}

uint32_t Bits(float v)
{
    uint32_t b;
    memcpy(&b, &v, 4);
    return b;
}

// Extreme Events open with the International B licence (GT4: with the GT World Championship won)
bool ExtremeAtInternationalB(std::string& d)
{
    return SetString(d, "you cannot play Extreme yet", "In order to enter the Extreme races,\r\nyou must hold the International B license.") &&
        SetBody(d, "canEntryExtreme", "pr_gtworld_1000",
        { Line(kVariablePush, Word(3) + Text("main") + Text("game") + Text("main::game") + Word(1)), Line(kEval), Line(kAttributePush, Text("race_record")), Line(kEval),
            Line(kAttributePush, Text("isLicensePassed")), Line(kEval), Line(kStringConst, Text("lib")), Line(kCall, Word(1)), Line(kEval), Line(kPop),
            Line(kSetState, std::string(1, 1)) });
}
// Endurance events open at 20% of the game (GT4: 25%; the script counts in tenths of a percent)
bool EnduranceAt20(std::string& d)
{
    return SetString(d, "you cannot play Endurance yet", "In order to enter the Endurance races, you must have\r\na game completion percentage of 20.") &&
        SetConstant(d, "canEntryEndurance", "getRaceEventRecordStatistics", kFloatConst, Bits(250.0f), Bits(200.0f));
}

// The Rigidity Refresher costs a quarter of the car's value, 35,000 at most (GT4: 50,000):
//   price = 50000;  ->  price = car.getUsedSellPrice() / 4; if (price > 35000) price = 35000;
bool RefresherPrice(std::string& d)
{
    return SetCode(d, "getPartsCondition", "getBodyLifeRate", kIntConst, 50000, [](uint32_t index) {
        const auto local = [](const char* name, uint32_t slot) { return Line(kVariablePush, Word(1) + Text(name) + Word(slot)); };
        std::vector<std::string> c{ local("car", 0), Line(kEval), Line(kAttributePush, Text("getUsedSellPrice")), Line(kEval), Line(kCall, Word(0)), Line(kEval),
            Line(kIntConst, Word(4)), Line(kBinaryOperator, Text("/")), Line(kAssign), Line(kPop), local("price", 7), Line(kEval), Line(kIntConst, Word(35000)),
            Line(kBinaryOperator, Text(">")), {}, local("price", 7), Line(kIntConst, Word(35000)) };
        c[14] = Line(kJumpZero, Word(index + uint32_t(c.size()) + 2)); // past the assignment that follows
        return c;
    });
}
// "Go to the Replay Theater?" before it opens (GT4 goes straight there): the game's own yes/no dialog, as its memory card
// questions use it; No returns as a cancelled choice does
bool ConfirmTheater(std::string& d)
{
    return Prepend(d, "onActivate", "load_replay", [](uint32_t slot, uint32_t) {
        return std::vector<std::string>{ Line(kVariablePush, Word(2) + Text("openConfirmDialog") + Text("openConfirmDialog") + Word(slot)), Line(kEval),
            Line(kVariablePush, Word(1) + Text("context") + Word(0)), Line(kEval), Line(kIntConst, Word(1)), Line(kStringConst, Text("Go to the Replay Theater?")),
            Line(kCall, Word(3)), Line(kEval), Line(kJumpZero, Word(10)), Line(kJump, Word(13)), Line(kIntConst, Word(2)), Line(kPop), Line(kSetState, std::string(1, 1)) };
    });
}

// The garage's maker list A to Z (GT4: the game's own order). A compare function goes into the garage's module, and the
// list is sorted as initTunerMenu gets it: list.sort(vspecLabelLess), by the makers' labels
bool MakersAToZ(std::string& d)
{
    Function root, menu;
    const std::string module = Word(3) + Text("GTmodeProject") + Text("GarageRoot") + Text("GTmodeProject::GarageRoot");
    if (!Find(d, "", "GTmodeProject::GarageRoot", root) || !Find(d, "initTunerMenu", "pickupTuner", menu))
        return false;
    const size_t sortAt = After(d, menu, kAttributePush, Text("pickupTuner"), kPop), defineAt = After(d, root, kModuleDefine, module, kNop);
    if (sortAt >= menu.list.size() || defineAt >= root.list.size())
        return false;
    // (the menu's function comes after the module's start, so it is changed first: the root's insertion moves it)
    return Insert(d, menu, sortAt, [](uint32_t slot, uint32_t) {
        const auto local = [](const char* name, uint32_t s) { return Line(kVariablePush, Word(1) + Text(name) + Word(s)); };
        return std::vector<std::string>{ local("list", 4), Line(kEval), Line(kAttributePush, Text("sort")), Line(kEval),
            Line(kVariablePush, Word(2) + Text("vspecLabelLess") + Text("vspecLabelLess") + Word(slot)), Line(kEval), Line(kCall, Word(1)), Line(kEval), Line(kPop) };
    }) && Find(d, "", "GTmodeProject::GarageRoot", root) && Insert(d, root, After(d, root, kModuleDefine, module, kNop), [](uint32_t, uint32_t) {
        const auto arg = [](const char* name, uint32_t s) { return Line(kVariablePush, Word(1) + Text(name) + Word(s)); };
        std::string code = Text("_tmp_gtmode.ad") + Word(2) + Text("a") + Text("b") + Word(3) + Word(2) + Word(8);
        for (const std::string& l : { arg("a", 0), Line(kEval), arg("b", 1), Line(kEval), Line(kBinaryOperator, Text("<")), Line(kPop), Line(kSetState, std::string(1, 1)),
                 Line(kSetState, std::string(1, 1)) })
            code += l;
        return std::vector<std::string>{ Line(kFunctionDefine, Text("vspecLabelLess") + code) };
    });
}

// Mod events (src/hal/mod_events.cpp): the halls' lists of EventData with ours at their ends. A list is an array of its own,
//   BeginnerHallEvents = [BeginnerHallEvents[0], ..., EventInfo("am_zzmy_cupx_0000")];
// made once AllEvents has the game's: the game's completion goes by AllEvents, and so leaves ours out.
std::vector<std::string> g_lines; // (what Insert's function gives)
std::vector<std::string> Lines(uint32_t, uint32_t) { return g_lines; }

// the operands of the first variable a function pushes with that path
std::string Variable(const std::string& d, const Function& f, const std::string& path)
{
    for (const Instruction& i : f.list)
        if (i.op == kVariablePush && !d.compare(i.operands, path.size(), path))
            return d.substr(i.operands, path.size() + 4);
    return {};
}
std::string Own(const char* name) { return Word(2) + Text(name) + Text(name); }
std::string OfEvents(const char* name) { return Word(3) + Text("EventData") + Text(name) + Text(std::string("EventData::") + name); }

bool EventLists(std::string& d)
{
    Function root;
    if (!Find(d, "", "BeginnerHallEvents", root))
        return false;
    const std::string info = Variable(d, root, Own("EventInfo"));
    size_t at = 0;
    while (at < root.list.size() && !(root.list[at].op == kStaticDefine && !d.compare(root.list[at].operands, 11, Text("AllEvents"))))
        at++;
    while (++at < root.list.size() && root.list[at - 1].op != kPop)
        ;
    if (info.empty() || at >= root.list.size())
        return false;
    g_lines.clear();
    for (const hal::ModEventList& l : hal::ModEventsLists())
    {
        const std::string list = Variable(d, root, Own(l.list.c_str()));
        uint32_t had = 0; // how many the game's has: what its array takes, the first after it
        for (size_t i = 0; i < root.list.size() && !list.empty() && !had; i++)
            if (root.list[i].op == kVariablePush && !d.compare(root.list[i].operands, list.size(), list))
                for (; i < root.list.size() && !had; i++)
                    if (root.list[i].op == kArrayPush)
                        memcpy(&had, &d[root.list[i].operands], 4);
        if (list.empty() || !had)
        {
            Log("events: GT Mode has no list %s, its events are left out", l.list.c_str());
            continue;
        }
        g_lines.push_back(Line(kVariablePush, list));
        for (uint32_t i = 0; i < had; i++)
            for (const std::string& line : { Line(kVariablePush, list), Line(kEval), Line(kIntConst, Word(i)), Line(kBinaryOperator, Text("[]")), Line(kEval) })
                g_lines.push_back(line);
        for (const std::string& code : l.codes)
            for (const std::string& line : { Line(kVariablePush, info), Line(kEval), Line(kStringConst, Text(code)), Line(kCall, Word(1)), Line(kEval) })
                g_lines.push_back(line);
        for (const std::string& line : { Line(kArrayPush, Word(had + uint32_t(l.codes.size()))), Line(kAssign), Line(kPop) })
            g_lines.push_back(line);
    }
    if (!Insert(d, root, at, Lines))
        return false;
    // the GT World Championship opens with the game's own Beginner and Professional events won: AllEvents[0] and [1]
    for (uint32_t i = 0; i < 2; i++)
    {
        const std::string was = OfEvents(i ? "ProfessionalHallEvents" : "BeginnerHallEvents"), now = OfEvents("AllEvents");
        Function f;
        if (!Find(d, "canEntryGTWorldChamp", "pr_gtworld_1000", f))
            return false;
        size_t k = 0;
        while (k < f.list.size() && !(f.list[k].op == kVariablePush && !d.compare(f.list[k].operands, was.size(), was)))
            k++;
        if (k + 1 >= f.list.size() || f.list[k + 1].op != kEval)
            return false;
        g_lines = { Line(kIntConst, Word(i)), Line(kBinaryOperator, Text("[]")), Line(kEval) };
        const size_t name = f.list[k].operands;
        if (!Insert(d, f, k + 2, Lines))
            return false;
        d.replace(name, was.size(), now);
    }
    return true;
}

struct Patch
{
    const char *file, *what;
    bool (*apply)(std::string& d);
};
constexpr Patch kPatches[] = {
    { "projects/gtmode/gtmode.adc", "Extreme Events at International B", ExtremeAtInternationalB },
    { "projects/gtmode/gtmode.adc", "Endurance events at 20%", EnduranceAt20 },
    { "projects/gtmode/gtmode.adc", "A question before the Replay Theater", ConfirmTheater },
    { "projects/gtmode/gtmode.adc", "Garage makers A to Z", MakersAToZ },
    { "projects/gtmode/gtmode.adc", "Rigidity Refresher at a quarter of the car's value", RefresherPrice },
};

bool Same(const char* path, const char* file)
{
    const size_t n = path ? strlen(path) : 0, w = strlen(file);
    return n >= w && !strcmp(path + n - w, file) && (n == w || path[n - w - 1] == '/');
}
}

bool hal::VspecFile(const char* path, std::string& text)
{
    const bool events = ModEventsAny() && Same(path, "projects/gtmode/gtmode.adc");
    if (!VspecOn() && !events)
        return false;
    bool changed = false;
    text.clear();
    for (const Patch& p : kPatches)
    {
        if (!VspecOn() || !Same(path, p.file))
            continue;
        if (text.empty())
        {
            const std::vector<uint8_t> d = DiscVolumeFile(p.file);
            text.assign(d.begin(), d.end());
        }
        const bool done = !text.empty() && p.apply(text);
        changed |= done;
        Log("vspec: %s: %s", p.what, done ? "in" : "the file is not as expected, left as it is");
    }
    if (events)
    {
        if (text.empty())
        {
            const std::vector<uint8_t> d = DiscVolumeFile("projects/gtmode/gtmode.adc");
            text.assign(d.begin(), d.end());
        }
        std::string with = text;
        const bool done = !with.empty() && EventLists(with);
        if (done)
            text.swap(with), changed = true;
        Log("events: the halls' lists: %s", done ? "in" : "the script is not as expected, no mod events");
    }
    return changed;
}

// the option screen's project: Arcade and 2 Player races up to 99 laps (GT4: 50), the range of their sliders
void hal::VspecOptions(std::string& text)
{
    if (!VspecOn())
        return;
    int n = 0;
    for (size_t at = 0; (at = text.find("{\"RaceLaps\"}", at)) != std::string::npos; at++)
    {
        const size_t range = text.find("range [2]", at), most = range == std::string::npos ? range : text.find("digit {50}", range);
        if (most != std::string::npos && most - range < 80)
            text.replace(most, 10, "digit {99}"), n++;
    }
    Log("vspec: up to 99 laps in %d of 2 options", n);
}
