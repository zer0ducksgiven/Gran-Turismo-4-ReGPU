// The way between the games in a co-op room (hal/coop_path.h): one between the host and each guest, all from one socket.
//
// A datagram between them: "G4CX", a counter (8 bytes), the message encrypted (AES-128-GCM, the counter and the side in
// the nonce), its tag (16). The key is the room's and new with every "go", so a counter never comes twice with a key.
// What is not from the other, or comes a second time, is dropped.
//
// Finding each other: each tells the room its addresses (its own networks', the one a STUN server sees, and the one of a
// port its router opened: hal/coop_port.h), then both send
// a probe to all of the other's until one is answered. The host picks the nearest that works; the guest answers
// where the host's messages come from. There is no relay: two whose routers let nothing through can't play together.
//
//   GT4_COOP_PATH=blocked   nothing comes through (a test)
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <vector>

#include "hal/coop_path.h"
#include "hal/coop_port.h"
#include "host/log.h"

namespace
{
using Bytes = std::vector<uint8_t>;
struct Addr
{
    uint8_t ip[16] = {}; // IPv4 as ::ffff:a.b.c.d
    uint16_t port = 0;
    bool v4() const { return !memcmp(ip, "\0\0\0\0\0\0\0\0\0\0\xff\xff", 12); }
};
bool Same(const Addr& a, const Addr& b) { return a.port == b.port && !memcmp(a.ip, b.ip, 16); }
struct Candidate { Addr a; bool works = false; };

constexpr uint32_t kMagic = 0x58433447; // "G4CX"
constexpr size_t kOver = 4 + 8 + 16;
constexpr uint16_t kBinding = 1;
enum : uint8_t { kProbe = 1, kAnswer = 2 };

struct Way // to one other player (by seat)
{
    bool going = false, ready = false;
    BCRYPT_KEY_HANDLE key = nullptr;
    uint64_t counter = 0, newest = 0;
    uint64_t seen[16] = {}; // of the last 1024 counters
    std::vector<Candidate> found;
    Addr peer;
    double probeAt = 0, worksAt = 0;
    std::string told; // the addresses last told
    bool heard = false, answered = false, elsewhere = false; // so far: a message, an answer, from an address not told
};
struct Path
{
    SOCKET s = INVALID_SOCKET;
    bool six = true; // the socket takes IPv6 as well
    bool host = false, blocked = false;
    Way way[kPathSeats];
    std::deque<std::pair<int, std::string>> says;
    std::vector<Addr> own;
    // STUN
    Addr stun, outside;
    uint8_t stunId[12] = {};
    double stunAt = 0;
    bool stunWaits = false;
    uint16_t port = 0; // the socket's
} p;

double Now()
{
    static LARGE_INTEGER f;
    static const bool once = QueryPerformanceFrequency(&f);
    (void)once;
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return double(t.QuadPart) * 1000.0 / double(f.QuadPart);
}
void Random(void* to, size_t n) { BCryptGenRandom(nullptr, static_cast<uint8_t*>(to), ULONG(n), BCRYPT_USE_SYSTEM_PREFERRED_RNG); }

// ---- addresses ----
bool Parse(const std::string& text, Addr& a)
{
    const size_t at = text.rfind(':');
    if (at == std::string::npos)
        return false;
    const int port = atoi(text.c_str() + at + 1);
    const std::string ip = text.substr(0, at);
    a = {};
    in_addr four;
    if (port <= 0 || port > 65535)
        return false;
    a.port = uint16_t(port);
    if (ip.size() > 2 && ip.front() == '[')
        return inet_pton(AF_INET6, ip.substr(1, ip.size() - 2).c_str(), a.ip) == 1;
    if (inet_pton(AF_INET, ip.c_str(), &four) != 1)
        return false;
    a.ip[10] = a.ip[11] = 0xff;
    memcpy(a.ip + 12, &four, 4);
    return true;
}
std::string Text(const Addr& a)
{
    char t[64] = "";
    if (a.v4())
        inet_ntop(AF_INET, a.ip + 12, t, sizeof t);
    else
        inet_ntop(AF_INET6, a.ip, t, sizeof t);
    return (a.v4() ? std::string(t) : "[" + std::string(t) + "]") + ":" + std::to_string(a.port);
}
// one the messages may go to: not this PC's own, a group's or a link's
bool Usable(const Addr& a)
{
    if (a.v4())
    {
        const uint8_t* b = a.ip + 12;
        return b[0] != 0 && b[0] != 127 && b[0] < 224 && !(b[0] == 169 && b[1] == 254);
    }
    return (a.ip[0] & 0xE0) == 0x20 || (a.ip[0] & 0xFE) == 0xFC; // (the internet's, or a home network's)
}
// the nearest first: home network, IPv6, the internet
int Rank(const Addr& a)
{
    if (!a.v4())
        return (a.ip[0] & 0xFE) == 0xFC ? 0 : 1;
    const uint8_t* b = a.ip + 12;
    return b[0] == 10 || (b[0] == 172 && (b[1] & 0xF0) == 16) || (b[0] == 192 && b[1] == 168) ? 0 : 2;
}

void Raw(const Addr& to, const void* data, size_t n)
{
    if (p.s == INVALID_SOCKET || !to.port)
        return;
    long long sent = 0;
    if (p.six)
    {
        sockaddr_in6 a{};
        a.sin6_family = AF_INET6;
        a.sin6_port = htons(to.port);
        memcpy(&a.sin6_addr, to.ip, 16);
        sent = sendto(p.s, static_cast<const char*>(data), int(n), 0, reinterpret_cast<sockaddr*>(&a), sizeof a);
    }
    else if (to.v4())
    {
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_port = htons(to.port);
        memcpy(&a.sin_addr, to.ip + 12, 4);
        sent = sendto(p.s, static_cast<const char*>(data), int(n), 0, reinterpret_cast<sockaddr*>(&a), sizeof a);
    }
#if GT4_MACOS // (the system's own answer until the player has allowed it: System Settings, Privacy & Security, Local Network)
    static bool told = false;
    if (sent < 0 && errno == EHOSTUNREACH && Rank(to) == 0 && !told)
        told = true, Log("co-op: macOS doesn't let the game reach this home network. Allow GT4 ReGPU in System Settings, Privacy & Security, Local Network");
#endif
    (void)sent;
}

// ---- the encryption ----
void SetKey(Way& w, const std::string& hex)
{
    static const BCRYPT_ALG_HANDLE alg = [] {
        BCRYPT_ALG_HANDLE a = nullptr;
        BCryptOpenAlgorithmProvider(&a, BCRYPT_AES_ALGORITHM, nullptr, 0);
        BCryptSetProperty(a, BCRYPT_CHAINING_MODE, reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_GCM)), sizeof BCRYPT_CHAIN_MODE_GCM, 0);
        return a;
    }();
    if (w.key)
        BCryptDestroyKey(w.key), w.key = nullptr;
    uint8_t k[16] = {};
    if (hex.size() != 32)
        return;
    for (size_t i = 0; i < 16; i++)
        k[i] = uint8_t(strtoul(hex.substr(i * 2, 2).c_str(), nullptr, 16));
    BCryptGenerateSymmetricKey(alg, &w.key, nullptr, 0, k, 16, 0);
    w.counter = w.newest = 0;
    memset(w.seen, 0, sizeof w.seen);
}
void Nonce(uint8_t nonce[12], bool host, uint64_t counter)
{
    memset(nonce, 0, 12);
    nonce[0] = host ? 1 : 2;
    memcpy(nonce + 4, &counter, 8);
}
Bytes Seal(Way& w, const void* data, size_t n)
{
    Bytes out(n + kOver);
    const uint64_t c = ++w.counter;
    memcpy(out.data(), &kMagic, 4);
    memcpy(out.data() + 4, &c, 8);
    uint8_t nonce[12];
    Nonce(nonce, p.host, c);
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
    BCRYPT_INIT_AUTH_MODE_INFO(info);
    info.pbNonce = nonce, info.cbNonce = 12;
    info.pbAuthData = out.data(), info.cbAuthData = 12;
    info.pbTag = out.data() + 12 + n, info.cbTag = 16;
    ULONG got = 0;
    if (!w.key || BCryptEncrypt(w.key, static_cast<PUCHAR>(const_cast<void*>(data)), ULONG(n), &info, nullptr, 0, out.data() + 12, ULONG(n), &got, 0) != 0)
        out.clear();
    return out;
}
// the message's length, -1: not from the other, or an old one again
int Unseal(Way& w, const uint8_t* d, int n, uint8_t* out, size_t room, bool& newest)
{
    if (!w.key || n <= int(kOver) || size_t(n) - kOver > room || memcmp(d, &kMagic, 4))
        return -1;
    uint64_t c;
    memcpy(&c, d + 4, 8);
    if (c == 0 || c + 1024 <= w.newest || (c <= w.newest && (w.seen[c / 64 % 16] >> (c % 64) & 1)))
        return -1;
    uint8_t nonce[12];
    Nonce(nonce, !p.host, c);
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
    BCRYPT_INIT_AUTH_MODE_INFO(info);
    info.pbNonce = nonce, info.cbNonce = 12;
    info.pbAuthData = const_cast<uint8_t*>(d), info.cbAuthData = 12;
    info.pbTag = const_cast<uint8_t*>(d) + n - 16, info.cbTag = 16;
    ULONG got = 0;
    if (BCryptDecrypt(w.key, const_cast<uint8_t*>(d) + 12, ULONG(size_t(n) - kOver), &info, nullptr, 0, out, ULONG(room), &got, 0) != 0)
        return -1;
    newest = c > w.newest;
    if (newest)
    {
        if (c - w.newest >= 1024)
            memset(w.seen, 0, sizeof w.seen);
        else
            for (uint64_t i = w.newest + 1; i <= c; i++)
                w.seen[i / 64 % 16] &= ~(1ull << (i % 64));
        w.newest = c;
    }
    w.seen[c / 64 % 16] |= 1ull << (c % 64);
    return int(got);
}

