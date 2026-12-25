// The game's Discord status (src/host/discord.cpp, discord_relay.cpp) without the game: test_discord_relay.py builds this
// and runs it under Proton. discord_status.exe <log file> <seconds>: in the garage for that long.
#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>

#include "host/discord.h"
#include "host/log.h"
#include "host/settings.h"

static FILE* g_log;

void Log(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vfprintf(g_log, fmt, args);
    va_end(args);
    fputc('\n', g_log);
    fflush(g_log);
}

Settings& GetSettings()
{
    static Settings s;
    return s;
}

int main(int argc, char** argv)
{
    if (argc < 3 || !(g_log = fopen(argv[1], "w")))
        return 2;
    PresenceNote("project", "gtmode");
    PresenceNote("page", "GarageRoot");
    Sleep(DWORD(atoi(argv[2])) * 1000);
    return 0;
}
