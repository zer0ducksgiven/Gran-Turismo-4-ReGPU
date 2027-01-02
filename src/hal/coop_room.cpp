// The co-op code service's client (hal/coop_room.h): WinHTTP, one thread that listens and one that talks, so nothing of
// the game ever waits for it.
//   GT4_COOP_SERVER=http://127.0.0.1:8799   another service (tests)
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <winhttp.h>

#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <sstream>
#include <thread>
#include <vector>

#include "hal/coop_port.h"
#include "hal/coop_room.h"
#include "host/log.h"

#pragma comment(lib, "winhttp.lib")

namespace
{
constexpr const char* kServer = "https://gt4-coop.fm2-reports.workers.dev";

struct Room
{
    std::mutex m;
    std::condition_variable wake;
    unsigned run = 0; // counts the rooms opened: a thread of an older one ends
    HINTERNET session = nullptr, connect = nullptr, request = nullptr, socket = nullptr;
    std::deque<std::string> say, heard;
    std::string code, token;
    bool talker = false;
    unsigned deaf = 0; // the last run whose socket has ended
    int leaving = 0;   // goodbyes on their way
} r;

std::wstring Wide(const std::string& s) { return std::wstring(s.begin(), s.end()); } // (plain ASCII)

// (r.m held) ends whatever waits on them
void CloseAll()
{
    for (HINTERNET* h : { &r.socket, &r.request, &r.connect, &r.session })
        if (*h)
            WinHttpCloseHandle(*h), *h = nullptr;
}

// 101 connected, another HTTP status: refused, 0 no answer, -1 no longer wanted
int Connect(unsigned run, const std::string& path)
{
    const char* e = getenv("GT4_COOP_SERVER");
    const std::wstring url = Wide((e && *e ? e : kServer) + path);
    URL_COMPONENTS u{ sizeof u };
    wchar_t host[256] = {}, rest[512] = {};
    u.lpszHostName = host, u.dwHostNameLength = 256, u.lpszUrlPath = rest, u.dwUrlPathLength = 512;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u))
        return 0;
    HINTERNET session = WinHttpOpen(L"GT4ReGPU-coop", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
    if (!session)
        return 0;
    WinHttpSetTimeouts(session, 8000, 8000, 8000, 10000);
    HINTERNET request = nullptr;
    {
        std::lock_guard lock(r.m);
        if (run != r.run)
            return WinHttpCloseHandle(session), -1;
        CloseAll();
        r.session = session;
        r.connect = WinHttpConnect(session, host, u.nPort, 0);
        if (r.connect)
            r.request = WinHttpOpenRequest(r.connect, L"GET", rest, nullptr, nullptr, nullptr, u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
        request = r.request;
    }
    if (!request || !WinHttpSetOption(request, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0) || !WinHttpSendRequest(request, nullptr, 0, nullptr, 0, 0, 0) ||
        !WinHttpReceiveResponse(request, nullptr))
    {
        Log("co-op: the code service does not answer (%lu)", GetLastError());
        return 0;
    }
    DWORD status = 0, size = sizeof status;
    WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr);
    if (status != 101)
        return int(status);
    std::lock_guard lock(r.m);
    if (run != r.run)
        return -1;
    r.socket = WinHttpWebSocketCompleteUpgrade(request, 0);
    if (!r.socket)
        return 0;
    DWORD none = 0; // (without it a receive ends after the timeout above)
    WinHttpSetOption(r.socket, WINHTTP_OPTION_RECEIVE_TIMEOUT, &none, sizeof none);
    DWORD alive = 25000;
    WinHttpSetOption(r.socket, WINHTTP_OPTION_WEB_SOCKET_KEEPALIVE_INTERVAL, &alive, sizeof alive);
    r.wake.notify_all();
    return 101;
}

// "name:port" as "1.2.3.4:port"
std::string Resolve(const std::string& server)
{
    const size_t at = server.rfind(':');
    if (at == std::string::npos)
        return server;
    addrinfo want{}, *got = nullptr;
    want.ai_family = AF_INET;
    want.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(server.substr(0, at).c_str(), nullptr, &want, &got) != 0 || !got)
        return "0.0.0.0" + server.substr(at);
    char text[64] = "";
    inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(got->ai_addr)->sin_addr, text, sizeof text);
    freeaddrinfo(got);
    return text + server.substr(at);
}

void Hear(unsigned run, std::string line)
{
    std::istringstream in(line);
    std::vector<std::string> w;
    for (std::string t; in >> t;)
        w.push_back(t);
    if (w.empty())
        return;
    if (w[0] == "room" && w.size() >= 6)
    {
        {
            std::lock_guard lock(r.m);
            if (run == r.run)
                r.code = w[1], r.token = w[2];
        }
        line = w[0] + " " + w[1] + " - " + w[3] + " " + Resolve(w[4]) + " " + w[5]; // (the token stays here)
    }
    std::lock_guard lock(r.m);
    if (run == r.run && r.heard.size() < 256)
        r.heard.push_back(line);
}