// ---- STUN: the address the internet sees ----
void Put16(Bytes& b, unsigned v) { b.push_back(uint8_t(v >> 8)), b.push_back(uint8_t(v)); }
unsigned Get16(const uint8_t* d) { return unsigned(d[0]) << 8 | d[1]; }
void Attribute(Bytes& b, unsigned type, const void* data, size_t n)
{
    Put16(b, type), Put16(b, unsigned(n));
    const auto* d = static_cast<const uint8_t*>(data);
    b.insert(b.end(), d, d + n);
    while (b.size() % 4)
        b.push_back(0);
}
const uint8_t kCookie[4] = { 0x21, 0x12, 0xA4, 0x42 };
Bytes Message(uint16_t type, const uint8_t id[12])
{
    Bytes b;
    Put16(b, type), Put16(b, 0);
    b.insert(b.end(), kCookie, kCookie + 4);
    b.insert(b.end(), id, id + 12);
    return b;
}
void Length(Bytes& b, size_t more = 0)
{
    const size_t n = b.size() - 20 + more;
    b[2] = uint8_t(n >> 8), b[3] = uint8_t(n);
}
// a message of the STUN server
void Served(const uint8_t* d, int n)
{
    if (n < 20 || int(Get16(d + 2)) + 20 > n || memcmp(d + 4, kCookie, 4))
        return;
    const unsigned type = Get16(d);
    const int end = int(Get16(d + 2)) + 20;
    Addr mapped;
    for (int at = 20; at + 4 <= end;)
    {
        const unsigned a = Get16(d + at);
        const int size = int(Get16(d + at + 2));
        const uint8_t* v = d + at + 4;
        if (at + 4 + size > end)
            return;
        if (a == 0x0020 && size >= 8 && v[1] == 1)
        {
            Addr& to = mapped;
            to.port = uint16_t(Get16(v + 2) ^ 0x2112);
            to.ip[10] = to.ip[11] = 0xff;
            for (int i = 0; i < 4; i++)
                to.ip[12 + i] = v[4 + i] ^ kCookie[i];
        }
        at += 4 + (size + 3) / 4 * 4;
    }
    if (type == (kBinding | 0x100) && p.stunWaits && !memcmp(d + 8, p.stunId, 12))
    {
        p.stunWaits = false;
        if (mapped.port)
        {
            if (!p.outside.port)
                Log("co-op: this PC's internet address was found, its port %s by the router", mapped.port == p.port ? "kept" : "changed");
            p.outside = mapped;
        }
    }
}

