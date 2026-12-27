// The real gearboxes' side that isn't the car's: the switch, and which gearbox each car has (gearbox_data.h, from
// docs/car-gearboxes.csv). The gearboxes: src/game/include/gearbox.h; in the race: src/game/runtime/gearbox.c.
#include <windows.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iterator>
#include <mutex>
#include <string>
#include <vector>

#include "hal/game_abi.h"
#include "hal/mod_cars.h"
#include "hal/modules.h"
#include "hal/rygar/features.h"
#include "hal/rygar/gearbox.h"
#include "hal/rygar/gearbox_data.h"
#include "hal/rygar/gearbox_sound.h"
#include "hal/rygar/storage.h"
#include "hal/rygar/texts.h"
#include "hal/script_patch.h"
#include "hal/spu2.h"
#include "host/log.h"

using namespace hal;

// bit 0: on; bit 1: what is mistreated wears out
extern "C" int GT4_GAME_ABI gt4_gearbox_option(void)
{
    if (!ModuleFeatureOn(rygar::kId, "gearbox"))
        return 0;
    return 1 | (ModuleOptionValue(rygar::kId, "gearbox_wear") > 0 ? 2 : 0);
}

// gearbox.h's GBX_ of a car; a mod's car has its donor's. -1: no telling, the car is all GT4's
extern "C" int GT4_GAME_ABI gt4_gearbox_of(const char* label)
{
    const auto listed = [](const std::string& car) {
        const auto end = std::end(rygar::kGearboxes);
        const auto at = std::lower_bound(std::begin(rygar::kGearboxes), end, car, [](const rygar::CarGearbox& c, const std::string& l) { return c.car < l; });
        return at != end && at->car == car ? int(at->gearbox) : -1;
    };
    const std::string car = label ? label : "";
    const int own = listed(car);
    return own >= 0 ? own : listed(mods::DonorOf(car));
}

// The clutches of the cars you own, worn by use: rygar.ini [clutch], "<car>@<the day it came in>" = how worn the car's own, a
// single-plate, a twin-plate and a triple-plate one are, in 1/100000. (Two of a car bought the same day share them.)
namespace
{
std::array<int, 4> Clutches(const std::string& key)
{
    std::array<int, 4> worn{};
    const std::string all = rygar::Kept("clutch", key);
    const char* p = all.c_str();
    for (int& w : worn)
    {
        char* end = nullptr;
        w = std::clamp(int(strtol(p, &end, 10)), 0, 100000);
        p = *end == ',' ? end + 1 : end;
    }
    return worn;
}
void KeepClutches(const std::string& key, const std::array<int, 4>& worn)
{
    std::string all;
    for (const int w : worn)
        all += (all.empty() ? "" : ",") + std::to_string(w);
    rygar::Keep("clutch", key, all == "0,0,0,0" ? "" : all);
}
std::string ClutchKey(const char* label, int day) { return std::string(label ? label : "") + "@" + std::to_string(day); }
}
// parts: gearbox.h's, 1 the car's own .. 4 a triple-plate
extern "C" int GT4_GAME_ABI gt4_gearbox_worn(const char* label, int day, int parts)
{
    return parts >= 1 && parts <= 4 ? Clutches(ClutchKey(label, day))[size_t(parts - 1)] : 0;
}
extern "C" void GT4_GAME_ABI gt4_gearbox_wears(const char* label, int day, int parts, int worn)
{
    if (parts < 1 || parts > 4)
        return;
    const std::string key = ClutchKey(label, day);
    std::array<int, 4> all = Clutches(key);
    all[size_t(parts - 1)] = std::clamp(worn, 0, 100000);
    KeepClutches(key, all);
}

// GT Auto's new clutch: "price" as a number (0: there is nothing to renew), "ask" and "none" what it says, "do" has it fitted ("1")
extern "C" const char* GT4_GAME_ABI gt4_gearbox_mine(int* day, int* parts); // src/game/runtime/gearbox.c
std::string hal::rygar::ClutchText(const std::string& what)
{
    // the shops' prices of the upgraded ones (the disc's CLUTCH.dbt); the car's own is not sold by itself, so it is ours
    static constexpr struct { const char* name; int price; } kClutches[] = { { "", 1000 }, { "single-plate ", 1700 }, { "twin-plate ", 2700 }, { "triple-plate ", 4700 } };
    alignas(8) static int day, parts; // (the game's side writes them: not on the stack, which may lie above 4 GB)
    const std::string label = gt4_gearbox_mine(&day, &parts);
    const int gearbox = label.empty() ? -1 : gt4_gearbox_of(label.c_str());
    const bool wears = !label.empty() && gearbox > 0 && gt4_gearbox_option() == 3 && parts >= 1 && parts <= 4;
    const int worn = wears ? gt4_gearbox_worn(label.c_str(), day, parts) / 1000 : 0; // percent
    if (what == "price")
        return worn > 0 ? std::to_string(kClutches[parts - 1].price) : "0";
    if (what == "done")
        return Say("clutch.done");
    if (what == "none")
        return Say(label.empty() ? "clutch.nocar" : gearbox <= 0 ? "clutch.auto" : "clutch.new");
    if (what == "ask" && worn > 0)
    {
        char b[200];
        snprintf(b, sizeof b, Say("clutch.ask"), worn, kClutches[parts - 1].name, kClutches[parts - 1].price / 1000, kClutches[parts - 1].price % 1000);
        return b;
    }
    if (what == "do" && worn > 0)
    {
        gt4_gearbox_wears(label.c_str(), day, parts, 0);
        Log("rygar: gearbox: %s has a new clutch (%d %% worn)", label.c_str(), worn);
        return "1";
    }
    return "";
}

