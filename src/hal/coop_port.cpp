// The router's door for co-op (hal/coop_port.h).
//
// Both ways are asked only of the router itself: NAT-PMP goes to the gateway, and a UPnP answer counts only when it comes
// from a home network's address and names a page on that same address. What a router says is read with care: any device
// at home can pose as one.
//
//   GT4_COOP_PORT=off                  asks nothing of the router
//   GT4_COOP_PORT=IP:PMPPORT:SSDPPORT  asks that one (a test: tests/coop/port_test.py)
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#if !GT4_MACOS
#include <iphlpapi.h>
#pragma comment(lib, "iphlpapi.lib")
#endif

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>

#include "hal/coop_port.h"
#include "host/log.h"

namespace
{
using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;

constexpr uint32_t kLease = 3600; // seconds, renewed at half; a game that crashed leaves nothing behind for longer

struct Shared
{
    std::mutex m;
    std::condition_variable wake;
    unsigned run = 0;  // counts the sessions: a thread of an older one gives its port back and ends
    int giving = 0;    // threads that hold a port
    std::string address;
} s;

struct Router
{
    in_addr ip{}, own{};           // the router, and this PC's address towards it
    uint16_t pmp = 5351, ssdp = 1900;
    bool test = false;
    // UPnP
    uint16_t port = 0;
    std::string control, service;
};
struct Mapping
{
    bool pmp = false;
    uint16_t inside = 0, outside = 0;
    uint32_t lease = 0;            // 0: until it is taken back
    in_addr ip{};                  // the internet's side, 0: not told
};

bool Wanted(unsigned run)
{
    std::lock_guard lock(s.m);
    return run == s.run;
}
std::string Text(in_addr a)
{
    char t[32] = "";
    inet_ntop(AF_INET, &a, t, sizeof t);
    return t;
}
bool Home(in_addr a)
{
    const auto* b = reinterpret_cast<const uint8_t*>(&a);
    return b[0] == 10 || (b[0] == 172 && (b[1] & 0xF0) == 16) || (b[0] == 192 && b[1] == 168);
}
bool Public(in_addr a)
{
    const auto* b = reinterpret_cast<const uint8_t*>(&a);
    return b[0] != 0 && b[0] != 127 && b[0] < 224 && !Home(a) && !(b[0] == 169 && b[1] == 254) && !(b[0] == 100 && (b[1] & 0xC0) == 64);
}
bool Ready(SOCKET k, short what, Clock::time_point end)
{
    const auto left = std::chrono::duration_cast<milliseconds>(end - Clock::now()).count();
    WSAPOLLFD f{};
    f.fd = k, f.events = what;
    return left > 0 && WSAPoll(&f, 1, int(left)) > 0;
}
struct Socket
{
    SOCKET k;
    explicit Socket(int type) : k(socket(AF_INET, type, 0))
    {
        u_long on = 1;
        if (k != INVALID_SOCKET)
            ioctlsocket(k, FIONBIO, &on);
    }
    ~Socket() { if (k != INVALID_SOCKET) closesocket(k); }
};
sockaddr_in At(in_addr ip, uint16_t port)
{
    sockaddr_in a{};
    a.sin_family = AF_INET, a.sin_port = htons(port), a.sin_addr = ip;
    return a;
}

bool FindRouter(Router& r)
{
    const char* e = getenv("GT4_COOP_PORT");
    if (e && *e)
    {
        const std::string t = e;
        const size_t a = t.find(':'), b = t.rfind(':');
        if (a == std::string::npos || a == b || inet_pton(AF_INET, t.substr(0, a).c_str(), &r.ip) != 1)
            return false;
        r.pmp = uint16_t(atoi(t.c_str() + a + 1)), r.ssdp = uint16_t(atoi(t.c_str() + b + 1)), r.test = true;
    }
    // this PC's address on the way to the internet (nothing is sent: a UDP connect only picks the way)
    in_addr world{};
    inet_pton(AF_INET, "1.1.1.1", &world);
    Socket k(SOCK_DGRAM);
    sockaddr_in to = At(r.test ? r.ip : world, 53), me{};
    int size = sizeof me;
    if (k.k == INVALID_SOCKET || connect(k.k, reinterpret_cast<sockaddr*>(&to), sizeof to) != 0 || getsockname(k.k, reinterpret_cast<sockaddr*>(&me), &size) != 0)
        return false;
    r.own = me.sin_addr;
    if (r.test)
        return true;
    if (!Home(r.own))
        return false; // (no home router in between, or a VPN's)
#if GT4_MACOS // (the usual place; a wrong guess goes unanswered, and UPnP finds the router by itself)
    r.ip = r.own, reinterpret_cast<uint8_t*>(&r.ip)[3] = 1;
#else
    MIB_IPFORWARDROW way{};
    if (GetBestRoute(world.s_addr, r.own.s_addr, &way) != NO_ERROR)
        return false;
    r.ip.s_addr = way.dwForwardNextHop;
#endif
    return true;
}

// ---- NAT-PMP (RFC 6886) ----
int AskPmp(const Router& r, const uint8_t* q, int n, uint8_t* answer, int want)
{
    Socket k(SOCK_DGRAM);
    sockaddr_in to = At(r.ip, r.pmp);
    if (k.k == INVALID_SOCKET || connect(k.k, reinterpret_cast<sockaddr*>(&to), sizeof to) != 0)
        return -1;
    for (int wait = 250; wait <= 1000; wait *= 2)
    {
        send(k.k, reinterpret_cast<const char*>(q), n, 0);
        const auto end = Clock::now() + milliseconds(wait);
        while (Ready(k.k, POLLIN, end))
        {
            const int got = int(recv(k.k, reinterpret_cast<char*>(answer), size_t(want), 0));
            if (got < 0 && WSAGetLastError() != WSAEWOULDBLOCK)
                return -1; // (nobody there)
            if (got >= 4 && answer[0] == 0 && answer[1] == (q[1] | 0x80))
                return got == want && !answer[2] && !answer[3] ? 0 : 1; // 1: refused
        }
    }
    return -1;
}
bool MapPmp(const Router& r, Mapping& m, uint32_t lease)
{
    uint8_t a[16];
    const uint8_t where[2] = { 0, 0 };
    if (lease && !m.lease)
    {
        if (const int got = AskPmp(r, where, 2, a, 12); got != 0)
            return false;
        memcpy(&m.ip, a + 8, 4);
    }
    const uint16_t out = lease ? (m.outside ? m.outside : m.inside) : 0;
    const uint8_t q[12] = { 0, 1, 0, 0, uint8_t(m.inside >> 8), uint8_t(m.inside), uint8_t(out >> 8), uint8_t(out),
                            uint8_t(lease >> 24), uint8_t(lease >> 16), uint8_t(lease >> 8), uint8_t(lease) };
    if (AskPmp(r, q, 12, a, 16) != 0)
        return false;
    m.pmp = true;
    m.outside = uint16_t(a[10] << 8 | a[11]);
    m.lease = uint32_t(a[12]) << 24 | uint32_t(a[13]) << 16 | uint32_t(a[14]) << 8 | a[15];
    return !lease || (m.outside && m.lease);
}

// ---- UPnP ----
// the text between <tag> and </tag>, from `at` on
std::string Tag(const std::string& x, const char* tag, size_t at = 0)
{
    const std::string open = std::string("<") + tag + ">", close = std::string("</") + tag + ">";
    const size_t a = x.find(open, at), b = a == std::string::npos ? a : x.find(close, a);
    if (b == std::string::npos)
        return "";
    std::string t = x.substr(a + open.size(), b - a - open.size());
    t.erase(0, std::min(t.size(), t.find_first_not_of(" \t\r\n")));
    t.erase(t.find_last_not_of(" \t\r\n") + 1);
    return t;
}
// "http://1.2.3.4:80/path" on this very address
bool OnRouter(const std::string& url, in_addr ip, uint16_t& port, std::string& path)
{
    if (_strnicmp(url.c_str(), "http://", 7))
        return false;
    const size_t slash = std::min(url.find('/', 7), url.size()), colon = url.find(':', 7);
    in_addr a{};
    const size_t end = std::min(slash, colon);
    if (inet_pton(AF_INET, url.substr(7, end - 7).c_str(), &a) != 1 || a.s_addr != ip.s_addr)
        return false;
    const int p = colon < slash ? atoi(url.c_str() + colon + 1) : 80;
    port = uint16_t(p);
    path = slash < url.size() ? url.substr(slash) : "/";
    return p > 0 && p < 65536 && path.size() < 512 && path.find_first_of(" \r\n") == std::string::npos;
}
// the answer's status (0 none) and body
int Http(const Router& r, uint16_t port, const std::string& request, std::string& body)
{
    const auto end = Clock::now() + milliseconds(4000);
    Socket k(SOCK_STREAM);
    sockaddr_in to = At(r.ip, port);
    if (k.k == INVALID_SOCKET)
        return 0;
    if (connect(k.k, reinterpret_cast<sockaddr*>(&to), sizeof to) != 0 && WSAGetLastError() != WSAEWOULDBLOCK && WSAGetLastError() != WSAEINPROGRESS)
        return 0;
    for (size_t at = 0; at < request.size();)
    {
        if (!Ready(k.k, POLLOUT, end))
            return 0;
        const auto n = send(k.k, request.data() + at, int(request.size() - at), 0);
        if (n <= 0 && WSAGetLastError() != WSAEWOULDBLOCK)
            return 0;
        at += n > 0 ? size_t(n) : 0;
    }
    std::string all;
    bool chunks = false;
    size_t head = std::string::npos, length = std::string::npos;
    while (all.size() < 256 * 1024 && Ready(k.k, POLLIN, end))
    {
        char buf[4096];
        const auto n = recv(k.k, buf, sizeof buf, 0);
        if (n == 0 || (n < 0 && WSAGetLastError() != WSAEWOULDBLOCK))
            break;
        if (n > 0)
            all.append(buf, size_t(n));
        if (head == std::string::npos && (head = all.find("\r\n\r\n")) != std::string::npos)
        {
            std::string h = all.substr(0, head);
            for (char& c : h)
                c = char(tolower(uint8_t(c)));
            if (const size_t l = h.find("\r\ncontent-length:"); l != std::string::npos)
                length = size_t(strtoul(h.c_str() + l + 17, nullptr, 10));
            chunks = h.find("\r\ntransfer-encoding: chunked") != std::string::npos;
        }
        if (length != std::string::npos && all.size() >= head + 4 + length)
            break;
    }
    if (head == std::string::npos || all.compare(0, 5, "HTTP/") || all.size() < 12)
        return 0;
    body = all.substr(head + 4);
    if (chunks)
    {
        std::string whole;
        for (size_t at = 0; at < body.size();)
        {
            const size_t line = body.find("\r\n", at), n = size_t(strtoul(body.c_str() + at, nullptr, 16));
            if (line == std::string::npos || !n || n > body.size())
                break;
            whole.append(body, line + 2, n);
            at = line + 2 + n + 2;
        }
        body = whole;
    }
    return atoi(all.c_str() + all.find(' '));
}
std::string HostLine(const Router& r, uint16_t port) { return "Host: " + Text(r.ip) + ":" + std::to_string(port) + "\r\nConnection: close\r\n"; }
int Soap(const Router& r, const char* action, const std::string& args, std::string& answer)
{
    const std::string body = "<?xml version=\"1.0\"?>\r\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
                             "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:" + std::string(action) + " xmlns:u=\"" + r.service + "\">" +
                             args + "</u:" + action + "></s:Body></s:Envelope>\r\n";
    return Http(r, r.port, "POST " + r.control + " HTTP/1.1\r\n" + HostLine(r, r.port) + "Content-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"" +
                r.service + "#" + action + "\"\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body, answer);
}
// the part of its description that opens ports
bool ReadDevice(Router& r, const std::string& x)
{
    for (const char* kind : { "urn:schemas-upnp-org:service:WANIPConnection:2", "urn:schemas-upnp-org:service:WANIPConnection:1",
                              "urn:schemas-upnp-org:service:WANPPPConnection:1" })
        for (size_t at = 0; (at = x.find("<service>", at)) != std::string::npos; at++)
        {
            const std::string one = x.substr(at, std::min(x.find("</service>", at), x.size()) - at);
            std::string url = Tag(one, "controlURL");
            if (Tag(one, "serviceType") != kind || url.empty())
                continue;
            if (!_strnicmp(url.c_str(), "http", 4))
            {
                if (!OnRouter(url, r.ip, r.port, url))
                    continue;
            }
            else if (url[0] != '/')
                url = "/" + url;
            if (url.size() >= 512 || url.find_first_of(" \r\n") != std::string::npos)
                continue;
            r.control = url, r.service = kind;
            return true;
        }
    return false;
}
bool FindUpnp(Router& r, unsigned run)
{
    Socket k(SOCK_DGRAM);
    sockaddr_in me = At(r.own, 0), to = At(r.ip, r.ssdp);
    if (!r.test)
        inet_pton(AF_INET, "239.255.255.250", &to.sin_addr);
    if (k.k == INVALID_SOCKET || bind(k.k, reinterpret_cast<sockaddr*>(&me), sizeof me) != 0)
        return false;
    std::string tried;
    for (int turn = 0; turn < 3 && Wanted(run); turn++)
    {
        for (const char* what : { "urn:schemas-upnp-org:device:InternetGatewayDevice:1", "urn:schemas-upnp-org:device:InternetGatewayDevice:2" })
        {
            const std::string q = std::string("M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\nST: ") + what + "\r\n\r\n";
            sendto(k.k, q.data(), int(q.size()), 0, reinterpret_cast<sockaddr*>(&to), sizeof to);
        }
        const auto end = Clock::now() + milliseconds(1300);
        while (Ready(k.k, POLLIN, end))
        {
            char buf[2048];
            sockaddr_in from{};
            int len = sizeof from;
            const int n = recvfrom(k.k, buf, sizeof buf, 0, reinterpret_cast<sockaddr*>(&from), &len);
            if (n <= 0 || (!r.test && !Home(from.sin_addr)))
                continue;
            const std::string a(buf, size_t(n));
            std::string low = a;
            for (char& c : low)
                c = char(tolower(uint8_t(c)));
            const size_t at = low.find("\r\nlocation:");
            if (at == std::string::npos)
                continue;
            const size_t from1 = a.find_first_not_of(' ', at + 11);
            const std::string url = from1 == std::string::npos ? "" : a.substr(from1, std::min(a.find('\r', from1), a.size()) - from1);
            if (tried.find(url + "\n") != std::string::npos)
                continue;
            tried += url + "\n";
            std::string path, page;
            Router one = r;
            one.ip = from.sin_addr;
            if (OnRouter(url, one.ip, one.port, path) &&
                Http(one, one.port, "GET " + path + " HTTP/1.1\r\n" + HostLine(one, one.port) + "\r\n", page) == 200 && ReadDevice(one, page))
                return r = one, true;
        }
    }
    return false;
}
bool MapUpnp(const Router& r, Mapping& m)
{
    std::string x;
    if (!m.outside && Soap(r, "GetExternalIPAddress", "", x) == 200)
        inet_pton(AF_INET, Tag(x, "NewExternalIPAddress").c_str(), &m.ip);
    uint32_t lease = m.outside ? m.lease : kLease;
    uint16_t out = m.outside ? m.outside : m.inside;
    for (int turn = 0; turn < 5; turn++)
    {
        const int status = Soap(r, "AddPortMapping", "<NewRemoteHost></NewRemoteHost><NewExternalPort>" + std::to_string(out) +
            "</NewExternalPort><NewProtocol>UDP</NewProtocol><NewInternalPort>" + std::to_string(m.inside) + "</NewInternalPort><NewInternalClient>" + Text(r.own) +
            "</NewInternalClient><NewEnabled>1</NewEnabled><NewPortMappingDescription>GT4 ReGPU co-op</NewPortMappingDescription><NewLeaseDuration>" +
            std::to_string(lease) + "</NewLeaseDuration>", x);
        if (status == 200)
            return m.outside = out, m.lease = lease, true;
        const int error = atoi(Tag(x, "errorCode").c_str());
        if (error == 725 && lease) // it only knows ones without an end
            lease = 0;
        else if (error == 718 && !m.outside) // another PC's
            out = uint16_t(49152 + (out * 7919u + 104729u * unsigned(turn + 1)) % 16384);
        else
            return Log("co-op: the router refused to open a port (UPnP, status %d, error %d)", status, error), false;
    }
    return false;
}
void Unmap(const Router& r, Mapping m)
{
    std::string x;
    if (m.pmp)
        MapPmp(r, m, 0);
    else
        Soap(r, "DeletePortMapping", "<NewRemoteHost></NewRemoteHost><NewExternalPort>" + std::to_string(m.outside) + "</NewExternalPort><NewProtocol>UDP</NewProtocol>", x);
}

void Work(unsigned run, uint16_t port)
{
    Router r;
    if (!FindRouter(r))
        return Log("co-op: no home router to open a port on");
    Mapping m;
    m.inside = port;
    {
        std::lock_guard lock(s.m); // (from here on the game waits for it when it closes)
        if (run != s.run)
            return;
        s.giving++;
    }
    bool open = MapPmp(r, m, kLease);
    if (!open && Wanted(run))
    {
        m = {};
        m.inside = port;
        open = FindUpnp(r, run) && Wanted(run) && MapUpnp(r, m);
    }
    if (open)
    {
        const bool reached = Public(m.ip);
        Log("co-op: the router opened a port (%s)%s", m.pmp ? "NAT-PMP" : "UPnP", reached ? "" : ", but it is behind another router itself: no help");
        std::unique_lock lock(s.m);
        if (run == s.run && reached)
            s.address = Text(m.ip) + ":" + std::to_string(m.outside);
        while (run == s.run)
        {
            const auto wait = std::chrono::seconds(m.lease ? std::max(m.lease / 2, 30u) : 3600u);
            if (s.wake.wait_for(lock, wait, [&] { return run != s.run; }))
                break;
            lock.unlock();
            const bool still = m.pmp ? MapPmp(r, m, kLease) : MapUpnp(r, m);
            if (!still)
                Log("co-op: the router did not keep the port open");
            lock.lock();
        }
        lock.unlock();
        Unmap(r, m);
    }
    else if (Wanted(run))
        Log("co-op: the router opens no ports (no NAT-PMP or UPnP)");
    std::lock_guard lock(s.m);
    s.giving--;
    s.wake.notify_all();
}
}

void PortOpen(uint16_t port)
{
    PortClose();
    const char* e = getenv("GT4_COOP_PORT");
    if (!port || (e ? !strcmp(e, "off") : getenv("GT4_COOP_SERVER") != nullptr)) // (a test on one PC leaves the router alone)
        return;
    std::lock_guard lock(s.m);
    std::thread(Work, s.run, port).detach();
}
std::string PortOpened()
{
    std::lock_guard lock(s.m);
    return s.address;
}
void PortClose()
{
    std::lock_guard lock(s.m);
    s.run++;
    s.address.clear();
    s.wake.notify_all();
}
void PortQuit()
{
    PortClose();
    std::unique_lock lock(s.m);
    s.wake.wait_for(lock, milliseconds(1500), [] { return !s.giving; });
}