// ---- the search ----
void SendTo(const Addr& to, const Bytes& b)
{
    if (b.empty())
        return;
    if (!p.blocked)
        Raw(to, b.data(), b.size());
}
void SendSmall(Way& w, const Addr& to, uint8_t what)
{
    const uint8_t m[2] = { 'P', what };
    SendTo(to, Seal(w, m, 2));
}

void FindOwn()
{
    p.own.clear();
    sockaddr_in6 me{};
    int size = sizeof me;
    getsockname(p.s, reinterpret_cast<sockaddr*>(&me), &size);
    const auto add = [&](const sockaddr* at) {
        Addr a;
        a.port = ntohs(me.sin6_port); // (at the same place in both kinds)
        if (at->sa_family == AF_INET)
            a.ip[10] = a.ip[11] = 0xff, memcpy(a.ip + 12, &reinterpret_cast<const sockaddr_in*>(at)->sin_addr, 4);
        else if (at->sa_family == AF_INET6 && p.six)
            memcpy(a.ip, &reinterpret_cast<const sockaddr_in6*>(at)->sin6_addr, 16);
        if (Usable(a) && p.own.size() < 6)
            p.own.push_back(a);
    };
#if GT4_MACOS // (its own name often has no address there)
    ifaddrs* all = nullptr;
    if (getifaddrs(&all) != 0)
        return;
    for (const int family : { AF_INET, AF_INET6 })
        for (const ifaddrs* i = all; i; i = i->ifa_next)
            if (i->ifa_addr && i->ifa_addr->sa_family == family && (i->ifa_flags & IFF_UP))
                add(i->ifa_addr);
    freeifaddrs(all);
#else
    char name[256] = "";
    addrinfo want{}, *got = nullptr;
    want.ai_socktype = SOCK_DGRAM;
    gethostname(name, sizeof name);
    if (getaddrinfo(name, nullptr, &want, &got) != 0)
        return;
    for (const int family : { AF_INET, AF_INET6 }) // (a PC can have more IPv6 ones than there is room for)
        for (const addrinfo* i = got; i; i = i->ai_next)
            if (i->ai_addr->sa_family == family)
                add(i->ai_addr);
    freeaddrinfo(got);
#endif
}

