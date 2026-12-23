// Vspec's changes to the game's menu scripts and layouts, made as the game reads them (hFileIO__read's override, by way
// of src/hal/regpu_menu.cpp). The scripts are GT4's own .adc files (tools/adc_dump.py describes the format):
//   "ADCH005", 0, code;  code = name, names, u32, u32, u32 count, instructions;  instruction = s32 line, u8 op, operands
// An edit names the function it is in and what it expects to find there: a file that differs is left as it is.
#include "hal/game_abi.h"
#include "hal/low_memory.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "hal/course_photos.h"
#include "hal/disc_volume.h"
#include "hal/menu_text.h"
#include "hal/mod_car4.h"
#include "hal/mod_events.h"
#include "hal/vspec.h"
#include "hal/vspec_used.h"
#include "hal/used_lots.h"
#include "hal/parts_icon.h"
#include "hal/auction_hall.h"
#include "hal/auction_icons.h"
#include "hal/parts_sheet.h"
#include "hal/map_models.h"
#include "hal/ztune_logo.h"
#include "host/log.h"
#include "host/settings.h"

// the game's side (src/game/runtime/vspec_car.c)
extern "C" int GT4_GAME_ABI gt4_vspec_event_won(const char* event);
extern "C" const char* GT4_GAME_ABI gt4_vspec_owned(const char* label);

namespace
{
enum Op : uint8_t { kArrayPush = 0, kAssign = 1, kAttributePush = 3, kBinaryOperator = 5, kCall = 6, kEval = 8, kFloatConst = 9, kFunctionDefine = 10, kIntConst = 12, kJump = 13, kJumpNotZero = 14, kJumpZero = 15, kLogicalAnd = 18, kLogicalOr = 19, kMethodDefine = 20, kModuleDefine = 21, kNilConst = 22, kNop = 23, kPop = 24, kSetState = 27, kStaticDefine = 28, kStringConst = 29, kTryCatch = 32, kUnaryOperator = 34, kVariablePush = 36 };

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

// the one function of that name that has known (a string or a name path's last part) in it; "a|b": both a and b
bool Find(const std::string& d, const char* name, const char* known, Function& f)
{
    if (d.size() < 8 || memcmp(d.data(), "ADCH005", 8))
        return false;
    Reader r{ d, 8 };
    std::vector<Function> all;
    Code(r, "", name, all);
    for (std::string_view rest = known;;)
    {
        const size_t bar = rest.find('|');
        const std::string k = Text(std::string(rest.substr(0, bar)));
        std::erase_if(all, [&](const Function& a) { return d.find(k, a.body) >= a.end; });
        if (bar == std::string_view::npos)
            break;
        rest.remove_prefix(bar + 1);
    }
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

constexpr uint32_t kStack = 16; // enough values for any line of ours
// lines put in a function before its instruction at, jumps moved to match; slot is the first of own variable slots
// for them (a function's u32 before the one before its instruction count says how many it has), and lines() gets it
// (a jump to at goes past them, or with reached to them)
bool Insert(std::string& d, const Function& f, size_t at, std::vector<std::string> (*lines)(uint32_t slot, uint32_t at), uint32_t own = 1, bool reached = false)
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
            if (to > at || (to == at && !reached))
                to += n, memcpy(&d[i.operands], &to, 4);
        }
    std::string bytes;
    for (const std::string& l : code)
        bytes += l;
    d.insert(at < f.list.size() ? f.list[at].operands - 5 : f.end, bytes);
    const uint32_t count = uint32_t(f.list.size()) + n, more = slots + own;
    uint32_t stack; // the most values the function has waiting at once: the game gives it room for that many and no more
    memcpy(&stack, &d[f.count - 4], 4);
    stack += kStack;
    memcpy(&d[f.count], &count, 4);
    memcpy(&d[f.count - 4], &stack, 4);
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

// The tip after a car is bought (GT4: "fitted with Medium Sports Tires"), for the tyres of src/game/runtime/vspec_car.c
bool TyreTip(std::string& d)
{
    return SetString(d, "guide for tire", "Road cars now come on N3 Standard Tires, as they left the factory. Sports and Racing Tires have more grip "
        "and are sold at the tuning shops. The 3 types of Standard Tires are all free. Rally cars come with a set of dirt tires and a set of snow tires.");
}

// An event's power limit in the unit its page shows (GT4 compares the table's PS with a car's number as shown, so that a
// limit of 500 PS, "493HP" on the page, refuses a car of 493HP). Cars' own numbers: MCarGarage__getCurrentPower's override.
//   need_ps = race.getNeedPs();  ->  ... need_ps = main::menu::MUnit::GetPowerForDisplay(need_ps);
bool PowerLimit(std::string& d)
{
    Function f;
    if (!Find(d, "getViolatedRegulatoin", "getNeedPs", f))
        return false;
    const std::string needPs = Word(1) + Text("need_ps") + Word(20);
    const size_t at = After(d, f, kAttributePush, Text("getNeedPs"), kPop);
    if (at >= f.list.size() || f.list[at].op != kVariablePush || d.compare(f.list[at].operands, needPs.size(), needPs))
        return false;
    return Insert(d, f, at, [](uint32_t slot, uint32_t) {
        const std::string v = Line(kVariablePush, Word(1) + Text("need_ps") + Word(20));
        return std::vector<std::string>{ v,
            Line(kVariablePush, Word(5) + Text("main") + Text("menu") + Text("MUnit") + Text("GetPowerForDisplay") + Text("main::menu::MUnit::GetPowerForDisplay") + Word(slot)),
            Line(kEval), v, Line(kEval), Line(kCall, Word(1)), Line(kEval), Line(kAssign), Line(kPop) };
    });
}

// Course Registration (hidden on a PC until Vspec's Arcade Limits needs it, src/game/runtime/regpu_options.c) ticks the
// saved courses in its list, where one that is not open yet has no row: GT4 stops there.
//   SelectBox[code].active = true;  ->  if (SelectBox[code] != nil) ...
bool SavedCourses(std::string& d)
{
    Function f;
    if (!Find(d, "reflect", "buildLabelList", f))
        return false;
    const std::string code = Word(1) + Text("code") + Word(16);
    const size_t at = After(d, f, kVariablePush, code, kPop); // the loop's "code = list[i];" ends; the tick is the 10 instructions after it
    if (at + 10 >= f.list.size() || f.list[at].op != kVariablePush || f.list[at + 9].op != kPop)
        return false;
    return Insert(d, f, at, [](uint32_t slot, uint32_t index) {
        std::vector<std::string> c{ Line(kVariablePush, Word(4) + Text("Pane") + Text("ScrollBox") + Text("SelectBox") + Text("Pane::ScrollBox::SelectBox") + Word(slot)),
            Line(kEval), Line(kVariablePush, Word(1) + Text("code") + Word(16)), Line(kEval), Line(kBinaryOperator, Text("[]")), Line(kEval), Line(kNilConst),
            Line(kBinaryOperator, Text("==")), {} };
        c[8] = Line(kJumpNotZero, Word(index + uint32_t(c.size()) + 10));
        return c;
    });
}

// a car more in a maker's new car showroom, after another one or (after null) at its end
bool Sell(std::string& d, const std::string& maker, const char* label, const char* after = nullptr, bool classic = false)
{
    Function f;
    const std::string count = Text(maker + "_carnum"), list = Text(maker + "_carlist"), car = Text(after ? after : "");
    if (!Find(d, "", (maker + "_carlist").c_str(), f))
        return false;
    const auto has = [&](size_t i, Op op, const std::string& s) { return i < f.list.size() && f.list[i].op == op && !d.compare(f.list[i].operands, s.size(), s); };
    const auto number = [&](size_t i) { uint32_t v; memcpy(&v, &d[f.list[i].operands], 4); return v; };
    size_t num = 0; // (the new cars are the first of the file's modules, the old ones have lists of the same names)
    while (num < f.list.size() && !has(num, kStaticDefine, count))
        num++;
    if (classic)
        for (num++; num < f.list.size() && !has(num, kStaticDefine, count);)
            num++;
    num += 2; // past the variable: the number
    const size_t cars = num + 5; // past the assignment, the list's definition and its variable: the first car
    if (cars >= f.list.size() || f.list[num].op != kIntConst || !has(num + 3, kStaticDefine, list))
        return false;
    size_t end = cars, at = after && !*after ? cars : 0; // ("": first)
    for (; end < f.list.size() && f.list[end].op == kStringConst; end++)
        if (after && *after && has(end, kStringConst, car))
            at = end + 1;
    if (!after)
        at = end;
    if (!at || end >= f.list.size() || f.list[end].op != kArrayPush || number(end) != end - cars || number(num) != end - cars)
        return false;
    const uint32_t n = uint32_t(end - cars) + 1;
    memcpy(&d[f.list[num].operands], &n, 4);
    memcpy(&d[f.list[end].operands], &n, 4);
    static std::string sold;
    sold = label;
    return Insert(d, f, at, [](uint32_t, uint32_t) { return std::vector<std::string>{ Line(kStringConst, Text(sold)) }; }, 0);
}

// The Ford GT without stripes in Ford's new car showroom, after the striped one (GT4 only gives it as a prize)
bool PlainFordGT(std::string& d) { return Sell(d, "ford", "ford_gt_no_stripe_05", "ford_gt_05"); }

// The hidden cars (vspec_hidden.h) at their makers'
bool SellHidden(std::string& d)
{
    return Sell(d, "toyota", "esso_supra_01", "castrol_supra_01") && Sell(d, "toyota", "gt_one_race_99", "gt_one_race_exxon_99", true) &&
        Sell(d, "toyota", "altezza_rs200_98") && Sell(d, "toyota", "altezza_as200_98") && Sell(d, "toyota", "altezza_gita_as300_01") &&
        Sell(d, "hyundai", "coupe_27_v6_01", "tiburon_gt_v6_01") && Sell(d, "mini", "mini_cooper_13i_98", "mini_cooper_s_02");
}
// Spec II's cars (from the user's own image, vspec.cpp) at their makers', when there is one
bool SellSpecII(std::string& d)
{
    if (!hal::SpecIIOn())
        return true;
    bool ok = true;
    const auto sell = [&](const char* maker, const char* car, const char* after = nullptr, bool classic = false) {
        if (!Sell(d, maker, car, after, classic))
            Log("vspec: no place for %s at %s's", car, maker), ok = false;
    };
    // where GT4 would have them: road cars by price, then concepts, then race cars (each list's own order)
    sell("hyundai", "click_r_04", ""), sell("hyundai", "tiburon_turbulence_99", "click_r_04"); // Cr. 10,000 and 14,080
    sell("hyundai", "tascani_ccs_03", "clix_concept_01");                                       // a concept
    sell("fpv", "fpv_gt_no_stripe_04", "fpv_gt_04");
    sell("lexus", "lexus_is200_gt1_race_04"); // the race car, last
    sell("mazda", "mx5_gms_05", "miata_1800_rs_04"); // with the other MX-5s
    sell("nissan", "primera_20te_90", "cube_ex_2wd_02"); // Cr. 22,840: before the Primera 20V
    sell("peugeot", "_206_wrc_99", "_206_wrc_exxon_99");
    sell("peugeot", "_905b_evo1_92", "_905b_evo1_exxon_92", true); // the legends, with the other 905
    sell("vauxhall", "vauxhall_astra_race_00", "vauxhall_vx220_turbo_00"); // the race cars: Cr. 550,000, then the Calibra
    return ok;
}
// Arcade's own car lists (projects/arcade/US_carlist.adc, one per maker) have the same shape as the dealers': the extra cars go in
// them too, or Arcade never offers them. A car whose neighbour is not there goes last. (Arcade's lists by year hold the older cars only: left alone.)
bool SellArcade(std::string& d, const char* maker, const char* car, const char* after = nullptr)
{
    return (after && Sell(d, maker, car, after)) || Sell(d, maker, car);
}
bool ArcadePlainFordGT(std::string& d) { return SellArcade(d, "ford", "ford_gt_no_stripe_05", "ford_gt_05"); }
bool ArcadeHidden(std::string& d)
{
    return SellArcade(d, "toyota", "esso_supra_01", "castrol_supra_01") && SellArcade(d, "toyota", "gt_one_race_99", "gt_one_race_exxon_99") &&
        SellArcade(d, "toyota", "altezza_rs200_98") && SellArcade(d, "toyota", "altezza_as200_98") && SellArcade(d, "toyota", "altezza_gita_as300_01") &&
        SellArcade(d, "hyundai", "coupe_27_v6_01", "tiburon_gt_v6_01") && SellArcade(d, "mini", "mini_cooper_13i_98", "mini_cooper_s_02");
}
// (Arcade has no page for Vauxhall's maker: its cars are listed with Opel's, their twins)
bool ArcadeVauxhall(std::string& d)
{
    bool ok = true;
    for (const char* car : { "vauxhall_corsa_comf_14_3dr_01", "vauxhall_tigra_16i_99", "vauxhall_vectra_32v6_jp_03", "vauxhall_vx220_00", "vauxhall_vx220_turbo_00",
             "vauxhall_calibra_race_94" })
        ok = SellArcade(d, "opel", car) && ok;
    return ok;
}
bool ArcadeSpecII(std::string& d)
{
    if (!hal::SpecIIOn())
        return true;
    bool ok = true;
    const auto sell = [&](const char* maker, const char* car, const char* after = nullptr) {
        if (!SellArcade(d, maker, car, after))
            Log("vspec: no place for %s in Arcade's %s list", car, maker), ok = false;
    };
    sell("hyundai", "click_r_04", ""), sell("hyundai", "tiburon_turbulence_99", "click_r_04"), sell("hyundai", "tascani_ccs_03", "clix_concept_01");
    sell("fpv", "fpv_gt_no_stripe_04", "fpv_gt_04");
    sell("lexus", "lexus_is200_gt1_race_04");
    sell("mazda", "mx5_gms_05", "miata_1800_rs_04");
    sell("nissan", "primera_20te_90", "cube_ex_2wd_02");
    sell("peugeot", "_206_wrc_99", "_206_wrc_exxon_99");
    sell("peugeot", "_905b_evo1_92", "_905b_evo1_exxon_92");
    sell("opel", "vauxhall_astra_race_00");
    return ok;
}

// Vauxhall's dealership is all there, with its logo, history and tune shop: the UK page shows a maker once it has cars
bool Vauxhall(std::string& d)
{
    Function f;
    if (!Find(d, "", "volvo_carlist", f))
        return false;
    size_t at = 0; // the end of the new cars' module
    while (at < f.list.size() && f.list[at].op != kSetState)
        at++;
    if (at >= f.list.size())
        return false;
    while (at && f.list[at].op != kNop) // (a mod's new cars come after it)
        at--;
    if (!at)
        return false;
    return Insert(d, f, at, [](uint32_t slot, uint32_t) {
        constexpr const char* kCars[] = { "vauxhall_corsa_comf_14_3dr_01", "vauxhall_tigra_16i_99", "vauxhall_vectra_32v6_jp_03", "vauxhall_vx220_00",
            "vauxhall_vx220_turbo_00", "vauxhall_calibra_race_94" };
        const auto variable = [](const std::string& name, uint32_t at) { return Line(kVariablePush, Word(2) + Text(name) + Text(name) + Word(at)); };
        std::vector<std::string> c{ Line(kStaticDefine, Text("vauxhall_carnum")), variable("vauxhall_carnum", slot), Line(kIntConst, Word(uint32_t(std::size(kCars)))),
            Line(kAssign), Line(kPop), Line(kStaticDefine, Text("vauxhall_carlist")), variable("vauxhall_carlist", slot + 1) };
        for (const char* car : kCars)
            c.push_back(Line(kStringConst, Text(car)));
        c.insert(c.end(), { Line(kArrayPush, Word(uint32_t(std::size(kCars)))), Line(kAssign), Line(kPop) });
        return c;
    }, 2);
}

// The prizes (PresentData): lists of strings, one a prize. Here the places of their strings in the script
struct Prizes
{
    std::vector<size_t> condition, detail, content, content2;
};
std::string StringAt(const std::string& d, size_t at) { return d.substr(at + 2, uint8_t(d[at]) | uint8_t(d[at + 1]) << 8); }
bool ReadPrizes(const std::string& d, Prizes& p)
{
    Function f;
    if (!Find(d, "", "PresentData", f))
        return false;
    const std::pair<const char*, std::vector<size_t>*> lists[] = { { "condition_carlist", &p.condition }, { "detail_carlist", &p.detail },
        { "content_carlist", &p.content }, { "content2_carlist", &p.content2 } };
    std::vector<size_t>* list = nullptr;
    bool here = false;
    for (const Instruction& i : f.list)
        if (i.op == kStaticDefine)
        {
            const std::string name = StringAt(d, i.operands);
            here |= name == "condition_carnum"; // the module's first
            list = nullptr;
            for (const auto& [n, l] : lists)
                if (here && name == n && l->empty())
                    list = l;
        }
        else if (i.op == kStringConst && list)
            list->push_back(i.operands);
    const size_t n = p.condition.size();
    return n && p.detail.size() == n && p.content.size() == n && p.content2.size() == n;
}

// The randomizer's prize cars (hal::VspecSeed): the cars the events give, dealt out again by the seed. The same seed
// always gives the same list, every car can still be won, and no event keeps its own. A number after a car
// is its colour and goes with it, a word (ending) belongs to the event. Licences, missions and the rest keep theirs
bool ShufflePrizes(std::string& d)
{
    uint64_t state;
    if (!hal::VspecSeed("prizes", state))
        return true;
    Prizes p;
    if (!ReadPrizes(d, p))
        return false;
    std::vector<size_t> rows;
    for (size_t i = 0; i < p.condition.size(); i++)
        if (StringAt(d, p.condition[i]) == "win")
            rows.push_back(i);
    std::vector<size_t> from = rows;
    for (size_t i = from.size(); i-- > 1;) // (one cycle through them all: none stays)
    {
        uint64_t z = state += 0x9E3779B97F4A7C15;
        z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9;
        z = (z ^ z >> 27) * 0x94D049BB133111EB;
        std::swap(from[i], from[size_t((z ^ z >> 31) % i)]);
    }
    const auto colour = [&](size_t row) {
        const std::string c = StringAt(d, p.content2[row]);
        return !c.empty() && c.find_first_not_of("0123456789") == std::string::npos ? c : std::string();
    };
    for (size_t i = 0; i < rows.size(); i++) // a row has room for a colour or a word: a coloured car goes on to another event
        if (colour(rows[i]).empty() && StringAt(d, p.content2[rows[i]]) != "-" && !colour(from[i]).empty())
            for (size_t j = 0; j < rows.size(); j++)
                if (j != i && colour(from[j]).empty() && from[j] != rows[i] && from[i] != rows[j] && (StringAt(d, p.content2[rows[j]]) == "-" || !colour(rows[j]).empty()))
                {
                    std::swap(from[i], from[j]);
                    break;
                }
    std::vector<std::pair<size_t, std::string>> now; // where, and the new string
    for (size_t i = 0; i < rows.size(); i++)
    {
        now.emplace_back(p.content[rows[i]], StringAt(d, p.content[from[i]]));
        const std::string own = colour(rows[i]), its = colour(from[i]);
        if (!its.empty() || !own.empty())
            now.emplace_back(p.content2[rows[i]], its.empty() ? "-" : its);
    }
    std::sort(now.begin(), now.end(), [](const auto& a, const auto& b) { return a.first > b.first; }); // from the end: the places before stay
    for (const auto& [at, text] : now)
        d.replace(at, 2 + StringAt(d, at).size(), Text(text));
    Log("vspec: prize cars dealt out by the seed: %zu events", rows.size());
    return true;
}

// The prize cars that no shop of GT4's has are in their maker's new car showroom once you have earned one: its event is won
// (src/game/runtime/vspec_car.c) or one is in the garage. The game reads this file each time it comes back to GT Mode.
// Not here: the Formula Gran Turismo, which has no maker with a showroom, and two RX-8 prototypes without a price.
// GT4_VSPEC_EARNED=1 has them all, for tests
struct PrizeForSale
{
    const char *maker, *label;
};
constexpr PrizeForSale kPrizesForSale[] = {
    { "mazda", "_110s_67" },
    { "volvo", "_240_glt_estate_88" },
    { "nissan", "_350z_lm_us_02" },
    { "toyota", "altezza_lm_race_00" },
    { "chevrolet", "camaro_race_00" },
    { "chevrolet", "corvette_z06_race_63" },
    { "mitsubishi", "cz3_tar_wrc_01" },
    { "lotus", "elise_type72_01" },
    { "ford", "escort_wrc_98" },
    { "ford", "ford_gt_concept_gulf_02" },
    { "ford", "ford_gt_lm_sp2_04" },
    { "mitsubishi", "fto_lm_race_00" },
    { "nissan", "gtr_concept_lm_01" },
    { "subaru", "impreza_lm_race_00" },
    { "mg_mini", "mgf_vvc_97" },
    { "mazda", "murao_rx7_03" },
    { "honda", "nsx_r_proto_lm_01" },
    { "honda", "nsx_r_proto_lm_road_01" },
    { "nissan", "r34_gtr_v_gtcolor_01" },
    { "nissan", "r34_gtr_v_gtcolor_pc_01" },
    { "ford", "rs200_84" },
    { "toyota", "rsc_tmv_lm_01" },
    { "mazda", "rx7_lm_race_00" },
    { "mazda", "rx8_lm_01" },
    { "nissan", "sileighty_xx" },
    { "daihatsu", "storia_x4_98" },
    { "nissan", "stream_z_04" },
    { "jaguar", "xj220_gt_race_92" },
    { "pagani", "zonda_race_00" },
};
bool EarnedPrizes(std::string& d)
{
    const char* e = getenv("GT4_VSPEC_EARNED");
    const bool all = e && e[0] == '1';
    Prizes prizes;
    if (!ReadPrizes(d, prizes))
        return false;
    std::vector<std::string> won; // the cars of the events won, as they are dealt out now
    for (size_t i = 0; i < prizes.condition.size(); i++)
        if (StringAt(d, prizes.condition[i]) == "win" && gt4_vspec_event_won(hal::GameString(StringAt(d, prizes.detail[i]).c_str())))
            won.push_back(StringAt(d, prizes.content[i]));
    std::string names;
    for (const PrizeForSale& p : kPrizesForSale)
        if (all || std::find(won.begin(), won.end(), p.label) != won.end() || *gt4_vspec_owned(hal::GameString(p.label)))
        {
            if (!Sell(d, p.maker, p.label))
                return false;
            names += std::string(names.empty() ? "" : ", ") + p.label;
        }
    Log("vspec: prize cars on sale: %s", names.empty() ? "none earned yet" : names.c_str());
    return true;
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

// A week's used cars, usedcar/US_used0000.adc to 0099: per lot "usedcar_00_carlist" and "color_00_carlist", two lists of
// strings with one entry per car. Some of the everyday cars become cars of ours (vspec_used.h). The lists keep their
// length and order, since the save remembers what was sold by its place.
std::string UsedString(const std::string& d, size_t at) { return d.substr(at + 2, uint8_t(d[at]) | uint8_t(d[at + 1]) << 8); }
// where each lot's two lists have their strings
bool UsedLists(const std::string& d, std::vector<size_t> (&cars)[3], std::vector<size_t> (&colours)[3])
{
    Function f;
    if (!Find(d, "", "UsedCarData", f))
        return false;
    std::vector<size_t>* list = nullptr;
    for (const Instruction& i : f.list)
    {
        if (i.op == kStaticDefine)
        {
            const std::string name = UsedString(d, i.operands);
            list = nullptr;
            for (int lot = 0; lot < 3; lot++)
            {
                const std::string n = "0" + std::to_string(lot) + "_carlist";
                list = name == "usedcar_" + n ? &cars[lot] : name == "color_" + n ? &colours[lot] : list;
            }
        }
        else if (i.op == kStringConst && list)
            list->push_back(i.operands);
    }
    for (int lot = 0; lot < 3; lot++)
        if (cars[lot].size() != colours[lot].size())
            return false;
    return true;
}
bool UsedCars(std::string& d, uint32_t week, int& swapped)
{
    std::vector<size_t> cars[3], colours[3];
    if (!UsedLists(d, cars, colours))
        return false;
    const auto string = [&](size_t at) { return UsedString(d, at); };
    struct Lot
    {
        const UsedCar* cars;
        size_t count;
    };
    const Lot lots[3] = { { kUsed80s, std::size(kUsed80s) }, { kUsed90s, std::size(kUsed90s) }, { kUsedLate, std::size(kUsedLate) } };
    std::vector<std::pair<size_t, std::string>> now; // where, and the new string
    for (int lot = 0; lot < 3; lot++)
    {
        size_t n = 0;
        for (size_t i = 0; i < cars[lot].size() && n < lots[lot].count; i++)
        {
            const std::string was = string(cars[lot][i]);
            if (std::none_of(std::begin(kUsedEveryday), std::end(kUsedEveryday), [&](const char* e) { return was == e; }))
                continue;
            uint32_t h = 2166136261u ^ week; // by the car and the week: the same week always has the same cars
            for (const char c : was)
                h = (h ^ uint8_t(c)) * 16777619u;
            if ((h >> 16) % 2)
                continue;
            const UsedCar& car = lots[lot].cars[(week * 5 + n++) % lots[lot].count];
            now.emplace_back(cars[lot][i], car.name);
            now.emplace_back(colours[lot][i], std::to_string((h >> 20) % uint32_t(car.colours)));
        }
        swapped += int(n);
    }
    std::sort(now.begin(), now.end(), [](const auto& a, const auto& b) { return a.first > b.first; }); // from the end: the places before stay
    for (const auto& s : now)
        d.replace(s.first, 2 + string(s.first).size(), Text(s.second));
    return true;
}

// Z-tune's random lots (random_lots, src/hal/used_lots.cpp): each lot's cars are drawn every week from all those it has in
// any of GT4's hundred weeks (and Vspec's older ones, with used_cars), the card's own number deciding which; dearer cars come
// less often (a weight of one over the square root of the price), and the dearest tenth of a lot are tagged Rare. A list
// keeps its length, as the save marks what was sold by its place.
extern "C" int GT4_GAME_ABI gt4_vspec_car_price(const char* label); // src/game/runtime/vspec_car.c
extern "C" int GT4_GAME_ABI gt4_used_week(void);                    // src/game/runtime/used_lots.c
struct UsedPoolCar
{
    std::string label;
    int price;
};
const std::vector<UsedPoolCar>& UsedPool(int lot)
{
    static std::vector<UsedPoolCar> pools[3];
    static bool made = false;
    if (made)
        return pools[lot];
    made = true;
    std::vector<std::string> labels[3];
    const auto add = [&](int l, const std::string& label) {
        if (std::find(labels[l].begin(), labels[l].end(), label) == labels[l].end())
            labels[l].push_back(label);
    };
    for (int w = 0; w < 100; w++)
    {
        char path[32];
        snprintf(path, sizeof path, "usedcar/US_used%04d.adc", w);
        const std::vector<uint8_t> b = hal::DiscVolumeFile(path);
        const std::string d(b.begin(), b.end());
        std::vector<size_t> cars[3], colours[3];
        if (!d.empty() && UsedLists(d, cars, colours))
            for (int l = 0; l < 3; l++)
                for (const size_t at : cars[l])
                    add(l, UsedString(d, at));
    }
    if (hal::VspecFeature("used_cars"))
    {
        for (const UsedCar& c : kUsed80s)
            add(0, c.name);
        for (const UsedCar& c : kUsed90s)
            add(1, c.name);
        for (const UsedCar& c : kUsedLate)
            add(2, c.name);
    }
    for (int l = 0; l < 3; l++)
    {
        for (const std::string& label : labels[l])
            if (const int price = gt4_vspec_car_price(hal::GameString(label.c_str())); price > 0)
                pools[l].push_back({ label, price });
        std::sort(pools[l].begin(), pools[l].end(), [](const UsedPoolCar& a, const UsedPoolCar& b) { return a.price < b.price || (a.price == b.price && a.label < b.label); });
        const size_t rare = pools[l].size() - pools[l].size() / 10;
        for (size_t i = 0; i < pools[l].size(); i++)
            hal::UsedLotsRare(pools[l][i].label, i >= rare);
        Log("used lots: lot %d draws from %zu cars (%zu without a price left out), Rare from %d Cr.", l, pools[l].size(), labels[l].size() - pools[l].size(),
            pools[l].empty() ? 0 : pools[l][std::min(rare, pools[l].size() - 1)].price);
    }
    return pools[lot];
}
bool RandomUsedCars(std::string& d, uint32_t week, uint32_t salt)
{
    std::vector<size_t> cars[3], colours[3];
    if (!UsedLists(d, cars, colours))
        return false;
    std::vector<std::pair<size_t, std::string>> now; // where, and the new string
    for (int lot = 0; lot < 3; lot++)
    {
        const std::vector<UsedPoolCar>& pool = UsedPool(lot);
        if (pool.size() < cars[lot].size())
            return false;
        // n of the pool by weight, no car twice (Efraimidis and Spirakis: the n biggest of u^(1/w))
        std::vector<std::pair<double, size_t>> keys;
        for (size_t i = 0; i < pool.size(); i++)
        {
            const double u = (hal::UsedLotsHash(salt, week * 4 + uint32_t(lot), uint32_t(i)) + 1.0) / 4294967297.0;
            keys.push_back({ log(u) * sqrt(double(pool[i].price)), i });
        }
        std::partial_sort(keys.begin(), keys.begin() + cars[lot].size(), keys.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        std::vector<size_t> picked;
        for (size_t i = 0; i < cars[lot].size(); i++)
            picked.push_back(keys[i].second);
        std::sort(picked.begin(), picked.end()); // cheapest first
        for (size_t i = 0; i < picked.size(); i++)
            now.emplace_back(cars[lot][i], pool[picked[i]].label);
    }
    std::sort(now.begin(), now.end(), [](const auto& a, const auto& b) { return a.first > b.first; }); // from the end: the places before stay
    for (const auto& s : now)
        d.replace(s.first, 2 + UsedString(d, s.first).size(), Text(s.second));
    return true;
}

std::string Path(std::initializer_list<const char*> parts, uint32_t slot) // a name with its path: the parts, then the whole
{
    std::string p = Word(uint32_t(parts.size()) + 1), whole;
    for (const char* k : parts)
        p += Text(k), whole += (whole.empty() ? "" : "::") + std::string(k);
    return p + Text(whole) + Word(slot);
}
// ... + main::menu::MUtility::GetFormatString("@owned", label): the override of it gives " (owned)" or nothing
std::vector<std::string> OwnedMark(uint32_t slot, const std::vector<std::string>& label, const char* what = "@owned")
{
    std::vector<std::string> c{ Line(kVariablePush, Path({ "main", "menu", "MUtility", "GetFormatString" }, slot)), Line(kEval), Line(kStringConst, Text(what)) };
    c.insert(c.end(), label.begin(), label.end());
    for (const std::string& l : { Line(kCall, Word(2)), Line(kEval), Line(kBinaryOperator, Text("+")) })
        c.push_back(l);
    return c;
}
// The showrooms say after a car's name that the garage has one
//   CarScroll::Name.text = CarFace.car_data.name;  ->  ... name + owned(label)
bool OwnedInShowroom(std::string& d)
{
    Function f;
    if (!Find(d, "set_car", "getUsedPrice", f))
        return false;
    const size_t at = After(d, f, kAttributePush, Text("name"), kAssign); // past the assignment
    return at < f.list.size() && Insert(d, f, at - 1, [](uint32_t slot, uint32_t) {
        return OwnedMark(slot, { Line(kVariablePush, Word(1) + Text("label") + Word(2)), Line(kEval) });
    });
}
// and the used car lots' lists:  item["Name"].text = cg.short_name;  ->  ... short_name + owned(cg.getCarLabel())
bool OwnedInUsedLots(std::string& d)
{
    Function f;
    if (!Find(d, "onInitialize", "usedcar/", f))
        return false;
    const size_t at = After(d, f, kAttributePush, Text("short_name"), kAssign);
    return at < f.list.size() && Insert(d, f, at - 1, [](uint32_t slot, uint32_t) {
        return OwnedMark(slot, { Line(kVariablePush, Word(1) + Text("cg") + Word(30)), Line(kEval), Line(kAttributePush, Text("getCarLabel")), Line(kEval), Line(kCall, Word(0)), Line(kEval) });
    });
}
// and Z-tune's random lots tag a car Rare or Tuned (src/game/runtime/used_lots.c) with badges in its row (UsedTagsLayout):
//   item["TagRare"].visible = GetFormatString("@usedrare", cg.getCarLabel()) != "";  and the same of "TagTuned" with "@usedtuned"
bool UsedLotTags(std::string& d)
{
    Function f;
    if (!Find(d, "onInitialize", "usedcar/", f))
        return false;
    const size_t at = After(d, f, kAttributePush, Text("short_name"), kAssign); // the assignment's Pop
    return at < f.list.size() && Insert(d, f, at + 1, [](uint32_t slot, uint32_t) {
        const std::string eval = Line(kEval);
        std::vector<std::string> c;
        for (const char* tag : { "Rare", "Tuned" })
        {
            c.insert(c.end(), { Line(kVariablePush, Word(1) + Text("item") + Word(26)), eval, Line(kStringConst, Text(std::string("Tag") + tag)), Line(kBinaryOperator, Text("[]")), eval,
                Line(kAttributePush, Text("visible")), Line(kVariablePush, Path({ "main", "menu", "MUtility", "GetFormatString" }, slot)), eval,
                Line(kStringConst, Text(std::string("@used") + (tag[0] == 'R' ? "rare" : "tuned"))), Line(kVariablePush, Word(1) + Text("cg") + Word(30)), eval,
                Line(kAttributePush, Text("getCarLabel")), eval, Line(kCall, Word(0)), eval, Line(kCall, Word(2)), eval, Line(kStringConst, Text("")),
                Line(kBinaryOperator, Text("!=")), Line(kAssign), Line(kPop) });
        }
        return c;
    });
}
// Home's number of days with the week, which is when the used cars change:
//   Status::Days::value.text = game_days;  ->  = game_days.toString() + " (week " + (main::game.calendar.getElapsedWeek(100000) + 1).toString() + ")"
bool HomeWeek(std::string& d)
{
    Function f;
    if (!Find(d, "onInitialize", "HomeTitleFormat", f))
        return false;
    const std::string value = Word(4) + Text("Status") + Text("Days") + Text("value") + Text("Status::Days::value");
    const size_t at = After(d, f, kVariablePush, value, kAssign);
    return at < f.list.size() && Insert(d, f, at - 1, [](uint32_t slot, uint32_t) {
        const std::string toString[] = { Line(kAttributePush, Text("toString")), Line(kEval), Line(kCall, Word(0)), Line(kEval) };
        std::vector<std::string> c(std::begin(toString), std::end(toString));
        for (const std::string& l : { Line(kStringConst, Text(" (week ")), Line(kBinaryOperator, Text("+")), Line(kVariablePush, Path({ "main", "game" }, slot)), Line(kEval),
                 Line(kAttributePush, Text("calendar")), Line(kEval), Line(kAttributePush, Text("getElapsedWeek")), Line(kEval), Line(kIntConst, Word(100000)), Line(kCall, Word(1)),
                 Line(kEval), Line(kIntConst, Word(1)), Line(kBinaryOperator, Text("+")) })
            c.push_back(l);
        c.insert(c.end(), std::begin(toString), std::end(toString));
        for (const std::string& l : { Line(kBinaryOperator, Text("+")), Line(kStringConst, Text(")")), Line(kBinaryOperator, Text("+")) })
            c.push_back(l);
        return c;
    });
}

// On the world map L2 goes to GT Auto and R2 to the Tuner Village, as GT4's L1 goes to Home and R1 to your car's maker
bool MapShortcuts(std::string& d)
{
    Function f;
    if (!Find(d, "onKeyPress", "NationData", f))
        return false;
    const size_t at = After(d, f, kAttributePush, Text("keysym"), kPop); // case = event.keysym;
    return at < f.list.size() && Insert(d, f, at, [](uint32_t slot, uint32_t index) {
        std::vector<std::string> c;
        const std::pair<uint32_t, const char*> keys[] = { { 0xFFC9, "GTAuto" }, { 0xFFD3, "TunerCar" } };
        for (const auto& key : keys)
        {
            const size_t from = c.size();
            for (const std::string& l : { Line(kVariablePush, Word(1) + Text("case") + Word(6)), Line(kEval), Line(kIntConst, Word(key.first)), Line(kBinaryOperator, Text("==")),
                     std::string(), Line(kVariablePush, Path({ "main", "sound" }, 9)) })
                c.push_back(l);
            for (const std::string& l : { Line(kEval), Line(kAttributePush, Text("play")), Line(kEval), Line(kStringConst, Text("cursor")), Line(kCall, Word(1)), Line(kEval), Line(kPop),
                     Line(kVariablePush, Word(2) + Text("TopRoot") + Text("TopRoot") + Word(10)), Line(kEval), Line(kAttributePush, Text("setFocus")), Line(kEval),
                     Line(kVariablePush, Path({ "ScrollWindow", "clip", "space", key.second }, slot + (key.first == 0xFFD3))), Line(kEval), Line(kCall, Word(1)), Line(kEval), Line(kPop),
                     Line(kIntConst, Word(2)), Line(kPop), Line(kSetState, std::string(1, 1)) })
                c.push_back(l);
            c[from + 4] = Line(kJumpZero, Word(index + uint32_t(c.size())));
        }
        return c;
    }, 2);
}

// short forms for longer pieces: a local (or a name of the project's) and its value, a method called, main::...
std::string Local(const char* name, uint32_t slot) { return Line(kVariablePush, Word(1) + Text(name) + Word(slot)); }
using Lines = std::vector<std::string>;
void Add(Lines& c, std::initializer_list<std::string> more) { c.insert(c.end(), more.begin(), more.end()); }

// The prize car page names the car's paint:  before  case = func;  in get_car
//   paint = cg.getColorName(col);  if (paint != nil && paint != "" && paint != "-") { Name::label.text = Name::label.text + " (" + paint + ")"; Name::label.adjustScale(); }
// (some cars, concept cars for one, have no name for their paint)
bool PrizePaint(std::string& d)
{
    Function f;
    if (!Find(d, "get_car", "incTotalPrizeCars", f))
        return false;
    const size_t at = After(d, f, kAttributePush, Text("incTotalPrizeCars"), kPop);
    return at < f.list.size() && Insert(d, f, at, [](uint32_t slot, uint32_t index) {
        const std::string paint = Local("vspecPaint", slot), label = Line(kVariablePush, Path({ "Name", "label" }, 14)), text = Line(kAttributePush, Text("text"));
        Lines c{ paint, Local("cg", 17), Line(kEval), Line(kAttributePush, Text("getColorName")), Line(kEval), Local("col", 5), Line(kEval), Line(kCall, Word(1)), Line(kEval), Line(kAssign), Line(kPop) };
        std::vector<size_t> out;
        for (const std::string& no : { Line(kNilConst), Line(kStringConst, Text("")), Line(kStringConst, Text("-")) })
        {
            Add(c, { paint, Line(kEval), no, Line(kBinaryOperator, Text("!=")), {} });
            out.push_back(c.size() - 1);
        }
        const std::string plus = Line(kBinaryOperator, Text("+"));
        Add(c, { label, Line(kEval), text, label, Line(kEval), text, Line(kEval), Line(kStringConst, Text(" (")), plus, paint, Line(kEval), plus, Line(kStringConst, Text(")")), plus, Line(kAssign), Line(kPop),
            label, Line(kEval), Line(kAttributePush, Text("adjustScale")), Line(kEval), Line(kCall, Word(0)), Line(kEval), Line(kPop) });
        for (const size_t i : out)
            c[i] = Line(kJumpZero, Word(index + uint32_t(c.size())));
        return c;
    });
}

// An event's page has your best A-spec points in it, of all its races, once there are any. After the row with the prize:
//   best = 0;  for (i = 0; i < code.size; i++) best += main::game.race_record.getUnit(code[i]).best_score;
//   if (best > 0) add_regulation_row(context, box, "Best A-spec", best.toString() + " points");
bool BestPoints(std::string& d)
{
    Function f;
    if (!Find(d, "onInitialize", "getPrizeGC", f))
        return false;
    size_t at = After(d, f, kStringConst, Text("ChampionshipRace"), kPop);
    if (at >= f.list.size() || f.list[at].op == kPop)
        return false;
    static std::string addRow, boxVar, codeVar; // as the function has them
    addRow.clear(), boxVar.clear(), codeVar.clear();
    const auto whole = [&](size_t i) { return Line(kVariablePush, d.substr(f.list[i].operands, f.list[i + 1].operands - 5 - f.list[i].operands)); };
    const auto named = [&](size_t i, const char* name) { return f.list[i].op == kVariablePush && !d.compare(f.list[i].operands + 4, strlen(name) + 2, Text(name)); };
    for (size_t i = 0; i + 1 < at; i++)
    {
        if (named(i, "add_regulation_row"))
            addRow = whole(i);
        else if (named(i, "box"))
            boxVar = whole(i);
        else if (named(i, "code"))
            codeVar = whole(i);
    }
    if (addRow.empty() || boxVar.empty() || codeVar.empty())
        return false;
    return Insert(d, f, at, [](uint32_t slot, uint32_t index) {
        const std::string best = Local("vspecBest", slot), i = Local("vspecRace", slot + 1), eval = Line(kEval), zero = Line(kIntConst, Word(0));
        const std::string plus = Line(kBinaryOperator, Text("+"));
        Lines c{ best, zero, Line(kAssign), Line(kPop), i, zero, Line(kAssign), Line(kPop) };
        const size_t loop = c.size();
        Add(c, { i, eval, codeVar, eval, Line(kAttributePush, Text("size")), eval, Line(kBinaryOperator, Text("<")), {} });
        const size_t done = c.size() - 1;
        Add(c, { best, best, eval, Line(kVariablePush, Path({ "main", "game" }, slot + 2)), eval, Line(kAttributePush, Text("race_record")), eval, Line(kAttributePush, Text("getUnit")), eval,
            codeVar, eval, i, eval, Line(kBinaryOperator, Text("[]")), eval, Line(kCall, Word(1)), eval, Line(kAttributePush, Text("best_score")), eval, plus, Line(kAssign), Line(kPop),
            i, i, eval, Line(kIntConst, Word(1)), plus, Line(kAssign), Line(kPop), Line(kJump, Word(index + uint32_t(loop))) });
        c[done] = Line(kJumpZero, Word(index + uint32_t(c.size())));
        Add(c, { best, eval, zero, Line(kBinaryOperator, Text(">")), {} });
        const size_t none = c.size() - 1;
        Add(c, { addRow, eval, Local("context", 0), eval, boxVar, eval, Line(kStringConst, Text("Best A-spec")), best, eval, Line(kAttributePush, Text("toString")), eval, Line(kCall, Word(0)), eval,
            Line(kStringConst, Text(" points")), plus, Line(kCall, Word(4)), eval, Line(kPop) });
        c[none] = Line(kJumpZero, Word(index + uint32_t(c.size())));
        return c;
    }, 3);
}

// An event's page lists the cars you may race against, one a line as GT4 lists the cars allowed. Last of its rows, before
// box.adjustSize():   rivals = main::menu::MUtility::GetFormatString("@rivals", code[0]);
//   if (rivals != "") add_regulation_row(context, box, "Opponents", rivals);
// where the rows end in the page's onInitialize; 0 when it is not as expected
size_t EventRowsEnd(const std::string& d, const Function& f)
{
    const std::string row = Word(2) + Text("add_regulation_row") + Text("add_regulation_row") + Word(32), box = Word(1) + Text("box") + Word(18), code = Word(1) + Text("code") + Word(7);
    const auto has = [&](size_t i, Op op, const std::string& operands) { return f.list[i].op == op && !d.compare(f.list[i].operands, operands.size(), operands); };
    size_t seen = 0, at = 0;
    for (size_t i = 0; i + 2 < f.list.size(); i++)
    {
        seen |= has(i, kVariablePush, row) ? 1 : has(i, kVariablePush, code) ? 2 : 0;
        if (has(i, kVariablePush, box) && has(i + 2, kAttributePush, Text("adjustSize")))
            at = i;
    }
    return seen == 3 ? at : 0;
}
bool Opponents(std::string& d)
{
    Function f;
    size_t at;
    return Find(d, "onInitialize", "getPrizeGC", f) && (at = EventRowsEnd(d, f)) && Insert(d, f, at, [](uint32_t slot, uint32_t index) {
        const std::string rivals = Local("vspecRivals", slot), eval = Line(kEval);
        Lines c{ rivals, Line(kVariablePush, Path({ "main", "menu", "MUtility", "GetFormatString" }, slot + 1)), eval, Line(kStringConst, Text("@rivals")), Local("code", 7), eval,
            Line(kIntConst, Word(0)), Line(kBinaryOperator, Text("[]")), eval, Line(kCall, Word(2)), eval, Line(kAssign), Line(kPop),
            rivals, eval, Line(kStringConst, Text("")), Line(kBinaryOperator, Text("!=")), {} };
        const size_t none = c.size() - 1;
        Add(c, { Line(kVariablePush, Word(2) + Text("add_regulation_row") + Text("add_regulation_row") + Word(32)), eval, Local("context", 0), eval, Local("box", 18), eval,
            Line(kStringConst, Text("Opponents")), rivals, eval, Line(kCall, Word(4)), eval, Line(kPop) });
        c[none] = Line(kJumpZero, Word(index + uint32_t(c.size())));
        return c;
    }, 2, true);
}

bool InsertText(std::string& d, const char* function, const char* known, size_t at, std::vector<std::pair<std::string, uint32_t>> own, const char* text);
// Spec II's Four, Six and Eight-Plus Cylinder events (vspec.cpp's SpecIIEvents) take only such engines: GT4's check, where
// it gives back what a car breaks, and a row on the event's page saying so (red when the car you are in breaks it)
//   if (GetFormatString("@synth", "s2fits|" + race_code + "|" + riding_car.getCarLabel()) == "") regulation.violated = 1;
bool CylinderRule(std::string& d)
{
    Function f;
    if (!Find(d, "getViolatedRegulatoin", "getNeedPs", f) || f.list.size() < 5)
        return false;
    if (!InsertText(d, "getViolatedRegulatoin", "getNeedPs", f.list.size() - 5, { { "riding_car", 0 }, { "race_code", 1 }, { "regulation", 3 } }, R"(
        if (race_code != nil) {
            if (main::menu::MUtility::GetFormatString("@synth", "s2fits|" + race_code + "|" + riding_car.getCarLabel()) == "") { regulation.violated = 1; }
        })"))
        return false;
    size_t at;
    if (!Find(d, "onInitialize", "getPrizeGC", f) || !(at = EventRowsEnd(d, f)))
        return false;
    return InsertText(d, "onInitialize", "getPrizeGC", at, { { "context", 0 }, { "code", 7 }, { "box", 18 } }, R"(
        if (main::menu::MUtility::GetFormatString("@synth", "s2rule|" + code[0]) != "") {
            add_regulation_row(context, box, "Engine", main::menu::MUtility::GetFormatString("@synth", "s2rule|" + code[0]),
                main::menu::MUtility::GetFormatString("@synth", "s2fits|" + code[0] + "|" + main::game.garage.riding_car.getCarLabel()) == "");
        })");
}

// An event whose races you have all won takes any car: its entry rules are dropped, all but the tires its road needs.
// On its page, which is where GT4 checks them, after  regulation = getViolatedRegulatoin(riding_car, code[0]);
//   won = 1;  for (i = 0; i < code.size; i++) if (main::game.race_record.getUnit(code[i]).result != "1") won = 0;
//   if (won) { tire = regulation.tiretype; regulation = Regulation(); if (tire != nil) { regulation.violated = 1; regulation.tiretype = tire; } }
bool WonAnyCar(std::string& d)
{
    Function f;
    if (!Find(d, "onInitialize", "getPrizeGC", f))
        return false;
    const std::string code = Word(1) + Text("code") + Word(7), regulation = Word(1) + Text("regulation") + Word(24);
    size_t seen = 0;
    for (const Instruction& i : f.list)
        seen |= i.op != kVariablePush ? 0 : !d.compare(i.operands, code.size(), code) ? 1 : !d.compare(i.operands, regulation.size(), regulation) ? 2 : 0;
    const size_t at = After(d, f, kVariablePush, Word(2) + Text("getViolatedRegulatoin"), kPop);
    if (seen != 3 || at >= f.list.size())
        return false;
    return Insert(d, f, at, [](uint32_t slot, uint32_t index) {
        const std::string won = Local("vspecWon", slot), i = Local("vspecEach", slot + 1), tire = Local("vspecTire", slot + 2), races = Local("code", 7), reg = Local("regulation", 24);
        const std::string eval = Line(kEval), end = Line(kPop), set = Line(kAssign), zero = Line(kIntConst, Word(0)), one = Line(kIntConst, Word(1)), differ = Line(kBinaryOperator, Text("!="));
        const std::string type = Line(kAttributePush, Text("tiretype"));
        Lines c{ won, one, set, end, i, zero, set, end };
        const uint32_t loop = index + uint32_t(c.size());
        Add(c, { i, eval, races, eval, Line(kAttributePush, Text("size")), eval, Line(kBinaryOperator, Text("<")), {} });
        const size_t done = c.size() - 1;
        Add(c, { Line(kVariablePush, Path({ "main", "game" }, slot + 3)), eval, Line(kAttributePush, Text("race_record")), eval, Line(kAttributePush, Text("getUnit")), eval, races, eval, i, eval,
            Line(kBinaryOperator, Text("[]")), eval, Line(kCall, Word(1)), eval, Line(kAttributePush, Text("result")), eval, Line(kStringConst, Text("1")), differ, {} });
        const size_t next = c.size() - 1;
        Add(c, { won, zero, set, end });
        c[next] = Line(kJumpZero, Word(index + uint32_t(c.size())));
        Add(c, { i, i, eval, one, Line(kBinaryOperator, Text("+")), set, end, Line(kJump, Word(loop)) });
        c[done] = Line(kJumpZero, Word(index + uint32_t(c.size())));
        const size_t rules = c.size();
        Add(c, { won, eval, {}, tire, reg, eval, type, eval, set, end, reg, Line(kVariablePush, Word(2) + Text("Regulation") + Text("Regulation") + Word(slot + 4)), eval, Line(kCall, Word(0)), eval,
            set, end, tire, eval, Line(kNilConst), differ, {}, reg, eval, Line(kAttributePush, Text("violated")), one, set, end, reg, eval, type, tire, eval, set, end });
        for (size_t k = rules; k < c.size(); k++)
            if (c[k].empty())
                c[k] = Line(kJumpZero, Word(index + uint32_t(c.size())));
        return c;
    }, 5);
}

// What Vspec says about a car (src/hal/vspec_about.h) on the line at the bottom of the garage's car view, where the
// Japanese and Korean GT4 have their descriptions and the US one nothing (onInitialize)
//   about = main::menu::MUtility::GetFormatString("@about", label);  if (about != "") { page.Common.ToolTip.tip.value = about; ...lock = 1; }
// (lock keeps the buttons' own tips away, in the car view as GT4 does)
Lines About(uint32_t slot, uint32_t index, const std::string& page, const Lines& label, bool lock)
{
    const std::string about = Local("vspecAbout", slot), eval = Line(kEval), child = Line(kBinaryOperator, Text("[]"));
    Lines c{ about, Line(kVariablePush, Path({ "main", "menu", "MUtility", "GetFormatString" }, slot + 1)), eval, Line(kStringConst, Text("@about")) };
    c.insert(c.end(), label.begin(), label.end());
    Add(c, { Line(kCall, Word(2)), eval, Line(kAssign), Line(kPop), about, eval, Line(kStringConst, Text("")), Line(kBinaryOperator, Text("!=")), {} });
    const size_t none = c.size() - 1;
    for (const bool last : { false, true })
    {
        if (last && !lock)
            break;
        Add(c, { page, eval, Line(kStringConst, Text("Common")), child, eval, Line(kStringConst, Text("ToolTip")), child, eval, Line(kStringConst, Text("tip")), child, eval });
        if (last)
            Add(c, { Line(kAttributePush, Text("lock")), Line(kIntConst, Word(1)) });
        else
            Add(c, { Line(kAttributePush, Text("value")), about, eval });
        Add(c, { Line(kAssign), Line(kPop) });
    }
    c[none] = Line(kJumpZero, Word(index + uint32_t(c.size())));
    return c;
}
// In the showrooms a button next to Purchase opens a window with it: the button goes in the page's layout (gtmode.mproject),
// what it does in the script, as a module of its own.
std::string Node(const std::string& kind, const std::string& inside) { return kind + " {\n" + inside + "\n}\n"; }
std::string Box(const char* name, const std::string& rect, const std::string& more = {}) { return "name string {\"" + std::string(name) + "\"}\ngeometry rectangle {" + rect + "}\n" + more; }
std::string Children(const Lines& nodes)
{
    std::string c = "children [" + std::to_string(nodes.size()) + "] {\n";
    for (const std::string& n : nodes)
        c += n;
    return c + "}\n";
}
// a node put last among the children of the one whose name comes after those names, one after another
bool AddChild(std::string& t, std::initializer_list<const char*> names, const std::string& node)
{
    size_t at = 0;
    for (const char* n : names)
        if ((at = t.find("name string {\"" + std::string(n) + "\"}", at)) == std::string::npos)
            return false;
    at = t.find("children [", at);
    const size_t count = at + 10, open = at == std::string::npos ? at : t.find('{', at);
    if (open == std::string::npos || open - at > 20)
        return false;
    size_t end = open + 1;
    for (int depth = 1; end < t.size(); end++)
    {
        depth += (t[end] == '{') - (t[end] == '}');
        if (!depth)
            break;
    }
    if (end >= t.size())
        return false;
    t.insert(end, node);
    const size_t countEnd = t.find(']', count);
    t.replace(count, countEnd - count, std::to_string(strtol(&t[count], nullptr, 10) + 1));
    return true;
}
// The button's picture is the garage's sheet on a clipboard (Sell). A page has only the pictures of its own pack, so the
// showrooms' pack gets that one too, out of the garage's on the user's disc (VspecVolume).
const char kSheet[] = "image/gtmode/home/assessment.png", kShowroomPack[] = "projects/gtmode/US/BuyCarRoot.gpb", kGaragePack[] = "projects/gtmode/US/CarViewRoot.gpb";
bool g_sheet = false;

// A pack of pictures: "gpb2", 0, 0, how many, then { where its name is, where its data is, its size, 0 } each, in the
// names' order, the names, and the data
struct Picture
{
    std::string name;
    std::vector<uint8_t> data;
};
std::vector<Picture> Unpack(const std::vector<uint8_t>& d)
{
    const auto u32 = [&](size_t at) { uint32_t v = 0; if (at + 4 <= d.size()) memcpy(&v, &d[at], 4); return v; };
    std::vector<Picture> all;
    if (d.size() < 16 || memcmp(d.data(), "gpb2", 4) || u32(12) > (d.size() - 16) / 16)
        return all;
    for (uint32_t i = 0; i < u32(12); i++)
    {
        const size_t name = u32(16 + 16 * i), at = u32(20 + 16 * i), size = u32(24 + 16 * i);
        const void* end = name < d.size() ? memchr(&d[name], 0, d.size() - name) : nullptr;
        if (!end || at > d.size() || size > d.size() - at)
            return {};
        all.push_back({ std::string(reinterpret_cast<const char*>(&d[name])), std::vector<uint8_t>(d.begin() + at, d.begin() + at + size) });
    }
    return all;
}
std::vector<uint8_t> Pack(const std::vector<Picture>& all)
{
    std::vector<uint8_t> d(16 + 16 * all.size());
    const auto put = [&](size_t at, size_t v) { const uint32_t w = uint32_t(v); memcpy(&d[at], &w, 4); };
    memcpy(d.data(), "gpb2", 4);
    put(12, all.size());
    for (size_t i = 0; i < all.size(); i++)
    {
        put(16 + 16 * i, d.size());
        d.insert(d.end(), all[i].name.c_str(), all[i].name.c_str() + all[i].name.size() + 1);
    }
    for (size_t i = 0; i < all.size(); i++)
    {
        d.resize((d.size() + 15) & ~size_t(15), '^');
        put(20 + 16 * i, d.size());
        put(24 + 16 * i, all[i].data.size());
        d.insert(d.end(), all[i].data.begin(), all[i].data.end());
    }
    return d;
}

// A menu text file ("RT03", 0, 0, how many groups; then { name, how many, where its pairs are, "^^^^" } each; a group's
// name, then its { key, text } pairs, sorted by key, each string with zeros to a multiple of 4)
using Texts = std::vector<std::pair<std::string, std::vector<std::pair<std::string, std::string>>>>;
bool ReadTexts(const std::vector<uint8_t>& d, Texts& all)
{
    const auto u32 = [&](size_t at) { uint32_t v = 0; if (at + 4 <= d.size()) memcpy(&v, &d[at], 4); return v; };
    const auto str = [&](size_t at) { const void* end = at < d.size() ? memchr(&d[at], 0, d.size() - at) : nullptr; return end ? std::string(reinterpret_cast<const char*>(&d[at])) : std::string(); };
    if (d.size() < 16 || memcmp(d.data(), "RT03", 4) || u32(12) > (d.size() - 16) / 16)
        return false;
    for (uint32_t i = 0; i < u32(12); i++)
    {
        const uint32_t name = u32(16 + 16 * i), n = u32(20 + 16 * i), at = u32(24 + 16 * i);
        if (at > d.size() || n > (d.size() - at) / 8)
            return false;
        auto& g = all.emplace_back(str(name), std::vector<std::pair<std::string, std::string>>{});
        for (uint32_t k = 0; k < n; k++)
            g.second.emplace_back(str(u32(at + 8 * k)), str(u32(at + 8 * k + 4)));
    }
    return true;
}
std::vector<uint8_t> WriteTexts(const std::vector<uint8_t>& head, const Texts& all)
{
    std::vector<uint8_t> out(head.begin(), head.begin() + 16);
    out.resize(16 + 16 * all.size());
    const auto put = [&](size_t at, size_t v) { const uint32_t w = uint32_t(v); memcpy(&out[at], &w, 4); };
    const auto add = [&](const std::string& t) { out.insert(out.end(), t.begin(), t.end()); out.resize((out.size() + 4) & ~size_t(3)); };
    put(12, all.size());
    for (size_t i = 0; i < all.size(); i++)
    {
        put(16 + 16 * i, out.size());
        add(all[i].first);
        const size_t at = out.size();
        put(20 + 16 * i, all[i].second.size()), put(24 + 16 * i, at), put(28 + 16 * i, 0x5E5E5E5E);
        out.resize(out.size() + 8 * all[i].second.size());
        for (size_t k = 0; k < all[i].second.size(); k++)
        {
            put(at + 8 * k, out.size()), add(all[i].second[k].first);
            put(at + 8 * k + 4, out.size()), add(all[i].second[k].second);
        }
    }
    return out;
}
// the texts of from whose keys name it (in groups d has), added to d where d has none of that key. How many
size_t CopyTexts(std::vector<uint8_t>& d, const std::vector<uint8_t>& from, const char* name)
{
    Texts mine, theirs;
    if (!ReadTexts(d, mine) || !ReadTexts(from, theirs))
        return 0;
    size_t n = 0;
    for (auto& [group, pairs] : mine)
        for (const auto& [g, more] : theirs)
            if (g == group)
                for (const auto& e : more)
                    if (e.first.find(name) != std::string::npos && std::none_of(pairs.begin(), pairs.end(), [&](const auto& x) { return x.first == e.first; }))
                        pairs.push_back(e), n++;
    if (!n)
        return 0;
    for (auto& g : mine)
        std::sort(g.second.begin(), g.second.end());
    d = WriteTexts(d, mine);
    return n;
}

// The Z-tune logo on the title screen, under the GT4 logo's "The Real Driving Simulator": in the page's GT box, so it
// comes and goes with that logo. The picture (ztune_logo.h) goes in the page's pack (VspecVolume), a quarter of its size
// (an ImageFace scales round its middle: the box is the full picture's, centred where the logo goes).
const char kTitleLogo[] = "image/arcade/top/ztune.png", kTitlePack[] = "projects/arcade/US/TopRoot.gpb";
bool g_titleLogo = false;
bool TitleLogoLayout(std::string& t)
{
    return g_titleLogo && AddChild(t, { "TopRoot", "GT" }, Node("ImageFace", Box("ztune", "-56 155 512 166", "scale vector {0.258 0.258}\nimage_path string {\"" + std::string(kTitleLogo) + "\"}\n")));
}

bool AboutLayout(std::string& t)
{
    const std::string label = "text_color RGBA {200 200 200 255}\nfont string {\"hm_16\"}\nshadow digit {2}\nshadow_color RGBA {0 0 0 153}\ntext string {\"Description\"}\n";
    Lines parts{ Node("TextFace", Box("label", "-20 54 100 28", label)), Node("TextFace", Box("title", "0 0 1 1", "visible digit {0}\n")), Node("TextFace", Box("text", "0 0 1 1", "visible digit {0}\n")) };
    if (g_sheet)
        parts.insert(parts.begin(), Node("ImageFace", Box("bg", "-4 -8 68 64", "cursor_align digit {3}\nimage_path string {\"" + std::string(kSheet) + "\"}\n")));
    return AddChild(t, { "BuyCarRoot", "Pane" }, Node("Composite", Box("About", "350 354 60 52", "can_focus digit {1}\nhas_script digit {1}\n" + Children(parts))));
}

// a function's own code: its parameters' names, its variable slots (a parameter each, one for the module, then its own)
std::string CodeOf(const char* name, std::initializer_list<const char*> parameters, uint32_t slots, const Lines& lines)
{
    std::string c = Text(name) + Text("vspec") + Word(uint32_t(parameters.size()));
    for (const char* p : parameters)
        c += Text(p);
    c += Word(slots) + Word(2 * kStack) + Word(uint32_t(lines.size()));
    for (const std::string& l : lines)
        c += l;
    return c;
}
// the button: the game's own message window, which grows with its text, with the car's name at its top. While it shows
// ours it is wider and higher up, its words are smaller and start at the left, and the page's buttons are out of sight.
//   main::sound.play('ok');  dialog = context.getCommonPage('ConfirmDialog')['Dialog'];  message = dialog['Message']['message'];
//   align = message.align;  message.align = 3;  message.minimum_width = 560;  message.scale_x = message.scale_y = 0.85;
//   dialog.y = 56;  dialog.actor = MMoveActor(dialog, dialog.x, 480);  (it slides to where it was when this was made)
//   Pane.visible = 0;  openConfirmDialog(context, 0, Pane::About::text.text, Pane::About::title.text);  (back when it is closed)
//   (Parts, a tuned used car's button, opens the same with its own text and title, 320 wide)
//   and all of it as it was;  return 2;
Lines AboutOpen(const char* button, int width)
{
    const std::string eval = Line(kEval), end = Line(kPop), set = Line(kAssign), words = Line(kAttributePush, Text("text")), state = Line(kSetState, std::string(1, 1));
    const std::string context = Local("context", 0), dialog = Local("dialog", 2), message = Local("message", 3), align = Local("align", 4), toAlign = Line(kAttributePush, Text("align"));
    Lines c{ Line(kVariablePush, Path({ "main", "sound" }, 5)), eval, Line(kAttributePush, Text("play")), eval, Line(kStringConst, Text("ok")), Line(kCall, Word(1)), eval, end,
        dialog, context, eval, Line(kAttributePush, Text("getCommonPage")), eval, Line(kStringConst, Text("ConfirmDialog")), Line(kCall, Word(1)), eval };
    const auto toChild = [&](const char* name) { Add(c, { Line(kStringConst, Text(name)), Line(kBinaryOperator, Text("[]")), eval }); };
    toChild("Dialog");
    Add(c, { set, end, message, dialog, eval });
    toChild("Message");
    toChild("message");
    Add(c, { set, end, align, message, eval, toAlign, eval, set, end });
    const auto put = [&](const std::string& of, const char* what, const std::string& value) { Add(c, { of, eval, Line(kAttributePush, Text(what)), value, set, end }); };
    const auto shape = [&](int width, float scale, int y, int pane) {
        put(message, "minimum_width", Line(kIntConst, Word(width)));
        put(message, "scale_x", Line(kFloatConst, Word(Bits(scale))));
        put(message, "scale_y", Line(kFloatConst, Word(Bits(scale))));
        put(dialog, "y", Line(kIntConst, Word(y)));
        Add(c, { dialog, eval, Line(kAttributePush, Text("actor")), Line(kVariablePush, Path({ "main", "menu", "MMoveActor" }, 6)), eval, dialog, eval, dialog, eval, Line(kAttributePush, Text("x")), eval,
            Line(kFloatConst, Word(Bits(480.f))), Line(kCall, Word(3)), eval, set, end });
        put(Line(kVariablePush, Path({ "Pane" }, 7)), "visible", Line(kIntConst, Word(pane)));
    };
    put(message, "align", Line(kIntConst, Word(3)));
    shape(width, 0.85f, 56, 0);
    Add(c, { Line(kVariablePush, Path({ "openConfirmDialog" }, 8)), eval, context, eval, Line(kIntConst, Word(0)), Line(kVariablePush, Path({ "Pane", button, "text" }, 9)), eval, words, eval,
        Line(kVariablePush, Path({ "Pane", button, "title" }, 10)), eval, words, eval, Line(kCall, Word(4)), eval, end, message, eval, toAlign, align, eval, set, end });
    shape(300, 1.f, 136, 1);
    Add(c, { Line(kIntConst, Word(2)), end, state, state });
    return c;
}
void AddModule(Lines& c, std::initializer_list<const char*> path, const char* function, const Lines& body)
{
    std::string p = Path(path, 0);
    p.resize(p.size() - 4); // (no slot)
    Add(c, { Line(kModuleDefine, p), Line(kNop), Line(kFunctionDefine, CodeOf(function, { "context" }, 12, body)), Line(kNop), Line(kSetState, std::string(1, 0)) });
}
//   set_car_desc:  about = GetFormatString("@aboutlines", label);
//     if (about != "") { Pane::Buy.x = 230; Pane::About.visible = 1; Pane::About::text.text = about; Pane::About::title.text = car_data.name; }
//     else { Pane::Buy.x = 290; Pane::About.visible = 0; }
bool AboutInShowroom(std::string& d)
{
    Function f;
    if (!Find(d, "set_car_desc", "GetDescriptionID", f) || f.list.size() < 2)
        return false;
    if (!Insert(d, f, f.list.size() - 1, [](uint32_t slot, uint32_t index) { // the last line is its return
            const std::string about = Local("vspecAbout", slot), eval = Line(kEval), set = Line(kAssign), end = Line(kPop);
            const std::string title = Line(kVariablePush, Path({ "Pane", "About", "title" }, slot + 2));
            const auto buttons = [&](bool both) {
                return Lines{ Line(kVariablePush, Path({ "Pane", "Buy" }, slot + 3)), eval, Line(kAttributePush, Text("x")), Line(kFloatConst, Word(Bits(both ? 230.f : 290.f))), set, end,
                    Line(kVariablePush, Path({ "Pane", "About" }, slot + 4)), eval, Line(kAttributePush, Text("visible")), Line(kIntConst, Word(both)), set, end };
            };
            Lines c{ about, Line(kVariablePush, Path({ "main", "menu", "MUtility", "GetFormatString" }, slot + 1)), eval, Line(kStringConst, Text("@aboutlines")), Local("car", 3), eval, Line(kCall, Word(2)), eval, set,
                end, about, eval, Line(kStringConst, Text("")), Line(kBinaryOperator, Text("!=")), {} };
            const size_t none = c.size() - 1;
            for (const std::string& l : buttons(true))
                c.push_back(l);
            Add(c, { Line(kVariablePush, Path({ "Pane", "About", "text" }, slot + 5)), eval, Line(kAttributePush, Text("text")), about, eval, set, end, title, eval, Line(kAttributePush, Text("text")),
                Local("car_data", 1), eval, Line(kAttributePush, Text("name")), eval, set, end, {} });
            const size_t done = c.size() - 1;
            c[none] = Line(kJumpZero, Word(index + uint32_t(c.size())));
            for (const std::string& l : buttons(false))
                c.push_back(l);
            c[done] = Line(kJump, Word(index + uint32_t(c.size())));
            return c;
        }, 6))
        return false;
    // the button's module, in the project's own code before the one of Purchase
    if (!Find(d, "", "BuyCarDialog", f))
        return false;
    std::string buy = Path({ "GTmodeProject", "BuyCarRoot", "Pane", "Buy" }, 0);
    buy.resize(buy.size() - 4);
    size_t at = 0;
    while (at < f.list.size() && !(f.list[at].op == kModuleDefine && !d.compare(f.list[at].operands, buy.size(), buy)))
        at++;
    return at < f.list.size() && Insert(d, f, at, [](uint32_t, uint32_t) {
        Lines c;
        AddModule(c, { "GTmodeProject", "BuyCarRoot", "Pane", "About" }, "onActivate", AboutOpen("About", 560));
        return c;
    }, 0);
}
// the badges: a box with a coloured edge and its word in that colour, on the right of the row under the price, Rare above
// Tuned; hidden until the lines above show them
bool UsedTagsLayout(std::string& t)
{
    const auto badge = [](const char* name, const char* word, const char* colour, int y) {
        const std::string rgba = std::string("RGBA {") + colour + " 255}";
        Lines parts{ Node("ColorFace", Box("edge", "0 0 66 17", "color [1] {\n" + rgba + "\n}\n")), Node("ColorFace", Box("fill", "2 2 62 13", "color [1] {\nRGBA {255 250 240 235}\n}\n")),
            Node("TextFace", Box("label", "0 0.5 66 17", "text_color " + rgba + "\nfont string {\"hb_24\"}\nalign digit {4}\nscale_x digit {0.62}\nscale_y digit {0.62}\ntext string {\"" + word + "\"}\n")) };
        return Node("Composite", Box(name, "462 " + std::to_string(y) + " 66 17", "visible digit {0}\n" + Children(parts)));
    };
    return AddChild(t, { "UsedCarRoot", "hidden", "Item" }, badge("TagRare", "RARE", "150 20 20", 31)) && AddChild(t, { "UsedCarRoot", "hidden", "Item" }, badge("TagTuned", "TUNED", "230 120 0", 50));
}

// A tuned car from Z-tune's random used lots gets a third button by Purchase and Description, Parts, which opens the same
// window with its power and weight against the factory's and the parts it comes with, one a line (its picture, a piston
// on its rod, parts_icon.h, goes in the showrooms' pack in VspecVolume). Its layout:
const char kPartsPicture[] = "image/gtmode/dealer/parts.png", kPartsLeft[] = "image/gtmode/dealer/parts_sheet_l.png", kPartsRight[] = "image/gtmode/dealer/parts_sheet_r.png", kPartsTick[] = "image/gtmode/dealer/parts_tick.png";
bool g_partsPicture = false, g_partsSheet = false;
// With its pictures there, the button brings up a clipboard instead: the dealer's printed sheet of every part a lot's car
// can have (parts_sheet.h, by tools/parts_sheet.py), those on this one ticked and their grade written in pen. The rows are
// where the picture's lines are
std::string PartsSheet()
{
    const auto ink = [](const std::string& name, double x, double y, double w, double h, int align, const char* scale = "scale_x digit {0.78}\nscale_y digit {0.82}\n") {
        char box[64];
        snprintf(box, sizeof box, "%g %g %g %g", x, y, w, h);
        return Node("TextFace", Box(name.c_str(), box, "skew vector {-6 0}\ntext_color RGBA {28 40 104 255}\nfont string {\"hm_16\"}\nalign digit {" + std::to_string(align) + "}\n" + scale));
    };
    Lines all{ Node("ImageFace", Box("bg", "0 0 220 296", std::string("image_path string {\"") + kPartsLeft + "\"}\n")),
        Node("ImageFace", Box("bg2", "220 0 220 296", std::string("image_path string {\"") + kPartsRight + "\"}\n")), ink("car", 170, 31, 240, 18, 3) };
    const char* const cells[] = { "p0", "p1", "pd", "w0", "w1", "wd" };
    for (int i = 0; i < 6; i++)
        all.push_back(ink(cells[i], 104 + 104 * (i % 3), 64.5 + 14 * (i / 3), 96, 14, 4, "scale_x digit {0.7}\nscale_y digit {0.7}\n"));
    for (int i = 0; i < 16; i++)
    {
        const int x = i < 8 ? 24 : 224, y = 111 + 20 * (i % 8);
        all.push_back(Node("ImageFace", Box(("tick" + std::to_string(i)).c_str(), std::to_string(x) + " " + std::to_string(y) + " 16 16", std::string("visible digit {0}\nimage_path string {\"") + kPartsTick + "\"}\n")));
        all.push_back(ink("line" + std::to_string(i), x + 96, y + 1, 92, 18, 5));
    }
    return Node("Composite", Box("PartsSheet", "178 490 440 296", "visible digit {0}\n" + Children(all)));
}
bool UsedPartsLayout(std::string& t)
{
    const std::string label = "text_color RGBA {200 200 200 255}\nfont string {\"hm_16\"}\nshadow digit {2}\nshadow_color RGBA {0 0 0 153}\ntext string {\"Parts\"}\n";
    Lines parts{ Node("TextFace", Box("label", "-20 54 100 28", label)), Node("TextFace", Box("title", "0 0 1 1", "visible digit {0}\n")), Node("TextFace", Box("text", "0 0 1 1", "visible digit {0}\n")) };
    if (g_partsPicture)
        parts.insert(parts.begin(), Node("ImageFace", Box("bg", "-4 -12 68 68", "cursor_align digit {3}\nimage_path string {\"" + std::string(kPartsPicture) + "\"}\n")));
    parts.push_back(Node("TextFace", Box("state", "0 0 1 1", "visible digit {0}\n")));
    std::string now = t;
    if (!AddChild(now, { "BuyCarRoot", "Pane" }, Node("Composite", Box("Parts", "410 354 60 52", "visible digit {0}\ncan_focus digit {1}\nhas_script digit {1}\n" + Children(parts)))) ||
        (g_partsSheet && !AddChild(now, { "BuyCarRoot", "Pane" }, PartsSheet())))
        return false;
    t.swap(now);
    return true;
}
bool PartsClipboard(std::string& d);
// and, after Description's lines at the end of set_car_desc (the buttons stay centred under the car):
//   parts = GetFormatString("@usedparts", current_type + ":" + car);  (only "used:" gives any: the car whose used price the page asked last)
//   if (parts != "") { Pane::Parts.visible = 1;  Pane::Parts::text.text = parts;  Pane::Parts::title.text = car_data.name;
//     if (Pane::About.visible) { Pane::Buy.x = 170; Pane::About.x = 290; Pane::Parts.x = 410; } else { Pane::Buy.x = 230; Pane::Parts.x = 350; } }
//   else { Pane::Parts.visible = 0;  Pane::About.x = 350; }
// (without Description's button, as with it hidden)
bool UsedLotParts(std::string& d)
{
    Function f;
    if (!Find(d, "set_car_desc", "GetDescriptionID", f) || f.list.size() < 2)
        return false;
    static bool about;
    about = hal::VspecFeature("descriptions");
    if (!Insert(d, f, f.list.size() - 1, [](uint32_t slot, uint32_t index) { // the last line is its return
            const std::string eval = Line(kEval), set = Line(kAssign), end = Line(kPop), plus = Line(kBinaryOperator, Text("+")), parts = Local("vspecParts", slot);
            const auto button = [&](const char* name, uint32_t s) { return Line(kVariablePush, Path({ "Pane", name }, s)); };
            Lines c{ parts, Line(kVariablePush, Path({ "main", "menu", "MUtility", "GetFormatString" }, slot + 1)), eval, Line(kStringConst, Text("@usedparts")),
                Line(kVariablePush, Path({ "current_type" }, slot + 2)), eval, Line(kStringConst, Text(":")), plus, Local("car", 3), eval, plus, Line(kCall, Word(2)), eval, set, end,
                parts, eval, Line(kStringConst, Text("")), Line(kBinaryOperator, Text("!=")), {} };
            const auto put = [&](const std::string& of, const char* what, std::initializer_list<std::string> value) {
                Add(c, { of, eval, Line(kAttributePush, Text(what)) });
                c.insert(c.end(), value.begin(), value.end());
                Add(c, { set, end });
            };
            const auto x = [](float v) { return Line(kFloatConst, Word(Bits(v))); };
            const size_t none = c.size() - 1;
            put(button("Parts", slot + 3), "visible", { Line(kIntConst, Word(1)) });
            put(Line(kVariablePush, Path({ "Pane", "Parts", "text" }, slot + 4)), "text", { parts, eval });
            put(Line(kVariablePush, Path({ "Pane", "Parts", "title" }, slot + 5)), "text", { Local("car_data", 1), eval, Line(kAttributePush, Text("name")), eval });
            const auto two = [&]() { put(button("Buy", slot + 6), "x", { x(230.f) }); put(button("Parts", slot + 3), "x", { x(350.f) }); };
            if (about)
            {
                Add(c, { button("About", slot + 7), eval, Line(kAttributePush, Text("visible")), eval, {} });
                const size_t alone = c.size() - 1;
                put(button("Buy", slot + 6), "x", { x(170.f) });
                put(button("About", slot + 7), "x", { x(290.f) });
                put(button("Parts", slot + 3), "x", { x(410.f) });
                c.push_back({});
                const size_t done = c.size() - 1;
                c[alone] = Line(kJumpZero, Word(index + uint32_t(c.size())));
                two();
                c[done] = Line(kJump, Word(index + uint32_t(c.size())));
            }
            else
                two();
            c.push_back({});
            const size_t done = c.size() - 1;
            c[none] = Line(kJumpZero, Word(index + uint32_t(c.size())));
            put(button("Parts", slot + 3), "visible", { Line(kIntConst, Word(0)) });
            if (about)
                put(button("About", slot + 7), "x", { x(350.f) });
            c[done] = Line(kJump, Word(index + uint32_t(c.size())));
            return c;
        }, 8, true)) // (Description's lines jump to the return when they're done: to these now)
        return false;
    if (g_partsSheet)
        return PartsClipboard(d);
    // the button's module, in the project's own code before the one of Purchase
    if (!Find(d, "", "BuyCarDialog", f))
        return false;
    std::string buy = Path({ "GTmodeProject", "BuyCarRoot", "Pane", "Buy" }, 0);
    buy.resize(buy.size() - 4);
    size_t at = 0;
    while (at < f.list.size() && !(f.list[at].op == kModuleDefine && !d.compare(f.list[at].operands, buy.size(), buy)))
        at++;
    return at < f.list.size() && Insert(d, f, at, [](uint32_t, uint32_t) {
        Lines c;
        AddModule(c, { "GTmodeProject", "BuyCarRoot", "Pane", "Parts" }, "onActivate", AboutOpen("Parts", 320));
        return c;
    }, 0);
}
bool AboutInCarView(std::string& d)
{
    Function f;
    if (!Find(d, "onInitialize", "GetDescriptionID", f))
        return false;
    const size_t at = After(d, f, kAttributePush, Text("getCarLabel"), kPop); // past  did = GetDescriptionID(...);
    return at < f.list.size() && Insert(d, f, at, [](uint32_t slot, uint32_t index) {
        return About(slot, index, Line(kVariablePush, Word(2) + Text("CarViewRoot") + Text("CarViewRoot") + Word(3)),
            { Line(kVariablePush, Word(2) + Text("current_car") + Text("current_car") + Word(8)), Line(kEval), Line(kAttributePush, Text("getCarLabel")), Line(kEval), Line(kCall, Word(0)), Line(kEval) }, true);
    }, 2);
}
// The garage's two columns of your choice can also show (and sort by) the engine's size and the car's length: dispItem_
// gets "Displacement", "Length" and "Engine" as 10 to 12, with what they need in
//   getItemText(context, car, item):  if (item >= 12) return main::menu::MUtility::GetFormatString("@engine", car.getCarLabel());
//     if (item >= 10) return item == 10 ? car.getCatDisplacement() : car.getCatLength();
//   doSort():  if (column_ >= 3 && (column_ == 3 ? item0_ : item1_) >= 10) { list_.sort(vspecSizeLess); return; }
//   function vspecSizeLess(a, b) { item = column_ == 3 ? item0_ : item1_;  text = main::menu::MUtility::GetFormatString;
//     x = text("@number", getItemText(nil, a, item));  y = text("@number", getItemText(nil, b, item));  return sortUp_ ? x < y : y < x; }
// ("@number" writes a size or a length in eight digits, so that texts are in the numbers' order)
bool InsertText(std::string& d, const char* function, const char* known, size_t at, std::vector<std::pair<std::string, uint32_t>> own, const char* text);
bool MoreSortKeys(std::string& d, const char* garage, bool career)
{
    static const auto own = [](const char* name, uint32_t slot) { return Line(kVariablePush, Word(2) + Text(name) + Text(name) + Word(slot)); };
    // what the column being sorted shows, in slots from slot on; next is where the lines go
    static const auto item = [](uint32_t slot, uint32_t next) {
        const std::string eval = Line(kEval);
        return Lines{ own("column_", slot), eval, Line(kIntConst, Word(3)), Line(kBinaryOperator, Text("==")), Line(kJumpZero, Word(next + 8)), own("item0_", slot + 1), eval, Line(kJump, Word(next + 10)),
            own("item1_", slot + 2), eval };
    };
    static const std::string eval = Line(kEval), ten = Line(kIntConst, Word(10)), atLeast = Line(kBinaryOperator, Text(">=")), done = Line(kSetState, std::string(1, 1));
    Function f;
    if (!Find(d, "", garage, f))
        return false;
    const auto has = [&](size_t i, Op op, const std::string& operands) { return i < f.list.size() && f.list[i].op == op && !d.compare(f.list[i].operands, operands.size(), operands); };
    size_t items = 0;
    while (items < f.list.size() && !has(items, kStaticDefine, Text("dispItem_")))
        items++;
    if (!has(items + 12, kArrayPush, Word(10)) || !has(items + 11, kStringConst, Text("aspiration")))
        return false;
    memcpy(&d[f.list[items + 12].operands], Word(career ? 16 : 14).data(), 4);
    // and "Year" (13), the model year as GT4 has it; in GT Mode also "Mileage" and "Oil" (14 and 15): the odometer as the used
    // car lots write it, and the oil's life left
    static const auto names = [](uint32_t, uint32_t) {
        return Lines{ Line(kStringConst, Text("Displacement")), Line(kStringConst, Text("Length")), Line(kStringConst, Text("Engine")), Line(kStringConst, Text("Year")) };
    };
    static const auto more = [](uint32_t, uint32_t) {
        return Lines{ Line(kStringConst, Text("Displacement")), Line(kStringConst, Text("Length")), Line(kStringConst, Text("Engine")), Line(kStringConst, Text("Year")),
            Line(kStringConst, Text("Mileage")), Line(kStringConst, Text("Oil")) };
    };
    if (!(career ? Insert(d, f, items + 12, more, 0) : Insert(d, f, items + 12, names, 0)))
        return false;
    // (the functions come after this place in the root's code, which holds theirs: each is found anew)
    if (!Prepend(d, "getItemText", "getCurrentPWR", [](uint32_t, uint32_t) {
            const std::string what = Local("item", 2), car = Local("car", 1);
            return Lines{ what, eval, ten, atLeast, Line(kJumpZero, Word(25)), what, eval, ten, Line(kBinaryOperator, Text("==")), Line(kJumpZero, Word(17)),
                car, eval, Line(kAttributePush, Text("getCatDisplacement")), eval, Line(kCall, Word(0)), eval, Line(kJump, Word(23)),
                car, eval, Line(kAttributePush, Text("getCatLength")), eval, Line(kCall, Word(0)), eval, Line(kPop), done };
        }))
        return false;
    if (!Prepend(d, "getItemText", "getCurrentPWR", [](uint32_t slot, uint32_t) {
            const std::string what = Local("item", 2);
            return Lines{ what, eval, Line(kIntConst, Word(12)), atLeast, Line(kJumpZero, Word(18)), Line(kVariablePush, Path({ "main", "menu", "MUtility", "GetFormatString" }, slot)), eval,
                Line(kStringConst, Text("@engine")), Local("car", 1), eval, Line(kAttributePush, Text("getCarLabel")), eval, Line(kCall, Word(0)), eval, Line(kCall, Word(2)), eval, Line(kPop), done };
        }))
        return false;
    if (career && !InsertText(d, "getItemText", "getCurrentPWR", 0, { { "car", 1 }, { "item", 2 } }, R"(
            if (item == 14) { return car.getOdometer("%.1t%s"); }
            if (item == 15) { return main::menu::MUtility::GetFormatString("@oil", car.getOilLifeRate().toString()); })"))
        return false;
    if (!InsertText(d, "getItemText", "getCurrentPWR", 0, { { "car", 1 }, { "item", 2 } }, R"(
            if (item == 13) { return main::menu::MCarData::GetModelYear(car.getCarLabel()).toString(); })"))
        return false;
    if (!Find(d, "doSort", "sortByPWR", f) || !Insert(d, f, 0, [](uint32_t slot, uint32_t) {
            Lines c{ own("column_", slot), eval, Line(kIntConst, Word(3)), atLeast, {} };
            Lines shown = item(slot + 1, uint32_t(c.size()));
            c.insert(c.end(), shown.begin(), shown.end());
            Add(c, { ten, atLeast, {}, own("list_", slot + 4), eval, Line(kAttributePush, Text("sort")), eval, own("vspecSizeLess", slot + 5), eval, Line(kCall, Word(1)), eval, Line(kPop), done });
            for (std::string& l : c)
                if (l.empty())
                    l = Line(kJumpZero, Word(uint32_t(c.size())));
            return c;
        }, 6))
        return false;
    if (!Find(d, "", garage, f))
        return false;
    return Insert(d, f, items, [](uint32_t, uint32_t) {
        const std::string what = Local("item", 3), x = Local("x", 7), y = Local("y", 8), set = Line(kAssign), end = Line(kPop), less = Line(kBinaryOperator, Text("<"));
        Lines c{ what };
        Lines shown = item(4, 1);
        c.insert(c.end(), shown.begin(), shown.end());
        Add(c, { set, end });
        for (const bool second : { false, true })
            Add(c, { second ? y : x, Line(kVariablePush, Path({ "main", "menu", "MUtility", "GetFormatString" }, 9)), eval, Line(kStringConst, Text("@number")), own("getItemText", 10), eval,
                Line(kNilConst), second ? Local("b", 1) : Local("a", 0), eval, what, eval, Line(kCall, Word(3)), eval, Line(kCall, Word(2)), eval, set, end });
        Add(c, { own("sortUp_", 11), eval, Line(kJumpZero, Word(uint32_t(c.size()) + 10)), x, eval, y, eval, less, end, done, y, eval, x, eval, less, end, done, done });
        return Lines{ Line(kFunctionDefine, CodeOf("vspecSizeLess", { "a", "b" }, 12, c)) };
    }, 0);
}

bool CareerSortKeys(std::string& d) { return MoreSortKeys(d, "GTmodeProject::GarageRoot", true); }
bool ArcadeSortKeys(std::string& d) { return MoreSortKeys(d, "ArcadeProject::GarageRoot", false); }

// An event's page names the car it gives for winning all of it, from the showrooms' list (PresentData, a row per event
// under its races' code with 00 at its end), before box.adjustSize():
//   event = main::menu::MUtility::GetFormatString("@event", code[0]);
//   for (i = 0; i < PresentData::detail_carlist.size; i++)
//     if (PresentData::detail_carlist[i] == event && PresentData::type_carlist[i] == "car")
//       add_regulation_row(context, box, "Prize Car", main::menu::MCarData::GetCarName(PresentData::content_carlist[i]));
bool PrizeCar(std::string& d)
{
    Function f;
    size_t at;
    return Find(d, "onInitialize", "getPrizeGC", f) && (at = EventRowsEnd(d, f)) && Insert(d, f, at, [](uint32_t slot, uint32_t index) {
        const std::string event = Local("vspecEvent", slot), i = Local("vspecRow", slot + 1), eval = Line(kEval), of = Line(kBinaryOperator, Text("[]")), same = Line(kBinaryOperator, Text("=="));
        const std::string set = Line(kAssign), end = Line(kPop), events = Line(kVariablePush, Path({ "PresentData", "detail_carlist" }, slot + 2));
        Lines c{ event, Line(kVariablePush, Path({ "main", "menu", "MUtility", "GetFormatString" }, slot + 3)), eval, Line(kStringConst, Text("@event")), Local("code", 7), eval,
            Line(kIntConst, Word(0)), of, eval, Line(kCall, Word(2)), eval, set, end, i, Line(kIntConst, Word(0)), set, end };
        const uint32_t loop = index + uint32_t(c.size());
        Add(c, { i, eval, events, eval, Line(kAttributePush, Text("size")), eval, Line(kBinaryOperator, Text("<")), {} });
        const size_t done = c.size() - 1;
        Add(c, { events, eval, i, eval, of, eval, event, eval, same, {} });
        const size_t other = c.size() - 1;
        Add(c, { Line(kVariablePush, Path({ "PresentData", "type_carlist" }, slot + 4)), eval, i, eval, of, eval, Line(kStringConst, Text("car")), same, {} });
        const size_t paper = c.size() - 1;
        Add(c, { Line(kVariablePush, Word(2) + Text("add_regulation_row") + Text("add_regulation_row") + Word(32)), eval, Local("context", 0), eval, Local("box", 18), eval,
            Line(kStringConst, Text("Prize Car")), Line(kVariablePush, Path({ "main", "menu", "MCarData", "GetCarName" }, slot + 5)), eval,
            Line(kVariablePush, Path({ "PresentData", "content_carlist" }, slot + 6)), eval, i, eval, of, eval, Line(kCall, Word(1)), eval, Line(kCall, Word(4)), eval, end });
        c[other] = c[paper] = Line(kJumpZero, Word(index + uint32_t(c.size())));
        Add(c, { i, i, eval, Line(kIntConst, Word(1)), Line(kBinaryOperator, Text("+")), set, end, Line(kJump, Word(loop)) });
        c[done] = Line(kJumpZero, Word(index + uint32_t(c.size())));
        return c;
    }, 7, true);
}

// Home says more of your car, in the garage door's shadow: its power, its weight and its engine, in a text of ours in the
// layout (CarSpec). After CarName.text = car_garage.name;
//   car_garage.updateCurrentStatus();
//   CarSpec.text = "%d%s".format(car_garage.getCurrentPower(), main::menu::MUnit::GetUnitOfPower())
//     + "   " + car_garage.getCurrentMs("%d%s") + "   " + main::menu::MUtility::GetFormatString("@engine", car_garage.getCarLabel());
// The tune shop names the AWD conversions of vspec_super.h as such: they are GT4's variable centre differential part, whose
// name and text say it is for four-wheel drive cars. In the parts' onFocusEnter, after the name and the tip are set:
//   if (name == "VALIABLE_CENTER_DEF_DRIVETRAIN") { doc = GetFormatString("@awd", current_car.getCarLabel());
//     if (doc != "") { Name::label.text = "AWD Conversion"; TuningApplyRoot::Common::ToolTip::tip.value = doc; } }
// Fitting a part, buying an oil change and the like show a progress bar that is only a timer (dummyProgress: random steps
// to full, half a second each): Vspec ends it at once, with the game's own "ok" sound
bool InstantParts(std::string& d)
{
    return InsertText(d, "dummyProgress", "now working", 0, { { "context", 0 } }, R"(
        main::sound.play("ok");
        return;
    )");
}
// After a part is paid for, GT4 asks "Do you want to equip them now?" and then says "Parts have been equipped." (or
// "You have done this."). Vspec fits it at once and says nothing: the tick on the part shows it is fitted. Put in the
// parts page's onActivate after main::game.setNeedSave(), it does what GT4's own code does next, without the dialogs:
//   if (type < 32) { current_car.getParts(type, category); (25: and 26) set_parts_consistent(...); }
//   else if (type == 32) current_car.refreshBody();   then visiblity_refresh(context); return 2;
bool InstantFit(std::string& d)
{
    const char* known = "You bought it. Do you equip this parts now?";
    Function f;
    if (!Find(d, "onActivate", known, f))
        return false;
    size_t at = 0;
    while (at < f.list.size() && !(f.list[at].op == kAttributePush && !d.compare(f.list[at].operands, 13, Text("setNeedSave"))))
        at++;
    at += 5; // past it, its Eval, Call, Eval and Pop
    if (at >= f.list.size() || f.list[at].op != kVariablePush)
        return false;
    return InsertText(d, "onActivate", known, at, { { "context", 0 }, { "event", 1 }, { "type", 4 }, { "category", 5 } }, R"(
        if (type < 32) {
            current_car.getParts(type, category);
            if (type == 25) { current_car.getParts(26, category); }
            set_parts_consistent(current_car, type, category);
        } else {
            if (type == 32) { current_car.refreshBody(); }
        }
        visiblity_refresh(context);
        return 2;
    )");
}
bool AwdName(std::string& d)
{
    Function f;
    if (!Find(d, "onFocusEnter", "parts_category", f) || f.list.empty() || f.list.back().op != kSetState)
        return false;
    return InsertText(d, "onFocusEnter", "parts_category", f.list.size() - 1, { { "context", 0 }, { "name", 6 } }, R"(
        if (name == "VALIABLE_CENTER_DEF_DRIVETRAIN") {
            vspecDoc = main::menu::MUtility::GetFormatString("@awd", TuningApplyRoot::current_car.getCarLabel());
            if (vspecDoc != "") {
                Name::label.text = "AWD Conversion";
                TuningApplyRoot::Common::ToolTip::tip.value = vspecDoc;
            }
        })");
}
// and so does its buying dialog, after it writes the part's name in its title (TuningDialog's onInitialize, cg = the car)
bool AwdTitle(std::string& d)
{
    Function f;
    if (!Find(d, "onInitialize", "current_price", f))
        return false;
    const size_t at = After(d, f, kVariablePush, Word(4) + Text("Pane") + Text("Title") + Text("label"), kPop);
    return at < f.list.size() && InsertText(d, "onInitialize", "current_price", at, { { "context", 0 }, { "cg", 2 } }, R"(
        if (getPartsShopName(current_type, current_category) == "VALIABLE_CENTER_DEF_DRIVETRAIN") {
            if (main::menu::MUtility::GetFormatString("@awd", cg.getCarLabel()) != "") { Pane::Title::label.text = "AWD Conversion"; }
        })");
}
// A season of independent events still needs the course picker. The race reloads the project,
// so restore the list before EventCourseRoot reads its title.
bool ChampEventsTitle(std::string& d)
{
    Function f;
    if (!InsertText(d, "onInitialize", "piece/event_flyer/ts_", 0, { { "context", 0 } }, R"(
        if (main::menu::MUtility::GetFormatString("@synth", "cb:is|" + main::game.menuRef(1)) == "1") {
            if (!EventData.defined(main::game.menuRef(1))) {
                EventData.defineStatic(main::game.menuRef(1), [EventData::BeginnerHallEvents[0], EventInfo(main::menu::MUtility::GetFormatString("@synth", "cb:code"))]);
            }
        })") || !Find(d, "onInitialize", "piece/event_flyer/ts_", f))
        return false;
    const size_t at = After(d, f, kVariablePush, Word(2) + Text("enterPage") + Text("enterPage"), kPop);
    if (at >= f.list.size() || !InsertText(d, "onInitialize", "piece/event_flyer/ts_", at, { { "context", 0 } }, R"(
        if (main::menu::MUtility::GetFormatString("@synth", "cb:is|" + main::game.menuRef(1)) == "1") { setPageTitle(context, EventCourseRoot, main::menu::MUtility::GetFormatString("@synth", "cb:title")); })"))
        return false;
    if (!Find(d, "onInitialize", "piece/event_flyer/ts_", f) || f.list.empty() || f.list.back().op != kSetState)
        return false;
    return InsertText(d, "onInitialize", "piece/event_flyer/ts_", f.list.size() - 1, { { "context", 0 } }, R"(
        if (main::menu::MUtility::GetFormatString("@synth", "cb:is|" + main::game.menuRef(1)) == "1") {
            FG1::flyer.visible = 0;
            main::menu::MUtility::GetFormatString("@synth", "cb:photo");
        })") && Find(d, "onFocusEnter", "event_spec|stage", f) && InsertText(d, "onFocusEnter", "event_spec|stage", 0, { { "context", 0 }, { "event", 1 } }, R"(
        if (main::menu::MUtility::GetFormatString("@synth", "cb:is|" + main::game.menuRef(1)) == "1") {
            if (event.widget != nil) {
                if (event.widget.defined("racecode")) {
                    course = main::menu::MRaceData(event.widget["racecode"]).course_code;
                    path = main::menu::MUtility::GetFormatString("@synth", "cb:map|" + course);
                    if (path != "") {
                        face = EventCourseRoot::FG1::map;
                        face.from_disk = 1;
                        face.setImagePath(path);
                        face.doInitialize(context);
                        face.x = 16.0;
                        face.y = 84.0;
                        face.w = 138.0;
                        face.h = 135.0;
                        face.visible = 1;
                        EventCourseRoot::FG1::mapshade.visible = 1;
                    }
                    path = main::menu::MUtility::GetFormatString("@synth", "cb:photo|" + course);
                    if (path != "") {
                        top = EventCourseRoot::BG::photo1;
                        under = EventCourseRoot::BG::photo0;
                        EventCourseRoot::BG::headshade.visible = 1;
                        out = 0;
                        face = top;
                        if (main::menu::MUtility::GetFormatString("@synth", "cb:photoside") == "0") { out = 1; face = under; }
                        face.from_disk = 1;
                        face.setImagePath(path);
                        face.doInitialize(context);
                        face.x = 0.0;
                        face.y = 0.0;
                        face.w = 640.0;
                        face.h = 448.0;
                        face.visible = 1;
                        top.actor = main::menu::MFadeActor(top, 1.0);
                        top.actor.repeat = 0;
                        top.actor.period = 0.35;
                        top.actor.over = 0.0;
                        top.actor.out = out;
                    }
                }
            }
        })");
}
// its photos of the courses: two, one over the other, between GT4's flag and the shade at the foot
bool ChampPhotosLayout(std::string& t)
{
    namespace m = menu_text;
    size_t at = t.find("name string {\"EventCourseRoot\"}");
    if (at == std::string::npos || (at = t.find("name string {\"BG\"}", at)) == std::string::npos)
        return false;
    const size_t count = t.find("children [3]", at), shade = t.find("name string {\"shadow\"}", at);
    if (count == std::string::npos || shade == std::string::npos || count > shade)
        return false;
    const size_t node = t.rfind("ColorFace", shade);
    if (node == std::string::npos || node < count)
        return false;
    std::string two;
    for (const char* name : { "photo0", "photo1" })
        two += m::Node("ImageFace", m::Name(name) + m::Rect(0, 0, 640, 448) + " visible digit {0}\n cache digit {0}\n");
    two += m::ColorFace("headshade", m::Rect(0, 0, 640, 78) + " visible digit {0}\n", { "0 0 0 130", "0 0 0 130", "0 0 0 40", "0 0 0 40" }); // (the page's title is white)
    t.insert(node, two);
    t.replace(count, 12, "children [6]");
    // the course's map (the disc's own, piece/crs_map), top left
    return AddChild(t, { "EventCourseRoot", "FG1" }, m::ColorFace("mapshade", m::Rect(0, 78, 230, 150) + " visible digit {0}\n", { "0 0 0 180", "0 0 0 0", "0 0 0 0", "0 0 0 180" })) &&
        AddChild(t, { "EventCourseRoot", "FG1" }, m::Node("ImageFace", m::Name("map") + m::Rect(16, 84, 138, 135) + " visible digit {0}\n cache digit {0}\n"));
}
// The Championship Builder's prize car, given on GT4's own prize page (PresentRoot). Back from the season's last race, the GT
// Mode project's onLoad lists the prizes won (present_list); a won season adds -1. PresentRoot::play shows -1 itself through
// CarPane's get_car, which puts the car in the garage, and does not mark a prize of GT4's own list as given
bool ChampPrize(std::string& d)
{
    Function f;
    if (!Find(d, "onLoad", "makeEntitledPresentListByProject", f))
        return false;
    const size_t at = After(d, f, kVariablePush, Path({ "PresentRoot", "makeEntitledPresentListByProject" }, 15), kPop);
    if (at >= f.list.size() || !InsertText(d, "onLoad", "makeEntitledPresentListByProject", at, { { "present_list", 14 } }, R"(
            if (main::menu::MUtility::GetFormatString("@synth", "cb:prizewon") != "") { present_list.push(0 - 1); })"))
        return false;
    if (!InsertText(d, "play", "get_movie", 0, { { "context", 0 } }, R"(
        if (current_idx < current_list.size) {
            if (current_list[current_idx] < 0) {
                current_idx = current_idx + 1;
                CarPane.visible = 1;
                PaperPane.visible = 0;
                prize = main::menu::MUtility::GetFormatString("@synth", "cb:prizetake");
                context.pushEvent(main::menu::MScriptEvent(context, CarPane, "get_car", ["vspec", "", "car", prize, "-"]));
                return;
            }
        })"))
        return false;
    // ("vspec": none of get_car's own kinds, so it looks up no event of GT4's; the line under the car is ours)
    return Find(d, "get_car", "since garage full you didnot get", f) && !f.list.empty() && f.list.back().op == kSetState &&
        InsertText(d, "get_car", "since garage full you didnot get", f.list.size() - 1, { { "context", 0 }, { "func", 1 }, { "no_get", 21 } }, R"(
            if (func == "vspec") { ToolTip::tip.value = "Season prize:  " + main::menu::MUtility::GetFormatString("@synth", "cb:title") + no_get; })");
}
// GT4's course screen opened for a Championship Builder round: which groups L2/R2 go to, under the course's picture
bool CourseHintLayout(std::string& t)
{
    const auto hint = [](const char* name, const char* rect, const char* align) {
        return Node("TextFace", Box(name, rect, "visible digit {0}\ntext_color RGBA {255 255 255 255}\nfont string {\"hm_16\"}\nscale_x digit {0.85}\nscale_y digit {0.85}\nshadow digit {2}\nalign digit {" + std::string(align) + "}\n"));
    };
    return AddChild(t, { "CourseEntryRoot" }, hint("VspecL2", "34 266 280 18", "3")) && AddChild(t, { "CourseEntryRoot" }, hint("VspecR2", "326 266 280 18", "5"));
}
bool HomeCarLayout(std::string& t)
{
    return AddChild(t, { "HomeRoot", "Car" }, Node("TextFace", Box("CarSpec", "32 216 352 20", "text_color RGBA {255 255 255 255}\nfont string {\"hm_16\"}\nscale_x digit {0.9}\nscale_y digit {0.9}\nshadow digit {1}\n")));
}
bool HomeCar(std::string& d)
{
    Function f;
    if (!Find(d, "onInitialize", "Car::CarName", f))
        return false;
    const std::string car = Word(1) + Text("car_garage") + Word(12);
    if (std::none_of(f.list.begin(), f.list.end(), [&](const Instruction& i) { return i.op == kVariablePush && !d.compare(i.operands, car.size(), car); }))
        return false;
    const size_t at = After(d, f, kAttributePush, Text("name"), kPop);
    return at < f.list.size() && Insert(d, f, at, [](uint32_t slot, uint32_t) {
        const std::string spec = Line(kVariablePush, Path({ "Car", "CarSpec" }, slot)), text = Line(kAttributePush, Text("text")), eval = Line(kEval), plus = Line(kBinaryOperator, Text("+"));
        const std::string own = Local("car_garage", 12), gap = Line(kStringConst, Text("   "));
        return Lines{ own, eval, Line(kAttributePush, Text("updateCurrentStatus")), eval, Line(kCall, Word(0)), eval, Line(kPop), spec, eval, text,
            Line(kStringConst, Text("%d%s")), Line(kAttributePush, Text("format")), eval, own, eval, Line(kAttributePush, Text("getCurrentPower")), eval, Line(kCall, Word(0)), eval,
            Line(kVariablePush, Path({ "main", "menu", "MUnit", "GetUnitOfPower" }, slot + 1)), eval, Line(kCall, Word(0)), eval, Line(kCall, Word(2)), eval, gap, plus,
            own, eval, Line(kAttributePush, Text("getCurrentMs")), eval, Line(kStringConst, Text("%d%s")), Line(kCall, Word(1)), eval, plus, gap, plus,
            Line(kVariablePush, Path({ "main", "menu", "MUtility", "GetFormatString" }, slot + 2)), eval, Line(kStringConst, Text("@engine")), own, eval, Line(kAttributePush, Text("getCarLabel")), eval,
            Line(kCall, Word(0)), eval, Line(kCall, Word(2)), eval, plus, Line(kAssign), Line(kPop) };
    }, 3);
}

// The sheet with a car's data (buying, selling and the garage's): the engine's name in the empty half of its heading "Engine"
//   Pane::VBox::Line0::td.text = main::menu::MUtility::GetFormatString("@engine", cg.getCarLabel());  ...td.adjustScale();
bool EngineOnSheet(std::string& d)
{
    Function f;
    if (!Find(d, "onInitialize", "getCatEngineCam", f))
        return false;
    const size_t at = After(d, f, kStringConst, Text("Engine"), kPop); // past  Line0::th.text = ...;
    return at < f.list.size() && Insert(d, f, at, [](uint32_t slot, uint32_t) {
        const std::string eval = Line(kEval), td = Line(kVariablePush, Path({ "Pane", "VBox", "Line0", "td" }, slot));
        return Lines{ td, eval, Line(kAttributePush, Text("text")), Line(kVariablePush, Path({ "main", "menu", "MUtility", "GetFormatString" }, slot + 1)), eval, Line(kStringConst, Text("@engine")),
            Local("cg", 2), eval, Line(kAttributePush, Text("getCarLabel")), eval, Line(kCall, Word(0)), eval, Line(kCall, Word(2)), eval, Line(kAssign), Line(kPop),
            td, eval, Line(kAttributePush, Text("adjustScale")), eval, Line(kCall, Word(0)), eval, Line(kPop) };
    }, 2);
}

// Script written as text, for whole pages of ours: statements  a = b;  a.b(c);  if (a) { } else { }  while (a) { }
// return a;  and in expressions names (with ::), "texts", whole numbers, nil, . [ ] ( ) ! - + * / == != < > <= >=. A name is the
// function's own when it is one of its parameters or given a value as a bare name, and the project's otherwise.
struct Compiler
{
    const char* at;
    uint32_t base = 0;               // where the first line goes in its function
    uint32_t slots = 0;              // the function's variables so far
    Lines out;
    std::vector<std::string> own;    // the function's own names
    std::vector<std::pair<std::string, uint32_t>> known{}; // a name and its slot
    bool ok = true;

    void Space()
    {
        while (*at == ' ' || *at == '\n')
            at++;
    }
    bool Is(const char* token)
    {
        Space();
        const size_t n = strlen(token);
        if (strncmp(at, token, n) || (isalpha((unsigned char)*token) && (isalnum((unsigned char)at[n]) || at[n] == '_')))
            return false;
        at += n;
        return true;
    }
    void Need(const char* token) { ok = Is(token) && ok; }
    std::string Word_()
    {
        Space();
        const char* from = at;
        while (isalnum((unsigned char)*at) || *at == '_')
            at++;
        ok = ok && at != from;
        return std::string(from, at);
    }
    void Name()
    {
        std::vector<std::string> parts{ Word_() };
        while (ok && at[0] == ':' && at[1] == ':')
            at += 2, parts.push_back(Word_());
        std::string whole, p;
        for (const std::string& k : parts)
            p += Text(k), whole += (whole.empty() ? "" : "::") + k;
        const bool mine = parts.size() == 1 && std::find(own.begin(), own.end(), whole) != own.end();
        auto i = std::find_if(known.begin(), known.end(), [&](const auto& k) { return k.first == whole; });
        if (i == known.end())
            i = known.insert(known.end(), { whole, slots++ });
        Add(out, { Line(kVariablePush, (mine ? Word(1) + p : Word(uint32_t(parts.size()) + 1) + p + Text(whole)) + Word(i->second)), Line(kEval) });
    }
    void Value()
    {
        if (Is("!"))
            return Value(), out.push_back(Line(kUnaryOperator, Text("!")));
        if (Is("-"))
            return Value(), out.push_back(Line(kUnaryOperator, Text("-@")));
        Space();
        if (Is("nil"))
            out.push_back(Line(kNilConst));
        else if (isdigit((unsigned char)*at))
        {
            char* end;
            const long n = strtol(at, &end, 10);
            const bool whole = *end != '.';
            out.push_back(whole ? Line(kIntConst, Word(uint32_t(n))) : Line(kFloatConst, Word(Bits(strtof(at, &end)))));
            at = end;
        }
        else if (*at == '"')
        {
            const char* from = ++at;
            while (*at && *at != '"')
                at++;
            out.push_back(Line(kStringConst, Text(std::string(from, at))));
            ok = ok && *at++ == '"';
        }
        else if (Is("("))
            Expression(), Need(")");
        else if (Is("[")) // a list: its items, then how many
        {
            uint32_t n = 0;
            if (!Is("]"))
            {
                do
                    Expression(), n++;
                while (ok && Is(","));
                Need("]");
            }
            out.push_back(Line(kArrayPush, Word(n)));
        }
        else
            Name();
        while (ok)
            if (Is("."))
                Add(out, { Line(kAttributePush, Text(Word_())), Line(kEval) });
            else if (Is("["))
                Expression(), Need("]"), Add(out, { Line(kBinaryOperator, Text("[]")), Line(kEval) });
            else if (Is("("))
            {
                uint32_t n = 0;
                if (!Is(")"))
                {
                    do
                        Expression(), n++;
                    while (ok && Is(","));
                    Need(")");
                }
                Add(out, { Line(kCall, Word(n)), Line(kEval) });
            }
            else
                break;
    }
    void Product()
    {
        Value();
        for (bool more = true; ok && more;)
        {
            more = false;
            for (const char* op : { "*", "/" })
                if (Is(op))
                    Value(), out.push_back(Line(kBinaryOperator, Text(op))), more = true;
        }
    }
    void Sum()
    {
        Product();
        for (bool more = true; ok && more;)
        {
            more = false;
            for (const char* op : { "+", "-" })
                if (Is(op))
                    Product(), out.push_back(Line(kBinaryOperator, Text(op))), more = true;
        }
    }
    void Expression()
    {
        Sum();
        for (const char* op : { "==", "!=", "<=", ">=", "<", ">" })
            if (Is(op))
                return Sum(), out.push_back(Line(kBinaryOperator, Text(op)));
    }
    size_t Jump() { return out.push_back({}), out.size() - 1; }
    void Here(size_t jump, Op op) { out[jump] = Line(op, Word(base + uint32_t(out.size()))); }
    void Block()
    {
        Need("{");
        while (ok && !Is("}"))
            ok = *at != 0, Statement();
    }
    void Statement()
    {
        const std::string leave = Line(kSetState, std::string(1, 1));
        if (Is("if"))
        {
            Need("("), Expression(), Need(")");
            const size_t no = Jump();
            Block();
            if (!Is("else"))
                return Here(no, kJumpZero);
            const size_t done = Jump();
            Here(no, kJumpZero);
            Block();
            Here(done, kJump);
        }
        else if (Is("while"))
        {
            const uint32_t again = base + uint32_t(out.size());
            Need("("), Expression(), Need(")");
            const size_t done = Jump();
            Block();
            out.push_back(Line(kJump, Word(again)));
            Here(done, kJumpZero);
        }
        else if (Is("return"))
        {
            if (!Is(";"))
                Expression(), Need(";"), out.push_back(Line(kPop));
            out.push_back(leave);
        }
        else
        {
            const char* from = at;
            Space();
            const std::string name = Word_(); // a bare name that gets a value is the function's own from here on
            Space();
            if (*at == '=' && at[1] != '=')
                own.push_back(name);
            at = from;
            Expression();
            if (Is("="))
                ok = ok && out.back() == Line(kEval), out.pop_back(), Expression(), out.push_back(Line(kAssign));
            Need(";");
            out.push_back(Line(kPop));
        }
    }
    bool All()
    {
        for (Space(); ok && *at; Space())
            Statement();
        return ok;
    }
};
// a function's definition, from text ({}: the text has a fault)
std::string FunctionText(const char* name, std::initializer_list<const char*> parameters, const char* text)
{
    Compiler c{ text };
    for (const char* p : parameters)
        c.own.push_back(p), c.known.emplace_back(p, c.slots++);
    c.slots++; // the module's
    if (!c.All())
    {
        const size_t done = size_t(c.at - text);
        Log("vspec: script text for %s has a fault %zu characters in, at \"%.40s\" (no // notes in it)", name, done, c.at);
        return {};
    }
    c.out.push_back(Line(kSetState, std::string(1, 1)));
    return Line(kFunctionDefine, CodeOf(name, parameters, c.slots, c.out));
}
// text put in a function of the game's before its instruction at; own: its variables the text uses, with their slots
bool InsertText(std::string& d, const char* function, const char* known, size_t at, std::vector<std::pair<std::string, uint32_t>> own, const char* text)
{
    Function f;
    if (!Find(d, function, known, f) || at > f.list.size())
        return false;
    static Compiler c;
    uint32_t slots;
    memcpy(&slots, &d[f.count - 8], 4);
    c = Compiler{ text, uint32_t(at), slots };
    for (const auto& [name, slot] : own)
        c.own.push_back(name), c.known.emplace_back(name, slot);
    return c.All() && Insert(d, f, at, [](uint32_t, uint32_t) { return c.out; }, c.slots - slots, at == 0 ? false : true);
}
// a module's start in the project's own code: where it is, and where its first line goes
size_t ModuleAt(const std::string& d, const Function& root, std::initializer_list<const char*> path)
{
    std::string p = Path(path, 0);
    p.resize(p.size() - 4); // (no slot)
    size_t at = 0;
    while (at < root.list.size() && !(root.list[at].op == kModuleDefine && !d.compare(root.list[at].operands, p.size(), p)))
        at++;
    return at;
}
bool AddFunctions(std::string& d, std::initializer_list<const char*> path, const Lines& functions, bool newModule, std::initializer_list<const char*> before = {},
    const char* known = "GTmodeProject::WingShopRoot") // (known: a module of the project's)
{
    Function root;
    if (std::find(functions.begin(), functions.end(), std::string()) != functions.end() || !Find(d, "", known, root))
        return false;
    static Lines lines;
    lines.clear();
    if (newModule)
    {
        std::string p = Path(path, 0);
        p.resize(p.size() - 4);
        Add(lines, { Line(kModuleDefine, p), Line(kNop) });
    }
    lines.insert(lines.end(), functions.begin(), functions.end());
    if (newModule)
        Add(lines, { Line(kNop), Line(kSetState, std::string(1, 0)) });
    const size_t module = ModuleAt(d, root, newModule ? before : path), at = newModule ? module : module + 2; // (its Nop)
    return module < root.list.size() && Insert(d, root, at, [](uint32_t, uint32_t) { return lines; }, 0);
}

// The clipboard comes up from below and goes back there: by the button again, or Back (Purchase, whose window
// is see-through, takes it away at once). A used car's page starts on Purchase: it kept the last
// car's button, which may be a Parts this one has not. state: "open" while it is up
bool PartsClipboard(std::string& d)
{
    const Lines button{ FunctionText("onActivate", { "context" }, R"(
            S = Pane::PartsSheet;
            if (Pane::Parts["state"].text == "open") {
                main::sound.play("cancel");
                Pane::Parts["state"].text = "";
                S.actor.out = 1;
                return 2;
            }
            main::sound.play("ok");
            S["car"].text = Pane::Parts["title"].text;
            S["car"].adjustScale();
            S["p0"].text = main::menu::MUtility::GetFormatString("@synth", "parts:p0");
            S["p1"].text = main::menu::MUtility::GetFormatString("@synth", "parts:p1");
            S["pd"].text = main::menu::MUtility::GetFormatString("@synth", "parts:pd");
            S["w0"].text = main::menu::MUtility::GetFormatString("@synth", "parts:w0");
            S["w1"].text = main::menu::MUtility::GetFormatString("@synth", "parts:w1");
            S["wd"].text = main::menu::MUtility::GetFormatString("@synth", "parts:wd");
            i = 0;
            while (i < 16) {
                n = i.toString();
                t = main::menu::MUtility::GetFormatString("@synth", "parts:" + n);
                S["line" + n].text = t;
                S["line" + n].adjustScale();
                S["tick" + n].visible = t != "";
                i = i + 1;
            }
            if (!S.visible) {
                S.y = 50.0;
                S.actor = main::menu::MMoveActor(S, S.x, 490.0);
                S.actor.ratio = 0.14;
                S.actor.out = 1;
                S.actor.warp();
                S.visible = 1;
            }
            S.actor.out = 0;
            Pane::Parts["state"].text = "open";
            return 2;
        )") };
    std::string now = d;
    if (!InsertText(now, "onCancel", "last_focus|set_car_info|ColScroll", 0, { { "context", 0 } }, R"(
            if (Pane::Parts["state"].text == "open") {
                main::sound.play("cancel");
                Pane::Parts["state"].text = "";
                Pane::PartsSheet.actor.out = 1;
                return 2;
            })") ||
        !InsertText(now, "set_car_desc", "GetDescriptionID", 0, { { "context", 0 } }, R"(
            Pane::Parts["state"].text = "";
            Pane::PartsSheet.visible = 0;
            if (current_type == "used") { BuyCarRoot.setFocus(Pane::Buy); })") ||
        !InsertText(now, "onActivate", "getUsedPrice|BuyCarDialog", 0, { { "context", 0 } }, R"(
            Pane::Parts["state"].text = "";
            Pane::PartsSheet.visible = 0;)") ||
        !AddFunctions(now, { "GTmodeProject", "BuyCarRoot", "Pane", "Parts" }, button, true, { "GTmodeProject", "BuyCarRoot", "Pane", "Buy" }))
        return false;
    d.swap(now);
    return true;
}

// GT Auto paints your car: a fifth thing to choose on its page opens the wing shop's page with a row of the car's own
// paints in the wings' place, as the showrooms show them. The paints are those the car was sold in.
const char kWingPack[] = "projects/gtmode/US/WingShopRoot.gpb", kAutoPack[] = "projects/gtmode/US/GTAutoRoot.gpb";
const char* const kChips[] = { "image/arcade/car/chip_metalic.png", "image/arcade/car/chip_solid.png" };
bool g_chips = false; // both pages have the pictures of the paints

bool PaintLayout(std::string& t)
{
    const std::string images = "image_path0 string {\"" + std::string(kChips[0]) + "\"}\nimage_path1 string {\"" + kChips[1] + "\"}\n";
    const auto chip = [&](const char* name, const char* box, const std::string& more = {}) { return Node("ColorChipFace", Box(name, box, images + more)); };
    const std::string label = "scale vector {1 1.1}\nrotate digit {-5}\nskew vector {-10 0}\ntext_color RGBA {0 0 0 255}\nfont string {\"hc_20\"}\nscale_x digit {0.95}\nscale_y digit {0.9}\n"
                              "shadow digit {2}\nshadow_color RGBA {0 0 0 76}\ntext string {\"Paint Shop\"}\n";
    const std::string button = Node("Composite", Box("Paint", "540 210 72 110", "can_focus digit {1}\ntooltip digit {1}\nhas_script digit {1}\ncursor_align digit {2}\n"
        "tooltip_key string {\"Paint Shop: Have your car painted in another of its own colors.\"}\n" +
        Children({ Node("Composite", Box("bg", "-6 8 72 60", "scale vector {1.6 1.6}\n" + Children({ chip("c0", "6 8 12 42"), chip("c1", "22 4 12 42"), chip("c2", "38 0 12 42"), chip("c3", "54 -4 12 42") }))),
            Node("TextFace", Box("label", "6 92 60 20", label)) })));
    const std::string row = Node("ScrollBox", Box("Paint", "36 336 572 50", "visible digit {0}\n" +
        Children({ Node("SelectBox", Box("SelectBox", "0 0 572 50", "has_script digit {1}\nspacing digit {8}\n")) })));
    const std::string item = Node("Composite", Box("ColItem", "0 32 12 42", Children({ Node("ColorFace", "name string {\"shadow\"}\ncolor [1] {\nRGBA {0 0 0 128}\n}\n"), chip("chip", "-2 -4 12 42") })));
    const std::string title = Node("TextFace", Box("paint", "0 0 230 42", "visible digit {0}\ntext_color RGBA {255 255 255 255}\nfont string {\"hc_20\"}\nscale_x digit {1.5}\nscale_y digit {1.5}\n"
        "skew vector {-10 0}\nshadow digit {2}\nshadow_color RGBA {0 0 0 152}\ntext string {\"Paint Shop\"}\n"));
    std::string now = t;
    if (!g_chips || !AddChild(now, { "GTAutoRoot" }, button) || !AddChild(now, { "WingShopRoot", "Title" }, title) || !AddChild(now, { "WingShopRoot", "hidden" }, item) ||
        !AddChild(now, { "WingShopRoot" }, row))
        return false;
    t.swap(now);
    return true;
}
bool PaintShop(std::string& d)
{
    if (!g_chips)
        return false;
    const Lines page{
        FunctionText("vspecPaintShow", { "context" }, R"(
            i = Paint::SelectBox.index;
            CarFace.setColorIndex(i);
            paint = main::game.garage.riding_car.getColorName(i);
            if (paint == "-") { paint = ""; }
            Name.text = paint;
        )"),
        FunctionText("vspecPaintOpen", { "context" }, R"(
            hidden.visible = 0;
            enterPage(context, WingShopRoot, "GT Auto", 1);
            WingShopRoot["Common"]["ToolTip"]["tip"].remove();
            ScrollBox.visible = 0;
            Title::bg.visible = 0;
            Title::paint.visible = 1;
            car = main::game.garage.riding_car;
            CarFace.car_garage = car;
            CarFace.action_type = "normal";
            CarFace.quality_level = 1;
            CarFace.syncLoading();
            CarFace.car_model.motion = 1;
            CarFace.loadModelOptionMotion("image/gtmode/gtauto/wingShop_camera.mot");
            CarFace.car_model.tx = 0.0;
            CarFace.car_model.tz = 0.0;
            CarFace.car_model.ry = 0.0;
            CarFace.car_model.warp();
            Price.text = main::menu::MUtility::GetMoneyString(5000);
            i = 0;
            count = car.getColorNum();
            while (i < count) {
                item = hidden::ColItem.doCopy();
                item["chip"].setData(car, i);
                Paint::SelectBox.appendChild(context, item);
                i = i + 1;
            }
            i = car.getColorIndex();
            if (i >= count) { i = 0; }
            Paint::SelectBox.index = i;
            Paint::SelectBox.callFocus(WingShopRoot);
            vspecPaintShow(context);
        )"),
        FunctionText("vspecPaintBuy", { "context" }, R"(
            i = Paint::SelectBox.index;
            car = main::game.garage.riding_car;
            if (i == car.getColorIndex()) {
                main::sound.play("disable");
                openConfirmDialog(context, 2, "Your car is already this color.");
                return 2;
            }
            if (!sureEnoughMoney(context, 5000)) { return 2; }
            main::sound.play("ok");
            question = "Do you wish to have your car painted this color?";
            if (car.getColorIndex() >= car.getColorNum()) {
                question = "Your car has a special color that GT Auto cannot paint.
Do you wish to give it up for this one?";
            }
            if (openConfirmDialog(context, 1, question)) {
                if (main::menu::MUtility::GetFormatString("@paint", i.toString()) == "1") {
                    main::game.incMoney(-5000);
                    refreshMoney(WingShopRoot);
                    openConfirmDialog(context, 0, "Your car has been painted.");
                }
                start_page(context, GTAutoRoot);
            }
            return 2;
        )") };
    const Lines list{
        FunctionText("onValueChanged", { "context", "index" }, "vspecPaintShow(context);"),
        FunctionText("onActivate", { "context", "event" }, "return vspecPaintBuy(context);"),
        FunctionText("onCancel", { "context", "event", "item" }, R"(
            main::sound.play("cancel");
            start_page(context, GTAutoRoot);
            return 2;
        )") };
    const Lines button{
        FunctionText("onActivate", { "context" }, R"(
            if (!sureNoSuspended(context, 0)) { return 2; }
            if (!main::game.garage.hasRidingCar()) {
                main::sound.play("disable");
                openConfirmDialog(context, 2, "You have no car to paint.");
                return 2;
            }
            car = main::game.garage.riding_car;
            if (car.getColorNum() < 2) {
                main::sound.play("disable");
                openConfirmDialog(context, 2, "This car only comes in one color.");
                return 2;
            }
            main::sound.play("ok");
            WingShopRoot::Paint.visible = 1;
            start_page(context, WingShopRoot);
            return 2;
        )") };
    std::string now = d;
    if (!InsertText(now, "onInitialize", "WingShopTitle", 0, { { "context", 0 } }, "if (Paint.visible) { vspecPaintOpen(context); return; }") ||
        !InsertText(now, "onFinalize", "last_tried_wing", 0, { { "context", 0 } }, R"(
            if (Paint.visible) {
                Paint::SelectBox.clearChildren(context);
                Paint.visible = 0;
                Title::paint.visible = 0;
                Title::bg.visible = 1;
                ScrollBox.visible = 1;
            }
        )") ||
        !InsertText(now, "onInitialize", "image/gtmode/gtauto/gtauto_entrance_cam.mot", 0, { { "context", 0 } }, R"(
            if (main::game.garage.hasRidingCar()) {
                vspecCar = main::game.garage.riding_car;
                Paint::bg::c0.setData(vspecCar, 0);
                Paint::bg::c1.setData(vspecCar, 1);
                Paint::bg::c2.setData(vspecCar, 2);
                Paint::bg::c3.setData(vspecCar, 3);
            }
        )") ||
        !AddFunctions(now, { "GTmodeProject", "WingShopRoot" }, page, false) ||
        !AddFunctions(now, { "GTmodeProject", "WingShopRoot", "Paint", "SelectBox" }, list, true, { "GTmodeProject", "WingShopRoot", "ScrollBox", "SelectBox" }) ||
        !AddFunctions(now, { "GTmodeProject", "GTAutoRoot", "Paint" }, button, true, { "GTmodeProject", "WheelPopup" }))
        return false;
    d.swap(now);
    return true;
}

// GT Auto's Full Restoration: the car as it left the factory, for a quarter of its price (gt4_vspec_restore). Its picture is
// the tuning shops' Rigidity Refresher
const char kRestoreImage[] = "image/gtmode/tuneshop/parts/STIFFNESS_REFRESH.png", kTunePack[] = "projects/gtmode/US/TuningApplyRoot.gpb";
bool g_restoreImage = false;
bool RestoreLayout(std::string& t)
{
    const std::string label = "scale vector {1 1.1}\nrotate digit {-5}\nskew vector {-10 0}\ntext_color RGBA {0 0 0 255}\nfont string {\"hc_20\"}\nscale_x digit {0.95}\nscale_y digit {0.9}\n"
                              "shadow digit {2}\nshadow_color RGBA {0 0 0 76}\ntext string {\"Restoration\"}\n";
    Lines parts{ Node("TextFace", Box("label", "6 92 60 20", label)) };
    if (g_restoreImage)
        parts.insert(parts.begin(), Node("ImageFace", Box("bg", "-9 0 90 90", "image_path string {\"" + std::string(kRestoreImage) + "\"}\n")));
    return AddChild(t, { "GTAutoRoot" }, Node("Composite", Box("Restore", "540 74 72 110", "can_focus digit {1}\ntooltip digit {1}\nhas_script digit {1}\ncursor_align digit {2}\n"
        "tooltip_key string {\"Full Restoration: The engine, the oil and the body as new, and no miles on the clock.\"}\n" + Children(parts))));
}
bool Restore(std::string& d)
{
    const Lines button{
        FunctionText("onActivate", { "context" }, R"(
            if (!sureNoSuspended(context, 0)) { return 2; }
            if (!main::game.garage.hasRidingCar()) {
                main::sound.play("disable");
                openConfirmDialog(context, 2, "You have no car to restore.");
                return 2;
            }
            price = main::menu::MUtility::GetFormatString("@restore", "price").toInt();
            if (price == 0) {
                main::sound.play("disable");
                openConfirmDialog(context, 2, "Your car is as good as new.");
                return 2;
            }
            main::sound.play("ok");
            if (openConfirmDialog(context, 1, "Full Restoration: the engine, the oil and the body as new,
and no miles on the clock.
It costs Cr. " + main::menu::MUtility::GetMoneyString(price) + ". Do you wish to have it done?")) {
                if (sureEnoughMoney(context, price)) {
                    if (main::menu::MUtility::GetFormatString("@restore", "do") == "1") {
                        main::game.incMoney(-price);
                        refreshMoney(GTAutoRoot);
                        openConfirmDialog(context, 0, "Your car has been restored.");
                    }
                }
            }
            return 2;
        )") };
    return AddFunctions(d, { "GTmodeProject", "GTAutoRoot", "Restore" }, button, true, { "GTmodeProject", "WheelPopup" });
}

// An event that does not take your car asks whether to go to the garage for another, and the event's page is back once you are
// in one, or leave the garage. The garage then has only the cars the event takes: each is loaded from the save, as its tuned
// parts are only there, and goes through the game's own rules (an event you have won has no rules but the tires, WonAnyCar). Event, which is never to be seen, says in visible that the garage is open for that.
bool EventGarageLayout(std::string& t)
{
    return AddChild(t, { "GarageRoot" }, Node("Composite", Box("Event", "0 0 1 1", "visible digit {0}\n"))) &&
        AddChild(t, { "GarageRoot" }, Node("Composite", Box("Champ", "0 0 1 1", "visible digit {0}\n"))) && // (the same, from the Championship Builder)
        AddChild(t, { "GarageRoot" }, Node("Composite", Box("Synth", "0 0 1 1", "visible digit {0}\n"))); // (and from the Event Synthesizer)
}
// A Garage button on an event's info window, between Cancel and OK, as Spec II has: the garage with only the cars the event
// takes (EventGarage's way), to change car whether or not the one you are in fits
bool EventInfoGarageLayout(std::string& t)
{
    const size_t dialog = t.find("name string {\"EventInfoDialog\"}");
    const size_t buttons = dialog == std::string::npos ? dialog : t.find("name string {\"Buttons\"}", dialog);
    const size_t cancel = buttons == std::string::npos ? buttons : t.find("geometry rectangle {102 4 120 32}", buttons);
    const size_t ok = cancel == std::string::npos ? cancel : t.find("geometry rectangle {222 4 120 32}", cancel);
    if (ok == std::string::npos || ok - buttons > 4000)
        return false;
    t.replace(ok, 33, "geometry rectangle {288 4 120 32}");
    t.replace(cancel, 33, "geometry rectangle {36 4 120 32}");
    const size_t from = t.rfind("Composite {", cancel), to = t.find("name string {\"OK\"}", cancel);
    std::string garage = t.substr(from, t.rfind("Composite {", to) - from);
    for (const auto& [a, b] : { std::pair<std::string, std::string>{ "name string {\"Cancel\"}", "name string {\"Garage\"}" },
             { "geometry rectangle {36 4 120 32}", "geometry rectangle {162 4 120 32}" }, { "key string {\"cancel\"}", "text string {\"Garage\"}" } })
    {
        const size_t at = garage.find(a);
        if (at == std::string::npos)
            return false;
        garage.replace(at, a.size(), b);
    }
    const size_t end = garage.find_last_not_of(" \t\r\n");
    garage.resize(end + 1); // (ends at its closing brace)
    return AddChild(t, { "EventInfoDialog", "Buttons" }, garage + "\n");
}
bool EventInfoGarage(std::string& d)
{
    const Lines button{ FunctionText("onActivate", { "context" }, R"(
            if (sureNoSuspended(context, 0)) {
                manager = checkGameData(context, 0, nil);
                if (manager != nil) {
                    main::sound.play("ok");
                    main::menu::MUtility::GetFormatString("@eligible", "start");
                    code = extractSubRaceCode(EventInfoDialog::event.race_code);
                    won = 1;
                    i = 0;
                    while (i < code.size) {
                        if (main::game.race_record.getUnit(code[i]).result != "1") { won = 0; }
                        i = i + 1;
                    }
                    cars = main::game.garage.pickup("all", "all", "all");
                    i = 0;
                    while (i < cars.size) {
                        car = cars[i];
                        if (main::game.garage.popGarageCar(car.getGarageIndex(), car, manager) == "OK") {
                            rules = getViolatedRegulatoin(car, code[0]);
                            fits = 1;
                            if (rules.violated != nil) {
                                if (rules.violated) { fits = 0; }
                            }
                            if (won) { fits = rules.tiretype == nil; }
                            if (fits) { main::menu::MUtility::GetFormatString("@eligible", car.getGarageIndex().toString()); }
                        }
                        i = i + 1;
                    }
                    if (main::menu::MUtility::GetFormatString("@eligible", "show") == "0") {
                        main::menu::MUtility::GetFormatString("@eligible", "off");
                        openConfirmDialog(context, 2, "None of the cars in your garage can enter this event.");
                    } else {
                        GarageRoot::Event.visible = 1;
                        EventInfoDialog::result = 0;
                        close(context);
                    }
                }
            }
            return 2;
        )") };
    return AddFunctions(d, { "GTmodeProject", "EventInfoDialog", "Pane", "Buttons", "Garage" }, button, true,
        { "GTmodeProject", "EventInfoDialog", "Pane", "Buttons", "OK" });
}
bool EventGarage(std::string& d)
{
    std::string now = d;
    Function hall, view;
    if (!Find(now, "onActivate", "you cannot play GTW", hall))
        return false;
    const size_t answered = After(now, hall, kVariablePush, Word(1) + Text("result") + Word(18), kPop); // result = EventInfoDialog::open(context, event_info);
    if (!InsertText(now, "onActivate", "you cannot play GTW", answered, { { "context", 0 } }, R"(
            if (GarageRoot::Event.visible) {
                context.cursor_visible = 1;
                GarageRoot::resetCondition();
                GarageRoot::open(context);
                return 2;
            }
        )") || !Find(now, "onActivate", "cancel change car", view))
        return false;
    const size_t riding = After(now, view, kVariablePush, Word(2) + Text("refreshRideCar"), kPop); // refreshRideCar(CarViewRoot, context);
    if (!InsertText(now, "onActivate", "cancel change car", riding, { { "context", 0 } }, R"(
            if (GarageRoot::Event.visible) {
                GarageRoot::Event.visible = 0;
                main::menu::MUtility::GetFormatString("@eligible", "off");
                start_page(context, EventHallRoot);
                return 2;
            }
            if (GarageRoot::Champ.visible) {
                GarageRoot::Champ.visible = 0;
                main::menu::MUtility::GetFormatString("@eligible", "off");
                start_page(context, ChampMenu);
                return 2;
            }
            if (GarageRoot::Synth.visible) {
                GarageRoot::Synth.visible = 0;
                start_page(context, SynthMenu);
                return 2;
            }
        )") ||
        !InsertText(now, "onActivate", "regulation violated", 0, { { "context", 0 } }, R"(
            if (violated) {
                main::sound.play("disable");
                if (openConfirmDialog(context, 1, context.translate(EventInfoDialog, "regulation violated") + "
Do you wish to get another car from your garage?")) {
                    if (sureNoSuspended(context, 0)) {
                        manager = checkGameData(context, 0, nil);
                        if (manager != nil) {
                            main::menu::MUtility::GetFormatString("@eligible", "start");
                            code = extractSubRaceCode(event.race_code);
                            won = 1;
                            i = 0;
                            while (i < code.size) {
                                if (main::game.race_record.getUnit(code[i]).result != "1") { won = 0; }
                                i = i + 1;
                            }
                            cars = main::game.garage.pickup("all", "all", "all");
                            i = 0;
                            while (i < cars.size) {
                                car = cars[i];
                                if (main::game.garage.popGarageCar(car.getGarageIndex(), car, manager) == "OK") {
                                    rules = getViolatedRegulatoin(car, code[0]);
                                    fits = 1;
                                    if (rules.violated != nil) {
                                        if (rules.violated) { fits = 0; }
                                    }
                                    if (won) { fits = rules.tiretype == nil; }
                                    if (fits) { main::menu::MUtility::GetFormatString("@eligible", car.getGarageIndex().toString()); }
                                }
                                i = i + 1;
                            }
                            if (main::menu::MUtility::GetFormatString("@eligible", "show") == "0") {
                                openConfirmDialog(context, 2, "None of the cars in your garage can enter this event.");
                            } else {
                                GarageRoot::Event.visible = 1;
                                EventInfoDialog::result = 0;
                                close(context);
                            }
                        }
                    }
                }
                return 2;
            }
        )") ||
        !InsertText(now, "onCancel", "trade_game_", 0, { { "context", 0 } }, R"(
            if (Event.visible) {
                Event.visible = 0;
                main::menu::MUtility::GetFormatString("@eligible", "off");
                main::sound.play("cancel");
                start_page(context, EventHallRoot);
                return 2;
            }
            if (Champ.visible) {
                Champ.visible = 0;
                main::menu::MUtility::GetFormatString("@eligible", "off");
                main::sound.play("cancel");
                start_page(context, ChampMenu);
                return 2;
            }
            if (Synth.visible) {
                Synth.visible = 0;
                main::sound.play("cancel");
                start_page(context, SynthMenu);
                return 2;
            }
        )") ||
        !InsertText(now, "onInitialize", "HomeTitleFormat", 0, { { "context", 0 } }, R"(GarageRoot::Event.visible = 0; GarageRoot::Champ.visible = 0; GarageRoot::Synth.visible = 0; main::menu::MUtility::GetFormatString("@eligible", "off");)"))
        return false;
    d.swap(now);
    return true;
}

// This week's sales (gt4_vspec_sale_price): Home has the three makers, the showroom a car's usual price after the new one, and
// a town says so under its makers' names
bool SalesLayout(std::string& t)
{
    return AddChild(t, { "HomeRoot", "Car" }, Node("TextFace", Box("Sale", "32 232 352 20", "text_color RGBA {255 220 120 255}\nfont string {\"hm_16\"}\nscale_x digit {0.8}\nscale_y digit {0.8}\nshadow digit {1}\n")));
}
bool Sales(std::string& d)
{
    std::string now = d;
    Function car, maker;
    if (!Find(now, "set_car", "NotForSell", car))
        return false;
    const std::string price = Path({ "Info", "Price" }, 0);
    const size_t priced = After(now, car, kVariablePush, price.substr(0, price.size() - 4), kPop); // Info::Price.text = "Cr. " + ...GetMoneyString(price);
    if (!InsertText(now, "set_car", "NotForSell", priced, {}, R"(
            Info::Price.scale_x = 1.3;
            sale = main::menu::MUtility::GetFormatString("@sale", current_car);
            if (main::menu::MCarData::NotForSell(current_car)) { sale = ""; }
            if (sale != "") {
                Info::Price.text = Info::Price.text + sale;
                Info::Price.adjustScale();
            }
        )") ||
        !InsertText(now, "onInitialize", "HomeTitleFormat", 0, {}, R"(Car::Sale.text = "Sale this week: " + main::menu::MUtility::GetFormatString("@sale", "");)") ||
        !Find(now, "onFocusEnter", "TunerDoc", maker))
        return false;
    const size_t told = After(now, maker, kStringConst, Text("TunerDoc"), kPop);
    if (!InsertText(now, "onFocusEnter", "TunerDoc", told, { { "context", 0 }, { "event", 1 } }, R"(
            if (main::menu::MUtility::GetFormatString("@sale", event.widget["dealer"]) != "") {
                NationRoot["Common"]["ToolTip"]["tip"].value = "Sale this week: one fifth off every car!  " + context.translate(NationRoot, "TunerDoc", event.widget["dealer"]);
            }
        )"))
        return false;
    d.swap(now);
    return true;
}

// The Wheel Shop has car makers' and tuners' wheels too. The game sells those only as used wheels, a few a day, and some not at
// all. A button on its first page opens the shop with a row of the makers' logos, starting at your car's maker; choosing one
// shows its wheels, bought as any other. A wheel is named after the car that comes on it, among the used ones as well.
// current_wheel_maker tells the page what it shows: "makers", "makerwheels" or what the game puts there.
bool WheelLayout(std::string& t)
{
    const std::string back = "color [1] {\nRGBA {0 0 0 128}\n}\n";
    const auto strip = [&](const char* name, const char* box, const char* words, const std::string& more) {
        return Node("Composite", Box(name, box, "can_focus digit {1}\ntooltip digit {1}\ncursor_align digit {0}\n" + more +
            Children({ Node("ColorFace", Box("sw", "0 0 273 28", back)),
                Node("TextFace", Box("label", "0 4 273 24", "text_color RGBA {200 200 200 255}\nfont string {\"hb_24\"}\nshadow digit {2}\nshadow_color RGBA {0 0 0 153}\ntext string {\"" + std::string(words) + "\"}\n")) })));
    };
    const std::string tile = Node("Composite", Box("MakerItem", "0 0 138 96", "has_script digit {1}\n" + Children({ Node("ImageFace", Box("title", "5 6 128 84")) })));
    std::string now = t;
    if (!AddChild(now, { "WheelMakerRoot", "Pane" }, strip("makers", "287 198 273 24", "Maker Wheels", "tooltip_key string {\"Maker Wheels: Wheels from car makers and tuners, each named after the car it comes from.\"}\n")) ||
        !AddChild(now, { "WheelShopRoot", "hidden" }, tile))
        return false;
    // the game's own strip, Used Wheels, gives up its right half
    const size_t page = now.find("name string {\"WheelMakerRoot\"}"), used = now.find("name string {\"used\"}", page), end = now.find("name string {\"used_header\"}", used);
    if (page == std::string::npos || used == std::string::npos || end == std::string::npos)
        return false;
    for (const auto& [from, to] : { std::pair<const char*, const char*>{ "{19 198 541 24}", "{19 198 254 24}" }, { "{-19 0 560 28}", "{-19 0 273 28}" }, { "{15 4 528 24}", "{15 4 236 24}" } })
    {
        const size_t at = now.find(from, used);
        if (at == std::string::npos || at > end)
            return false;
        now.replace(at, strlen(from), to);
    }
    t.swap(now);
    return true;
}
bool WheelShop(std::string& d)
{
    const Lines page{
        FunctionText("vspecWheelMakers", { "context" }, R"(
            WheelShopRoot::current_wheel_maker = "makers";
            Logo.visible = 0;
            ScrollBox::SelectBox.clearChildren(context);
            last = WheelShopRoot::current_list;
            yours = main::menu::MCarData::GetTuner(current_car.getCarLabel());
            at = 0;
            i = 0;
            logo = main::menu::MUtility::GetFormatString("@wheellogo", "0");
            while (logo != "") {
                item = hidden::MakerItem.doCopy();
                picture = item["title"];
                picture.from_disk = 1;
                picture.cache = 0;
                picture.image_path = "piece/tuner_logo2/" + logo + ".img";
                ScrollBox::SelectBox.appendChild(context, item);
                item.defineStatic("maker", i);
                if (last == nil) {
                    if (logo == yours) { at = i; }
                }
                i = i + 1;
                logo = main::menu::MUtility::GetFormatString("@wheellogo", i.toString());
            }
            if (last != nil) { at = last; }
            ScrollBox::SelectBox.index = at;
            ScrollBox::SelectBox.callFocus(WheelShopRoot);
        )"),
        FunctionText("vspecWheelList", { "context", "maker" }, R"(
            WheelShopRoot::current_wheel_maker = "makerwheels";
            WheelShopRoot::current_list = maker;
            ScrollBox::SelectBox.clearChildren(context);
            list = main::menu::MUtility::GetFormatString("@wheels", maker.toString());
            at = 0;
            wheel = list.substr(0, 8);
            while (wheel != "--------") {
                item = hidden::Item.doCopy();
                picture = item["bg"];
                picture.from_disk = 1;
                picture.cache = 0;
                picture.image_path = "piece/wheel_mini/" + wheel + ".img";
                ScrollBox::SelectBox.appendChild(context, item);
                item.defineStatic("wheel", wheel);
                at = at + 8;
                wheel = list.substr(at, 8);
            }
            ScrollBox::SelectBox.index = 0;
            ScrollBox::SelectBox.callFocus(WheelShopRoot);
        )"),
        FunctionText("vspecWheelOpen", { "context" }, R"(
            hidden.visible = 0;
            enterPage(context, WheelShopRoot, "WheelShopTitle");
            WheelShopRoot["Common"]["ToolTip"]["tip"].remove();
            WheelShopRoot["Common"]["ToolTip"]["tip"].value = context.translate(WingShopRoot, "how to try this on");
            UsedLabel.visible = 0;
            car = main::game.garage.riding_car;
            WheelShopRoot::current_car = car;
            WheelShopRoot::current_list = nil;
            car.setupPartsBuffer();
            Price.text = main::menu::MUtility::GetMoneyString(500);
            CarFace.car_garage = car;
            CarFace.action_type = "normal";
            CarFace.quality_level = 1;
            CarFace.syncLoading();
            CarFace.car_model.motion = 2;
            CarFace.loadModelOptionMotion("image/gtmode/gtauto/wheelShop_camera.mot");
            CarFace.car_model.tx = 0.0;
            CarFace.car_model.tz = car.getLength().toFloat() / 1000.0 * 0.5 - 1.5;
            CarFace.car_model.ry = 0.0;
            CarFace.car_model.warp();
            vspecWheelMakers(context);
        )") };
    const Lines tile{ FunctionText("onFocusEnter", { "context", "event" }, R"(
            Name.text = main::menu::MUtility::GetFormatString("@wheelmaker", event.widget["maker"].toString());
            return 2;
        )") };
    std::string now = d;
    if (!InsertText(now, "onInitialize", "WheelShopTitle", 0, { { "context", 0 } }, R"(if (current_wheel_maker == "makers") { vspecWheelOpen(context); return; })") ||
        !InsertText(now, "onActivate", "You have this wheel", 0, { { "context", 0 }, { "event", 1 } }, R"(
            if (current_wheel_maker == "makers") {
                main::sound.play("ok");
                vspecWheelList(context, event.widget["maker"]);
                return 2;
            }
        )") ||
        !InsertText(now, "getWheelName", "WheelName", 0, { { "context", 0 }, { "name", 1 } }, R"(
            vspecCar = main::menu::MUtility::GetFormatString("@wheelcar", name);
            if (vspecCar != "") { return main::menu::MCarData::GetCarName(vspecCar); }
            vspecCar = main::menu::MUtility::GetFormatString("@wheelname", name);
            if (vspecCar != "") { return vspecCar; }
        )") ||
        !AddFunctions(now, { "GTmodeProject", "WheelShopRoot" }, page, false) ||
        !AddFunctions(now, { "GTmodeProject", "WheelShopRoot", "hidden", "MakerItem" }, tile, true, { "GTmodeProject", "WheelShopRoot", "hidden", "Item" }))
        return false;
    if (!InsertText(now, "onCancel", "WheelMakerRoot", 0, { { "context", 0 } }, R"(
            if (current_wheel_maker == "makerwheels") {
                main::sound.play("cancel");
                vspecWheelMakers(context);
                return 2;
            }
        )"))
        return false;
    d.swap(now);
    return true;
}

// Select opens a menu of places to go on GT Mode's pages, over the page you are on (a page of ours, QuickMenu, in the look of
// the Wheel Shop's strips). Each row does what the game's own button for the place does, after the questions that one asks
// first. The pages keep where you came from in a list (menuPush), which is emptied on the way out.
constexpr uint32_t kSelect = 0xFF63;
const std::pair<const char*, const char*> kQuick[] = { { "Map", "World Map" }, { "Home", "Home" }, { "Garage", "Garage" }, { "Setting", "Car Settings" }, { "Auto", "GT Auto" },
    { "Dealer", "Dealer" }, { "Tuner", "Tuner Village" }, { "UsedUS", "Used Car Showroom I" }, { "UsedEU", "Used Car Showroom II" }, { "UsedJP", "Historic Showroom" },
    { "License", "License Center" }, { "Option", "Options" } };
std::string QuickKey(const char* page) // the first lines of a page's onKeyPress
{
    return "if (event.keysym == " + std::to_string(kSelect) + ") { main::sound.play(\"ok\"); context.pushPage(QuickMenu); return " + page + "; }";
}
bool AddPage(std::string& t, const std::string& page);
// Our pages are drawn in the look of the game's own settings popup (GT Mode's SettingPopup), with its pictures: the page art of
// QuickMenu and SynthMenu is SettingPopup.gpb (mUpdateContextPS2__virtual_53.cpp). A title bar, grey rows, framed buttons
// that light when chosen, and the OK button's strip.
std::string PopupFrame(const char* name, const std::string& rect, bool lit, bool slide)
{
    const std::string o = lit ? "_o" : "";
    return Node("FrameImageFace", Box(name, rect, std::string(lit ? "visible_condition digit {2}\n" : "") + "visible_compare digit {2}\n"
        "image_path string {\"image/arcade/common/popup_item_button2" + o + ".png\"}\n"
        "t_image_path string {\"image/DesignWork/txtarea_3.png\"}\nb_image_path string {\"image/DesignWork/txtarea_4.png\"}\n"
        "tl_image_path string {\"image/DesignWork/txtarea_1.png\"}\nbl_image_path string {\"image/DesignWork/txtarea_2.png\"}\n" +
        (slide ? std::string("tr_image_path string {\"image/DesignWork/popup_slide") + (lit ? "_o_1" : "1") + ".png\"}\nbr_image_path string {\"image/DesignWork/popup_slide" + (lit ? "_o2" : "2") + ".png\"}\n"
               : std::string("tr_image_path string {\"image/DesignWork/txtarea_1.png\"}\nbr_image_path string {\"image/DesignWork/txtarea_2.png\"}\n")) +
        "frame_width digit {21}\nframe_height digit {12}\n"));
}
constexpr int kDropWidth = 217, kWideList = 300; // a drop-down's button, and the Course list (long names)
// a drop-down: the Arcade settings popup's OptionMenu (its list is filled by the page's script)
std::string PopupDropDown(const char* name, int x, int y, int w, int list)
{
    const std::string W = std::to_string(w), L = std::to_string(list);
    const auto frame = [&](const char* n, const char* cond, const char* image, const char* tr, const char* br, const char* colour) {
        return Node("FrameImageFace", Box(n, "0 0 " + W + " 24", std::string(cond) + colour + "image_path string {\"image/arcade/common/" + image + ".png\"}\n"
            "t_image_path string {\"image/DesignWork/txtarea_3.png\"}\nb_image_path string {\"image/DesignWork/txtarea_4.png\"}\n"
            "tl_image_path string {\"image/DesignWork/txtarea_1.png\"}\ntr_image_path string {\"image/DesignWork/" + tr + ".png\"}\n"
            "bl_image_path string {\"image/DesignWork/txtarea_2.png\"}\nbr_image_path string {\"image/DesignWork/" + br + ".png\"}\nframe_width digit {21}\nframe_height digit {12}\n"));
    };
    return Node("OptionMenu", Box(name, std::to_string(x) + " " + std::to_string(y) + " " + W + " 24", "has_script digit {1}\ncursor_align digit {3}\n" + Children({
        frame("bg", "visible_compare digit {10}\n", "popup_item_button", "popup_pulldown1", "popup_pulldown2", ""),
        frame("bga", "visible_condition digit {2}\nvisible_compare digit {10}\n", "popup_item_button_o", "popup_pulldown_o1", "popup_pulldown_o2", ""),
        frame("bgi", "visible_condition digit {8}\nvisible_compare digit {8}\n", "popup_item_button", "popup_pulldown1", "popup_pulldown2", "color [1] {\nRGBA {141 141 148 255}\n}\n"),
        Node("Composite", Box("popup", "0 0 " + L + " 24", Children({ Node("ColorFace", Box("shadow", "2.41 2 " + L + " 24", "color [1] {\nRGBA {0 0 0 120}\n}\n")),
            Node("VBox", Box("vbox", "0 0 " + L + " 24", "clip digit {0}\n" + Children({ Node("ColorFace", Box("bg", "-2.41 0 " + std::to_string(list + 2.41) + " 24", "color [1] {\nRGBA {191 191 191 210}\n}\n")) }))) }))) })));
}
std::string PopupText(const char* name, const std::string& rect, const char* align, const std::string& text = {})
{
    return Node("TextFace", Box(name, rect, "text_color RGBA {0 0 0 255}\nfont string {\"hm_16\"}\nalign digit {" + std::string(align) + "}\n" +
        (text.empty() ? "" : "text string {\"" + text + "\"}\n")));
}
std::string PopupGrey(const char* name, const std::string& rect)
{
    return Node("ColorFace", Box(name, rect, "color [1] {\nRGBA {141 141 148 179}\n}\n"));
}
std::string PopupSpacer(const char* name, int y, int w = 336)
{
    return Node("ColorFace", Box(name, "0 " + std::to_string(y) + " " + std::to_string(w) + " 4", "color [1] {\nRGBA {154 154 161 183}\n}\n"));
}
// the page: its shade, title bar and the rows, then the OK strip (ok: the button's name and words, or none)
std::string PopupPage(const char* page_, int x, int y, const std::string& title, Lines rows, int h, const char* ok = nullptr, const char* okWords = nullptr, bool items = false,
    int w = 336, int mid = 0)
{
    const int height = h + (ok ? 38 : 4);
    const std::string W = std::to_string(w);
    Lines in{ Node("ImageFace", Box("shade", "2 2 " + std::to_string(w + 2) + " " + std::to_string(height + 2), "image_path string {\"image/arcade/common/drivingop_shade.png\"}\n")),
        Node("ImageFace", Box("titlebg", "0 0 " + W + " 20", "image_path string {\"image/arcade/common/drivingop_head.png\"}\n")),
        Node("TextFace", Box("title", "0 0 " + W + " 20", "text_color RGBA {122 122 128 255}\nfont string {\"hm_16\"}\nscale_x digit {0.875}\nscale_y digit {0.875}\ntext string {\"" + title + "\"}\n")),
        PopupSpacer("spacer1", 20, w) };
    for (std::string& r : rows)
        in.push_back(std::move(r));
    in.push_back(PopupSpacer("spacer2", h, w));
    if (ok)
        in.push_back(Node("ImageFace", Box("okbg", "0 " + std::to_string(h + 4) + " " + W + " 34", "image_path string {\"image/arcade/common/ok_area.png\"}\n"))),
        in.push_back(Node("Composite", Box(ok, std::to_string(w / 2 - 67) + " " + std::to_string(h + 8) + " 134 27", "can_focus digit {1}\n" + Children({
            Node("ImageFace", Box("bg", "3 0 132 27", "visible_compare digit {2}\nimage_path string {\"image/arcade/common/ok_buttonbase.png\"}\n")),
            Node("ImageFace", Box("bga", "3 0 132 27", "visible_condition digit {2}\nvisible_compare digit {2}\nimage_path string {\"image/arcade/common/ok_buttonbase_o.png\"}\n")),
            PopupText("label", "4 4 126 20", "4", okWords) }))));
    Lines page{ Node("Composite", Box("Pane", std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(w + 2) + " " + std::to_string(height), Children(in))) };
    const auto item = [](const char* name, int w) { // the drop-downs' list item, as the Arcade popup's
        const std::string W = std::to_string(w);
        return Node("Composite", Box(name, "0 0 " + W + " 24", Children({
            Node("ColorFace", Box("bgf", "-1 0 " + std::to_string(w + 1) + " 24", "visible_condition digit {2}\nvisible_compare digit {2}\ncolor [1] {\nRGBA {184 132 46 222}\n}\n")),
            Node("ColorFace", Box("bgi", "-1 0 " + std::to_string(w + 1) + " 24", "visible_condition digit {8}\nvisible_compare digit {8}\ncolor [1] {\nRGBA {128 128 128 222}\n}\n")),
            Node("ImageFace", Box("dot", "4 10 4 4", "visible_condition digit {1}\nvisible_compare digit {1}\ncolor [1] {\nRGBA {71 71 80 255}\n}\nimage_path string {\"image/system/dot.png\"}\n")),
            PopupText("label", "10 1 " + std::to_string(w - 11) + " 24", "3") })));
    };
    if (items)
        page.push_back(Node("Composite", Box("hidden", "0 0 640 480", "visible digit {0}\n" +
            Children(mid ? Lines{ item("Item", kDropWidth), item("WideItem", kWideList), item("MidItem", mid) } : Lines{ item("Item", kDropWidth), item("WideItem", kWideList) }))));
    return "RootWindow {\nname string {\"" + std::string(page_) + "\"}\nhas_script digit {1}\n" + Children(page) + "bgm string {\"keep\"}\n}\n";
}
bool QuickLayout(std::string& t)
{
    // two columns of the OK button at its own size (132 x 27), on the popup's grey rows
    Lines rows;
    const int perColumn = int(std::size(kQuick) + 1) / 2, top = 24, step = 32;
    for (int r = 0; r < perColumn; r++)
        rows.push_back(PopupGrey(("row" + std::to_string(r)).c_str(), "0 " + std::to_string(top + r * step) + " 336 " + std::to_string(step)));
    int i = 0;
    for (const auto& [name, words] : kQuick)
    {
        const int x = i < perColumn ? 22 : 182, y = top + (i % perColumn) * step + 3;
        rows.push_back(Node("Composite", Box(name, std::to_string(x) + " " + std::to_string(y) + " 132 27", "can_focus digit {1}\n" + Children({ // (the OK button's pictures)
            Node("ImageFace", Box("bg", "0 0 132 27", "visible_compare digit {2}\nimage_path string {\"image/arcade/common/ok_buttonbase.png\"}\n")),
            Node("ImageFace", Box("bga", "0 0 132 27", "visible_condition digit {2}\nvisible_compare digit {2}\nimage_path string {\"image/arcade/common/ok_buttonbase_o.png\"}\n")),
            Node("TextFace", Box("label", "11 4 110 20", "text_color RGBA {0 0 0 255}\nfont string {\"hm_16\"}\nalign digit {4}\nscale_x digit {0.72}\nscale_y digit {0.85}\ntext string {\"" + std::string(words) + "\"}\n")) }))));
        i++;
    }
    const int y = top + perColumn * step;
    rows.push_back(PopupGrey("version_bg", "0 " + std::to_string(y) + " 336 18"));
    rows.push_back(Node("TextFace", Box("version", "8 " + std::to_string(y + 2) + " 320 14", "text_color RGBA {40 40 44 255}\nfont string {\"hm_16\"}\nscale_x digit {0.75}\nscale_y digit {0.75}\nalign digit {5}\n")));
    return AddPage(t, PopupPage("QuickMenu", 151, 110, "Quick Menu", std::move(rows), y + 18));
}
// a page of ours in the project's list, beside the wheel shop's own small page
bool AddPage(std::string& t, const std::string& page)
{
    const size_t at = t.find("name string {\"WheelPopup\"}"), start = at == std::string::npos ? at : t.rfind("RootWindow {", at), list = start == std::string::npos ? start : t.rfind("children [", start);
    size_t pages = std::string::npos; // the list of pages: the children of the project itself, the first in the file
    if (start != std::string::npos && list != std::string::npos)
        pages = t.find("children [");
    if (pages == std::string::npos)
        return false;
    const size_t count = pages + 10, end = t.find(']', count), first = t.find('{', end);
    const int n = int(strtol(&t[count], nullptr, 10));
    if (first == std::string::npos || first - end > 4 || t.find("RootWindow {", first) > first + 40)
        return false;
    t.insert(start, page);
    t.replace(count, end - count, std::to_string(n + 1));
    return true;
}
bool QuickMenu(std::string& d)
{
    const Lines page{
        FunctionText("onInitialize", { "context" }, R"(
            Pane::version.text = main::menu::MUtility::GetFormatString("@menu", "version");
            car = main::game.garage.riding_car;
            if (car != nil) {
                tuners = car.getTunerList();
                if (tuners.size > 0) {
                    Pane::Dealer::label.text = context.translate(TopRoot, "TunerName", tuners[0]) + " Dealer";
                    Pane::Dealer::label.adjustScale();
                }
            }
            Pane::UsedUS::label.adjustScale();
            Pane::UsedEU::label.adjustScale();
            Pane::UsedJP::label.adjustScale();
            QuickMenu.setFocus(Pane::Home);
        )"),
        FunctionText("onCancel", { "context" }, R"(
            main::sound.play("cancel");
            context.closePage(QuickMenu);
            return 2;
        )"),
        FunctionText("onKeyPress", { "context", "event" }, ("if (event.keysym == " + std::to_string(kSelect) + ") { return onCancel(context); } return 0;").c_str()),
        FunctionText("onFocusEnter", { "context", "event" }, R"(if (event.widget["sw"] != nil) { event.widget["sw"].visible = 1; } return 2;)"),
        FunctionText("onFocusLeave", { "context", "event" }, R"(if (event.widget["sw"] != nil) { event.widget["sw"].visible = 0; } return 2;)"),
        FunctionText("vspecLeave", { "context" }, R"(
            while (main::game.menuRef() != nil) { main::game.menuPop(); }
            main::game.major_menu_widget = "";
            HomeRoot::at_home = 0;
        )"),
        FunctionText("onActivate", { "context", "event" }, R"(
            name = event.widget.name;
            map = TopRoot::ScrollWindow::clip::space;
            if (name == "Map") {
                main::sound.play("ok");
                vspecLeave(context);
                TopRoot["onStart"](context);
                start_page(context, TopRoot);
                return 2;
            }
            if (name == "Home") {
                vspecLeave(context);
                return map["Home"]["onActivate"](context);
            }
            if (name == "Option") {
                vspecLeave(context);
                return HomeRoot::Buttons::Option["onActivate"](context);
            }
            if (!sureNoSuspended(context, 0)) { return 2; }
            if (name == "License") {
                vspecLeave(context);
                return map["License"]["onActivate"](context);
            }
            if (name == "Garage") {
                vspecLeave(context);
                return HomeRoot::Buttons::Garage["onActivate"](context);
            }
            if (name == "Tuner") {
                vspecLeave(context);
                return map["TunerCar"]["onActivate"](context);
            }
            if (name == "UsedUS") {
                vspecLeave(context);
                return map["UsedCarUSA"]["onActivate"](context);
            }
            if (name == "UsedJP") {
                vspecLeave(context);
                return map["UsedCarAsia"]["onActivate"](context);
            }
            if (name == "UsedEU") {
                vspecLeave(context);
                return map["UsedCarEU"]["onActivate"](context);
            }
            if (!sureRiding(context)) { return 2; }
            if (name == "Setting") {
                main::sound.play("return");
                vspecLeave(context);
                main::game.major_menu_project = "gtmode";
                main::game.major_menu_page = HomeRoot.name;
                exit_kick_project(context, "setting");
                start_page(context, nil);
                main::game.race_code = "";
                main::game.course_code = "";
                return 2;
            }
            if (!sureNoStrange(context)) { return 2; }
            if (name == "Auto") {
                vspecLeave(context);
                return map["GTAuto"]["onActivate"](context);
            }
            tuners = main::game.garage.riding_car.getTunerList();
            if (tuners.size == 0) { main::sound.play("disable"); return 2; }
            maker = tuners[0];
            town = NationData[maker];
            if (town == nil) { main::sound.play("disable"); return 2; }
            main::sound.play("ok");
            vspecLeave(context);
            main::game.menuPush(main::menu::MUtility::GetFormatString("@menu", town));
            main::game.menuPush(maker);
            start_page(context, DealerRoot);
            return 2;
        )") };
    std::string now = d;
    // the map, the licence pages and the missions all ask craft() first (a list of keys to press one after another)
    if (!InsertText(now, "craft", "craft_index", 0, { { "context", 0 }, { "event", 1 } }, QuickKey("1").c_str()) ||
        !InsertText(now, "onKeyPress", "setting", 0, { { "context", 0 }, { "event", 1 } }, QuickKey("2").c_str()) ||
        !AddFunctions(now, { "GTmodeProject", "QuickMenu" }, page, true, { "GTmodeProject", "WheelPopup" }))
        return false;
    for (const char* root : { "NationRoot", "DealerRoot", "GTAutoRoot", "UsedCarRoot", "EventHallRoot" })
        if (!AddFunctions(now, { "GTmodeProject", root }, { FunctionText("onKeyPress", { "context", "event" }, (QuickKey("2") + " return 0;").c_str()) }, false))
            return false;
    // the garage's own onKeyPress does nothing, so ours goes after it, at the module's end, and takes its place
    Function all;
    if (!Find(now, "", "GTmodeProject::WingShopRoot", all))
        return false;
    const size_t next = ModuleAt(now, all, { "GTmodeProject", "GarageRoot", "Focus", "Nation", "OptionMenu" });
    static std::string key;
    key = FunctionText("onKeyPress", { "context", "event" }, ("if (trade_game_ == nil) { if (!Event.visible) { " + QuickKey("2") + " } } return 0;").c_str());
    if (next >= all.list.size() || next < 2 || all.list[next - 1].op != kSetState || key.empty() ||
        !Insert(now, all, next - (all.list[next - 2].op == kNop ? 2 : 1), [](uint32_t, uint32_t) { return Lines{ key }; }, 0))
        return false;
    d.swap(now);
    return true;
}

// The Entry action of EventCourseRoot, with the builder as the return page. Each builder
// installs its own copy so either feature can be switched off independently.
std::string SynthEntry()
{
    return FunctionText("vspecEnter", { "context", "race", "page" }, R"(
        if (!sureRiding(context)) { return 2; }
        if (!checkEntryTire(context, race, nil)) { return 2; }
        if (!sureNoGarageFull(context)) { return 2; }
        main::sound.play("next");
        main::game.overwrite_enemy_num = 0;
        main::game.course_code = "";
        main::game.race_code = race;
        main::game.major_menu_project = "gtmode";
        main::game.major_menu_page = page.name;
        while (main::game.menuRef() != nil) { main::game.menuPop(); }
        main::game.menuPush(page.name);
        main::game.saveMenuStack();
        if (isChampionship(race)) {
            exit_menu(context, "championship");
        } else {
            main::menu::MUtility::GetFormatString("@synth", "entered");
            exit_menu(context, "solo_event");
        }
        return 2;
    )");
}

// The driver level card: XP won since it was last shown (races of the Synthesizer's and the builder's, the Auction's deals)
// slides in over the page, its bar fills up, and a level reached says what it gives. Drawn as the Seasons page's cards are
std::string XpCard(int x, int y = 150, const char* digits = "tr_30", double size = 1.25)
{
    namespace m = menu_text;
    const auto round = [](const char* name, int x, int y, int w, int h, const char* colour) {
        return m::Frame(m::Name(name) + m::Rect(x, y, w, h) + m::Color({ colour }), { DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_L1", DW "4R_R1", DW "4R_L2", DW "4R_R2" }, 4, 4);
    };
    const auto text = [](const char* name, int x, int y, int w, int h, int align, const char* colour, double scale, const char* font = "hm_16") {
        return m::Node("TextFace", m::Name(name) + m::Rect(x, y, w, h) + " text_color RGBA {" + colour + " 255}\n font string {\"" + font + "\"}\n align digit {" + std::to_string(align) +
            "}\n scale_x digit {" + std::to_string(scale) + "}\n scale_y digit {" + std::to_string(scale) + "}\n");
    };
    Lines in{ round("shadow", 4, 4, 300, 102, "0 0 0 130"), round("rim", 0, 0, 300, 102, "184 132 46 255"), round("back", 1, 1, 298, 100, "16 15 17 255"),
        m::Frame(m::Name("head") + m::Rect(1, 1, 298, 20) + m::Color({ "41 34 29 255" }), { DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_L1", DW "4R_R1", DW "4R_A", DW "4R_A" }, 4, 4),
        text("title", 0, 2, 300, 18, 4, "160 160 166", 0.85), text("small", 12, 28, 56, 14, 4, "200 200 206", 0.7), text("num", 12, 40, 56, 34, 4, "255 210 120", size, digits),
        text("got", 80, 27, 120, 20, 3, "255 255 255", 1.0), text("up", 180, 27, 108, 20, 5, "255 210 120", 0.9),
        round("track", 80, 50, 208, 14, "0 0 0 255"), m::ColorFace("fill", m::Rect(82, 52, 204, 10), { "255 222 140 255", "255 222 140 255", "196 140 52 255", "196 140 52 255" }),
        text("need", 148, 66, 140, 15, 5, "205 205 210", 0.7), text("why", 12, 80, 276, 17, 4, "235 235 235", 0.8) };
    in[4].insert(in[4].rfind('}'), m::Words("Driver Level"));
    in[5].insert(in[5].rfind('}'), m::Words("Level"));
    in[8].insert(in[8].rfind('}'), m::Words("Level up!"));
    return m::Node("Composite", m::Name("XpCard") + " visible digit {0}\n" + m::Rect(x, y, 304, 106) + m::Children(in));
}
Lines With(Lines a, const Lines& b)
{
    a.insert(a.end(), b.begin(), b.end());
    return a;
}
// a page's functions for it: vspecLv sets the level where the page shows it (own) and on the card, vspecXpSee starts the card when there is XP to show
Lines XpFunctions(const char* page, const std::string& own, const char* card = "Pane::XpCard", int y = 150)
{
    const std::string C = std::string("\n            C = ") + card + ";";
    const std::string lv = own + C + R"(
            C["num"].text = main::menu::MUtility::GetFormatString("@synth", "xp:slevel");
            C["need"].text = main::menu::MUtility::GetFormatString("@synth", "xp:sneed");
            pct = main::menu::MUtility::GetFormatString("@synth", "xp:spct").toInt();
            if (pct < 10) { pct = 10; }
            C["fill"].w = 204 * pct / 1000 + 0.0;
        )";
    const std::string see = std::string(R"(
            vspecLv(context);
            if (main::menu::MUtility::GetFormatString("@synth", "xp:pending") != "") {
                context.pushEvent(main::menu::MScriptEvent(context, )") + page + R"(, "vspecXp", [0]));
            }
        )";
    return { FunctionText("vspecLv", { "context" }, lv.c_str()), FunctionText("vspecXpSee", { "context" }, see.c_str()),
        FunctionText("vspecXp", { "context", "dummy" }, (C + "\n            C.y = " + std::to_string(y) + ".0;" + R"(
            C["got"].text = main::menu::MUtility::GetFormatString("@synth", "xp:got");
            C["why"].text = main::menu::MUtility::GetFormatString("@synth", "xp:why");
            C["why"].adjustScale();
            C["up"].visible = 0;
            C.actor = main::menu::MMoveActor(C, C.x + 0.0, 0.0 - 130.0);
            C.actor.ratio = 0.14;
            C.actor.out = 1;
            C.actor.warp();
            context.sync(0.5);
            C.visible = 1;
            C.actor.out = 0;
            context.sync(0.5);
            lv = main::menu::MUtility::GetFormatString("@synth", "xp:slevel");
            main::menu::MUtility::GetFormatString("@synth", "xp:begin");
            going = 1;
            hold = 1.0;
            while (going) {
                context.sync(0.01);
                if (main::menu::MUtility::GetFormatString("@synth", "xp:step") == "") { going = 0; }
                vspecLv(context);
                now = main::menu::MUtility::GetFormatString("@synth", "xp:slevel");
                if (now != lv) {
                    lv = now;
                    main::sound.play("license_ok");
                    C["up"].visible = 1;
                    C["why"].text = main::menu::MUtility::GetFormatString("@synth", "xp:reward");
                    C["why"].adjustScale();
                    hold = 2.2;
                }
            }
            context.sync(hold);
            C.actor.out = 1;
            context.sync(0.4);
            C.visible = 0;
        )").c_str()) };
}

// The Championship Builder (src/hal/vspec_champ.cpp): a place of its own on the World Map.
// Championships enter directly. Single events keep the picker for choosing an individual round.
// The page is a whole screen, as GT4's option pages and the co-op lobby are: their backdrop and heading, rounded panes with
// title bars, the tooltip strip at the bottom, and every choice a drop-down. Its pictures are the option pages' own
// (RaceRoot.gpb: mUpdateContextPS2__virtual_53.cpp). Every widget the script works is a child of the one "Pane".
struct ChampRow
{
    const char* name;
    const char* words;
    const char* tip;
};
const ChampRow kChampSeason[] = { { "Slot", "Season", "Saved season." },
    { "Theme", "Theme", "Course theme, or your own picks." },
    { "Rounds", "Rounds", "Number of rounds." },
    { "Format", "Format", "Championship: points and a bonus.  Single events: separate races, win them all." },
    { "Laps", "Laps", "Laps per race." },
    { "Level", "Difficulty", "Rival pace." },
    { "Grid", "Start type", "Rolling or standing start." }, { "Prize", "Prize", "Car for winning the championship, or every single event." } };
const ChampRow kChampRounds[] = { { "Round1", "1", "This round's course." }, { "Round2", "2", "This round's course." },
    { "Round3", "3", "This round's course." }, { "Round4", "4", "This round's course." },
    { "Round5", "5", "This round's course." }, { "Round6", "6", "This round's course." },
    { "Round7", "7", "This round's course." }, { "Round8", "8", "This round's course." },
    { "Round9", "9", "This round's course." }, { "Round10", "10", "This round's course." } };
const ChampRow kChampRight[] = { { "Cat", "Category", "Class category." },
    { "Type", "Class", "Car class." },
    { "Era", "Years", "Allowed model years." },
    { "Maker", "Maker", "Allowed maker." }, { "Country", "Country", "Allowed country." },
    { "Power", "Power", "Power limit." }, { "Drive", "Drivetrain", "Allowed drivetrain." },
    { "Asp", "Aspiration", "Allowed engine type." } };
constexpr int kChampRoundDrop = 216, kChampRoundList = 216, kChampSeasonDrop = 172, kChampHeadRounds = 108; // (a drop-down's lit bar is as wide as its list)
// Our pages' panes in the option pages' silver, with black words: GT4's course logos are on no card of their own, and of the
// greys this is the one they all read on (some have white letters, some dark ones). Written for dark panes, turned here
void Silver(Lines& pane)
{
    constexpr const char* faces[][2] = { { "{10 10 14 115}", "{160 160 166 226}" }, { "{10 10 14 150}", "{160 160 166 226}" }, { "{10 10 14 170}", "{160 160 166 226}" },
        { "{10 10 14 200}", "{160 160 166 226}" }, { "{255 255 255 16}", "{0 0 0 10}" }, { "{255 255 255 30}", "{255 255 255 36}" }, { "{255 255 255 10}", "{0 0 0 10}" },
        { "{255 255 255 24}", "{255 255 255 36}" }, { "{255 255 255 26}", "{255 255 255 90}" }, { "{255 255 255 22}", "{0 0 0 34}" } };
    for (std::string& t : pane)
    {
        for (const auto& f : faces)
            for (size_t at = 0; (at = t.find(f[0], at)) != std::string::npos; at += strlen(f[1]))
                t.replace(at, strlen(f[0]), f[1]);
        const std::string key = "text_color RGBA {";
        for (size_t at = 0; (at = t.find(key, at)) != std::string::npos; at += key.size())
        {
            const size_t from = at + key.size(), to = t.find('}', from), name = t.rfind("name string {\"", at);
            const std::string who = name == std::string::npos ? "" : t.substr(name + 14, t.find('"', name + 14) - name - 14);
            int c[4] = { 0, 0, 0, 255 };
            sscanf_s(t.substr(from, to - from).c_str(), "%d %d %d %d", &c[0], &c[1], &c[2], &c[3]);
            if (who == "lvnum" || who == "rules1" || who == "rules2" || std::max({ c[0], c[1], c[2] }) < 130) // (on dark bands of their own; dark already)
                continue;
            const char* const now = c[0] > c[2] + 90 ? "84 36 0 255" : c[0] > c[1] + 60 ? "165 16 8 255" : c[1] > c[0] + 40 ? "14 92 18 255" : c[0] >= 225 ? "14 14 16 255" : c[0] >= 190 ? "34 34 40 255" : "58 58 64 255";
            t.replace(from, to - from, c[0] > 240 && c[1] < 150 ? "165 16 8 255" : now);
        }
    }
}

std::string ChampDrop(const ChampRow& r, int x, int y, int w, int list = 0)
{
    std::string d = PopupDropDown(r.name, x, y, w, list ? list : w);
    const std::string head = "has_script digit {1}\n";
    d.insert(d.find(head) + head.size(), "tooltip digit {1}\ntooltip_key string {\"" + std::string(r.tip) + "\"}\n");
    return d;
}
std::string ChampItem(const char* name, int w) // a drop-down's list line, as the option pages'
{
    namespace m = menu_text;
    return m::Node("Composite", m::Name(name) + m::Rect(0, 0, w, 24) +
        m::Children({ m::Node("ColorFace", m::Name("bgf") + " visible_condition digit {2}\n visible_compare digit {2}\n" + m::Rect(-1, 0, w + 1, 24) + m::Color({ "184 132 46 222" })),
            m::Node("ColorFace", m::Name("bgi") + " visible_condition digit {8}\n visible_compare digit {8}\n" + m::Rect(-1, 0, w + 1, 24) + m::Color({ "128 128 128 222" })),
            m::Node("ImageFace", m::Name("dot") + " visible_condition digit {1}\n visible_compare digit {1}\n" + m::Rect(4, 10, 4, 4) + m::Color({ "71 71 80 255" }) + " image_path string {\"image/system/dot.png\"}\n"),
            m::Node("TextFace", m::Name("label") + m::Rect(10, 1, w - 34, 24) + " text_color RGBA {0 0 0 255}\n font string {\"hm_16\"}\n align digit {3}\n") }));
}
// a popup page with the page under it dimmed, as the game's own dialogs over a busy screen
std::string Dimmed(std::string page)
{
    const size_t at = page.find("Composite {");
    if (at != std::string::npos)
        page.insert(at, Node("ColorFace", Box("dim", "0 0 640 480", "color [1] {\nRGBA {0 0 0 140}\n}\n")));
    return page;
}
// our places' icons on the World Map: 3D models in the manner of the map's own (tools/map_models.py), added to its pack
const char kMapPack[] = "projects/gtmode/US/TopRoot.gpb";
struct MapIcon
{
    const char *feature, *path;
    const MapModel& model;
    bool on; // it is in the pack
};
MapIcon g_mapAuction{ "auction", "image/gtmode/map/auction.mdl", kGavel, false }, g_mapChamp{ "champ", "image/gtmode/map/championship.mdl", kTrophy, false },
    g_mapSynth{ "synth", "image/gtmode/map/synthesizer.mdl", kDesk, false };
mods::Model IconModel(const MapModel& from)
{
    mods::Model g;
    constexpr uint32_t side = kMapModelSide;
    mods::Image i{ side, side, mods::Bytes(size_t(side) * side * 4, 255) };
    for (uint32_t y = 0; y < side; y++) // a column a colour, dark (a corner that gets little light) to light
        for (uint32_t x = 0; x < side; x++)
            for (int k = 0; k < 3; k++)
                i.rgba[(size_t(y) * side + x) * 4 + k] = uint8_t(std::lround(from.colours[x * from.colourCount / side][k] * (0.42 + 0.58 * y / (side - 1))));
    g.images.push_back(std::move(i));
    mods::Material m;
    m.name = "icon", m.image = 0;
    g.materials.push_back(m);
    mods::Mesh mesh;
    for (unsigned n = 0; n < from.vertexCount; n++)
    {
        const float* v = from.vertices[n];
        mesh.vertices.push_back({ { v[0], v[1], v[2] }, { v[3], v[4], v[5] }, { v[6], v[7] } });
    }
    mesh.indices.assign(from.triangles, from.triangles + from.numberCount);
    g.meshes.push_back(std::move(mesh));
    return g;
}
// the place's ModelFace, seen as the map's own are; without its model, one of the map's in a light of our colour. (Its name
// is bg: the game's script turns that one under the cursor, and back when on_leave has no third argument; the halls, round,
// have one and stay as they are.)
struct MapLook
{
    std::string box, path;
    int turn;
    const char *ambient = "212 212 212", *diffuse = "255 255 255", *specular = "127 127 127";
};
std::string MapFace(const MapIcon& icon, const MapLook& ours, const MapLook& theirs)
{
    const MapLook& l = icon.on ? ours : theirs;
    return Node("ModelFace", Box("bg", l.box, "model_set_path string {\"" + (icon.on ? std::string(icon.path) : l.path) + "\"}\nmodel_rotate vector3 {15 " + std::to_string(l.turn) +
        " 0}\nview_angle digit {7.3}\nfar digit {50}\ncamera_trans [3] {\ndigit {0}\ndigit {7.2}\ndigit {14}\n}\ncamera_rotate [3] {\ndigit {-25}\ndigit {0}\ndigit {0}\n}\n"
        "l0_pos [4] {\ndigit {0}\ndigit {0.629198}\ndigit {0.777245}\ndigit {0}\n}\nl0_amb RGBA {" + l.ambient + " 255}\nl0_dif RGBA {" + l.diffuse + " 255}\nl0_spe RGBA {" + l.specular + " 255}\n"));
}
bool ChampLayout(std::string& t)
{
    namespace m = menu_text;
    const auto round = [](const char* name, int x, int y, int w, int h, const char* colour) {
        return m::Frame(m::Name(name) + m::Rect(x, y, w, h) + m::Color({ colour }), { DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_L1", DW "4R_R1", DW "4R_L2", DW "4R_R2" }, 4, 4);
    };
    const auto title = [](const char* name, int x, int y, int w, const char* words) {
        return m::Frame(m::Name(std::string(name) + "_title") + m::Rect(x, y, w, 20) + m::Color({ "41 34 29 255" }),
                   { DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_L1", DW "4R_R1", DW "4R_A", DW "4R_A" }, 4, 4) +
            m::Node("TextFace", m::Name(std::string(name) + "_titletext") + m::Rect(x, y + 2, w, 18) +
                " text_color RGBA {121 121 127 255}\n font string {\"hm_16\"}\n scale_x digit {0.875}\n scale_y digit {0.875}\n" + m::Words(words));
    };
    const auto label = [](const std::string& name, int x, int y, int w, int h, int align, const char* words) {
        return m::Node("TextFace", m::Name(name) + m::Rect(x, y, w, h) + " text_color RGBA {228 228 232 255}\n font string {\"hm_16\"}\n align digit {" + std::to_string(align) +
            "}\n scale_x digit {0.9}\n scale_y digit {0.9}\n" + m::Words(words));
    };
    const auto rowBg = [](const std::string& name, int x, int y, int w, int h, int i) { return m::ColorFace(name.c_str(), m::Rect(x, y, w, h), { i & 1 ? "255 255 255 16" : "255 255 255 30" }); };

    const auto text = [](const std::string& name, int x, int y, int w, int h, int align, const char* colour, double scale, const char* font = "hm_16") {
        return m::Node("TextFace", m::Name(name) + m::Rect(x, y, w, h) + " text_color RGBA {" + colour + "}\n font string {\"" + font + "\"}\n align digit {" + std::to_string(align) +
            "}\n scale_x digit {" + std::to_string(scale) + "}\n scale_y digit {" + std::to_string(scale) + "}\n");
    };
    // behind it all one of GT4's own dark photographs (piece/labo_bg, picked by the script), darker towards the foot
    Lines in{ m::Node("ImageFace", m::Name("bg0") + m::Color({ "120 120 120 255" }) + " image_path string {\"image/option/opt_bg_4.png\"}\n"),
        m::Node("ImageFace", m::Name("photo") + m::Rect(0, 0, 640, 480) + " visible digit {0}\n" + m::Color({ "255 255 255 255" })),
        m::ColorFace("lift", m::Rect(0, 0, 640, 480), { "255 255 255 46", "255 255 255 46", "255 255 255 20", "255 255 255 20" }), // (the photographs are dark)
        m::ColorFace("shade", m::Rect(0, 300, 640, 180), { "0 0 0 0", "0 0 0 0", "0 0 0 90", "0 0 0 90" }),
        // (the heading is the game's own, Common's Header: the page's name, your car, money and the date, put on by enterPage)
        // the strip under it, as the event pages': what the season is and its prizes, and the buttons that start it
        m::ColorFace("band", m::Rect(0, 54, 640, 36), { "0 0 0 150", "0 0 0 150", "0 0 0 110", "0 0 0 110" }),
        m::ColorFace("rule", m::Rect(0, 89, 640, 1), { "184 132 46 200", "184 132 46 200", "184 132 46 200", "184 132 46 200" }),
        text("summary", 18, 56, 318, 16, 3, "235 235 235 255", 0.85),
        text("prize", 18, 72, 318, 16, 3, "255 210 120 255", 0.8), text("note", 18, 72, 318, 16, 3, "255 130 110 255", 0.8) };

    // the calendar, on the left: a row a round, its number, its course's logo and its course
    // (its head: how many rounds and the theme that fills them; between the strip and the game's tip line at 438)
    const int lx = 16, lw = 318, step = 32, rowH = 32, top = 92, head = 26; // (GT4's button art is 32 high: other heights break its caps)
    const auto seasonRow = [](const char* name) -> const ChampRow& {
        for (const ChampRow& r : kChampSeason)
            if (!strcmp(r.name, name))
                return r;
        return kChampSeason[0];
    };
    Lines cal{ round("rounds_shadow", lx + 3, top + 3, lw, head + 10 * step + 4, "0 0 0 110"), round("rounds_back", lx, top, lw, head + 10 * step + 4, "10 10 14 115"),
        m::Frame(m::Name("cal_head") + m::Rect(lx, top, lw, head) + m::Color({ "41 34 29 255" }),
            { DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_L1", DW "4R_R1", DW "4R_A", DW "4R_A" }, 4, 4),
        // (no labels: the values say what they are, "4 rounds", so the two fit the head at any size)
        ChampDrop(seasonRow("Rounds"), lx + 6, top + 1, kChampHeadRounds), ChampDrop(seasonRow("Theme"), lx + 12 + kChampHeadRounds, top + 1, lw - 18 - kChampHeadRounds) };
    int y = top + head, i = 0;
    for (const ChampRow& r : kChampRounds)
    {
        cal.push_back(rowBg(std::string(r.name) + "_bg", lx + 2, y, lw - 4, rowH, i));
        cal.push_back(text(std::string(r.name) + "_label", lx + 6, y, 26, rowH, 4, "230 230 234 255", 1.1, "tr_30"));
        cal.back().insert(cal.back().rfind('}'), m::Words(r.words));
        // the course's logo
        cal.push_back(m::ColorFace((std::string(r.name) + "_plate").c_str(), m::Rect(lx + 32, y + 2, 62, rowH - 4), { "255 255 255 84", "255 255 255 84", "255 255 255 84", "255 255 255 84" }));
        cal.back().insert(cal.back().rfind('}'), " visible digit {0}\n");
        cal.push_back(m::Node("ImageFace", m::Name(std::string(r.name) + "_logo") + m::Rect(lx + 34, y + 3, 58, rowH - 6) + " visible digit {0}\n" + m::Color({ "255 255 255 255" })));
        // the round's course: a button of the game's (as Entry Rules) that opens GT4's own course screen for it
        {
            const int bw = kChampRoundDrop, bx = lx + lw - bw - 6, by = y;
            cal.push_back(m::Node("Composite", m::Name(r.name) + " can_focus digit {1}\n tooltip digit {1}\n" + m::Rect(bx, by, bw, rowH + 1) +
                " tooltip_key string {\"Choose the course.  R1: Random.\"}\n" +
                m::Children({ m::Frame(m::Name("bg") + m::Rect(0, 0, bw, rowH), { nullptr, DW "bt_3", DW "bt_4", nullptr, nullptr, DW "bt_1", DW "bt_5", DW "bt_2", DW "bt_6" }, 0, 0),
                    m::Frame(m::Name("bgf") + " visible_condition digit {2}\n visible_compare digit {2}\n" + m::Rect(0, 0, bw, rowH),
                        { nullptr, DW "bt_o3", DW "bt_o4", nullptr, nullptr, DW "bt_o1", DW "bt_o5", DW "bt_o2", DW "bt_o6" }, 0, 0),
                    m::Node("TextFace", m::Name("label") + m::Rect(12, 0, bw - 24, rowH) + " text_color RGBA {0 0 0 255}\n font string {\"hm_16\"}\n") })));
        }
        y += step, i++;
    }

    // under the calendar, while there is room: the car you are in, and whether it can race the season (the script places it)
    cal.push_back(m::Node("Composite", m::Name("CarCard") + m::Rect(lx, 380, lw, 56) + " visible digit {0}\n" +
        m::Children({ round("car_shadow", 3, 3, lw, 56, "0 0 0 110"), round("car_back", 0, 0, lw, 56, "10 10 14 115"), title("car", 0, 0, lw, "Your Car"),
            text("name", 10, 21, lw - 20, 17, 3, "240 240 240 255", 0.85), text("spec", 10, 38, 150, 16, 3, "200 200 206 255", 0.75),
            text("fits", 150, 38, lw - 160, 16, 5, "140 220 120 255", 0.75), text("unfit", 150, 38, lw - 160, 16, 5, "255 130 110 255", 0.75) })));
    Silver(cal);
    in.push_back(m::Node("Composite", m::Name("Cal") + m::Rect(0, 0, 640, 480) + m::Children(cal)));

    // on the right: the class's own flyer, its rules and the button to change them, then the season
    const int rx = 344, rw = 280, fy = 92, fh = 108;
    Lines side;
    side.push_back(round("flyer_shadow", rx + 3, fy + 3, rw, fh, "0 0 0 140"));
    side.push_back(m::Node("ImageFace", m::Name("flyer") + m::Rect(rx, fy, rw, fh) + m::Color({ "255 255 255 255" })));
    side.push_back(m::ColorFace("flyer_fade", m::Rect(rx, fy + fh - 52, rw, 16), { "0 0 0 0", "0 0 0 0", "0 0 0 170", "0 0 0 170" }));
    side.push_back(m::ColorFace("flyer_band", m::Rect(rx, fy + fh - 36, rw, 36), { "0 0 0 170", "0 0 0 170", "0 0 0 225", "0 0 0 225" }));
    side.push_back(m::ColorFace("flyer_rule", m::Rect(rx, fy + fh - 36, rw, 1), { "184 132 46 200", "184 132 46 200", "184 132 46 200", "184 132 46 200" }));
    side.push_back(text("rules1", rx + 8, fy + fh - 33, rw - 16, 17, 3, "255 255 255 255", 0.85));
    side.push_back(text("rules2", rx + 8, fy + fh - 17, rw - 16, 16, 3, "205 205 210 255", 0.7));
    side.push_back(m::Button("Rules", "Entry Rules...", "Set the class and entry rules.", rx, fy + fh + 4, rw / 2 - 3));
    side.push_back(m::Button("Garage", "Garage...", "Change car. Only eligible cars are listed.", rx + rw / 2 + 3, fy + fh + 4, rw - rw / 2 - 3));
    // the season: its save slot and how its races are run (Rounds and Theme head the calendar), a row each with room round it
    const int sy = fy + fh + 44, srow = 30, rows = int(std::size(kChampSeason)) - 3; // (the save slot is picked on the Seasons page)
    side.push_back(round("season_shadow", rx + 3, sy + 3, rw, 20 + rows * srow + 6, "0 0 0 110"));
    side.push_back(round("season_back", rx, sy, rw, 20 + rows * srow + 6, "10 10 14 115"));
    side.push_back(title("season", rx, sy, rw, "Season"));
    int yy = sy + 23, k = 0;
    for (const ChampRow& r : kChampSeason)
    {
        if (!strcmp(r.name, "Theme") || !strcmp(r.name, "Rounds") || !strcmp(r.name, "Slot"))
            continue;
        const int dw = strcmp(r.name, "Prize") ? kChampSeasonDrop : kChampRoundList; // (the prize: a car's name, on the round's wide drop-down)
        side.push_back(rowBg(std::string(r.name) + "_bg", rx + 4, yy, rw - 8, srow - 3, k++));
        side.push_back(label(std::string(r.name) + "_label", rx + 12, yy + 1, rw - dw - 20, 24, 3, r.words));
        side.push_back(ChampDrop(r, rx + rw - dw - 8, yy + 1, dw));
        yy += srow;
    }
    Silver(side);
    in.push_back(m::Node("Composite", m::Name("Side") + m::Rect(0, 0, 640, 480) + m::Children(side)));

    in.push_back(m::Button("Continue", "Continue", "Continue where you left off.", 344, 56, 136)); // (in the strip)
    in.push_back(m::Button("Start", "New Season", "Start a new season with new rivals.", 488, 56, 136));
    in.push_back(XpCard(168));
    Lines page{ m::Node("Composite", m::Name("Pane") + m::Rect(0, 0, 640, 480) + m::Children(in)),
        m::Node("Composite", m::Name("hidden") + " visible digit {0}\n" + m::Rect(0, 0, 640, 480) + // the drop-downs' list lines
            m::Children({ ChampItem("Item", kChampSeasonDrop), ChampItem("WideItem", kChampRoundList), ChampItem("HeadItem", 318 - 18 - kChampHeadRounds), ChampItem("CountItem", kChampHeadRounds) })) }; // (the tip line is Common's)

    // the entry rules: a popup of the game's own over the page
    Lines rules{ Node("ColorFace", Box("solid", "0 20 336 " + std::to_string(30 * int(std::size(kChampRight)) + 8), "color [1] {\nRGBA {112 112 118 255}\n}\n")) };
    int ry = 24;
    for (const ChampRow& r : kChampRight)
    {
        rules.push_back(PopupGrey((std::string(r.name) + "_bg").c_str(), "0 " + std::to_string(ry) + " 336 30"));
        rules.push_back(PopupText((std::string(r.name) + "_label").c_str(), "6 " + std::to_string(ry + 7) + " 98 17", "3", r.words));
        rules.push_back(PopupDropDown(r.name, 110, ry + 3, kDropWidth, kDropWidth));
        ry += 30;
    }

    // its place on the map, between Germany, the 1990s used cars and the Jukebox; for the d-pad, the map's grid cell (992, 256)
    // (the map moves its cursor between cells of a grid, 128 x 96, not between the pictures)
    const std::string place = Node("Composite", Box("Championship", "1060 284 80 134", "can_focus digit {1}\nnavigate_source region {-68 -28 -4 36}\nnavigate_target region {-68 -28 -4 36}\ntooltip digit {1}\nhas_script digit {1}\n"
        "tooltip_key string {\"Championship Builder\"}\n" +
        Children({ Node("TextFace", Box("label", "-44 86 168 46", "text_color RGBA {50 50 53 255}\nfont string {\"hm_16\"}\nalign digit {1}\nscale_x digit {0.9}\nscale_y digit {0.95}\ntext string {\"Championship Builder\"}\n")),
            MapFace(g_mapChamp, { "-10 0 100 81.82", "", 25 }, { "-10 0 100 81.82", "image/gtmode/map/extreme_hall_L.mdl", 30, "200 170 90", "255 220 120", "255 240 200" }) })));
    // the Seasons page, before the builder: the eight slots as a list, and beside it the chosen one: what it is, its tracks, its
    // prize car, how far it is, and its buttons
    const int listW = 268, dx = 292, dw = 332, py = 96, ph = 336;
    Lines cards{ round("shadow", 19, py + 3, listW, ph, "0 0 0 120"), round("back", 16, py, listW, ph, "10 10 14 150"), title("list", 16, py, listW, "Seasons") };
    for (int i = 0; i < 8; i++)
    {
        const int ch = 38;
        const char* const line = i & 1 ? "255 255 255 10" : "255 255 255 24";
        cards.push_back(m::Node("Composite", m::Name("Slot" + std::to_string(i + 1)) + " can_focus digit {1}\n tooltip digit {1}\n" + m::Rect(20, py + 23 + i * 39, listW - 8, ch) +
            " tooltip_key string {\"Continue or change this season.\"}\n" +
            m::Children({ m::ColorFace("line", m::Rect(0, 0, listW - 8, ch), { line, line, line, line }),
                m::Node("Composite", m::Name("mark") + " visible digit {0}\n" + m::Rect(0, 0, listW - 8, ch) + m::Children({ round("in", 0, 0, listW - 8, ch, "184 132 46 110") })), // (chosen, with the cursor on a button)
                m::Frame(m::Name("bgf") + " visible_condition digit {2}\n visible_compare digit {2}\n" + m::Rect(0, 0, listW - 8, ch) + m::Color({ "184 132 46 230" }),
                    { DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_L1", DW "4R_R1", DW "4R_L2", DW "4R_R2" }, 4, 4),
                text("num", 4, 4, 28, 30, 4, "230 230 234 255", 1.0, "tr_30"), text("title", 40, 3, 130, 18, 3, "255 255 255 255", 0.85),
                text("detail", 40, 20, 210, 15, 3, "205 205 210 255", 0.7), text("status", 160, 3, 92, 18, 5, "255 210 120 255", 0.72) })));
    }
    // the chosen season
    Lines full{ m::Node("ImageFace", m::Name("flyer") + m::Rect(dx + 10, py + 28, 138, 62) + m::Color({ "255 255 255 255" })),
        text("title", dx + 158, py + 28, 164, 20, 3, "255 255 255 255", 0.95), text("detail", dx + 158, py + 50, 164, 16, 3, "215 215 220 255", 0.75),
        text("detail2", dx + 158, py + 67, 164, 16, 3, "215 215 220 255", 0.75), text("tracks", dx + 10, py + 98, 200, 16, 3, "160 160 166 255", 0.75) };
    full.back().insert(full.back().rfind('}'), m::Words("Tracks"));
    for (int r = 0; r < 10; r++)
    {
        const int x = dx + 10 + r % 5 * 63, y = py + 113 + r / 5 * 36;
        const std::string n = std::to_string(r + 1);
        full.push_back(m::Node("Composite", m::Name("plate" + n) + m::Rect(x, y, 60, 34) + m::Children({ round("tile", 0, 0, 60, 34, "255 255 255 26") }))); // (faint: the logos are made for dark pages)
        full.push_back(m::Node("ImageFace", m::Name("logo" + n) + m::Rect(x + 2, y + 2, 56, 30) + " visible digit {0}\n" + m::Color({ "255 255 255 255" })));
        full.push_back(text("any" + n, x, y, 60, 34, 4, "210 210 215 200", 0.9));
        full.back().insert(full.back().rfind('}'), m::Words("?"));
    }
    full.push_back(text("prize", dx + 10, py + 188, 312, 16, 3, "160 160 166 255", 0.75));
    full.back().insert(full.back().rfind('}'), m::Words("Prize car"));
    full.push_back(text("prizecar", dx + 10, py + 203, 312, 18, 3, "255 255 255 255", 0.85));
    full.push_back(text("progress", dx + 10, py + 229, 150, 16, 3, "160 160 166 255", 0.75));
    full.back().insert(full.back().rfind('}'), m::Words("Progress"));
    full.push_back(text("status", dx + 172, py + 229, 150, 16, 5, "255 210 120 255", 0.8));
    full.push_back(round("prog_track", dx + 10, py + 248, 312, 10, "0 0 0 190"));
    full.push_back(m::ColorFace("prog_fill", m::Rect(dx + 12, py + 250, 308, 6), { "255 222 140 255", "255 222 140 255", "196 140 52 255", "196 140 52 255" }));
    Lines blank{ round("hole", dx + 97, py + 70, 138, 62, "255 255 255 22"), text("plus", dx + 97, py + 70, 138, 62, 4, "210 210 215 200", 1.4, "tr_30"),
        text("free", dx + 10, py + 142, 312, 20, 4, "215 215 220 255", 0.9) };
    blank[1].insert(blank[1].rfind('}'), m::Words("+"));
    blank[2].insert(blank[2].rfind('}'), m::Words("Empty slot"));
    Lines detail{ m::Node("Composite", m::Name("Detail") + m::Rect(0, 0, 640, 480) + m::Children({
        round("shadow", dx + 3, py + 3, dw, ph, "0 0 0 120"), round("back", dx, py, dw, ph, "10 10 14 170"), title("detail", dx, py, dw, "Season"),
        m::Node("Composite", m::Name("Full") + m::Rect(0, 0, 640, 480) + m::Children(full)),
        m::Node("Composite", m::Name("Blank") + " visible digit {0}\n" + m::Rect(0, 0, 640, 480) + m::Children(blank)) })) };
    Silver(cards), Silver(detail);
    Lines seasons{ m::Node("ImageFace", m::Name("bg0") + m::Color({ "120 120 120 255" }) + " image_path string {\"image/option/opt_bg_4.png\"}\n"),
        m::Node("ImageFace", m::Name("photo") + m::Rect(0, 0, 640, 480) + " visible digit {0}\n" + m::Color({ "255 255 255 255" })),
        m::ColorFace("lift", m::Rect(0, 0, 640, 480), { "255 255 255 46", "255 255 255 46", "255 255 255 20", "255 255 255 20" }),
        m::ColorFace("shade", m::Rect(0, 300, 640, 180), { "0 0 0 0", "0 0 0 0", "0 0 0 90", "0 0 0 90" }),
        m::ColorFace("band", m::Rect(0, 54, 640, 36), { "0 0 0 150", "0 0 0 150", "0 0 0 110", "0 0 0 110" }),
        m::ColorFace("rule", m::Rect(0, 89, 640, 1), { "184 132 46 200", "184 132 46 200", "184 132 46 200", "184 132 46 200" }),
        text("help", 18, 55, 430, 16, 3, "235 235 235 255", 0.85),
        // under it your driver level: a gold-rimmed badge with the number, the XP bar (the script sets the fill's width), the XP, and what the levels gave
        round("lvframe", 18, 71, 44, 17, "184 132 46 230"), round("lvback", 19, 72, 42, 15, "14 12 10 240"),
        text("lvnum", 19, 72, 42, 15, 4, "255 210 120 255", 0.7),
        round("xptrack", 68, 75, 170, 10, "0 0 0 190"),
        m::ColorFace("xpfill", m::Rect(70, 77, 166, 6), { "255 222 140 255", "255 222 140 255", "196 140 52 255", "196 140 52 255" }),
        text("lvxp", 244, 72, 110, 16, 3, "235 235 235 255", 0.68), text("help2", 356, 72, 266, 16, 5, "255 210 120 255", 0.7),
        m::Node("Composite", m::Name("Cards") + m::Rect(0, 0, 640, 480) + m::Children(cards)), detail[0],
        m::Button("Open", "Continue", "Continue or change this season.", dx + 10, py + 281, 152), m::Button("Delete", "Delete", "Delete this season and its results.", dx + 170, py + 281, 152), XpCard(168) };
    seasons[6].insert(seasons[6].rfind('}'), m::Words("Pick a season, or an empty slot for a new one."));
    std::string now = t;
    if (!AddChild(now, { "TopRoot", "space" }, place) ||
        !AddPage(now, "RootWindow {\nname string {\"ChampSeasons\"}\nhas_script digit {1}\n" + Children({ m::Node("Composite", m::Name("Pane") + m::Rect(0, 0, 640, 480) + m::Children(seasons)) }) +
            "bgm string {\"keep\"}\n}\n") ||
        !AddPage(now, "RootWindow {\nname string {\"ChampMenu\"}\nhas_script digit {1}\n" + Children(page) + "bgm string {\"keep\"}\n}\n") ||
        !AddPage(now, Dimmed(PopupPage("ChampRules", 151, 50, "Entry Rules", std::move(rules), ry, "Done", "OK", true))))
        return false;
    t.swap(now);
    return true;
}
bool Champ(std::string& d)
{
    const Lines page{ SynthEntry(),
        FunctionText("onInitialize", { "context" }, R"(
            Pane::note.text = "";
            car = main::game.garage.riding_car;
            car.updateCurrentStatus();
            main::menu::MUtility::GetFormatString("@synth", "cb:car|" + car.getCarLabel() + "|" + car.getCurrentPower().toString() + "|" + car.getCurrentWeight().toString() +
                "|" + car.getOdometer("%.1t%s") + "|" + car.getOilLifeRate().toString());
            enterPage(context, ChampMenu, "Championships", 1);
            vspecShow(context, "");
            if (Pane::Continue.visible) { ChampMenu.setFocus(Pane::Continue); } else { ChampMenu.setFocus(Pane::Start); }
            ed = main::menu::MUtility::GetFormatString("@synth", "cb:editing");
            if (ed != "") { ChampMenu.setFocus(Pane::Cal[ed]); }
            vspecSlide(Pane::Cal, -360, 0);
            vspecSlide(Pane::Side, 320, 0);
            vspecXpSee(context);
        )"),
        FunctionText("onFinalize", { "context" }, R"(
            leavePage(context, ChampMenu);
        )"),
        FunctionText("onCancel", { "context" }, R"(
            main::sound.play("cancel");
            if (main::game.isSuspended()) {
                TopRoot["onStart"](context);
                start_page(context, TopRoot);
            } else {
                start_page(context, ChampSeasons);
            }
            return 2;
        )"),
        FunctionText("onKeyPress", { "context", "event" }, R"(
            d = "";
            if (event.keysym == 65361) { d = "l"; }
            if (event.keysym == 65363) { d = "r"; }
            if (event.keysym == 65362) { d = "u"; }
            if (event.keysym == 65364) { d = "d"; }
            if (d != "") {
                w = ChampMenu.getFocusedWidget();
                if (w == nil) { return 0; }
                t = main::menu::MUtility::GetFormatString("@synth", "cb:nav|" + w.name + "|" + d);
                if (t == "") { return 0; }
                if (t == "-") { return 2; }
                main::sound.play("cursor");
                p = t.substr(0, 1);
                t = t.substr(2);
                if (p == "C") { ChampMenu.setFocus(Pane::Cal[t]); }
                if (p == "S") { ChampMenu.setFocus(Pane::Side[t]); }
                if (p == "H") { ChampMenu.setFocus(Pane::Cal[t]); }
                if (p == "P") {
                    if (t == "Continue") {
                        if (Pane::Continue.visible) { ChampMenu.setFocus(Pane::Continue); }
                    }
                    if (t == "Start") { ChampMenu.setFocus(Pane::Start); }
                }
                return 2;
            }
            if (event.keysym != 65490) { return 0; }
            w = ChampMenu.getFocusedWidget();
            if (w == nil) { return 0; }
            if (main::menu::MUtility::GetFormatString("@synth", "cb:isround|" + w.name) != "1") { return 0; }
            main::sound.play("ok");
            main::menu::MUtility::GetFormatString("@synth", "cb:random|" + w.name);
            vspecShow(context, "");
            return 2;
        )"),
        // No slide: a slide that sometimes stopped part-way left the panels ~10% off the screen.
        // (No comments inside script text: the compiler rejects them.)
        FunctionText("vspecSlide", { "w", "dx", "dy" }, R"(
            w.x = 0.0;
            w.y = 0.0;
        )"),
        FunctionText("vspecRow", { "name" }, R"(
            if (main::menu::MUtility::GetFormatString("@synth", "cb:isround|" + name) == "1") { return Pane::Cal[name]; }
            if (name == "Theme") { return Pane::Cal[name]; }
            if (name == "Rounds") { return Pane::Cal[name]; }
            return Pane::Side[name];
        )"),
        FunctionText("vspecItem", { "context", "name", "t" }, R"(
            if (name == "Maker") {
                if (t == "any") { return "Any"; }
                return context.translate(TopRoot, "TunerName", t);
            }
            if (name == "Theme") { return t; }
            if (name == "Rounds") { return t + " rounds"; }
            if (main::menu::MUtility::GetFormatString("@synth", "cb:isround|" + name) != "1") { return t; }
            if (t == "-") { return t; }
            if (t == "random") { return "Random"; }
            if (t == "sarthe24") { return context.translate(GTmodeProject, "CourseNameCaption", t) + " - 24 Hours"; }
            if (t == "sarthe_old24") { return context.translate(GTmodeProject, "CourseNameCaption", t) + " - 24 Hours"; }
            return context.translate(GTmodeProject, "CourseNameCaption", t);
        )"),
        FunctionText("vspecFill", { "context", "name" }, R"(
            om = vspecRow(name);
            vbox = om["popup"]["vbox"];
            vbox.clearWindow(context);
            cur = main::menu::MUtility::GetFormatString("@synth", "cb:index|" + name);
            wide = main::menu::MUtility::GetFormatString("@synth", "cb:wide|" + name);
            index = 0;
            i = 0;
            t = main::menu::MUtility::GetFormatString("@synth", "cb:item|" + name + "|0");
            while (t != "") {
                item = hidden::Item.doCopy();
                if (main::menu::MUtility::GetFormatString("@synth", "cb:isround|" + name) == "1") { item = hidden::WideItem.doCopy(); }
                if (name == "Theme") { item = hidden::HeadItem.doCopy(); }
                if (name == "Prize") { item = hidden::WideItem.doCopy(); }
                if (name == "Rounds") { item = hidden::CountItem.doCopy(); }
                item["label"].text = vspecItem(context, name, t);
                item["label"].adjustScale();
                vbox.appendChild(context, item);
                if (i.toString() == cur) { index = i; }
                i = i + 1;
                t = main::menu::MUtility::GetFormatString("@synth", "cb:item|" + name + "|" + i.toString());
            }
            om.applyAppend(context);
            om.setIndex(context, index);
        )"),
        FunctionText("vspecLogo", { "context", "row" }, R"(
            code = main::menu::MUtility::GetFormatString("@synth", "cb:logo|" + row);
            logo = Pane::Cal[row + "_logo"];
            plate = Pane::Cal[row + "_plate"];
            logo.visible = 0;
            plate.visible = 0;
            if (code != "") {
                logo.from_disk = 1;
                logo.cache = 0;
                logo.image_path = "piece/crs_logo/" + code + ".img";
                logo.doInitialize(context);
                logo.visible = 1;
                plate.visible = 1;
            }
        )"),
        FunctionText("vspecRounds", { "context", "skip" }, R"(
            if (skip != "Theme") { vspecFill(context, "Theme"); }
            if (skip != "Rounds") { vspecFill(context, "Rounds"); }
            r = 1;
            n = 0;
            while (r <= 10) {
                row = "Round" + r.toString();
                label = Pane::Cal[row]["label"];
                label.text = vspecItem(context, row, main::menu::MUtility::GetFormatString("@synth", "cb:item|" + row + "|" + main::menu::MUtility::GetFormatString("@synth", "cb:index|" + row)));
                label.adjustScale();
                shown = 0;
                if (main::menu::MUtility::GetFormatString("@synth", "cb:shown|" + row) == "1") { shown = 1; n = r; }
                Pane::Cal[row].visible = shown;
                Pane::Cal[row + "_bg"].visible = shown;
                Pane::Cal[row + "_label"].visible = shown;
                vspecLogo(context, row);
                r = r + 1;
            }
            Pane::Cal["rounds_back"].h = 26 + n * 32 + 2.0;
            Pane::Cal["rounds_shadow"].h = 26 + n * 32 + 2.0;
            card = Pane::Cal["CarCard"];
            card.y = 364.0;
            card.visible = n <= 7;
            car = main::game.garage.riding_car;
            car.updateCurrentStatus();
            card["name"].text = car.short_name;
            card["name"].adjustScale();
            card["spec"].text = "%d%s".format(car.getCurrentPower(), main::menu::MUnit::GetUnitOfPower()) + "   " + car.getCurrentMs("%d%s");
            why = main::menu::MUtility::GetFormatString("@synth", "cb:carwhy");
            card["fits"].text = "";
            card["unfit"].text = "";
            if (why == "") { card["fits"].text = "Eligible"; }
            if (why != "") { card["unfit"].text = why; }
            card["unfit"].adjustScale();
        )"),
        FunctionText("vspecShow", { "context", "skip" }, R"(
            vspecRounds(context, skip);
            if (skip != "Format") { vspecFill(context, "Format"); }
            if (skip != "Laps") { vspecFill(context, "Laps"); }
            if (skip != "Level") { vspecFill(context, "Level"); }
            if (skip != "Grid") { vspecFill(context, "Grid"); }
            if (skip != "Prize") { vspecFill(context, "Prize"); }
            Pane::prize.text = main::menu::MUtility::GetFormatString("@synth", "cb:prize");
            Pane::prize.adjustScale();
            Pane::summary.text = main::menu::MUtility::GetFormatString("@synth", "cb:summary");
            Pane::summary.adjustScale();
            Pane::Continue.visible = main::menu::MUtility::GetFormatString("@synth", "cb:begun") == "1";
            vspecRules(context);
        )"),
        FunctionText("vspecRules", { "context" }, R"(
            flyer = main::menu::MUtility::GetFormatString("@synth", "cb:flyer");
            Pane::Side::flyer.from_disk = 1;
            Pane::Side::flyer.cache = 0;
            Pane::Side::flyer.image_path = "piece/event_flyer/" + flyer + ".img";
            Pane::Side::flyer.doInitialize(context);
            photo = main::menu::MUtility::GetFormatString("@synth", "cb:photo");
            if (photo != Pane::photo.image_path) {
                Pane::photo.from_disk = 1;
                Pane::photo.cache = 0;
                Pane::photo.image_path = photo;
                Pane::photo.doInitialize(context);
                Pane::photo.visible = 1;
            }
            Pane::Side::rules1.text = main::menu::MUtility::GetFormatString("@synth", "cb:rules1");
            Pane::Side::rules1.adjustScale();
            rules = main::menu::MUtility::GetFormatString("@synth", "cb:rules2");
            maker = main::menu::MUtility::GetFormatString("@synth", "cb:index|Maker");
            if (maker != "0") {
                rules = vspecItem(context, "Maker", main::menu::MUtility::GetFormatString("@synth", "cb:item|Maker|" + maker)) + " only.  " + rules;
            }
            Pane::Side::rules2.text = rules;
            Pane::Side::rules2.adjustScale();
        )"),
        FunctionText("vspecPick", { "context", "name", "index" }, R"(
            main::menu::MUtility::GetFormatString("@synth", "cb:pick|" + name + "|" + index.toString());
            Pane::note.text = "";
            if (name == "Slot") { vspecShow(context, name); return 0; }
            if (name == "Theme") { vspecRounds(context, name); }
            if (name == "Rounds") { vspecRounds(context, name); }
            if (main::menu::MUtility::GetFormatString("@synth", "cb:isround|" + name) == "1") { vspecFill(context, "Theme"); vspecLogo(context, name); }
            Pane::prize.text = main::menu::MUtility::GetFormatString("@synth", "cb:prize");
            Pane::summary.text = main::menu::MUtility::GetFormatString("@synth", "cb:summary");
            Pane::summary.adjustScale();
        )"),
        FunctionText("onActivate", { "context", "event" }, R"(
            name = event.widget.name;
            if (main::menu::MUtility::GetFormatString("@synth", "cb:isround|" + name) == "1") {
                main::sound.play("ok");
                main::menu::MUtility::GetFormatString("@synth", "cb:edit|" + name);
                cat = main::menu::MUtility::GetFormatString("@synth", "cb:roundcat|" + name);
                while (main::game.menuRef() != nil) { main::game.menuPop(); }
                main::game.menuPush("ChampRound");
                main::game.menuPush(cat);
                start_page(context, CourseEntryRoot);
                return 2;
            }
            if (name == "Rules") {
                main::sound.play("ok");
                Pane::note.text = "";
                context.pushPage(ChampRules);
                return 2;
            }
            if (name == "Garage") {
                if (!sureNoSuspended(context, 0)) { return 2; }
                manager = checkGameData(context, 0, nil);
                if (manager == nil) { return 2; }
                main::menu::MUtility::GetFormatString("@eligible", "start");
                cars = main::game.garage.pickup("all", "all", "all");
                i = 0;
                while (i < cars.size) {
                    car = cars[i];
                    if (main::game.garage.popGarageCar(car.getGarageIndex(), car, manager) == "OK") {
                        car.updateCurrentStatus();
                        if (main::menu::MUtility::GetFormatString("@synth", "cb:fits|" + car.getCarLabel() + "|" + car.getCurrentPower().toString() + "|" + car.getCurrentWeight().toString() +
                            "|" + car.getOdometer("%.1t%s") + "|" + car.getOilLifeRate().toString()) == "1") {
                            main::menu::MUtility::GetFormatString("@eligible", car.getGarageIndex().toString());
                        }
                    }
                    i = i + 1;
                }
                if (main::menu::MUtility::GetFormatString("@eligible", "show") == "0") {
                    main::menu::MUtility::GetFormatString("@eligible", "off");
                    main::sound.play("disable");
                    Pane::note.text = "No eligible cars in your garage.";
                    Pane::prize.text = "";
                    return 2;
                }
                main::sound.play("ok");
                GarageRoot::Champ.visible = 1;
                GarageRoot::resetCondition();
                GarageRoot::open(context);
                return 2;
            }
            why = "-";
            if (name == "Start") {
                if (main::game.isSuspended()) {
                    if (!openConfirmDialog(context, 1, context.translate(TopRoot, "Do you abandon the race?"))) { return 2; }
                }
                why = main::menu::MUtility::GetFormatString("@synth", "cb:start");
                if (why == "") {
                    if (main::game.isSuspended()) { main::game.abandonRace(); }
                }
            }
            if (name == "Continue") { why = main::menu::MUtility::GetFormatString("@synth", "cb:resume"); }
            if (why == "-") { return 0; }
            if (why != "") {
                main::sound.play("disable");
                Pane::note.text = why;
                Pane::prize.text = "";
                return 2;
            }
            code = main::menu::MUtility::GetFormatString("@synth", "cb:code");
            if (isChampionship(code)) { return vspecEnter(context, code, ChampMenu); }
            main::sound.play("ok");
            list = main::menu::MUtility::GetFormatString("@synth", "cb:list");
            if (!EventData.defined(list)) {
                EventData.defineStatic(list, [EventData::BeginnerHallEvents[0], EventInfo(code)]);
            }
            while (main::game.menuRef() != nil) { main::game.menuPop(); }
            main::game.menuPush(TopRoot.name);
            main::game.menuPush("Championship");
            main::game.menuPush("hall.swf");
            main::game.menuPush(list);
            main::game.menuPush("0");
            start_page(context, EventCourseRoot);
            return 2;
        )"),
        FunctionText("vspecOpen", { "context" }, R"(
            car = main::game.garage.riding_car;
            car.updateCurrentStatus();
            main::menu::MUtility::GetFormatString("@synth", "cb:car|" + car.getCarLabel() + "|" + car.getCurrentPower().toString() + "|" + car.getCurrentWeight().toString() +
                "|" + car.getOdometer("%.1t%s") + "|" + car.getOilLifeRate().toString());
            main::sound.play("ok");
            start_page(context, ChampSeasons);
            return 1;
        )") };
    const Lines seasons{
        FunctionText("onInitialize", { "context" }, R"(
            enterPage(context, ChampSeasons, "Championships", 1);
            cur = main::menu::MUtility::GetFormatString("@synth", "cb:slotsync");
            Pane::help2.text = main::menu::MUtility::GetFormatString("@synth", "xp:rewards");
            Pane::help2.adjustScale();
            Pane::help.adjustScale();
            photo = Pane::photo;
            photo.from_disk = 1;
            photo.cache = 0;
            photo.image_path = "piece/labo_bg/pa_bg08.img";
            photo.doInitialize(context);
            photo.visible = 1;
            vspecCards(context);
            main::menu::MUtility::GetFormatString("@synth", "cb:slotat|0");
            vspecDetail(context, cur);
            ChampSeasons.setFocus(Pane::Cards["Slot" + cur]);
            vspecXpSee(context);
        )"),
        FunctionText("onFinalize", { "context" }, R"(
            leavePage(context, ChampSeasons);
        )"),
        // the d-pad: up and down the list, right to the season's buttons, left back to it; R2 on the list deletes too
        FunctionText("onKeyPress", { "context", "event" }, R"(
            w = ChampSeasons.getFocusedWidget();
            if (w == nil) { return 0; }
            i = main::menu::MUtility::GetFormatString("@synth", "cb:slotat");
            row = w.name.substr(0, 4) == "Slot";
            key = event.keysym;
            to = nil;
            if (key == 65362) { if (row) { if (i.toInt() > 1) { to = Pane::Cards["Slot" + (i.toInt() - 1).toString()]; } } }
            if (key == 65364) { if (row) { if (i.toInt() < 8) { to = Pane::Cards["Slot" + (i.toInt() + 1).toString()]; } } }
            if (key == 65361) {
                if (w.name == "Open") { to = Pane::Cards["Slot" + i]; }
                if (w.name == "Delete") { to = Pane::Open; }
            }
            if (key == 65363) {
                if (row) { to = Pane::Open; }
                if (w.name == "Open") { if (Pane::Delete.visible) { to = Pane::Delete; } }
            }
            if (to != nil) {
                main::sound.play("cursor");
                ChampSeasons.setFocus(to);
                if (to.name.substr(0, 4) == "Slot") { vspecDetail(context, to.name.substr(4)); }
                Pane::Cards["Slot" + main::menu::MUtility::GetFormatString("@synth", "cb:slotat")]["mark"].visible = to.name.substr(0, 4) != "Slot";
                return 2;
            }
            if (key == 65361) { return 2; }
            if (key == 65362) { return 2; }
            if (key == 65363) { return 2; }
            if (key == 65364) { return 2; }
            if (key == 65491) {
                if (Pane::Delete.visible) { vspecDelete(context); } else { main::sound.play("disable"); }
                return 2;
            }
            return 0;
        )"),
        FunctionText("onFocusEnter", { "context", "event" }, R"(
            if (event.widget.name.substr(0, 4) == "Slot") { vspecDetail(context, event.widget.name.substr(4)); }
            return 0;
        )"),
        FunctionText("vspecDelete", { "context" }, R"(
            i = main::menu::MUtility::GetFormatString("@synth", "cb:slotat");
            main::sound.play("ok");
            q = "Delete Season " + i + ", " + main::menu::MUtility::GetFormatString("@synth", "cb:slot|" + i + "|title") + "?  Its results will be lost.";
            if (openConfirmDialog(context, 1, q)) {
                main::menu::MUtility::GetFormatString("@synth", "cb:delslot|" + i);
                vspecCards(context);
                main::menu::MUtility::GetFormatString("@synth", "cb:slotat|0");
                vspecDetail(context, i);
                ChampSeasons.setFocus(Pane::Cards["Slot" + i]);
                Pane::Cards["Slot" + i]["mark"].visible = 0;
            }
        )"),
        FunctionText("vspecPicture", { "context", "face", "path" }, R"(
            face.visible = 0;
            if (path != "") {
                face.from_disk = 1;
                face.cache = 0;
                face.image_path = path;
                face.doInitialize(context);
                face.visible = 1;
            }
        )"),
        FunctionText("vspecDetail", { "context", "i" }, R"(
            if (main::menu::MUtility::GetFormatString("@synth", "cb:slotat") == i) { return 0; }
            main::menu::MUtility::GetFormatString("@synth", "cb:slotat|" + i);
            S = "cb:slot|" + i + "|";
            D = Pane::Detail;
            F = Pane::Detail["Full"];
            D["detail_titletext"].text = "Season " + i;
            flyer = main::menu::MUtility::GetFormatString("@synth", S + "flyer");
            F.visible = flyer != "";
            D["Blank"].visible = flyer == "";
            Pane::Delete.visible = flyer != "";
            if (flyer == "") {
                Pane::Open["label"].text = "New Season";
                Pane::Open.tooltip_key = "Start a new season here.";
                Pane::Open.x = 382.0;
                return 0;
            }
            Pane::Open["label"].text = "Continue";
            Pane::Open.tooltip_key = "Continue or change this season.";
            Pane::Open.x = 302.0;
            vspecPicture(context, F["flyer"], "piece/event_flyer/" + flyer + ".img");
            F["title"].text = main::menu::MUtility::GetFormatString("@synth", S + "title");
            F["title"].adjustScale();
            F["detail"].text = main::menu::MUtility::GetFormatString("@synth", S + "detail");
            F["detail"].adjustScale();
            F["detail2"].text = main::menu::MUtility::GetFormatString("@synth", S + "detail2");
            F["detail2"].adjustScale();
            F["prizecar"].text = main::menu::MUtility::GetFormatString("@synth", S + "prize");
            F["prizecar"].adjustScale();
            F["status"].text = main::menu::MUtility::GetFormatString("@synth", S + "status");
            prog = main::menu::MUtility::GetFormatString("@synth", S + "prog").toInt();
            F["prog_fill"].visible = prog > 0;
            F["prog_fill"].w = 308 * prog / 1000 + 0.0;
            r = 1;
            while (r <= 10) {
                n = r.toString();
                c = main::menu::MUtility::GetFormatString("@synth", S + "track" + n);
                F["plate" + n].visible = c != "";
                F["any" + n].visible = c == "random";
                if (c == "random") { c = ""; }
                if (c != "") { c = "piece/crs_logo/" + c + ".img"; }
                vspecPicture(context, F["logo" + n], c);
                r = r + 1;
            }
            return 0;
        )"),
        FunctionText("vspecCards", { "context" }, R"(
            i = 1;
            while (i <= 8) {
                card = Pane::Cards["Slot" + i.toString()];
                S = "cb:slot|" + i.toString() + "|";
                card["num"].text = i.toString();
                card["title"].text = main::menu::MUtility::GetFormatString("@synth", S + "title");
                card["title"].adjustScale();
                card["detail"].text = main::menu::MUtility::GetFormatString("@synth", S + "detail");
                card["status"].text = main::menu::MUtility::GetFormatString("@synth", S + "status");
                card["status"].adjustScale();
                card.tooltip_key = "Start a new season here.";
                if (main::menu::MUtility::GetFormatString("@synth", S + "flyer") != "") { card.tooltip_key = "Continue or change this season."; }
                i = i + 1;
            }
        )"),
        FunctionText("onActivate", { "context", "event" }, R"(
            name = event.widget.name;
            if (name == "Delete") {
                vspecDelete(context);
                return 2;
            }
            i = "";
            if (name == "Open") { i = main::menu::MUtility::GetFormatString("@synth", "cb:slotat"); }
            if (name.substr(0, 4) == "Slot") { i = name.substr(4); }
            if (i == "") { return 0; }
            main::sound.play("ok");
            main::menu::MUtility::GetFormatString("@synth", "cb:useslot|" + i);
            start_page(context, ChampMenu);
            return 2;
        )"),
        FunctionText("onCancel", { "context" }, R"(
            main::sound.play("cancel");
            w = ChampSeasons.getFocusedWidget();
            if (w != nil) {
                if (w.name.substr(0, 4) != "Slot") {
                    i = main::menu::MUtility::GetFormatString("@synth", "cb:slotat");
                    ChampSeasons.setFocus(Pane::Cards["Slot" + i]);
                    Pane::Cards["Slot" + i]["mark"].visible = 0;
                    return 2;
                }
            }
            TopRoot["onStart"](context);
            start_page(context, TopRoot);
            return 2;
        )") };
    const Lines place{
        FunctionText("onActivate", { "context", "event", "object" }, R"(
            if (!sureNoSuspended(context, 1)) { return 2; }
            if (!sureNoOpenModel(context)) { return 2; }
            if (!sureNoTestCar(context)) { return 2; }
            if (!sureRiding(context)) { return 2; }
            ChampMenu::vspecOpen(context);
            return 2;
        )"),
        FunctionText("onEnter", { "context" }, R"(on_enter(context, Championship); return 1;)"),
        FunctionText("onLeave", { "context" }, R"(on_leave(context, Championship); return 1;)") };
    std::string now = d;
    if (!AddFunctions(now, { "GTmodeProject", "ChampMenu" }, With(page, XpFunctions("ChampMenu", "")), true, { "GTmodeProject", "WheelPopup" }) ||
        !AddFunctions(now, { "GTmodeProject", "ChampSeasons" }, With(seasons, XpFunctions("ChampSeasons", R"(
            Pane::lvnum.text = "Lv " + main::menu::MUtility::GetFormatString("@synth", "xp:slevel");
            Pane::lvxp.text = main::menu::MUtility::GetFormatString("@synth", "xp:sneed");
            Pane::lvxp.adjustScale();
            pct = main::menu::MUtility::GetFormatString("@synth", "xp:spct").toInt();
            if (pct < 15) { pct = 15; }
            Pane::xpfill.w = 166 * pct / 1000 + 0.0;
            )")), true, { "GTmodeProject", "WheelPopup" }))
        return false;
    // the entry rules' popup
    const Lines rules{
        FunctionText("onInitialize", { "context" }, R"(
            vspecShow(context);
            ChampRules.setFocus(Pane::Type);
            Pane.actor = main::menu::MMoveActor(Pane, Pane.x + 0.0, 480.0);
            Pane.actor.ratio = 0.25;
            Pane.actor.out = 1;
            Pane.actor.warp();
            Pane.actor.out = 0;
        )"),
        FunctionText("onCancel", { "context" }, R"(
            main::sound.play("cancel");
            context.closePage(ChampRules);
            ChampMenu::vspecShow(context, "");
            return 2;
        )"),
        FunctionText("onActivate", { "context", "event" }, R"(
            if (event.widget.name != "Done") { return 0; }
            main::sound.play("ok");
            context.closePage(ChampRules);
            ChampMenu::vspecShow(context, "");
            return 2;
        )"),
        FunctionText("vspecFill", { "context", "name" }, R"(
            om = Pane[name];
            vbox = om["popup"]["vbox"];
            vbox.clearWindow(context);
            cur = main::menu::MUtility::GetFormatString("@synth", "cb:index|" + name);
            index = 0;
            i = 0;
            t = main::menu::MUtility::GetFormatString("@synth", "cb:item|" + name + "|0");
            while (t != "") {
                item = hidden::Item.doCopy();
                item["label"].text = ChampMenu::vspecItem(context, name, t);
                item["label"].adjustScale();
                vbox.appendChild(context, item);
                if (i.toString() == cur) { index = i; }
                i = i + 1;
                t = main::menu::MUtility::GetFormatString("@synth", "cb:item|" + name + "|" + i.toString());
            }
            om.applyAppend(context);
            om.setIndex(context, index);
        )"),
        FunctionText("vspecShow", { "context" }, R"(
            vspecFill(context, "Cat");
            vspecFill(context, "Type");
            vspecFill(context, "Era");
            vspecFill(context, "Maker");
            vspecFill(context, "Country");
            vspecFill(context, "Power");
            vspecFill(context, "Drive");
            vspecFill(context, "Asp");
        )"),
        FunctionText("vspecPick", { "context", "name", "index" }, R"(
            main::menu::MUtility::GetFormatString("@synth", "cb:pick|" + name + "|" + index.toString());
            if (name == "Cat") { vspecFill(context, "Type"); }
        )") };
    if (!AddFunctions(now, { "GTmodeProject", "ChampRules" }, rules, true, { "GTmodeProject", "WheelPopup" }))
        return false;
    for (const ChampRow& row : kChampRight)
        if (!AddFunctions(now, { "GTmodeProject", "ChampRules", "Pane", row.name },
                { FunctionText("onValueChanged", { "context", "index" }, (std::string("ChampRules::vspecPick(context, \"") + row.name + "\", index);").c_str()) }, true,
                { "GTmodeProject", "WheelPopup" }))
            return false;
    std::vector<const char*> names;
    for (const ChampRow& row : kChampSeason)
        if (strcmp(row.name, "Slot")) // (the save slot is picked on the Seasons page)
            names.push_back(row.name);
    for (const char* name : names)
        if (!AddFunctions(now, { "GTmodeProject", "ChampMenu", "Pane", (!strncmp(name, "Round", 5) && isdigit(uint8_t(name[5]))) || !strcmp(name, "Rounds") || !strcmp(name, "Theme") ? "Cal" : "Side", name },
                { FunctionText("onValueChanged", { "context", "index" }, (std::string("ChampMenu::vspecPick(context, \"") + name + "\", index);").c_str()) }, true,
                { "GTmodeProject", "WheelPopup" }))
            return false;
    // GT4's own course screen, opened for a round: a course picked goes to the round; L1/R1 the map's other groups
    if (!InsertText(now, "onActivate", " selected\n|lasvegas", 0, { { "context", 0 }, { "event", 1 }, { "object", 2 } }, R"(
            mine = 0;
            if (main::game.menuRef(1) == "ChampRound") { mine = 1; }
            if (main::game.menuRef(1) == "SynthCourse") { mine = 2; }
            if (mine > 0) {
                it = CourseEntryRoot.getFocusedWidget();
                if (it == nil) { return 2; }
                j = it["ScrollBox"]["SelectBox"].index;
                code = it["name" + j.toString()];
                if (mine == 1) { why = main::menu::MUtility::GetFormatString("@synth", "cb:setcourse|" + code); }
                if (mine == 2) { why = main::menu::MUtility::GetFormatString("@synth", "setcourse|" + code); }
                if (why != "") { main::sound.play("disable"); return 2; }
                main::sound.play("ok");
                while (main::game.menuRef() != nil) { main::game.menuPop(); }
                if (mine == 1) { start_page(context, ChampMenu); }
                if (mine == 2) { start_page(context, SynthMenu); }
                return 2;
            }
        )") ||
        !InsertText(now, "start_course_menu", "reselect ", 0, { { "context", 0 } }, R"(
            mine = 0;
            if (main::game.menuRef(1) == "ChampRound") { mine = 1; }
            if (main::game.menuRef(1) == "SynthCourse") { mine = 2; }
            if (mine > 0) {
                g = main::game.menuRef();
                c = main::menu::MUtility::GetFormatString("@synth", "cb:roundcode|" + g);
                if (mine == 2) {
                    c = main::menu::MUtility::GetFormatString("@synth", "coursecode");
                    if (main::menu::MUtility::GetFormatString("@synth", "cb:catof|" + c) != g) { c = ""; }
                }
                if (last_select_course != c) { last_select_course = c; }
                if (c == "") { last_select_course = nil; }
                CourseEntryRoot::VspecL2.text = main::menu::MUtility::GetFormatString("@synth", "cb:cathint|" + g + "|-1");
                CourseEntryRoot::VspecR2.text = main::menu::MUtility::GetFormatString("@synth", "cb:cathint|" + g + "|1");
                CourseEntryRoot::VspecL2.visible = 1;
                CourseEntryRoot::VspecR2.visible = 1;
            }
            if (mine == 0) {
                CourseEntryRoot::VspecL2.visible = 0;
                CourseEntryRoot::VspecR2.visible = 0;
            }
        )") ||
        // the course the page opens on (a round's own, or the last one picked) gets the focus, but the row of courses still had its
        // place at the first: right went to the second course, and left off the row, onto Normal/Reverse, where the game crashed
        !InsertText(now, "openCB", "hasRidingCar", 0, { { "context", 0 } }, R"(
            it = CourseEntryRoot.getFocusedWidget();
            row = CourseEntryRoot::CourseList::SelectBox;
            if (it != nil) {
                i = 0;
                while (i < row.countChild()) {
                    if (row.getChild(i).name == it.name) { if (row.index != i) { row.index = i; } }
                    i = i + 1;
                }
            }
        )") ||
        !InsertText(now, "onCancel", "set_last_focus|init_mode", 0, { { "context", 0 } }, R"(
            if (main::game.menuRef(1) == "ChampRound") {
                if (menu_mode == 0) {
                    main::sound.play("cancel");
                    while (main::game.menuRef() != nil) { main::game.menuPop(); }
                    start_page(context, ChampMenu);
                    return 2;
                }
            }
            if (main::game.menuRef(1) == "SynthCourse") {
                if (menu_mode == 0) {
                    main::sound.play("cancel");
                    while (main::game.menuRef() != nil) { main::game.menuPop(); }
                    start_page(context, SynthMenu);
                    return 2;
                }
            }
        )") ||
        !InsertText(now, "onInitialize", "image/gtmode/course/bg_", 0, { { "context", 0 } }, R"(
            if (main::menu::MUtility::GetFormatString("@synth", "specii") == "1") {
                have = 0;
                i = 0;
                while (i < EventData::RealCircuitList.size) {
                    if (EventData::RealCircuitList[i][0] == "tt_valencia") { have = 1; }
                    i = i + 1;
                }
                if (have == 0) { EventData::RealCircuitList.push(["tt_valencia", nil]); }
            }
        )") ||
        !InsertText(now, "onKeyPress", "keysym|CourseEntryRoot", 0, { { "context", 0 }, { "event", 1 } }, R"(
            mine = 0;
            if (main::game.menuRef(1) == "ChampRound") { mine = 1; }
            if (main::game.menuRef(1) == "SynthCourse") { mine = 2; }
            if (mine > 0) {
                k = event.keysym;
                step = 0;
                if (k == 65481) { step = 0 - 1; }
                if (k == 65491) { step = 1; }
                if (step != 0) {
                    main::sound.play("ok");
                    cat = main::menu::MUtility::GetFormatString("@synth", "cb:nextcat|" + main::game.menuRef() + "|" + step.toString());
                    main::game.menuPop();
                    main::game.menuPush(cat);
                    start_page(context, CourseEntryRoot);
                    return 2;
                }
            }
        )"))
        return false;
    if (
        !AddFunctions(now, { "GTmodeProject", "TopRoot", "ScrollWindow", "clip", "space", "Championship" }, place, true,
            { "GTmodeProject", "TopRoot", "ScrollWindow", "clip", "space", "ProfessionalHall" }) ||
        !InsertText(now, "onCancel", "init_mode|EventHallRoot", 0, { { "context", 0 } }, R"(
            if (main::menu::MUtility::GetFormatString("@synth", "cb:is|" + main::game.menuRef(1)) == "1") {
                if (menu_mode == 0) {
                    main::sound.play("cancel");
                    while (main::game.menuRef() != nil) { main::game.menuPop(); }
                    TopRoot["onStart"](context);
                    start_page(context, TopRoot);
                    return 2;
                }
            }
        )"))
        return false;
    // GT Mode normally sends all suspended championships to the map. Only change the
    // destination for an exit to this builder. On a fresh boot keep the normal map.
    Function load;
    if (!Find(now, "onLoad", "makeEntitledPresentListByProject", load))
        return false;
    const size_t afterMap = After(now, load, kVariablePush, Path({ "TopRoot" }, 18), kPop);
    if (afterMap >= load.list.size() || !InsertText(now, "onLoad", "makeEntitledPresentListByProject", afterMap, { { "page", 16 } }, R"(
        if (main::game.major_menu_page == ChampMenu.name) {
            page = ChampMenu;
            main::game.major_menu_page = "";
        }
    )"))
        return false;
    // Resuming a suspended series normally forces the hall's page, even after loading our stack.
    Function resume;
    if (!Find(now, "sureNoSuspended", "loadMenuStack", resume))
        return false;
    const size_t afterPage = After(now, resume, kAttributePush, Text("major_menu_page"), kPop);
    if (afterPage >= resume.list.size() || !InsertText(now, "sureNoSuspended", "loadMenuStack", afterPage, {}, R"(
        if (main::game.menuRef() == "ChampMenu") { main::game.major_menu_page = ChampMenu.name; }
    )"))
        return false;
    d.swap(now);
    return true;
}

// The Event Synthesizer (src/hal/vspec_synth.cpp): one race of your own making, a page of its own in the Championship Builder's
// look. On the left the course, as a card with GT4's own picture and logo (changed on GT4's own course screen, or Random), and the
// car you are in. On the right, how the race is run. Start Race enters the generated race directly.
const ChampRow kSynthRows[] = { { "Laps", "Laps", "Number of laps." },
    { "Level", "Difficulty", "Rival pace." },
    { "Field", "Rivals", "Rivals like your car, or any class." },
    { "Cars", "Cars", "Cars in the race, yours included." },
    { "Grid", "Start type", "Rolling or standing start." } };
constexpr int kSynthDrop = 152;
bool SynthLayout(std::string& t)
{
    namespace m = menu_text;
    const auto round = [](const char* name, int x, int y, int w, int h, const char* colour) {
        return m::Frame(m::Name(name) + m::Rect(x, y, w, h) + m::Color({ colour }), { DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_L1", DW "4R_R1", DW "4R_L2", DW "4R_R2" }, 4, 4);
    };
    const auto title = [](const char* name, int x, int y, int w, const char* words) {
        return m::Frame(m::Name(std::string(name) + "_title") + m::Rect(x, y, w, 20) + m::Color({ "41 34 29 255" }),
                   { DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_L1", DW "4R_R1", DW "4R_A", DW "4R_A" }, 4, 4) +
            m::Node("TextFace", m::Name(std::string(name) + "_titletext") + m::Rect(x, y + 2, w, 18) +
                " text_color RGBA {121 121 127 255}\n font string {\"hm_16\"}\n scale_x digit {0.875}\n scale_y digit {0.875}\n" + m::Words(words));
    };
    const auto text = [](const std::string& name, int x, int y, int w, int h, int align, const char* colour, double scale) {
        return m::Node("TextFace", m::Name(name) + m::Rect(x, y, w, h) + " text_color RGBA {" + colour + "}\n font string {\"hm_16\"}\n align digit {" + std::to_string(align) +
            "}\n scale_x digit {" + std::to_string(scale) + "}\n scale_y digit {" + std::to_string(scale) + "}\n");
    };
    Lines in{ m::Node("ImageFace", m::Name("bg0") + m::Color({ "120 120 120 255" }) + " image_path string {\"image/option/opt_bg_4.png\"}\n"),
        m::Node("ImageFace", m::Name("photo") + m::Rect(0, 0, 640, 480) + " visible digit {0}\n" + m::Color({ "255 255 255 255" })),
        m::ColorFace("lift", m::Rect(0, 0, 640, 480), { "255 255 255 46", "255 255 255 46", "255 255 255 20", "255 255 255 20" }),
        m::ColorFace("shade", m::Rect(0, 300, 640, 180), { "0 0 0 0", "0 0 0 0", "0 0 0 90", "0 0 0 90" }),
        m::ColorFace("band", m::Rect(0, 54, 640, 36), { "0 0 0 150", "0 0 0 150", "0 0 0 110", "0 0 0 110" }),
        m::ColorFace("rule", m::Rect(0, 89, 640, 1), { "184 132 46 200", "184 132 46 200", "184 132 46 200", "184 132 46 200" }),
        text("summary", 18, 56, 456, 16, 3, "235 235 235 255", 0.85), text("prize", 18, 72, 456, 16, 3, "255 210 120 255", 0.8),
        text("note", 18, 72, 456, 16, 3, "255 130 110 255", 0.8) };

    // the course, a card on the left: GT4's own picture of it, its logo on a plate, its name on a band
    const int lx = 16, lw = 348, cy = 96, ch = 192, ph = 116; // (the course's logo, large on a light panel: GT4's course pictures are in the course screen's own pack)
    Lines left{ round("course_shadow", lx + 3, cy + 3, lw, ch, "0 0 0 140"), round("course_back", lx, cy, lw, ch, "10 10 14 200"),
        m::ColorFace("plate", m::Rect(lx + 6, cy + 6, lw - 12, ph - 6), { "255 255 255 110", "255 255 255 110", "255 255 255 70", "255 255 255 70" }),
        m::Node("ImageFace", m::Name("logo") + m::Rect(lx + (lw - 210) / 2, cy + 10, 210, 100) + " visible digit {0}\n" + m::Color({ "255 255 255 255" })),
        text("random", lx, cy + 14, lw, 60, 4, "235 235 240 255", 1.6), text("random2", lx, cy + 72, lw, 20, 4, "200 200 206 255", 0.8),
        m::ColorFace("course_rule", m::Rect(lx, cy + ph + 4, lw, 1), { "184 132 46 200", "184 132 46 200", "184 132 46 200", "184 132 46 200" }),
        text("name", lx + 12, cy + ph + 10, lw - 24, 20, 3, "255 255 255 255", 0.95), text("kind", lx + 12, cy + ph + 32, lw - 24, 16, 3, "205 205 210 255", 0.75),
        text("kind2", lx + 12, cy + ph + 50, lw - 24, 16, 3, "255 210 120 255", 0.75),
        m::Button("Course", "Change Course...", "Choose the course.  L2/R2: course group.", lx, cy + ch + 6, 222),
        m::Button("Random", "Random", "A random course.", lx + 228, cy + ch + 6, lw - 228),
        // the car you are in, and your driver level as on the Seasons page: the badge, the XP bar (the script sets the fill's width) and the XP
        m::Node("Composite", m::Name("CarCard") + m::Rect(lx, cy + ch + 46, lw, 56) +
            m::Children({ round("car_shadow", 3, 3, lw, 56, "0 0 0 110"), round("car_back", 0, 0, lw, 56, "10 10 14 115"), title("car", 0, 0, lw, "Your Car"),
                text("cname", 10, 20, 204, 17, 3, "240 240 240 255", 0.85), text("spec", 218, 20, lw - 228, 17, 5, "200 200 206 255", 0.75),
                text("xpgot", 232, 2, lw - 242, 17, 5, "140 220 120 255", 0.75),
                round("lvframe", 10, 37, 44, 17, "184 132 46 230"), round("lvback", 11, 38, 42, 15, "14 12 10 240"),
                m::Node("TextFace", m::Name("lvnum") + m::Rect(11, 38, 42, 15) + " text_color RGBA {255 210 120 255}\n font string {\"hm_16\"}\n align digit {4}\n scale_x digit {0.7}\n scale_y digit {0.7}\n"),
                round("xptrack", 60, 41, 160, 10, "0 0 0 190"),
                m::ColorFace("xpfill", m::Rect(62, 43, 156, 6), { "255 222 140 255", "255 222 140 255", "196 140 52 255", "196 140 52 255" }),
                text("lvxp", 226, 38, lw - 236, 16, 5, "235 235 235 255", 0.7) })),
        m::Button("Garage", "Garage...", "Change car. Rivals are matched to it.", lx, cy + ch + 106, lw) };
    Silver(left);
    in.push_back(m::Node("Composite", m::Name("Left") + m::Rect(0, 0, 640, 480) + m::Children(left)));

    // how the race is run, a box on the right, and what the rivals will be
    const int rx = 372, rw = 252, ry = 96, row = 38, rows = int(std::size(kSynthRows));
    Lines right{ round("race_shadow", rx + 3, ry + 3, rw, 20 + rows * row + 6, "0 0 0 110"), round("race_back", rx, ry, rw, 20 + rows * row + 6, "10 10 14 115"),
        title("race", rx, ry, rw, "The Race") };
    int yy = ry + 24, k = 0;
    for (const ChampRow& r : kSynthRows)
    {
        right.push_back(m::ColorFace((std::string(r.name) + "_bg").c_str(), m::Rect(rx + 4, yy, rw - 8, row - 4), { k++ & 1 ? "255 255 255 16" : "255 255 255 30" }));
        right.push_back(m::Node("TextFace", m::Name(std::string(r.name) + "_label") + m::Rect(rx + 10, yy + 5, rw - kSynthDrop - 18, 24) +
            " text_color RGBA {228 228 232 255}\n font string {\"hm_16\"}\n align digit {3}\n scale_x digit {0.8}\n scale_y digit {0.85}\n" + m::Words(r.words)));
        right.push_back(ChampDrop(r, rx + rw - kSynthDrop - 8, yy + 5, kSynthDrop));
        yy += row;
    }
    const int vy = ry + 20 + rows * row + 16;
    right.push_back(round("rivals_shadow", rx + 3, vy + 3, rw, 92, "0 0 0 110"));
    right.push_back(round("rivals_back", rx, vy, rw, 92, "10 10 14 115"));
    right.push_back(title("rivals", rx, vy, rw, "Your Rivals"));
    right.push_back(text("rivals1", rx + 10, vy + 24, rw - 20, 17, 3, "240 240 240 255", 0.8));
    right.push_back(text("rivals2", rx + 10, vy + 44, rw - 20, 17, 3, "200 200 206 255", 0.75));
    right.push_back(text("rivals3", rx + 10, vy + 64, rw - 20, 17, 3, "255 210 120 255", 0.75));
    Silver(right);
    in.push_back(m::Node("Composite", m::Name("Right") + m::Rect(0, 0, 640, 480) + m::Children(right)));

    in.push_back(m::Button("Start", "Start Race", "Go to the race.", 488, 56, 136));
    in.push_back(XpCard(168));
    Lines page{ m::Node("Composite", m::Name("Pane") + m::Rect(0, 0, 640, 480) + m::Children(in)),
        m::Node("Composite", m::Name("hidden") + " visible digit {0}\n" + m::Rect(0, 0, 640, 480) + m::Children({ ChampItem("Item", kSynthDrop) })) };

    // its place on the map, between the Replay Theater, Japan and the Professional Events, a hall of the game's own. For the
    // d-pad and stick it takes the Replay Theater's grid cell, (1120, 640), under Japan's, as its picture is; the Replay Theater
    // goes to the free cell left of Japan's, (992, 544). (In the free cell itself, only left from Japan and up from the
    // Beginner Events found it: down from Japan, the way its picture lies, went past it to the Replay Theater.)
    const std::string place = Node("Composite", Box("Synthesizer", "1072 788 80 134", "can_focus digit {1}\nnavigate_source region {48 -148 112 -84}\nnavigate_target region {48 -148 112 -84}\ntooltip digit {1}\nhas_script digit {1}\n"
        "tooltip_key string {\"Event Synthesizer\"}\n" +
        Children({ Node("TextFace", Box("label", "-44 86 168 46", "text_color RGBA {50 50 53 255}\nfont string {\"hm_16\"}\nalign digit {1}\nscale_x digit {0.9}\nscale_y digit {0.95}\ntext string {\"Event Synthesizer\"}\n")),
            MapFace(g_mapSynth, { "-10 0 100 81.82", "", 25 }, { "-10 0 100 81.82", "image/gtmode/map/hall_M.mdl", 30, "120 160 215", "150 200 255" }) })));
    std::string now = t;
    const size_t replay = now.find("name string {\"ReplayTheater\"}");
    for (const char* which : { "navigate_source region {203 -174 267 -110}", "navigate_target region {203 -174 267 -110}" })
    {
        const size_t at = replay == std::string::npos ? replay : now.find(which, replay);
        if (at == std::string::npos || at - replay > 400)
            return false;
        now.replace(at + 23, strlen(which) - 23, "{75 -270 139 -206}");
    }
    if (!AddChild(now, { "TopRoot", "space" }, place) ||
        !AddPage(now, "RootWindow {\nname string {\"SynthMenu\"}\nhas_script digit {1}\n" + Children(page) + "bgm string {\"keep\"}\n}\n"))
        return false;
    t.swap(now);
    return true;
}
bool Synth(std::string& d)
{
    const Lines page{ SynthEntry(),
        FunctionText("onInitialize", { "context" }, R"(
            Pane::note.text = "";
            car = main::game.garage.riding_car;
            car.updateCurrentStatus();
            main::menu::MUtility::GetFormatString("@synth", "car|" + car.getCarLabel() + "|" + car.getCurrentPower().toString() + "|" + car.getCurrentWeight().toString());
            enterPage(context, SynthMenu, "Event Synthesizer", 1);
            photo = Pane::photo;
            photo.from_disk = 1;
            photo.cache = 0;
            photo.image_path = "piece/labo_bg/pa_bg15.img";
            photo.doInitialize(context);
            photo.visible = 1;
            vspecShow(context, "");
            SynthMenu.setFocus(Pane::Start);
            if (main::menu::MUtility::GetFormatString("@synth", "editing") == "1") { SynthMenu.setFocus(Pane::Left::Course); }
            vspecSlide(Pane::Left, -380, 0);
            vspecSlide(Pane::Right, 280, 0);
            vspecXpSee(context);
        )"),
        FunctionText("onFinalize", { "context" }, R"(
            leavePage(context, SynthMenu);
        )"),
        FunctionText("onCancel", { "context" }, R"(
            main::sound.play("cancel");
            TopRoot["onStart"](context);
            start_page(context, TopRoot);
            return 2;
        )"),
        FunctionText("onKeyPress", { "context", "event" }, R"(
            d = "";
            if (event.keysym == 65361) { d = "l"; }
            if (event.keysym == 65363) { d = "r"; }
            if (event.keysym == 65362) { d = "u"; }
            if (event.keysym == 65364) { d = "d"; }
            if (d == "") { return 0; }
            w = SynthMenu.getFocusedWidget();
            if (w == nil) { return 0; }
            t = main::menu::MUtility::GetFormatString("@synth", "nav|" + w.name + "|" + d);
            if (t == "") { return 0; }
            if (t == "-") { return 2; }
            main::sound.play("cursor");
            p = t.substr(0, 1);
            t = t.substr(2);
            if (p == "L") { SynthMenu.setFocus(Pane::Left[t]); }
            if (p == "R") { SynthMenu.setFocus(Pane::Right[t]); }
            if (p == "P") { SynthMenu.setFocus(Pane::Start); }
            return 2;
        )"),
        // No slide: a slide that sometimes stopped part-way left the panels ~10% off the screen.
        // (No comments inside script text: the compiler rejects them.)
        FunctionText("vspecSlide", { "w", "dx", "dy" }, R"(
            w.x = 0.0;
            w.y = 0.0;
        )"),
        FunctionText("vspecName", { "context", "t" }, R"(
            if (t == "") { return "Random"; }
            if (t == "lasvegas") { return "Las Vegas Drag Strip"; }
            if (t == "sarthe24") { return context.translate(GTmodeProject, "CourseNameCaption", t) + " - 24 Hours"; }
            if (t == "sarthe_old24") { return context.translate(GTmodeProject, "CourseNameCaption", t) + " - 24 Hours"; }
            return context.translate(GTmodeProject, "CourseNameCaption", t);
        )"),
        FunctionText("vspecFill", { "context", "name" }, R"(
            om = Pane::Right[name];
            vbox = om["popup"]["vbox"];
            vbox.clearWindow(context);
            cur = main::menu::MUtility::GetFormatString("@synth", "index|" + name);
            index = 0;
            i = 0;
            t = main::menu::MUtility::GetFormatString("@synth", "item|" + name + "|0");
            while (t != "") {
                item = hidden::Item.doCopy();
                item["label"].text = t;
                item["label"].adjustScale();
                vbox.appendChild(context, item);
                if (i.toString() == cur) { index = i; }
                i = i + 1;
                t = main::menu::MUtility::GetFormatString("@synth", "item|" + name + "|" + i.toString());
            }
            om.applyAppend(context);
            om.setIndex(context, index);
        )"),
        FunctionText("vspecCourse", { "context" }, R"(
            code = main::menu::MUtility::GetFormatString("@synth", "coursecode");
            L = Pane::Left;
            L["name"].text = vspecName(context, code);
            if (code == "") { L["name"].text = "A course drawn for you"; }
            L["name"].adjustScale();
            L["kind"].text = main::menu::MUtility::GetFormatString("@synth", "coursekind");
            L["kind"].adjustScale();
            L["kind2"].text = main::menu::MUtility::GetFormatString("@synth", "coursekind2");
            L["logo"].visible = 0;
            L["plate"].visible = 0;
            L["random"].text = "";
            L["random2"].text = "";
            if (code == "") {
                L["random"].text = "?";
                L["random2"].text = "Random";
                return;
            }
            L["logo"].from_disk = 1;
            L["logo"].cache = 0;
            L["logo"].image_path = "piece/crs_logo/" + code + ".img";
            L["logo"].doInitialize(context);
            L["logo"].visible = 1;
            L["plate"].visible = 1;
        )"),
        FunctionText("vspecShow", { "context", "skip" }, R"(
            if (skip != "Laps") { vspecFill(context, "Laps"); }
            if (skip != "Level") { vspecFill(context, "Level"); }
            if (skip != "Field") { vspecFill(context, "Field"); }
            if (skip != "Cars") { vspecFill(context, "Cars"); }
            if (skip != "Grid") { vspecFill(context, "Grid"); }
            vspecCourse(context);
            Pane::summary.text = main::menu::MUtility::GetFormatString("@synth", "summary");
            Pane::summary.adjustScale();
            Pane::prize.text = main::menu::MUtility::GetFormatString("@synth", "prize");
            Pane::Right::rivals1.text = main::menu::MUtility::GetFormatString("@synth", "rivals1");
            Pane::Right::rivals1.adjustScale();
            Pane::Right::rivals2.text = main::menu::MUtility::GetFormatString("@synth", "rivals2");
            Pane::Right::rivals2.adjustScale();
            Pane::Right::rivals3.text = main::menu::MUtility::GetFormatString("@synth", "rivals3");
            Pane::Right::rivals3.adjustScale();
            card = Pane::Left::CarCard;
            car = main::game.garage.riding_car;
            car.updateCurrentStatus();
            card["cname"].text = car.short_name;
            card["cname"].adjustScale();
            card["spec"].text = "%d%s".format(car.getCurrentPower(), main::menu::MUnit::GetUnitOfPower()) + "   " + car.getCurrentMs("%d%s");
            card["spec"].adjustScale();
            vspecLv(context);
            card["xpgot"].text = main::menu::MUtility::GetFormatString("@synth", "xp:last");
            card["xpgot"].adjustScale();
        )"),
        FunctionText("vspecPick", { "context", "name", "index" }, R"(
            main::menu::MUtility::GetFormatString("@synth", "pick|" + name + "|" + index.toString());
            Pane::note.text = "";
            vspecShow(context, name);
        )"),
        FunctionText("onActivate", { "context", "event" }, R"(
            name = event.widget.name;
            if (name == "Course") {
                main::sound.play("ok");
                cat = main::menu::MUtility::GetFormatString("@synth", "coursecat");
                if (cat == "") { cat = "RealCircuit"; }
                main::menu::MUtility::GetFormatString("@synth", "editing|1");
                while (main::game.menuRef() != nil) { main::game.menuPop(); }
                main::game.menuPush("SynthCourse");
                main::game.menuPush(cat);
                start_page(context, CourseEntryRoot);
                return 2;
            }
            if (name == "Random") {
                main::sound.play("ok");
                main::menu::MUtility::GetFormatString("@synth", "random");
                Pane::note.text = "";
                vspecShow(context, "");
                return 2;
            }
            if (name == "Garage") {
                if (!sureNoSuspended(context, 0)) { return 2; }
                manager = checkGameData(context, 0, nil);
                if (manager == nil) { return 2; }
                main::sound.play("ok");
                main::menu::MUtility::GetFormatString("@eligible", "off");
                GarageRoot::Synth.visible = 1;
                GarageRoot::resetCondition();
                GarageRoot::open(context);
                return 2;
            }
            if (name != "Start") { return 0; }
            why = main::menu::MUtility::GetFormatString("@synth", "start");
            if (why != "") {
                main::sound.play("disable");
                Pane::note.text = why;
                Pane::prize.text = "";
                return 2;
            }
            return vspecEnter(context, "am_zzsynthx_0001", SynthMenu);
        )") };
    // the map's place, as the halls' are
    const Lines place{
        FunctionText("onActivate", { "context", "event", "object" }, R"(
            if (!sureNoSuspended(context, 1)) { return 2; }
            if (!sureNoOpenModel(context)) { return 2; }
            if (!sureNoTestCar(context)) { return 2; }
            if (!sureRiding(context)) { return 2; }
            main::sound.play("ok");
            main::menu::MUtility::GetFormatString("@synth", "editing|0");
            start_page(context, SynthMenu);
            return 2;
        )"),
        FunctionText("onEnter", { "context" }, R"(on_enter(context, Synthesizer); return 1;)"),
        FunctionText("onLeave", { "context" }, R"(on_leave(context, Synthesizer); return 1;)") };
    std::string now = d;
    if (!AddFunctions(now, { "GTmodeProject", "SynthMenu" }, With(page, XpFunctions("SynthMenu", R"(
            card = Pane::Left::CarCard;
            card["lvnum"].text = "Lv " + main::menu::MUtility::GetFormatString("@synth", "xp:slevel");
            card["lvxp"].text = main::menu::MUtility::GetFormatString("@synth", "xp:sneed");
            card["lvxp"].adjustScale();
            pct = main::menu::MUtility::GetFormatString("@synth", "xp:spct").toInt();
            if (pct < 15) { pct = 15; }
            card["xpfill"].w = 156 * pct / 1000 + 0.0;
            )")), true, { "GTmodeProject", "WheelPopup" }))
        return false;
    for (const ChampRow& r : kSynthRows)
        if (!AddFunctions(now, { "GTmodeProject", "SynthMenu", "Pane", "Right", r.name },
                { FunctionText("onValueChanged", { "context", "index" }, (std::string("SynthMenu::vspecPick(context, \"") + r.name + "\", index);").c_str()) }, true,
                { "GTmodeProject", "WheelPopup" }))
            return false;
    if (
        !AddFunctions(now, { "GTmodeProject", "TopRoot", "ScrollWindow", "clip", "space", "Synthesizer" }, place, true,
            { "GTmodeProject", "TopRoot", "ScrollWindow", "clip", "space", "ProfessionalHall" }))
        return false;
    d.swap(now);
    return true;
}

// Z-tune's Auction (src/hal/auction.cpp, docs/AUCTION.md): its place on the World Map, a page of the week's six cars
// (AuctionMenu) and a page to bid on one (AuctionBid). Both are drawn with the showroom's pictures (BuyCarRoot.gpb:
// mUpdateContextPS2__virtual_53.cpp), for its car view and buttons; the panels are plain colour.
// Its own room (tools/auction_hall.py), lit warm, from above and a little from the sides
const char kAuctionHall[] = "image/gtmode/car/auction_bg.png", kAuctionEnv[] = "image/gtmode/car/env_auction.png";
bool g_auctionHall = false;
const char kAuctionCarFace[] = "view_angle digit {25}\n"
    "camera_trans [3] {\ndigit {0}\ndigit {0.98}\ndigit {9}\n}\ncamera_rotate [3] {\ndigit {-3}\ndigit {0}\ndigit {0}\n}\nworld_ambient RGBA {50 50 50 255}\n"
    "l0_pos [4] {\ndigit {0.58}\ndigit {0.58}\ndigit {0.58}\ndigit {0}\n}\nl0_amb RGBA {0 0 0 255}\nl0_dif RGBA {255 246 232 255}\nl0_spe RGBA {239 230 214 255}\n"
    "l1_enable digit {1}\nl1_pos [4] {\ndigit {0}\ndigit {0.894427}\ndigit {-0.2}\ndigit {0}\n}\nl1_amb RGBA {0 0 0 255}\nl1_dif RGBA {60 60 60 255}\nl1_spe RGBA {108 108 108 255}\n"
    "l2_enable digit {1}\nl2_pos [4] {\ndigit {-1}\ndigit {0}\ndigit {0}\ndigit {0}\n}\nl2_amb RGBA {0 0 0 255}\nl2_dif RGBA {216 200 184 255}\nl2_spe RGBA {198 184 168 255}\n";
// its own pictures (tools/auction_icons.py): the Bid and Walk away buttons in the showroom's pack, the list's gavel in
// the used car lots' (AuctionMenu is drawn with UsedCarRoot's pack))
const char kAuctionBidPicture[] = "image/gtmode/dealer/auction_bid.png", kAuctionLeavePicture[] = "image/gtmode/dealer/auction_leave.png", kAuctionJumpPicture[] = "image/gtmode/dealer/auction_jump.png",
    kAuctionSheet[] = "image/gtmode/dealer/auction_sheet.png", kAuctionTick[] = "image/gtmode/dealer/auction_tick.png", kAuctionCross[] = "image/gtmode/dealer/auction_cross.png",
    kAuctionEmblem[] = "image/gtmode/usedcar/auction.png", kUsedLotPack[] = "projects/gtmode/US/UsedCarRoot.gpb";
const char* const kAuctionBarPictures[2] = { "image/memcard/save_top_bar_1.png", "image/memcard/save_top_bar_2.png" };
const char kGetCarPack[] = "projects/gtmode/US/GetCarRoot.gpb";
bool g_auctionIcons = false, g_auctionEmblem = false, g_auctionBar = false;
bool AuctionLayout(std::string& t)
{
    namespace m = menu_text;
    const auto panel = [](const char* name, int x, int y, int w, int h, const char* colour) { return m::ColorFace(name, m::Rect(x, y, w, h), { colour, colour, colour, colour }); };
    const auto stamp = [](const char* name, const char* word, const char* colour) {
        return Node("TextFace", Box(name, "400 0 126 52", std::string("visible digit {0}\nrotate digit {-15}\ntext_color RGBA {") + colour +
            " 255}\nfont string {\"hb_24\"}\nalign digit {4}\nscale_x digit {1.3}\nscale_y digit {1.3}\nshadow digit {2.7}\nshadow_color RGBA {0 0 0 191}\ntext string {\"" + word + "\"}\n"));
    };

    // the week's cars, drawn as the used car lots' list is (UsedCarRoot: its backdrop, bands, rows and SOLD OUT stamp),
    // with the lots' decade emblem's place taken by a gavel: paint chip, name, mileage and power, price, badges, stamps
    Lines list{ m::Node("ImageFace", m::Name("bg") + m::Rect(0, 0, 640, 480) + " image_path string {\"image/gtmode/usedcar/used_bg.png\"}\n") };
    if (g_auctionEmblem)
        list.push_back(m::Node("ImageFace", m::Name("Year") + m::Rect(190, 146, 260, 260) + " opacity digit {0.5}\n image_path string {\"" + std::string(kAuctionEmblem) + "\"}\n"));
    list.push_back(m::ColorFace("ColorFace0", m::Rect(0, 0, 640, 80), { "0 0 0 50", "0 0 0 25", "0 0 0 0", "0 0 0 0" }));
    list.push_back(m::ColorFace("ColorFace", m::Rect(0, 0, 640, 47), { "72 123 160 255", "72 123 160 12", "72 123 160 0", "72 123 160 101" }));
    list.push_back(m::ColorFace("ColorFace2", m::Rect(0, 47, 320, 42), { "20 20 20 150", "20 20 20 150", "20 20 20 150", "20 20 20 150" }));
    list.push_back(m::ColorFace("ColorFace1", m::Rect(320, 47, 320, 42), { "20 20 20 150", "121 121 127 25", "121 121 127 25", "20 20 20 150" }));
    list.push_back(Node("TextFace", Box("Title", "22 46 316 22", "font string {\"hb_24\"}\nalign digit {3}\nscale_x digit {0.92}\nscale_y digit {0.92}\nshadow digit {1.2}\nshadow_color RGBA {0 0 0 178}\n")));
    // under it your driver level, as on the championships' page: the gold-rimmed badge, the XP bar (the script sets the fill's width) and the XP
    const auto pill = [](const char* name, int x, int y, int w, int h, const char* colour) {
        return m::Frame(m::Name(name) + m::Rect(x, y, w, h) + m::Color({ colour }), { DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_L1", DW "4R_R1", DW "4R_L2", DW "4R_R2" }, 4, 4);
    };
    const auto small = [](const char* name, const char* box, int align, const char* colour) {
        return Node("TextFace", Box(name, box, std::string("text_color RGBA {") + colour + " 255}\nfont string {\"hm_16\"}\nalign digit {" + std::to_string(align) + "}\nscale_x digit {0.7}\nscale_y digit {0.7}\n"));
    };
    for (const std::string& part : { pill("lvframe", 22, 70, 44, 17, "184 132 46 230"), pill("lvback", 23, 71, 42, 15, "14 12 10 240"), small("lvnum", "23 71 42 15", 4, "255 210 120"),
             pill("xptrack", 72, 74, 150, 10, "0 0 0 190"),
             m::ColorFace("xpfill", m::Rect(74, 76, 146, 6), { "255 222 140 255", "255 222 140 255", "196 140 52 255", "196 140 52 255" }), small("lvxp", "228 71 110 16", 3, "255 255 255") })
        list.push_back(part);
    list.push_back(m::Button("Sell", "Sell a car", "Put a car from your garage up for auction.", 346, 51, 124));
    list.push_back(m::Button("Week", "Last week", "Change between this week's cars and last week's sales.", 478, 51, 124));
    for (int i = 0; i < 6; i++)
    {
        const auto grey = [&](const char* name, int x, int w) {
            return Node("TextFace", Box(name, std::to_string(x) + " 30 " + std::to_string(w) + " 16", "text_color RGBA {80 80 80 255}\nfont string {\"hm_16\"}\nalign digit {3}\nscale_x digit {0.8}\nscale_y digit {0.8}\n"));
        };
        Lines row{ panel("bg", 0, 0, 536, 52, "255 255 255 76"),
            Node("ColorFace", Box("bgf", "0 0 536 52", "visible_condition digit {2}\nvisible_compare digit {2}\ncolor [1] {\nRGBA {255 255 255 110}\n}\n")),
            Node("ColorChipFace", Box("chip", "0 0 40 52", "image_path0 string {\"image/arcade/car/chip_metalic.png\"}\nimage_path1 string {\"image/arcade/car/chip_solid.png\"}\n")),
            Node("TextFace", Box("Name", "50 4 300 24", "skew vector {-12 0}\ntext_color RGBA {110 0 0 255}\nfont string {\"hb_24\"}\nalign digit {6}\nscale_x digit {0.9}\nscale_y digit {0.9}\nshadow_color RGBA {212 212 212 255}\n")),
            grey("Spec", 64, 170), grey("Spec2", 236, 170),
            Node("TextFace", Box("Price", "366 4 161 24", "text_color RGBA {0 0 0 255}\nfont string {\"hb_24\"}\nalign digit {5}\nscale_x digit {0.9}\nscale_y digit {0.9}\n")),
            // what is special about it, in the orange the lots write a low mileage in
            Node("TextFace", Box("Tag", "346 30 181 16", "text_color RGBA {182 82 0 255}\nfont string {\"hm_16\"}\nalign digit {5}\nscale_x digit {0.8}\nscale_y digit {0.8}\n")),
            Node("TextFace", Box("Deal", "446 30 81 16", "text_color RGBA {0 112 24 255}\nfont string {\"hm_16\"}\nalign digit {5}\nscale_x digit {0.85}\nscale_y digit {0.85}\n")),
            stamp("Sold", "SOLD", "230 134 0"), stamp("Won", "YOURS", "60 170 60") };
        list.push_back(Node("Composite", Box(("Car" + std::to_string(i + 1)).c_str(), "46 " + std::to_string(100 + 56 * i) + " 536 52",
            "can_focus digit {1}\ncursor_align digit {4}\ntooltip digit {1}\ntooltip_key string {\"Bid on this car.\"}\n" + Children(row))));
    }
    list.push_back(m::ColorFace("bg0", m::Rect(0, 400, 640, 80), { "0 0 0 0", "0 0 0 0", "0 0 0 255", "0 0 0 255" }));
    list.push_back(XpCard(168));
    const std::string listPage = "RootWindow {\nname string {\"AuctionMenu\"}\nhas_script digit {1}\n" +
        Children({ m::Node("Composite", m::Name("Pane") + m::Rect(0, 0, 640, 480) + m::Children(list)) }) + "bgm string {\"AUCTION\"}\n}\n";

    // a car's page, drawn as the used car showroom is (BuyCarRoot: its backdrop and light, the maker's logo at the top
    // right, round buttons under the car): the price at the top left, the bidding and its closing bar under the car
    Lines bid{ m::Node("ImageFace", m::Name("bg") + m::Rect(0, 0, 640, 438) + " image_path string {\"" + (g_auctionHall ? kAuctionHall : "image/gtmode/car/used_bg.png") + "\"}\n"),
        Node("CarFace", Box("CarFace", "0 0 640 438", std::string("image_path string {\"") + (g_auctionHall ? kAuctionEnv : "image/gtmode/car/env_akasaka.png") + "\"}\n" + kAuctionCarFace)),
        Node("Composite", Box("Logo", "370 45 250 89.29", Children({ Node("ImageFace", Box("bg", "0 0 250 89.29", "cache digit {0}\n")) }))) };
    const auto plain = [&](const std::string& name, int x, int y, int w, int h, int align, const char* colour, double scale, const char* font = "hm_16") {
        return Node("TextFace", Box(name.c_str(), std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(w) + " " + std::to_string(h),
            std::string("text_color RGBA {") + colour + "}\nfont string {\"" + font + "\"}\nalign digit {" + std::to_string(align) + "}\nscale_x digit {" +
                std::to_string(scale) + "}\nscale_y digit {" + std::to_string(scale) + "}\nshadow digit {2}\nshadow_color RGBA {0 0 0 153}\n"));
    };
    // (price and mileage where the showroom has them; whose bid it is and the value between)
    Lines right{ plain("now", 30, 54, 260, 30, 6, "255 255 255 255", 1.3, "hb_24"), plain("lead", 30, 84, 260, 16, 3, "255 220 140 255", 0.85),
        plain("retail", 30, 100, 260, 16, 3, "220 220 220 255", 0.85), plain("mileage", 30, 116, 260, 16, 3, "220 220 220 255", 0.85),
        plain("deal", 176, 84, 120, 16, 3, "110 235 120 255", 0.85) };
    // one line of words, and the closing bar under it while it runs: the game's own (GetCarRoot's progress bar, the memory
    // card save's pictures, put in the pack too)
    right.push_back(plain("barword", 190, 290, 260, 20, 4, "255 255 255 255", 0.85));
    Lines closing;
    if (g_auctionBar)
        closing.push_back(Node("ImageFace", Box("bartrack", "0 0 240 24", std::string("opacity digit {0.8}\nimage_path string {\"") + kAuctionBarPictures[1] + "\"}\n")));
    closing.push_back(Node("ProgressFace", Box("bar", "0 0 240 24", g_auctionBar ? std::string("color [1] {\nRGBA {184 132 46 255}\n}\nblend digit {1}\nimage_path string {\"") + kAuctionBarPictures[0] + "\"}\n"
                                                                                   : std::string("color [1] {\nRGBA {255 190 80 255}\n}\n"))));
    right.push_back(Node("Composite", Box("closing", "200 314 240 24", "visible digit {0}\n" + Children(closing))));
    bid.push_back(Node("Composite", Box("Right", "0 0 640 480", Children(right))));
    // who is bidding: a clipboard that slides in from the left with your first bid (vspecSheet fills it in). A row: the
    // leader's highlighter, a tick or a cross in its box, the name in pen (struck out with the cross) and the last bid
    Lines sheet;
    if (g_auctionIcons)
        sheet.push_back(Node("ImageFace", Box("bg", "0 0 176 188", std::string("image_path string {\"") + kAuctionSheet + "\"}\n")));
    else
        sheet.push_back(Node("ColorFace", Box("bg", "8 14 154 160", "color [1] {\nRGBA {246 244 235 255}\n}\n")));
    for (int i = 0; i < 6; i++)
    {
        const auto ink = [](const char* name, const char* box, int align) {
            return Node("TextFace", Box(name, box, "skew vector {-6 0}\ntext_color RGBA {28 40 104 255}\nfont string {\"hm_16\"}\nalign digit {" + std::to_string(align) + "}\nscale_x digit {0.68}\nscale_y digit {0.78}\n"));
        };
        const auto mark = [](const char* name, const char* picture, const char* colour) {
            return g_auctionIcons ? Node("ImageFace", Box(name, "1 0 16 16", std::string("visible digit {0}\nimage_path string {\"") + picture + "\"}\n"))
                                  : Node("ColorFace", Box(name, "3 4 9 9", std::string("visible digit {0}\ncolor [1] {\nRGBA {") + colour + " 255}\n}\n"));
        };
        Lines row{ Node("ColorFace", Box("lead", "14 1 126 15", "visible digit {0}\ncolor [1] {\nRGBA {255 226 60 150}\n}\n")),
            mark("tick", kAuctionTick, "24 52 150"), mark("cross", kAuctionCross, "190 30 28"), ink("name", "18 0 72 18", 3), ink("bid", "88 0 50 18", 5),
            Node("ColorFace", Box("strike", "16 8.5 70 1.4", "visible digit {0}\ncolor [1] {\nRGBA {190 30 28 220}\n}\n")) };
        sheet.push_back(Node("Composite", Box(("row" + std::to_string(i)).c_str(), "16 " + std::to_string(46 + 18 * i) + " 140 18", "visible digit {0}\n" + Children(row))));
    }
    // your driver level, as the room sees it ("Your reputation" is printed on the sheet)
    sheet.push_back(Node("TextFace", Box("rep", "84 155 70 18", "skew vector {-6 0}\ntext_color RGBA {28 40 104 255}\nfont string {\"hm_16\"}\nalign digit {5}\nscale_x digit {0.72}\nscale_y digit {0.8}\n")));
    bid.push_back(Node("Composite", Box("Sheet", "8 136 176 188", "visible digit {0}\n" + Children(sheet))));
    const auto round = [&](const char* name, const char* word, const char* picture, int x, const char* tip) {
        Lines parts{ plain("label", -40, 54, 140, 28, 4, "200 200 200 255", 1.0) };
        parts[0].insert(parts[0].rfind('}'), std::string("text string {\"") + word + "\"}\n");
        if (picture)
            parts.insert(parts.begin(), Node("ImageFace", Box("bg", "-4 -8 68 64", std::string("cursor_align digit {3}\nimage_path string {\"") + picture + "\"}\n")));
        return Node("Composite", Box(name, std::to_string(x) + " 354 60 52", std::string("can_focus digit {1}\ntooltip digit {1}\ntooltip_key string {\"") + tip + "\"}\n" + Children(parts)));
    };
    bid.push_back(round("Bid", "Bid", g_auctionIcons ? kAuctionBidPicture : nullptr, 130, "Bid on the car. A rival may answer before the bar runs out."));
    bid.push_back(round("Jump", "Jump bid", g_auctionIcons ? kAuctionJumpPicture : nullptr, 290, "Bid well over the price. Fewer rivals will dare to answer."));
    bid.push_back(round("Leave", "Walk away", g_auctionIcons ? kAuctionLeavePicture : nullptr, 450, "Back to the cars. If you have bid, a rival has this car for the week."));
    bid.push_back(XpCard(192));
    const std::string bidPage = "RootWindow {\nname string {\"AuctionBid\"}\nhas_script digit {1}\n" +
        Children({ m::Node("Composite", m::Name("Pane") + m::Rect(0, 0, 640, 480) + m::Children(bid)) }) + "bgm string {\"AUCTION\"}\n}\n";

    // its place on the map: right of the 1990s used cars, in the grid cell (1120, 352) that was theirs too (both cells took
    // you to them); a gavel on its block, lit and seen as the map's own models are (without it, a car of the map's)
    const std::string place = Node("Composite", Box("Auction", "1100 440 88 46", "can_focus digit {1}\nnavigate_source region {20 -88 84 -24}\nnavigate_target region {20 -88 84 -24}\ntooltip digit {1}\nhas_script digit {1}\n"
        "tooltip_key string {\"Auction\"}\n" +
        Children({ Node("TextFace", Box("label", "-31 -26 150 72", "text_color RGBA {77 77 77 255}\nfont string {\"tr_30\"}\nalign digit {1}\nscale_x digit {0.7}\nscale_y digit {0.65}\ntext string {\"Auction\"}\n")),
            MapFace(g_mapAuction, { "3 -15 82 67.09", "", 30 }, { "3 -26 82 67.09", "image/gtmode/map/car_old_timer.mdl", 220 }) })));
    std::string now = t;
    const size_t used = now.find("name string {\"UsedCarUSA\"}");
    const char wide[] = "navigate_target region {33 -102 225 -38}";
    const size_t at = used == std::string::npos ? used : now.find(wide, used);
    if (at == std::string::npos || at - used > 400)
        return false;
    now.replace(at, strlen(wide), "navigate_target region {33 -102 97 -38}");
    if (!AddChild(now, { "TopRoot", "space" }, place) || !AddPage(now, listPage) || !AddPage(now, bidPage))
        return false;
    t.swap(now);
    return true;
}
bool Auction(std::string& d)
{
    const Lines list{
        FunctionText("onInitialize", { "context" }, R"(
            enterPage(context, AuctionMenu, "Auction", 1);
            main::menu::MUtility::GetFormatString("@synth", "au:week|" + main::game.calendar.getElapsedWeek(100000).toString());
            main::menu::MUtility::GetFormatString("@synth", "au:view|this");
            vspecRows(context);
            n = main::menu::MUtility::GetFormatString("@synth", "au:focus");
            AuctionMenu.setFocus(Pane["Car" + n]);
            vspecXpSee(context);
        )"),
        FunctionText("onFinalize", { "context" }, R"(
            leavePage(context, AuctionMenu);
        )"),
        FunctionText("onCancel", { "context" }, R"(
            main::sound.play("cancel");
            if (main::menu::MUtility::GetFormatString("@synth", "au:view") != "") {
                main::menu::MUtility::GetFormatString("@synth", "au:view|this");
                vspecRows(context);
                return 2;
            }
            TopRoot["onStart"](context);
            start_page(context, TopRoot);
            return 2;
        )"),
        FunctionText("vspecRows", { "context" }, R"(
            past = main::menu::MUtility::GetFormatString("@synth", "au:view");
            if (past != "") {
                Pane::Title.text = "Last week's sales";
                Pane::Week["label"].text = "This week";
                tip = "Sold last week.";
            } else {
                Pane::Title.text = "This week's race cars and late models";
                Pane::Week["label"].text = "Last week";
                tip = "Bid on this car.";
            }
            Pane::Title.adjustScale();
            shown = 0;
            i = 0;
            while (i < 6) {
                n = i + 1;
                row = Pane["Car" + n.toString()];
                s = i.toString();
                label = main::menu::MUtility::GetFormatString("@synth", "au:label|" + s);
                if (label == "") {
                    row.visible = 0;
                } else {
                    row.visible = 1;
                    row.tooltip_key = tip;
                    shown = 1;
                    cg = main::menu::MCarGarage(label);
                    cg.makeUsed(main::menu::MUtility::GetFormatString("@synth", "au:seed|" + s).toInt(), 0, -1);
                    cg.updateCurrentStatus();
                    tuned = main::menu::MUtility::GetFormatString("@usedtuned", label);
                    main::menu::MUtility::GetFormatString("@synth", "au:made|" + s);
                    row["chip"].setData(cg);
                    row["Name"].text = cg.short_name;
                    row["Name"].adjustScale();
                    row["Spec"].text = "Mileage:" + cg.getOdometer("%.1t%s");
                    row["Spec"].adjustScale();
                    row["Spec2"].text = "Power:" + cg.getCatPs("%d%s/%s%s");
                    row["Spec2"].adjustScale();
                    row["Price"].text = main::menu::MUtility::GetFormatString("@synth", "au:listprice|" + s);
                    row["Price"].adjustScale();
                    tag = "";
                    if (main::menu::MUtility::GetFormatString("@synth", "au:race|" + s) != "") { tag = "Race car"; }
                    if (tuned != "") {
                        if (tag == "") { tag = "Tuned"; } else { tag = tag + ", tuned"; }
                    }
                    if (past != "") {
                        tag = main::menu::MUtility::GetFormatString("@synth", "au:buyer|" + s);
                        row["Spec"].text = main::menu::MUtility::GetFormatString("@synth", "au:worth|" + s);
                        row["Spec"].adjustScale();
                        row["Spec2"].text = "";
                    }
                    row["Tag"].text = tag;
                    deal = "";
                    if (past == "") { deal = main::menu::MUtility::GetFormatString("@synth", "au:deal|" + s); }
                    row["Deal"].text = deal;
                    row["Tag"].x = 346.0;
                    if (deal != "") {
                        row["Tag"].x = 270.0;
                        row["Tag"].text = "";
                        if (tuned != "") { row["Tag"].text = "Tuned"; }
                    }
                    st = main::menu::MUtility::GetFormatString("@synth", "au:state|" + s);
                    row["Sold"].visible = 0;
                    row["Won"].visible = 0;
                    if (past == "") {
                        if (st == "sold") { row["Sold"].visible = 1; }
                        if (st == "won") { row["Won"].visible = 1; }
                    }
                }
                i = i + 1;
            }
            if (shown == 0) { Pane::Title.text = "No cars were sold last week."; }
        )"),
        // the garage, with the cars that can be sold here (all but those won here and those GT4 gives nothing for)
        FunctionText("vspecPick", { "context" }, R"(
            why = "";
            if (main::menu::MUtility::GetFormatString("@synth", "au:sold") != "") { why = "One sale a week. Come back next week."; }
            if (why == "") {
                main::menu::MUtility::GetFormatString("@eligible", "start");
                cars = main::game.garage.pickup("all", "all", "all");
                i = 0;
                while (i < cars.size) {
                    car = cars[i];
                    at = car.getGarageIndex().toString();
                    if (main::menu::MUtility::GetFormatString("@synth", "au:sellable|" + car.getCarLabel() + " " + car.getUsedSellPrice().toString() + " " + at) != "") {
                        main::menu::MUtility::GetFormatString("@eligible", at);
                    }
                    i = i + 1;
                }
                if (main::menu::MUtility::GetFormatString("@eligible", "show") == "0") {
                    main::menu::MUtility::GetFormatString("@eligible", "off");
                    why = "You have no car to sell here.";
                }
            }
            if (why != "") {
                main::sound.play("disable");
                AuctionMenu::Pane::Title.text = why;
                AuctionMenu::Pane::Title.adjustScale();
                return 2;
            }
            main::sound.play("ok");
            main::menu::MUtility::GetFormatString("@synth", "au:picking|1");
            GarageRoot::open(context);
            GarageRoot::item0_ = 4;
            return 2;
        )"),
        FunctionText("onActivate", { "context", "event" }, R"(
            name = event.widget.name;
            past = main::menu::MUtility::GetFormatString("@synth", "au:view");
            if (name == "Week") {
                main::sound.play("ok");
                if (past == "") { to = "last"; } else { to = "this"; }
                main::menu::MUtility::GetFormatString("@synth", "au:view|" + to);
                vspecRows(context);
                return 2;
            }
            if (name == "Sell") {
                GarageRoot::resetCondition();
                return vspecPick(context);
            }
            if (name.substr(0, 3) != "Car") { return 0; }
            if (past != "") {
                main::sound.play("disable");
                return 2;
            }
            n = name.substr(3).toInt() - 1;
            st = main::menu::MUtility::GetFormatString("@synth", "au:state|" + n.toString());
            if (st == "sold") {
                main::sound.play("disable");
                Pane::Title.text = "A rival has bought this car.";
                Pane::Title.adjustScale();
                return 2;
            }
            if (st == "won") {
                main::sound.play("disable");
                Pane::Title.text = "This car is already in your garage.";
                Pane::Title.adjustScale();
                return 2;
            }
            main::sound.play("ok");
            main::menu::MUtility::GetFormatString("@synth", "au:open|" + n.toString());
            start_page(context, AuctionBid);
            return 2;
        )") };
    const Lines bid{
        FunctionText("onInitialize", { "context" }, R"(
            enterPage(context, AuctionBid, "Auction", 1);
            s = main::menu::MUtility::GetFormatString("@synth", "au:cur");
            label = main::menu::MUtility::GetFormatString("@synth", "au:label|" + s);
            selling = main::menu::MUtility::GetFormatString("@synth", "au:selling");
            if (selling != "") {
                cg = CarViewRoot::current_car;
                label = cg.getCarLabel();
                Pane::Bid.tooltip_key = "Start the bidding. The house keeps 5 per cent of the price.";
                Pane::Leave.tooltip_key = "Back to your garage.";
                Pane::Bid.x = 210.0;
                Pane::Leave.x = 370.0;
                Pane::Leave["label"].text = "Back";
            } else {
                cg = main::menu::MCarGarage(label);
                cg.makeUsed(main::menu::MUtility::GetFormatString("@synth", "au:seed|" + s).toInt(), 0, -1);
                cg.updateCurrentStatus();
                Pane::Bid.tooltip_key = "Bid on the car. A rival may answer before the bar runs out.";
                Pane::Jump.tooltip_key = "Bid well over the price. Fewer rivals will dare to answer.";
                Pane::Leave.tooltip_key = "Back to the cars. If you have bid, a rival has this car for the week.";
                Pane::Leave["label"].text = "Walk away";
                Pane::Bid.x = 130.0;
                Pane::Leave.x = 450.0;
            }
            Pane::Bid.visible = 1;
            Pane::Jump.visible = selling == "";
            Pane::Leave.visible = 1;
            Pane::Right::mileage.text = "Mileage: " + cg.getOdometer("%.1t%s");
            logo = Pane::Logo::bg;
            png = "image/piece/car_logo2/" + label + ".png";
            if (context.existGpbBinary(png)) {
                logo.from_disk = 0;
                logo.image_path = png;
            } else {
                logo.from_disk = 1;
                logo.image_path = "piece/car_logo2/" + label + ".img";
            }
            logo.doInitialize(context);
            bar = main::menu::MProgress();
            bar.value = 0.0;
            Pane::Right::closing::bar.progress = bar;
            Pane::Right::closing.visible = 0;
            Pane::Right::barword.text = "";
            Pane::Sheet.visible = 0;
            Pane::Sheet::rep.text = main::menu::MUtility::GetFormatString("@synth", "au:reputation");
            Pane::Sheet.x = 8.0;
            Pane::Sheet.actor = main::menu::MMoveActor(Pane::Sheet, 0.0 - 220.0, Pane::Sheet.y);
            Pane::Sheet.actor.ratio = 0.12;
            Pane::Sheet.actor.out = 1;
            Pane::Sheet.actor.warp();
            Pane::CarFace.car_garage = cg;
            Pane::CarFace.action_type = "normal";
            Pane::CarFace.quality_level = 1;
            Pane::CarFace.syncLoading();
            Pane::CarFace.car_model.motion = 1;
            Pane::CarFace.car_model.tz = 8.0;
            Pane::CarFace.car_model.ry = 180.0;
            Pane::CarFace.car_model.warp();
            Pane::CarFace.car_model.tx = 0.0;
            Pane::CarFace.car_model.tz = 0.0;
            Pane::CarFace.car_model.posInterpolateSpeed = 0.05;
            vspecShow(context);
            AuctionBid.setFocus(Pane::Bid);
        )"),
        FunctionText("onFinalize", { "context" }, R"(
            leavePage(context, AuctionBid);
        )"),
        FunctionText("onCancel", { "context" }, R"(
            return vspecLeave(context);
        )"),
        FunctionText("vspecSheet", { "context" }, R"(
            i = 0;
            while (i < 6) {
                n = i.toString();
                row = Pane::Sheet["row" + n];
                who = main::menu::MUtility::GetFormatString("@synth", "au:bidder|" + n);
                row.visible = 0;
                if (who != "") {
                    row.visible = 1;
                    row["name"].text = who;
                    row["bid"].text = main::menu::MUtility::GetFormatString("@synth", "au:amount|" + n);
                    st = main::menu::MUtility::GetFormatString("@synth", "au:stands|" + n);
                    gone = 0;
                    if (st == "out") { gone = 1; }
                    row["tick"].visible = 1 - gone;
                    row["cross"].visible = gone;
                    row["strike"].visible = gone;
                    row["lead"].visible = 0;
                    if (st == "lead") { row["lead"].visible = 1; }
                }
                i = i + 1;
            }
        )"),
        FunctionText("vspecShow", { "context" }, R"(
            R = Pane::Right;
            R["retail"].text = main::menu::MUtility::GetFormatString("@synth", "au:retail");
            R["lead"].text = main::menu::MUtility::GetFormatString("@synth", "au:lead");
            R["deal"].text = main::menu::MUtility::GetFormatString("@synth", "au:dealnow");
            R["now"].text = main::menu::MUtility::GetFormatString("@synth", "au:now");
            R["now"].adjustScale();
            vspecSheet(context);
            b = main::menu::MUtility::GetFormatString("@synth", "au:nextbid");
            if (b == "") { b = "Bid"; }
            Pane::Bid["label"].text = b;
            Pane::Bid["label"].adjustScale();
            b = main::menu::MUtility::GetFormatString("@synth", "au:nextjump");
            if (b == "") { b = "Jump bid"; }
            Pane::Jump["label"].text = b;
            Pane::Jump["label"].adjustScale();
        )"),
        // (a press while the bar runs comes in after it: once the car is won, the new car page is on its way and takes the
        // money, so nothing may open another page over it)
        FunctionText("vspecLeave", { "context" }, R"(
            if (main::menu::MUtility::GetFormatString("@synth", "au:busy") != "") { return 2; }
            if (main::menu::MUtility::GetFormatString("@synth", "au:selling") != "") {
                early = main::menu::MUtility::GetFormatString("@synth", "au:stage");
                main::menu::MUtility::GetFormatString("@synth", "au:close");
                if (early == "0") { return AuctionMenu::vspecPick(context); }
                main::sound.play("cancel");
                CarViewRoot::current_car = nil;
                start_page(context, AuctionMenu);
                return 2;
            }
            s = main::menu::MUtility::GetFormatString("@synth", "au:cur");
            if (main::menu::MUtility::GetFormatString("@synth", "au:state|" + s) == "won") { return 2; }
            if (main::menu::MUtility::GetFormatString("@synth", "au:bidding") != "") {
                if (!openConfirmDialog(context, 1, "Walk away?  A rival will have this car for the week.")) { return 2; }
            }
            main::sound.play("cancel");
            main::menu::MUtility::GetFormatString("@synth", "au:walk");
            start_page(context, AuctionMenu);
            return 2;
        )"),
        FunctionText("vspecWin", { "context", "price" }, R"(
            s = main::menu::MUtility::GetFormatString("@synth", "au:cur");
            label = main::menu::MUtility::GetFormatString("@synth", "au:label|" + s);
            cg = main::menu::MCarGarage(label);
            cg.makeUsed(main::menu::MUtility::GetFormatString("@synth", "au:seed|" + s).toInt(), 0, -1);
            cg.updateCurrentStatus();
            col = cg.getColorIndex();
            idx = main::game.garage.addUsedCar(cg);
            main::menu::MUtility::GetFormatString("@synth", "au:bought|" + label + " " + idx.toString());
            main::game.calendar.putBuyUsedCarEvent(label, col);
            main::game.setCarAvailable(label);
            GetCarRoot::open(context, label, col, cg, price, idx);
        )"),
        // your own car's sale: the rivals bid, each bid starting the bar over. The car goes and the money comes in one go at
        // the end, so a game stopped half-way has neither
        FunctionText("vspecSale", { "context", "dummy" }, R"(
            R = Pane::Right;
            going = 1;
            while (going) {
                bar = main::menu::MProgress();
                bar.value = 1.0;
                R["closing"]["bar"].progress = bar;
                R["closing"].visible = 1;
                R["barword"].text = main::menu::MUtility::GetFormatString("@synth", "au:bar|0");
                context.sync(0.25);
                k = 0;
                step = 0;
                marks = 0;
                r = "";
                while (k < 50) {
                    if (step == 0) { R["barword"].text = main::menu::MUtility::GetFormatString("@synth", "au:bar|" + k.toString()); }
                    context.sync(0.02);
                    step = step + 1;
                    bar.value = 1.0 - 0.004 * (k * 5 + step);
                    if (step == 5) {
                        step = 0;
                        r = main::menu::MUtility::GetFormatString("@synth", "au:tick|" + k.toString());
                        k = k + 1;
                        marks = marks + 1;
                        if (marks == 3) { marks = 0; vspecSheet(context); }
                        if (r != "") { k = 50; }
                    }
                }
                if (r != "") { vspecShow(context); } else { going = 0; }
            }
            bar.value = 0.0;
            R["closing"].visible = 0;
            pays = main::menu::MUtility::GetFormatString("@synth", "au:ended");
            if (pays != "") {
                mine = CarViewRoot::current_car;
                code = mine.car_code;
                col = mine.getColorIndex();
                main::game.garage.delCar(mine.getGarageIndex());
                main::game.incMoney(pays.toInt());
                main::game.calendar.putSellCarEvent(code, col, pays.toInt());
                main::menu::MUtility::GetFormatString("@synth", "au:gone");
                main::sound.play("buy");
                Pane::CarFace.car_model.fadein = 0;
                refreshRideCar(AuctionBid, context);
                refreshMoney(AuctionBid);
                refreshDate(context, AuctionBid);
            } else {
                main::sound.play("disable");
            }
            vspecShow(context);
            R["barword"].text = main::menu::MUtility::GetFormatString("@synth", "au:result");
            if (pays != "") {
                saved = 0;
                if (main::game.option.auto_save) { saved = doAutoSave(context, AuctionBid, nil, 0); }
                if (!saved) { main::game.setNeedSave(); }
            }
            Pane::Leave.tooltip_key = "Back to the cars.";
            Pane::Leave.x = 290.0;
            Pane::Leave.visible = 1;
            AuctionBid.setFocus(Pane::Leave);
            vspecXpSee(context);
        )"),
        FunctionText("vspecClose", { "context", "dummy" }, R"(
            R = Pane::Right;
            bar = main::menu::MProgress();
            bar.value = 1.0;
            R["closing"]["bar"].progress = bar;
            R["closing"].visible = 1;
            R["barword"].text = main::menu::MUtility::GetFormatString("@synth", "au:bar|0");
            context.sync(0.25);
            k = 0;
            marks = 0;
            step = 0;
            while (k < 50) {
                if (step == 0) { R["barword"].text = main::menu::MUtility::GetFormatString("@synth", "au:bar|" + k.toString()); }
                context.sync(0.02);
                step = step + 1;
                bar.value = 1.0 - 0.004 * (k * 5 + step);
                if (step == 5) {
                    step = 0;
                    r = main::menu::MUtility::GetFormatString("@synth", "au:tick|" + k.toString());
                    if (r != "") {
                        main::sound.play("disable");
                        bar.value = 0.0;
                        R["closing"].visible = 0;
                        R["barword"].text = "Outbid! Bid again or walk away.";
                        vspecShow(context);
                        return;
                    }
                    k = k + 1;
                    marks = marks + 1;
                    if (marks == 3) { marks = 0; vspecSheet(context); }
                }
            }
            bar.value = 0.0;
            R["barword"].text = "Sold!";
            price = main::menu::MUtility::GetFormatString("@synth", "au:won");
            if (price != "") { vspecWin(context, price.toInt()); }
        )"),
        FunctionText("onActivate", { "context", "event" }, R"(
            name = event.widget.name;
            if (name == "Leave") { return vspecLeave(context); }
            how = "none";
            if (name == "Bid") { how = ""; }
            if (name == "Jump") { how = "|jump"; }
            if (how == "none") { return 0; }
            if (main::menu::MUtility::GetFormatString("@synth", "au:busy") != "") { return 2; }
            if (main::menu::MUtility::GetFormatString("@synth", "au:selling") != "") {
                if (main::menu::MUtility::GetFormatString("@synth", "au:stage") != "0") { return 2; }
                main::sound.play("ok");
                main::menu::MUtility::GetFormatString("@synth", "au:begin");
                Pane::Bid.visible = 0;
                Pane::Jump.visible = 0;
                Pane::Leave.visible = 0;
                AuctionBid.setFocus(nil);
                AuctionBid["Common"]["ToolTip"]["tip"].value = "";
                vspecShow(context);
                Pane::Sheet.visible = 1;
                Pane::Sheet.actor.out = 0;
                context.pushEvent(main::menu::MScriptEvent(context, AuctionBid, "vspecSale", [0]));
                return 2;
            }
            why = main::menu::MUtility::GetFormatString("@synth", "au:can" + how);
            if (why == "") {
                if (main::game.garage.isFull()) { why = "Your garage is full."; }
            }
            if (why != "") {
                main::sound.play("disable");
                Pane::Right::barword.text = why;
                return 2;
            }
            main::sound.play("ok");
            main::menu::MUtility::GetFormatString("@synth", "au:bid" + how);
            vspecShow(context);
            Pane::Sheet.visible = 1;
            Pane::Sheet.actor.out = 0;
            context.pushEvent(main::menu::MScriptEvent(context, AuctionBid, "vspecClose", [0]));
            return 2;
        )") };
    const Lines place{
        FunctionText("onActivate", { "context", "event", "object" }, R"(
            if (!sureNoSuspended(context, 1)) { return 2; }
            if (!sureNoOpenModel(context)) { return 2; }
            if (!sureNoTestCar(context)) { return 2; }
            main::sound.play("ok");
            start_page(context, AuctionMenu);
            return 2;
        )"),
        FunctionText("onEnter", { "context" }, R"(on_enter(context, Auction); return 1;)"),
        FunctionText("onLeave", { "context" }, R"(on_leave(context, Auction); return 1;)") };
    std::string now = d;
    if (!AddFunctions(now, { "GTmodeProject", "AuctionMenu" }, With(list, XpFunctions("AuctionMenu", R"(
            Pane::lvnum.text = "Lv " + main::menu::MUtility::GetFormatString("@synth", "xp:slevel");
            Pane::lvxp.text = main::menu::MUtility::GetFormatString("@synth", "xp:sneed");
            Pane::lvxp.adjustScale();
            pct = main::menu::MUtility::GetFormatString("@synth", "xp:spct").toInt();
            if (pct < 15) { pct = 15; }
            Pane::xpfill.w = 146 * pct / 1000 + 0.0;
            )")), true, { "GTmodeProject", "WheelPopup" }) ||
        !AddFunctions(now, { "GTmodeProject", "AuctionBid" }, With(bid, XpFunctions("AuctionBid", "")), true, { "GTmodeProject", "WheelPopup" }) ||
        !AddFunctions(now, { "GTmodeProject", "TopRoot", "ScrollWindow", "clip", "space", "Auction" }, place, true,
            { "GTmodeProject", "TopRoot", "ScrollWindow", "clip", "space", "ProfessionalHall" }))
        return false;
    // the garage while it is open to choose the car: its title, a car pressed goes to the sale, Back to the Auction
    Function f;
    if (!Find(now, "onInitialize", "trade_mode_", f) || f.list.size() < 2 ||
        !InsertText(now, "onInitialize", "trade_mode_", f.list.size() - 1, { { "context", 0 } }, R"(
            if (main::menu::MUtility::GetFormatString("@synth", "au:picking") != "") { setPageTitle(context, GarageRoot, "Sell a car"); }
        )") ||
        !InsertText(now, "onActivate", "do you buy this?", 0, { { "context", 0 } }, R"(
            if (main::menu::MUtility::GetFormatString("@synth", "au:picking") != "") {
                i = GarageRoot::List::Cars::index_ + 10 * GarageRoot::page_;
                if (i < GarageRoot::list_.size) {
                    car = GarageRoot::list_[i];
                    manager = checkGameData(context, 0, nil);
                    if (manager != nil) {
                        r = main::game.garage.popGarageCar(car.getGarageIndex(), car, manager);
                        if (r == "OK") {
                            main::sound.play("ok");
                            main::menu::MUtility::GetFormatString("@synth", "au:sell|" + car.getCarLabel() + " " + car.getUsedSellPrice().toString() + " " + car.getGarageIndex().toString());
                            main::menu::MUtility::GetFormatString("@synth", "au:picking|0");
                            main::menu::MUtility::GetFormatString("@eligible", "off");
                            CarViewRoot::current_car = car;
                            start_page(context, AuctionBid);
                        } else { reportGameDataError(context, 0, 0, r); }
                    }
                }
                return 2;
            }
        )") ||
        !InsertText(now, "onCancel", "trade_game_", 0, { { "context", 0 } }, R"(
            if (main::menu::MUtility::GetFormatString("@synth", "au:picking") != "") {
                main::menu::MUtility::GetFormatString("@synth", "au:picking|0");
                main::menu::MUtility::GetFormatString("@eligible", "off");
                main::sound.play("cancel");
                start_page(context, AuctionMenu);
                return 2;
            }
        )") ||
        !InsertText(now, "onInitialize", "HomeTitleFormat", 0, { { "context", 0 } }, R"(
            if (main::menu::MUtility::GetFormatString("@synth", "au:picking") != "") {
                main::menu::MUtility::GetFormatString("@synth", "au:picking|0");
                main::menu::MUtility::GetFormatString("@eligible", "off");
            }
        )"))
        return false;
    d.swap(now);
    return true;
}

// A licence's page has your three best times in the test you are at (the disc only shows them inside the test)
bool LicenseTimesLayout(std::string& t)
{
    return AddChild(t, { "LicenseDetailRoot", "Pane" }, Node("TextFace", Box("Best", "135 222 370 18",
        "text_color RGBA {255 220 120 255}\nfont string {\"hm_16\"}\nshadow digit {2}\nshadow_color RGBA {0 0 0 153}\n")));
}
// GetCarRoot's OK after a car won at the Auction goes back to the Auction (the showrooms' way would open a showroom)
bool AuctionGetCar(std::string& d)
{
    std::string now = d;
    if (!InsertText(now, "onActivate", "closeUsedCar", 0, { { "context", 0 }, { "event", 1 } }, R"(
            if (main::menu::MUtility::GetFormatString("@synth", "au:afterwin") != "") {
                main::sound.play("ok");
                start_page(context, AuctionMenu);
                return 2;
            }
        )"))
        return false;
    d.swap(now);
    return true;
}
bool LicenseTimes(std::string& d)
{
    std::string now = d;
    if (!InsertText(now, "on_focus_enter", "LicenseCarData", 0, { { "context", 0 }, { "widget", 1 } }, R"(
            Pane::Best.text = "";
            if (widget["license"] != nil) {
                times = main::game.license_record.getUnit(widget["license"]);
                if (times != nil) {
                    n = times.getRankNum();
                    if (n > 0) {
                        best = "Best times:  " + times.getBestTime(0);
                        if (n > 1) { best = best + "   " + times.getBestTime(1); }
                        if (n > 2) { best = best + "   " + times.getBestTime(2); }
                        Pane::Best.text = best; Pane::Best.adjustScale();
                    }
                }
            }
        )"))
        return false;
    d.swap(now);
    return true;
}

// The prize cars that GT4 tells nobody about before they are won, from its own list (PresentData): the licence hall has those
// of the licence you are at, each mission says which car its group of missions wins, and Game Status what comes next
const char kWonText[] = "text_color RGBA {255 255 255 255}\nfont string {\"hm_16\"}\nshadow digit {2}\nshadow_color RGBA {0 0 0 153}\n";
bool LicensePrizesLayout(std::string& t)
{
    Lines rows{ Node("ColorFace", "name string {\"bg\"}\ncolor [1] {\nRGBA {0 0 0 94}\n}\n") };
    int y = 6;
    for (const auto& [name, words] : { std::pair{ "license", "All passed" }, std::pair{ "all_silver", "All silver" }, std::pair{ "all_gold", "All gold" } })
    {
        rows.push_back(Node("TextFace", Box((std::string(name) + "_label").c_str(), "10 " + std::to_string(y) + " 250 18",
            "text_color RGBA {255 190 70 255}\nfont string {\"hm_16\"}\nshadow digit {2}\nshadow_color RGBA {0 0 0 153}\ntext string {\"" + std::string(words) + "\"}\n")));
        rows.push_back(Node("TextFace", Box(name, "10 " + std::to_string(y + 18) + " 250 18", kWonText)));
        y += 40;
    }
    return AddChild(t, { "LicenseRoot" }, Node("Composite", Box("Prizes", "14 300 270 126", Children(rows))));
}
bool LicensePrizes(std::string& d)
{
    std::string now = d;
    for (const char* category : { "l0b", "l0a", "lib", "lia", "l0s" })
        if (!InsertText(now, "onFocusEnter", (std::string(category) + "::corn").c_str(), 0, { { "context", 0 }, { "event", 1 } }, ("vspecPrizes(\"" + std::string(category) + "\");").c_str()))
            return false;
    if (!AddFunctions(now, { "GTmodeProject", "LicenseRoot" }, { FunctionText("vspecPrizes", { "category" }, R"~(
            i = 0;
            while (i < PresentData::condition_carlist.size) {
                if (PresentData::detail_carlist[i] == category) {
                    if (PresentData::type_carlist[i] == "car") {
                        line = Prizes[PresentData::condition_carlist[i]];
                        if (line != nil) {
                            car = main::menu::MCarData::GetCarName(PresentData::content_carlist[i]);
                            if (main::game.present.getByRace(i)) { car = car + "  (won)"; }
                            line.text = car;
                            line.adjustScale();
                        }
                    }
                }
                i = i + 1;
            }
        )~") }, false))
        return false;
    d.swap(now);
    return true;
}
bool MissionPrizesLayout(std::string& t)
{
    return AddChild(t, { "MissionRoot", "hidden", "Item" }, Node("TextFace", Box("Prize", "2 153 382 18", "scale_x digit {0.85}\nscale_y digit {0.85}\ntext_color RGBA {255 190 70 255}\nfont string {\"hm_16\"}\nshadow digit {2}\nshadow_color RGBA {0 0 0 153}\n")));
}
bool MissionPrizes(std::string& d)
{
    std::string now = d;
    Function f;
    if (!Find(now, "onInitialize", "Mission Hall", f))
        return false;
    const size_t at = After(now, f, kStringConst, Text("idx"), kPop);
    if (at >= f.list.size() || !InsertText(now, "onInitialize", "Mission Hall", at, { { "item", 10 }, { "i", 9 } }, R"(item["Prize"].text = vspecPrize(i + 1); item["Prize"].adjustScale();)") ||
        !AddFunctions(now, { "GTmodeProject", "MissionRoot" }, { FunctionText("vspecPrize", { "mission" }, R"~(
            i = PresentData::condition_carlist.size - 1;
            while (i >= 0) {
                if (PresentData::condition_carlist[i] == "mission_1st") {
                    group = PresentData::detail_carlist[i];
                    if (group.substr(1, 1) == ",") { from = group.substr(0, 1); to = group.substr(2); }
                    else { from = group.substr(0, 2); to = group.substr(3); }
                    if (mission >= from.toInt()) {
                        car = main::menu::MCarData::GetCarName(PresentData::content_carlist[i]);
                        if (main::game.present.getByRace(i)) { car = car + "  (won)"; }
                        return "Missions " + from + " to " + to + " win:  " + car;
                    }
                }
                i = i - 1;
            }
            return "";
        )~") }, false))
        return false;
    d.swap(now);
    return true;
}
bool NextPrizesLayout(std::string& t)
{
    return AddChild(t, { "StatusRoot" }, Node("TextFace", Box("NextPrize", "24 58 375 18", kWonText))) &&
        AddChild(t, { "StatusRoot" }, Node("TextFace", Box("NextCourse", "24 80 375 18", kWonText)));
}
bool NextPrizes(std::string& d)
{
    std::string now = d;
    if (!InsertText(now, "init", "PlayerName::playername", 0, { { "context", 0 } }, "vspecNext(context);") ||
        !AddFunctions(now, { "GTmodeProject", "StatusRoot" }, { FunctionText("vspecNext", { "context" }, R"(
            NextPrize.text = "";
            NextCourse.text = "";
            i = PresentData::condition_carlist.size - 1;
            while (i >= 0) {
                if (PresentData::condition_carlist[i] == "achievement") {
                    if (!main::game.present.getByRace(i)) {
                        NextPrize.text = "At " + PresentData::detail_carlist[i] + "%% complete:  " + main::menu::MCarData::GetCarName(PresentData::content_carlist[i]);
                    }
                }
                i = i - 1;
            }
            week = main::game.calendar.getElapsedWeek();
            i = PresentTimeData::condition_carlist.size - 1;
            while (i >= 0) {
                if (!main::game.present.getByTime(i)) {
                    left = PresentTimeData::detail_carlist[i].toInt() - week;
                    if (left > 0) {
                        when = " weeks:  ";
                        if (left == 1) { when = " week:  "; }
                        NextCourse.text = "New course in " + left.toString() + when + context.translate(GTmodeProject, "CourseNameCaption", PresentTimeData::content_carlist[i]);
                    }
                }
                i = i - 1;
            }
            NextPrize.adjustScale();
            NextCourse.adjustScale();
        )") }, false))
        return false;
    d.swap(now);
    return true;
}

// Mod events (src/hal/mod_events.cpp): the halls' lists of EventData with ours at their ends. A list is an array of its own,
//   BeginnerHallEvents = [BeginnerHallEvents[0], ..., EventInfo("am_zzmy_cupx_0000")];
// made once AllEvents has the game's: the game's completion goes by AllEvents, and so leaves ours out.
std::vector<std::string> g_lines; // (what Insert's function gives)
std::vector<std::string> EventLines(uint32_t, uint32_t) { return g_lines; }
// the lists the game has not (Spec II's dealers: dodgeEvents ...), made as statics of EventData: a dealer's page shows its
// Event button when EventData has its list (DealerRoot, EventData.defined(dealer + "Events"))
std::vector<const hal::ModEventList*> g_newLists;
std::string g_eventInfo;
std::vector<std::string> EventListsLines(uint32_t slot, uint32_t)
{
    std::vector<std::string> c = g_lines;
    for (size_t k = 0; k < g_newLists.size(); k++)
    {
        const std::string& name = g_newLists[k]->list;
        c.push_back(Line(kStaticDefine, Text(name)));
        c.push_back(Line(kVariablePush, Word(2) + Text(name) + Text(name) + Word(slot + uint32_t(k))));
        c.push_back(Line(kStringConst, Text("Race_" + name.substr(0, name.size() - 6)))); // (a dealer's list: its pictures first)
        for (const std::string& code : g_newLists[k]->codes)
            for (const std::string& line : { Line(kVariablePush, g_eventInfo), Line(kEval), Line(kStringConst, Text(code)), Line(kCall, Word(1)), Line(kEval) })
                c.push_back(line);
        c.insert(c.end(), { Line(kArrayPush, Word(uint32_t(g_newLists[k]->codes.size() + 1))), Line(kAssign), Line(kPop) });
    }
    return c;
}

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
    g_lines.clear(), g_newLists.clear(), g_eventInfo = info;
    for (const hal::ModEventList& l : hal::ModEventsLists())
    {
        const std::string list = Variable(d, root, Own(l.list.c_str()));
        uint32_t had = 0; // how many the game's has: what its array takes, the first after it
        for (size_t i = 0; i < root.list.size() && !list.empty() && !had; i++)
            if (root.list[i].op == kVariablePush && !d.compare(root.list[i].operands, list.size(), list))
                for (; i < root.list.size() && !had; i++)
                    if (root.list[i].op == kArrayPush)
                        memcpy(&had, &d[root.list[i].operands], 4);
        if (list.empty() && l.list.size() > 6 && islower(uint8_t(l.list[0])) && !l.list.compare(l.list.size() - 6, 6, "Events"))
        {
            g_newLists.push_back(&l), Log("events: %s, a dealer's list GT Mode has not, made", l.list.c_str());
            continue;
        }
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
    if (!Insert(d, root, at, EventListsLines, std::max<uint32_t>(1, uint32_t(g_newLists.size()))))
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
        if (!Insert(d, f, k + 2, EventLines))
            return false;
        d.replace(name, was.size(), now);
    }
    return true;
}

// Trade-in: a third button in the dealers' purchase window, by Cancel and Purchase. The car you are in goes in part
// exchange: what the garage would pay for it, up to the next 100, comes off the price (and is paid out where it is more).
// Its layout: a copy of Cancel, out of sight until the window has a use for it. What it brings up is the same window's other
// side, TradeSheet: the two cars side by side in GT4's own studio pictures, then the sum, the total in the window's dark bar
std::string TradeSheet(const std::string& cancel)
{
    const auto text = [](const char* name, const char* box, const char* colour, const char* font, int align, const char* scale, const std::string& more = {}) {
        return Node("TextFace", Box(name, box, std::string("text_color RGBA {") + colour + " 255}\nfont string {\"" + font + "\"}\nalign digit {" + std::to_string(align) + "}\nscale_x digit {" + scale + "}\nscale_y digit {" + scale + "}\n" + more));
    };
    const auto fill = [](const char* name, const char* box, const char* rgba) { return Node("ColorFace", Box(name, box, std::string("color [1] {\nRGBA {") + rgba + "}\n}\n")); };
    const auto says = [](const char* what) { return std::string("text string {\"") + what + "\"}\n"; };
    Lines all{ text("title", "22 7 390 20", "0 0 0", "hb_24", 4, "0.75", says("Trade-in")) };
    for (const bool other : { false, true })
        all.push_back(Node("Composite", Box(other ? "New" : "Old", other ? "223 40 189 146" : "22 40 189 146", Children({ fill("card", "0 0 189 146", "255 255 255 110"), fill("strip", "0 0 189 21", "77 77 77 255"),
            Node("ColorChipFace", Box("chip", "6 2.5 6 16", "image_path0 string {\"image/arcade/car/chip_metalic.png\"}\nimage_path1 string {\"image/arcade/car/chip_solid.png\"}\n")),
            text("caption", "18 0 165 21", "200 200 200", "hm_16", 6, "0.8", says(other ? "New car" : "Your car")), Node("ImageFace", Box("image", "14 21 160 100")),
            text("name", "5 121 179 22", "0 0 0", "hm_16", 4, "0.8") }))));
    all.push_back(text("th0", "22 197 190 24", "0 0 0", "hm_16", 6, "0.85", says("Price")));
    all.push_back(text("td0", "214 200 188 24", "77 77 77", "hb_24", 8, "0.85"));
    all.push_back(fill("rule0", "22 223 390 1", "77 77 77 130"));
    all.push_back(text("th1", "22 227 190 24", "0 0 0", "hm_16", 6, "0.85", says("Trade-in value")));
    all.push_back(text("td1", "214 230 188 24", "77 77 77", "hb_24", 8, "0.85"));
    all.push_back(fill("rule1", "22 253 390 1", "77 77 77 130"));
    all.push_back(fill("bar", "22 266 390 27", "77 77 77 255"));
    all.push_back(text("th2", "28 267 190 25", "200 200 200", "hm_16", 6, "0.9"));
    all.push_back(text("td2", "214 270 188 25", "200 200 200", "hb_24", 8, "1.05"));
    all.push_back(text("td2_red", "214 270 188 25", "230 134 0", "hb_24", 8, "1.05"));
    all.push_back(text("short", "22 300 390 20", "150 70 0", "hm_16", 4, "0.8", says("Not enough credits")));
    // its buttons, where the window's own two are
    std::string yes = cancel, no = cancel;
    const auto swap = [](std::string& t, const char* a, const char* b) { if (const size_t at = t.find(a); at != std::string::npos) t.replace(at, strlen(a), b); };
    swap(no, "geometry rectangle {80 8 120 32}", "geometry rectangle {102 345 120 32}");
    swap(yes, "geometry rectangle {80 8 120 32}", "geometry rectangle {222 345 120 32}");
    swap(yes, "name string {\"Cancel\"}", "name string {\"Ok\"}");
    swap(yes, "key string {\"cancel\"}", "text string {\"Trade-in\"}");
    all.push_back(no + "\n");
    all.push_back(yes + "\n");
    return Node("Composite", Box("TradeSheet", "0 0 430 386", "visible digit {0}\n" + Children(all)));
}
bool TradeInLayout(std::string& t)
{
    const size_t dialog = t.find("name string {\"BuyCarDialog\"}");
    const size_t buttons = dialog == std::string::npos ? dialog : t.find("name string {\"Buttons\"}", dialog);
    const size_t cancel = buttons == std::string::npos ? buttons : t.find("name string {\"Cancel\"}", buttons);
    const size_t buy = cancel == std::string::npos ? cancel : t.find("name string {\"Buy\"}", cancel);
    if (buy == std::string::npos || buy - buttons > 5000)
        return false;
    const size_t from = t.rfind("Composite {", cancel);
    std::string trade = t.substr(from, t.rfind("Composite {", buy) - from);
    trade.resize(trade.find_last_not_of(" \t\r\n") + 1); // (ends at its closing brace)
    const std::string sheet = TradeSheet(trade);
    for (const auto& [a, b] : { std::pair<std::string, std::string>{ "name string {\"Cancel\"}", "name string {\"Trade\"}\nvisible digit {0}" },
             { "geometry rectangle {80 8 120 32}", "geometry rectangle {255 8 120 32}" }, { "key string {\"cancel\"}", "text string {\"Trade-in\"}" } })
    {
        const size_t at = trade.find(a);
        if (at == std::string::npos)
            return false;
        trade.replace(at, a.size(), b);
    }
    std::string now = t;
    if (!AddChild(now, { "BuyCarDialog", "Buttons" }, trade + "\n") || !AddChild(now, { "BuyCarDialog", "Pane" }, sheet))
        return false;
    t.swap(now);
    return true;
}
// the slot of a function's own variable, as the game's code has it; ~0: none of that name. at: where it is first used
uint32_t SlotOf(const std::string& d, const Function& f, const char* name, size_t& at)
{
    const std::string mine = Word(1) + Text(name);
    for (at = 0; at < f.list.size(); at++)
        if (f.list[at].op == kVariablePush && !d.compare(f.list[at].operands, mine.size(), mine))
        {
            uint32_t slot;
            memcpy(&slot, &d[f.list[at].operands + mine.size()], 4);
            return slot;
        }
    return ~0u;
}
bool TradeIn(std::string& d)
{
    std::string now = d;
    // what the dealer gives (0: no car, or one worth nothing), and whether a full garage may buy all the same
    const Lines window{ FunctionText("tradeValue", { "context" }, R"(
            if (!main::game.garage.hasRidingCar()) { return 0; }
            return (main::game.garage.riding_car.getUsedSellPrice() + 99) / 100 * 100;
        )"),
        FunctionText("tradeFull", { "context" }, R"(
            if (main::game.garage.isFull()) {
                if (BuyCarDialog::tradeValue(context) > 0) { return 1; }
            }
            return 0;
        )") };
    const Lines sheet{ FunctionText("tradeCar", { "context", "box", "label" }, R"(
            image = box["image"];
            path = main::menu::MUtility::GetFormatString("@synth", "carpict:" + label);
            image.x = 14.0; image.y = 21.0; image.w = 160.0; image.h = 100.0;
            if (path == "") {
                path = "piece/car_mini/" + label + ".img";
                image.x = 13.0; image.y = 26.0; image.w = 162.0; image.h = 87.0;
            }
            image.from_disk = 1;
            image.image_path = path;
            image.doInitialize(context);
            box["chip"].doInitialize(context);
            box["name"].adjustScale();
        )"),
        // the window goes down, turns over and comes up again, as it does to open
        FunctionText("tradeTurn", { "context", "on" }, R"(
            context.cursor_visible = 0;
            Pane.actor.destinationY = 448.0;
            Pane.actor.out = 1;
            context.sync(0.3);
            Pane::VBox.visible = !on;
            Pane::line.visible = !on;
            Pane::TradeSheet.visible = on;
            Pane.actor.out = 0;
            if (on) {
                if (Pane::TradeSheet::Ok.insensitive) { BuyCarDialog.setFocus(Pane::TradeSheet::Cancel); }
                else { BuyCarDialog.setFocus(Pane::TradeSheet::Ok); }
            }
            else { BuyCarDialog.setFocus(Pane::VBox::Buttons::Trade); }
            context.sync(0.3);
            context.cursor_visible = 1;
        )") };
    const Lines button{ FunctionText("onActivate", { "context" }, R"(
            main::sound.play("ok");
            S = Pane::TradeSheet;
            value = BuyCarDialog::tradeValue(context);
            mine = main::game.garage.riding_car;
            S["Old"]["name"].text = mine.short_name;
            S["Old"]["chip"].setData(mine);
            BuyCarDialog::tradeCar(context, S["Old"], mine.getCarLabel());
            S["New"]["name"].text = Pane::VBox::Title::label.text;
            if (BuyCarDialog::current_gcar != nil) {
                price = BuyCarDialog::current_gcar.getUsedPrice();
                S["New"]["chip"].setData(BuyCarDialog::current_gcar);
                BuyCarDialog::tradeCar(context, S["New"], BuyCarDialog::current_gcar.getCarLabel());
            }
            else {
                price = main::menu::MCarData::GetPrice(BuyCarDialog::current_car);
                S["New"]["chip"].setData(BuyCarRoot::CarFace.car_data, BuyCarRoot::current_col);
                BuyCarDialog::tradeCar(context, S["New"], main::menu::MCarData::GetCarLabel(BuyCarDialog::current_car));
            }
            pay = price - value;
            S["td0"].text = "Cr. " + main::menu::MUtility::GetMoneyString(price);
            S["td1"].text = "- Cr. " + main::menu::MUtility::GetMoneyString(value);
            S["th2"].text = "To pay";
            total = "Cr. 0";
            if (pay > 0) { total = "Cr. " + main::menu::MUtility::GetMoneyString(pay); }
            if (pay < 0) {
                S["th2"].text = "You receive";
                total = "Cr. " + main::menu::MUtility::GetMoneyString(0 - pay);
            }
            enough = main::game.isEnoughMoney(pay);
            S["td2"].text = total;
            S["td2_red"].text = total;
            S["td2"].visible = enough;
            S["td2_red"].visible = !enough;
            S["short"].visible = !enough;
            S["Ok"].insensitive = !enough;
            BuyCarDialog::tradeTurn(context, 1);
            return 2;
        )") };
    // (Back and the sheet's Cancel: close() below turns the window over again)
    const Lines no{ FunctionText("onActivate", { "context" }, R"(
            main::sound.play("cancel");
            BuyCarDialog::result = 0;
            BuyCarDialog::close(context);
            return 2;
        )") };
    const Lines yes{ FunctionText("onActivate", { "context" }, R"(
            main::sound.play("ok");
            BuyCarDialog::result = 2;
            BuyCarDialog::close(context);
            return 2;
        )") };
    const std::initializer_list<const char*> buy{ "GTmodeProject", "BuyCarDialog", "Pane", "VBox", "Buttons", "Buy" };
    if (!AddFunctions(now, { "GTmodeProject", "BuyCarDialog" }, window, false) || !AddFunctions(now, { "GTmodeProject", "BuyCarDialog" }, sheet, false) ||
        !AddFunctions(now, { "GTmodeProject", "BuyCarDialog", "Pane", "VBox", "Buttons", "Trade" }, button, true, buy) ||
        !AddFunctions(now, { "GTmodeProject", "BuyCarDialog", "Pane", "TradeSheet", "Cancel" }, no, true, buy) ||
        !AddFunctions(now, { "GTmodeProject", "BuyCarDialog", "Pane", "TradeSheet", "Ok" }, yes, true, buy) ||
        !InsertText(now, "close", "BuyCarDialog|destinationY", 0, { { "context", 0 } }, R"(
            if (Pane::TradeSheet.visible) {
                if (BuyCarDialog::result != 2) {
                    BuyCarDialog::tradeTurn(context, 0);
                    return;
                }
            }
        )"))
        return false;
    // the window as it opens: three buttons in the row, or GT4's two where they were
    Function f;
    if (!Find(now, "onInitialize", "YourMoney", f) || f.list.size() < 2 || !InsertText(now, "onInitialize", "YourMoney", f.list.size() - 1, { { "context", 0 } }, R"(
            Pane::TradeSheet.visible = 0;
            Pane::VBox.visible = 1;
            Pane::line.visible = 1;
            show = 0;
            if (!sell) {
                if (BuyCarDialog::tradeValue(context) > 0) { show = 1; }
                if (showroom) {
                    if (main::menu::MCarData::NotForSell(current_car)) { show = 0; }
                }
                if (main::game.garage.isFull()) { Pane::VBox::Buttons::Buy.insensitive = 1; }
            }
            Pane::VBox::Buttons::Trade.visible = show;
            if (show) { Pane::VBox::Buttons::Cancel.x = 15; Pane::VBox::Buttons::Buy.x = 135; }
            else { Pane::VBox::Buttons::Cancel.x = 80; Pane::VBox::Buttons::Buy.x = 200; }
        )"))
        return false;
    // Purchase on the car's page: past the full garage's refusal (isFull() != tradeFull()), then, before the new car goes in
    // the garage, the old one out. One entry in the diary, the purchase: a sale's would cost a second day
    if (!Find(now, "onActivate", "putBuyNewCarEvent", f))
        return false;
    const size_t full = After(now, f, kAttributePush, Text("isFull"), kCall) + 1; // (the call's eval)
    if (full >= f.list.size() || f.list[full].op != kJumpZero ||
        !Insert(now, f, full, [](uint32_t slot, uint32_t) {
            return Lines{ Line(kVariablePush, Path({ "BuyCarDialog", "tradeFull" }, slot)), Line(kEval), Local("context", 0), Line(kEval), Line(kCall, Word(1)), Line(kEval), Line(kBinaryOperator, Text("!=")) };
        }) ||
        !Find(now, "onActivate", "putBuyNewCarEvent", f))
        return false;
    size_t at, bought;
    const uint32_t price = SlotOf(now, f, "price", at), res = SlotOf(now, f, "res", at), idx = SlotOf(now, f, "idx", bought);
    if (price == ~0u || res == ~0u || idx == ~0u || !InsertText(now, "onActivate", "putBuyNewCarEvent", bought, { { "context", 0 }, { "price", price }, { "res", res } }, R"(
            if (res == 2) {
                price = price - BuyCarDialog::tradeValue(context);
                main::game.garage.delCar(main::game.garage.riding_car.getGarageIndex());
            }
        )"))
        return false;
    // and the new car's page: when it is now the only one, straight in, with no "Get in this car now?" (what its Yes does)
    if (!InsertText(now, "start_phase0", "Pane0", 0, { { "context", 0 } }, R"(
            if (BuyCarDialog::result == 2) {
                BuyCarDialog::result = 0;
                if (main::game.garage.count == 1) {
                    context.sync(1.0);
                    GetCarRoot::start_phase1(context, 1);
                    return;
                }
            }
        )"))
        return false;
    d.swap(now);
    return true;
}

// A race's own Result page, after a race of the Synthesizer's or the builder's (projects quick-event, quick-championship):
// the driver level card, above the table
bool XpResultLayout(std::string& t)
{
    return AddChild(t, { "AfterRoot" }, XpCard(168, 4, "hb_24", 1.2)); // (GT4's race pages have not the menus' tr_30)
}
bool XpResult(std::string& d, const char* project)
{
    std::string now = d;
    const std::string known = std::string(project) + "::AfterRoot";
    Function f;
    if (!Find(now, "onInitialize", "AfterRoot|numberOfEntries", f) || f.list.size() < 2 ||
        !InsertText(now, "onInitialize", "AfterRoot|numberOfEntries", f.list.size() - 1, { { "context", 0 } }, "AfterRoot::vspecXpSee(context);") ||
        !AddFunctions(now, { project, "AfterRoot" }, XpFunctions("AfterRoot", "", "AfterRoot[\"XpCard\"]", 4), false, {}, known.c_str()))
        return false;
    d.swap(now);
    return true;
}
bool XpResultEvent(std::string& d) { return XpResult(d, "RaceEventProject"); }
bool XpResultChamp(std::string& d) { return XpResult(d, "ChampionshipProject"); }

struct Patch
{
    const char *file, *what;
    bool (*apply)(std::string& d);
    const char* feature; // its switch (src/hal/vspec_features.h); "": on with Z-tune
};
constexpr Patch kPatches[] = {
    { "projects/gtmode/gtmode.adc", "Extreme Events at International B", ExtremeAtInternationalB, "extreme_b" },
    { "projects/gtmode/gtmode.adc", "Endurance events at 20%", EnduranceAt20, "endurance_20" },
    { "projects/gtmode/gtmode.adc", "A question before the Replay Theater", ConfirmTheater, "confirm_theater" },
    { "projects/gtmode/gtmode.adc", "Garage makers A to Z", MakersAToZ, "makers_az" },
    { "projects/gtmode/gtmode.adc", "Rigidity Refresher at a quarter of the car's value", RefresherPrice, "refresher_price" },
    { "projects/gtmode/gtmode.adc", "The tip about a new car's tyres", TyreTip, "road_tyres" },
    { "projects/gtmode/gtmode.adc", "Power limits as shown", PowerLimit, "power_limits" },
    { "projects/gtmode/gtmode.adc", "Cars you own marked in the showrooms", OwnedInShowroom, "owned_marks" },
    { "projects/gtmode/gtmode.adc", "Cars you own marked at the used car lots", OwnedInUsedLots, "owned_marks" },
    { "projects/gtmode/gtmode.adc", "Rare and Tuned cars with badges at the used car lots", UsedLotTags, "random_lots" },
    { "projects/gtmode/gtmode.mproject", "Rare and Tuned badges at the used car lots, the rows", UsedTagsLayout, "random_lots" },
    { "projects/gtmode/gtmode.adc", "The week on the Home page", HomeWeek, "home_week" },
    { "projects/gtmode/gtmode.adc", "L2 and R2 on the world map", MapShortcuts, "map_shortcuts" },
    { "projects/gtmode/gtmode.adc", "The paint's name on the prize car page", PrizePaint, "prize_paint" },
    { "projects/gtmode/gtmode.adc", "Best A-spec points on event pages", BestPoints, "best_points" },
    { "projects/gtmode/gtmode.adc", "Any car in events already won", WonAnyCar, "any_car_won" },
    { "projects/gtmode/gtmode.adc", "The prize car on event pages", PrizeCar, "prize_car" },
    { "projects/gtmode/gtmode.adc", "Opponents on event pages", Opponents, "opponents" },
    { "projects/gtmode/gtmode.adc", "Spec II's cylinder rules", CylinderRule, "cylinder_rules" },
    { "projects/gtmode/gtmode.adc", "Garage columns for engine, its size, length, year, mileage and oil", CareerSortKeys, "garage_columns" },
    { "projects/arcade/arcade.adc", "Garage columns for engine, its size, length and year", ArcadeSortKeys, "garage_columns" },
    { "projects/arcade/arcade.mproject", "The Z-tune logo on the title screen", TitleLogoLayout, "title_logo" },
    { "projects/gtmode/gtmode.mproject", "Home's line about your car", HomeCarLayout, "home_car" },
    { "projects/gtmode/gtmode.mproject", "GT Auto's paint shop, its page", PaintLayout, "paint_shop" },
    { "projects/gtmode/gtmode.adc", "GT Auto's paint shop", PaintShop, "paint_shop" },
    { "projects/gtmode/gtmode.mproject", "GT Auto's Full Restoration, its button", RestoreLayout, "restoration" },
    { "projects/gtmode/gtmode.adc", "GT Auto's Full Restoration", Restore, "restoration" },
    { "projects/gtmode/gtmode.mproject", "To the garage from an event's page, its mark", EventGarageLayout, "event_garage" },
    { "projects/gtmode/gtmode.adc", "To the garage from an event's page", EventGarage, "event_garage" },
    { "projects/gtmode/gtmode.mproject", "A Garage button on events' info windows, its place", EventInfoGarageLayout, "event_garage" },
    { "projects/gtmode/gtmode.adc", "A Garage button on events' info windows", EventInfoGarage, "event_garage" },
    { "projects/gtmode/gtmode.mproject", "This week's sales, Home's line", SalesLayout, "sales" },
    { "projects/gtmode/gtmode.adc", "This week's sales at the showrooms", Sales, "sales" },
    { "projects/gtmode/gtmode.mproject", "Maker wheels at the Wheel Shop, the pages", WheelLayout, "maker_wheels" },
    { "projects/gtmode/gtmode.adc", "Maker wheels at the Wheel Shop", WheelShop, "maker_wheels" },
    { "projects/gtmode/gtmode.adc", "Your car's power, weight and engine on the Home page", HomeCar, "home_car" },
    { "projects/gtmode/gtmode.adc", "About the car, in the showrooms", AboutInShowroom, "descriptions" },
    { "projects/gtmode/gtmode.mproject", "The showrooms' Description button", AboutLayout, "descriptions" },
    { "projects/gtmode/gtmode.adc", "About the car, in the garage's car view", AboutInCarView, "descriptions" },
    { "projects/gtmode/gtmode.adc", "A tuned used car's Parts button", UsedLotParts, "random_lots" },
    { "projects/gtmode/gtmode.mproject", "A tuned used car's Parts button, its layout", UsedPartsLayout, "random_lots" },
    { "projects/gtmode/gtmode.adc", "Trade-in at the dealers", TradeIn, "trade_in" },
    { "projects/gtmode/gtmode.mproject", "Trade-in at the dealers, its button", TradeInLayout, "trade_in" },
    { "projects/gtmode/gtmode.adc", "The engine's name on a car's data sheet", EngineOnSheet, "engine_names" },
    { "projects/gtmode/gtmode.mproject", "Quick Menu, its page", QuickLayout, "quick_menu" },
    { "projects/gtmode/gtmode.adc", "Quick Menu on Select", QuickMenu, "quick_menu" },
    { "projects/gtmode/gtmode.mproject", "Event Synthesizer, its page", SynthLayout, "synth" },
    { "projects/gtmode/gtmode.adc", "Event Synthesizer", Synth, "synth" },
    { "projects/gtmode/gtmode.mproject", "Championship Builder, its page", ChampLayout, "champ" },
    { "projects/gtmode/gtmode.mproject", "Championship Builder, L2/R2 on the course screen", CourseHintLayout, "champ" },
    { "projects/gtmode/gtmode.adc", "Championship Builder", Champ, "champ" },
    { "projects/gtmode/gtmode.adc", "Championship Builder, its prize car", ChampPrize, "champ" },
    { "projects/gtmode/gtmode.mproject", "The Auction, its place and pages", AuctionLayout, "auction" },
    { "projects/gtmode/gtmode.adc", "The Auction", Auction, "auction" },
    { "projects/gtmode/gtmode.adc", "The Auction's new car page", AuctionGetCar, "auction" },
    { "projects/gtmode/gtmode.mproject", "Your times on the licence pages, their line", LicenseTimesLayout, "licence_times" },
    { "projects/gtmode/gtmode.adc", "Your times on the licence pages", LicenseTimes, "licence_times" },
    { "projects/gtmode/gtmode.mproject", "Prize cars in the licence hall, their lines", LicensePrizesLayout, "licence_prizes" },
    { "projects/gtmode/gtmode.adc", "Prize cars in the licence hall", LicensePrizes, "licence_prizes" },
    { "projects/gtmode/gtmode.mproject", "Prize cars of the missions, their line", MissionPrizesLayout, "licence_prizes" },
    { "projects/gtmode/gtmode.adc", "Prize cars of the missions", MissionPrizes, "licence_prizes" },
    { "projects/gtmode/gtmode.mproject", "The next prize car and course in Game Status, their lines", NextPrizesLayout, "next_prizes" },
    { "projects/gtmode/gtmode.adc", "The next prize car and course in Game Status", NextPrizes, "next_prizes" },
    { "projects/gtmode/gtmode.adc", "The AWD conversion's name in the tune shop", AwdName, "awd" },
    { "projects/gtmode/gtmode.adc", "Parts fit at once: no timer bar", InstantParts, "instant_parts" },
    { "projects/gtmode/gtmode.adc", "Parts fitted when bought, without asking", InstantFit, "instant_parts" },
    { "projects/gtmode/gtmode.adc", "The AWD conversion's name when it is bought", AwdTitle, "awd" },
    { "projects/gtmode/gtmode.mproject", "Championship Builder, the courses' photos", ChampPhotosLayout, "champ" },
    { "projects/gtmode/gtmode.adc", "Championship Builder, single events page", ChampEventsTitle, "champ" },
    { "projects/quick-event/quick-event.mproject", "Driver XP on the Result page, its card", XpResultLayout, "synth" },
    { "projects/quick-event/quick-event.adc", "Driver XP on the Result page", XpResultEvent, "synth" },
    { "projects/quick-championship/quick-championship.mproject", "Driver XP on a round's Result page, its card", XpResultLayout, "champ" },
    { "projects/quick-championship/quick-championship.adc", "Driver XP on a round's Result page", XpResultChamp, "champ" },
    { "projects/setting/setting.adc", "Power limits as shown", PowerLimit, "power_limits" },
    { "projects/option/option.adc", "Course Registration with courses not open yet", SavedCourses, "saved_courses" },
    { "projects/arcade/US_carlist.adc", "The plain Ford GT in Arcade", ArcadePlainFordGT, "plain_ford_gt" },
    { "projects/arcade/US_carlist.adc", "Hidden cars in Arcade", ArcadeHidden, "hidden_cars" },
    { "projects/arcade/US_carlist.adc", "Vauxhall's cars in Arcade", ArcadeVauxhall, "vauxhall" },
    { "projects/arcade/US_carlist.adc", "Spec II's cars in Arcade", ArcadeSpecII, "" },
    { "projects/gtmode/US_carlist.adc", "The plain Ford GT at the dealer's", PlainFordGT, "plain_ford_gt" },
    { "projects/gtmode/US_carlist.adc", "Hidden cars at their makers'", SellHidden, "hidden_cars" },
    { "projects/gtmode/US_carlist.adc", "Vauxhall's dealership", Vauxhall, "vauxhall" },
    { "projects/gtmode/US_carlist.adc", "Spec II's cars at their makers'", SellSpecII, "" },
    { "projects/gtmode/US_carlist.adc", "The events' prize cars", ShufflePrizes, "" },
    { "projects/gtmode/US_carlist.adc", "Earned prize cars at the dealers'", EarnedPrizes, "earned_prizes" },
};

bool Same(const char* path, const char* file)
{
    const size_t n = path ? strlen(path) : 0, w = strlen(file);
    return n >= w && !strcmp(path + n - w, file) && (n == w || path[n - w - 1] == '/');
}
}

std::vector<hal::VspecVolumeFile> hal::VspecVolume(const std::function<std::vector<uint8_t>(const char*)>& read)
{
    if (!VspecOn())
        return {};
    std::vector<VspecVolumeFile> files;
    if (VspecFeature("champ"))
        for (const CoursePhoto& p : CoursePhotos())
            files.push_back({ p.path.c_str(), p.bytes });
    std::vector<Picture> showroom = Unpack(read(kShowroomPack));
    const auto put = [](std::vector<Picture>& pack, const Picture& p) {
        const auto at = std::lower_bound(pack.begin(), pack.end(), p.name, [](const Picture& a, const std::string& b) { return a.name < b; });
        if (at == pack.end() || at->name != p.name)
            pack.insert(at, p);
    };
    // GT Auto's two pages show paints with the showrooms' pictures
    std::vector<Picture> wing = Unpack(read(kWingPack)), garage = Unpack(read(kAutoPack));
    size_t chips = 0;
    for (const Picture& p : showroom)
        if (!wing.empty() && !garage.empty() && (p.name == kChips[0] || p.name == kChips[1]))
            put(wing, p), put(garage, p), chips++;
    for (const Picture& p : Unpack(read(kTunePack)))
        if (p.name == kRestoreImage && !garage.empty())
            put(garage, p), g_restoreImage = true;
    if (g_chips = chips == 2; g_chips)
        files.push_back({ kWingPack, Pack(wing) }), files.push_back({ kAutoPack, Pack(garage) });
    for (const Picture& p : Unpack(read(kGaragePack)))
        if (p.name == kSheet && !showroom.empty())
        {
            put(showroom, p);
            g_sheet = true;
            break;
        }
    std::vector<Picture> map = Unpack(read(kMapPack));
    mods::Bytes home;
    for (const Picture& p : map)
        if (p.name == "image/gtmode/map/home.mdl") home = p.data;
    for (MapIcon* icon : { &g_mapAuction, &g_mapChamp, &g_mapSynth })
        if (!home.empty() && VspecFeature(icon->feature))
        {
            const float* w = icon->model.shadow;
            const mods::Bytes made = mods::MakeIcon(home, IconModel(icon->model), { w[0], w[1], w[2], w[3] });
            if (icon->on = !made.empty(); icon->on)
                put(map, { icon->path, made });
            Log("vspec: the map's %s, %zu bytes", icon->path, made.size());
        }
    if (g_mapAuction.on || g_mapChamp.on || g_mapSynth.on)
        files.push_back({ kMapPack, Pack(map) });
    if (hal::VspecFeature("random_lots") && !showroom.empty())
    {
        const mods::Image icon = mods::ReadImage(kPartsIconPng, sizeof kPartsIconPng);
        if (!icon.empty())
            put(showroom, { kPartsPicture, mods::MakePicture(icon, icon.w, icon.h, 256) }), g_partsPicture = true;
        size_t drawn = 0;
        const auto add = [&](const char* name, const unsigned char* png, size_t size) {
            const mods::Image image = mods::ReadImage(png, size);
            if (!image.empty())
                put(showroom, { name, mods::MakePicture(image, image.w, image.h, 256) }), drawn++;
        };
        add(kPartsLeft, kPartsSheetLPng, sizeof kPartsSheetLPng), add(kPartsRight, kPartsSheetRPng, sizeof kPartsSheetRPng), add(kPartsTick, kPartsTickPng, sizeof kPartsTickPng);
        g_partsSheet = drawn == 3;
    }
    if (hal::VspecFeature("auction") && !showroom.empty())
    {
        const mods::Image bid = mods::ReadImage(kAuctionBidPng, sizeof kAuctionBidPng), leave = mods::ReadImage(kAuctionLeavePng, sizeof kAuctionLeavePng);
        if (!bid.empty() && !leave.empty())
        {
            put(showroom, { kAuctionBidPicture, mods::MakePicture(bid, bid.w, bid.h, 256) }), put(showroom, { kAuctionLeavePicture, mods::MakePicture(leave, leave.w, leave.h, 256) });
            const auto more = [&](const char* name, const unsigned char* png, size_t size) {
                const mods::Image image = mods::ReadImage(png, size);
                put(showroom, { name, mods::MakePicture(image, image.w, image.h, 256) });
            };
            more(kAuctionJumpPicture, kAuctionJumpPng, sizeof kAuctionJumpPng);
            more(kAuctionSheet, kAuctionSheetPng, sizeof kAuctionSheetPng);
            more(kAuctionTick, kAuctionTickPng, sizeof kAuctionTickPng);
            more(kAuctionCross, kAuctionCrossPng, sizeof kAuctionCrossPng);
            g_auctionIcons = true;
            const mods::Image hall = mods::ReadImage(kAuctionHallPng, sizeof kAuctionHallPng), env = mods::ReadImage(kAuctionEnvPng, sizeof kAuctionEnvPng);
            if (g_auctionHall = !hall.empty() && !env.empty(); g_auctionHall)
                put(showroom, { kAuctionHall, mods::MakePicture(hall, hall.w, hall.h, 256) }), put(showroom, { kAuctionEnv, mods::MakePicture(env, env.w, env.h, 256) });
        }
        size_t bars = 0;
        const std::vector<Picture> got = Unpack(read(kGetCarPack));
        for (const Picture& p : got)
            if (p.name == kAuctionBarPictures[0] || p.name == kAuctionBarPictures[1])
                put(showroom, p), bars++;
        g_auctionBar = g_auctionIcons && bars == 2;
        std::vector<Picture> lot = Unpack(read(kUsedLotPack));
        const mods::Image emblem = mods::ReadImage(kAuctionEmblemPng, sizeof kAuctionEmblemPng);
        if (!lot.empty() && !emblem.empty())
        {
            for (const Picture& p : got) // the list's button (GT4's own)
                if (p.name.compare(0, 20, "image/DesignWork/bt_") == 0)
                    put(lot, p);
            put(lot, { kAuctionEmblem, mods::MakePicture(emblem, emblem.w, emblem.h, 256) });
            files.push_back({ kUsedLotPack, Pack(lot) });
            g_auctionEmblem = true;
        }
    }
    if (g_sheet || g_partsPicture || g_auctionIcons)
        files.push_back({ kShowroomPack, Pack(showroom) });
    if (!g_sheet)
        Log("vspec: the showrooms' Description button goes without its picture");
    if (VspecFeature("title_logo"))
    {
        std::vector<Picture> title = Unpack(read(kTitlePack));
        const mods::Image logo = mods::ReadImage(kZtuneLogoPng, sizeof kZtuneLogoPng);
        if (!title.empty() && !logo.empty())
        {
            put(title, { kTitleLogo, mods::MakePicture(logo, logo.w, logo.h, 256) });
            files.push_back({ kTitlePack, Pack(title) });
            g_titleLogo = true;
        }
        else
            Log("vspec: the title screen goes without the Z-tune logo (%s)", title.empty() ? "its pack isn't as expected" : "the picture did not load");
    }
    // Spec II's course, from the user's own image (docs/SPECII-ASSETS.md): its name, and its pictures for World Circuits
    if (SpecIIOn())
    {
        for (const char* path : { "projects/gtmode/US/rtext.rt2", "projects/arcade/US/rtext.rt2" })
        {
            std::vector<uint8_t> t = read(path);
            const std::vector<uint8_t> theirs = SpecIIFile(path);
            size_t n = CopyTexts(t, theirs, "tt_valencia");
            if (!strcmp(path, "projects/gtmode/US/rtext.rt2") && !SpecIIEvents().empty()) // the headings of Spec II's dealers' events
                for (const char* maker : { "INFO|Race_dodge", "INFO|Race_ford", "INFO|Race_jaguar", "INFO|Race_ruf" })
                    n += CopyTexts(t, theirs, maker);
            if (n)
                files.push_back({ path, std::move(t) }), Log("Spec II image: %s: %zu texts", path, n);
        }
        std::vector<Picture> world = Unpack(read("projects/gtmode/US/RealCircuit.gpb")), arcade = Unpack(SpecIIFile("projects/arcade/US/CourseRoot.gpb"));
        const auto from = [&](const char* name) {
            for (const Picture& p : arcade)
                if (p.name == name)
                    return p.data;
            return std::vector<uint8_t>{};
        };
        const std::pair<const char*, std::vector<uint8_t>> add[] = {
            { "image/piece/crs_logo/tt_valencia.png", SpecIIFile("piece/crs_logo/tt_valencia.img") },
            { "image/piece/crs_map_l/tt_valencia.png", from("image/piece/crs_map/tt_valencia.png") },
            { "image/gtmode/course/img_tt_valencia.png", from("image/arcade/crs/tt_valencia.png") },
        };
        size_t n = 0;
        for (const auto& [name, data] : add)
            if (!world.empty() && !data.empty())
                put(world, { name, data }), n++;
        if (n)
            files.push_back({ "projects/gtmode/US/RealCircuit.gpb", Pack(world) });
        Log("Spec II image: Comunitat Valenciana in World Circuits, %zu of 3 pictures", n);
        // Spec II's events (vspec.cpp): their tickets in the halls' lists, Spec II's pictures under our names
        // (the halls' tickets are named for the event, the dealers', Endurance's and Japan's ts_ and then the event; the dealers
        // GT4 has not have Spec II's whole pack, its tickets renamed)
        for (const char* hall : { "projects/gtmode/US/BeginnerHall.gpb", "projects/gtmode/US/ProfessionalHall.gpb", "projects/gtmode/US/ExtremeHall.gpb",
                 "projects/gtmode/US/EnduranceHall.gpb", "projects/gtmode/US/RaceJapanese.gpb", "projects/gtmode/US/Race_honda.gpb",
                 "projects/gtmode/US/Race_toyota.gpb", "projects/gtmode/US/Race_dodge.gpb", "projects/gtmode/US/Race_ford.gpb",
                 "projects/gtmode/US/Race_jaguar.gpb", "projects/gtmode/US/Race_ruf.gpb" })
        {
            if (SpecIIEvents().empty())
                break;
            const std::vector<Picture> theirs = Unpack(SpecIIFile(hall));
            std::vector<Picture> ours = Unpack(read(hall));
            if (ours.empty())
                ours = theirs;
            size_t added = 0;
            for (const SpecIIEvent& e : SpecIIEvents())
                for (const Picture& p : theirs)
                    for (const char* pre : { "", "ts_" })
                        if (!ours.empty() && p.name == "image/gtmode/event/ticket/" + std::string(pre) + e.theirs + ".png")
                            put(ours, { "image/gtmode/event/ticket/" + std::string(pre) + e.series + ".png", p.data }), added++;
            if (added)
                files.push_back({ hall, Pack(ours) }), Log("Spec II image: %s: %zu event tickets", hall, added);
        }
    }
    return files;
}

static bool SkipPatch(const char* what)
{
    const char* skip = getenv("GT4_VSPEC_SKIP");
    if (!skip || !*skip)
        return false;
    const bool keep = *skip == '!'; // !a|b: leave out every change whose name has neither in
    const std::string list = skip + keep;
    for (size_t at = 0; at <= list.size();)
    {
        size_t bar = list.find('|', at);
        if (bar == std::string::npos)
            bar = list.size();
        const std::string one = list.substr(at, bar - at);
        if (!one.empty() && strstr(what, one.c_str()))
            return !keep;
        at = bar + 1;
    }
    return keep;
}

// every car any prize gives (vspec.h)
std::set<std::string> hal::VspecPrizeCars()
{
    std::set<std::string> cars;
    const std::vector<uint8_t> b = DiscVolumeFile("projects/gtmode/US_carlist.adc");
    const std::string d(b.begin(), b.end());
    Prizes p;
    if (d.empty() || !ReadPrizes(d, p))
    {
        Log("vspec: the prize cars did not read");
        return cars;
    }
    for (const size_t at : p.content)
        cars.insert(StringAt(d, at));
    for (const PrizeForSale& c : kPrizesForSale)
        cars.insert(c.label);
    return cars;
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
        if (*p.feature && !VspecFeature(p.feature))
        {
            Log("vspec: %s: left out (%s is off)", p.what, p.feature);
            continue;
        }
        if (SkipPatch(p.what)) // (tests: GT4_VSPEC_SKIP, names or parts of names split by |: leave out the changes whose names have one in)
        {
            Log("vspec: %s: left out (GT4_VSPEC_SKIP)", p.what);
            continue;
        }
        if (text.empty())
        {
            const std::vector<uint8_t> d = DiscVolumeFile(p.file);
            text.assign(d.begin(), d.end());
        }
        const bool done = !text.empty() && p.apply(text);
        changed |= done;
        Log("vspec: %s: %s", p.what, done ? "in" : "the file is not as expected, left as it is");
    }
    const char* used = path ? strstr(path, "usedcar/") : nullptr;
    if (used && VspecOn() && (VspecFeature("used_cars") || VspecFeature("random_lots")) && (used == path || used[-1] == '/') && strlen(used) == 23 && !strncmp(used + 8, "US_used", 7) && !strcmp(used + 19, ".adc"))
    {
        unsigned week = strtoul(used + 15, nullptr, 10);
        const std::vector<uint8_t> d = DiscVolumeFile(used);
        text.assign(d.begin(), d.end());
        if (const uint32_t salt = hal::UsedLotsSalt())
        {
            // the file is the week's of the hundred: past the hundredth week, the true one
            if (const int real = gt4_used_week(); real >= 0 && unsigned(real) % 100 == week)
                week = unsigned(real);
            changed = !text.empty() && RandomUsedCars(text, week, salt);
            Log("used lots: week %u: %s", week, changed ? "drawn" : "the list is not as expected, left as GT4's");
        }
        else if (VspecFeature("used_cars"))
        {
            int swapped = 0;
            changed = !text.empty() && UsedCars(text, week, swapped);
            Log("vspec: used cars, week %u: %s%d of our own", week, changed ? "" : "the list is not as expected, ", swapped);
        }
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
    if (!VspecFeature("arcade_laps"))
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
