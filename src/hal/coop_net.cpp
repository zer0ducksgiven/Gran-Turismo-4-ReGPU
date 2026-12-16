// GT Mode co-op, the link between two copies of the game (docs/COOP-PLAN.md): a UDP socket, a clock both
// copies share, the race start agreed by both, and the latest state of every car the other copy runs.
// The cars themselves are packed and followed in src/game/runtime/coop.c.
//
//   GT4_COOP=host[:address]:port      waits for the other copy (no address: 127.0.0.1, this PC only)
//   GT4_COOP=join:address:port        connects to it
//   GT4_COOP_SIM=delay,jitter,loss    (ms, ms, %) holds back or drops what this copy sends, to test a real
//                                     connection on one PC; delay is one way
//   GT4_COOP_CUT=from,to             this copy sends nothing between these seconds of its run (a lost connection)
//   GT4_COOP_NAME=name                what the other player sees this one called (Player 1 or 2 otherwise)
//   GT4_COOP_ROOM=host:file           (or join:file) a session by a code, as from the panel; the file carries the code
//   GT4_COOP_CODE=file               the lobby writes its code there, and a ~ typed at its keyboard (GT4_INPUT) types it
//   GT4_COOP_BAD=N                    sends damaged cars (a test of coop_rules.c's check)
//   GT4_COOP_LOG=1                    the link's figures every five seconds
//
// Nothing is ever sent again: the cars are sent whole every step and the rest (who is ready, the start time,
// the pause) is repeated ten times a second, so a lost message is made good by the next one.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "hal/coop.h"
#include "hal/coop_path.h"
#include "hal/coop_room.h"
#include "host/card_backup.h"
#include "host/log.h"
#include "host/settings.h"

