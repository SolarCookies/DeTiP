// live_network_nonce, native: the eight random bytes that tell one session or system link game from another (stage 1
// game/live/live_network/live_network_nonce.cpp).

#include <cstring>

#include "core/native.h"
#include "game/live/live.h"

namespace detip::native::live {

// liveNetworkNonceAreEqual(a, b): whether the two nonces hold the same eight bytes (one 64 bit compare on the guest).
int32_t liveNetworkNonceAreEqual(const uint8_t* a, const uint8_t* b) {
  return std::memcmp(a, b, 8) == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82232528, liveNetworkNonceAreEqual);

}  // namespace detip::native::live
