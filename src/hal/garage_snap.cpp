// Fast stripped-down garage capture for the launcher (GT4_GARAGE=1, GT4_GARAGE_OUT=<dir>).
// Skips MovieRoot, TitleRoot, TopRoot, CheckRoot, EntryRoot, and GarageRoot, jumping straight from
// LoadRoot to GTmodeProject::HomeRoot with the shutter already open, captures the settled car bay
// directly from the D3D12 render target, writes garage.png + garage.json, and exits immediately.
#include "hal/garage_snap.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#if GT4_MACOS
#include <cerrno>
#include <signal.h>
#endif

#include "hal/game_abi.h"
#include "hal/script_patch.h"
#include "host/automation.h"
#include "host/log.h"
#include "host/png.h"

namespace
{
std::mutex g_mu;
std::string g_cars;
std::string g_power;
std::atomic<bool> g_ready{ false };
std::atomic<bool> g_done{ false };
int g_settled = 0;
double g_lastBayLuma = -1.0;
auto g_startTime = std::chrono::steady_clock::now();

bool EnvOn(const char* name)
{
    const char* v = std::getenv(name);
    return v && *v && std::strcmp(v, "0") != 0;
}

std::string OutDir()
{
    const char* v = std::getenv("GT4_GARAGE_OUT");
    return v ? std::string(v) : std::string();
}

// Script patches active ONLY when GT4_GARAGE=1
bool BootSkip(std::string& d)
{
    using namespace hal::script;
    bool ok = InsertText(d, "exitLoaded", "opening_after_autoload", 0, { { "context", 0 } }, R"(
        clearAutoSaveDisabled();
        main::menu::MMemoryCardManager::setExistValidGameData(1);
        main::game.major_menu_project = "gtmode";
        main::game.major_menu_page = "HomeRoot";
        start_project(context, "gtmode");
        return;
    )");
    ok = InsertText(d, "start_next", "LanguageRoot", 0, { { "context", 0 } }, R"(
        main::game.major_menu_project = "gtmode";
        main::game.major_menu_page = "HomeRoot";
        start_project(context, "gtmode");
        return;
    )") && ok;
    // If a save is unreadable/corrupt, fall through cleanly to start_next (empty garage) instead of opening a dialog.
    InsertText(d, "reportGameDataError", "DIFFERENT_MEMORYCARD", 0, {}, "return 0;");
    return ok;
}

bool GtmodeFastHome(std::string& d)
{
    using namespace hal::script;
    // Force GTmodeProject::onLoad to open HomeRoot directly, even if the save is suspended mid-championship or has pending presents.
    Function onLoad;
    if (!Find(d, "onLoad", "Template::Common", onLoad))
        return false;
    size_t commonAt = onLoad.list.size();
    const std::string commonNeedle = Text("Common");
    for (size_t i = 0; i < onLoad.list.size(); i++)
    {
        if (onLoad.list[i].op == kVariablePush && i + 1 < onLoad.list.size() && onLoad.list[i + 1].op == kVariablePush)
        {
            const size_t op0 = onLoad.list[i].operands;
            const size_t op1 = onLoad.list[i + 1].operands;
            if (op0 + 8 < d.size() && d.find(commonNeedle, op0) < op1 && d.find(Text("Template"), op1) < (i + 2 < onLoad.list.size() ? onLoad.list[i + 2].operands : onLoad.end))
            {
                commonAt = i;
                break;
            }
        }
    }
    if (commonAt >= onLoad.list.size())
        return false;
    if (!InsertText(d, "onLoad", "Template::Common", commonAt, { { "page", 16 } }, "page = HomeRoot;"))
        return false;

    // Instant fade-in on HomeRoot (transition.period = 0.0 instead of 0.25 s).
    SetConstant(d, "onStart", "setColorTransition", kFloatConst, Bits(0.25f), Bits(0.0f));

    // Start HomeRoot with the garage shutter already open (at_home = 1) and report car count + riding car power.
    if (!InsertText(d, "onInitialize", "HomeTitleFormat", 0, {}, "global at_home = 1;"))
        return false;
    Function init;
    if (!Find(d, "onInitialize", "HomeTitleFormat", init) || init.list.empty() || init.list.back().op != kSetState)
        return false;
    return InsertText(d, "onInitialize", "HomeTitleFormat", init.list.size() - 1, {}, R"(
        cars = main::game.garage.count.toString();
        pwr = "";
        if (main::game.garage.hasRidingCar()) {
            cg = main::game.garage.riding_car;
            cg.updateCurrentStatus();
            pwr = "%d%s".format(cg.getCurrentPower(), main::menu::MUnit::GetUnitOfPower());
        }
        main::menu::MUtility::GetFormatString("@debug", "garage|" + cars + "|" + pwr);
    )");
}

const hal::script::Patch kPatches[] = {
    { "projects/boot/boot.adc", "Skip straight to GT Mode Home", BootSkip, "" },
    { "projects/gtmode/gtmode.adc", "Open HomeRoot directly and report garage summary", GtmodeFastHome, "" },
};

// Mean RGB of a region expressed in 1920x1080 reference coordinates (identical to Garage.cs::At).
struct Rgb { double r = 0, g = 0, b = 0; };

Rgb MeanRef(const uint8_t* rgba, uint32_t pw, uint32_t ph, int rx, int ry, int rw, int rh)
{
    const double k = double(pw) / 1920.0;
    const int x0 = std::clamp(int(std::lround(rx * k)), 0, int(pw));
    const int y0 = std::clamp(int(std::lround(ry * k)), 0, int(ph));
    const int x1 = std::clamp(x0 + int(std::lround(rw * k)), x0, int(pw));
    const int y1 = std::clamp(y0 + int(std::lround(rh * k)), y0, int(ph));
    double r = 0, g = 0, b = 0;
    uint64_t n = 0;
    for (int y = y0; y < y1; y++)
    {
        const uint8_t* row = rgba + size_t(y) * pw * 4;
        for (int x = x0; x < x1; x++)
        {
            r += row[size_t(x) * 4 + 0];
            g += row[size_t(x) * 4 + 1];
            b += row[size_t(x) * 4 + 2];
            n++;
        }
    }
    if (!n) return {};
    return { r / double(n), g / double(n), b / double(n) };
}

bool IsHome(const uint8_t* rgba, uint32_t w, uint32_t h)
{
    if (!w || !h || (h * 1920u) / w < 1079u)
        return false;
    const Rgb head = MeanRef(rgba, w, h, 20, 10, 30, 60);
    const Rgb bot = MeanRef(rgba, w, h, 20, 1000, 300, 60);
    const Rgb top = MeanRef(rgba, w, h, 120, 195, 60, 20);
    const Rgb shut = MeanRef(rgba, w, h, 300, 493, 200, 8);
    return (head.r > head.b + 15.0) && (bot.g < 40.0) && !(top.g < 40.0) && (shut.g < 40.0);
}

std::string Trim(const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && (unsigned char)s[a] <= ' ') a++;
    while (b > a && (unsigned char)s[b - 1] <= ' ') b--;
    return s.substr(a, b - a);
}

