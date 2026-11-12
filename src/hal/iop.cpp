// The IOP side, natively (docs/ARCHITECTURE.md, "HAL").
//
// On the console the EE reaches the I/O processor's modules (file system, CD/DVD, pad, memory
// card, sound) through SIF remote procedure calls: sceSifBindRpc(client, server id) once, then
// sceSifCallRpc(client, function, mode, send, ssize, recv, rsize, end, arg). There is no IOP here:
// the EE-side entry points (src/game/runtime/sif_native.c) call into this file, which answers each
// server's calls with native code (src/hal/iop_*.cpp).
#include "hal/iop.h"

#include <windows.h>

#include <cstring>
#include <map>
#include <mutex>
#include <set>

#include "host/log.h"

namespace
{
std::mutex g_mutex;
std::map<uint32_t, hal::RpcServer> g_servers;
std::map<uint32_t, uint32_t> g_clients; // client struct address -> server id
std::set<uint64_t> g_unknownCalls;
}

namespace hal
{
void RegisterRpcServer(uint32_t sid, RpcServer server)
{
    std::lock_guard lock(g_mutex);
    g_servers[sid] = server;
}

bool BindRpc(uint32_t client, uint32_t sid)
{
    std::lock_guard lock(g_mutex);
    g_clients[client] = sid;
    const bool known = g_servers.count(sid) != 0;
    Log("iop: bind client %08X to server %08X%s", client, sid, known ? "" : " (no native server yet)");
    return true;
}

int CallRpc(uint32_t client, uint32_t fno, uint32_t mode, void* send, uint32_t ssize, void* recv, uint32_t rsize)
{
    RpcServer server = nullptr;
    uint32_t sid = 0;
    {
        std::lock_guard lock(g_mutex);
        auto c = g_clients.find(client);
        if (c != g_clients.end())
        {
            sid = c->second;
            auto s = g_servers.find(sid);
            if (s != g_servers.end())
                server = s->second;
        }
    }
    if (server)
        return server(fno, send, ssize, recv, rsize);
    std::lock_guard lock(g_mutex);
    if (g_unknownCalls.insert((uint64_t(sid) << 32) | fno).second)
        Log("iop: client %08X: call to server %08X function %08X (send %u, recv %u, mode %u) has no native server; answering zeros", client, sid, fno, ssize, rsize,
            mode);
    if (recv && rsize)
        memset(recv, 0, rsize);
    return 0;
}
}

extern "C" int gt4_sif_bind(uint32_t client, uint32_t sid) { return hal::BindRpc(client, sid) ? 0 : -1; }
extern "C" int gt4_sif_call(uint32_t client, uint32_t fno, uint32_t mode, void* send, uint32_t ssize, void* recv, uint32_t rsize)
{
    return hal::CallRpc(client, fno, mode, send, ssize, recv, rsize);
}
