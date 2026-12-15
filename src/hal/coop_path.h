// The way between two games in a co-op room (docs/COOP-JOIN-CODES.md): finding each other directly or through a
// relay, and every message encrypted with the room's key. All of it is called by the link with its lock held
// (coop_net.cpp).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

void PathOpen(const std::string& stun); // "1.2.3.4:3478"
void PathGo(bool host, const std::string& key); // both are in the room: from the start, with this key
void PathClose();
// the room's lines for it: addr, raddr, relay, norelay, and what follows the word
void PathHear(const std::string& what, const std::string& rest);
bool PathSays(std::string& line); // a line for the room
bool PathReady();                 // the other can be sent to
bool PathRelayed();
const char* PathNoRelay();        // "" or why there is none: full, off, error
void PathRelayOnly(bool on);      // before PathGo: no direct link, so neither player's address is told
void PathSend(const void* data, size_t n);
int PathReceive(uint8_t* out, size_t room); // the next message of the other's game, 0 none
uintptr_t PathSocket();           // to wait on