std::string ReplaceAll(std::string s, const std::string& from, const std::string& to)
{
    for (size_t pos = 0; (pos = s.find(from, pos)) != std::string::npos; pos += to.size())
        s.replace(pos, from.size(), to);
    return s;
}

std::string JsonEscape(const std::string& s)
{
    std::string o;
    o.reserve(s.size() + 8);
    for (unsigned char c : s)
    {
        if (c == '"') o += "\\\"";
        else if (c == '\\') o += "\\\\";
        else if (c == '\n') o += "\\n";
        else if (c == '\r') o += "\\r";
        else if (c == '\t') o += "\\t";
        else if (c < 0x20) { char buf[8]; std::snprintf(buf, sizeof buf, "\\u%04x", c); o += buf; }
        else o.push_back(char(c));
    }
    return o;
}

bool WriteTextFile(const std::filesystem::path& path, const std::string& text)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    DWORD put = 0;
    const bool ok = text.empty() || (WriteFile(h, text.data(), DWORD(text.size()), &put, nullptr) && put == text.size());
    CloseHandle(h);
    return ok;
}

std::vector<std::pair<std::string, std::string>> BuildWords(const uint8_t* rgba, uint32_t w, uint32_t h)
{
    std::string page;
    std::vector<host::AutoUiWord> uiWords;
    bool hasChip = false;
    float chipX = 0.0f;
    host::AutomationGetGarageUi(page, uiWords, hasChip, chipX);

    auto named = [&](const char* name) -> std::string {
        for (const auto& it : uiWords)
            if (it.name == name)
                return Trim(it.words);
        return {};
    };
    auto beside = [&](const char* label) -> std::string {
        uint32_t parent = 0;
        for (const auto& it : uiWords)
            if (it.name == "label" && Trim(it.words) == label) { parent = it.parent; break; }
        if (!parent) return {};
        for (const auto& it : uiWords)
            if (it.name == "value" && it.parent == parent)
                return Trim(it.words);
        return {};
    };
    auto firstWord = [](const std::string& s) -> std::string {
        const size_t sp = s.find(' ');
        return sp == std::string::npos ? s : s.substr(0, sp);
    };

    std::vector<std::pair<std::string, std::string>> out;
    auto put = [&](const std::string& k, const std::string& v) {
        if (v.empty()) return;
        for (auto& kv : out)
            if (kv.first == k) { kv.second = v; return; }
        out.push_back({ k, v });
    };

    put("complete", ReplaceAll(beside("Complete"), "%%", " %"));
    put("aspec", firstWord(beside("A-spec Points")));
    put("bspec", beside("B-spec Skill Level"));
    put("days", firstWord(beside("Days")));

    std::string car = named("CarName");
    for (char& c : car) if (c == '`') c = '\'';
    put("car", car);

    const std::string day = named("day"), month = named("month");
    put("date", Trim(day + (day.empty() || month.empty() ? "" : " ") + month));

    std::string homeTitle;
    for (const auto& it : uiWords)
    {
        if (it.name == "label")
        {
            const std::string t = Trim(it.words);
            if (t.size() > 7 && t.compare(t.size() - 7, 7, "'s Home") == 0)
                homeTitle = t.substr(0, t.size() - 7) + "'s Garage";
        }
    }
    put("garage", homeTitle);

    std::string sale = named("Sale");
    if (!sale.empty())
    {
        sale = ReplaceAll(sale, "Sale this week:", "");
        sale = ReplaceAll(sale, " and ", ", ");
        put("sale", Trim(sale));
    }

    std::string money;
    for (const auto& it : uiWords)
    {
        if (it.name == "label")
        {
            const std::string t = Trim(it.words);
            if (!t.empty() && std::all_of(t.begin(), t.end(), [](unsigned char c) { return (c >= '0' && c <= '9') || c == ','; }))
                money = t;
        }
    }
    put("money", money);

    // Z-tune's CarSpec ("89HP   815kg   EW5")
    const std::string spec = named("CarSpec");
    if (!spec.empty())
    {
        std::vector<std::string> parts;
        size_t pos = 0;
        while (pos < spec.size())
        {
            const size_t sep = spec.find("   ", pos);
            const std::string tok = Trim(sep == std::string::npos ? spec.substr(pos) : spec.substr(pos, sep - pos));
            if (!tok.empty()) parts.push_back(tok);
            if (sep == std::string::npos) break;
            pos = sep + 3;
        }
        if (parts.size() >= 2)
        {
            put("power", parts[0]);
            put("weight", parts[1]);
            if (parts.size() >= 3) put("engine", parts[2]);
        }
    }

    // Paint chip colour from the rendered header (exact same coordinates as Garage.cs)
    if (!car.empty() && hasChip)
    {
        const Rgb c = MeanRef(rgba, w, h, int(chipX * 3.0f) + 8, 60, 14, 20);
        char hex[16];
        std::snprintf(hex, sizeof hex, "#%02x%02x%02x",
            std::clamp(int(c.r), 0, 255), std::clamp(int(c.g), 0, 255), std::clamp(int(c.b), 0, 255));
        put("colour", hex);
    }

    // Car count & power fallback (original game has no CarSpec; never emit weight/sale when not present)
    std::string cars, power;
    {
        std::lock_guard lk(g_mu);
        cars = g_cars;
        power = g_power;
    }
    if (!car.empty())
    {
        if (!cars.empty()) put("cars", cars);
        bool hasPower = false;
        for (const auto& kv : out) if (kv.first == "power") { hasPower = true; break; }
        if (!hasPower && !power.empty()) put("power", power);
    }

    return out;
}
} // namespace

