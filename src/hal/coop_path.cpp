// The way between two games in a co-op room (hal/coop_path.h).
//
// A datagram between them: "G4CX", a counter (8 bytes), the message encrypted (AES-128-GCM, the counter and the side in
// the nonce), its tag (16). The key is the room's and new with every "go", so a counter never comes twice with a key.
// What is not from the other, or comes a second time, is dropped.
//
// Finding each other: each tells the room its addresses (its own networks', the one a STUN server sees), then both send
// a probe to all of the other's until one is answered. The host picks the nearest that works; the guest answers
// where the host's messages come from. After four seconds without any: a TURN relay for each (RFC 5766), the two
// relays talking to each other, tried as one more address.
//
//   GT4_COOP_PATH=relay     no direct link is tried        GT4_COOP_PATH=blocked   one is, and nothing comes through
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
#include "host/log.h"

namespace
{
using Bytes = std::vector<uint8_t>;
struct Addr
{
    uint8_t ip[16] = {}; // IPv4 as ::ffff:a.b.c.d
    uint16_t port = 0;
    bool relay = false;  // through this game's relay
    bool v4() const { return !memcmp(ip, "\0\0\0\0\0\0\0\0\0\0\xff\xff", 12); }
};
bool Same(const Addr& a, const Addr& b) { return a.port == b.port && a.relay == b.relay && !memcmp(a.ip, b.ip, 16); }
struct Candidate { Addr a; bool works = false; };
struct Request { uint16_t type = 0; uint8_t id[12] = {}; double at = 0; int tries = 0; };

constexpr uint32_t kMagic = 0x58433447; // "G4CX"
constexpr size_t kOver = 4 + 8 + 16;
constexpr uint16_t kChannel = 0x4000;
enum : uint16_t { kBinding = 1, kAllocate = 3, kRefresh = 4, kBind = 9 };
enum : uint8_t { kProbe = 1, kAnswer = 2 };

struct Path
{
    SOCKET s = INVALID_SOCKET;
    bool six = true; // the socket takes IPv6 as well
    bool host = false, going = false, only = false, blocked = false;
    BCRYPT_KEY_HANDLE key = nullptr;
    uint64_t counter = 0, newest = 0;
    uint64_t seen[16] = {}; // of the last 1024 counters
    std::vector<Candidate> found;
    bool ready = false;
    Addr peer;
    double goAt = 0, probeAt = 0, worksAt = 0;
    std::deque<std::string> says;
    std::vector<Addr> own;
    std::string told; // the addresses last told
    // STUN
    Addr stun, outside;
    uint8_t stunId[12] = {};
    double stunAt = 0;
    bool stunWaits = false;
    // TURN
    Addr turn, relayed, theirRelay;
    std::string user, password, realm, nonce;
    uint8_t turnKey[16] = {};
    bool allocated = false, bound = false;
    int stale = 0;
    double askedAt = 0, refreshAt = 0, bindAt = 0;
    std::string noRelay;
    Request request[3]; // allocate, refresh, bind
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
// the nearest first: home network, IPv6, the internet, the relay
int Rank(const Addr& a)
{
    if (a.relay)
        return 9;
    if (!a.v4())
        return (a.ip[0] & 0xFE) == 0xFC ? 0 : 1;
    const uint8_t* b = a.ip + 12;
    return b[0] == 10 || (b[0] == 172 && (b[1] & 0xF0) == 16) || (b[0] == 192 && b[1] == 168) ? 0 : 2;
}

void Raw(const Addr& to, const void* data, size_t n)
{
    if (p.s == INVALID_SOCKET || !to.port)
        return;
    if (p.six)
    {
        sockaddr_in6 a{};
        a.sin6_family = AF_INET6;
        a.sin6_port = htons(to.port);
        memcpy(&a.sin6_addr, to.ip, 16);
        sendto(p.s, static_cast<const char*>(data), int(n), 0, reinterpret_cast<sockaddr*>(&a), sizeof a);
    }
    else if (to.v4())
    {
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_port = htons(to.port);
        memcpy(&a.sin_addr, to.ip + 12, 4);
        sendto(p.s, static_cast<const char*>(data), int(n), 0, reinterpret_cast<sockaddr*>(&a), sizeof a);
    }
}

// ---- the encryption ----
void SetKey(const std::string& hex)
{
    static const BCRYPT_ALG_HANDLE alg = [] {
        BCRYPT_ALG_HANDLE a = nullptr;
        BCryptOpenAlgorithmProvider(&a, BCRYPT_AES_ALGORITHM, nullptr, 0);
        BCryptSetProperty(a, BCRYPT_CHAINING_MODE, reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_GCM)), sizeof BCRYPT_CHAIN_MODE_GCM, 0);
        return a;
    }();
    if (p.key)
        BCryptDestroyKey(p.key), p.key = nullptr;
    uint8_t k[16] = {};
    if (hex.size() != 32)
        return;
    for (size_t i = 0; i < 16; i++)
        k[i] = uint8_t(strtoul(hex.substr(i * 2, 2).c_str(), nullptr, 16));
    BCryptGenerateSymmetricKey(alg, &p.key, nullptr, 0, k, 16, 0);
    p.counter = p.newest = 0;
    memset(p.seen, 0, sizeof p.seen);
}
void Nonce(uint8_t nonce[12], bool host, uint64_t counter)
{
    memset(nonce, 0, 12);
    nonce[0] = host ? 1 : 2;
    memcpy(nonce + 4, &counter, 8);
}
Bytes Seal(const void* data, size_t n)
{
    Bytes out(n + kOver);
    const uint64_t c = ++p.counter;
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
    if (!p.key || BCryptEncrypt(p.key, static_cast<PUCHAR>(const_cast<void*>(data)), ULONG(n), &info, nullptr, 0, out.data() + 12, ULONG(n), &got, 0) != 0)
        out.clear();
    return out;
}
// the message's length, -1: not from the other, or an old one again
int Unseal(const uint8_t* d, int n, uint8_t* out, size_t room, bool& newest)
{
    if (!p.key || n <= int(kOver) || size_t(n) - kOver > room || memcmp(d, &kMagic, 4))
        return -1;
    uint64_t c;
    memcpy(&c, d + 4, 8);
    if (c == 0 || c + 1024 <= p.newest || (c <= p.newest && (p.seen[c / 64 % 16] >> (c % 64) & 1)))
        return -1;
    uint8_t nonce[12];
    Nonce(nonce, !p.host, c);
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
    BCRYPT_INIT_AUTH_MODE_INFO(info);
    info.pbNonce = nonce, info.cbNonce = 12;
    info.pbAuthData = const_cast<uint8_t*>(d), info.cbAuthData = 12;
    info.pbTag = const_cast<uint8_t*>(d) + n - 16, info.cbTag = 16;
    ULONG got = 0;
    if (BCryptDecrypt(p.key, const_cast<uint8_t*>(d) + 12, ULONG(size_t(n) - kOver), &info, nullptr, 0, out, ULONG(room), &got, 0) != 0)
        return -1;
    newest = c > p.newest;
    if (newest)
    {
        if (c - p.newest >= 1024)
            memset(p.seen, 0, sizeof p.seen);
        else
            for (uint64_t i = p.newest + 1; i <= c; i++)
                p.seen[i / 64 % 16] &= ~(1ull << (i % 64));
        p.newest = c;
    }
    p.seen[c / 64 % 16] |= 1ull << (c % 64);
    return int(got);
}

