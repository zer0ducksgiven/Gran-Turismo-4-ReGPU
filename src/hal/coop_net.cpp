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
#include "host/log.h"

namespace
{
constexpr uint32_t kMagic = 0x4F433447; // "G4CO"
uint16_t g_version = 2; // of the messages and of how a shared race runs: both copies must have the same (GT4_COOP_VERSION: a test)
constexpr int kMaxCars = 32;
constexpr int kLost = 5 * 3000;         // silence (1/3000 s) after which the other copy counts as gone
constexpr int kNone = INT32_MIN;

enum Type : uint8_t { kHello = 1, kPing, kPong, kStatus, kCars, kMenu };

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
};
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
};
Link g;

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
void Receive(const uint8_t* p, int n, const sockaddr_in& from)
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
    const bool same = g.havePeer && from.sin_addr.s_addr == g.peer.sin_addr.s_addr && from.sin_port == g.peer.sin_port;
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

void Run()
{
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    int64_t pingAt = 0, statusAt = 0, logAt = 0;
    for (;;)
    {
        fd_set set;
        FD_ZERO(&set);
        FD_SET(g.s, &set);
        timeval tv{ 0, 1000 };
        const bool any = select(0, &set, nullptr, nullptr, &tv) > 0;
        std::lock_guard lock(g.m);
        for (int k = 0; any && k < 64; k++)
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
    const char* e = getenv("GT4_COOP");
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
    for (Car& c : g.cars)
        c.time = kNone;
    if (const char* sim = getenv("GT4_COOP_SIM"))
        sscanf_s(sim, "%d,%d,%d", &g.delay, &g.jitter, &g.loss);
    if (const char* cut = getenv("GT4_COOP_CUT"))
        sscanf_s(cut, "%d,%d", &g.cutFrom, &g.cutTo);
    g.log = getenv("GT4_COOP_LOG") != nullptr;
    Ticks();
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

bool Alive() { return g.havePeer && g.peerSession && Ticks() - g.lastHeard < kLost; }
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
    g.mine.serial++;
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
    if (g.mine.serial == started)
        return alive && g.theirs.serial == g.mine.serial && g.theirs.paused;
    if (!g.mine.ready)
        waitFrom = Ticks();
    g.mine.ready = 1;
    if ((!alive && Ticks() - waitFrom > kLost) || Ticks() - waitFrom > 60 * 3000)
    {
        Log("co-op: the other copy did not come to the start");
        started = g.mine.serial;
        return 0;
    }
    if (g.role == 1 && g.mine.startSerial != g.mine.serial && g.haveTheirs && g.theirs.serial == g.mine.serial && g.theirs.ready)
    {
        g.mine.startSerial = g.mine.serial;
        g.mine.startAt = Now() + 1500 + g.rtt;
    }
    const StatusMsg& from = g.role == 1 ? g.mine : g.theirs;
    if (from.startSerial != g.mine.serial || from.startAt - Now() > 0)
        return 1;
    Log("co-op: race %u starts (%.1f ms after the agreed time)", g.mine.serial, (Now() - from.startAt) / 3.0);
    started = g.mine.serial;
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

extern "C" void gt4_coop_note(int frame, int cars, float mean, float worst, float age)
{
    if (g.log)
        Log("co-op: step %d, %d cars followed: %.2f m off on average, %.2f m at worst; states %.0f ms old", frame, cars, mean, worst, age);
}

// ---- The menus (src/game/runtime/coop_menu.c) ----
extern "C" void gt4_coop_place(const char* page, float x, float y, int where)
{
    std::lock_guard lock(g.m);
    if (!strcmp(page, "Dialog") && g.menu.page[0])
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
        { "race", "in a race" }, { "title", "main menu" }, { "TopRoot", "world map" }, { "HomeRoot", "home" }, { "GarageRoot", "garage" }, { "UsedCarRoot", "used cars" },
        { "NationRoot", "car dealers" }, { "DealerRoot", "car dealer" }, { "BuyCarRoot", "looking at a car" }, { "BuyCarDialog", "buying a car" },
        { "GetCarRoot", "new car" }, { "TuningRoot", "tuning shop" }, { "TuningApplyRoot", "tuning shop" }, { "TuningDialog", "tuning shop" },
        { "LicenseRoot", "licence centre" }, { "LicenseDetailRoot", "licence centre" }, { "MissionRoot", "missions" }, { "EventHallRoot", "race events" },
        { "EventCourseRoot", "race events" }, { "EventInfoDialog", "race events" }, { "CourseEntryRoot", "choosing a track" }, { "GTAutoRoot", "GT Auto" },
        { "CarWashRoot", "GT Auto" }, { "OilChangeRoot", "GT Auto" }, { "WheelShopRoot", "GT Auto" }, { "WheelMakerRoot", "GT Auto" }, { "WingShopRoot", "GT Auto" },
        { "PhotoTravelRoot", "photo travel" }, { "StatusRoot", "game status" }, { "LogRoot", "diary" }, { "PresentRoot", "prize car" }, { "RaceEventRoot", "ready to race" },
        { "AfterRoot", "race results" },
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
    const char* who = g.theirs.name;
    if (racing && here && g.theirs.serial == g.mine.serial && g.theirs.paused)
        v.banner = std::string(who) + " paused the race";
    if (!menu)
        return !v.banner.empty();
    if (!here)
        v.chip = g.haveTheirs ? std::string(who) + " has left" : g.role == 1 ? "Waiting for the other player" : "Looking for the other player";
    else
    {
        const char* place = PageName(g.theirMenu.page);
        v.chip = std::string(who) + (*place ? std::string(": ") + place : "");
        const MenuMsg& q = g.theirMenu;
        if (q.where && !strcmp(q.page, g.menu.page) && (q.where == 2) == (g.menu.where == 2))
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
    return true;
}