extern "C" void GT4_GAME_ABI gt4_garage_report_host(const char* text)
{
    if (!text) return;
    const std::string s(text);
    const size_t sep = s.find('|');
    {
        std::lock_guard lk(g_mu);
        g_cars = sep == std::string::npos ? s : s.substr(0, sep);
        g_power = sep == std::string::npos ? std::string() : s.substr(sep + 1);
    }
    g_ready.store(true, std::memory_order_release);
    Log("garage: HomeRoot initialized (cars=%s, power=%s)", g_cars.c_str(), g_power.c_str());
}

bool hal::GarageMode()
{
    static const bool on = EnvOn("GT4_GARAGE");
    return on;
}

bool hal::GarageSnapActive()
{
    static const bool on = GarageMode() && !OutDir().empty();
    return on;
}

void hal::GarageStartWatchdog()
{
    if (!GarageMode())
        return;
    g_startTime = std::chrono::steady_clock::now();
    std::thread([] {
        const char* timeoutEnv = std::getenv("GT4_GARAGE_TIMEOUT");
        const int timeoutSec = timeoutEnv && atoi(timeoutEnv) > 0 ? atoi(timeoutEnv) : 60;
        const char* parentEnv = std::getenv("GT4_PARENT_PID");
        const uint32_t parentPid = parentEnv && *parentEnv ? uint32_t(strtoul(parentEnv, nullptr, 10)) : 0;
#if !GT4_MACOS
        HANDLE parent = parentPid ? OpenProcess(SYNCHRONIZE, FALSE, parentPid) : nullptr;
        if (parent)
        {
            const DWORD r = WaitForSingleObject(parent, DWORD(timeoutSec) * 1000u);
            CloseHandle(parent);
            if (r == WAIT_OBJECT_0)
                Log("garage: parent process %u exited, stopping helper", parentPid);
            else
                Log("garage: watchdog timeout (%d s), stopping helper", timeoutSec);
            LogFlush();
            TerminateProcess(GetCurrentProcess(), 2);
            return;
        }
#endif
        for (int i = 0; i < timeoutSec * 4; i++)
        {
            Sleep(250);
#if GT4_MACOS
            if (parentPid && kill(pid_t(parentPid), 0) != 0 && errno == ESRCH)
            {
                Log("garage: parent process %u exited, stopping helper", parentPid);
                LogFlush();
                TerminateProcess(GetCurrentProcess(), 2);
                return;
            }
#endif
        }
        Log("garage: watchdog timeout (%d s), stopping helper", timeoutSec);
        LogFlush();
        TerminateProcess(GetCurrentProcess(), 2);
    }).detach();
}

