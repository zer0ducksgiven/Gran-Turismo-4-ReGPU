#pragma once

// Discord's connection for the game under Wine or Proton (src/host/discord.cpp). Linux Discord listens on a Unix socket
// (discord-ipc-N in the user's runtime folder), not on Windows' named pipe; Wine doesn't join the two, and its Winsock
// (up to Proton 11) has no Unix sockets. Wine does start Linux programs: a few lines of python3, which Proton itself
// needs, find Discord's socket and pass bytes between it and a loopback connection to this process.

#include <cstddef>
#include <string>

// This process runs under Wine or Proton.
bool UnderWine();

class DiscordRelay
{
public:
    ~DiscordRelay() { Close(); }
    // Starts the relay and waits, for as long as it takes, until it has reached Discord. False: it couldn't be started,
    // or it ended. The relay ends with this connection (Close, or this process's end). path: a socket tried alone
    // (empty: wherever Discord puts its own).
    bool Open(const std::string& path);
    void Close();
    bool IsOpen() const { return socket_ != kNone; }
    bool Write(const void* data, size_t size);
    // What has come, up to size bytes: 0 when nothing has (never blocks), -1 when the connection has ended.
    int Read(void* data, size_t size);

private:
    static constexpr size_t kNone = ~size_t(0); // INVALID_SOCKET
    size_t socket_ = kNone;
};