void TellAddresses(int i)
{
    std::string line = "addr " + std::to_string(i) + " ";
    const size_t head = line.size();
    Addr door;
    if (Parse(PortOpened(), door) && Usable(door))
        line += Text(door);
    if (p.outside.port && Usable(p.outside) && !Same(p.outside, door))
        line += (line.size() > head ? "," : "") + Text(p.outside);
    for (const Addr& a : p.own)
        line += (line.size() > head ? "," : "") + Text(a);
    if (line.size() > head && line != p.way[i].told)
        p.way[i].told = line, p.says.push_back({ i, line });
}

void Linked(Way& w, const Addr& a)
{
    w.peer = a;
    if (!w.ready)
        Log("co-op: linked %s", Rank(a) == 0 ? "directly, on the home network" : a.v4() ? "directly" : "directly, by IPv6");
    w.ready = true;
}

void Tend()
{
    const double now = Now();
    if (p.stun.port && now >= p.stunAt) // (also keeps the router's door open while a friend is awaited)
    {
        p.stunAt = now + (p.stunWaits || !p.outside.port ? 500 : 15000);
        Random(p.stunId, 12);
        p.stunWaits = true;
        const Bytes b = Message(kBinding, p.stunId);
        Raw(p.stun, b.data(), b.size());
    }
    for (int i = 0; i < kPathSeats; i++)
    {
        Way& w = p.way[i];
        if (!w.going || w.ready)
            continue;
        TellAddresses(i);
        if (now >= w.probeAt)
        {
            w.probeAt = now + 200;
            for (const Candidate& c : w.found)
                SendSmall(w, c.a, kProbe);
        }
        if (p.host && w.worksAt && now - w.worksAt > 250)
        {
            const Candidate* best = nullptr;
            for (const Candidate& c : w.found)
                if (c.works && (!best || Rank(c.a) < Rank(best->a)))
                    best = &c;
            Linked(w, Addr(best->a));
        }
    }
}

