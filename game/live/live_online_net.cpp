// live_online_net, native: the console's network calls (live_online_pending.h): XNet and Winsock, the quality of
// service probes, the Xbox Live sessions and invites, and the user lists and string checks, for online play through
// RexLiveless (platform_guide.h, net and sessions).
//
// Online is the player signed in to Live (platform_online.h GetSignInState): the network is up with a cable in, the
// game's sockets are RexLiveless's (peers reached directly or through its server's relay), and its sessions are
// published to and found on the server under the program's own title id, so only other copies of it find them.
//
// System Link without an account (the setting online.system_link, on by default) brings the network up without Live:
// the cable, the addresses and the sockets work, so System Link games are found and joined on this PC, the same router
// or a VPN's virtual LAN; the Live calls stay offline.
//
// Offline (no Live service or sign in, and System Link off) every call answers as it did before online play existed:
// the network is down (no cable, no NAT), a socket call does nothing and succeeds, nothing is found. That is what the
// recorded runs were made with (a recording made before the System Link setting replays with it off), so they replay
// the same.
//
// The session calls wait on the server. Given an AsyncResult_s they answer ERROR_IO_PENDING at once and end it from a
// worker thread when the server has answered, as the console's did; without one they wait.

#include "game/live/live_online_net.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>
#include <optional>
#include <random>
#include <thread>
#include <unordered_set>
#include <utility>
#include <vector>

#include "game/live/live_online_pending.h"
#include "game/obj/obj_id_pending.h"
#include "platform/platform_files.h"
#include "platform/platform_guide.h"
#include "platform/platform_log.h"
#include "platform/platform_online.h"

