// GT4's own Options screen, the ReGPU section: the port's settings on pages in the game's own widgets.
//
// The option screen is a project file, /projects/option/option.mproject: text, the pages' widgets as a
// tree, which the game reads through hFileIO.read. As it is read (gt4_regpu_read, from hFileIO__read's
// override) the port's pages are written into it, in the same words the game's own setting pages are.
// The tiles that open them, and what their buttons do, are src/game/runtime/regpu_options.c.
//
// The words are English: the game's own come from its text files by page, and these pages have none. (A
// help line is a key, and one the game has no text for shows as it is. No % signs: the text code eats them.)

#include "hal/game_abi.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "hal/cockpit_seat.h"
#include "hal/menu_scripts.h"
#include "hal/modules.h"
#include "hal/rygar/features.h"
#include "hal/rygar/weather.h"
#include "hal/vspec.h"
#include "host/events.h"
#include "host/log.h"
#include "host/presenter.h"
#include "host/settings.h"
#include "host/wheel.h"
#include "game/include/hud_show.h"

namespace
{
struct Choice
{
    const char* text; // as the page shows it
    double value;
    const char* ini;  // as gt4.ini has it
};
struct Row
{
    const char* label;
    const char* tip; // the help line at the bottom of the screen
    const char* key; // gt4.ini's
    std::function<double()> get;
    std::function<void(double)> set; // null: from the next start (gt4.ini only)
    std::vector<Choice> choices;
    std::string (*more)() = nullptr; // what the help line says besides, as the page is read
};
struct Page
{
    const char* name;  // the page's, in the project
    const char* title; // the tile's words (and the help line's key while it is focused)
    const char* tip;
    const char* tile;  // the tile's picture, one of the game's own: image/option/<tile>.png
    std::vector<Row> rows;
    const char* over = "ReGPU "; // before the title, at the top of its pane
    int width = 320;             // the pane's
};

Settings& S() { return GetSettings(); }
// rows that take effect at the next start show what was chosen, not what runs
double g_scale = -1, g_grid = -1, g_vspecOn = -1;

const std::vector<Choice> kOnOff{ { "On", 1, "true" }, { "Off", 0, "false" } };
const std::vector<Choice> kRandom{ { "Original", 0, "false" }, { "Randomized", 1, "true" } };
const std::vector<Choice> kTriggerFeel{ { "Quick", 0.7, "0.7" }, { "Linear", 1, "1" }, { "Gentle", 1.5, "1.5" }, { "Very gentle", 2.2, "2.2" } };
const std::vector<Choice> kShowHide{ { "Show", 1, "true" }, { "Hide", 0, "false" } };
// a race HUD element's row (src/game/include/hud_show.h's ids; gt4.ini kHudKeys)
template <int I> Row HudRow(const char* label, const char* tip)
{
    return { label, tip, kHudKeys[I], [] { return double(S().hud[I]); }, [](double v) { S().hud[I] = v != 0; }, kShowHide };
}

// ---- Rygar Edition's two pages, made from its list of features and options (src/hal/rygar/features.h)
const char* Keep(std::string s) // text that stays (the pages' own is all literals)
{
    static std::deque<std::string> kept;
    return kept.emplace_back(std::move(s)).c_str();
}
std::string FromNext() { return hal::rygar::InChampionship() ? " Applies from your next championship." : ""; }
constexpr const char* kFromStart = " Restart the game to apply it.";
// The help line: what it is about and what follows it, or only the first sentence of it where the line is too short for all
std::string HelpLine(const std::string& about, const std::string& then)
{
    constexpr size_t most = 98; // in its narrower letters (PageText), over the whole screen
    const size_t first = about.find(". ");
    return (about.size() + then.size() > most && first != std::string::npos ? about.substr(0, first + 1) : about) + then;
}
Page RygarSwitches()
{
    Page p{ "RegpuRygar", "Rygar Edition", "Dynamic time and weather, qualifying, penalties, the used car dealer and more, each with its switch.", "Race", {}, "", 420 };
    p.rows.push_back({ "Rygar Edition", Keep(std::string("All of it, on or off.") + kFromStart), "rygar", [] { return double(hal::ModuleChosen("")); },
        [](double v) { hal::ModuleChoose("", v != 0); }, kOnOff });
    for (const hal::ModuleFeature& f : hal::rygar::kFeatures)
    {
        const bool race = !strcmp(f.when, "race");
        p.rows.push_back({ f.name, race ? f.about : Keep(HelpLine(f.about, kFromStart)), f.normal ? "rygar_off" : "rygar_on", [&f] { return double(hal::ModuleChosen(f.key)); },
            [&f](double v) { hal::ModuleChoose(f.key, v != 0); }, kOnOff, race ? FromNext : nullptr });
    }
    return p;
}
Page RygarNumbers()
{
    Page p{ "RegpuRygarMore", "Rygar options", "Rygar Edition's numbers: how often it rains, how bright the night is, penalties, payouts.", "Misc", {}, "", 420 };
    for (const hal::ModuleOption& o : hal::rygar::kOptions)
    {
        std::vector<Choice> choices;
        if (*o.choices)
            for (size_t at = 0, i = 0; at < strlen(o.choices); i++)
            {
                const std::string words = o.choices, word = words.substr(at, words.find('|', at) - at);
                std::string shown = word;
                shown[0] = char(toupper(uint8_t(shown[0])));
                choices.push_back({ Keep(shown), double(i), Keep(word) });
                at += word.size() + 1;
            }
        else
        {
            const auto number = [&](double v) {
                char text[24];
                snprintf(text, sizeof text, "%g", std::round(v * 100) / 100);
                return std::string(text);
            };
            double step = o.step; // as many as a list on the screen holds, the usual one among them
            for (const double by : { 2.0, 5.0, 10.0 })
                if ((o.most - o.least) / step > 10.5)
                    step = o.step * by;
            for (double v = o.least; v < o.most + step / 2; v += step)
            {
                if (o.normal > v - step + 1e-6 && o.normal < v - 1e-6)
                    choices.push_back({ Keep(number(o.normal) + " " + o.unit), o.normal, Keep(number(o.normal)) });
                choices.push_back({ Keep(number(v) + " " + o.unit), v, Keep(number(v)) });
            }
        }
        const char* of = "";
        for (const hal::ModuleFeature& f : hal::rygar::kFeatures)
            if (!strcmp(f.key, o.feature))
                of = f.name;
        // the name alone where it says what it is of, as "Night brightness" does; "Penalties: length"
        const bool alone = !strcmp(o.feature, "weather") || !strcmp(o.feature, "circuit");
        std::string label = alone && strcmp(o.key, "weather_odds") && strcmp(o.key, "weather_quality") ? o.name : std::string(alone ? "Weather" : of) + ": " + char(tolower(o.name[0])) + (o.name + 1);
        const bool rule = !strcmp(o.key, "penalty_s") || !strcmp(o.key, "dq_g") || !strcmp(o.key, "payout") || !strcmp(o.key, "weather_odds");
        p.rows.push_back({ Keep(label), o.about, Keep(std::string("rygar_") + o.key), [&o] { return hal::ModuleOptionValue(hal::rygar::kId, o.key); }, [](double) {}, std::move(choices),
            rule ? FromNext : nullptr });
    }
    return p;
}

const std::vector<Page>& Pages()
{
    static const std::vector<Page> pages = [] {
    std::vector<Page> all{
        { "RegpuGraphics", "Graphics", "The picture: resolution, shape, sharpness and frame rate.", "Color",
          {
              { "Display mode", "A window, or the whole screen.", "fullscreen", [] { return double(PresenterIsFullscreen()); },
                [](double v) { S().fullscreen = v != 0; PresenterSetFullscreen(v != 0); },
                { { "Fullscreen", 1, "true" }, { "Windowed", 0, "false" } } },
              { "Resolution", "Drawing resolution. The game must be restarted to apply it.", "render_scale",
                [] { return g_scale >= 0 ? g_scale : S().renderScale > 0 ? std::max(1.0, double(S().renderScale)) : 0.0; }, nullptr, // (a hand-set 0.25-0.5 shows 1x, not Native)
                { { "Native", 0, "native" }, { "1x (PS2)", 1, "1" }, { "2x (896p)", 2, "2" }, { "3x (1344p)", 3, "3" }, { "4x (1792p)", 4, "4" }, { "5x (2240p)", 5, "5" }, { "6x (2688p)", 6, "6" } } },
              { "Aspect ratio", "The shape of the picture.", "aspect", [] { return double(S().aspect); }, [](double v) { S().aspect = AspectMode(int(v)); },
                { { "Fill the screen", double(AspectMode::Native), "native" }, { "16:9", double(AspectMode::Wide), "16:9" }, { "4:3", double(AspectMode::Classic), "4:3" } } },
              { "Ultrawide races", "On a display wider than 16:9, races fill the whole screen.", "ultrawide", [] { return double(S().ultrawide); },
                [](double v) { S().ultrawide = v != 0; }, kOnOff },
              { "Clarity", "Sharper effects and scaling.", "clarity", [] { return double(S().clarity); }, [](double v) { S().clarity = v != 0; }, kOnOff },
              { "Deflicker", "The PS2's soft filter for interlaced TVs.", "deflicker", [] { return double(S().deflicker); }, [](double v) { S().deflicker = v != 0; }, kOnOff },
              { "Car detail", "How far off cars stay detailed. High and Ultra: a full mirror too.", "car_detail", [] { return double(S().carDetail); },
                [](double v) { S().carDetail = uint32_t(v); }, { { "Auto", 4, "auto" }, { "Original", 0, "original" }, { "High", 1, "high" }, { "Ultra", 2, "ultra" }, { "Max", 3, "max" } } },
              { "Texture packs", "Pictures from PCSX2 packs in the textures folder.", "texture_packs", [] { return double(S().texturePacks); },
                [](double v) { S().texturePacks = v != 0; }, kOnOff },
              { "VSync", "Waits for the display's refresh: no tearing, a little more input lag.", "vsync", [] { return double(S().vsync); }, [](double v) { S().vsync = v != 0; }, kOnOff },
              { "Max FPS", "A cap on pictures a second.", "max_fps", [] { return double(S().maxFps); }, [](double v) { S().maxFps = uint32_t(v); },
                { { "No limit", 0, "0" }, { "60", 60, "60" }, { "120", 120, "120" }, { "144", 144, "144" }, { "165", 165, "165" }, { "240", 240, "240" } } },
              { "Menu frame rate", "Smoother menus and showrooms. VSync and Max FPS still limit it.", "menu_fps", [] { return double(S().menuFps); },
                [](double v) { S().menuFps = uint32_t(v); }, { { "60 fps", 60, "60" }, { "120 fps", 120, "120" }, { "180 fps", 180, "180" }, { "240 fps", 240, "240" } } },
          } },
        { "RegpuEnhance", "Enhancements", "Sharp UI, race gauges, the triggers, sound and Z-tune.", "Misc",
          {
              { "Sharp UI", "The race HUD and text redrawn by hand, always sharp.", "sharp_ui", [] { return double(S().sharpHud); }, [](double v) { S().sharpHud = v != 0; }, kOnOff },
              { "Race gauge", "The chase view's revs, gear and speed.", "race_gauge", [] { return double(S().raceGauge); }, [](double v) { S().raceGauge = uint32_t(v); },
                { { "Original", 0, "original" }, { "Open arc", 1, "arc" }, { "Sweep", 2, "sweep" }, { "Heritage", 3, "heritage" }, { "Gear ring", 4, "ring" } } },
              { "Throttle trigger", "How R2's travel becomes throttle. Gentle gives finer control at first.", "trigger_response_right",
                [] { return double(S().triggerResponse[1]); }, [](double v) { S().triggerResponse[1] = float(v); }, kTriggerFeel },
              { "Brake trigger", "How L2's travel becomes braking. Gentle gives finer control at first.", "trigger_response_left",
                [] { return double(S().triggerResponse[0]); }, [](double v) { S().triggerResponse[0] = float(v); }, kTriggerFeel },
              { "Trigger effects", "A DualSense's triggers: brake resistance, ABS and wheelspin.", "trigger_effects", [] { return double(S().triggerEffects); },
                [](double v) { S().triggerEffects = v != 0; }, kOnOff },
              { "Sound filter", "The PS2's own soft sound, or a clearer one.", "sound_filter", [] { return double(S().clearSound); }, [](double v) { S().clearSound = v != 0; },
                { { "PS2", 0, "ps2" }, { "Clear", 1, "clear" } } },
              { "Z-tune", "Our GT Mode overhaul. Restart the game to apply it.", "vspec", [] { return g_vspecOn >= 0 ? g_vspecOn : double(hal::VspecOn()); }, nullptr,
                { { "On", 1, "true" }, { "Off", 0, "false" } } },
              { "Prize cars", "The cars you win. Randomized deals them out by the seed set in the launcher.", "random_prizes",
                [] { return double(S().randomPrizes); }, [](double v) { S().randomPrizes = v != 0; }, kRandom },
              { "Event tracks", "Where events race. Randomized deals the tracks out by the seed set in the launcher.", "random_tracks",
                [] { return double(S().randomTracks); }, [](double v) { S().randomTracks = v != 0; }, kRandom },
          } },
        { "RegpuRace", "Races", "Bigger grids, longer races, race starts, the drivers and physics.", "Race",
          {
              { "Cars on grid", "Cars in every race. The game must be restarted to apply it.", "grid_cars", [] { return g_grid > 0 ? g_grid : double(S().gridCars); }, nullptr,
                { { "6 (PS2)", 6, "6" }, { "7", 7, "7" }, { "8", 8, "8" }, { "9", 9, "9" }, { "10", 10, "10" }, { "11", 11, "11" }, { "12", 12, "12" },
                  { "13", 13, "13" }, { "14", 14, "14" }, { "15", 15, "15" }, { "16", 16, "16" }, { "18", 18, "18" },
                  { "20", 20, "20" }, { "24", 24, "24" }, { "28", 28, "28" }, { "32", 32, "32" },
                  { "40", 40, "40" }, { "48", 48, "48" }, { "56", 56, "56" }, { "64", 64, "64" }, { "80", 80, "80" }, { "96", 96, "96" }, { "112", 112, "112" }, { "128", 128, "128" } } },
              { "Convertibles", "Roofs down in races. Original does so with two cars at most.", "roofs_down", [] { return double(S().roofsDown); }, [](double v) { S().roofsDown = v != 0; },
                { { "Original", 0, "false" }, { "Roof down", 1, "true" } } },
              { "Smooth drivers", "The drivers' arms and hands drawn rounder.", "driver_smooth", [] { return double(S().driverSmooth); }, [](double v) { S().driverSmooth = v != 0; },
                { { "Original", 0, "false" }, { "Smooth", 1, "true" } } },
              { "Driver's body", "In the cockpit view: hands on the wheel and the gear lever, feet on the pedals.", "driver_arms", [] { return double(S().driverArms); }, [](double v) { S().driverArms = v != 0; },
                { { "Off", 0, "false" }, { "On", 1, "true" } } },
              { "Cockpit mirrors", "The cockpit's mirrors show the road behind; this lowers the frame rate. Follow: they turn with your head (VR).", "cockpit_mirrors", [] { return double(S().cockpitMirrors); }, [](double v) { S().cockpitMirrors = uint32_t(v); },
                { { "Off", 0, "off" }, { "On", 1, "on" }, { "Follow", 2, "follow" } } },
              { "Cockpit framing", "How close the cockpit view is. Its height, distance, angle and more: Camera on the race pause menu.", "cockpit_framing", [] { return double(SeatFraming()); }, [](double v) { SetSeatFraming(int(v)); },
                { { "Standard", kFramingStandard, "standard" }, { "Close", kFramingClose, "close" }, { "Wide", kFramingWide, "wide" } } },
              { "Head movement", "The cockpit view moves with the driver's head: in corners, under braking, over bumps. Not in VR.", "cockpit_head", [] { return double(S().cockpitHead); }, [](double v) { S().cockpitHead = float(v); },
                { { "Off", 0, "0" }, { "Slight", 50, "50" }, { "Normal", 100, "100" }, { "Strong", 150, "150" } } },
              { "Cockpit sunlight", "In 3D cabins: sun through the windows, and the shadows of pillars and roof.", "cockpit_sun", [] { return double(S().cockpitSun); }, [](double v) { S().cockpitSun = v != 0; },
                { { "Off", 0, "false" }, { "On", 1, "true" } } },
              { "Cockpit surfaces", "In 3D cabins: plastic, leather and cloth, each with its own grain and shine.", "cockpit_detail", [] { return double(S().cockpitDetail); }, [](double v) { S().cockpitDetail = v != 0; },
                { { "Off", 0, "false" }, { "On", 1, "true" } } },
              { "Cockpit glass", "In 3D cabins: faint reflections in the windscreen and windows, and haze against the sun.", "cockpit_glass", [] { return double(S().cockpitGlass); }, [](double v) { S().cockpitGlass = v != 0; },
                { { "Off", 0, "false" }, { "On", 1, "true" } } },
              { "Career laps", "More laps in GT Mode events and championships, from the next race.", "lap_multiplier", [] { return double(S().lapMultiplier); },
                [](double v) { S().lapMultiplier = float(v); },
                { { "1x (PS2)", 1, "1" }, { "1.25x", 1.25, "1.25" }, { "1.5x", 1.5, "1.5" }, { "2x", 2, "2" }, { "2.5x", 2.5, "2.5" }, { "3x", 3, "3" }, { "4x", 4, "4" },
                  { "5x", 5, "5" }, { "10x", 10, "10" } } },
              { "Race start", "How races start: as the course has it, rolling, or from the grid.", "start_type", [] { return double(S().startType); },
                [](double v) { S().startType = uint32_t(v); }, { { "Original", 0, "original" }, { "Rolling", 1, "rolling" }, { "Standing", 2, "standing" } } },
              { "Computer drivers", "Modern drivers see you, leave room and cope with rain and snow. Automatic: in Rygar Edition.", "ai_drivers", [] { return double(S().aiDrivers); },
                [](double v) { S().aiDrivers = uint32_t(v); }, { { "Automatic", 0, "auto" }, { "Modern", 1, "modern" }, { "Original", 2, "original" } } },
              { "Their pace", "How fast the modern drivers are, in percent of what the event asks of them.", "ai_strength", [] { return double(S().aiStrength); },
                [](double v) { S().aiStrength = uint32_t(v); },
                { { "80%", 80, "80" }, { "85%", 85, "85" }, { "90%", 90, "90" }, { "95%", 95, "95" }, { "100%", 100, "100" }, { "105%", 105, "105" }, { "110%", 110, "110" } } },
              { "Mission waits", "Missions that hold your car while the others drive off.", "skip_mission_wait", [] { return double(S().skipMissionWait); },
                [](double v) { S().skipMissionWait = v != 0; }, { { "Original", 0, "false" }, { "Skip", 1, "true" } } },
              { "Driving aids", "ASM and TCS of every car in the garage and every race. One car can still have its own.", "driving_aids", [] { return double(S().drivingAids); },
                [](double v) { S().drivingAids = uint32_t(v); }, { { "Original", 0, "original" }, { "TCS only", 1, "tcs" }, { "Off", 2, "off" } } },
              { "Physics rate", "How often a race steps its cars. 60 Hz is the PS2's own.", "physics_hz", [] { return double(S().physicsHz); }, [](double v) { S().physicsHz = uint32_t(v); },
                { { "60 Hz", 60, "60" }, { "120 Hz", 120, "120" }, { "180 Hz", 180, "180" }, { "240 Hz", 240, "240" }, { "360 Hz", 360, "360" } } },
          } },
        { "RegpuWheel", "Wheel", "A steering wheel's force feedback and rotation.", "Steering",
          {
              { "Rotation", "The rotation your wheel's own software is set to.", "wheel_rotation", [] { return double(S().wheel.rotation); },
                [](double v) { S().wheel.rotation = float(v); },
                { { "270 deg", 270, "270" }, { "360 deg", 360, "360" }, { "450 deg", 450, "450" }, { "540 deg", 540, "540" }, { "720 deg", 720, "720" }, { "900 deg", 900, "900" },
                  { "1080 deg", 1080, "1080" } } },
              { "Strength", "Overall force feedback strength, in percent.", "ffb_gain", [] { return double(S().wheel.gain); }, [](double v) { S().wheel.gain = float(v); },
                { { "Off", 0, "0" }, { "5", 5, "5" }, { "10", 10, "10" }, { "15", 15, "15" }, { "20", 20, "20" }, { "25", 25, "25" }, { "30", 30, "30" },
                  { "35", 35, "35" }, { "40", 40, "40" }, { "45", 45, "45" }, { "50", 50, "50" }, { "55", 55, "55" }, { "60", 60, "60" }, { "65", 65, "65" },
                  { "70", 70, "70" }, { "75", 75, "75" }, { "80", 80, "80" }, { "85", 85, "85" }, { "90", 90, "90" }, { "95", 95, "95" }, { "100", 100, "100" } } },
              { "Road forces", "The weight of the steering, grip, bumps and kerbs.", "ffb_constant", [] { return double(S().wheel.constant); },
                [](double v) { S().wheel.constant = float(v); },
                { { "Off", 0, "0" }, { "25", 25, "25" }, { "50", 50, "50" }, { "75", 75, "75" }, { "100", 100, "100" }, { "125", 125, "125" }, { "150", 150, "150" }, { "200", 200, "200" } } },
              { "Damping", "Makes the wheel heavier to turn quickly.", "ffb_damper", [] { return double(S().wheel.damper); }, [](double v) { S().wheel.damper = float(v); },
                { { "Off", 0, "0" }, { "25", 25, "25" }, { "50", 50, "50" }, { "75", 75, "75" }, { "100", 100, "100" }, { "125", 125, "125" }, { "150", 150, "150" }, { "200", 200, "200" } } },
              { "Centring spring", "The spring that centres the wheel in the menus.", "ffb_spring", [] { return double(S().wheel.spring); }, [](double v) { S().wheel.spring = float(v); },
                { { "Off", 0, "0" }, { "25", 25, "25" }, { "50", 50, "50" }, { "75", 75, "75" }, { "100", 100, "100" }, { "125", 125, "125" }, { "150", 150, "150" }, { "200", 200, "200" } } },
              { "Reverse forces", "For a wheel whose forces push the wrong way.", "ffb_invert", [] { return double(S().wheel.invert); }, [](double v) { S().wheel.invert = v != 0; }, kOnOff },
          } },
        { "RegpuHud", "Race HUD", "What a race shows round the edges: the map, position and times.", "Screen",
          {
              HudRow<HUD_MAP>("Course map", "The map of the course, with the cars on it."),
              HudRow<HUD_POSITION>("Position", "Your place in the race."),
              HudRow<HUD_LAP>("Lap counter", "The lap you are on, of how many."),
              HudRow<HUD_CLOCK>("Lap timer", "This lap's time, at the top."),
              HudRow<HUD_LAP_TIMES>("Best and last lap", "Your best and last lap times, and the laps so far."),
          } },
        { "RegpuMeters", "Race meters", "The car's own meters: speed, revs, gear, G, tyres and fuel.", "Unit",
          {
              HudRow<HUD_SPEED>("Speedometer", "The speed."),
              HudRow<HUD_REVS>("Rev counter", "The revs and shift light, and the Race gauge if one is chosen."),
              HudRow<HUD_GEAR>("Gear", "The gear you are in, and the suggested gear."),
              HudRow<HUD_G_METER>("G meter", "The bar showing the sideways G."),
              HudRow<HUD_TYRES>("Tyre wear", "How worn the tyres are, in races where they wear."),
              HudRow<HUD_FUEL>("Fuel gauge", "The fuel left, and nitrous where the car has it."),
              HudRow<HUD_AIDS>("Warning lights", "The driving aid, brake and oil lights."),
              HudRow<HUD_PEDALS>("Throttle and brake", "Bars showing how hard the pedals are pressed, with a real gearbox the clutch too."),
          } },
        { "RegpuCamera", "Cameras", "The race views: GT3 style camera, Ultracam and looking around.", "Replay",
          {
              { "GT3 style camera", "The chase view follows the car loosely in corners, as GT3's did.", "gt3_camera", [] { return double(S().gt3Camera); },
                [](double v) { S().gt3Camera = v != 0; }, kOnOff },
              { "Bumper view", "In the view cycle: the view from the front bumper.", "race_view_bumper", [] { return double(S().raceViews[0]); },
                [](double v) { S().raceViews[0] = v != 0; }, kOnOff },
              { "Bonnet view", "In the view cycle: the view over the bonnet.", "race_view_bonnet", [] { return double(S().raceViews[1]); },
                [](double v) { S().raceViews[1] = v != 0; }, kOnOff },
              { "Chase view", "In the view cycle: GT4's chase view. Off, Ultracam takes its place if it is on.", "race_view_chase",
                [] { return double(S().raceViews[2]); }, [](double v) { S().raceViews[2] = v != 0; }, kOnOff },
              { "Bumper view lean", "The bumper view leans in corners with the car's body.", "bumper_lean", [] { return double(S().bumperLean); },
                [](double v) { S().bumperLean = v != 0; }, kOnOff },
              { "Crash blur", "Blurs the bumper view after a knock.", "crash_blur", [] { return double(S().crashBlur); },
                [](double v) { S().crashBlur = v != 0; }, kOnOff },
              { "Ultracam", "A close chase view, after GT4's own when you change view.", "chase_camera", [] { return double(S().chase.inCycle); },
                [](double v) { S().chase.inCycle = v != 0; }, kOnOff },
              { "Look around", "Turns the race camera with the right stick.", "look_camera", [] { return double(S().lookCamera); }, [](double v) { S().lookCamera = v != 0; }, kOnOff },
              { "Stick shifting", "Right stick up and down changes gear; left and right still looks.", "stick_shift", [] { return double(S().stickShift); },
                [](double v) { S().stickShift = v != 0; }, kOnOff },
              { "Showroom cars", "The right stick turns showroom and garage cars; click it to zoom.", "showroom_rotate", [] { return double(S().showroomRotate); },
                [](double v) { S().showroomRotate = v != 0; }, kOnOff },
          } },
    };
    if (!hal::VspecOn()) // Vspec's own rows
        for (Page& p : all)
            std::erase_if(p.rows, [](const Row& r) { return !strncmp(r.key, "random_", 7); });
    if (!Cockpits()) // nothing these do without the cockpit view
        for (Page& p : all)
            std::erase_if(p.rows, [](const Row& r) {
                return !strncmp(r.key, "cockpit_", 8) || !strcmp(r.key, "driver_arms") || !strcmp(r.key, "driver_smooth") || !strcmp(r.key, "roofs_down");
            });
#if GT4_MACOS // no wheels or texture packs there yet
    std::erase_if(all, [](const Page& p) { return !strcmp(p.name, "RegpuWheel"); });
    for (Page& p : all)
        std::erase_if(p.rows, [](const Row& r) { return !strcmp(r.key, "texture_packs"); });
#endif
    all.push_back(RygarSwitches());
    if (hal::ModuleOn(hal::rygar::kId))
        all.push_back(RygarNumbers());
    return all;
    }();
    return pages;
}

// ---- the pages as the project file has them

std::string Rect(double x, double y, double w, double h)
{
    const auto n = [](double v) { return std::to_string(int(std::lround(v))); };
    return " geometry rectangle {" + n(x) + " " + n(y) + " " + n(w) + " " + n(h) + "}\n";
}
std::string Name(const std::string& s) { return " name string {\"" + s + "\"}\n"; }
std::string Words(const std::string& s) { return " text string {\"" + s + "\"}\n"; }
std::string Children(const std::vector<std::string>& c)
{
    std::string t = " children [" + std::to_string(c.size()) + "] {\n";
    for (const std::string& s : c)
        t += s;
    return t + " }\n";
}
std::string Node(const char* type, const std::string& body) { return std::string(type) + " {\n" + body + "}\n"; }
std::string Color(std::initializer_list<const char*> c)
{
    std::string t = " color [" + std::to_string(c.size()) + "] {\n";
    for (const char* s : c)
        t += std::string("  RGBA {") + s + "}\n";
    return t + " }\n";
}
std::string ColorFace(const char* name, const std::string& rect, std::initializer_list<const char*> c) { return Node("ColorFace", Name(name) + rect + Color(c)); }
std::string Packed(double w, double h) // a row of the pane's column
{
    return " minimum_width digit {" + std::to_string(int(w)) + "}\n minimum_height digit {" + std::to_string(int(h)) + "}\n";
}
// a nine-piece frame: middle, top, bottom, left, right, then its corners (image/<dir><name>.png; null: the game's default)
std::string Frame(const std::string& head, std::initializer_list<const char*> images, int fw, int fh)
{
    static const char* const part[] = { "", "t_", "b_", "l_", "r_", "tl_", "tr_", "bl_", "br_" };
    std::string t = head;
    int i = 0;
    for (const char* s : images)
    {
        if (s)
            t += std::string(" ") + part[i] + "image_path string {\"image/" + s + ".png\"}\n";
        i++;
    }
    if (fw)
        t += " frame_width digit {" + std::to_string(fw) + "}\n frame_height digit {" + std::to_string(fh) + "}\n";
    return Node("FrameImageFace", t);
}
#define DW "DesignWork/"

std::string Item(int i, const char* text) // a pull-down's line
{
    return Node("Composite",
                Name("I" + std::to_string(i)) + Rect(0, 24 * i, 160, 24) +
                    Children({ Node("ColorFace", Name("bgf") + " visible_condition digit {2}\n visible_compare digit {2}\n" + Rect(-1, 0, 161, 24) + Color({ "184 132 46 222" })),
                               Node("ImageFace", Name("dot") + " visible_condition digit {1}\n visible_compare digit {1}\n" + Rect(4, 10, 4, 4) + Color({ "71 71 80 255" }) +
                                                     " image_path string {\"image/system/dot.png\"}\n"),
                               Node("TextFace", Name("label") + Rect(10, 1, 128, 24) + " text_color RGBA {0 0 0 255}\n font string {\"hm_16\"}\n align digit {3}\n" + Words(text)) }));
}

std::string RowText(const Row& r, int i, int y, int width, int high)
{
    std::vector<std::string> items{ ColorFace("bg", "", { "191 191 191 210" }) };
    for (size_t k = 0; k < r.choices.size(); k++)
        items.push_back(Item(int(k), r.choices[k].text));
    const std::string popup = Node("Composite", Name("popup") + Rect(0, 0, 160, 24) +
                                                    Children({ ColorFace("shadow", Rect(2, 2, 160, 24), { "0 0 0 120" }), Node("VBox", Name("vbox") + Rect(0, 0, 160, 24) + Children(items)) }));
    const std::string menu =
        Node("OptionMenu",
             Name("OptionMenu") + " tooltip digit {1}\n" + Rect(width - 170, high / 2 - 12, 160, 24) + " cursor_align digit {3}\n tooltip_key string {\"" + HelpLine(r.tip, r.more ? r.more() : "") + "\"}\n" +
                 Children({ Frame(Name("bg") + " visible_compare digit {10}\n",
                                  { "arcade/common/popup_item_button", DW "txtarea_3", DW "txtarea_4", nullptr, nullptr, DW "txtarea_1", DW "popup_pulldown1", DW "txtarea_2", DW "popup_pulldown2" }, 21, 12),
                            Frame(Name("bga") + " visible_condition digit {2}\n visible_compare digit {10}\n",
                                  { "arcade/common/popup_item_button_o", DW "txtarea_3", DW "txtarea_4", nullptr, nullptr, DW "txtarea_1", DW "popup_pulldown_o1", DW "txtarea_2", DW "popup_pulldown_o2" }, 21, 12),
                            popup }));
    return Node("Composite", Name("R" + std::to_string(i)) + " packing digit {1}\n" + Rect(0, y, width, high) + Packed(width, high) +
                                 Children({ ColorFace("bg", "", { i & 1 ? "144 144 150 183" : "154 154 161 183" }),
                                            Node("TextFace", Name("label") + Rect(9, 0, width - 181, high) + " text_color RGBA {0 0 0 255}\n align digit {3}\n" + Words(r.label)), menu }));
}

std::string ButtonText(const char* name, const char* tip, int x)
{
    return Node("Composite",
                Name(name) + " can_focus digit {1}\n tooltip digit {1}\n" + Rect(x, 1, 120, 33) + " tooltip_key string {\"" + tip + "\"}\n" +
                    Children({ Frame(Name("bg") + Rect(0, 0, 120, 32), { nullptr, DW "bt_3", DW "bt_4", nullptr, nullptr, DW "bt_1", DW "bt_5", DW "bt_2", DW "bt_6" }, 0, 0),
                               Frame(Name("bgf") + " visible_condition digit {2}\n visible_compare digit {2}\n" + Rect(0, 0, 120, 32),
                                     { nullptr, DW "bt_o3", DW "bt_o4", nullptr, nullptr, DW "bt_o1", DW "bt_o5", DW "bt_o2", DW "bt_o6" }, 0, 0),
                               Node("TextFace", Name("label") + Rect(0, 1, 120, 32) + " text_color RGBA {0 0 0 255}\n font string {\"hm_16\"}\n" + Words(name)) }));
}

std::string PageText(const Page& p)
{
    // (above the help line: with eleven rows it begins higher up, with more they are lower)
    const int w = p.width, n = int(p.rows.size()), row = n > 11 ? 368 / n : 32, h = 20 + row * n + 34, y = std::min(std::max(50, 218 - h / 2), 430 - h);
    std::vector<std::string> pane{
        Frame(Name("bg") + " packing digit {1}\n" + Rect(2, 2, w, h) + Packed(w, h) + Color({ "0 0 0 127" }),
              { DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_L1", DW "4R_R1", DW "4R_L2", DW "4R_R2" }, 4, 4),
        Node("Composite", Name("Title") + " packing digit {1}\n" + Rect(0, 0, w, 20) + Packed(w, 20) +
                              Children({ Frame(Name("bg") + Color({ "41 34 29 255" }) + " round digit {8}\n",
                                               { DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_L1", DW "4R_R1", DW "4R_A", DW "4R_A" }, 4, 4),
                                         Node("TextFace", Name("title") + Rect(0, 2, w, 18) + " text_color RGBA {121 121 127 255}\n font string {\"hm_16\"}\n scale_x digit {0.875}\n scale_y digit {0.875}\n" +
                                                              Words(std::string(p.over) + p.title)) }))
    };
    for (int i = 0; i < n; i++)
        pane.push_back(RowText(p.rows[i], i, 20 + row * i, w, row));
    pane.push_back(Node("Composite", Name("Buttons") + " packing digit {1}\n" + Rect(0, 20 + row * n, w, 34) + Packed(w, 34) +
                                         Children({ Frame(Name("bg") + Color({ "171 171 178 205" }),
                                                          { DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_L2", DW "4R_R2" }, 4, 4),
                                                    ButtonText("Cancel", "Go back without changing anything.", w / 2 - 120), ButtonText("OK", "Use these settings, and keep them.", w / 2) })));
    return Node("RootWindow",
                Name(p.name) +
                    Children({ Node("ImageFace", Name("bg0") + Color({ "235 235 235 255" }) + " image_path string {\"image/option/opt_bg_4.png\"}\n"),
                               ColorFace("ColorFace2", Rect(0, 400, 640, 42), { "0 0 0 0", "0 0 0 0", "0 0 0 38", "0 0 0 38" }),
                               ColorFace("ColorFace", Rect(0, 0, 640, 70), { "0 0 0 50", "0 0 0 50", "0 0 0 0", "0 0 0 0" }),
                               ColorFace("ColorFace3", "", { "0 0 0 101", "0 0 0 0", "212 212 212 76", "255 255 255 76" }),
                               Node("VBox", Name("Pane") + " packing digit {1}\n" + Rect(320 - w / 2, y, w, h) + Packed(w, h) + " clip digit {0}\n" + Children(pane)),
                               Node("Composite", Name("ToolTip") + Rect(0, 438, 640, 42) +
                                                     Children({ ColorFace("bg", "", { "0 0 0 255" }),
                                                                Node("ToolTipFace", Name("tip") + Rect(0, 8, 640, 34) + " text_color RGBA {165 165 167 255}\n scale_x digit {" + (p.width > 320 ? "0.92" : "1.15") + "}\n scale_y digit {1.15}\n") })) }));
}

// where the project's closing brace is (npos: not all there yet), and its children's
size_t ProjectEnd(const std::string& t, size_t& childrenEnd)
{
    int depth = 0;
    bool quote = false;
    for (size_t i = 0; i < t.size(); i++)
    {
        const char c = t[i];
        if (c == '"')
            quote = !quote;
        else if (quote)
            continue;
        else if (c == '{')
            depth++;
        else if (c == '}')
        {
            if (--depth == 1)
                childrenEnd = i;
            else if (depth == 0)
                return i;
        }
    }
    return std::string::npos;
}

// the project with the port's pages after its own
bool AddPages(std::string& t)
{
    size_t close = 0;
    const size_t end = ProjectEnd(t, close);
    const size_t at = t.find("children [");
    if (end == std::string::npos || at == std::string::npos || close <= at)
        return false;
    t.resize(end + 1);
    std::string pages;
    for (const Page& p : Pages())
        pages += PageText(p);
    t.insert(close, pages);
    const size_t num = at + 10, numEnd = t.find(']', num);
    t.replace(num, numEnd - num, std::to_string(std::strtol(t.c_str() + num, nullptr, 10) + long(Pages().size())));
    return true;
}

const void* g_reading = nullptr; // the hFileIO being served
std::string g_text;
size_t g_at = 0;
std::string g_vspec; // a script or layout with Vspec's changes in, about to be read
// Tests and mod authors: GT4_SCRIPT_DUMP=a folder: every menu script and layout the mods change, as changed, written there
// at the first one read, to compare or take apart (tools/adc_dump.py)
void DumpScripts()
{
    static const char* folder = getenv("GT4_SCRIPT_DUMP");
    if (!folder || !*folder)
        return;
    const std::string to = std::string(folder) + "/";
    folder = nullptr;
    for (std::string name : hal::MenuScriptFiles())
    {
        std::string text;
        const bool changed = hal::MenuScript(name.c_str(), text);
        std::replace(name.begin(), name.end(), '/', '_');
        if (FILE* f = changed ? fopen((to + name).c_str(), "wb") : nullptr)
            fwrite(text.data(), 1, text.size(), f), fclose(f);
    }
}
const Page* PageAt(int p) { return p >= 0 && p < int(Pages().size()) ? &Pages()[p] : nullptr; }
const Row* RowAt(int p, int r)
{
    const Page* pg = PageAt(p);
    return pg && r >= 0 && r < int(pg->rows.size()) ? &pg->rows[r] : nullptr;
}
}

// hFileIO__read is about to fill its buffer (2 KB) from the file at path: 1 if it is served from here
extern "C" int GT4_GAME_ABI gt4_regpu_file(const void* io, const char* path, int start)
{
    if (!start)
        return g_reading && io == g_reading;
    // a menu project's file opened ("/projects/us/arcade/arcade.mproject"): its name, for the crash log's recent events
    if (const char* name = path ? strrchr(path, '/') : nullptr; name && strstr(name, ".mproject") && strcmp(name, "/cursor.mproject"))
        Event("project", "%.*s", int(strlen(name) - sizeof "/.mproject" + 1), name + 1);
    static const char want[] = "/option/option.mproject";
    const size_t n = path ? strlen(path) : 0, w = sizeof want - 1;
    if (n >= w && !strcmp(path + n - w, want))
        return 1;
    DumpScripts();
    std::string changed;
    const bool ours = hal::MenuScript(path, changed);
    hal::ModuleStatusWrite();
    if (ours)
    {
        g_vspec.swap(changed);
        return 1;
    }
    if (io == g_reading)
        g_reading = nullptr;
    return 0;
}
// fill buf (2 KB): read reads the next 2 KB of the real file into it (whole sectors: past the end of the
// file the last one holds what was there before)
extern "C" int GT4_GAME_ABI gt4_regpu_read(const void* io, int start, char* buf, int(GT4_GAME_ABI* read)(const void* io))
{
    if (start)
    {
        g_reading = io;
        g_text.clear();
        g_at = 0;
        g_text.swap(g_vspec);
        g_text.resize((g_text.size() + 0x7FF) & ~size_t(0x7FF), '\n');
    }
    if (start && g_text.empty())
    {
        size_t close = 0;
        for (int sectors = 0; sectors < 2048; sectors++)
        {
            const int n = read(io);
            if (n <= 0)
                break;
            g_text.append(buf, size_t(n));
            // (the brace count from the start again each time would be slow: only where one can end it)
            if (n < 0x800 || g_text.find("\n}", g_text.size() - std::min(g_text.size(), size_t(n) + 1)) != std::string::npos)
                if (ProjectEnd(g_text, close) != std::string::npos)
                    break;
        }
        const size_t had = g_text.size();
        const bool ok = AddPages(g_text);
        Log("regpu options: the option screen's project (%u bytes) %s", unsigned(had), ok ? "with the ReGPU pages" : "not as expected: left as it is");
        hal::VspecOptions(g_text);
        g_text.resize((g_text.size() + 0x7FF) & ~size_t(0x7FF), '\n');
    }
    const size_t n = std::min<size_t>(0x800, g_text.size() - g_at);
    memcpy(buf, g_text.data() + g_at, n);
    g_at += n;
    if (g_at >= g_text.size())
        std::string().swap(g_text), g_at = 0;
    return int(n);
}

extern "C" int GT4_GAME_ABI gt4_regpu_rows(int p) { return PageAt(p) ? int(PageAt(p)->rows.size()) : -1; } // -1: no such page
extern "C" const char* GT4_GAME_ABI gt4_regpu_page(int p) { return PageAt(p) ? PageAt(p)->name : ""; }
extern "C" const char* GT4_GAME_ABI gt4_regpu_title(int p) { return PageAt(p) ? PageAt(p)->title : ""; }
extern "C" const char* GT4_GAME_ABI gt4_regpu_tile(int p) { return PageAt(p) ? PageAt(p)->tile : ""; }
// the help line for a tile's words, if they are one of ours (null: not)
extern "C" const char* GT4_GAME_ABI gt4_regpu_tip(const char* key)
{
    for (const Page& p : Pages())
        if (!strcmp(key, p.title))
            return p.tip;
    if (!strcmp(key, "Arcade Limits")) // (with Vspec on: GT4's hidden page, regpu_options.c)
        return "Arcade Mode with your favorite cars, your registered courses or one maker only.";
    return nullptr;
}
// a row's setting, as the index of its choice (the nearest, for a value set by hand)
extern "C" int GT4_GAME_ABI gt4_regpu_get(int p, int r)
{
    const Row* row = RowAt(p, r);
    if (!row)
        return 0;
    const double v = row->get();
    size_t best = 0;
    for (size_t i = 1; i < row->choices.size(); i++)
        if (std::fabs(row->choices[i].value - v) < std::fabs(row->choices[best].value - v))
            best = i;
    return int(best);
}
// OK: the rows' choices, applied and written to gt4.ini (rows left alone keep a value set by hand)
extern "C" void GT4_GAME_ABI gt4_regpu_apply(int p, const int* index, int n)
{
    std::vector<std::pair<std::string, std::string>> want;
    for (int r = 0; r < n; r++)
    {
        const Row* row = RowAt(p, r);
        if (!row || index[r] < 0 || index[r] >= int(row->choices.size()) || index[r] == gt4_regpu_get(p, r))
            continue;
        const Choice& c = row->choices[index[r]];
        if (row->set)
            row->set(c.value);
        else
            (!strcmp(row->key, "vspec") ? g_vspecOn : strcmp(row->key, "grid_cars") ? g_scale : g_grid) = c.value;
        if (!strncmp(row->key, "rygar_", 6) && strcmp(row->key, "rygar_off") && strcmp(row->key, "rygar_on"))
            hal::ModuleOptionChoose(row->key + 6, c.ini);
        std::erase_if(want, [&](const auto& w) { return w.first == row->key; });
        want.emplace_back(row->key, !strcmp(row->key, "rygar_off") ? S().rygarOff : !strcmp(row->key, "rygar_on") ? S().rygarOn : std::string(c.ini));
        Event("option", "%s = %s%s", row->key, want.back().second.c_str(), row->set ? "" : " (from the next start)");
    }
    if (want.empty())
        return;
    if (!strcmp(PageAt(p)->name, "RegpuWheel"))
        WheelSettingsChanged();
    SaveSettings(want, "# set on the game's own Options screen (ReGPU)");
}
