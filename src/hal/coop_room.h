// The co-op code service (server/coop): this game's place in a room, over a WebSocket.
#pragma once
#include <string>

constexpr const char* kCoopVersion = "5-gt4"; // both games must say the same (coop_net.cpp's g_version)

// what: "host", or "join/CODE". Any room held before is left.
void RoomOpen(const std::string& what);
void RoomSay(const std::string& line);
void RoomLeave();
void RoomQuit(); // the game closes: left, and the goodbye seen off
// The next thing heard: the service's lines (server/coop/src/index.js, its server names as addresses), and
//   error N   the place was refused (HTTP status), 0: the service can't be reached
//   away      the connection to the service was lost and is being made again (then: room ... again)
//   gone      the room no longer exists
bool RoomHear(std::string& line);