namespace
{
using namespace hal::script;
}
// its place: between the oil and the words above it, which Z-tune's two leave free
bool hal::rygar::ClutchLayout(std::string& t)
{
    return AddChild(t, { "GTAutoRoot" }, Node("Composite", Box("Clutch", "196 171 72 78", "can_focus digit {1}\ntooltip digit {1}\nhas_script digit {1}\ncursor_align digit {2}\n"
        "tooltip_key string {\"" + std::string(Say("clutch.tip")) + "\"}\n" +
        Children({ Node("ImageFace", Box("bg", "6 0 60 60", "image_path string {\"piece/rygar/clutch.img\"}\nfrom_disk digit {1}\n")),
            Node("TextFace", Box("label", "0 56 72 20", "scale vector {1 1.1}\nrotate digit {-5}\nskew vector {-10 0}\ntext_color RGBA {0 0 0 255}\nfont string {\"hc_20\"}\nscale_x digit {0.95}\nscale_y digit {0.9}\n"
                "shadow digit {2}\nshadow_color RGBA {0 0 0 76}\ntext string {\"" + std::string(Say("clutch")) + "\"}\n")) }))));
}
bool hal::rygar::ClutchScript(std::string& d)
{
    const Lines button{ FunctionText("onActivate", { "context" }, R"(
            if (!sureNoSuspended(context, 0)) { return 2; }
            price = main::menu::MUtility::GetFormatString("@rygar", "clutch|price").toInt();
            if (price == 0) {
                main::sound.play("disable");
                openConfirmDialog(context, 2, main::menu::MUtility::GetFormatString("@rygar", "clutch|none"));
                return 2;
            }
            main::sound.play("ok");
            if (openConfirmDialog(context, 1, main::menu::MUtility::GetFormatString("@rygar", "clutch|ask"))) {
                if (sureEnoughMoney(context, price)) {
                    if (main::menu::MUtility::GetFormatString("@rygar", "clutch|do") == "1") {
                        main::game.incMoney(-price);
                        refreshMoney(GTAutoRoot);
                        openConfirmDialog(context, 0, main::menu::MUtility::GetFormatString("@rygar", "clutch|done"));
                    }
                }
            }
            return 2;
        )") };
    return AddFunctions(d, { "GTmodeProject", "GTAutoRoot", "Clutch" }, button, true, { "GTmodeProject", "WheelPopup" });
}

// Its sound, pulled by the mix's thread
namespace
{
std::mutex g_soundLock;
rygar::GearboxSound g_sound;
rygar::GearboxSound::Wanted g_soundWanted;
uint64_t g_soundAt = 0;
bool PullSound(int16_t* out, uint32_t frames)
{
    std::lock_guard guard(g_soundLock);
    if (GetTickCount64() - g_soundAt > 120) // (paused, or the race is over)
        g_soundWanted.grind = g_soundWanted.starter = 0;
    if (g_sound.Silent() && g_soundWanted.grind <= 0 && g_soundWanted.starter <= 0)
        return false;
    static std::vector<float> made;
    made.resize(size_t(frames) * 2);
    g_sound.Render(made.data(), frames, g_soundWanted);
    for (size_t i = 0; i < made.size(); i++)
        out[i] = int16_t(std::clamp(made[i] * 26000.0f, -32000.0f, 32000.0f));
    return true;
}
}
// once a picture: what is heard now. grind, starter, left, right in 1/1000; teeth passing in a second; the engine's turns in 1000 s
extern "C" void GT4_GAME_ABI gt4_gearbox_noise(int grind, int teeth, int starter, int crank, int left, int right)
{
    static std::once_flag once;
    if (grind > 0 || starter > 0)
        std::call_once(once, [] { spu2::SetGearbox(PullSound); });
    std::lock_guard guard(g_soundLock);
    g_soundWanted = { float(grind) / 1000, float(teeth), float(starter) / 1000, float(crank) / 1000, float(left) / 1000, float(right) / 1000 };
    g_soundAt = GetTickCount64();
}