// ---- STUN and TURN ----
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
void Hash(const wchar_t* what, const uint8_t* key, size_t keySize, const void* data, size_t n, uint8_t* out, ULONG size)
{
    BCRYPT_ALG_HANDLE a = nullptr;
    BCRYPT_HASH_HANDLE h = nullptr;
    if (BCryptOpenAlgorithmProvider(&a, what, nullptr, key ? BCRYPT_ALG_HANDLE_HMAC_FLAG : 0) != 0)
        return;
    if (BCryptCreateHash(a, &h, nullptr, 0, const_cast<uint8_t*>(key), ULONG(keySize), 0) == 0)
    {
        BCryptHashData(h, static_cast<PUCHAR>(const_cast<void*>(data)), ULONG(n), 0);
        BCryptFinishHash(h, out, size, 0);
        BCryptDestroyHash(h);
    }
    BCryptCloseAlgorithmProvider(a, 0);
}
// the end of a request: who asks, and the proof
void Sign(Bytes& b)
{
    if (!p.realm.empty())
    {
        Attribute(b, 0x0006, p.user.data(), p.user.size());
        Attribute(b, 0x0014, p.realm.data(), p.realm.size());
        Attribute(b, 0x0015, p.nonce.data(), p.nonce.size());
        Length(b, 24);
        uint8_t mac[20] = {};
        Hash(BCRYPT_SHA1_ALGORITHM, p.turnKey, 16, b.data(), b.size(), mac, 20);
        Attribute(b, 0x0008, mac, 20);
    }
    Length(b);
}
void Life(Bytes& b, unsigned seconds)
{
    const uint8_t life[4] = { 0, 0, uint8_t(seconds >> 8), uint8_t(seconds) };
    Attribute(b, 0x000D, life, 4);
}

