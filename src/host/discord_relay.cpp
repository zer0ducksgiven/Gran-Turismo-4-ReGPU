#include "discord_relay.h"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "log.h"

namespace
{
// The Linux side: python3 -c <this> <port> <token> [a socket's path, tried alone]. It connects back, says the token, looks for Discord every 5 s until
// it is there, says "+", and from then on passes everything both ways until either side ends.
// Where Discord's socket is: the runtime folder (Wine 11 keeps XDG_RUNTIME_DIR to itself: /run/user/<uid> then), else
// TMPDIR or /tmp; in them as it is, or in a Flatpak's or Snap's own folder.
// (No double quotes or backslashes in it: it goes through a Windows command line.)
const char kRelay[] = R"PY(
import glob, os, select, socket, sys
game = socket.create_connection(('127.0.0.1', int(sys.argv[1])), 10)
game.settimeout(None)
game.sendall(sys.argv[2].encode())
def paths():
    if sys.argv[3:]:
        return sys.argv[3:]
    bases = [os.environ.get('XDG_RUNTIME_DIR'), '/run/user/%d' % os.getuid(), os.environ.get('TMPDIR'), '/tmp']
    subs = ['', 'app/*/', '.flatpak/*/xdg-run/', 'snap.*/']
    return [p for b in bases if b and b[0] == '/' for s in subs
            for p in sorted(glob.glob(glob.escape(b) + '/' + s + 'discord-ipc-[0-9]'))]
def find():
    for path in paths():
        s = socket.socket(socket.AF_UNIX)
        try:
            s.connect(path)
            return s
        except OSError:
            s.close()
discord = find()
while not discord:
    if select.select([game], [], [], 5)[0]:
        sys.exit()
    discord = find()
game.sendall(b'+')
other = {game: discord, discord: game}
while True:
    for s in select.select([game, discord], [], [])[0]:
        try:
            data = s.recv(65536)
            other[s].sendall(data)
        except OSError:
            data = b''
        if not data:
            sys.exit()
)PY";

std::string Token()
{
    unsigned char raw[16];
    if (BCryptGenRandom(nullptr, raw, sizeof raw, BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
        return "";
    std::string t;
    for (const unsigned char c : raw)
    {
        char h[3];
        snprintf(h, sizeof h, "%02x", c);
        t += h;
    }
    return t;
}

bool Launch(int port, const std::string& token, const std::string& path)
{
    // (without Proton's libraries, which python3 isn't built for; -I: nothing from the game's folder or PYTHON*)
    std::string command = std::string("env -u LD_LIBRARY_PATH -u LD_PRELOAD python3 -I -c \"") + kRelay + "\" " +
                          std::to_string(port) + " " + token + (path.empty() ? "" : " \"" + path + "\"");
    STARTUPINFOA start{};
    start.cb = sizeof start;
    PROCESS_INFORMATION made{};
    if (!CreateProcessA("\\\\?\\unix\\usr\\bin\\env", &command[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &start, &made))
        return false;
    if (made.hProcess) // (Wine gives a Linux program's as null, or as one that has ended)
        CloseHandle(made.hProcess);
    if (made.hThread)
        CloseHandle(made.hThread);
    return true;
}

bool Readable(SOCKET s, long ms)
{
    fd_set set;
    FD_ZERO(&set);
    FD_SET(s, &set);
    timeval t{ ms / 1000, (ms % 1000) * 1000 };
    return select(0, &set, nullptr, nullptr, &t) > 0;
}
}

bool UnderWine()
{
    static const bool wine = [] {
        const HMODULE ntdll = GetModuleHandleA("ntdll.dll");
        return ntdll && GetProcAddress(ntdll, "wine_get_version");
    }();
    return wine;
}

bool DiscordRelay::Open(const std::string& path)
{
    Close();
    static const bool winsock = [] { WSADATA d; return WSAStartup(MAKEWORD(2, 2), &d) == 0; }();
    const std::string token = Token();
    if (!winsock || token.empty())
        return false;
    const SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET)
        return false;
    sockaddr_in at{};
    at.sin_family = AF_INET;
    at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int size = sizeof at;
    SOCKET relay = INVALID_SOCKET;
    if (bind(listener, reinterpret_cast<sockaddr*>(&at), size) == 0 && listen(listener, 4) == 0 &&
        getsockname(listener, reinterpret_cast<sockaddr*>(&at), &size) == 0 && Launch(ntohs(at.sin_port), token, path))
    {
        const ULONGLONG until = GetTickCount64() + 10000;
        for (ULONGLONG now; relay == INVALID_SOCKET && (now = GetTickCount64()) < until && Readable(listener, long(until - now));)
        {
            const SOCKET s = accept(listener, nullptr, nullptr);
            if (s == INVALID_SOCKET)
                break;
            std::string said; // (only the relay knows the token: whatever else connects is sent away)
            char c;
            while (said.size() < token.size() && Readable(s, 2000) && recv(s, &c, 1, 0) == 1)
                said += c;
            if (said == token)
                relay = s;
            else
                closesocket(s);
        }
    }
    closesocket(listener);
    if (relay == INVALID_SOCKET)
    {
        LOG_ONCE("discord: status off: Linux Discord is reached through python3, which didn't start");
        return false;
    }
    LOG_ONCE("discord: under Wine or Proton: looking for Linux Discord");
    char ready = 0;
    if (recv(relay, &ready, 1, 0) != 1 || ready != '+')
    {
        closesocket(relay);
        return false;
    }
    socket_ = relay;
    return true;
}

void DiscordRelay::Close()
{
    if (IsOpen())
        closesocket(SOCKET(socket_));
    socket_ = kNone;
}

bool DiscordRelay::Write(const void* data, size_t size)
{
    const char* p = static_cast<const char*>(data);
    while (size)
    {
        const int n = send(SOCKET(socket_), p, int(std::min<size_t>(size, 65536)), 0);
        if (n <= 0)
            return false;
        p += n, size -= size_t(n);
    }
    return true;
}

int DiscordRelay::Read(void* data, size_t size)
{
    if (!Readable(SOCKET(socket_), 0))
        return 0;
    const int n = recv(SOCKET(socket_), static_cast<char*>(data), int(size), 0);
    return n > 0 ? n : -1;
}