// a message of the other's, unsealed: true when it is the game's
bool Arrived(Way& w, const Addr& from, const uint8_t* d, int n, bool newest)
{
    if (n == 2 && d[0] == 'P')
    {
        auto it = std::find_if(w.found.begin(), w.found.end(), [&](const Candidate& c) { return Same(c.a, from); });
        if (it == w.found.end())
        {
            if (w.found.size() >= 24)
                return false;
            Candidate c;
            c.a = from;
            w.found.push_back(c), it = w.found.end() - 1; // (its router gave it another port for us)
            w.elsewhere = true;
        }
        w.heard = true;
        if (d[1] == kProbe)
            SendSmall(w, from, kAnswer);
        else if (d[1] == kAnswer)
        {
            it->works = w.answered = true;
            if (!w.worksAt)
                w.worksAt = Now();
        }
        return false;
    }
    if (newest && !(w.ready && Same(from, w.peer)))
        Linked(w, from); // the host's choice, or the other's address changed
    return true;
}

void OpenSocket()
{
    p.six = true;
    p.s = socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
    DWORD off = 0;
    sockaddr_in6 six{};
    six.sin6_family = AF_INET6;
    if (p.s == INVALID_SOCKET || setsockopt(p.s, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<const char*>(&off), sizeof off) != 0 ||
        bind(p.s, reinterpret_cast<sockaddr*>(&six), sizeof six) != 0)
    {
        if (p.s != INVALID_SOCKET)
            closesocket(p.s);
        p.six = false;
        p.s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        sockaddr_in four{};
        four.sin_family = AF_INET;
        if (bind(p.s, reinterpret_cast<sockaddr*>(&four), sizeof four) != 0)
            Log("co-op: no socket (%d)", WSAGetLastError());
    }
    u_long nonblocking = 1;
    ioctlsocket(p.s, FIONBIO, &nonblocking);
    DWORD bytes = 0; // (an address with nobody there must not end a receive: SIO_UDP_CONNRESET)
    WSAIoctl(p.s, _WSAIOW(IOC_VENDOR, 12), &off, sizeof off, nullptr, 0, &bytes, nullptr, nullptr);
}
}

void PathOpen(const std::string& stun)
{
    static const bool once = [] { WSADATA wsa; return WSAStartup(MAKEWORD(2, 2), &wsa) == 0; }();
    (void)once;
    const char* e = getenv("GT4_COOP_PATH");
    p.blocked = e && !strcmp(e, "blocked");
    if (p.s == INVALID_SOCKET)
    {
        OpenSocket(), p.outside = {};
        sockaddr_in6 me{};
        int size = sizeof me;
        p.port = getsockname(p.s, reinterpret_cast<sockaddr*>(&me), &size) == 0 ? ntohs(me.sin6_port) : uint16_t(0);
        PortOpen(p.port);
    }
    if (!Parse(stun, p.stun) || (!Usable(p.stun) && !getenv("GT4_COOP_SERVER"))) // (a test's is on this PC)
        p.stun = {}, Log("co-op: the server that tells this PC's internet address was not found");
    p.stunAt = 0;
    FindOwn();
}

void PathGo(int seat, bool host, const std::string& key)
{
    Way& w = p.way[seat];
    p.host = host;
    SetKey(w, key);
    w.found.clear();
    w.ready = false, w.going = true;
    w.probeAt = 0, w.worksAt = 0;
    w.told.clear();
    p.says.erase(std::remove_if(p.says.begin(), p.says.end(), [&](const auto& o) { return o.first == seat; }), p.says.end());
    p.stunAt = 0;
    FindOwn();
}

void PathDrop(int seat)
{
    Way& w = p.way[seat];
    w.going = w.ready = w.heard = w.answered = w.elsewhere = false;
    w.found.clear();
    SetKey(w, "");
}