void SendRequest(Request& q)
{
    Bytes b = Message(q.type, q.id);
    if (q.type == kAllocate)
    {
        const uint8_t udp[4] = { 17 };
        Attribute(b, 0x0019, udp, 4);
    }
    if (q.type == kBind)
    {
        const uint8_t channel[4] = { kChannel >> 8, kChannel & 0xFF };
        Attribute(b, 0x000C, channel, 4);
        const Addr& a = p.theirRelay;
        uint8_t v[8] = { 0, 1, uint8_t((a.port >> 8) ^ kCookie[0]), uint8_t(a.port ^ kCookie[1]) };
        for (int i = 0; i < 4; i++)
            v[4 + i] = a.ip[12 + i] ^ kCookie[i];
        Attribute(b, 0x0012, v, 8);
    }
    if (q.type == kRefresh)
        Life(b, 600);
    Sign(b);
    q.at = Now() + (200 << std::min(q.tries, 4));
    q.tries++;
    Raw(p.turn, b.data(), b.size());
}
void Ask(uint16_t type)
{
    Request& q = p.request[type == kAllocate ? 0 : type == kRefresh ? 1 : 2];
    q.type = type, q.tries = 0;
    Random(q.id, 12);
    SendRequest(q);
}
void RelayFailed(const std::string& why)
{
    Log("co-op: no relay (%s)", why.c_str());
    p.noRelay = "error";
    for (Request& q : p.request)
        q.type = 0;
    p.allocated = p.bound = false;
    p.turn = {};
}

// a message of the STUN or the TURN server
void Served(const uint8_t* d, int n)
{
    if (n < 20 || int(Get16(d + 2)) + 20 > n || memcmp(d + 4, kCookie, 4))
        return;
    const unsigned type = Get16(d);
    const int end = int(Get16(d + 2)) + 20;
    Addr mapped, relayed;
    int error = 0;
    std::string realm, nonce;
    for (int at = 20; at + 4 <= end;)
    {
        const unsigned a = Get16(d + at);
        const int size = int(Get16(d + at + 2));
        const uint8_t* v = d + at + 4;
        if (at + 4 + size > end)
            return;
        if ((a == 0x0020 || a == 0x0016) && size >= 8 && v[1] == 1)
        {
            Addr& to = a == 0x0020 ? mapped : relayed;
            to.port = uint16_t(Get16(v + 2) ^ 0x2112);
            to.ip[10] = to.ip[11] = 0xff;
            for (int i = 0; i < 4; i++)
                to.ip[12 + i] = v[4 + i] ^ kCookie[i];
        }
        else if (a == 0x0009 && size >= 4)
            error = v[2] * 100 + v[3];
        else if (a == 0x0014)
            realm.assign(reinterpret_cast<const char*>(v), size_t(size));
        else if (a == 0x0015)
            nonce.assign(reinterpret_cast<const char*>(v), size_t(size));
        at += 4 + (size + 3) / 4 * 4;
    }
    if (type == (kBinding | 0x100) && p.stunWaits && !memcmp(d + 8, p.stunId, 12))
    {
        p.stunWaits = false;
        if (mapped.port)
            p.outside = mapped;
        return;
    }
    const bool good = (type & 0x110) == 0x100;
    for (Request& q : p.request)
    {
        if (!q.type || memcmp(d + 8, q.id, 12) || (type & ~0x110u) != q.type)
            continue;
        const uint16_t what = q.type;
        q.type = 0;
        if (!good && !nonce.empty() && ((error == 401 && p.realm.empty()) || error == 438) && p.stale++ < 5)
        {
            if (!realm.empty())
                p.realm = realm;
            p.nonce = nonce;
            const std::string s = p.user + ":" + p.realm + ":" + p.password;
            Hash(BCRYPT_MD5_ALGORITHM, nullptr, 0, s.data(), s.size(), p.turnKey, 16);
            return Ask(what);
        }
        if (!good)
            return RelayFailed("its server's error " + std::to_string(error));
        p.stale = 0;
        const double now = Now();
        if (what == kAllocate && relayed.port)
        {
            p.allocated = true, p.relayed = relayed, p.refreshAt = now + 240000;
            p.says.push_back("raddr " + Text(relayed));
            Log("co-op: this game has a relay");
        }
        else if (what == kRefresh)
            p.refreshAt = now + 240000;
        else if (what == kBind)
        {
            p.bindAt = now + 240000;
            if (!p.bound)
            {
                p.bound = true;
                Candidate c;
                c.a = p.theirRelay;
                c.a.relay = true;
                p.found.push_back(c);
                p.probeAt = 0;
            }
        }
        return;
    }
}