namespace
{
constexpr uint32_t kMagic = 0x4F433447; // "G4CO"
uint16_t g_version = 7; // of the messages and of how a shared race runs: both copies must have the same (GT4_COOP_VERSION: a test)
constexpr int kMaxCars = 32;
constexpr int kLost = 5 * 3000;         // silence (1/3000 s) after which the other copy counts as gone
constexpr int kNone = INT32_MIN;

enum Type : uint8_t { kHello = 1, kPing, kPong, kStatus, kCars, kMenu, kEntry };

#pragma pack(push, 1)
struct Head
{
    uint32_t magic;
    uint16_t version;
    uint8_t type;
    uint8_t role; // the sender's: 1 the starter, 2 the guest
    uint32_t session; // the sender's run
};
struct PingMsg { Head h; int32_t t0, t1; };
struct StatusMsg
{
    Head h;
    uint32_t serial;  // the sender's count of races set up
    uint8_t ready, paused, cars, pad;
    int32_t startAt;  // the starter's: when race `startSerial` starts (shared clock)
    uint32_t startSerial;
    char course[40], race[40], car[40];
    char name[24];
    int32_t week; // the used car dealers' week of the sender's save, -1 while there is none
    // an event one of the two opened (below, "An event"); `race` is its label, `course` the
    // track the player picked for it ("" the race's own: the Family Cup is one race for every track)
    uint32_t invite;  // the sender's open event, 0 none
    uint32_t joined, declined; // the other's event the sender joined, or said no to
    uint32_t want, go; // the round (a race of the event) whose Start the sender pressed; the starter's: the round agreed
    uint32_t over;     // the shared race the sender last finished, and where (0 the first)
    uint8_t place;
    uint8_t busy;      // the sender can't answer an invite now (racing, or not in GT Mode's menus)
    uint32_t alone; // the shared race this copy will not run: it could not take the other's cars
    int32_t seed;   // what the event's field is picked with, so its page lists the same cars on both
    uint8_t rivals; // ... or the cars the Family Cup's menu picked
    struct { char car[40]; int32_t colour; } rival[5];
};
constexpr int kSpec = 0x178; // a car's whole set-up: GT4's garage record, as every car of a race holds one
struct EntryMsg // one car of the field of a shared race, each repeated until the race starts
{
    Head h;
    uint32_t serial;
    uint8_t index, count, laps, pad; // index: the starter's numbering; kGuest: the guest's own car
    int32_t start, kind, points;     // place on the grid; the word after the set-up; a championship's points
    uint8_t spec[kSpec];
};
constexpr uint8_t kGuest = 255;
struct MenuMsg // the page shown and the pointer on it (src/game/runtime/coop_menu.c)
{
    Head h;
    uint32_t count; // (a late packet is old news)
    char page[32];
    uint8_t where;  // 0 no pointer, 1 x and y are a part of the picture, 2 of the world map
    float x, y;
};
struct Car // = CoopCar in src/game/runtime/coop.c
{
    int32_t time;
    uint8_t id, gear, throttle, brake;
    int16_t steer;
    uint8_t flags, handbrake;
    float pos[3], angle, vel[2], angvel, accel[2], angacc;
};
struct CarsMsg { Head h; uint32_t serial; int32_t count; Car car[kMaxCars]; };
#pragma pack(pop)
static_assert(sizeof(Car) == 52);

struct Out { int64_t due; std::vector<uint8_t> data; };

struct Link
{
    int role = 0;
    SOCKET s = INVALID_SOCKET;
    sockaddr_in peer{};
    bool havePeer = false;
    uint32_t session = 0, peerSession = 0;
    std::mutex m;
    StatusMsg mine{}, theirs{};
    bool haveTheirs = false;
    int64_t lastHeard = 0, pauseTold = 0;
    bool tell = false; // the status goes out at once
    Car cars[kMaxCars]{};
    bool fresh[kMaxCars]{};
    MenuMsg menu{}, menuSent{}, theirMenu{};
    int64_t menuAt = -100000, menuSentAt = 0, raceAt = -100000; // when the game last told of a menu page, of a race
    float map[4]{}; // this copy's world map in the picture: x, y, w, h
    // the clock: theirs - ours, from the quickest of the recent pings
    struct Sample { int rtt, offset; };
    std::deque<Sample> samples;
    std::atomic<int> offset{ 0 };
    std::atomic<bool> synced{ false };
    int rtt = 0;
    // simulated connection
    int delay = 0, jitter = 0, loss = 0, cutFrom = 0, cutTo = 0;
    std::vector<Out> out;
    std::mt19937 rng{ std::random_device{}() };
    unsigned sent = 0, dropped = 0, received = 0, bad = 0;
    bool log = false;
    // the race being set up or run
    bool shared = false; // with the other copy
    int raceRole = 0;    // 1 this copy runs the rivals, 2 the other does
    bool direct = false; // the test hook's race, agreed by gt4_coop_setup
    // the event this copy has open (its own, or the other's it joined)
    bool open = false, waiting = false, alone = false, leave = false, begun = false;
    uint32_t invites = 0, accepted = 0; // events opened so far; the invite the player said yes to
    uint32_t round = 0;
    bool series = false; // a championship with both in it has begun: either goes on alone when the other is gone
    bool dialog = false, ask = false;   // a dialog covers the menu page; the question is to come up
    uint32_t asked = 0;                 // ... and is up, about this invite
    int64_t invitedAt = 0;
    uint32_t invitedId = 0;
    std::vector<EntryMsg> entries;      // what this copy sends of the field
    EntryMsg theirEntries[kMaxCars + 1]{};
    int64_t entriesAt = 0;
    int64_t resultAt = -100000; // a shared race just ended
    std::string result;
    std::string eventRace, eventName; // the race last invited to, its event in words
    // a session by a code (coop_room.cpp, coop_path.cpp) in place of an address
    bool room = false, running = false;
    CoopLink state = CoopLink::Off;
    std::string code, error;
    std::string codeFile; // a test's
    int64_t stateAt = 0, againAt = 0;
};
Link g;
std::atomic<uint32_t> g_held{ 0 }; // the pad as last seen (CoopInput)

int64_t Ticks()
{
    static LARGE_INTEGER freq, start;
    static const bool once = (QueryPerformanceFrequency(&freq), QueryPerformanceCounter(&start), true);
    (void)once;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    const int64_t d = now.QuadPart - start.QuadPart;
    return d / freq.QuadPart * 3000 + d % freq.QuadPart * 3000 / freq.QuadPart;
}

void SendNow(const void* p, size_t n)
{
    if (g.room)
        return PathSend(p, n);
    if (g.havePeer)
        sendto(g.s, static_cast<const char*>(p), int(n), 0, reinterpret_cast<const sockaddr*>(&g.peer), sizeof g.peer);
}

// (g.m held)
void Send(const void* p, size_t n)
{
    if (!g.havePeer)
        return;
    g.sent++;
    const int64_t second = Ticks() / 3000;
    if (second >= g.cutFrom && second < g.cutTo)
        return;
    if (g.loss && int(g.rng() % 100) < g.loss)
    {
        g.dropped++;
        return;
    }
    if (!g.delay && !g.jitter)
        return SendNow(p, n);
    const int extra = g.jitter ? int(g.rng() % unsigned(g.jitter * 3 + 1)) : 0;
    const auto* b = static_cast<const uint8_t*>(p);
    g.out.push_back({ Ticks() + g.delay * 3 + extra, std::vector<uint8_t>(b, b + n) });
}

bool Alive() { return g.havePeer && g.peerSession && Ticks() - g.lastHeard < kLost; }

Head MakeHead(Type t) { return { kMagic, g_version, uint8_t(t), uint8_t(g.role), g.session }; }

bool Good(const Car& c, int id)
{
    for (const float f : { c.pos[0], c.pos[1], c.pos[2] })
        if (!(std::fabs(f) < 1e5f))
            return false;
    for (const float f : { c.vel[0], c.vel[1] })
        if (!(std::fabs(f) < 250.0f))
            return false;
    for (const float f : { c.angle, c.angvel, c.accel[0], c.accel[1], c.angacc })
        if (!(std::fabs(f) < 1e3f))
            return false;
    return c.id == id && c.gear < 16;
}

// (g.m held)
void Receive(const uint8_t* p, int n, const sockaddr_in& from) // (a room's: its path knows who sent it)
{
    Head h;
    if (n < int(sizeof h))
        return;
    memcpy(&h, p, sizeof h);
    if (h.magic != kMagic || h.role != (g.role == 1 ? 2 : 1))
        return;
    if (h.version != g_version)
    {
        LOG_ONCE("co-op: the other player has a different version of the game (co-op %u, here %u): no connection", h.version, g_version);
        if (g.role == 1 && h.type == kHello) // (so the guest is told as well)
        {
            const Head no = MakeHead(kHello);
            sendto(g.s, reinterpret_cast<const char*>(&no), sizeof no, 0, reinterpret_cast<const sockaddr*>(&from), sizeof from);
        }
        return;
    }
    const bool same = g.room || (g.havePeer && from.sin_addr.s_addr == g.peer.sin_addr.s_addr && from.sin_port == g.peer.sin_port);
    if (g.role == 2 && !same)
        return; // only the copy we joined
    if (g.role == 1 && !same)
    {
        if (h.type != kHello || (g.havePeer && Ticks() - g.lastHeard < kLost))
            return; // the first to say hello has the place until it goes quiet
        g.peer = from;
        g.havePeer = true;
        g.peerSession = 0;
    }
    if (h.session != g.peerSession)
    {
        g.peerSession = h.session;
        g.haveTheirs = false;
        g.samples.clear();
        g.synced = false;
        g.theirMenu = {};
        Log("co-op: the other copy is here");
    }
    g.lastHeard = Ticks();
    g.received++;
    switch (h.type)
    {
    case kPing:
    {
        if (n != int(sizeof(PingMsg)))
            break;
        PingMsg r;
        memcpy(&r, p, sizeof r);
        r.h = MakeHead(kPong);
        r.t1 = int32_t(Ticks());
        Send(&r, sizeof r);
        break;
    }
    case kPong:
    {
        if (n != int(sizeof(PingMsg)))
            break;
        PingMsg r;
        memcpy(&r, p, sizeof r);
        const int now = int32_t(Ticks()), rtt = now - r.t0;
        if (rtt < 0 || rtt > 2 * 3000)
            break;
        g.samples.push_back({ rtt, r.t1 - (r.t0 + rtt / 2) });
        if (g.samples.size() > 40)
            g.samples.pop_front();
        const auto best = std::min_element(g.samples.begin(), g.samples.end(), [](auto& a, auto& b) { return a.rtt < b.rtt; });
        g.rtt = best->rtt;
        g.offset = best->offset;
        if (g.samples.size() >= 8)
            g.synced = true;
        break;
    }
    case kStatus:
        if (n != int(sizeof(StatusMsg)))
            break;
        memcpy(&g.theirs, p, sizeof g.theirs);
        g.theirs.course[39] = g.theirs.race[39] = g.theirs.car[39] = g.theirs.name[23] = 0;
        for (char* c = g.theirs.name; *c; c++)
            if (*c < 32 || *c > 126)
                *c = '?';
        if (g.theirs.week < -1 || g.theirs.week >= 100)
            g.theirs.week = -1;
        g.haveTheirs = true;
        break;
    case kMenu:
    {
        MenuMsg q;
        if (n != int(sizeof q))
            break;
        memcpy(&q, p, sizeof q);
        q.page[31] = 0;
        if (q.where > 2 || !(std::fabs(q.x) < 4.0f) || !(std::fabs(q.y) < 4.0f) || (g.theirMenu.h.session == h.session && int32_t(q.count - g.theirMenu.count) <= 0))
            break;
        g.theirMenu = q;
        break;
    }
    case kEntry:
    {
        EntryMsg e;
        if (n != int(sizeof e))
            break;
        memcpy(&e, p, sizeof e);
        if (e.count < 2 || e.count > kMaxCars || (e.index != kGuest && e.index >= e.count) || e.start < 0 || e.start >= e.count)
            break;
        g.theirEntries[e.index == kGuest ? kMaxCars : e.index] = e;
        break;
    }
    case kCars:
    {
        CarsMsg c;
        const int fixed = int(offsetof(CarsMsg, car));
        if (n < fixed)
            break;
        memcpy(&c, p, size_t(std::min(n, int(sizeof c))));
        if (c.count < 0 || c.count > kMaxCars || n != fixed + c.count * int(sizeof(Car)) || c.serial != g.mine.serial)
            break;
        for (int i = 0; i < c.count; i++)
        {
            const int id = c.car[i].id;
            if (id >= kMaxCars || !Good(c.car[i], id))
            {
                if (!g.bad++)
                    Log("co-op: a car's state made no sense, left out");
                continue;
            }
            if (c.car[i].time - g.cars[id].time > 0 || g.cars[id].time == kNone) // (a late packet is old news)
            {
                g.cars[id] = c.car[i];
                g.fresh[id] = true;
            }
        }
        break;
    }
    default:
        break;
    }
}

// ---- A session by a code ----
// (g.m held) the other copy as if never heard of
void Forget()
{
    g.peerSession = 0;
    g.haveTheirs = false;
    g.samples.clear();
    g.synced = false;
    g.theirMenu = {};
    g.out.clear();
}
void State(CoopLink s)
{
    if (g.state != s)
        g.stateAt = Ticks();
    g.state = s;
}
void Leave(const char* error = "")
{
    RoomLeave();
    PathClose();
    Forget();
    g.room = g.havePeer = false;
    g.role = 0;
    g.code.clear();
    g.theirs = {};
    g.mine.invite = g.mine.joined = g.mine.declined = 0;
    g.error = error;
    State(CoopLink::Off);
}
const char* Refused(int status, bool host)
{
    switch (status)
    {
    case 404: return "There is no session with that code";
    case 409: return "Somebody else has already joined that session";
    case 412: return "Your friend has a different version of ReGPU";
    case 429: return "Too many tries: wait a minute";
    default: return host ? "No code to be had: the co-op service does not answer" : "The co-op service does not answer";
    }
}

const char* const kNoWay = "No direct connection could be made: one of your routers blocks it";

// (g.m held) each turn of the link's thread: what the room says, and what it is told
void RoomWork()
{
    const int64_t now = Ticks();
    std::string line;
    while (g.room && RoomHear(line))
    {
        const size_t at = line.find(' ');
        const std::string what = line.substr(0, at), rest = at == std::string::npos ? "" : line.substr(at + 1);
        if (what == "room") // CODE - host|join STUN
        {
            g.code = rest.substr(0, 6);
            if (g.state == CoopLink::Calling)
            {
                PathOpen(rest.substr(rest.rfind(' ') + 1));
                Log("co-op: in session %s as the %s", g.code.c_str(), g.role == 1 ? "host" : "guest");
                State(g.role == 1 ? CoopLink::Waiting : CoopLink::Searching);
                if (g.role == 1 && !g.codeFile.empty())
                    if (HANDLE f = CreateFileA(g.codeFile.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); f != INVALID_HANDLE_VALUE)
                    {
                        DWORD put;
                        WriteFile(f, g.code.data(), DWORD(g.code.size()), &put, nullptr);
                        CloseHandle(f);
                    }
            }
        }
        else if (what == "go")
        {
            Log("co-op: both are in the session");
            Forget();
            g.havePeer = false;
            PathGo(g.role == 1, rest);
            State(CoopLink::Searching);
        }
        else if (what == "left" || what == "gone")
        {
            if (what == "gone" && Alive())
                continue; // (the link lives on without its room)
            if (g.role == 2 && g.state == CoopLink::Searching && !g.theirs.name[0] && now - g.stateAt > 30 * 3000)
            {
                Log("co-op: no direct connection");
                return Leave(kNoWay); // (the other gave up a moment earlier)
            }
            Log("co-op: %s", what == "left" ? "the other player left the session" : "the session is gone");
            g.havePeer = false;
            g.haveTheirs = false;
            if (g.role == 1 && what == "left")
                State(CoopLink::Waiting);
            else
                RoomLeave(), State(CoopLink::Ended);
        }
        else if (what == "error")
        {
            const int status = atoi(rest.c_str());
            Log("co-op: no session (%d)", status);
            Leave(Refused(status, g.role == 1));
        }
        else if (what == "away")
            Log("co-op: the code service is gone for now");
        else
            PathHear(what, rest);
    }
    if (!g.room)
        return;
    while (PathSays(line))
        RoomSay(line);
    if (PathReady())
        g.havePeer = true;
    if (g.state == CoopLink::Searching && Alive() && g.haveTheirs)
    {
        Log("co-op: playing with %s", g.theirs.name);
        State(CoopLink::Linked);
        g.againAt = now;
    }
    else if (g.state == CoopLink::Linked && !Alive())
    {
        Log("co-op: the link is lost");
        State(CoopLink::Searching);
        g.againAt = 0;
    }
    // never linked in a minute: their routers don't let it through
    if (g.state == CoopLink::Searching && !g.theirs.name[0] && now - g.stateAt > 60 * 3000)
    {
        Log("co-op: no direct connection");
        return Leave(kNoWay);
    }
    // a lost link, or none found after fifteen seconds: from the start
    if (g.state == CoopLink::Searching && (g.againAt == 0 || (now - g.stateAt > 15 * 3000 && now - g.againAt > 15 * 3000)))
    {
        g.againAt = now;
        if (g.theirs.name[0] || now - g.stateAt > 15 * 3000)
            RoomSay("again");
    }
}

// (g.m held) host, or join with a code
void Run();
void Begin(bool host, const std::string& code)
{
    Leave();
    BackUpCard("before co-op");
    g.role = host ? 1 : 2;
    g.room = true;
    g.session = g.rng() | 1u;
    g.mine.week = -1;
    g.mine.busy = 1;
    const std::string& name = GetSettings().coopName;
    strncpy_s(g.mine.name, !name.empty() ? name.c_str() : host ? "Player 1" : "Player 2", _TRUNCATE);
    if (const char* test = getenv("GT4_COOP_NAME"); test && *test)
        strncpy_s(g.mine.name, test, _TRUNCATE);
    State(CoopLink::Calling);
    g.againAt = Ticks();
    RoomOpen(host ? "host" : "join/" + code);
    if (!g.running)
        g.running = true, std::thread(Run).detach();
}

// a test's guest: the code from its file once it is there
void JoinFromFile(std::string file)
{
    for (int i = 0; i < 1200; i++, Sleep(100))
    {
        char code[7] = "";
        DWORD got = 0;
        if (HANDLE f = CreateFileA(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); f != INVALID_HANDLE_VALUE)
            (void)ReadFile(f, code, 6, &got, nullptr), CloseHandle(f);
        if (got == 6)
        {
            std::lock_guard lock(g.m);
            return Begin(false, code);
        }
    }
}

void Run()
{
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    int64_t pingAt = 0, statusAt = 0, logAt = 0;
    for (;;)
    {
        fd_set set;
        FD_ZERO(&set);
        const SOCKET s = g.room ? SOCKET(PathSocket()) : g.s;
        timeval tv{ 0, 1000 };
        bool any = false;
        if (s == INVALID_SOCKET)
            Sleep(10);
        else
        {
            FD_SET(s, &set);
            any = select(0, &set, nullptr, nullptr, &tv) > 0;
        }
        std::lock_guard lock(g.m);
        if (g.running) // (by codes)
        {
            RoomWork();
            if (!g.room)
                continue;
            uint8_t buf[2048];
            for (int n; (n = PathReceive(buf, sizeof buf)) > 0;)
                Receive(buf, n, {});
        }
        for (int k = 0; !g.room && any && k < 64; k++)
        {
            uint8_t buf[2048];
            sockaddr_in from{};
            int len = sizeof from;
            const int n = recvfrom(g.s, reinterpret_cast<char*>(buf), sizeof buf, 0, reinterpret_cast<sockaddr*>(&from), &len);
            if (n < 0)
                break; // (nothing left, or the far end is not up yet: WSAECONNRESET)
            Receive(buf, n, from);
        }
        const int64_t now = Ticks();
        if (now >= pingAt)
        {
            pingAt = now + (g.synced ? 750 : 150);
            if (g.role == 2)
            {
                Head h = MakeHead(kHello);
                Send(&h, sizeof h);
            }
            PingMsg p{ MakeHead(kPing), int32_t(Ticks()), 0 };
            Send(&p, sizeof p);
        }
        if (g.mine.paused && now - g.pauseTold > 1500)
            g.mine.paused = 0;
        if (now >= statusAt || g.tell)
        {
            g.tell = false;
            statusAt = now + 300;
            StatusMsg s = g.mine;
            s.h = MakeHead(kStatus);
            Send(&s, sizeof s);
        }
        if (!g.entries.empty() && now - g.entriesAt >= 300)
        {
            g.entriesAt = now;
            for (EntryMsg& e : g.entries)
                e.h = MakeHead(kEntry), Send(&e, sizeof e);
        }
        if (now - g.menuSentAt >= 100)
        {
            // the page and the pointer: 30 times a second while they change, three times otherwise
            MenuMsg q = g.menu;
            if (now - g.raceAt < 1500)
                strcpy_s(q.page, "race"), q.where = 0;
            else if (now - g.menuAt > 3000)
                q.page[0] = 0, q.where = 0;
            const MenuMsg& o = g.menuSent;
            if (strcmp(q.page, o.page) || q.where != o.where || (q.where && (q.x != o.x || q.y != o.y)) || now - g.menuSentAt >= 1000)
            {
                q.h = MakeHead(kMenu);
                q.count = o.count + 1;
                Send(&q, sizeof q);
                g.menuSent = q, g.menuSentAt = now;
            }
        }
        for (size_t i = 0; i < g.out.size();)
        {
            if (g.out[i].due > now)
            {
                i++;
                continue;
            }
            SendNow(g.out[i].data.data(), g.out[i].data.size());
            g.out.erase(g.out.begin() + ptrdiff_t(i));
        }
        if (g.log && now >= logAt)
        {
            logAt = now + 5 * 3000;
            Log("co-op: round trip %.1f ms, clocks %.1f ms apart, sent %u (%u dropped on purpose), received %u, bad %u", g.rtt / 3.0,
                g.offset / 3.0, g.sent, g.dropped, g.received, g.bad);
        }
    }
}

void Start()
{
    if (const char* sim = getenv("GT4_COOP_SIM"))
        sscanf_s(sim, "%d,%d,%d", &g.delay, &g.jitter, &g.loss);
    if (const char* cut = getenv("GT4_COOP_CUT"))
        sscanf_s(cut, "%d,%d", &g.cutFrom, &g.cutTo);
    g.log = getenv("GT4_COOP_LOG") != nullptr;
    for (Car& c : g.cars)
        c.time = kNone;
    const char* e = getenv("GT4_COOP");
    if (const char* room = getenv("GT4_COOP_ROOM"); room && (!strncmp(room, "host", 4) || !strncmp(room, "join:", 5)))
    {
        std::lock_guard lock(g.m);
        if (*room == 'j')
            std::thread([file = std::string(room + 5)] { JoinFromFile(file); }).detach();
        else
            g.codeFile = room[4] == ':' ? room + 5 : "", Begin(true, "");
        return;
    }
    if (!e || !*e)
        return;
    std::string v(e), address = "127.0.0.1";
    const size_t a = v.find(':'), b = v.rfind(':');
    const std::string what = v.substr(0, a);
    if (a == std::string::npos || (what != "host" && what != "join"))
        return Log("co-op: GT4_COOP is host[:address]:port or join:address:port");
    if (b > a)
        address = v.substr(a + 1, b - a - 1);
    const int port = atoi(v.c_str() + b + 1);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    WSADATA wsa;
    if (port <= 0 || port > 65535 || WSAStartup(MAKEWORD(2, 2), &wsa) != 0 || inet_pton(AF_INET, address.c_str(), &addr.sin_addr) != 1)
        return Log("co-op: no such address or port");
    addr.sin_port = htons(uint16_t(port));
    g.s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    u_long nonblocking = 1;
    ioctlsocket(g.s, FIONBIO, &nonblocking);
    if (what == "host")
    {
        if (bind(g.s, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0)
            return Log("co-op: port %d is taken (%d)", port, WSAGetLastError());
        g.role = 1;
    }
    else
    {
        g.peer = addr;
        g.havePeer = true;
        g.role = 2;
    }
    if (const char* version = getenv("GT4_COOP_VERSION"))
        g_version = uint16_t(atoi(version));
    g.session = g.rng() | 1u;
    const char* name = getenv("GT4_COOP_NAME");
    strncpy_s(g.mine.name, name && *name ? name : g.role == 1 ? "Player 1" : "Player 2", _TRUNCATE);
    g.mine.week = -1;
    Ticks();
    g.mine.busy = 1;
    Log("co-op: %s, port %d%s", g.role == 1 ? "waiting for the other copy" : "joining", port, g.delay || g.jitter || g.loss ? ", simulated connection" : "");
    if (g.delay || g.jitter || g.loss)
        Log("co-op: what this copy sends is %d ms late, up to %d ms more, %d%% lost", g.delay, g.jitter, g.loss);
    std::thread(Run).detach();
}

int Role()
{
    static const bool once = (Start(), true);
    (void)once;
    return g.role;
}

int Now() { return int32_t(Ticks()) + (g.role == 2 ? g.offset.load() : 0); } // the starter's clock

}

extern "C" int gt4_coop_role(void) { return Role(); } // 0 off, 1 the starter, 2 the guest
extern "C" int gt4_coop_now(void) { return Now(); }
extern "C" int gt4_coop_alive(void)
{
    std::lock_guard lock(g.m);
    return Role() && Alive();
}

// The direct race (src/hal/game.cpp): tells the other copy this one's car (and the starter's race), waits for
// it and hands the guest the starter's race. field: 0 course, 1 car, 2 race.
extern "C" int gt4_coop_setup(const char* course, const char* car, const char* race)
{
    if (!Role())
        return 0;
    {
        std::lock_guard lock(g.m);
        strncpy_s(g.mine.course, course, _TRUNCATE);
        strncpy_s(g.mine.car, car, _TRUNCATE);
        strncpy_s(g.mine.race, race, _TRUNCATE);
    }
    for (int i = 0; i < 6000; i++, Sleep(10))
    {
        std::lock_guard lock(g.m);
        if (g.synced && g.haveTheirs && g.theirs.car[0] && Alive())
        {
            Log("co-op: connected, round trip %.1f ms; the other player's car is %s", g.rtt / 3.0, g.theirs.car);
            g.shared = g.direct = true, g.raceRole = g.role;
            return 1;
        }
    }
    Log("co-op: nobody came, racing alone");
    return 0;
}
extern "C" const char* gt4_coop_theirs(int field)
{
    static char s[3][40];
    std::lock_guard lock(g.m);
    memcpy(s[field], field == 0 ? g.theirs.course : field == 1 ? g.theirs.car : g.theirs.race, 40);
    return s[field];
}

// A race was set up (DynamicsConductor__initialize): the cars' old states go.
extern "C" void gt4_coop_race_begin(int cars)
{
    std::lock_guard lock(g.m);
    if (g.direct)
        g.mine.serial++;
    else if (g.shared && g.begun)
    {
        Log("co-op: this player started the race again alone");
        g.shared = false;
        g.mine.serial = 0;
    }
    g.mine.ready = 0;
    g.mine.cars = uint8_t(cars);
    for (int i = 0; i < kMaxCars; i++)
        g.cars[i].time = kNone, g.fresh[i] = false;
}

// The race's pause, told every frame (RaceBase__update); a race left from its pause menu stops telling, and the
// other copy then goes on without it.
extern "C" void gt4_coop_pause(int paused)
{
    std::lock_guard lock(g.m);
    g.pauseTold = g.raceAt = Ticks();
    if ((g.mine.paused != 0) == (paused != 0))
        return;
    Log("co-op: %s", paused ? "paused" : "running again");
    g.mine.paused = paused != 0;
    g.tell = true;
}

// Before every race step: nonzero holds it (the other copy is loading, or its player has paused). The starter
// names the start time once both are ready, half a second ahead, so both first steps fall together.
extern "C" int gt4_coop_hold(void)
{
    std::lock_guard lock(g.m);
    static uint32_t started = 0;
    static int64_t waitFrom = 0;
    const bool alive = Alive();
    if (!g.shared)
        return 0;
    if (g.mine.serial == started)
        return alive && g.theirs.serial == g.mine.serial && g.theirs.paused;
    if (!g.mine.ready)
        waitFrom = Ticks();
    g.mine.ready = 1;
    if (g.theirs.alone == g.mine.serial || (!alive && Ticks() - waitFrom > kLost) || Ticks() - waitFrom > 60 * 3000)
    {
        Log("co-op: the other copy did not come to the start");
        started = g.mine.serial;
        return 0;
    }
    if (g.raceRole == 1 && g.mine.startSerial != g.mine.serial && g.haveTheirs && g.theirs.serial == g.mine.serial && g.theirs.ready)
    {
        g.mine.startSerial = g.mine.serial;
        g.mine.startAt = Now() + 1500 + g.rtt;
    }
    const StatusMsg& from = g.raceRole == 1 ? g.mine : g.theirs;
    if (from.startSerial != g.mine.serial || from.startAt - Now() > 0)
        return 1;
    Log("co-op: race %u starts (%.1f ms after the agreed time)", g.mine.serial, (Now() - from.startAt) / 3.0);
    started = g.mine.serial;
    g.begun = true;
    g.entries.clear();
    return 0;
}

extern "C" void gt4_coop_send(const void* cars, int count)
{
    std::lock_guard lock(g.m);
    CarsMsg c;
    c.h = MakeHead(kCars);
    c.serial = g.mine.serial;
    c.count = std::clamp(count, 0, kMaxCars);
    memcpy(c.car, cars, sizeof(Car) * size_t(c.count));
    Send(&c, offsetof(CarsMsg, car) + sizeof(Car) * size_t(c.count));
}

// The newest state of car id (the starter's numbering): 1 when it has not been taken yet.
extern "C" int gt4_coop_take(int id, void* out)
{
    std::lock_guard lock(g.m);
    if (id < 0 || id >= kMaxCars || !g.fresh[id])
        return 0;
    g.fresh[id] = false;
    memcpy(out, &g.cars[id], sizeof(Car));
    return 1;
}

// GT4_COOP_TUNE=stiffness,damping (coop.c's followed cars; the defaults are there)
extern "C" int gt4_coop_tune(float* stiffness, float* damping)
{
    const char* e = getenv("GT4_COOP_TUNE");
    return e ? sscanf_s(e, "%f,%f", stiffness, damping) : 0;
}

// GT4_COOP_SLOW=ms[,spike,every] (test runs): every frame of a shared race takes ms longer, every n-th one spike ms more
extern "C" void gt4_coop_test_slow(void)
{
    static int ms = 0, spike = 0, every = 0, frame = 0;
    static const int set = getenv("GT4_COOP_SLOW") ? sscanf_s(getenv("GT4_COOP_SLOW"), "%d,%d,%d", &ms, &spike, &every) : 0;
    if (set > 0)
        Sleep(DWORD(ms + (every > 0 && ++frame % every == 0 ? spike : 0)));
}

extern "C" void gt4_coop_note(int frame, int cars, float mean, float worst, float age)
{
    if (g.log)
        Log("co-op: step %d, %d cars followed: %.2f m off on average, %.2f m at worst; states %.0f ms old", frame, cars, mean, worst, age);
}

// ---- An event ----
// A player who opens an event of GT Mode (its own page, with Start) invites the other, who may join from the menus:
// that copy then opens the same event with its own car. Start on either copy waits for the other's (the starter's
// may go without); both pressed is a round: both build the event's course again with a seventh car, the starter's
// field and places for both. The page comes back after the race and the next Start is the next round.
extern "C" int gt4_coop_shared(void) { return g.shared; }
extern "C" int gt4_coop_direct(void) { return g.shared && g.direct; }
extern "C" int gt4_coop_race_role(void) { return g.shared ? g.raceRole : 0; }

// (g.m held)
static void Invite()
{
    g.mine.invite = ++g.invites * 2 + uint32_t(g.role - 1);
    g.mine.want = g.mine.go = g.round = 0;
    g.raceRole = 1;
    g.tell = true;
}

// The event's page is about to show (again): label its race, course the track picked for it, cars its field
extern "C" void gt4_coop_event_page(const char* label, const char* course, int cars)
{
    if (!Role())
        return;
    std::lock_guard lock(g.m);
    g.waiting = g.alone = g.leave = false;
    if (!g.open && g.accepted && Alive() && g.theirs.invite == g.accepted && !strcmp(g.theirs.race, label) && !strcmp(g.theirs.course, course))
    {
        g.mine.joined = g.accepted;
        g.mine.want = g.mine.go = g.round = 0;
        g.raceRole = 2;
        Log("co-op: in %s's event %s%s%s", g.theirs.name, label, *course ? " on " : "", course);
    }
    else if (!g.mine.joined && !g.mine.invite && cars > 2) // (one against one has no room for a third)
    {
        strncpy_s(g.mine.race, label, _TRUNCATE);
        strncpy_s(g.mine.course, course, _TRUNCATE);
        Invite();
        Log("co-op: event %s%s%s open, the other player is asked", label, *course ? " on " : "", course);
    }
    g.open = true;
    g.accepted = 0;
    g.tell = true;
}
// What the event's own field is made of (before its page shows), and the joined event's: 0 none is joined
extern "C" void gt4_coop_event_field_put(int seed, int rivals, int i, const char* car, int colour)
{
    std::lock_guard lock(g.m);
    g.mine.seed = seed;
    g.mine.rivals = uint8_t(rivals);
    if (i < 0 || i >= 5)
        return;
    strncpy_s(g.mine.rival[i].car, car, _TRUNCATE);
    g.mine.rival[i].colour = colour;
}
extern "C" int gt4_coop_event_field_get(int* seed, int* rivals, int i, char* car, int n, int* colour)
{
    std::lock_guard lock(g.m);
    if (!g.mine.joined || !Alive() || g.theirs.invite != g.mine.joined)
        return 0;
    *seed = g.theirs.seed;
    *rivals = std::min<int>(g.theirs.rivals, 5);
    if (i >= 0 && i < 5)
    {
        strncpy_s(car, size_t(n), std::string(g.theirs.rival[i].car, strnlen(g.theirs.rival[i].car, 39)).c_str(), _TRUNCATE);
        *colour = g.theirs.rival[i].colour;
    }
    return 1;
}
// The invitation: its race's label and the track picked for it, then that event's name in the player's own language
extern "C" int gt4_coop_invited(char* race, char* course, int n)
{
    std::lock_guard lock(g.m);
    if (!Alive() || !g.haveTheirs || !g.theirs.invite)
        return 0;
    strncpy_s(race, size_t(n), g.theirs.race, _TRUNCATE);
    strncpy_s(course, size_t(n), g.theirs.course, _TRUNCATE);
    return 1;
}
extern "C" void gt4_coop_event_name(const char* race, const char* name)
{
    std::lock_guard lock(g.m);
    g.eventRace = race;
    g.eventName = name;
}
extern "C" void gt4_coop_event_close(void)
{
    if (!Role())
        return;
    std::lock_guard lock(g.m);
    if (g.mine.joined)
        g.mine.declined = g.mine.joined; // (leaving is a "not now": the starter need not wait)
    g.open = g.waiting = g.shared = g.begun = false;
    g.mine.invite = g.mine.joined = g.mine.want = g.mine.go = 0;
    g.mine.ready = 0;
    g.entries.clear();
    g.tell = true;
}
extern "C" int gt4_coop_event_open(void) { return g.open; }
extern "C" int gt4_coop_guest(void) // in (or on the way into) the other's event
{
    std::lock_guard lock(g.m);
    return g.accepted || g.mine.joined;
}
// the other player is in this event
extern "C" int gt4_coop_event_friend(void)
{
    std::lock_guard lock(g.m);
    return Alive() && (g.mine.joined ? g.theirs.invite == g.mine.joined : g.mine.invite && g.theirs.joined == g.mine.invite);
}
extern "C" void gt4_coop_series_goes(int on)
{
    std::lock_guard lock(g.m);
    g.series = on != 0;
}
// the joined event is no longer there
extern "C" int gt4_coop_event_gone(void)
{
    std::lock_guard lock(g.m);
    return g.open && g.mine.joined && !g.series && !(Alive() && g.theirs.invite == g.mine.joined);
}

// Start was pressed on the event's page; asked again each frame until it is not 0: 1 both start, 2 alone, 3 back to the menus
extern "C" int gt4_coop_event_start(void)
{
    std::lock_guard lock(g.m);
    const auto agreed = [&](uint32_t round) {
        g.round = round;
        g.waiting = false;
        g.shared = true;
        g.begun = false;
        g.mine.serial = (g.raceRole == 1 ? g.mine.invite : g.mine.joined) * 64 + round;
        g.mine.ready = 0;
        g.entries.clear();
        g.tell = true;
        Log("co-op: both start, race %u", g.mine.serial);
        return 1;
    };
    g.shared = false;
    g.waiting = true;
    if (g.mine.want != g.round + 1)
        g.mine.want = g.round + 1, g.tell = true;
    if (g.mine.joined)
    {
        if (g.leave || !Alive() || g.theirs.invite != g.mine.joined)
        {
            g.waiting = false;
            if (!g.series || g.leave)
                return 3;
            g.mine.joined = g.mine.want = g.mine.go = 0; // the starter left a championship: the rest of it alone
            g.tell = true;
            return 2;
        }
        return g.theirs.go > g.round ? agreed(g.theirs.go) : 0;
    }
    const bool here = Alive() && g.haveTheirs && g.mine.invite;
    if (here && !g.alone && g.theirs.joined == g.mine.invite)
    {
        if (g.theirs.want <= g.round)
            return 0;
        g.mine.go = g.round + 1;
        return agreed(g.round + 1);
    }
    if (here && !g.alone && g.theirs.declined != g.mine.invite && !g.theirs.busy)
        return 0;
    g.waiting = false;
    g.mine.invite = g.mine.want = g.mine.go = 0; // (the next page asks anew)
    g.tell = true;
    return 2;
}
// The race is over in this copy (or was left)
extern "C" void gt4_coop_event_over(void)
{
    std::lock_guard lock(g.m);
    if (g.direct)
        return;
    g.shared = g.begun = false;
    g.mine.ready = 0;
    g.entries.clear();
}

// The player finished the shared race: the other's place in it as their own copy has it, -1 while they have not
extern "C" int gt4_coop_over(int place)
{
    std::lock_guard lock(g.m);
    g.mine.over = g.mine.serial;
    g.mine.place = uint8_t(place);
    g.tell = true;
    return g.haveTheirs && g.theirs.over == g.mine.serial ? g.theirs.place : -1;
}
// What the player is told of it
extern "C" void gt4_coop_result(int place, int friendWon)
{
    std::lock_guard lock(g.m);
    g.result = friendWon ? std::string(g.theirs.name) + " won: first place counts for both" : place == 0 ? "You won: first place counts for both" : "";
    g.resultAt = Ticks();
}

// The field of a shared race. Each copy puts what it knows and waits for the rest.
extern "C" void gt4_coop_entry_put(int index, int count, int laps, int start, int kind, int points, const void* spec)
{
    std::lock_guard lock(g.m);
    EntryMsg e{};
    e.serial = g.mine.serial;
    e.index = uint8_t(index < 0 ? kGuest : index), e.count = uint8_t(count), e.laps = uint8_t(laps);
    e.start = start, e.kind = kind, e.points = points;
    memcpy(e.spec, spec, kSpec);
    static const char* bad = getenv("GT4_COOP_BAD"); // a test: damaged cars, N the eight bytes damaged
    if (bad)
        memset(e.spec + std::clamp(atoi(bad), 0, 46) * 8, 0x5A, 8);
    g.entries.push_back(e);
    g.entriesAt = 0;
}
static bool Refused() { return g.mine.serial && g.theirs.alone == g.mine.serial; }
extern "C" int gt4_coop_entry_get(int index, int* count, int* laps, int* start, int* kind, int* points, void* spec)
{
    for (int i = 0; i < 1500; i++, Sleep(10))
    {
        std::lock_guard lock(g.m);
        const EntryMsg& e = g.theirEntries[index < 0 ? kMaxCars : index];
        if (e.serial == g.mine.serial && e.count)
        {
            *count = e.count, *laps = e.laps, *start = e.start, *kind = e.kind, *points = e.points;
            memcpy(spec, e.spec, kSpec);
            return 1;
        }
        if (!Alive() || Refused())
            break;
    }
    std::lock_guard lock(g.m);
    Log("co-op: the other player's cars did not come, racing alone");
    g.shared = false;
    return 0;
}

// ... and what came is not a car this game has (runtime/coop_rules.c)
extern "C" void gt4_coop_entry_bad(int index)
{
    std::lock_guard lock(g.m);
    Log("co-op: the set-up of car %d is not one this game has, racing alone", index);
    g.result = std::string(g.theirs.name) + " has a car this game does not know: racing alone";
    g.resultAt = Ticks();
    g.mine.alone = g.mine.serial;
    g.tell = true;
    g.shared = false;
}

static bool Invited();

// The menus: 1 when the player has just said yes to the other's event, whose race this is
extern "C" int gt4_coop_join(char* race, char* course, int n)
{
    std::lock_guard lock(g.m);
    static const bool always = getenv("GT4_COOP_JOIN") != nullptr; // tests: every invitation is accepted
    if ((always || GetSettings().coopJoin) && Invited() && !g.dialog && !CoopTyping())
        g.accepted = g.theirs.invite;
    if (!g.accepted || g.open || !Alive() || g.theirs.invite != g.accepted || g.mine.joined == g.accepted)
        return 0;
    strncpy_s(race, size_t(n), g.theirs.race, _TRUNCATE);
    strncpy_s(course, size_t(n), g.theirs.course, _TRUNCATE);
    return 1;
}
// Tests: GT4_COOP_OPEN=seconds:label[@track[@five rivals' codes, + between]] opens that event from the world map, once
extern "C" int gt4_coop_test_event(char* race, int n)
{
    static const char* what = getenv("GT4_COOP_OPEN");
    static const int64_t from = Ticks();
    const char* label = what ? strchr(what, ':') : nullptr;
    if (!label || Ticks() - from < int64_t(atof(what) * 3000))
        return 0;
    strncpy_s(race, size_t(n), label + 1, _TRUNCATE);
    what = nullptr;
    return 1;
}
// ... and their car may enter it, or why it may not (the invitation stays)
extern "C" void gt4_coop_joining(const char* whyNot)
{
    std::lock_guard lock(g.m);
    if (whyNot)
    {
        Log("co-op: the car may not enter: %s", whyNot);
        g.result = std::string("Your car cannot enter: ") + whyNot;
        g.resultAt = Ticks();
        g.accepted = 0;
        return;
    }
    Log("co-op: joining %s", g.theirs.name);
    g.mine.joined = g.accepted;
    g.tell = true;
}

// (g.m held) the other's event this player may join now
static bool Invited()
{
    const bool menus = Ticks() - g.menuAt < 3000 && g.menu.page[0] && strcmp(g.menu.page, "title") && Ticks() - g.raceAt > 1500;
    g.mine.busy = !menus || g.open || CoopTyping();
    return menus && !g.open && Alive() && g.haveTheirs && g.theirs.invite && g.theirs.invite != g.mine.declined && g.theirs.invite != g.accepted;
}

// ---- The lobby page (src/game/runtime/coop_lobby.c; its widgets hal/coop_lobby.cpp) ----
static std::string g_codeTyped; // for Join Session
static const char* PageName(const char* page);
static std::string Friend() { return g.theirs.name[0] ? g.theirs.name : "Your Friend"; }
static std::string Spaced(const std::string& code) { return code.size() == 6 ? code.substr(0, 3) + " " + code.substr(3) : code; }

// broken near its middle when it is too long for one line of the Session Status pane
static std::string TwoLines(std::string t)
{
    if (t.size() <= 42)
        return t;
    if (const size_t stop = t.find(". "); stop != std::string::npos && stop < 42 && t.size() - stop < 44) // (between its sentences)
        return t.replace(stop + 1, 1, "\n");
    const size_t before = t.rfind(' ', t.size() / 2), after = t.find(' ', t.size() / 2);
    const size_t at = before == std::string::npos || (after != std::string::npos && after - t.size() / 2 < t.size() / 2 - before) ? after : before;
    if (at != std::string::npos)
        t[at] = '\n';
    return t;
}
// The lobby's player list: row i's name (0), where they are (1) and ping (2). Nonzero: somebody is there. Row 0 is this
// player, row 1 the other one; the rows after are for sessions of more than two.
extern "C" int gt4_coop_lobby_player(int i, int what, char* out, int n)
{
    std::lock_guard lock(g.m);
    const CoopLink link = g.state;
    const bool off = link == CoopLink::Off, linked = link == CoopLink::Linked && Alive();
    std::string t;
    int here = 0;
    if (i == 0)
    {
        here = 1;
        t = what == 0 ? (GetSettings().coopName.empty() ? "You" : GetSettings().coopName) : what == 1 ? (off ? "Not in a Session" : g.role == 1 ? "Session Host" : "Guest") : "";
    }
    else if (i == 1 && !off)
    {
        here = linked;
        if (what == 0)
            t = g.theirs.name[0] ? Friend() : "Your Friend";
        else if (what == 1)
        {
            t = linked ? PageName(g.theirMenu.page) : link == CoopLink::Waiting ? (g.theirs.name[0] ? "Left" : "Not Here Yet") : link == CoopLink::Ended ? "Left" : "Connecting";
            if (linked && t.empty())
                t = "In the Session";
        }
        else if (linked)
            t = std::to_string(g.rtt / 3) + " ms";
    }
    else if (static const bool crowd = getenv("GT4_COOP_CROWD") != nullptr; crowd && i < 6) // (a test: how a full list looks)
    {
        here = 1;
        t = what == 0 ? std::string("WWWWWWWWWWWW", size_t(i) * 2 + 2) : what == 1 ? "Championship Standings" : "999 ms";
    }
    strncpy_s(out, size_t(n), t.c_str(), _TRUNCATE);
    return here;
}
// the words of the page's parts (its order: enum in coop_lobby.c)
extern "C" void gt4_coop_lobby(int what, char* out, int n)
{
    std::lock_guard lock(g.m);
    const CoopLink link = g.state;
    const bool off = link == CoopLink::Off, host = g.role == 1, linked = link == CoopLink::Linked && Alive();
    std::string t;
    switch (what)
    {
    case 0: // the headline
        t = off ? (g.error.empty() ? "Start a Session or Join a Friend" : "No Connection")
            : link == CoopLink::Calling ? (host ? "Getting a Code" : "Looking for the Session")
            : link == CoopLink::Waiting ? (g.theirs.name[0] ? Friend() + " Has Left" : "Give Your Friend the Code: " + Spaced(g.code))
            : link == CoopLink::Ended ? Friend() + " Has Ended the Session"
            : linked ? "Playing with " + Friend() : "Connecting to " + Friend();
        break;
    case 1:
        t = off ? (g.error.empty() ? "The two PCs connect directly, so each sees the other's internet address." : g.error + ".")
            : link == CoopLink::Calling ? "This takes a moment."
            : link == CoopLink::Waiting ? (g.theirs.name[0] ? "The code still works: " + Spaced(g.code) : "You can play on while you wait. The session stays open.")
            : link == CoopLink::Ended ? "Start a new session to play on together."
            : linked ? "Open a race or an event, and your friend is invited to it."
            : Ticks() - g.stateAt > 12 * 3000 ? "No direct connection so far: one of your routers may be blocking it." : "This can take up to a minute.";
        break;
    case 2: t = linked ? "Connected Directly" : off ? "Offline" : link == CoopLink::Waiting ? "Waiting" : link == CoopLink::Ended ? "Ended" : "Connecting"; break;
    case 3: t = off ? "Start Session" : link == CoopLink::Waiting ? "Copy Code" : ""; break;
    case 4: t = off ? "Join Session" : link == CoopLink::Ended ? "OK" : linked || link == CoopLink::Waiting ? (host ? "End Session" : "Leave") : "Cancel"; break;
    case 5: t = Spaced(off ? g_codeTyped : g.code); break;
    case 6: t = GetSettings().coopName; break;
    case 7: t = off ? "Open a session and get a code for your friend." : "Copy the code, to send it to your friend."; break; // the buttons' help
    case 8: t = off ? "Join your friend's session with their code." : link == CoopLink::Ended ? "Back to the start." : linked || link == CoopLink::Waiting ? (host ? "Close the session for both of you." : "Leave your friend's session.") : "Stop connecting."; break;
    case 9: t = linked ? (host ? "End the session with " : "Leave the session with ") + Friend() + "?" : ""; break; // asked before the second button's work
    default: break;
    }
    if (what == 1)
        t = TwoLines(t);
    strncpy_s(out, size_t(n), t.c_str(), _TRUNCATE);
}
// 0 the first button, 1 the second: 1 done, 2 a code must be typed first
extern "C" int gt4_coop_lobby_press(int second)
{
    std::string copy;
    {
        std::lock_guard lock(g.m);
        if (g.state == CoopLink::Off && !second)
        {
            if (const char* file = getenv("GT4_COOP_CODE"))
                g.codeFile = file;
            Begin(true, "");
        }
        else if (g.state == CoopLink::Off)
        {
            if (g_codeTyped.size() != 6)
                return 2;
            Begin(false, g_codeTyped);
        }
        else if (second)
            Leave();
        else
            copy = g.code;
    }
    if (!copy.empty())
        CoopCopy(copy);
    return 1;
}
// the boxes can be typed in: before a session
extern "C" int gt4_coop_lobby_free(void)
{
    std::lock_guard lock(g.m);
    return g.state == CoopLink::Off;
}
// Enter on the keyboard: 1 a code, 2 a name
extern "C" void gt4_coop_lobby_typed(int mode)
{
    std::string t = CoopTypedText();
    while (!t.empty() && t.back() == ' ')
        t.pop_back();
    std::lock_guard lock(g.m);
    if (mode == 1)
        g_codeTyped = t;
    else if (!t.empty())
    {
        GetSettings().coopName = t;
        SaveSettings({ { "coop_name", t } }, "# co-op: what the other player sees this one called");
    }
}
// the pull-downs: 0 invitations (0 ask, 1 join), 1 the other's pointer (0 shown, 1 hidden)
extern "C" int gt4_coop_option(int which) { return which == 0 ? GetSettings().coopJoin : !GetSettings().coopPointer; }
extern "C" void gt4_coop_option_set(int which, int v)
{
    if (gt4_coop_option(which) == v)
        return;
    if (which == 0)
        GetSettings().coopJoin = v != 0, SaveSettings({ { "coop_invitations", v ? "join" : "ask" } }, "# co-op: the other player's races, asked about or joined");
    else
        GetSettings().coopPointer = !v, SaveSettings({ { "coop_pointer", v ? "false" : "true" } }, "# co-op: the other player's pointer in the menus");
}
// The invitation, as GT4's own question (coop_lobby.c): 1 once it is to be asked
extern "C" int gt4_coop_ask(char* text, int n)
{
    std::lock_guard lock(g.m);
    if (!g.ask)
        return 0;
    g.ask = false;
    const std::string event = !g.eventName.empty() && g.eventRace == g.theirs.race ? g.eventName : "a race";
    strncpy_s(text, size_t(n), (Friend() + " invites you to " + event + ".\nJoin now?").c_str(), _TRUNCATE);
    g.asked = g.theirs.invite;
    return 1;
}
extern "C" int gt4_coop_asking(void) // it still stands
{
    std::lock_guard lock(g.m);
    static int64_t seen = 0;
    if (Alive() && g.theirs.invite == g.asked && g.asked)
        seen = Ticks();
    return Ticks() - seen < 3 * 3000; // (a hitch does not take it away)
}
extern "C" void gt4_coop_answer(int yes)
{
    std::lock_guard lock(g.m);
    if (!g.asked || g.theirs.invite != g.asked)
        return;
    if (yes)
        g.accepted = g.asked;
    else
        g.mine.declined = g.asked, g.tell = true, Log("co-op: not now");
    g.asked = 0;
}

// The pad, before the game sees it (hal/iop_pad.cpp): Select answers an invitation, and Cross and Circle end the wait
// for the other player. True: the game sees nothing pressed.
bool CoopInput(uint16_t pressed)
{
    constexpr uint16_t kSelect = 1, kArrows = 0xF0, kCircle = 0x2000, kCross = 0x4000;
    static bool swallow = false;
    Role();
    const uint16_t down = uint16_t(pressed & ~g_held.exchange(pressed));
    if (pressed & kArrows)
        CoopTypedOver();
    std::lock_guard lock(g.m);
    const bool invited = Invited();
    if (!g.role)
        return swallow = swallow && pressed;
    if (g.waiting)
    {
        if (g.mine.joined ? (down & kCircle) != 0 : (down & kCross) != 0)
            (g.mine.joined ? g.leave : g.alone) = true;
        return swallow = true;
    }
    if (invited && !g.dialog && !g.asked && !CoopTyping() && (down & kSelect))
        return g.ask = swallow = true;
    if (swallow && pressed)
        return true;
    return swallow = false;
}

// A stand-in for the other player (tools/coop_play.ps1): past the title, then nothing on the map (the invitations are
// accepted by themselves), Start on the event's page, and through its own results, replay and trophy
uint16_t CoopFriendButtons()
{
    static const char* how = getenv("GT4_COOP_JOIN");
    static const bool play = how && !strcmp(how, "play");
    if (!play)
        return 0;
    constexpr uint16_t kStart = 8, kCross = 0x4000;
    std::lock_guard lock(g.m);
    const int64_t now = Ticks(), turn = now / (4 * 3000);
    if (now % (4 * 3000) > 600) // a fifth of a second, every four
        return 0;
    if (now - g.menuAt < 1500)
        return !strcmp(g.menu.page, "title") || (g.open && g.mine.joined && !g.waiting) ? kCross : 0;
    if (g.mine.serial && g.mine.over == g.mine.serial)
        return turn % 3 == 1 ? kStart : kCross;
    return 0;
}

// ---- The menus (src/game/runtime/coop_menu.c) ----
extern "C" void gt4_coop_place(const char* page, float x, float y, int where)
{
    std::lock_guard lock(g.m);
    g.dialog = !strcmp(page, "Dialog");
    if (g.dialog && g.menu.page[0])
        page = g.menu.page;
    if (strncmp(g.menu.page, page, sizeof g.menu.page - 1))
    {
        strncpy_s(g.menu.page, page, _TRUNCATE);
        if (g.log)
            Log("co-op: page %s", g.menu.page);
    }
    g.menu.x = x, g.menu.y = y, g.menu.where = uint8_t(where);
    g.menuAt = Ticks();
}
extern "C" void gt4_coop_map(float x, float y, float w, float h)
{
    std::lock_guard lock(g.m);
    g.map[0] = x, g.map[1] = y, g.map[2] = w, g.map[3] = h;
}
extern "C" void gt4_coop_own_week(int week)
{
    std::lock_guard lock(g.m);
    if (g.mine.week != week)
        Log("co-op: the dealers' week here is %d", week);
    g.mine.week = week;
}
extern "C" int gt4_coop_week(void)
{
    if (Role() != 2)
        return -1;
    std::lock_guard lock(g.m);
    return Alive() && g.haveTheirs ? g.theirs.week : -1;
}

// Where a page is, in words; the pages are the GT Mode script's root windows.
static const char* PageName(const char* page)
{
    static const struct { const char *page, *name; } kPages[] = {
        { "race", "In a Race" }, { "title", "Main Menu" }, { "TopRoot", "World Map" }, { "HomeRoot", "Home" }, { "GarageRoot", "Garage" }, { "UsedCarRoot", "Used Cars" },
        { "NationRoot", "Car Dealers" }, { "DealerRoot", "Car Dealer" }, { "BuyCarRoot", "Looking at a Car" }, { "BuyCarDialog", "Buying a Car" },
        { "GetCarRoot", "New Car" }, { "TuningRoot", "Tuning Shop" }, { "TuningApplyRoot", "Tuning Shop" }, { "TuningDialog", "Tuning Shop" },
        { "LicenseRoot", "License Center" }, { "LicenseDetailRoot", "License Center" }, { "MissionRoot", "Missions" }, { "EventHallRoot", "Race Events" },
        { "EventCourseRoot", "Race Events" }, { "EventInfoDialog", "Race Events" }, { "CourseEntryRoot", "Choosing a Track" }, { "GTAutoRoot", "GT Auto" },
        { "CarWashRoot", "GT Auto" }, { "OilChangeRoot", "GT Auto" }, { "WheelShopRoot", "GT Auto" }, { "WheelMakerRoot", "GT Auto" }, { "WingShopRoot", "GT Auto" },
        { "PhotoTravelRoot", "Photo Travel" }, { "StatusRoot", "Game Status" }, { "LogRoot", "Diary" }, { "PresentRoot", "Prize Car" }, { "RaceEventRoot", "Ready to Race" }, { "PracticeRoot", "Ready to Race" }, { "ChampionshipRoot", "Ready to Race" }, { "PrizeRoot", "Race Results" },
        { "CoopRoot", "Co-op Lobby" }, { "CoopKeyRoot", "Co-op Lobby" }, { "AfterRoot", "Race Results" },
    };
    for (const auto& p : kPages)
        if (!strcmp(p.page, page))
            return p.name;
    return "";
}

bool CoopShow(CoopView& v)
{
    if (!g.role)
        return false;
    static float sx, sy; // the pointer shown, easing to the one last heard of
    static uint8_t swhere;
    static int64_t sat;
    std::lock_guard lock(g.m);
    const int64_t now = Ticks();
    const bool racing = now - g.raceAt < 1500, menu = !racing && now - g.menuAt < 1500;
    const bool here = Alive() && g.haveTheirs;
    const std::string who = Friend();
    v.menu = menu;
    if (racing && here && g.theirs.serial == g.mine.serial && g.theirs.paused)
        v.notice = who + " Paused the Race";
    if (!g.result.empty() && now - g.resultAt < 8 * 3000)
        v.notice = g.result;
    const std::string event = !g.eventName.empty() && g.eventRace == g.theirs.race ? g.eventName : "a Race";
    const bool invited = Invited() && !g.asked;
    if (invited && g.invitedId != g.theirs.invite)
        g.invitedId = g.theirs.invite, g.invitedAt = now;
    if (invited && v.notice.empty() && now - g.invitedAt < 8 * 3000)
        v.notice = who + " Invites You to " + event + ", Press Select";
    else if (g.waiting && g.mine.joined)
        v.notice = "Waiting for " + who + " to Start   Circle: Leave";
    else if (g.waiting)
        v.notice = "Waiting for " + who + (g.theirs.joined == g.mine.invite ? "" : "'s Answer") + "   Cross: Start Alone";
    if (!menu)
        return !v.notice.empty();
    const bool lobby = !strncmp(g.menu.page, "Coop", 4); // (it says all this itself)
    if (!here && g.room)
        v.line = g.state == CoopLink::Waiting ? "Waiting for Your Friend: " + Spaced(g.code) : g.state == CoopLink::Ended ? who + " Has Ended the Session" : "Connecting to " + who;
    else if (!here)
        v.line = g.haveTheirs ? who + " Has Left" : "Waiting for " + who;
    else
    {
        const std::string place = PageName(g.theirMenu.page);
        v.line = who + (place.empty() ? "" : ": " + place);
        if (invited)
            v.line = who + " Invites You, Press Select";
        else if (g.open && g.mine.invite && !g.waiting)
            v.line = g.theirs.joined == g.mine.invite ? who + (g.theirs.want > g.round ? " Is Ready" : " Has Joined") : g.theirs.declined == g.mine.invite ? who + " Can't Race Now"
                     : g.theirs.busy ? (place.empty() ? who + " Is Busy" : who + ": " + place) : who + " Is Invited";
        else if (g.open && g.mine.joined && !g.waiting)
            v.line = g.theirs.want > g.round ? who + " Is Ready" : "Racing with " + who;
        const MenuMsg& q = g.theirMenu;
        if (GetSettings().coopPointer && q.where && !strcmp(q.page, g.menu.page) && (q.where == 2) == (g.menu.where == 2))
        {
            const float dt = float(now - sat) / 3000.0f;
            const float k = dt > 0.5f || swhere != q.where ? 1.0f : 1.0f - std::exp(-dt / 0.05f);
            sx += (q.x - sx) * k, sy += (q.y - sy) * k;
            swhere = q.where, sat = now;
            v.x = sx, v.y = sy;
            if (q.where == 2)
                v.x = g.map[0] + sx * g.map[2], v.y = g.map[1] + sy * g.map[3];
            v.name = who;
            v.pointer = v.x > -0.02f && v.x < 1.0f && v.y > -0.02f && v.y < 1.0f;
        }
    }
    if (lobby)
        v.line.clear();
    return true;
}
// ... in the menus, for their own widgets (coop_lobby.c): 1 the pointer is to be shown
extern "C" int gt4_coop_drawn(char* line, char* notice, char* name, int n, float* x, float* y)
{
    CoopView v;
    const bool any = CoopShow(v) && v.menu;
    strncpy_s(line, size_t(n), any ? v.line.c_str() : "", _TRUNCATE);
    strncpy_s(notice, size_t(n), any ? v.notice.c_str() : "", _TRUNCATE);
    strncpy_s(name, size_t(n), any ? v.name.c_str() : "", _TRUNCATE);
    *x = v.x, *y = v.y;
    return any && v.pointer;
}
