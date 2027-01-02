// Runs the co-op port opener by itself (tests/coop/run_unit.sh): port_main PORT SECONDS [quit]
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <thread>

#include <winsock2.h>

#include "hal/coop_port.h"

void Log(const char* fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    vprintf(fmt, a), puts("");
    va_end(a);
    fflush(stdout);
}
int main(int, char** v)
{
    WSADATA wsa;
    (void)WSAStartup(MAKEWORD(2, 2), &wsa);
    PortOpen(uint16_t(atoi(v[1])));
    std::this_thread::sleep_for(std::chrono::milliseconds(int(atof(v[2]) * 1000)));
    printf("address [%s]\n", PortOpened().c_str());
    const auto from = std::chrono::steady_clock::now();
    PortQuit();
    printf("quit in %d ms\n", int(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - from).count()));
    return 0;
}