bool hal::GarageScript(const char* path, std::string& text)
{
    if (!GarageMode())
        return false;
    return script::Apply(path, text, kPatches, "garage", nullptr, [](const script::Patch&) { return std::string(); });
}

std::vector<std::string> hal::GarageFiles()
{
    if (!GarageMode())
        return {};
    std::vector<std::string> out;
    for (const script::Patch& p : kPatches)
        out.push_back(p.file);
    return out;
}

bool hal::GarageWantSnap()
{
    if (!GarageSnapActive() || g_done.load(std::memory_order_acquire) || !g_ready.load(std::memory_order_acquire))
        return false;
    return true;
}

void hal::GarageOnFrame(uint32_t width, uint32_t height, const std::vector<uint8_t>& rgba)
{
    if (g_done.load(std::memory_order_acquire) || !width || !height || rgba.size() < size_t(width) * height * 4)
        return;
    if (!IsHome(rgba.data(), width, height))
    {
        g_settled = 0;
        g_lastBayLuma = -1.0;
        return;
    }
    const Rgb bay = MeanRef(rgba.data(), width, height, 112, 484, 1043, 394);
    const double luma = (bay.r + bay.g + bay.b) / 3.0;
    if (g_lastBayLuma >= 0.0 && std::fabs(luma - g_lastBayLuma) <= 1.0)
        g_settled++;
    else
        g_settled = 1;
    g_lastBayLuma = luma;
    if (g_settled < 2)
        return;

    g_done.store(true, std::memory_order_release);
    const std::filesystem::path dir(OutDir());

    // Optional full frame for GT4_GARAGE_KEEP diagnostics
    if (EnvOn("GT4_GARAGE_KEEP_FULL"))
        WritePng(dir / "a.png", width, height, rgba);

    // Crop the garage bay (112, 484, 1043, 394 in 1920x1080 space, identical to Garage.cs)
    const double k = double(width) / 1920.0;
    const uint32_t cx = uint32_t(std::clamp<int>(int(std::lround(112.0 * k)), 0, int(width)));
    const uint32_t cy = uint32_t(std::clamp<int>(int(std::lround(484.0 * k)), 0, int(height)));
    const uint32_t cw = uint32_t(std::clamp<int>(int(std::lround(1043.0 * k)), 1, int(width - cx)));
    const uint32_t ch = uint32_t(std::clamp<int>(int(std::lround(394.0 * k)), 1, int(height - cy)));
    std::vector<uint8_t> crop(size_t(cw) * ch * 4);
    for (uint32_t y = 0; y < ch; y++)
        std::memcpy(&crop[size_t(y) * cw * 4], &rgba[size_t(cy + y) * width * 4 + size_t(cx) * 4], size_t(cw) * 4);

    const bool pngOk = WritePng(dir / "garage.png", cw, ch, crop);
    const auto words = BuildWords(rgba.data(), width, height);
    std::string json = "{";
    for (size_t i = 0; i < words.size(); i++)
    {
        if (i) json += ",";
        json += "\"" + JsonEscape(words[i].first) + "\":\"" + JsonEscape(words[i].second) + "\"";
    }
    json += "}";
    const bool jsonOk = WriteTextFile(dir / "garage.json", json);
    const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_startTime).count();
    Log("garage: snapped HomeRoot (%ux%u -> %ux%u, png=%d, json=%d, %zu fields) in %.2f s",
        width, height, cw, ch, int(pngOk), int(jsonOk), words.size(), elapsed);
    LogFlush();
    TerminateProcess(GetCurrentProcess(), (pngOk && jsonOk) ? 0u : 1u);
}
