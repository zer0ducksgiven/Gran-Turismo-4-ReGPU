// GT Mode co-op, the link between the copies of the game (docs/COOP-PLAN.md): a UDP socket, a clock all copies share,
// the race start agreed by all, and the latest state of every car the other copies run.
//
// Up to six players, each with a seat: the host 0, the guests 1 to 5. A guest is connected to the host alone; what a
// guest sends, the host's copy passes on to the other guests as it is. So nobody but the host learns a guest's
// address, and one good line is enough. The clock is the host's.
//
// Anybody may open an event: that player is its starter, whose copy runs the computer's cars.
// The cars themselves are packed and followed in src/game/runtime/coop.c.
//
//   GT4_COOP=host[:address]:port      waits for the other copy (no address: 127.0.0.1, this PC only)
//   GT4_COOP=join:address:port        connects to it, at seat GT4_COOP_SEAT (1 to 5; 1)
//   GT4_COOP_SIM=delay,jitter,loss    (ms, ms, %) holds back or drops what this copy sends, to test a real
//                                     connection on one PC; delay is one way
//   GT4_COOP_CUT=from,to             this copy sends nothing between these seconds of its run (a lost connection)
//   GT4_COOP_NAME=name                what the other player sees this one called (Player 1 or 2 otherwise)
//   GT4_COOP_ROOM=host:file           (or join:file) a session by a code, as from the panel; the file carries the code
//   GT4_COOP_CODE=file               the lobby writes its code there, and a ~ typed at its keyboard (GT4_INPUT) types it
//   GT4_COOP_BAD=N                    sends damaged cars (a test of coop_rules.c's check)
//   GT4_COOP_PART=N                   ... and a part the other games do not have, at that place of the set-up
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
#include <map>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "hal/coop.h"
#include "hal/game_abi.h"
#include "hal/low_memory.h"
#include "hal/coop_path.h"
#include "hal/modules.h"
#include "hal/rygar/features.h"
#include "hal/rygar/weather.h"
#include "game/include/rygar_weather.h"
#include "hal/coop_room.h"
#include "hal/vspec.h"
#include "hal/vspec_features.h"
#include "host/card_backup.h"
#include "host/discord.h"
#include "host/log.h"
#include "host/settings.h"

#if GT4_SPECII
static int gt4_grid_chosen() { return 6; } // (co-op is for GT4 itself so far)
#else
extern "C" int GT4_GAME_ABI gt4_grid_chosen(void); // game.cpp
#endif

