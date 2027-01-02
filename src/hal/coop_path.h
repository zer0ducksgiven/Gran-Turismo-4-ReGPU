// The ways between the games in a co-op room (docs/COOP-JOIN-CODES.md): finding each other directly, and every message
// encrypted with that pair's key. The host has one to each guest (by seat, 1 to 5), a guest one to the host (0). All of
// it is called by the link with its lock held (coop_net.cpp).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

constexpr int kPathSeats = 6;

void PathOpen(const std::string& stun); // "1.2.3.4:3478"
void PathGo(int seat, bool host, const std::string& key); // they are in the room: from the start, with this key
void PathDrop(int seat);
void PathClose();
void PathWhy(int seat); // no link: to the log, what was tried
void PathHear(int seat, const std::string& list); // their addresses
bool PathSays(std::string& line); // a line for the room
bool PathReady(int seat);         // they can be sent to
void PathSend(int seat, const void* data, size_t n);
int PathReceive(int& seat, uint8_t* out, size_t room); // the next message of another's game, 0 none
uintptr_t PathSocket();           // to wait on