void Listen(unsigned run, std::string what)
{
    WSADATA wsa;
    (void)WSAStartup(MAKEWORD(2, 2), &wsa);
    std::string path = "/v2/" + what + "?v=" + kCoopVersion;
    bool in = false, away = false;
    ULONGLONG lostAt = 0;
    DWORD pause = 1000;
    for (;;)
    {
        const int status = Connect(run, path);
        if (status == -1)
            return;
        if (status == 101)
        {
            in = true, away = false, pause = 1000;
            HINTERNET s;
            {
                std::lock_guard lock(r.m);
                if (run != r.run)
                    return;
                s = r.socket;
            }
            std::string line;
            for (;;)
            {
                char buf[1024];
                DWORD got = 0;
                WINHTTP_WEB_SOCKET_BUFFER_TYPE type{};
                if (WinHttpWebSocketReceive(s, buf, sizeof buf, &got, &type) != NO_ERROR || type == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE)
                    break;
                line.append(buf, got);
                if (line.size() > 4096)
                    break;
                if (type == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE)
                    Hear(run, line), line.clear();
            }
            {
                std::lock_guard lock(r.m);
                r.deaf = run;
            }
            r.wake.notify_all();
        }
        else if (!in)
            return Hear(run, "error " + std::to_string(status));
        else if (status == 404)
            return Hear(run, "gone");
        {
            std::lock_guard lock(r.m);
            if (run != r.run)
                return;
            CloseAll();
            if (r.token.empty())
                return r.heard.push_back("error 0");
            path = "/v2/back/" + r.code + "?token=" + r.token;
        }
        if (!away)
            away = true, lostAt = GetTickCount64(), Hear(run, "away");
        if (GetTickCount64() - lostAt > 10 * 60 * 1000)
            return Hear(run, "gone");
        Sleep(pause);
        pause = pause < 8000 ? pause * 2 : 8000;
    }
}

void Talk()
{
    for (;;)
    {
        std::string line;
        HINTERNET s;
        {
            std::unique_lock lock(r.m);
            r.wake.wait(lock, [] { return r.socket && !r.say.empty(); });
            line = r.say.front(), r.say.pop_front();
            s = r.socket;
        }
        (void)WinHttpWebSocketSend(s, WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, line.data(), DWORD(line.size()));
    }
}

// The goodbye, on a thread of its own with the connection it was handed: closed at once, the service could lose it, and
// the other player would wait ten minutes for this one to come back.
void Goodbye(unsigned run, HINTERNET socket, HINTERNET request, HINTERNET connect, HINTERNET session)
{
    char bye[] = "bye";
    for (int i = 0; i < 10 && WinHttpWebSocketSend(socket, WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, bye, 3) == ERROR_INVALID_OPERATION; i++)
        Sleep(20); // (the talker was in the middle of a line)
    std::unique_lock lock(r.m);
    r.wake.wait_for(lock, std::chrono::milliseconds(1500), [&] { return r.deaf == run; }); // the service closes its end
    for (HINTERNET h : { socket, request, connect, session })
        WinHttpCloseHandle(h);
    r.leaving--;
    r.wake.notify_all();
}
}

void RoomOpen(const std::string& what)
{
    std::lock_guard lock(r.m);
    const unsigned run = ++r.run;
    CloseAll();
    r.say.clear(), r.heard.clear();
    r.code.clear(), r.token.clear();
    if (!r.talker)
        r.talker = true, std::thread(Talk).detach();
    std::thread(Listen, run, what).detach();
}

void RoomSay(const std::string& line)
{
    std::lock_guard lock(r.m);
    if (r.say.size() < 64)
        r.say.push_back(line);
    r.wake.notify_all();
}

void RoomLeave()
{
    std::lock_guard lock(r.m);
    r.heard.clear(), r.say.clear();
    if (r.socket)
    {
        r.leaving++;
        std::thread(Goodbye, r.run, r.socket, r.request, r.connect, r.session).detach();
        r.socket = r.request = r.connect = r.session = nullptr;
    }
    r.run++;
    CloseAll();
}

void RoomQuit()
{
    PortClose(); // (given back while the goodbye is on its way)
    RoomLeave();
    std::unique_lock lock(r.m);
    r.wake.wait_for(lock, std::chrono::milliseconds(1500), [] { return !r.leaving; });
    lock.unlock();
    PortQuit();
}

bool RoomHear(std::string& line)
{
    std::lock_guard lock(r.m);
    if (r.heard.empty())
        return false;
    line = r.heard.front(), r.heard.pop_front();
    return true;
}