namespace
{
constexpr uint32_t kMagic = 0x4F433447; // "G4CO"
uint16_t g_version = 11; // of the messages and of how a shared race runs: both copies must have the same (GT4_COOP_VERSION: a test). 9: physics always 360 Hz in a session; 10: an event's own rows go with it, and what players' Z-tune settings make different; 11: Rygar Edition's
constexpr int kMaxCars = 32;
constexpr int kSeats = kPathSeats;
constexpr int kLost = 5 * 3000;         // silence (1/3000 s) after which the other copy counts as gone
constexpr int kNone = INT32_MIN;

enum Type : uint8_t { kHello = 1, kPing, kPong, kStatus, kCars, kMenu, kEntry, kRow };

#pragma pack(push, 1)
struct Head
{
    uint32_t magic;
    uint16_t version;
    uint8_t type;
    uint8_t seat; // the sender's
    uint32_t session; // the sender's run
};
struct PingMsg { Head h; int32_t t0, t1; };
struct StatusMsg
{
    Head h;
    uint32_t serial;  // the sender's count of races set up
    uint8_t ready, paused, cars;
    uint8_t seats;    // the host's: who is in the session, a bit a seat
    int32_t startAt;  // the starter's: when race `startSerial` starts (shared clock)
    uint32_t startSerial;
    char course[40], race[40], car[40];
    char name[24];
    int32_t week; // the used car dealers' week of the sender's save, -1 while there is none
    // an event one of the two opened (below, "An event"); `race` is its label, `course` the
    // track the player picked for it ("" the race's own: the Family Cup is one race for every track)
    uint32_t invite;  // the sender's open event, 0 none
    uint32_t joined;           // the event of another's the sender joined
    uint32_t declined[kSeats]; // ... and those they said no to, by the starter's seat
    uint32_t want, go; // the round (a race of the event) whose Start the sender pressed; the starter's: the round agreed
    uint8_t who, on;   // the starter's, of round `go`: whose cars are in it (a bit a seat), and who of them drives
    uint8_t closed;    // the starter's championship has begun: nobody else can join
    uint8_t grid;      // the sender's own grid (gt4_grid_own)
    int32_t rtt;       // the sender's round trip to the host
    uint32_t over;     // the shared race the sender last finished, and where (0 the first)
    uint8_t place;
    uint8_t busy;      // the sender can't answer an invite now (racing, or not in GT Mode's menus)
    uint32_t alone; // the shared race this copy will not run: it could not take the other's cars
    int32_t seed;   // what the event's field is picked with, so its page lists the same cars on both
    uint8_t rivals; // ... or the cars the Family Cup's menu picked
    struct { char car[40]; int32_t colour; } rival[5];
    // Z-tune may be on for one and off for another, or set another way
    uint32_t carChanges;    // the sender's car changes (hal::VspecCarChanges)
    uint8_t damage;    // car damage acts on driving there
    uint8_t ztune;     // Z-tune is on there
    uint8_t rows;      // how many races the open event has (their rows: RowMsg)
    uint8_t agreed;    // the starter's, of round `go`: kDiscCars ...
    uint32_t have;     // the invite of another's whose rows have all come
    uint8_t rygar;     // Rygar Edition's rules that are on there: kWeather, kPenalties, kNoWear
    uint8_t penalty;   // ... how many seconds one lasts
    RygarWeatherSeed sky; // ... the starter's, of round `go`: its weather (category RW_NONE: none)
    RygarWeatherSeed ahead; // ... and of the event it has open, for the pages of those who join
};
enum : uint8_t { kDiscCars = 1, kFullDamage = 2, kWeather = 4, kPenalties = 8, kNoWear = 16 }; // GT4's own cars for all; damage acts on driving for all; the starter's weather, penalties, beginners' races without wear
constexpr int kRows = 16, kRowBytes = 0x98, kPool = 64;
struct RowMsg // a race of the event the sender opened, as its game has it: the track, the laps, the rules, the prizes
{
    Head h;
    uint32_t invite, key; // the RACE row's
    uint8_t index, count, pool, pad;
    uint8_t row[kRowBytes];
    uint32_t rival[kPool]; // its opponents (ENEMY_CARS), where they are not the disc's: only `pool` of them are sent
};
constexpr int kSpec = 0x178; // a car's whole set-up: GT4's garage record, as every car of a race holds one
struct EntryMsg // one car of the field of a shared race, each repeated until the race starts
{
    Head h;
    uint32_t serial;
    uint8_t index, count, laps, pad; // index: the starter's numbering; kGuest: the sender's own car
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

struct Out { int64_t due; int seat; std::vector<uint8_t> data; };

struct Peer // another player, by seat
{
    sockaddr_in addr{};  // (without a room)
    bool way = false;    // can be sent to from here: the host for a guest, the guests for the host
    uint32_t session = 0;
    StatusMsg st{};
    bool have = false;   // ... has come
    int64_t lastHeard = 0;
    MenuMsg menu{};
    std::vector<RowMsg> rows; // of the event they have open, by index
    EntryMsg own{};      // their car in the race being set up
    std::string name;    // kept after they left
    // the clock: theirs - ours, from the quickest of the recent pings
    struct Sample { int rtt, offset; };
    std::deque<Sample> samples;
    int rtt = 0;
    // the way to them, in a room
    CoopLink state = CoopLink::Off; // Off, Searching or Linked
    int64_t stateAt = 0, againAt = 0;
    // their pointer as shown, easing to the one last heard of
    float x = 0, y = 0;
    uint8_t where = 0;
    int64_t shownAt = 0;
};

struct Link
{
    int role = 0; // 1 the host, 2 a guest
    int seat = 0;
    SOCKET s = INVALID_SOCKET;
    uint32_t session = 0;
    std::mutex m;
    StatusMsg mine{};
    Peer p[kSeats];
    int64_t pauseTold = 0;
    bool tell = false; // the status goes out at once
    Car cars[kMaxCars]{};
    bool fresh[kMaxCars]{};
    MenuMsg menu{}, menuSent{};
    int64_t menuAt = -100000, menuSentAt = 0, raceAt = -100000; // when the game last told of a menu page, of a race
    float map[4]{}; // this copy's world map in the picture: x, y, w, h
    std::atomic<int> offset{ 0 }; // a guest's: the host's clock - ours
    std::atomic<bool> synced{ false };
    // simulated connection
    int delay = 0, jitter = 0, loss = 0, cutFrom = 0, cutTo = 0;
    std::vector<Out> out;
    std::mt19937 rng{ std::random_device{}() };
    unsigned sent = 0, dropped = 0, received = 0, bad = 0;
    uint64_t sentBytes = 0;
    int64_t deafUntil = 0; // the session just ended: what still comes is not heard
    bool log = false;
    // the race being set up or run
    bool shared = false; // with other copies
    int raceRole = 0;    // 1 this copy is the starter's, 2 another is
    int starter = 0;     // its seat
    uint8_t who = 0, on = 0; // as the starter's status had them when the round was agreed
    bool direct = false; // the test hook's race, agreed by gt4_coop_setup
    // the event this copy has open (its own, or another's it joined)
    bool open = false, waiting = false, alone = false, leave = false, begun = false;
    uint32_t refused = 0; // the invite this player's car did not fit: no longer accepted by itself
    uint32_t invites = 0, accepted = 0; // events opened so far; the invite the player said yes to
    uint8_t agreed = 0;   // the shared race's: kDiscCars ...
    RygarWeatherSeed sky{}; // ... with kWeather
    RygarWeatherSeed here{}; // the weather of the event this copy has entered
    int penalty = 0;      // ... with kPenalties
    std::vector<RowMsg> rows;  // the own event's, to be sent
    std::vector<RowMsg> joinedRows; // the joined event's, in use until it is left
    int64_t rowsAt = 0;
    uint32_t round = 0;
    bool series = false; // a championship with others in it has begun: each goes on alone when the rest are gone
    bool dialog = false, ask = false;   // a dialog covers the menu page; the question is to come up
    uint32_t asked = 0;                 // ... and is up, about this invite
    bool picking = false;               // ... the player is in the garage, picking a car for it
    int64_t invitedAt = 0;
    uint32_t invitedId = 0;
    std::vector<EntryMsg> entries;      // what this copy sends of the field
    EntryMsg field[kMaxCars]{};         // ... and what the starter sent
    int64_t entriesAt = 0;
    int64_t resultAt = -100000; // a shared race just ended
    std::string result;
    std::string eventRace, eventName; // the race last invited to, its event in words
    // a session by a code (coop_room.cpp, coop_path.cpp) in place of an address
    bool room = false, running = false;
    CoopLink state = CoopLink::Off;
    std::string code, error;
    std::string codeFile; // a test's
    int64_t stateAt = 0, askedAt = 0;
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

void SendNow(int seat, const void* p, size_t n)
{
    if (g.room)
        return PathSend(seat, p, n);
    const sockaddr_in& to = g.p[seat].addr;
    sendto(g.s, static_cast<const char*>(p), int(n), 0, reinterpret_cast<const sockaddr*>(&to), sizeof to);
}

// (g.m held)
void SendTo(int seat, const void* p, size_t n)
{
    if (!g.p[seat].way)
        return;
    g.sent++, g.sentBytes += n;
    const int64_t second = Ticks() / 3000;
    if (second >= g.cutFrom && second < g.cutTo)
        return;
    if (g.loss && int(g.rng() % 100) < g.loss)
    {
        g.dropped++;
        return;
    }
    if (!g.delay && !g.jitter)
        return SendNow(seat, p, n);
    const int extra = g.jitter ? int(g.rng() % unsigned(g.jitter * 3 + 1)) : 0;
    const auto* b = static_cast<const uint8_t*>(p);
    g.out.push_back({ Ticks() + g.delay * 3 + extra, seat, std::vector<uint8_t>(b, b + n) });
}

// ... from a guest to the host, whose copy passes it on
void Send(const void* p, size_t n)
{
    for (int i = 0; i < kSeats; i++)
        SendTo(i, p, n);
}
// the cars and entries of race `serial`: the host's go to those who are in it
void SendRace(const void* p, size_t n, uint32_t serial, int from)
{
    for (int i = 0; i < kSeats; i++)
        if (i != from && (g.role == 2 || (g.p[i].have && g.p[i].st.serial == serial)))
            SendTo(i, p, n);
}

bool Alive(int seat)
{
    const Peer& p = g.p[seat];
    if (seat == g.seat || !p.session || !p.have || Ticks() - p.lastHeard >= kLost)
        return false;
    return g.role == 1 ? p.way : g.p[0].way && Ticks() - g.p[0].lastHeard < kLost;
}
int Others() // how many are there
{
    int n = 0;
    for (int i = 0; i < kSeats; i++)
        n += Alive(i);
    return n;
}
int First() // the first other player, -1 none
{
    for (int i = 0; i < kSeats; i++)
        if (Alive(i))
            return i;
    return -1;
}
std::string Name(int seat) { return g.p[seat].name.empty() ? "Your Friend" : g.p[seat].name; }
std::string Names(unsigned seats) // "Sam, Kim and Lee"
{
    std::string t;
    for (int i = 0; i < kSeats; i++)
        if (seats >> i & 1)
        {
            seats &= ~(1u << i);
            t += (t.empty() ? "" : seats ? ", " : " and ") + Name(i);
        }
    return t;
}
int Count(unsigned seats) { return __popcnt(seats); }

Head MakeHead(Type t) { return { kMagic, g_version, uint8_t(t), uint8_t(g.seat), g.session }; }

// ---- The players of the shared race ----
// Their cars: the starter's is 0, then come the computer's, then the guests', in the order of their seats. A place is
// 0 for the starter, 1 for the first guest of the race and so on.
int Guests() { return std::max(Count(g.who) - 1, 0); }
int SeatOf(int place)
{
    if (place == 0)
        return g.starter;
    for (int i = 0; i < kSeats; i++)
        if ((g.who >> i & 1) && i != g.starter && --place == 0)
            return i;
    return -1;
}
// who drives in it: as agreed, less those the starter's copy had to leave out
unsigned On()
{
    const StatusMsg& t = g.p[g.starter].st;
    return g.raceRole == 2 && !g.direct && Alive(g.starter) && t.go == g.round ? g.on & (t.on | 1u << g.seat) : g.on;
}
// this player is driving in it now (its race has begun there, and it has not left)
bool Here(int seat)
{
    if (seat == g.seat)
        return true;
    if (seat < 0 || !(On() >> seat & 1) || !Alive(seat))
        return false;
    const StatusMsg& t = g.p[seat].st;
    return g.direct || (t.serial == g.mine.serial && t.ready && t.alone != g.mine.serial);
}
int Owner(int car) // whose copy runs it while its player is there
{
    const int first = g.mine.cars - Guests();
    return SeatOf(car < first ? 0 : car - first + 1);
}
int Acting() // whose copy runs the cars of those who are gone: the starter's, then the next one's
{
    for (int i = 0; i <= Guests(); i++)
        if (Here(SeatOf(i)))
            return SeatOf(i);
    return g.seat;
}
bool Solo() // nobody else drives in it now
{
    for (int i = 0; i < kSeats; i++)
        if (i != g.seat && Here(i))
            return false;
    return true;
}
// this player is in the same event (the one opened here, or the one joined)
bool InEvent(int seat)
{
    if (seat == g.seat)
        return true;
    if (seat < 0 || !Alive(seat))
        return false;
    const StatusMsg& t = g.p[seat].st;
    if (!g.mine.joined)
        return g.mine.invite && t.joined == g.mine.invite;
    return seat == g.starter ? t.invite == g.mine.joined : t.joined == g.mine.joined;
}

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

}
static void TellSettings();
static void Agreed();
static int Inviter();
static int Standing(uint32_t invite);
namespace
{
// (g.m held) the event that player has open is here whole
bool RowsCame(int seat)
{
    const Peer& p = g.p[seat];
    return !p.st.rows || (p.rows.size() == p.st.rows && p.rows[0].invite == p.st.invite && std::all_of(p.rows.begin(), p.rows.end(), [](const RowMsg& r) { return r.count != 0; }));
}

// (g.m held) what those in the race are to have in common
uint8_t Common(unsigned on)
{
    uint8_t a = uint8_t((g.mine.damage ? kFullDamage : 0) | g.mine.rygar);
    for (int i = 0; i < kSeats; i++)
        if (i != g.seat && (on >> i & 1))
        {
            if (g.p[i].st.carChanges != g.mine.carChanges)
                a |= kDiscCars;
            if (!g.p[i].st.damage)
                a &= uint8_t(~kFullDamage);
            a &= uint8_t(g.p[i].st.rygar | kDiscCars | kFullDamage);
        }
    return a;
}

// (g.m held) the other player as if never heard of
void Forget(int seat)
{
    Peer& p = g.p[seat];
    const std::string name = p.name;
    const bool way = p.way;
    const CoopLink state = p.state;
    const int64_t stateAt = p.stateAt, againAt = p.againAt;
    const sockaddr_in addr = p.addr;
    p = {};
    p.name = name, p.way = way, p.state = state, p.stateAt = stateAt, p.againAt = againAt, p.addr = addr;
    if (g.role == 2 && seat == 0)
        g.synced = false;
    for (size_t i = 0; i < g.out.size();)
        if (g.out[i].seat == seat)
            g.out.erase(g.out.begin() + ptrdiff_t(i));
        else
            i++;
}

// (g.m held) link: the seat it came from in a room, whose path knows; -1 an address
void Receive(const uint8_t* p, int n, int link, const sockaddr_in& from)
{
    Head h;
    if (n < int(sizeof h))
        return;
    memcpy(&h, p, sizeof h);
    if (h.magic != kMagic || h.seat >= kSeats || h.seat == g.seat)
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
    if (link >= 0 && Ticks() < g.deafUntil)
        return;
    if (link < 0)
    {
        const auto same = [&](const Peer& o) { return o.way && from.sin_addr.s_addr == o.addr.sin_addr.s_addr && from.sin_port == o.addr.sin_port; };
        for (int i = 0; i < kSeats && link < 0; i++)
            if (same(g.p[i]))
                link = i;
        if (g.role == 1 && link < 0 && h.type == kHello && !Alive(h.seat)) // the first to say hello has the seat until it goes quiet
        {
            link = h.seat;
            Forget(link);
            g.p[link].addr = from;
            g.p[link].way = true;
        }
        if (link < 0)
            return;
    }
    if (g.role == 1 && h.seat != link)
        return; // (a guest speaks for itself alone)
    Peer& o = g.p[h.seat];
    if (h.session != o.session)
    {
        Forget(h.seat);
        o.session = h.session;
        Log("co-op: the copy at seat %d is here", h.seat);
    }
    o.lastHeard = Ticks();
    g.received++;
    if (g.role == 1 && (h.type == kStatus || h.type == kMenu || h.type == kRow)) // passed on
        for (int i = 1; i < kSeats; i++)
            if (i != h.seat)
                SendTo(i, p, size_t(n));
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
        SendTo(link, &r, sizeof r);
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
        o.samples.push_back({ rtt, r.t1 - (r.t0 + rtt / 2) });
        if (o.samples.size() > 40)
            o.samples.pop_front();
        const auto best = std::min_element(o.samples.begin(), o.samples.end(), [](auto& a, auto& b) { return a.rtt < b.rtt; });
        o.rtt = best->rtt;
        if (g.role == 2)
            g.offset = best->offset, g.mine.rtt = o.rtt;
        if (o.samples.size() >= 8)
            g.synced = true;
        break;
    }
    case kStatus:
        if (n != int(sizeof(StatusMsg)))
            break;
        memcpy(&o.st, p, sizeof o.st);
        o.st.course[39] = o.st.race[39] = o.st.car[39] = o.st.name[23] = 0;
        for (char* c = o.st.name; *c; c++)
            if (*c < 32 || *c > 126)
                *c = '?';
        if (o.st.week < -1 || o.st.week >= 100)
            o.st.week = -1;
        o.name = o.st.name;
        o.have = true;
        if (g.role == 2 && h.seat == 0) // (who has left the session)
            for (int i = 1; i < kSeats; i++)
                if (g.p[i].session && i != g.seat && !(o.st.seats >> i & 1))
                    Log("co-op: %s left", Name(i).c_str()), Forget(i);
        break;
    case kMenu:
    {
        MenuMsg q;
        if (n != int(sizeof q))
            break;
        memcpy(&q, p, sizeof q);
        q.page[31] = 0;
        if (q.where > 2 || !(std::fabs(q.x) < 4.0f) || !(std::fabs(q.y) < 4.0f) || (o.menu.h.session == h.session && int32_t(q.count - o.menu.count) <= 0))
            break;
        o.menu = q;
        break;
    }
    case kRow:
    {
        RowMsg r{};
        const int fixed = int(offsetof(RowMsg, rival));
        if (n < fixed || n > int(sizeof r))
            break;
        memcpy(&r, p, size_t(n));
        if (!r.count || r.count > kRows || r.index >= r.count || r.pool > kPool || n != fixed + r.pool * 4)
            break;
        if (o.rows.size() != r.count || o.rows[0].invite != r.invite)
            o.rows.assign(r.count, RowMsg{}), o.rows[0].invite = r.invite;
        if (!o.rows[r.index].count)
            g.tell = true;
        o.rows[r.index] = r;
        o.rows[0].invite = r.invite;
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
        if (g.role == 1)
            SendRace(p, size_t(n), e.serial, h.seat);
        if (e.index == kGuest)
            o.own = e;
        else if (g.raceRole == 2 && h.seat == g.starter)
            g.field[e.index] = e;
        break;
    }
    case kCars:
    {
        CarsMsg c;
        const int fixed = int(offsetof(CarsMsg, car));
        if (n < fixed)
            break;
        memcpy(&c, p, size_t(std::min(n, int(sizeof c))));
        if (c.count < 0 || c.count > kMaxCars || n != fixed + c.count * int(sizeof(Car)))
            break;
        if (g.role == 1)
            SendRace(p, size_t(n), c.serial, h.seat);
        if (c.serial != g.mine.serial || !g.shared)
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
            if (const int owner = Owner(id); owner < 0 || h.seat != (Here(owner) ? owner : Acting()))
                continue; // (not theirs to tell of)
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
void State(CoopLink s)
{
    if (g.state != s)
        g.stateAt = Ticks();
    g.state = s;
}
void State(Peer& p, CoopLink s)
{
    if (p.state != s)
        p.stateAt = Ticks();
    p.state = s;
}
void Leave(const char* error = "")
{
    RoomLeave();
    PathClose();
    for (int i = 0; i < kSeats; i++)
        Forget(i), g.p[i] = {};
    g.out.clear();
    g.room = false;
    g.role = g.seat = 0;
    g.code.clear();
    g.mine.invite = g.mine.joined = g.mine.seats = 0;
    memset(g.mine.declined, 0, sizeof g.mine.declined);
    g.error = error;
    State(CoopLink::Off);
}
const char* Refused(int status, bool host)
{
    switch (status)
    {
    case 404: return "There is no session with that code";
    case 409: return "That session is full";
    case 412: return "Your friend has a different version of ReGPU";
    case 429: return "Too many tries: wait a minute";
    default: return host ? "No code to be had: the co-op service does not answer" : "The co-op service does not answer";
    }
}

const char* const kNoWay = "No direct connection could be made: one of your routers blocks it";
const char* const kNoHost = "The host's game does not answer: ask your friend for a new code";

// (g.m held) a guest whose host the service has not named yet
bool HostAway() { return g.role == 2 && g.room && g.state == CoopLink::Searching && g.p[0].state == CoopLink::Off; }

// (g.m held) the host: that seat is free again
void Gone(int seat, const char* why)
{
    Log("co-op: %s %s", Name(seat).c_str(), why);
    PathDrop(seat);
    g.p[seat].way = false;
    State(g.p[seat], CoopLink::Off);
    Forget(seat);
    g.mine.seats &= uint8_t(~(1u << seat));
    g.tell = true;
}

// (g.m held) each turn of the link's thread: what the room says, and what it is told
void RoomWork()
{
    const int64_t now = Ticks();
    std::string line;
    while (g.room && RoomHear(line))
    {
        const size_t at = line.find(' ');
        const std::string what = line.substr(0, at), rest = at == std::string::npos ? "" : line.substr(at + 1);
        const int seat = atoi(rest.c_str());
        const std::string more = rest.substr(std::min(rest.size(), rest.find(' ') == std::string::npos ? rest.size() : rest.find(' ') + 1));
        if (what == "room") // CODE - host|join STUN SEAT
        {
            g.code = rest.substr(0, 6);
            if (g.state == CoopLink::Calling)
            {
                const size_t last = rest.rfind(' '), before = rest.rfind(' ', last - 1);
                g.seat = std::clamp(atoi(rest.c_str() + last + 1), 0, kSeats - 1);
                PathOpen(rest.substr(before + 1, last - before - 1));
                Log("co-op: in session %s as the %s, seat %d", g.code.c_str(), g.role == 1 ? "host" : "guest", g.seat);
                State(g.role == 1 ? CoopLink::Waiting : CoopLink::Searching);
                if (g.role == 2 && GetSettings().coopName.empty() && !getenv("GT4_COOP_NAME"))
                    sprintf_s(g.mine.name, sizeof g.mine.name, "Player %d", g.seat + 1);
                if (g.role == 1 && !g.codeFile.empty())
                    if (HANDLE f = CreateFileA(g.codeFile.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); f != INVALID_HANDLE_VALUE)
                    {
                        DWORD put;
                        WriteFile(f, g.code.data(), DWORD(g.code.size()), &put, nullptr);
                        CloseHandle(f);
                    }
            }
        }
        else if (what == "error")
        {
            const int status = atoi(rest.c_str());
            Log("co-op: no session (%d)", status);
            Leave(Refused(status, g.role == 1));
        }
        else if (what == "away")
            Log("co-op: the code service is gone for now");
        else if (what == "gone" || (what == "left" && g.role == 2))
        {
            if (what == "gone" && Others())
                continue; // (the link lives on without its room)
            if (g.role == 2 && g.p[0].name.empty() && g.p[0].state == CoopLink::Searching && now - g.stateAt > 30 * 3000)
            {
                Log("co-op: no direct connection");
                PathWhy(0);
                return Leave(kNoWay); // (the host gave up a moment earlier)
            }
            Log("co-op: %s", what == "left" ? "the host ended the session" : "the session is gone");
            for (int i = 0; i < kSeats; i++)
                g.p[i].way = false, g.p[i].session = 0;
            RoomLeave();
            // the host's last packets, still on their way, would have it back until they are missed. In a race only those are
            // passed over: a host who is cut off from the service alone goes on sending, and the race with them
            if (g.shared)
                g.deafUntil = now + 500 * 3;
            else
                PathClose();
            State(CoopLink::Ended);
        }
        else if (seat < 0 || seat >= kSeats || seat == g.seat)
            continue;
        else if (what == "go")
        {
            Log("co-op: both are in the session (seats %d and %d)", g.seat, seat);
            Peer& p = g.p[seat];
            p.way = false;
            Forget(seat);
            PathGo(seat, g.role == 1, more);
            if (p.state != CoopLink::Searching) // (a try again does not start its time anew)
                State(p, CoopLink::Searching), p.againAt = now;
            g.mine.seats |= uint8_t(1u << seat);
        }
        else if (what == "left")
            Gone(seat, "left the session");
        else if (what == "addr")
            PathHear(seat, more);
    }
    if (!g.room)
        return;
    while (PathSays(line))
        RoomSay(line);
    // in the session, but its host's game is not: the service says go once both are. Asked for again, for a host who comes back
    if (HostAway())
    {
        if (now - g.stateAt > 60 * 3000)
        {
            Log("co-op: the host's game is not in the session");
            return Leave(kNoHost);
        }
        if (now - g.askedAt > 5 * 3000)
            g.askedAt = now, RoomSay("again 0");
    }
    bool searching = false, linked = false;
    for (int i = 0; i < kSeats; i++)
    {
        Peer& p = g.p[i];
        if (p.state == CoopLink::Off)
            continue;
        if (PathReady(i))
            p.way = true;
        if (p.state == CoopLink::Searching && Alive(i))
        {
            Log("co-op: playing with %s (seat %d)", p.st.name, i);
            State(p, CoopLink::Linked);
            p.againAt = now;
            for (int k = 1; g.role == 1 && k < kSeats; k++) // one whose game stopped, back at another seat
                if (k != i && g.p[k].state != CoopLink::Off && !Alive(k) && g.p[k].name == p.name)
                    RoomSay("drop " + std::to_string(k)), Gone(k, "came back at another seat");
        }
        else if (p.state == CoopLink::Linked && !Alive(i))
        {
            Log("co-op: the link to %s is lost", Name(i).c_str());
            State(p, CoopLink::Searching);
            p.againAt = 0;
        }
        // never linked in a minute: their routers don't let it through
        if (p.state == CoopLink::Searching && p.name.empty() && now - p.stateAt > 60 * 3000)
        {
            Log("co-op: no direct connection");
            PathWhy(i);
            if (g.role == 2)
                return Leave(kNoWay);
            RoomSay("drop " + std::to_string(i));
            Gone(i, "could not be reached");
            g.result = "A Friend Could Not Connect: One of Your Routers Blocks It", g.resultAt = now;
            continue;
        }
        // a lost link, or none found after fifteen seconds: from the start
        if (p.state == CoopLink::Searching && (p.againAt == 0 || (now - p.stateAt > 15 * 3000 && now - p.againAt > 15 * 3000)))
        {
            p.againAt = now;
            if (!p.name.empty() || now - p.stateAt > 15 * 3000)
                RoomSay("again " + std::to_string(i));
        }
        searching |= p.state == CoopLink::Searching, linked |= p.state == CoopLink::Linked;
    }
    if (g.state == CoopLink::Waiting || g.state == CoopLink::Searching || g.state == CoopLink::Linked)
        State(linked ? CoopLink::Linked : searching || g.role == 2 ? CoopLink::Searching : CoopLink::Waiting);
}

// (g.m held) each turn: Discord's status shows the session as a party, with a Join button that hands a friend's
// game the code (src/host/discord.cpp). The secret says the co-op version too: another version can't join.
void Begin(bool host, const std::string& code);
void PartyWork()
{
    static std::string shown;
    const bool open = g.room && g.code.size() == 6 && g.state != CoopLink::Off && g.state != CoopLink::Ended &&
                      g.state != CoopLink::Calling;
    int size = open ? 1 : 0;
    for (int i = 0; open && i < kSeats; i++)
        size += Alive(i); // (Friends()'s)
    const std::string key = open ? g.code + "/" + std::to_string(size) : "";
    if (key == shown)
        return;
    shown = key;
    PresenceParty(open ? "gt4coop-" + g.code : "", size, kSeats, open ? std::string(kCoopVersion) + ":" + g.code : "");
}

// Join pressed in Discord (on a friend's status, or Discord started this game for it): the session by its code, as
// typed in the lobby. Only from outside a session: a player in one leaves it first.
void DiscordJoins()
{
    const std::string want = std::string(kCoopVersion) + ":";
    for (;; Sleep(250))
    {
        std::string secret;
        if (!PresenceTakeJoin(secret))
            continue;
        if (secret.rfind(want, 0) != 0 || secret.size() != want.size() + 6)
        {
            Log("co-op: Discord's Join is for another version of co-op (%s): both players need the same build", secret.c_str());
            continue;
        }
        const std::string code = secret.substr(want.size());
        std::lock_guard lock(g.m);
        if (g.state != CoopLink::Off)
        {
            if (g.code != code)
                Log("co-op: Discord's Join ignored: already in a session (leave it first)");
            continue;
        }
        Log("co-op: joining session %s from Discord", code.c_str());
        Begin(false, code);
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
    g.mine.seats = 1;
    g.mine.grid = uint8_t(std::min(gt4_grid_chosen(), kMaxCars));
    g.invites = g.rng() % 100000; // (an event is never taken for an older one)
    if (const char* test = getenv("GT4_COOP_NAME"); test && *test)
        strncpy_s(g.mine.name, test, _TRUNCATE);
    State(CoopLink::Calling);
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
            any = select(int(s) + 1, &set, nullptr, nullptr, &tv) > 0; // (Windows ignores the first number; elsewhere it must be past the socket)
        }
        std::lock_guard lock(g.m);
        if (g.running) // (by codes)
        {
            RoomWork();
            PartyWork();
            if (!g.room)
                continue;
            uint8_t buf[2048];
            int seat = 0;
            for (int n; (n = PathReceive(seat, buf, sizeof buf)) > 0;)
                Receive(buf, n, seat, {});
        }
        for (int k = 0; !g.room && any && k < 64; k++)
        {
            uint8_t buf[2048];
            sockaddr_in from{};
            int len = sizeof from;
            const int n = recvfrom(g.s, reinterpret_cast<char*>(buf), sizeof buf, 0, reinterpret_cast<sockaddr*>(&from), &len);
            if (n < 0)
                break; // (nothing left, or the far end is not up yet: WSAECONNRESET)
            Receive(buf, n, -1, from);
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
            statusAt = now + (Others() < 2 || (g.shared && !g.begun) ? 300 : 750); // (more often while a race is being set up)
            StatusMsg s = g.mine;
            s.h = MakeHead(kStatus);
            s.have = 0;
            for (int i = 0; i < kSeats; i++) // (one open event at a time is asked about)
                if (Alive(i) && g.p[i].st.invite && RowsCame(i) && (!s.have || g.p[i].st.invite == g.mine.joined))
                    s.have = g.p[i].st.invite;
            Send(&s, sizeof s);
        }
        if (g.mine.invite && !g.rows.empty() && now - g.rowsAt >= 600)
        {
            g.rowsAt = now;
            bool all = true;
            for (int i = 0; i < kSeats; i++)
                all &= !Alive(i) || g.p[i].st.have == g.mine.invite;
            for (RowMsg& r : g.rows)
                if (!all)
                    r.h = MakeHead(kRow), r.invite = g.mine.invite, Send(&r, offsetof(RowMsg, rival) + r.pool * 4u);
        }
        if (!g.entries.empty() && now - g.entriesAt >= (g.entries.size() > 7 ? 600 : 300))
        {
            g.entriesAt = now;
            for (EntryMsg& e : g.entries)
                e.h = MakeHead(kEntry), SendRace(&e, sizeof e, e.serial, g.seat);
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
            SendNow(g.out[i].seat, g.out[i].data.data(), g.out[i].data.size());
            g.out.erase(g.out.begin() + ptrdiff_t(i));
        }
        if (g.log && now >= logAt)
        {
            static uint64_t bytes = 0;
            logAt = now + 5 * 3000;
            const int f = std::max(First(), 0);
            Log("co-op: %d others, round trip %.1f ms, clocks %.1f ms apart, sent %u (%u dropped on purpose), received %u, bad %u, sending %.0f KB/s", Others(), g.p[f].rtt / 3.0,
                g.offset / 3.0, g.sent, g.dropped, g.received, g.bad, double(g.sentBytes - bytes) / 5120.0);
            bytes = g.sentBytes;
        }
    }
}

void Start()
{
    if (!GetSettings().coop)
        return;
    PresenceAllowJoin();
    std::thread(DiscordJoins).detach();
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
        const char* seat = getenv("GT4_COOP_SEAT");
        g.seat = seat ? std::clamp(atoi(seat), 1, kSeats - 1) : 1;
        g.p[0].addr = addr;
        g.p[0].way = true;
        g.role = 2;
    }
    g.mine.seats = 0xFF; // (nobody is told to have left: they go quiet)
    if (const char* version = getenv("GT4_COOP_VERSION"))
        g_version = uint16_t(atoi(version));
    g.mine.grid = uint8_t(std::min(gt4_grid_chosen(), kMaxCars));
    g.invites = g.rng() % 100000;
    g.session = g.rng() | 1u;
    const char* name = getenv("GT4_COOP_NAME");
    if (name && *name)
        strncpy_s(g.mine.name, name, _TRUNCATE);
    else
        sprintf_s(g.mine.name, sizeof g.mine.name, "Player %d", g.seat + 1);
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

int Now() { return int32_t(Ticks()) + (g.role == 2 ? g.offset.load() : 0); } // the host's clock

}

extern "C" int GT4_GAME_ABI gt4_coop_role(void) { return Role(); } // 0 off, 1 the session's host, 2 a guest
extern "C" int GT4_GAME_ABI gt4_coop_now(void) { return Now(); }
extern "C" int GT4_GAME_ABI gt4_coop_alive(void)
{
    std::lock_guard lock(g.m);
    return Role() && Others() > 0;
}

// The direct race (src/hal/game.cpp): tells the other copies this one's car (and the host's race), waits until all are
// there (GT4_COOP_PLAYERS, two) and hands the guests the host's race. field: 0 course, 2 race.
extern "C" int GT4_GAME_ABI gt4_coop_setup(const char* course, const char* car, const char* race)
{
    if (!Role())
        return 0;
    TellSettings();
    {
        std::lock_guard lock(g.m);
        strncpy_s(g.mine.course, course, _TRUNCATE);
        strncpy_s(g.mine.car, car, _TRUNCATE);
        strncpy_s(g.mine.race, race, _TRUNCATE);
    }
    const char* players = getenv("GT4_COOP_PLAYERS");
    const int all = players ? std::clamp(atoi(players), 2, kSeats) : 2;
    for (int i = 0; i < 6000; i++, Sleep(10))
    {
        std::lock_guard lock(g.m);
        unsigned here = 1u << g.seat;
        for (int k = 0; k < kSeats; k++)
            if (Alive(k) && g.p[k].st.car[0])
                here |= 1u << k;
        if (g.synced && Count(here) >= all && (here & 1))
        {
            Log("co-op: connected with %s, round trip %.1f ms", Names(here & ~(1u << g.seat)).c_str(), g.p[std::max(First(), 0)].rtt / 3.0);
            g.shared = g.direct = true, g.raceRole = g.role, g.starter = 0;
            g.who = g.on = uint8_t(here);
            g.agreed = Common(here);
            Agreed();
            return 1;
        }
    }
    Log("co-op: not everybody came, racing alone");
    return 0;
}
// room for a text the game is handed: where its 4-byte pointers reach, in the 64-bit build
static char* GameText(size_t n)
{
#if defined(_M_X64)
    return static_cast<char*>(hal::LowAlloc(n));
#else
    return new char[n];
#endif
}
extern "C" const char* GT4_GAME_ABI gt4_coop_theirs(int field)
{
    static char (*const s)[40] = reinterpret_cast<char (*)[40]>(GameText(3 * 40));
    std::lock_guard lock(g.m);
    memcpy(s[field], field == 0 ? g.p[0].st.course : g.p[0].st.race, 40);
    return s[field];
}

// ---- Who is in the shared race (the starter's numbering of its cars; see SeatOf) ----
extern "C" int GT4_GAME_ABI gt4_coop_guests(void) { return Guests(); }
extern "C" int GT4_GAME_ABI gt4_coop_own_id(int cars) // this player's car
{
    std::lock_guard lock(g.m);
    for (int i = 1; i <= Guests(); i++)
        if (SeatOf(i) == g.seat)
            return std::max(cars - Guests() + i - 1, 0);
    return 0;
}
extern "C" const char* GT4_GAME_ABI gt4_coop_car_code(int id, int cars) // the direct race's: a player's car
{
    static char* const s = GameText(40);
    std::lock_guard lock(g.m);
    const int seat = SeatOf(id == 0 ? 0 : id - (cars - Guests()) + 1);
    memcpy(s, seat < 0 || seat == g.seat ? g.mine.car : g.p[seat].st.car, 40);
    return s;
}
// for each car: 1 this copy runs it, 2 its player drives it; returns 1 when no other player drives. start: as the race
// begins, before the others have told of themselves
extern "C" int GT4_GAME_ABI gt4_coop_who_runs(uint8_t* flags, int cars, int start)
{
    std::lock_guard lock(g.m);
    const int first = cars - Guests();
    for (int id = 0; id < cars; id++)
    {
        const int owner = SeatOf(id < first ? 0 : id - first + 1);
        const bool here = owner >= 0 && (start ? owner == g.seat || (g.on >> owner & 1) : Here(owner));
        const int runs = here ? owner : start ? g.starter : Acting();
        flags[id] = uint8_t((runs == g.seat ? 1 : 0) | (here && (id == 0 || id >= first) ? 2 : 0));
    }
    return !start && Solo();
}
extern "C" int GT4_GAME_ABI gt4_coop_player_in(int id) // the player of that car is still in the event (a championship's later rounds)
{
    std::lock_guard lock(g.m);
    return InEvent(Owner(id));
}

// A race was set up (DynamicsConductor__initialize): the cars' old states go.
extern "C" void GT4_GAME_ABI gt4_coop_race_begin(int cars)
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
// other copies then go on without it.
extern "C" void GT4_GAME_ABI gt4_coop_pause(int paused)
{
    std::lock_guard lock(g.m);
    g.pauseTold = g.raceAt = Ticks();
    if ((g.mine.paused != 0) == (paused != 0))
        return;
    Log("co-op: %s", paused ? "paused" : "running again");
    g.mine.paused = paused != 0;
    g.tell = true;
}

// Before every race step: nonzero holds it (another copy is loading, or its player has paused). The starter (or the
// first of the rest, should it be gone) names the start time once all are ready, half a second ahead, so that all first
// steps fall together.
extern "C" int GT4_GAME_ABI gt4_coop_hold(void)
{
    std::lock_guard lock(g.m);
    static uint32_t started = 0;
    static int64_t waitFrom = 0;
    if (!g.shared)
        return 0;
    if (g.mine.serial == started)
    {
        for (int i = 0; i < kSeats; i++)
            if (i != g.seat && Here(i) && g.p[i].st.serial == g.mine.serial && g.p[i].st.paused)
                return 1;
        return 0;
    }
    const int64_t now = Ticks();
    if (!g.mine.ready)
        waitFrom = now, g.tell = true;
    g.mine.ready = 1;
    int lead = -1, rtt = 0, others = 0;
    bool all = true;
    for (int i = 0; i <= Guests(); i++)
    {
        const int s = SeatOf(i);
        if (s != g.seat)
        {
            const StatusMsg& t = g.p[s].st;
            const bool ready = t.serial == g.mine.serial && t.ready;
            if (!(On() >> s & 1) || t.alone == g.mine.serial || (!Alive(s) && now - waitFrom > kLost) || (!ready && now - waitFrom > 60 * 3000))
                continue; // (nobody waits for that one)
            all &= ready;
            others++;
            rtt = std::max(rtt, g.role == 1 ? g.p[s].rtt : g.p[0].rtt + (s ? t.rtt : 0));
        }
        if (lead < 0)
            lead = s;
    }
    if (!others)
    {
        Log("co-op: nobody else came to the start");
        started = g.mine.serial;
        g.begun = true;
        g.entries.clear();
        return 0;
    }
    if (lead == g.seat && g.mine.startSerial != g.mine.serial && all)
    {
        g.mine.startSerial = g.mine.serial;
        g.mine.startAt = Now() + 1500 + rtt;
        g.tell = true;
    }
    const StatusMsg& from = lead == g.seat ? g.mine : g.p[lead].st;
    if (from.startSerial != g.mine.serial || from.startAt - Now() > 0)
        return 1;
    Log("co-op: race %u starts with %d others (%.1f ms after the agreed time)", g.mine.serial, others, (Now() - from.startAt) / 3.0);
    started = g.mine.serial;
    g.begun = true;
    g.entries.clear();
    return 0;
}

extern "C" void GT4_GAME_ABI gt4_coop_send(const void* cars, int count)
{
    std::lock_guard lock(g.m);
    CarsMsg c;
    c.h = MakeHead(kCars);
    c.serial = g.mine.serial;
    c.count = std::clamp(count, 0, kMaxCars);
    memcpy(c.car, cars, sizeof(Car) * size_t(c.count));
    SendRace(&c, offsetof(CarsMsg, car) + sizeof(Car) * size_t(c.count), c.serial, g.seat);
}

// The newest state of car id (the starter's numbering): 1 when it has not been taken yet.
extern "C" int GT4_GAME_ABI gt4_coop_take(int id, void* out)
{
    std::lock_guard lock(g.m);
    if (id < 0 || id >= kMaxCars || !g.fresh[id])
        return 0;
    g.fresh[id] = false;
    memcpy(out, &g.cars[id], sizeof(Car));
    return 1;
}

// GT4_COOP_TUNE=stiffness,damping (coop.c's followed cars; the defaults are there)
extern "C" int GT4_GAME_ABI gt4_coop_tune(float* stiffness, float* damping)
{
    const char* e = getenv("GT4_COOP_TUNE");
    return e ? sscanf_s(e, "%f,%f", stiffness, damping) : 0;
}

// GT4_COOP_SLOW=ms[,spike,every] (test runs): every frame of a shared race takes ms longer, every n-th one spike ms more
extern "C" void GT4_GAME_ABI gt4_coop_test_slow(void)
{
    static int ms = 0, spike = 0, every = 0, frame = 0;
    static const int set = getenv("GT4_COOP_SLOW") ? sscanf_s(getenv("GT4_COOP_SLOW"), "%d,%d,%d", &ms, &spike, &every) : 0;
    if (set > 0)
        Sleep(DWORD(ms + (every > 0 && ++frame % every == 0 ? spike : 0)));
}

extern "C" void GT4_GAME_ABI gt4_coop_note(int frame, int cars, float mean, float worst, float age)
{
    if (g.log)
        Log("co-op: step %d, %d cars followed: %.2f m off on average, %.2f m at worst; states %.0f ms old", frame, cars, mean, worst, age);
}

// ---- An event ----
// A player who opens an event of GT Mode (its own page, with Start) invites the others, who may join from the menus:
// their copies then open the same event with their own cars. Start waits for everybody's who joined, and for the answers
// of those asked; the starter may go without them. That is a round: all build the event's course again with a car more
// for each who joined, the starter's field and places for all. The page comes back after the race and the next Start is
// the next round.
extern "C" int GT4_GAME_ABI gt4_coop_shared(void) { return g.shared; }
extern "C" int GT4_GAME_ABI gt4_coop_who(void) { return g.shared ? g.who : 0; } // ... and whose cars are in it, a bit each
extern "C" int GT4_GAME_ABI gt4_coop_grid_limit(void) // the most cars, players' aside, that all in it have room for
{
    std::lock_guard lock(g.m);
    int n = g.mine.grid;
    for (int i = 0; i < kSeats; i++)
        if (i != g.seat && (g.on >> i & 1) && g.p[i].st.grid >= 6)
            n = std::min<int>(n, g.p[i].st.grid);
    return std::max(n, 6);
}
extern "C" int GT4_GAME_ABI gt4_coop_direct(void) { return g.shared && g.direct; }
extern "C" int GT4_GAME_ABI gt4_coop_race_role(void) { return g.shared ? g.raceRole : 0; }

// (g.m held) the seat of the player whose event that is, while it is open; -1
static int Standing(uint32_t invite)
{
    const int seat = int(invite & 7);
    return invite && seat < kSeats && Alive(seat) && g.p[seat].st.invite == invite ? seat : -1;
}
static void Invite()
{
    for (RowMsg& r : g.rows)
        r.count = uint8_t(g.rows.size());
    g.mine.rows = uint8_t(g.rows.size());
    g.rowsAt = 0;
    g.mine.invite = ++g.invites * 8 + uint32_t(g.seat);
    g.mine.want = g.mine.go = g.round = 0;
    g.mine.closed = g.mine.who = g.mine.on = 0;
    g.raceRole = 1, g.starter = g.seat;
    g.tell = true;
}

// The event's page is about to show (again): label its race, course the track picked for it, cars its field
extern "C" void GT4_GAME_ABI gt4_coop_event_page(const char* label, const char* course, int cars)
{
    if (!Role())
        return;
    std::lock_guard lock(g.m);
    g.waiting = g.alone = g.leave = false;
    const int from = Standing(g.accepted);
    if (!g.open && from >= 0 && !strcmp(g.p[from].st.race, label) && !strcmp(g.p[from].st.course, course))
    {
        g.starter = from;
        g.mine.joined = g.accepted;
        g.mine.want = g.mine.go = g.round = 0;
        g.raceRole = 2;
        Log("co-op: in %s's event %s%s%s", Name(from).c_str(), label, *course ? " on " : "", course);
    }
    else if (!g.mine.joined && !g.mine.invite && cars > 2) // (one against one has no room for a third)
    {
        strncpy_s(g.mine.race, label, _TRUNCATE);
        strncpy_s(g.mine.course, course, _TRUNCATE);
        Invite();
        Log("co-op: event %s%s%s open, the others are asked", label, *course ? " on " : "", course);
    }
    if (!g.mine.joined)
        g.joinedRows.clear();
    g.open = true;
    g.accepted = 0;
    g.tell = true;
}
// What the event's own field is made of (before its page shows), and the joined event's: 0 none is joined
extern "C" void GT4_GAME_ABI gt4_coop_event_field_put(int seed, int rivals, int i, const char* car, int colour)
{
    std::lock_guard lock(g.m);
    g.mine.seed = seed;
    g.mine.rivals = uint8_t(rivals);
    if (i < 0 || i >= 5)
        return;
    strncpy_s(g.mine.rival[i].car, car, _TRUNCATE);
    g.mine.rival[i].colour = colour;
}
extern "C" int GT4_GAME_ABI gt4_coop_event_field_get(int* seed, int* rivals, int i, char* car, int n, int* colour)
{
    std::lock_guard lock(g.m);
    const int from = Standing(g.mine.joined);
    if (from < 0)
        return 0;
    const StatusMsg& t = g.p[from].st;
    *seed = t.seed;
    *rivals = std::min<int>(t.rivals, 5);
    if (i >= 0 && i < 5)
    {
        strncpy_s(car, size_t(n), std::string(t.rival[i].car, strnlen(t.rival[i].car, 39)).c_str(), _TRUNCATE);
        *colour = t.rival[i].colour;
    }
    return 1;
}
static int Inviter();
// The invitation: its race's label and the track picked for it, then that event's name in the player's own language
extern "C" int GT4_GAME_ABI gt4_coop_invited(char* race, char* course, int n)
{
    std::lock_guard lock(g.m);
    const int from = Inviter();
    if (from < 0)
        return 0;
    strncpy_s(race, size_t(n), g.p[from].st.race, _TRUNCATE);
    strncpy_s(course, size_t(n), g.p[from].st.course, _TRUNCATE);
    return 1;
}
extern "C" void GT4_GAME_ABI gt4_coop_event_name(const char* race, const char* name)
{
    std::lock_guard lock(g.m);
    g.eventRace = race;
    g.eventName = name;
}
extern "C" void GT4_GAME_ABI gt4_coop_event_close(void)
{
    if (!Role())
        return;
    std::lock_guard lock(g.m);
    if (g.mine.joined)
        g.mine.declined[g.starter] = g.mine.joined; // (leaving is a "not now": the starter need not wait)
    g.open = g.waiting = g.shared = g.begun = false;
    g.joinedRows.clear(), g.rows.clear();
    g.mine.rows = 0;
    g.mine.invite = g.mine.joined = g.mine.want = g.mine.go = 0;
    g.mine.closed = g.mine.who = g.mine.on = g.who = g.on = 0;
    g.mine.ready = 0;
    g.entries.clear();
    g.tell = true;
}
extern "C" int GT4_GAME_ABI gt4_coop_event_open(void) { return g.open; }
extern "C" int GT4_GAME_ABI gt4_coop_guest(void) // in (or on the way into) another's event
{
    std::lock_guard lock(g.m);
    return g.accepted || g.mine.joined;
}
// in the event by invitation, which stands in for its licence (to the end, when the starter leaves a championship)
extern "C" int GT4_GAME_ABI gt4_coop_invitee(void)
{
    std::lock_guard lock(g.m);
    return g.accepted || g.mine.joined || (g.open && g.raceRole == 2);
}
extern "C" void GT4_GAME_ABI gt4_coop_series_goes(int on)
{
    std::lock_guard lock(g.m);
    g.series = on != 0;
    g.mine.closed = on && g.raceRole == 1; // (nobody can come in later)
    g.tell = true;
}
// (g.m held) the event joined is there no more, or goes on without this player
static bool Lost()
{
    const int from = Standing(g.mine.joined);
    return from < 0 || (g.p[from].st.closed && !(g.p[from].st.who >> g.seat & 1));
}
extern "C" int GT4_GAME_ABI gt4_coop_event_gone(void)
{
    std::lock_guard lock(g.m);
    return g.open && g.mine.joined && !g.series && Lost();
}

// (g.m held) the event opened here: who has joined, who of them pressed Start, and who has yet to answer
struct Crowd
{
    unsigned joined = 0, ready = 0, asked = 0;
    unsigned Late() const { return (joined & ~ready) | asked; }
};
static Crowd Gathered()
{
    Crowd c;
    for (int i = 0; i < kSeats && g.mine.invite; i++)
    {
        if (!Alive(i))
            continue;
        const StatusMsg& t = g.p[i].st;
        if (t.joined == g.mine.invite && (!g.mine.closed || (g.who >> i & 1)))
            c.joined |= 1u << i, c.ready |= unsigned(t.want > g.round) << i;
        else if (!g.mine.closed && t.joined != g.mine.invite && t.declined[g.seat] != g.mine.invite && !t.busy)
            c.asked |= 1u << i;
    }
    return c;
}

// (g.m held) a guest's view of the starter's wait, as Gathered works it out there: whom it waits for once its Start is
// pressed (its round then is its last agreed one, go), 0 before that
static unsigned StarterWaits()
{
    const StatusMsg& s = g.p[g.starter].st;
    if (!Alive(g.starter) || !s.invite || s.invite != g.mine.joined || s.want <= s.go)
        return 0;
    unsigned late = 0;
    for (int i = 0; i < kSeats; i++)
    {
        const StatusMsg& t = g.p[i].st;
        if (i == g.seat || i == g.starter || !Alive(i))
            continue;
        if (t.joined == s.invite && (!s.closed || (s.who >> i & 1)))
            late |= unsigned(t.want <= s.go) << i;
        else if (!s.closed && t.joined != s.invite && t.declined[g.starter] != s.invite && !t.busy)
            late |= 1u << i;
    }
    return late;
}

// (g.m held) the shared race's common ground is known: what of this player's Z-tune is not used in it
static void Agreed()
{
    Log("co-op: %s cars, damage %s", g.agreed & kDiscCars ? "GT4's own" : "everybody's", g.agreed & kFullDamage ? "acts on driving" : "is only seen");
    if (g.agreed & kDiscCars)
        g.result = "Your Car Settings Differ: Everyone Races With GT4's Own Cars", g.resultAt = Ticks();
}
// Rygar Edition's rules in a shared race: the starter's, where they are on for everybody (src/hal/rygar/rygar.cpp). Its
// qualifying, cups' starts and disqualification are for a player alone: they would part the players' races.
bool CoopRygarRules(int& penalty, bool& fresh)
{
    std::lock_guard lock(g.m);
    penalty = g.agreed & kPenalties ? g.penalty : 0;
    fresh = (g.agreed & kNoWear) != 0;
    return g.shared;
}
bool CoopCompany() // there are others in the session
{
    std::lock_guard lock(g.m);
    for (int i = 0; i < kSeats; i++)
        if (g.role && i != g.seat && Alive(i))
            return true;
    return false;
}
// runtime/rygar_weather.c: the weather of the event entered here; and a shared race's (0: the race is not shared)
extern "C" void GT4_GAME_ABI gt4_coop_weather_is(const RygarWeatherSeed* s)
{
    std::lock_guard lock(g.m);
    g.here = *s;
    g.mine.ahead = *s;
    g.tell = true;
}
// ... of a friend's event, for its page here: theirs, not one of this game's own (0: it is no friend's)
extern "C" int GT4_GAME_ABI gt4_coop_weather_ahead(RygarWeatherSeed* to)
{
    std::lock_guard lock(g.m);
    const int from = Standing(g.mine.joined ? g.mine.joined : g.accepted);
    if (from < 0)
        return 0;
    *to = g.mine.rygar & g.p[from].st.rygar & kWeather ? g.p[from].st.ahead : RygarWeatherSeed{};
    return 1;
}
extern "C" int GT4_GAME_ABI gt4_coop_weather(RygarWeatherSeed* to)
{
    std::lock_guard lock(g.m);
    if (!g.shared)
        return 0;
    *to = g.agreed & kWeather ? g.sky : RygarWeatherSeed{};
    Log("co-op: weather %s", to->category == RW_NONE ? "none" : "the starter's");
    return 1;
}
extern "C" int GT4_GAME_ABI gt4_coop_disc_cars(void) { return g.shared && (g.agreed & kDiscCars); } // func_0034DB30.cpp
extern "C" int GT4_GAME_ABI gt4_coop_full_damage(void) { return !g.shared || (g.agreed & kFullDamage); } // runtime/damage.c

// The event's races as this game has them, before its page opens (runtime/coop_menu.c): i from 0, pool as the RACES file
extern "C" void GT4_GAME_ABI gt4_coop_event_row(int i, unsigned key, const void* row, const unsigned* pool)
{
    std::lock_guard lock(g.m);
    if (g.mine.invite || g.mine.joined || i < 0 || i >= kRows)
        return;
    if (i == 0)
        g.rows.clear();
    RowMsg r{};
    r.index = uint8_t(i), r.key = key;
    memcpy(r.row, row, kRowBytes);
    for (unsigned k = 0; pool && k < pool[0] && k < kPool; k++)
        r.rival[r.pool++] = pool[2 + k * 4];
    g.rows.push_back(r);
}
// An invitation this game cannot take, whatever the car: the friend need not wait for an answer
extern "C" void GT4_GAME_ABI gt4_coop_cannot(const char* why)
{
    std::lock_guard lock(g.m);
    const int from = Inviter();
    if (from < 0)
        return;
    const StatusMsg& t = g.p[from].st;
    Log("co-op: %s's event %s cannot be raced here: %s", Name(from).c_str(), t.race, why);
    g.result = "You Cannot Join " + Name(from) + ": " + (t.ztune && !g.mine.ztune ? "This Event Needs Z-tune" : why);
    g.resultAt = Ticks();
    g.mine.declined[from] = t.invite;
    g.tell = true;
}
static bool g_asking = false; // the invitation is being looked at, not joined yet
extern "C" void GT4_GAME_ABI gt4_coop_weigh(int on) { g_asking = on != 0; }
static const RowMsg* RowOf(uint32_t key) // (g.m held)
{
    const std::vector<RowMsg>* rows = &g.joinedRows;
    if (g_asking)
    {
        int from = Standing(g.accepted);
        if (from < 0)
            from = Inviter();
        if (from < 0)
            return nullptr;
        rows = &g.p[from].rows;
        if (rows->empty() || (*rows)[0].invite != g.p[from].st.invite)
            return nullptr;
    }
    for (const RowMsg& r : *rows)
        if (r.count && r.key == key)
            return &r;
    return nullptr;
}
// what the others need to know of this copy's settings; they are the same until the game closes
// (from the game's own calls, not from Start: making the tables' changes asks for the grid, which asks whether co-op is on)
static void TellSettings()
{
    static bool told = false;
    if (told)
        return;
    told = true;
    const char* e = getenv("GT4_DAMAGE");
    const uint32_t cars = hal::VspecCarChanges();
    const auto has = [](const char* key, uint8_t bit) { return hal::ModuleFeatureOn(hal::rygar::kId, key) ? bit : uint8_t(0); };
    const uint8_t rygar = uint8_t((hal::rygar::WeatherPossible() ? has("weather", kWeather) : 0) | has("penalties", kPenalties) | has("beginner_wear", kNoWear));
    const int penalty = int(hal::ModuleOptionValue(hal::rygar::kId, "penalty_s"));
    const bool on = hal::VspecOn(), damage = e ? atoi(e) == 2 : hal::VspecFeature("car_damage") && GetSettings().damageDriving;
    std::lock_guard lock(g.m);
    g.mine.rygar = rygar, g.mine.penalty = uint8_t(penalty);
    g.mine.carChanges = cars, g.mine.ztune = on, g.mine.damage = damage;
    g.tell = true;
}
void CoopRaceRow(uint32_t key, void* row)
{
    if (!g.role)
        return;
    std::lock_guard lock(g.m);
    if (const RowMsg* r = RowOf(key))
        memcpy(row, r->row, kRowBytes);
}
int CoopRacePool(uint32_t key, void* to)
{
    if (!g.role)
        return 0;
    std::lock_guard lock(g.m);
    const RowMsg* r = RowOf(key);
    if (!r)
        return 0;
    static const std::set<uint32_t> known = [] {
        std::map<std::string, uint32_t> names;
        hal::VspecNames("ENEMY_CARS", names);
        std::set<uint32_t> keys;
        for (const auto& n : names)
            keys.insert(n.second);
        return keys;
    }();
    std::vector<uint32_t> rivals;
    for (int i = 0; i < r->pool; i++)
        if (known.count(r->rival[i]))
            rivals.push_back(r->rival[i]);
    if (rivals.empty() || rivals.size() * 2 < r->pool)
        return 0;
    if (uint32_t* w = static_cast<uint32_t*>(to))
    {
        *w++ = uint32_t(rivals.size()), *w++ = 0;
        for (const uint32_t k : rivals)
            *w++ = k, *w++ = 38, *w++ = ~0u, *w++ = ~0u;
    }
    return int(8 + 16 * rivals.size());
}
bool CoopRaced(double& km, int& level, int& cars)
{
    std::lock_guard lock(g.m);
    if (g.joinedRows.empty())
        return false;
    const uint8_t* r = g.joinedRows.back().row;
    uint32_t course;
    memcpy(&course, r, 4);
    km = hal::SynthKm(course, r[0x43]), cars = r[0x3E], level = std::clamp((r[0x57] - 80) / 2, 1, 10);
    return true;
}

// Start was pressed on the event's page; asked again each frame until it is not 0: 1 a shared race, 2 alone, 3 back to the menus
extern "C" int GT4_GAME_ABI gt4_coop_event_start(void)
{
    std::lock_guard lock(g.m);
    const auto agreed = [&](uint32_t round, unsigned who, unsigned on) {
        g.round = round;
        g.who = uint8_t(who), g.on = uint8_t(on);
        g.waiting = false;
        g.shared = true;
        g.begun = false;
        g.mine.serial = (g.raceRole == 1 ? g.mine.invite : g.mine.joined) * 64 + round;
        g.mine.ready = 0;
        g.entries.clear();
        g.tell = true;
        Log("co-op: race %u with %s", g.mine.serial, Names(on & ~(1u << g.seat)).c_str());
        Agreed();
        return 1;
    };
    g.shared = false;
    g.waiting = true;
    const auto want = [&](uint32_t round) { // the round this player is ready for
        if (g.mine.want != round)
            g.mine.want = round, g.tell = true;
    };
    if (g.mine.joined)
    {
        if (g.leave || Lost())
        {
            g.waiting = false;
            if (!g.series || g.leave)
                return 3;
            g.mine.joined = g.mine.want = g.mine.go = 0; // the starter left a championship: the rest of it alone
            g.tell = true;
            return 2;
        }
        const StatusMsg& t = g.p[g.starter].st;
        if (t.go > g.round && (t.on >> g.seat & 1))
        {
            g.agreed = t.agreed, g.sky = t.sky, g.penalty = t.penalty;
            return agreed(t.go, t.who, t.on);
        }
        want(std::max(g.round, t.go) + 1); // (one that began without this player is not waited out: the next)
        return 0;
    }
    want(g.round + 1);
    const Crowd c = Gathered();
    if (c.Late() && !g.alone)
        return 0;
    if (c.ready)
    {
        g.mine.go = g.round + 1;
        g.mine.on = uint8_t(c.ready | 1u << g.seat);
        g.mine.who = g.mine.closed ? g.who : g.mine.on;
        g.agreed = g.mine.agreed = Common(g.mine.on);
        g.sky = g.mine.sky = g.here, g.penalty = g.mine.penalty;
        return agreed(g.mine.go, g.mine.who, g.mine.on);
    }
    g.waiting = false;
    g.mine.invite = g.mine.want = g.mine.go = 0; // (the next page asks anew)
    g.tell = true;
    return 2;
}
// The race is over in this copy (or was left)
extern "C" void GT4_GAME_ABI gt4_coop_event_over(void)
{
    std::lock_guard lock(g.m);
    if (g.direct)
        return;
    g.shared = g.begun = false;
    g.mine.ready = 0;
    g.entries.clear();
}

// The player finished the shared race: 1 + the seat of the friend who won it, 0 none did. Their own copies' word comes
// first; before that, the car (guess, -1 none) that was first over the line here
extern "C" int GT4_GAME_ABI gt4_coop_over(int place, int guess)
{
    std::lock_guard lock(g.m);
    g.mine.over = g.mine.serial;
    g.mine.place = uint8_t(place);
    g.tell = true;
    int won = -1;
    for (int i = 0; i < kSeats; i++)
        if (i != g.seat && (On() >> i & 1) && g.p[i].st.over == g.mine.serial)
        {
            Log("co-op: %s finished %d", Name(i).c_str(), g.p[i].st.place + 1);
            if (g.p[i].st.place == 0)
                won = i;
        }
    if (won < 0 && guess >= 0)
        if (const int i = Owner(guess); i >= 0 && i != g.seat && g.p[i].st.over != g.mine.serial)
            won = i;
    return place == 0 ? 0 : won + 1;
}
// What the player is told of it
extern "C" void GT4_GAME_ABI gt4_coop_result(int place, int winner)
{
    std::lock_guard lock(g.m);
    const std::string all = Guests() > 1 ? " won: first place counts for all" : " won: first place counts for both";
    g.result = winner ? Name(winner - 1) + all : place == 0 ? "You" + all : "";
    g.resultAt = Ticks();
}

// The field of a shared race. Each copy puts what it knows and waits for the rest.
extern "C" void GT4_GAME_ABI gt4_coop_entry_put(int index, int count, int laps, int start, int kind, int points, const void* spec)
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
    static const char* part = getenv("GT4_COOP_PART"); // a test: a part no game has, at place N of the set-up (coop_rules.c)
    if (part && atoi(part) > 2 && atoi(part) < 34 && index <= 0)
    {
        const uint32_t row = 0x7FFFFFF0;
        memcpy(e.spec + atoi(part) * 8, &row, 4);
        static const int tables[34] = { 0, 0x26, 0x2A, 0, 1, 2, 6, 0xC, 0xA, 0xB, 3, 0x18, 0x19, 0x1A, 9, 8, 7, 0xF, 0x10, 0x11, 0x12, 0xD, 0xE, 0x16, 0x15, 0x17, 0x14, 0x13, 4, 5, 0x1D, 0x1B, 0x1E, 0x1C };
        memcpy(e.spec + atoi(part) * 8 + 4, &tables[atoi(part)], 4);
    }
    g.entries.push_back(e);
    g.entriesAt = 0;
}
// (g.m held) the race goes on without this friend: the computer drives
static void LeftOut(int seat, const char* why)
{
    Log("co-op: %s %s, the computer drives that car", Name(seat).c_str(), why);
    g.on &= uint8_t(~(1u << seat));
    g.mine.on = g.on;
    g.tell = true;
}
// index: a car of the starter's field, or -1, -2...: the own car of the first guest, the second...
extern "C" int GT4_GAME_ABI gt4_coop_entry_get(int index, int* count, int* laps, int* start, int* kind, int* points, void* spec)
{
    int seat = -1;
    for (int i = 0; i < 1500; i++, Sleep(10))
    {
        std::lock_guard lock(g.m);
        seat = index < 0 ? SeatOf(-index) : g.starter;
        if (seat < 0 || index >= kMaxCars || !(On() >> seat & 1))
            break;
        const EntryMsg& e = index < 0 ? g.p[seat].own : g.field[index];
        if (e.serial == g.mine.serial && e.count)
        {
            *count = e.count, *laps = e.laps, *start = e.start, *kind = e.kind, *points = e.points;
            memcpy(spec, e.spec, kSpec);
            return 1;
        }
        if (!Alive(seat) || g.p[seat].st.alone == g.mine.serial)
            break;
    }
    std::lock_guard lock(g.m);
    if (index < 0)
    {
        if (seat >= 0 && (g.on >> seat & 1))
            LeftOut(seat, "did not send a car");
        return 0;
    }
    Log("co-op: the starter's cars did not come, racing alone");
    g.mine.alone = g.mine.serial;
    g.tell = true;
    g.shared = false;
    return 0;
}

// ... and what came is not a car this game has (runtime/coop_rules.c)
extern "C" void GT4_GAME_ABI gt4_coop_entry_bad(int index)
{
    std::lock_guard lock(g.m);
    const int seat = index < 0 ? SeatOf(-index) : g.starter;
    g.resultAt = Ticks();
    if (index < 0 && seat >= 0)
    {
        LeftOut(seat, "has a set-up this game does not know");
        g.result = Name(seat) + " has a car this game does not know: " + (Count(g.on) > 1 ? "the computer drives it" : "racing alone");
        return;
    }
    Log("co-op: the set-up of car %d is not one this game has, racing alone", index);
    g.result = Name(std::max(seat, 0)) + " has a car this game does not know: racing alone";
    g.mine.alone = g.mine.serial;
    g.tell = true;
    g.shared = false;
}


// The menus: 1 when the player has just said yes to the other's event, whose race this is
extern "C" int GT4_GAME_ABI gt4_coop_join(char* race, char* course, int n)
{
    std::lock_guard lock(g.m);
    static const bool always = getenv("GT4_COOP_JOIN") != nullptr; // tests: every invitation is accepted
    if ((always || GetSettings().coopJoin) && !g.dialog && !CoopTyping())
        if (const int i = Inviter(); i >= 0 && g.p[i].st.invite != g.refused)
            g.accepted = g.p[i].st.invite;
    const int from = Standing(g.accepted);
    if (from < 0 || g.open || g.mine.joined == g.accepted)
        return 0;
    strncpy_s(race, size_t(n), g.p[from].st.race, _TRUNCATE);
    strncpy_s(course, size_t(n), g.p[from].st.course, _TRUNCATE);
    return 1;
}
// Tests: GT4_COOP_OPEN=seconds:label[@track[@five rivals' codes, + between]] opens that event from the world map, once
extern "C" int GT4_GAME_ABI gt4_coop_test_event(char* race, int n)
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
// ... and their car may enter it, or why it may not (the invitation stays). another: another car might
extern "C" void GT4_GAME_ABI gt4_coop_joining(const char* whyNot, int another)
{
    std::lock_guard lock(g.m);
    if (whyNot)
    {
        Log("co-op: the car may not enter: %s", whyNot);
        g.result = std::string("Your car cannot enter: ") + whyNot;
        g.resultAt = Ticks();
        g.refused = g.accepted;
        g.accepted = 0;
        if (another && GetSettings().coopJoin)
            g.ask = true; // (joining without being asked: now the player is, and can pick a car)
        return;
    }
    g.starter = int(g.accepted & 7);
    Log("co-op: joining %s", Name(g.starter).c_str());
    g.mine.joined = g.accepted;
    g.joinedRows = g.p[g.starter].rows;
    g.tell = true;
}

// (g.m held) the seat of the player whose event this one may join now, -1 none
static int Inviter()
{
    const bool menus = Ticks() - g.menuAt < 3000 && g.menu.page[0] && strcmp(g.menu.page, "title") && Ticks() - g.raceAt > 1500;
    g.mine.busy = !menus || g.open || CoopTyping();
    for (int i = 0; i < kSeats && menus && !g.open; i++)
        if (const StatusMsg& t = g.p[i].st; Alive(i) && t.invite && !t.closed && t.invite != g.mine.declined[i] && t.invite != g.accepted && RowsCame(i))
            return i;
    return -1;
}
static bool Invited() { return Inviter() >= 0; }

// ---- The lobby page (src/game/runtime/coop_lobby.c; its widgets hal/coop_lobby.cpp) ----
static std::string g_codeTyped; // for Join Session
static const char* PageName(const char* page);
static unsigned Friends() // who is there, a bit each
{
    unsigned m = 0;
    for (int i = 0; i < kSeats; i++)
        m |= unsigned(Alive(i)) << i;
    return m;
}
static std::string Few(unsigned seats, const char* others = " Others") // "Sam", "Sam and Kim", "Sam and 3 Others"
{
    int first = 0;
    while (first < kSeats - 1 && !(seats >> first & 1))
        first++;
    return Count(seats) <= 2 ? Names(seats) : Name(first) + " and " + std::to_string(Count(seats) - 1) + others;
}
static std::string Friend() // who a guest connects to; whom the host last had
{
    for (int i = 0; i < (g.role == 2 ? 1 : kSeats); i++)
        if (i != g.seat && !g.p[i].name.empty())
            return Name(i);
    return "Your Friend";
}
static bool Met() { return Friend() != "Your Friend"; }
static int RowSeat(int row) { return row <= g.seat ? row - 1 : row; } // the player list: this player first, then the rest by seat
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
// player; each of the others keeps a row, and with it a colour.
extern "C" int GT4_GAME_ABI gt4_coop_lobby_player(int i, int what, char* out, int n)
{
    std::lock_guard lock(g.m);
    const CoopLink link = g.state;
    const bool off = link == CoopLink::Off;
    const int seat = i > 0 && i < kSeats ? RowSeat(i) : -1;
    std::string t;
    int here = 0;
    if (i == 0)
    {
        here = 1;
        t = what == 0 ? (GetSettings().coopName.empty() ? "You" : GetSettings().coopName) : what == 1 ? (off ? "Not in a Session" : g.role == 1 ? "Session Host" : "Guest") : "";
    }
    else if (static const bool crowd = getenv("GT4_COOP_CROWD") != nullptr; crowd && i > 1 && i < 6) // (a test: how a full list looks)
    {
        here = 1;
        t = what == 0 ? std::string("WWWWWWWWWWWW", size_t(i) * 2 + 2) : what == 1 ? "Championship Standings" : "999 ms";
    }
    else if (seat >= 0 && !off && Alive(seat))
    {
        const Peer& p = g.p[seat];
        here = 1;
        t = what == 0 ? Name(seat) : what == 1 ? PageName(p.menu.page) : std::to_string((g.role == 1 ? p.rtt : g.p[0].rtt + (seat ? p.st.rtt : 0)) / 3) + " ms";
        if (what == 1 && t.empty())
            t = "In the Session";
    }
    else if (seat >= 0 && !off && (g.p[seat].state == CoopLink::Searching || (g.role == 2 && seat == 0) || (i == 1 && !Friends())))
    {
        const Peer& p = g.p[seat];
        if (what == 0)
            t = Name(seat);
        else if (what == 1)
            t = p.state == CoopLink::Searching || link == CoopLink::Calling || link == CoopLink::Searching ? "Connecting" : link == CoopLink::Ended || !p.name.empty() ? "Left" : "Not Here Yet";
    }
    strncpy_s(out, size_t(n), t.c_str(), _TRUNCATE);
    return here;
}
// the words of the page's parts (its order: enum in coop_lobby.c)
extern "C" void GT4_GAME_ABI gt4_coop_lobby(int what, char* out, int n)
{
    std::lock_guard lock(g.m);
    const CoopLink link = g.state;
    const bool off = link == CoopLink::Off, host = g.role == 1, linked = link == CoopLink::Linked && Friends();
    const bool room = host && g.room && Count(Friends()) < kSeats - 1; // for another
    std::string t;
    switch (what)
    {
    case 0: // the headline
        t = off ? (g.error.empty() ? "Start a Session or Join a Friend" : "No Connection")
            : link == CoopLink::Calling ? (host ? "Getting a Code" : "Looking for the Session")
            : link == CoopLink::Waiting ? (Met() ? Friend() + " Has Left" : "Give Your Friend the Code: " + Spaced(g.code))
            : link == CoopLink::Ended ? Friend() + " Has Ended the Session"
            : linked ? "Playing with " + Few(Friends()) : "Connecting to " + Friend();
        break;
    case 1:
        t = off ? (g.error.empty() ? "Up to six can play. Guests connect directly to the host's PC." : g.error + ".")
            : link == CoopLink::Calling ? "This takes a moment."
            : link == CoopLink::Waiting ? (Met() ? "The code still works: " + Spaced(g.code) : "You can play on while you wait. The session stays open.")
            : link == CoopLink::Ended ? "Start a new session to play on together."
            : linked ? (room ? "Open a race to invite your friends. More can join with " + Spaced(g.code) + "." : "Open a race or an event, and your friends are invited to it.")
            : Ticks() - g.stateAt > 5 * 3000 && HostAway() ? "The host's game is not answering. Waiting for it to come back."
            : Ticks() - g.stateAt > 12 * 3000 ? "No direct connection so far: one of your routers may be blocking it." : "This can take up to a minute.";
        break;
    case 2: t = linked ? std::to_string(Count(Friends()) + 1) + " of " + std::to_string(kSeats) + " Players" : off ? "Offline" : link == CoopLink::Waiting ? "Waiting" : link == CoopLink::Ended ? "Ended" : "Connecting"; break;
    case 3: t = off ? "Start Session" : link == CoopLink::Waiting || (linked && room) ? "Copy Code" : ""; break;
    case 4: t = off ? "Join Session" : link == CoopLink::Ended ? "OK" : linked || link == CoopLink::Waiting ? (host ? "End Session" : "Leave") : "Cancel"; break;
    case 5: t = Spaced(off ? g_codeTyped : g.code); break;
    case 6: t = GetSettings().coopName; break;
    case 7: t = off ? "Open a session and get a code for your friend." : "Copy the code, to send it to your friend."; break; // the buttons' help
    case 8: t = off ? "Join your friend's session with their code." : link == CoopLink::Ended ? "Back to the start." : linked || link == CoopLink::Waiting ? (host ? "Close the session for everybody." : "Leave your friend's session.") : "Stop connecting."; break;
    case 9: t = linked ? (host ? "End the session with " : "Leave the session with ") + Few(Friends(), " others") + "?" : ""; break; // asked before the second button's work
    default: break;
    }
    if (what == 1)
        t = TwoLines(t);
    strncpy_s(out, size_t(n), t.c_str(), _TRUNCATE);
}
// 0 the first button, 1 the second: 1 done, 2 a code must be typed first
extern "C" int GT4_GAME_ABI gt4_coop_lobby_press(int second)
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
extern "C" int GT4_GAME_ABI gt4_coop_lobby_free(void)
{
    std::lock_guard lock(g.m);
    return g.state == CoopLink::Off;
}
// Enter on the keyboard: 1 a code, 2 a name
extern "C" void GT4_GAME_ABI gt4_coop_lobby_typed(int mode)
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
// the pull-downs: 0 invitations (0 ask, 1 join), 1 the other's pointer, 2 the names in races (0 shown, 1 hidden)
extern "C" int GT4_GAME_ABI gt4_coop_option(int which) { return which == 0 ? GetSettings().coopJoin : which == 1 ? !GetSettings().coopPointer : !GetSettings().coopNames; }
extern "C" void GT4_GAME_ABI gt4_coop_option_set(int which, int v)
{
    if (gt4_coop_option(which) == v)
        return;
    if (which == 0)
        GetSettings().coopJoin = v != 0, SaveSettings({ { "coop_invitations", v ? "join" : "ask" } }, "# co-op: the other player's races, asked about or joined");
    else if (which == 2)
        GetSettings().coopNames = !v, SaveSettings({ { "coop_names", v ? "false" : "true" } }, "# co-op: the other players' names above their cars in a race");
    else
        GetSettings().coopPointer = !v, SaveSettings({ { "coop_pointer", v ? "false" : "true" } }, "# co-op: the other player's pointer in the menus");
}
// The invitation, as GT4's own question (coop_lobby.c): 1 once it is to be asked
extern "C" int GT4_GAME_ABI gt4_coop_ask(char* text, int n)
{
    std::lock_guard lock(g.m);
    if (!g.ask)
        return 0;
    g.ask = false;
    const int from = Inviter();
    if (from < 0)
        return 0;
    const std::string event = !g.eventName.empty() && g.eventRace == g.p[from].st.race ? g.eventName : "a race";
    strncpy_s(text, size_t(n), (Name(from) + " invites you to " + event + ".\nJoin now?").c_str(), _TRUNCATE);
    g.asked = g.p[from].st.invite;
    return 1;
}
extern "C" int GT4_GAME_ABI gt4_coop_asking(void) // it still stands
{
    std::lock_guard lock(g.m);
    static int64_t seen = 0;
    if (const int from = Standing(g.asked); from >= 0 && !g.p[from].st.closed)
        seen = Ticks();
    return Ticks() - seen < 3 * 3000; // (a hitch does not take it away)
}
// the event the question is about
extern "C" int GT4_GAME_ABI gt4_coop_asked(char* race, char* course, int n)
{
    std::lock_guard lock(g.m);
    const int from = Standing(g.asked);
    if (from < 0)
        return 0;
    strncpy_s(race, size_t(n), g.p[from].st.race, _TRUNCATE);
    strncpy_s(course, size_t(n), g.p[from].st.course, _TRUNCATE);
    return 1;
}
// The player is in the garage to pick a car for it: 1. 0 the garage was left without one (the invitation stays), -1 the
// race has gone without them
extern "C" void GT4_GAME_ABI gt4_coop_picking(int how)
{
    std::lock_guard lock(g.m);
    g.picking = how == 1;
    if (how == 1)
        return;
    const int from = Standing(g.asked);
    g.result = how < 0 ? Name(int(g.asked & 7)) + "'s Race Has Gone without You" : from >= 0 ? "Press Select to Join " + Name(from) + " after All" : "";
    g.resultAt = Ticks();
    g.asked = 0;
}
extern "C" void GT4_GAME_ABI gt4_coop_answer(int yes)
{
    std::lock_guard lock(g.m);
    g.picking = false;
    if (Standing(g.asked) < 0)
    {
        g.asked = 0;
        return;
    }
    if (yes)
        g.accepted = g.asked;
    else
        g.mine.declined[g.asked & 7] = g.asked, g.tell = true, Log("co-op: not now");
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
    // (GT4_COOP_JOIN=bspec: the same, but the event's page starts with its B-spec icon, one to the right)
    static const bool bspec = how && !strcmp(how, "bspec");
    // (GT4_COOP_JOIN=series: a championship's rounds one after the other, for the starter too)
    static const bool series = how && !strcmp(how, "series");
    static const bool play = bspec || series || (how && !strcmp(how, "play"));
    if (!play)
        return 0;
    constexpr uint16_t kStart = 8, kCross = 0x4000, kRight = 0x20;
    static int64_t rightTurn = -1;
    std::lock_guard lock(g.m);
    const int64_t now = Ticks(), turn = now / (4 * 3000);
    if (now % (4 * 3000) > 600) // a fifth of a second, every four
        return 0;
    if (now - g.menuAt < 1500)
    {
        if (!strcmp(g.menu.page, "title"))
            return g.role == 1 && series ? 0 : kCross;
        static int64_t after = -1; // its results: Next Race is the third icon
        if (series && !strcmp(g.menu.page, "AfterRoot"))
        {
            if (after < 0)
                after = turn;
            return turn - after == 1 || turn - after == 2 ? kRight : turn - after == 3 ? kCross : 0;
        }
        after = -1;
        if (series && g.open && !g.waiting && now > 35 * 3000)
            return kCross;
        if (!(g.open && g.mine.joined && !g.waiting))
            return 0;
        if (bspec && (rightTurn < 0 || rightTurn == turn))
            return rightTurn = turn, kRight;
        return kCross;
    }
    if (g.mine.serial && g.mine.over == g.mine.serial)
        return turn % 3 == 1 ? kStart : kCross;
    return 0;
}

// ---- The menus (src/game/runtime/coop_menu.c) ----
extern "C" void GT4_GAME_ABI gt4_coop_place(const char* page, float x, float y, int where)
{
    TellSettings();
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
extern "C" void GT4_GAME_ABI gt4_coop_map(float x, float y, float w, float h)
{
    std::lock_guard lock(g.m);
    g.map[0] = x, g.map[1] = y, g.map[2] = w, g.map[3] = h;
}
extern "C" void GT4_GAME_ABI gt4_coop_own_week(int week)
{
    std::lock_guard lock(g.m);
    if (g.mine.week != week)
        Log("co-op: the dealers' week here is %d", week);
    g.mine.week = week;
}
extern "C" int GT4_GAME_ABI gt4_coop_week(void)
{
    if (Role() != 2)
        return -1;
    std::lock_guard lock(g.m);
    return Alive(0) ? g.p[0].st.week : -1;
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
    std::lock_guard lock(g.m);
    const int64_t now = Ticks();
    const bool racing = now - g.raceAt < 1500, menu = !racing && now - g.menuAt < 1500;
    const unsigned friends = Friends();
    v.menu = menu && !g.waiting; // (once Start is pressed the page is black, and the menus' own words with it)
    if (racing)
    {
        unsigned paused = 0;
        for (int i = 0; i < kSeats; i++)
            paused |= unsigned(Alive(i) && g.p[i].st.serial == g.mine.serial && g.p[i].st.paused) << i;
        if (paused)
            v.notice = Few(paused) + " Paused the Race";
    }
    if (!g.result.empty() && now - g.resultAt < 8 * 3000)
        v.notice = g.result;
    const int inviter = Inviter(), from = g.asked ? -1 : inviter;
    if (from >= 0 && g.invitedId != g.p[from].st.invite)
        g.invitedId = g.p[from].st.invite, g.invitedAt = now;
    const Crowd crowd = Gathered();
    if (from >= 0 && v.notice.empty() && (now - g.invitedAt) % (30 * 3000) < 8 * 3000) // (again every 30 s till answered)
        v.notice = Name(from) + " Invites You to " + (!g.eventName.empty() && g.eventRace == g.p[from].st.race ? g.eventName : "a Race") + ", Press Select";
    else if (g.waiting && g.mine.joined)
    {
        const unsigned late = StarterWaits();
        v.notice = (late ? Name(g.starter) + " Is Waiting for " + Few(late) : "Waiting for " + Name(g.starter) + " to Start") + "   Circle: Leave";
    }
    else if (g.waiting && crowd.Late())
        v.notice = "Waiting for " + Few(crowd.Late()) + (crowd.Late() != crowd.asked ? "" : Count(crowd.asked) == 1 ? "'s Answer" : " to Answer") +
                   (crowd.ready ? "   Cross: Start Now" : "   Cross: Start Alone");
    if (!menu)
        return !v.notice.empty();
    if (!friends && g.room)
        v.line = g.state == CoopLink::Waiting ? "Waiting for Your Friends: " + Spaced(g.code) : g.state == CoopLink::Ended ? Friend() + " Has Ended the Session" : "Connecting to " + Friend();
    else if (!friends)
        v.line = Met() ? Friend() + " Has Left" : "Waiting for " + Friend();
    else if (g.picking)
        v.line = "Choose a Car"; // (short: the garage counts its cars beside it)
    else if (from >= 0)
        v.line = Name(from) + " Invites You, Press Select";
    else if (Count(friends) == 1)
    {
        const int i = First();
        const StatusMsg& t = g.p[i].st;
        const std::string place = PageName(g.p[i].menu.page), who = Name(i);
        v.line = who + (place.empty() ? "" : ": " + place);
        if (g.open && g.mine.invite && !g.waiting)
            v.line = crowd.joined ? who + (crowd.ready ? " Is Ready" : " Has Joined") : t.declined[g.seat] == g.mine.invite ? who + " Can't Race Now"
                     : t.busy ? (place.empty() ? who + " Is Busy" : v.line) : who + " Is Invited";
        else if (g.open && g.mine.joined && !g.waiting)
            v.line = t.want > g.round ? who + " Is Ready" : "Racing with " + who;
    }
    else if (g.open && g.mine.invite && !g.waiting)
        v.line = crowd.joined ? std::to_string(Count(crowd.ready ? crowd.ready : crowd.joined)) + " of " + std::to_string(Count(crowd.ready ? crowd.joined : friends)) + (crowd.ready ? " Friends Ready" : " Friends Joined")
                 : crowd.asked ? "Your Friends Are Invited" : "Nobody Can Race Now";
    else if (g.open && g.mine.joined && !g.waiting)
    {
        unsigned in = 0;
        for (int i = 0; i < kSeats; i++)
            in |= unsigned(i != g.seat && InEvent(i)) << i;
        v.line = in ? (Count(in) > 1 ? "With " : "Racing with ") + Few(in) : ""; // (short: the course's length is beside it)
    }
    else
        v.line = "Playing with " + Few(friends);
    if (!strncmp(g.menu.page, "Coop", 4)) // (the lobby says all this itself)
        v.line.clear();
    return true;
}
// The name over a car in a shared race, and the colour its player has in the lobby's list
bool CoopCarName(int id, std::string& name, uint32_t& colour)
{
    if (!GetSettings().coopNames)
        return false;
    std::lock_guard lock(g.m);
    const int seat = Owner(id);
    if (seat < 0 || seat == g.seat)
        return false;
    name = Name(seat);
    for (int row = 1; row < kSeats; row++)
        if (RowSeat(row) == seat)
            colour = CoopColour(row);
    return true;
}
// Another player's pointer, by their row in the player list: 1 it is to be shown (both are on the same page)
extern "C" int GT4_GAME_ABI gt4_coop_pointer(int row, char* name, int n, float* x, float* y)
{
    if (!g.role || row < 1 || row >= kSeats)
        return 0;
    std::lock_guard lock(g.m);
    const int64_t now = Ticks();
    const int seat = RowSeat(row);
    Peer& p = g.p[seat];
    const MenuMsg& q = p.menu;
    if (!GetSettings().coopPointer || now - g.menuAt > 1500 || !Alive(seat) || g.dialog || !g.menu.where || !q.where || strcmp(q.page, g.menu.page) || (q.where == 2) != (g.menu.where == 2))
        return 0;
    const float dt = float(now - p.shownAt) / 3000.0f;
    const float k = dt > 0.5f || p.where != q.where ? 1.0f : 1.0f - std::exp(-dt / 0.05f);
    p.x += (q.x - p.x) * k, p.y += (q.y - p.y) * k;
    p.where = q.where, p.shownAt = now;
    *x = p.x, *y = p.y;
    if (q.where == 2)
        *x = g.map[0] + p.x * g.map[2], *y = g.map[1] + p.y * g.map[3];
    strncpy_s(name, size_t(n), Name(seat).c_str(), _TRUNCATE);
    return *x > -0.02f && *x < 1.0f && *y > -0.02f && *y < 1.0f;
}
// ... in the menus, for their own widgets (coop_lobby.c)
extern "C" void GT4_GAME_ABI gt4_coop_drawn(char* line, char* notice, int n)
{
    CoopView v;
    const bool any = CoopShow(v) && v.menu;
    strncpy_s(line, size_t(n), any ? v.line.c_str() : "", _TRUNCATE);
    strncpy_s(notice, size_t(n), any ? v.notice.c_str() : "", _TRUNCATE);
}