// Why no link came about, for the log: what kinds of addresses there were, never the addresses themselves (players
// send their logs in, and these are their friends').
void PathWhy(int seat)
{
    const Way& w = p.way[seat];
    const auto kinds = [](const std::vector<Addr>& all) {
        int n[3] = {};
        for (const Addr& a : all)
            n[a.v4() ? (Rank(a) == 0 ? 0 : 2) : 1]++;
        return std::to_string(n[0]) + " home, " + std::to_string(n[1]) + " IPv6, " + std::to_string(n[2]) + " internet";
    };
    std::vector<Addr> theirs, ours = p.own;
    for (const Candidate& c : w.found)
        theirs.push_back(c.a);
    Log("co-op:   this PC: %s; seen from the internet: %s; port opened by the router: %s", kinds(ours).c_str(),
        p.outside.port ? p.outside.port == p.port ? "yes" : "yes, port changed" : "no", PortOpened().empty() ? "no" : "yes");
    Log("co-op:   theirs: %s", kinds(theirs).c_str());
    Log("co-op:   their messages %s%s, answers to ours %s", w.heard ? "came" : "never came", w.elsewhere ? " (from an address they did not tell)" : "",
        w.answered ? "came" : "never came");
}

void PathClose()
{
    PortClose();
    for (int i = 0; i < kPathSeats; i++)
        PathDrop(i);
    p.stun = {};
    p.says.clear();
    if (p.s != INVALID_SOCKET)
        closesocket(p.s), p.s = INVALID_SOCKET;
}

void PathHear(int seat, const std::string& list)
{
    Way& w = p.way[seat];
    if (!w.going)
        return;
    for (size_t at = 0; at < list.size();)
    {
        const size_t end = std::min(list.find(',', at), list.size());
        Candidate c;
        if (Parse(list.substr(at, end - at), c.a) && Usable(c.a) && w.found.size() < 16 &&
            std::none_of(w.found.begin(), w.found.end(), [&](const Candidate& o) { return Same(o.a, c.a); }))
            w.found.push_back(c), w.probeAt = 0;
        at = end + 1;
    }
}
bool PathSays(std::string& line)
{
    if (p.says.empty())
        return false;
    line = p.says.front().second, p.says.pop_front();
    return true;
}
bool PathReady(int seat) { return p.way[seat].ready; }
uintptr_t PathSocket() { return p.s; }
void PathSend(int seat, const void* data, size_t n)
{
    Way& w = p.way[seat];
    if (w.ready)
        SendTo(w.peer, Seal(w, data, n));
}

int PathReceive(int& seat, uint8_t* out, size_t room)
{
    if (p.s == INVALID_SOCKET)
        return 0;
    Tend();
    for (int k = 0; k < 64; k++)
    {
        uint8_t buf[2048];
        sockaddr_in6 from{};
        int len = sizeof from;
        const int n = recvfrom(p.s, reinterpret_cast<char*>(buf), sizeof buf, 0, reinterpret_cast<sockaddr*>(&from), &len);
        if (n < 0)
            return 0;
        Addr a;
        a.port = ntohs(from.sin6_port);
        if (from.sin6_family == AF_INET6)
            memcpy(a.ip, &from.sin6_addr, 16);
        else
            a.ip[10] = a.ip[11] = 0xff, memcpy(a.ip + 12, &reinterpret_cast<sockaddr_in&>(from).sin_addr, 4);
        const uint8_t* d = buf;
        int size = n;
        if (Same(a, p.stun))
        {
            Served(d, n);
            continue;
        }
        else if (p.blocked)
            continue;
        // whose it is: the one at that address, or (a router may give another port) the one whose key opens it
        for (const bool known : { true, false })
            for (seat = 0; seat < kPathSeats; seat++)
            {
                Way& w = p.way[seat];
                if (!w.going || (w.ready && Same(w.peer, a)) != known)
                    continue;
                bool newest = false;
                const int got = Unseal(w, d, size, out, room, newest);
                if (got <= 0)
                    continue;
                if (Arrived(w, a, out, got, newest))
                    return got;
                goto next;
            }
    next:;
    }
    return 0;
}