namespace detip::native::platform::online {

namespace {

namespace net = guide::net;
namespace sessions = guide::sessions;

constexpr uint32_t kErrorSuccess = 0;
constexpr uint32_t kErrorIoPending = 997;          // ERROR_IO_PENDING
constexpr uint32_t kErrorInsufficientBuffer = 122;  // ERROR_INSUFFICIENT_BUFFER
constexpr uint32_t kErrorFunctionFailed = 1627;     // ERROR_FUNCTION_FAILED
constexpr int32_t kSocketError = -1;                // SOCKET_ERROR
constexpr Socket kInvalidSocket = 0xFFFFFFFFu;      // INVALID_SOCKET
constexpr int32_t kWsaEInval = 10022;               // WSAEINVAL

constexpr uint32_t kSocketTypeStream = 1;           // SOCK_STREAM; the rest are datagrams (VDP is UDP underneath)
constexpr uint32_t kQosListenSetData = 0x04;        // XNET_QOS_LISTEN_SET_DATA
constexpr uint32_t kSessionCreateHost = 0x01;       // XSESSION_CREATE_HOST

// XUSER_DATA's types (the high four bits of a property's id).
constexpr uint8_t kDataInt32 = 1;
constexpr uint8_t kDataUnicode = 4;
constexpr uint8_t kDataFloat = 5;
constexpr uint8_t kDataBinary = 6;

// The player is signed in to Live, so the network and Live are up.
bool Online() {
  return GetSignInState(0) == SignInState::kSignedInOnline;
}

// The network is up: signed in to Live, or System Link on without an account (the setting online.system_link). The
// network calls (the cable, the NAT, addresses, keys, QoS and sockets) follow it; the Live calls (sessions, invites,
// user lists) follow Online.
bool NetworkUp() {
  return Online() || GetSystemLinkXuid() != 0;
}

// An async call ended with a result, which it answers too.
uint32_t Finish(AsyncResult_s* async, uint32_t result) {
  if (async != nullptr) {
    async->internalHigh = 0;
    async->extendedError = result;
    std::atomic_ref<uint32_t>(async->internalLow).store(result, std::memory_order_release);
  }
  return result;
}

// Work that waits on the server: done now without async, else on a worker thread, the call answering
// ERROR_IO_PENDING until it has ended async with the work's result.
template <typename Work>
uint32_t RunAsync(AsyncResult_s* async, Work work) {
  if (async == nullptr) {
    return work();
  }
  async->internalHigh = 0;
  async->extendedError = 0;
  std::atomic_ref<uint32_t>(async->internalLow).store(kErrorIoPending, std::memory_order_release);
  std::thread([async, work = std::move(work)]() mutable { Finish(async, work()); }).detach();
  return kErrorIoPending;
}

// The four bytes of an IN_ADDR as they go on the wire, and the address as a number.
uint32_t AddressOf(const uint8_t* bytes) {
  return (uint32_t(bytes[0]) << 24) | (uint32_t(bytes[1]) << 16) | (uint32_t(bytes[2]) << 8) | bytes[3];
}

void StoreAddress(uint8_t* bytes, uint32_t address) {
  bytes[0] = uint8_t(address >> 24);
  bytes[1] = uint8_t(address >> 16);
  bytes[2] = uint8_t(address >> 8);
  bytes[3] = uint8_t(address);
}

net::XnAddr XnAddrOf(const XnAddr_s& address) {
  net::XnAddr bytes;
  std::memcpy(bytes.data(), address.bytes, bytes.size());
  return bytes;
}

net::XnKid XnKidOf(const XnKid_s& kid) {
  net::XnKid bytes;
  std::memcpy(bytes.data(), kid.bytes, bytes.size());
  return bytes;
}

// The handles the game's sessions get, numbers it hands back.
std::atomic<Handle> gNextSession{0x5E550001u};

// ---------------------------------------------------------------------------------------------------------------------
// Properties, between the console's XUSER_PROPERTY and RexLiveless's
// ---------------------------------------------------------------------------------------------------------------------

bool Is32Bit(uint8_t type) {
  return type == kDataInt32 || type == kDataFloat;
}

// A string's characters up to its terminator (or size bytes).
std::u16string TextOf(const uint8_t* bytes, uint32_t size) {
  std::u16string text;
  for (uint32_t i = 0; bytes != nullptr && i + 1 < size; i += 2) {
    char16_t c;
    std::memcpy(&c, bytes + i, sizeof(c));
    if (c == 0) {
      break;
    }
    text.push_back(c);
  }
  return text;
}

// A property a search filters on, as the game gives it.
sessions::Property PropertyOf(const UserProperty_s& property) {
  sessions::Property out;
  out.id = property.propertyId;
  out.type = property.value.type;
  if (out.type == kDataUnicode || out.type == kDataBinary) {
    const auto* bytes = reinterpret_cast<const uint8_t*>(property.value.string.data.get());
    const uint32_t size = bytes != nullptr ? property.value.string.size : 0;
    if (out.type == kDataUnicode) {
      out.text = TextOf(bytes, size);
    } else {
      out.blob.assign(bytes, bytes + size);
    }
  } else if (Is32Bit(out.type)) {
    out.value = static_cast<uint32_t>(property.value.nData);
  } else {
    out.value = static_cast<uint64_t>(property.value.i64Data);
  }
  return out;
}

// A property the player set (XUserSetProperty's raw value: a number in its own size, a string's characters, a blob).
sessions::Property PropertyOf(uint32_t propertyId, uint32_t size, const void* value) {
  sessions::Property out;
  out.id = propertyId;
  out.type = static_cast<uint8_t>(propertyId >> 28);
  const auto* bytes = static_cast<const uint8_t*>(value);
  if (bytes == nullptr) {
    return out;
  }
  if (out.type == kDataUnicode) {
    out.text = TextOf(bytes, size);
  } else if (out.type == kDataBinary) {
    out.blob.assign(bytes, bytes + size);
  } else {
    std::memcpy(&out.value, bytes, std::min<size_t>(size, sizeof(out.value)));
  }
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------
// Search results, laid out in the game's buffer as the console's XSESSION_SEARCHRESULT_HEADER
// ---------------------------------------------------------------------------------------------------------------------

// The room a result takes beyond its XSESSION_SEARCHRESULT: its properties, contexts and strings (the search's size
// answer gives each this much).
constexpr uint32_t kResultExtras = 32 * sizeof(UserProperty_s) + 32 * sizeof(UserContext_s) + 2048;

uint32_t SearchBufferSize(uint32_t maxResults) {
  return static_cast<uint32_t>(sizeof(SessionSearchResults_s)) + maxResults * (static_cast<uint32_t>(sizeof(SessionSearchResult_s)) + kResultExtras);
}

// Space after the results in the game's buffer, handed out in order (8 byte aligned); null once it runs out.
struct ResultSpace {
  uint8_t* next;
  uint8_t* end;
  void* Alloc(size_t size) {
    size = (size + 7) & ~size_t(7);
    if (static_cast<size_t>(end - next) < size) {
      return nullptr;
    }
    void* at = next;
    next += size;
    return at;
  }
};

// One result laid out; false when its properties do not fit (it is left out then).
bool WriteResult(const sessions::Found& found, SessionSearchResult_s* result, ResultSpace& space) {
  *result = {};
  std::memcpy(&result->info, found.info.data(), found.info.size());
  result->openPublicSlots = found.openPublic;
  result->openPrivateSlots = found.openPrivate;
  result->filledPublicSlots = found.filledPublic;
  result->filledPrivateSlots = found.filledPrivate;
  auto* properties = static_cast<UserProperty_s*>(space.Alloc(found.properties.size() * sizeof(UserProperty_s)));
  auto* contexts = static_cast<UserContext_s*>(space.Alloc(found.contexts.size() * sizeof(UserContext_s)));
  if ((properties == nullptr && !found.properties.empty()) || (contexts == nullptr && !found.contexts.empty())) {
    return false;
  }
  for (size_t i = 0; i < found.properties.size(); ++i) {
    const sessions::Property& from = found.properties[i];
    UserProperty_s& to = properties[i];
    to = {};
    to.propertyId = from.id;
    to.value.type = from.type;
    if (from.type == kDataUnicode) {
      const size_t bytes = (from.text.size() + 1) * sizeof(char16_t);
      auto* text = static_cast<char16_t*>(space.Alloc(bytes));
      if (text == nullptr) {
        return false;
      }
      std::copy(from.text.begin(), from.text.end(), text);
      text[from.text.size()] = 0;
      to.value.string.size = static_cast<uint32_t>(bytes);
      to.value.string.data = text;
    } else if (from.type == kDataBinary) {
      auto* blob = static_cast<uint8_t*>(space.Alloc(std::max<size_t>(from.blob.size(), 1)));
      if (blob == nullptr) {
        return false;
      }
      std::copy(from.blob.begin(), from.blob.end(), blob);
      to.value.string.size = static_cast<uint32_t>(from.blob.size());
      to.value.string.data = reinterpret_cast<const char16_t*>(blob);
    } else if (Is32Bit(from.type)) {
      to.value.nData = static_cast<int32_t>(static_cast<uint32_t>(from.value));
    } else {
      to.value.i64Data = static_cast<int64_t>(from.value);
    }
  }
  for (size_t i = 0; i < found.contexts.size(); ++i) {
    contexts[i] = {found.contexts[i].first, found.contexts[i].second};
  }
  result->propertyCount = static_cast<uint32_t>(found.properties.size());
  result->contextCount = static_cast<uint32_t>(found.contexts.size());
  result->properties = properties;
  result->contexts = contexts;
  return true;
}

// The quality of service answers the game reads and releases.
std::mutex gQosMutex;
std::unordered_set<Qos_s*> gQos;

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The network stack
// ---------------------------------------------------------------------------------------------------------------------

// XNetStartup, WSAStartup, XOnlineStartup and their cleanups: RexLiveless starts its sockets on first use.
int32_t NetStartup([[maybe_unused]] uint32_t receiveBufferK, [[maybe_unused]] uint32_t sendBufferK) {
  return 0;
}

int32_t NetCleanup() {
  return 0;
}

int32_t WinsockStartup([[maybe_unused]] uint32_t version) {
  return 0;
}

int32_t WinsockCleanup() {
  return 0;
}

int32_t OnlineStartup() {
  return 0;
}

int32_t OnlineCleanup() {
  return 0;
}

// XNetGetEthernetLinkStatus: a cable in (active, 100 Mbps, full duplex) while the network is up, none offline.
uint32_t GetEthernetLinkStatus() {
  constexpr uint32_t kActive = 0x01, k100Mbps = 0x02, kFullDuplex = 0x08;
  return NetworkUp() ? (kActive | k100Mbps | kFullDuplex) : 0;
}

// XOnlineGetNatType: open while the network is up (the relay reaches what a direct send cannot; a LAN needs none);
// none offline.
int32_t GetNatType() {
  constexpr int32_t kNatOpen = 1;
  return NetworkUp() ? kNatOpen : 0;
}

// XNetGetTitleXnAddr: this copy's address while the network is up (signed in, it carries the account); offline the PC
// is on no Xbox network, so its address is found at once and is none (XNET_GET_XNADDR_NONE), never 0 (still being found), which
// the callers wait on.
uint32_t GetTitleXnAddr(XnAddr_s* address) {
  constexpr uint32_t kXnAddrNone = 0x0001;
  if (!NetworkUp()) {
    *address = {};
    return kXnAddrNone;
  }
  net::XnAddr bytes{};
  const uint32_t flags = net::GetTitleXnAddr(&bytes);
  std::memcpy(address->bytes, bytes.data(), bytes.size());
  return flags;
}

int32_t XnAddrToInAddr(const XnAddr_s* xnaddr, const XnKid_s* xnkid, uint8_t* inaddr) {
  if (!NetworkUp()) {
    return 0;
  }
  if (xnaddr == nullptr || inaddr == nullptr) {
    return kWsaEInval;
  }
  const net::XnKid kid = xnkid != nullptr ? XnKidOf(*xnkid) : net::XnKid{};
  StoreAddress(inaddr, net::XnAddrToInAddr(XnAddrOf(*xnaddr), xnkid != nullptr ? &kid : nullptr));
  return 0;
}

int32_t InAddrToXnAddr(const uint8_t* inaddr, XnAddr_s* xnaddr, XnKid_s* xnkid) {
  if (!NetworkUp()) {
    return 0;
  }
  net::XnAddr address{};
  net::XnKid kid{};
  if (inaddr == nullptr || !net::InAddrToXnAddr(AddressOf(inaddr), &address, &kid)) {
    return kWsaEInval;
  }
  if (xnaddr != nullptr) {
    std::memcpy(xnaddr->bytes, address.data(), address.size());
  }
  if (xnkid != nullptr) {
    std::memcpy(xnkid->bytes, kid.data(), kid.size());
  }
  return 0;
}

// XNetCreateKey: a new system link session id (its top bits 0, XNET_XNKID_SYSTEM_LINK) and key. Registering keys
// needs nothing: peers' datagrams go straight to them.
int32_t CreateKey(XnKid_s* xnkid, XnKey_s* xnkey) {
  if (!NetworkUp()) {
    return 0;
  }
  std::random_device entropy;
  for (uint8_t& b : xnkid->bytes) {
    b = static_cast<uint8_t>(entropy());
  }
  for (uint8_t& b : xnkey->bytes) {
    b = static_cast<uint8_t>(entropy());
  }
  xnkid->bytes[0] &= 0x0F;
  return 0;
}

int32_t RegisterKey([[maybe_unused]] const XnKid_s* xnkid, [[maybe_unused]] const XnKey_s* xnkey) {
  return 0;
}

int32_t UnregisterKey([[maybe_unused]] const XnKid_s* xnkid) {
  return 0;
}

// XNetQosLookup: an answer per box (complete, contacted, the data its host listens with), made at once.
int32_t QosLookup(uint32_t count, [[maybe_unused]] const Ptr<XnAddr_s>* xnaddrs, const Ptr<XnKid_s>* xnkids, [[maybe_unused]] const Ptr<XnKey_s>* xnkeys, [[maybe_unused]] uint32_t flags, Ptr<Qos_s>* qos) {
  constexpr uint8_t kComplete = 0x01, kContacted = 0x02, kDataReceived = 0x08;
  if (!NetworkUp()) {
    return 0;
  }
  std::vector<net::XnKid> kids;
  for (uint32_t i = 0; i < count; ++i) {
    kids.push_back(xnkids != nullptr && xnkids[i] != nullptr ? XnKidOf(*xnkids[i]) : net::XnKid{});
  }
  const std::vector<net::QosAnswer> answers = net::QosLookup(kids);
  const uint32_t entries = std::max<uint32_t>(1, count);
  size_t size = sizeof(Qos_s) + (entries - 1) * sizeof(QosInfo_s);
  for (const net::QosAnswer& answer : answers) {
    size += (answer.data.size() + 7) & ~size_t(7);
  }
  auto* block = static_cast<Qos_s*>(::operator new(size));
  std::memset(block, 0, size);
  block->count = entries;
  uint8_t* data = reinterpret_cast<uint8_t*>(&block->info[entries]);
  for (uint32_t i = 0; i < entries; ++i) {
    QosInfo_s& info = block->info[i];
    const net::QosAnswer answer = i < answers.size() ? answers[i] : net::QosAnswer{true, {}, 30, 50, 8 * 1024 * 1024, 8 * 1024 * 1024};
    info.flags = kComplete | kContacted;
    info.probesSent = 4;
    info.probesReceived = 4;
    info.rttMinInMsecs = answer.rttMinMs;
    info.rttMedInMsecs = answer.rttMedianMs;
    info.upBitsPerSec = answer.upBitsPerSecond;
    info.downBitsPerSec = answer.downBitsPerSecond;
    if (!answer.data.empty()) {
      info.flags |= kDataReceived;
      info.dataSize = static_cast<uint16_t>(answer.data.size());
      info.data = data;
      std::memcpy(data, answer.data.data(), answer.data.size());
      data += (answer.data.size() + 7) & ~size_t(7);
    }
  }
  {
    std::lock_guard lock(gQosMutex);
    gQos.insert(block);
  }
  *qos = block;
  return 0;
}

// XNetQosRelease: an answer freed (once; the game may release one twice).
int32_t QosRelease(Qos_s* qos) {
  {
    std::lock_guard lock(gQosMutex);
    if (gQos.erase(qos) == 0) {
      return 0;
    }
  }
  ::operator delete(qos);
  return 0;
}

// XNetQosListen: the data the hosted session answers probes with, published with it.
int32_t QosListen(const XnKid_s* xnkid, const void* data, uint32_t size, [[maybe_unused]] uint32_t bitsPerSec, uint32_t flags) {
  if (!NetworkUp() || xnkid == nullptr || (flags & kQosListenSetData) == 0) {
    return 0;
  }
  const auto* bytes = static_cast<const uint8_t*>(data);
  net::QosListen(XnKidOf(*xnkid), bytes != nullptr ? std::vector<uint8_t>(bytes, bytes + size) : std::vector<uint8_t>());
  return 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// Sockets
// ---------------------------------------------------------------------------------------------------------------------

Socket SocketCreate([[maybe_unused]] uint32_t family, uint32_t type, [[maybe_unused]] uint32_t protocol) {
  if (!NetworkUp()) {
    return 0;
  }
  const uint32_t socket = net::OpenSocket(type == kSocketTypeStream ? 1 : 2);
  return socket != 0 ? socket : kInvalidSocket;
}

int32_t SocketSetNonBlocking(Socket socket, uint32_t on) {
  if (!NetworkUp()) {
    return 0;
  }
  return net::SetSocketNonBlocking(socket, on != 0) ? 0 : kSocketError;
}

int32_t SocketSetOption(Socket socket, uint32_t level, uint32_t option, const void* value, uint32_t size) {
  if (!NetworkUp()) {
    return 0;
  }
  int32_t number = 0;
  if (value != nullptr) {
    std::memcpy(&number, value, std::min<size_t>(size, sizeof(number)));
  }
  return net::SetSocketOption(socket, level, option, number) ? 0 : kSocketError;
}

int32_t SocketBind(Socket socket, const SockAddr_s* address) {
  if (!NetworkUp()) {
    return 0;
  }
  return net::BindSocket(socket, address != nullptr ? address->port : 0) ? 0 : kSocketError;
}

int32_t SocketClose(Socket socket) {
  if (!NetworkUp()) {
    return 0;
  }
  return net::CloseSocket(socket) ? 0 : kSocketError;
}

int32_t SocketSelectReadable(Socket socket) {
  if (!NetworkUp()) {
    return 0;
  }
  return net::SocketReadable(socket);
}

int32_t SocketSendTo(Socket socket, const void* data, uint32_t size, [[maybe_unused]] uint32_t flags, const SockAddr_s* to) {
  if (!NetworkUp()) {
    return 0;
  }
  return net::SendTo(socket, data, size, to != nullptr ? AddressOf(to->address) : 0, to != nullptr ? to->port : 0);
}

int32_t SocketReceiveFrom(Socket socket, void* buffer, uint32_t size, [[maybe_unused]] uint32_t flags, SockAddr_s* from) {
  if (!NetworkUp()) {
    return 0;
  }
  uint32_t address = 0;
  uint16_t port = 0;
  const int32_t received = net::ReceiveFrom(socket, buffer, size, &address, &port);
  if (received >= 0 && from != nullptr) {
    constexpr uint16_t kAfInet = 2;
    *from = {};
    from->family = kAfInet;
    from->port = port;
    StoreAddress(from->address, address);
  }
  return received;
}

int32_t SocketGetLastError() {
  return NetworkUp() ? static_cast<int32_t>(net::SocketLastError()) : 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// Sessions
// ---------------------------------------------------------------------------------------------------------------------

uint32_t SessionCreate(uint32_t flags, [[maybe_unused]] uint32_t user, uint32_t maxPublicSlots, uint32_t maxPrivateSlots, uint64_t* nonce, SessionInfo_s* info, AsyncResult_s* async, Handle* handle) {
  if (!Online()) {
    return 0;
  }
  const Handle session = gNextSession++;
  *handle = session;
  return RunAsync(async, [=] {
    sessions::SessionInfo bytes{};
    if (info != nullptr) {
      std::memcpy(bytes.data(), info, bytes.size());
    }
    uint64_t made = 0;
    const uint32_t result = sessions::Create(session, flags, maxPublicSlots, maxPrivateSlots, &bytes, &made);
    if ((flags & kSessionCreateHost) != 0) {
      if (info != nullptr) {
        std::memcpy(info, bytes.data(), bytes.size());
      }
      if (nonce != nullptr) {
        *nonce = made;
      }
    }
    return result;
  });
}

uint32_t SessionModify(Handle session, uint32_t flags, uint32_t maxPublicSlots, uint32_t maxPrivateSlots, AsyncResult_s* async) {
  if (!Online()) {
    return 0;
  }
  return RunAsync(async, [=] { return sessions::Modify(session, flags, maxPublicSlots, maxPrivateSlots); });
}

// XSessionStart and XSessionEnd: the server keeps no game state for a session; done at once.
uint32_t SessionStart([[maybe_unused]] Handle session, [[maybe_unused]] uint32_t flags, AsyncResult_s* async) {
  return Online() ? Finish(async, kErrorSuccess) : 0;
}

uint32_t SessionEnd([[maybe_unused]] Handle session, AsyncResult_s* async) {
  return Online() ? Finish(async, kErrorSuccess) : 0;
}

uint32_t SessionDelete(Handle session, AsyncResult_s* async) {
  if (!Online()) {
    return 0;
  }
  return RunAsync(async, [=] { return sessions::Delete(session); });
}

uint32_t SessionJoinLocal(Handle session, uint32_t count, [[maybe_unused]] const uint32_t* userIndices, [[maybe_unused]] const uint32_t* privateSlots, AsyncResult_s* async) {
  if (!Online()) {
    return 0;
  }
  return RunAsync(async, [=] { return sessions::Join(session, count); });
}

uint32_t SessionJoinRemote(Handle session, uint32_t count, [[maybe_unused]] const uint64_t* xuids, [[maybe_unused]] const uint32_t* privateSlots, AsyncResult_s* async) {
  if (!Online()) {
    return 0;
  }
  return RunAsync(async, [=] { return sessions::Join(session, count); });
}

uint32_t SessionLeaveLocal(Handle session, uint32_t count, [[maybe_unused]] const uint32_t* userIndices, AsyncResult_s* async) {
  if (!Online()) {
    return 0;
  }
  return RunAsync(async, [=] { return sessions::Leave(session, count); });
}

uint32_t SessionLeaveRemote(Handle session, uint32_t count, [[maybe_unused]] const uint64_t* xuids, AsyncResult_s* async) {
  if (!Online()) {
    return 0;
  }
  return RunAsync(async, [=] { return sessions::Leave(session, count); });
}

// XSessionMigrateHost: the game moves its peers itself; the server's listing stays with the old host until it goes.
uint32_t SessionMigrateHost([[maybe_unused]] Handle session, [[maybe_unused]] uint32_t user, [[maybe_unused]] SessionInfo_s* info, AsyncResult_s* async) {
  return Online() ? Finish(async, kErrorSuccess) : 0;
}

// XSessionSearch: the size the results need when given no room (ERROR_INSUFFICIENT_BUFFER, room for maxResults with
// their properties), else the sessions other players host, laid out in the buffer.
uint32_t SessionSearch([[maybe_unused]] uint32_t procedure, [[maybe_unused]] uint32_t user, uint32_t maxResults, [[maybe_unused]] uint32_t users, uint32_t propertyCount, uint32_t contextCount, const UserProperty_s* properties, const UserContext_s* contexts, uint32_t* resultsSize, SessionSearchResults_s* results, AsyncResult_s* async) {
  if (!Online()) {
    return 0;
  }
  const uint32_t needed = SearchBufferSize(maxResults);
  if (results == nullptr || *resultsSize < needed) {
    *resultsSize = needed;
    return kErrorInsufficientBuffer;
  }
  std::vector<sessions::Property> filterProperties;
  for (uint32_t i = 0; properties != nullptr && i < propertyCount; ++i) {
    filterProperties.push_back(PropertyOf(properties[i]));
  }
  std::vector<sessions::Context> filterContexts;
  for (uint32_t i = 0; contexts != nullptr && i < contextCount; ++i) {
    filterContexts.push_back({contexts[i].contextId, contexts[i].value});
  }
  const uint32_t size = *resultsSize;
  return RunAsync(async, [=, filterProperties = std::move(filterProperties), filterContexts = std::move(filterContexts)] {
    const std::vector<sessions::Found> found = sessions::Search(maxResults, filterProperties, filterContexts);
    auto* base = reinterpret_cast<uint8_t*>(results);
    auto* list = reinterpret_cast<SessionSearchResult_s*>(base + sizeof(SessionSearchResults_s));
    ResultSpace space{reinterpret_cast<uint8_t*>(list + found.size()), base + size};
    uint32_t count = 0;
    for (const sessions::Found& session : found) {
      if (!WriteResult(session, &list[count], space)) {
        break;
      }
      ++count;
    }
    results->resultCount = count;
    results->results = count != 0 ? list : nullptr;
    return kErrorSuccess;
  });
}

// ---------------------------------------------------------------------------------------------------------------------
// Invites
// ---------------------------------------------------------------------------------------------------------------------

// XInviteSend: each friend invited to the hosted session (in the background).
uint32_t InviteSend([[maybe_unused]] uint32_t user, uint32_t count, const uint64_t* xuids, [[maybe_unused]] const char16_t* message, AsyncResult_s* async) {
  if (!Online()) {
    return 0;
  }
  for (uint32_t i = 0; xuids != nullptr && i < count; ++i) {
    sessions::SendInvite(xuids[i]);
  }
  return Finish(async, kErrorSuccess);
}

// XInviteGetAcceptedInfo: XINVITE_INFO (88 bytes): the invitee at +0, the inviter at +8, the title at +16 (the game's
// own id, which it checks), the session's info at +20 and fFromGameInvite at +80. ERROR_FUNCTION_FAILED with none.
uint32_t InviteGetAcceptedInfo(uint32_t user, void* info) {
  if (!Online()) {
    return 0;
  }
  const std::optional<sessions::AcceptedInvite> invite = sessions::GetAcceptedInvite();
  if (!invite || info == nullptr) {
    return kErrorFunctionFailed;
  }
  auto* bytes = static_cast<uint8_t*>(info);
  const uint64_t invitee = GetXuid(user);
  const uint32_t titleId = kTitleId;
  const uint32_t fromGameInvite = 1;
  std::memset(bytes, 0, 88);
  std::memcpy(bytes + 0, &invitee, sizeof(invitee));
  std::memcpy(bytes + 8, &invite->inviter, sizeof(invite->inviter));
  std::memcpy(bytes + 16, &titleId, sizeof(titleId));
  std::memcpy(bytes + 20, invite->info.data(), invite->info.size());
  std::memcpy(bytes + 80, &fromGameInvite, sizeof(fromGameInvite));
  return kErrorSuccess;
}

// ---------------------------------------------------------------------------------------------------------------------
// Users, user lists and strings
// ---------------------------------------------------------------------------------------------------------------------

// XUserAreUsersFriends: whether every one of the players is the signed in player's friend.
uint32_t UserAreUsersFriends([[maybe_unused]] uint32_t user, const uint64_t* xuids, uint32_t count, int32_t* result, AsyncResult_s* async) {
  bool all = count != 0 && Online();
  for (uint32_t i = 0; all && i < count; ++i) {
    all = guide::IsFriend(xuids[i]);
  }
  *result = all ? 1 : 0;
  return Finish(async, kErrorSuccess);
}

// XUserMuteListQuery: nobody is muted (there is no voice chat).
uint32_t UserMuteListQuery([[maybe_unused]] uint32_t user, [[maybe_unused]] uint64_t xuid, int32_t* muted) {
  *muted = 0;
  return kErrorSuccess;
}

// XUserAwardGamerPicture: there is no dashboard to give pictures to; done.
uint32_t UserAwardGamerPicture(uint32_t user, uint32_t pictureId, [[maybe_unused]] uint32_t reserved, AsyncResult_s* async) {
  LogInfo("online: gamer picture {} awarded to user {}", pictureId, user);
  return Finish(async, kErrorSuccess);
}

// The credits' spelling of the same XAM thunk (sub_82AFC888): (user, 51, 0, 0) once no animal is left, the gamer
// picture for finishing, with no async (its last word 0).
uint32_t ShowAchievementUi(uint32_t user, uint32_t pictureId, uint32_t reserved, [[maybe_unused]] uint32_t async) {
  return UserAwardGamerPicture(user, pictureId, reserved, nullptr);
}

// XOnlineUserListQuery1 and 3 and the pump that drives them: the service keeps no user lists, so a query gives no
// entries, done at once (as XOnlineUserListQuery2, live_online_local.cpp).
uint32_t UserListQuery1([[maybe_unused]] uint32_t user, [[maybe_unused]] const char16_t* key, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t count, [[maybe_unused]] uint32_t size, UserListResults_s* results, AsyncResult_s* async) {
  if (results != nullptr) {
    results->count = 0;
  }
  return Finish(async, kErrorSuccess);
}

uint32_t UserListQuery3([[maybe_unused]] uint32_t user, [[maybe_unused]] const char16_t* key, [[maybe_unused]] uint32_t size, UserListResults_s* results, [[maybe_unused]] uint32_t count, uint32_t* out, AsyncResult_s* async) {
  if (results != nullptr) {
    results->count = 0;
  }
  if (out != nullptr) {
    *out = 0;
  }
  return Finish(async, kErrorSuccess);
}

uint32_t UserListPump(AsyncResult_s* async, uint32_t* out, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t b) {
  if (out != nullptr) {
    *out = 0;
  }
  return Finish(async, kErrorSuccess);
}

// XStringVerify: every string passes (the response's count, each result S_OK).
uint32_t StringVerify([[maybe_unused]] uint32_t flags, [[maybe_unused]] const char* locale, uint32_t count, [[maybe_unused]] const void* strings, uint32_t responseSize, void* response, AsyncResult_s* async) {
  if (response != nullptr && responseSize >= sizeof(uint16_t)) {
    // Every string taken: the count, then a 0 result word per string that fits (live_online_pending.h).
    std::memset(response, 0, responseSize);
    const uint16_t verified = static_cast<uint16_t>(count);
    std::memcpy(response, &verified, sizeof(verified));
  }
  return Finish(async, kErrorSuccess);
}

// ---------------------------------------------------------------------------------------------------------------------
// What the game's sessions advertise
// ---------------------------------------------------------------------------------------------------------------------

void AdvertiseContext(uint32_t context, uint32_t value) {
  if (Online()) {
    sessions::SetContext(context, value);
  }
}

void AdvertiseProperty(uint32_t property, uint32_t size, const void* value) {
  if (Online()) {
    sessions::SetProperty(PropertyOf(property, size, value));
  }
}

}  // namespace detip::native::platform::online
