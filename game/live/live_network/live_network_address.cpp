// live_network_address, native: network addresses (a socket address and whether it is set) of the machines in a
// session (stage 1 game/live/live_network/live_network_address.cpp).

#include <cstring>

#include "core/native.h"
#include "game/live/live_support.h"

namespace detip::native::live {

namespace {

constexpr uint16_t kAfInet = 2;
constexpr uint16_t kGamePort = 1000;

}  // namespace

// liveNetworkAddressInit(addressPtr): *addressPtr becomes a new address from the process heap, not set.
void liveNetworkAddressInit(Ptr<liveNetworkAddress_s>* addressPtr) {
  liveNetworkAddress_s* address = static_cast<liveNetworkAddress_s*>(liveMemAlloc(sizeof(liveNetworkAddress_s)));
  *addressPtr = address;
  address->addressSet = 0;
}
DETIP_NATIVE(sub_822323A0, liveNetworkAddressInit);

// liveNetworkAddressAreEqual(a, b): whether a and b have the same IP address and port.
int32_t liveNetworkAddressAreEqual(const liveNetworkAddress_s* a, const liveNetworkAddress_s* b) {
  for (uint32_t i = 0; i < 4; ++i) {
    if (b->address.address[i] != a->address.address[i]) {
      return 0;
    }
  }
  return b->address.port == a->address.port ? 1 : 0;
}
DETIP_NATIVE(sub_82232400, liveNetworkAddressAreEqual);

// liveNetworkAddressSetAddressFromXboxAddress(address, a, b, xnaddr, sessionKey): address becomes the IP address of
// the machine at xnaddr, in the session of sessionKey, on the game's port. Returns 0. Retail reads the session's id
// with no test of the instance; natively a key with no instance has no id.
int32_t liveNetworkAddressSetAddressFromXboxAddress(liveNetworkAddress_s* address, uint32_t a, uint32_t b, const platform::online::XnAddr_s* xnaddr, uint32_t sessionKey) {
  uint8_t inaddr[4] = {};
  liveSessionInst_s* inst = SessionInst(sessionKey);
  platform::online::XnAddrToInAddr(xnaddr, inst != nullptr ? &inst->info.sessionId : nullptr, inaddr);
  address->address.family = kAfInet;
  address->address.port = kGamePort;
  std::memcpy(address->address.address, inaddr, sizeof(inaddr));
  address->addressSet = 1;
  return 0;
}
DETIP_NATIVE(sub_82232450, liveNetworkAddressSetAddressFromXboxAddress);

}  // namespace detip::native::live