// ---- the search ----
void SendTo(const Addr& to, const Bytes& b)
{
    if (b.empty())
        return;
    if (!to.relay)
    {
        if (!p.blocked)
            Raw(to, b.data(), b.size());
        return;
    }
    Bytes c;
    Put16(c, kChannel), Put16(c, unsigned(b.size()));
    c.insert(c.end(), b.begin(), b.end());
    Raw(p.turn, c.data(), c.size());
}
void SendSmall(const Addr& to, uint8_t what)
{
    const uint8_t m[2] = { 'P', what };
    SendTo(to, Seal(m, 2));
}

void FindOwn()
{
    p.own.clear();
    char name[256] = "";
    addrinfo want{}, *got = nullptr;
    want.ai_socktype = SOCK_DGRAM;
    gethostname(name, sizeof name);
    if (getaddrinfo(name, nullptr, &want, &got) != 0)
        return;
    sockaddr_in6 me{};
    int size = sizeof me;
    getsockname(p.s, reinterpret_cast<sockaddr*>(&me), &size);
    for (const addrinfo* i = got; i; i = i->ai_next)
    {
        Addr a;
        a.port = ntohs(me.sin6_port); // (at the same place in both kinds)
        if (i->ai_family == AF_INET)
            a.ip[10] = a.ip[11] = 0xff, memcpy(a.ip + 12, &reinterpret_cast<sockaddr_in*>(i->ai_addr)->sin_addr, 4);
        else if (i->ai_family == AF_INET6 && p.six)
            memcpy(a.ip, &reinterpret_cast<sockaddr_in6*>(i->ai_addr)->sin6_addr, 16);
        if (Usable(a) && p.own.size() < 6)
            p.own.push_back(a);
    }
    freeaddrinfo(got);
}

void TellAddresses()
{
    std::string line = "addr ";
    if (p.outside.port && Usable(p.outside))
        line += Text(p.outside);
    for (const Addr& a : p.own)
        line += (line.size() > 5 ? "," : "") + Text(a);
    if (line.size() > 5 && line != p.told)
        p.told = line, p.says.push_back(line);
}

void Linked(const Addr& a)
{
    p.peer = a;
    if (!p.ready)
        Log("co-op: linked %s", a.relay ? "through the relay" : Rank(a) == 0 ? "directly, on the home network" : "directly");
    p.ready = true;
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
    for (Request& q : p.request)
        if (q.type && now >= q.at)
        {
            if (q.tries < 8)
                SendRequest(q);
            else
                return RelayFailed("no answer");
        }
    if (p.allocated && now >= p.refreshAt)
        p.refreshAt = now + 60000, Ask(kRefresh);
    if (p.allocated && p.theirRelay.port && now >= p.bindAt)
        p.bindAt = now + 60000, Ask(kBind);
    if (!p.going || p.ready)
        return;
    if (!p.only)
        TellAddresses();
    if (now >= p.probeAt)
    {
        p.probeAt = now + 200;
        for (const Candidate& c : p.found)
            SendSmall(c.a, kProbe);
    }
    if (p.host && p.worksAt && now - p.worksAt > 250)
    {
        const Candidate* best = nullptr;
        for (const Candidate& c : p.found)
            if (c.works && (!best || Rank(c.a) < Rank(best->a)))
                best = &c;
        return Linked(Addr(best->a));
    }
    if (!p.turn.port && p.noRelay.empty() && now - p.goAt > (p.only ? 0 : 4000) && now - p.askedAt > 3000)
        p.askedAt = now, p.says.push_back("relay");
}

// a message of the other's, unsealed: true when it is the game's
bool Arrived(const Addr& from, const uint8_t* d, int n, bool newest)
{
    if (n == 2 && d[0] == 'P')
    {
        auto it = std::find_if(p.found.begin(), p.found.end(), [&](const Candidate& c) { return Same(c.a, from); });
        if (it == p.found.end())
        {
            if (p.found.size() >= 24)
                return false;
            Candidate c;
            c.a = from;
            p.found.push_back(c), it = p.found.end() - 1; // (its router gave it another port for us)
        }
        if (d[1] == kProbe)
            SendSmall(from, kAnswer);
        else if (d[1] == kAnswer)
        {
            it->works = true;
            if (!p.worksAt)
                p.worksAt = Now();
        }
        return false;
    }
    if (newest && !(p.ready && Same(from, p.peer)))
        Linked(from); // the host's choice, or the other's address changed
    return true;
}

