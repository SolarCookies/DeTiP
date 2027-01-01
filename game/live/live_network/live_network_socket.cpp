// live_network_socket, native: the game's sockets (stage 1 game/live/live_network/live_network_socket.cpp): UDP, TCP
// and VDP (voice and data), all non blocking.

#include "core/native.h"
#include "game/live/live.h"
#include "game/obj/obj.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kAfInet = 2;
constexpr uint32_t kSockStream = 1;
constexpr uint32_t kSockDgram = 2;
constexpr uint32_t kProtocolTcp = 6;
constexpr uint32_t kProtocolUdp = 17;
constexpr uint32_t kProtocolVdp = 254;
constexpr int32_t kSocketError = -1;

// liveNetworkSocketType_e
constexpr uint32_t kSocketTcp = 1;
constexpr uint32_t kSocketVdp = 2;

}  // namespace

// liveNetworkSocketInit(socket, type, a): a socket of the type (an unknown type keeps the one it has), made non
// blocking. a is not read. Returns 0.
int32_t liveNetworkSocketInit(liveNetworkSocket_s* socket, uint32_t type, uint32_t a) {
  socket->type = type;
  socket->state = 0;
  if (type < kSocketVdp + 1) {
    uint32_t kind = kSockDgram;
    uint32_t protocol = kProtocolUdp;
    if (type == kSocketTcp) {
      kind = kSockStream;
      protocol = kProtocolTcp;
    } else if (type == kSocketVdp) {
      protocol = kProtocolVdp;
    }
    socket->socket = platform::online::SocketCreate(kAfInet, kind, protocol);
  }
  if (platform::online::SocketSetNonBlocking(socket->socket, 1) == kSocketError) {
    platform::online::SocketGetLastError();
  }
  return 0;
}
DETIP_NATIVE(sub_822325A8, liveNetworkSocketInit);

// liveNetworkSocketSelect(socket, readable): *readable becomes whether data waits on the socket (select on a set of
// that one socket, with no wait). Returns 0, or the select error converted to the game's.
int32_t liveNetworkSocketSelect(const liveNetworkSocket_s* socket, int32_t* readable) {
  if (readable == nullptr) {
    return 0;
  }
  const int32_t ready = platform::online::SocketSelectReadable(socket->socket);
  int32_t result = 0;
  if (ready == kSocketError) {
    result = static_cast<int32_t>(obj::objNetSyncCanSync(static_cast<uint32_t>(platform::online::SocketGetLastError())));
  }
  *readable = ready == 1 ? 1 : 0;
  return result;
}
DETIP_NATIVE(sub_82232648, liveNetworkSocketSelect);

}  // namespace detip::native::live
