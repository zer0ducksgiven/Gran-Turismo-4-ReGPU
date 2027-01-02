// Asks the home router to let the friends' messages in while a co-op session runs (docs/COOP-JOIN-CODES.md): NAT-PMP,
// then UPnP. The port is given back when the session ends. Works on a thread of its own.
#pragma once
#include <cstdint>
#include <string>

void PortOpen(uint16_t port); // this PC's UDP port; one opened before is given back
std::string PortOpened();     // the address the internet reaches it at, "1.2.3.4:5"; "" none (yet)
void PortClose();
void PortQuit();              // the game closes: given back, or a moment waited for it