void EndRelay()
{
    if (p.allocated) // (given back at once)
    {
        uint8_t id[12];
        Random(id, 12);
        Bytes b = Message(kRefresh, id);
        Life(b, 0);
        Sign(b);
        Raw(p.turn, b.data(), b.size());
    }
    for (Request& q : p.request)
        q.type = 0;
    p.allocated = p.bound = false;
    p.turn = {}, p.relayed = {}, p.theirRelay = {};
    p.realm.clear(), p.nonce.clear(), p.noRelay.clear();
    p.stale = 0;
    p.askedAt = p.bindAt = 0;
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
    if (e && !strcmp(e, "relay"))
        p.only = true;
    if (p.s == INVALID_SOCKET)
        OpenSocket(), p.outside = {};
    if (!Parse(stun, p.stun) || (!Usable(p.stun) && !getenv("GT4_COOP_SERVER"))) // (a test's is on this PC)
        p.stun = {};
    p.stunAt = 0;
    FindOwn();
}

void PathGo(bool host, const std::string& key)
{
    EndRelay();
    p.host = host;
    SetKey(key);
    p.found.clear();
    p.ready = false, p.going = true;
    p.goAt = Now(), p.probeAt = 0, p.worksAt = 0;
    p.told.clear(), p.says.clear();
    p.stunAt = 0;
    FindOwn();
}

void PathClose()
{
    EndRelay();
    p.going = p.ready = false;
    p.stun = {};
    p.says.clear(), p.found.clear();
    SetKey("");
    if (p.s != INVALID_SOCKET)
        closesocket(p.s), p.s = INVALID_SOCKET;
}

void PathHear(const std::string& what, const std::string& rest)
{
    if (!p.going)
        return;
    if (what == "addr" && !p.only)
    {
        for (size_t at = 0; at < rest.size();)
        {
            const size_t end = std::min(rest.find(',', at), rest.size());
            Candidate c;
            if (Parse(rest.substr(at, end - at), c.a) && Usable(c.a) && p.found.size() < 16 &&
                std::none_of(p.found.begin(), p.found.end(), [&](const Candidate& o) { return Same(o.a, c.a); }))
                p.found.push_back(c), p.probeAt = 0;
            at = end + 1;
        }
    }
    else if (what == "raddr")
    {
        Addr a;
        if (Parse(rest, a) && a.v4())
            p.theirRelay = a, p.bindAt = 0;
    }
    else if (what == "norelay")
    {
        Log("co-op: no relay (%s)", rest.c_str());
        p.noRelay = rest.empty() ? "error" : rest;
    }
    else if (what == "relay" && !p.allocated)
    {
        const size_t a = rest.find(' '), b = rest.find(' ', a + 1), c = rest.find(' ', b + 1);
        if (a == std::string::npos || b == std::string::npos)
            return;
        const Addr theirs = p.theirRelay;
        EndRelay();
        p.theirRelay = theirs;
        if (!Parse(rest.substr(0, a), p.turn))
            return RelayFailed("its address");
        p.user = rest.substr(a + 1, b - a - 1), p.password = rest.substr(b + 1, c == std::string::npos ? c : c - b - 1);
        Ask(kAllocate);
    }
}
bool PathSays(std::string& line)
{
    if (p.says.empty())
        return false;
    line = p.says.front(), p.says.pop_front();
    return true;
}
bool PathReady() { return p.ready; }
bool PathRelayed() { return p.ready && p.peer.relay; }
const char* PathNoRelay() { return p.noRelay.c_str(); }
void PathRelayOnly(bool on) { p.only = on; }
uintptr_t PathSocket() { return p.s; }
void PathSend(const void* data, size_t n)
{
    if (p.ready)
        SendTo(p.peer, Seal(data, n));
}

int PathReceive(uint8_t* out, size_t room)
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
        if (Same(a, p.stun) || (p.turn.port && Same(a, p.turn)))
        {
            if (n < 4)
                continue;
            if (d[0] < 4)
            {
                Served(d, n);
                continue;
            }
            if (!p.bound || Get16(d) != kChannel || int(Get16(d + 2)) + 4 > n)
                continue;
            size = int(Get16(d + 2)), d += 4;
            a = p.theirRelay, a.relay = true;
        }
        else if (p.blocked || p.only)
            continue;
        bool newest = false;
        const int got = Unseal(d, size, out, room, newest);
        if (got > 0 && Arrived(a, out, got, newest))
            return got;
    }
    return 0;
}
