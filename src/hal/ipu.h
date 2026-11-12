// The EE's IPU (src/hal/ipu.cpp).
#pragma once

namespace hal
{
// Maps the IPU register and FIFO pages no-access and starts the device: call after the guest
// memory is mapped and before the game runs.
void IpuInit();
}
