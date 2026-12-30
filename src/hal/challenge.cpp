// A challenge run: its folder, its state (run.ini beside its save), and what a race that is quit or lost does to it.
// The menus ask through MUtility::GetFormatString("@synth", "run:...") (challenge_pages.cpp); the career in the game's memory
// is changed over by src/game/runtime/challenge.c.
#include "hal/challenge.h"

#include <cstdlib>
#include <map>
#include <mutex>

#include "hal/cheats.h"
#include "hal/game_abi.h"
#include "hal/ini_text.h"
#include "hal/mod_events.h"
#include "host/log.h"

extern "C" int GT4_GAME_ABI gt4_run_career(int in); // 1: the player's career aside, a new one in its place; 0: back. 0 when it can't
extern "C" void GT4_GAME_ABI gt4_run_options(void); // the options as they were before a run's save was loaded

namespace
{
constexpr const char* kFile = "run.ini";
std::recursive_mutex g_lock;
bool g_on = false;
std::filesystem::path g_dir;
std::map<std::string, std::string> g_run; // run.ini
std::string g_naming;                     // the car the name screen is up for: its place in the garage

std::string Get(const std::string& key)
{
    const auto at = g_run.find(key);
    return at == g_run.end() ? std::string() : at->second;
}
int Num(const std::string& key) { return atoi(Get(key).c_str()); }
void Put(const std::string& key, const std::string& value) { g_run[key] = value; }
void Write()
{
    std::string text = "; A challenge run. Written by the game after every step.\r\n[run]\r\n";
    for (const auto& [k, v] : g_run)
        text += k + "=" + v + "\r\n";
    if (!hal::IniWrite(g_dir / kFile, text, CREATE_ALWAYS))
        Log("run: %s was not written (error %lu)", kFile, GetLastError());
}
void Read()
{
    g_run.clear();
    for (const hal::IniSection& s : hal::IniParse(hal::IniRead(g_dir / kFile)))
        for (const auto& [k, v] : s.keys)
            g_run[k] = v;
}
bool HasSave()
{
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(g_dir, ec))
        if (e.is_directory(ec) && e.path().filename().string().ends_with("GAMEDATA"))
            return true;
    return false;
}
void Cards(bool aside)
{
    hal::ModEventsCard(aside), hal::rygar::KeptCard(aside), hal::XpCard(), hal::ChampCard(), hal::SynthCard();
}
// the run's folder: one beside the memory cards for each of them
std::filesystem::path Folder()
{
    const std::filesystem::path card = hal::CardOwn(), cards = card.parent_path();
    return (cards.filename() == L"memcard" ? cards.parent_path() : cards) / "challenge" / card.filename();
}
std::string Enter()
{
    if (g_on)
        return "";
    g_dir = Folder();
    std::error_code ec;
    std::filesystem::create_directories(g_dir, ec);
    if (ec || !gt4_run_career(1))
        return Log("run: it can't start (%s)", ec ? ec.message().c_str() : "no career to put aside"), "";
    Cards(true);
    hal::CardUse(g_dir);
    g_on = true;
    const bool saved = HasSave();
    if (saved)
        Read();
    else
        g_run.clear();
    Log("run: %s, in %ls", saved ? "goes on" : "a new one", g_dir.c_str());
    if (Num("racing")) // the game stopped in the middle of a race (a power cut, a crash): it may be run again, once
    {
        const bool again = !Num("again");
        Log("run: a race was cut off: %s", again ? "it may be run again" : "a loss, it was before too");
        Put("racing", "0"), Put("again", again ? "1" : "0");
        if (!again)
            Put("lost", std::to_string(Num("lost") + 1));
        Write();
    }
    return saved ? "load" : "new";
}
void Leave()
{
    if (!g_on)
        return;
    if (!g_run.empty())
        Write();
    gt4_run_career(0);
    hal::CardUse({});
    Cards(false);
    g_on = false;
    g_run.clear();
    Log("run: left, the player's own career is back");
}
void Lose(const char* why)
{
    Put("racing", "0"), Put("again", "0");
    Put("lost", std::to_string(Num("lost") + 1));
    Write();
    Log("run: a loss: %s (%d lost, %d finished)", why, Num("lost"), Num("finished"));
}
}

bool hal::RunOn()
{
    std::lock_guard guard(g_lock);
    return g_on;
}

// "enter": "load" (it has a save), "new" or "" (it can't); "loaded": its save is in; "leave"; "on": "1" while one is played
// "started|car": a new run's save is made; "name|place": the name screen is for the car in that place of the garage; "naming": "1"
// while it is; "named|text": its answer; "car|place": that car's name, "" none
const char* hal::RunCommand(const std::string& w)
{
    static std::string text;
    std::lock_guard guard(g_lock);
    const size_t bar = w.find('|');
    const std::string verb = w.substr(0, bar), arg = bar == std::string::npos ? "" : w.substr(bar + 1);
    text.clear();
    if (verb == "on")
        text = g_on ? "1" : "";
    else if (verb == "enter")
        text = Enter();
    else if (verb == "leave")
        Leave();
    else if (!g_on)
        return text.c_str();
    else if (verb == "loaded")
        gt4_run_options();
    else if (verb == "started")
        Put("started", "1"), Write();
    else if (verb == "name")
        g_naming = arg;
    else if (verb == "naming")
        text = g_naming.empty() ? "" : "1";
    else if (verb == "named")
    {
        Put("name." + g_naming, arg), Write();
        Log("run: the car in place %s is called %s", g_naming.c_str(), arg.c_str());
        g_naming.clear();
    }
    else if (verb == "car")
        text = Get("name." + arg);
    return text.c_str();
}

void hal::RunPlace(int place)
{
    std::lock_guard guard(g_lock);
    if (!g_on || !Num("racing"))
        return;
    Put("racing", "0"), Put("again", "0"), Put("place", std::to_string(place));
    Put("finished", std::to_string(Num("finished") + 1));
    Write();
    Log("run: the race is finished in place %d", place);
}

extern "C" int GT4_GAME_ABI gt4_run_on(void) { return hal::RunOn(); }
// a race is under way: from here it is won, lost or given up
extern "C" void GT4_GAME_ABI gt4_run_race(void)
{
    std::lock_guard guard(g_lock);
    if (!g_on)
        return;
    if (Num("racing"))
        Lose("the race was started again");
    Put("racing", "1");
    Write();
    Log("run: a race starts");
}
// the pause menu's way out of it
extern "C" void GT4_GAME_ABI gt4_run_quit(void)
{
    std::lock_guard guard(g_lock);
    if (g_on && Num("racing"))
        Lose("the race was given up");
}
