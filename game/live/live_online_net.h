#pragma once

// live_online_net, native: online play through RexLiveless (live_online_net.cpp). The console's network, session and
// invite calls it defines are declared with the rest in live_online_pending.h; these are what the user calls
// (live_online_local.cpp) pass on to it.

#include <cstdint>

namespace detip::native::platform::online {

// A context or property the player set (XUserSetContext, XUserSetProperty: the raw value, a number in its own size or
// a string's characters), advertised with the sessions the game hosts while it is online. Nothing offline.
void AdvertiseContext(uint32_t context, uint32_t value);
void AdvertiseProperty(uint32_t property, uint32_t size, const void* value);

}  // namespace detip::native::platform::online
