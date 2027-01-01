// live_msgs_postoffice, native: the post office (stage 1 game/live/live_msgs/live_msgs_postoffice.cpp): the broadcast
// and the voice and data sockets, and the ticks that run the inbox, the acks and the outbox under its lock.

#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/live/live_support.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kSolSocket = 0xFFFF;
constexpr uint32_t kSoBroadcast = 32;
constexpr uint32_t kSoReuseAddr = 4;
constexpr int32_t kSocketError = -1;
constexpr uint16_t kAfInet = 2;
constexpr float kThreadWait = std::bit_cast<float>(0x3CA3D70Au);  // 0.02, 82161120

// liveMsgsPostOfficeSocketSetup_s: a channel's port, socket type and address (the guest's two at 0x820EB9FC).
struct SocketSetup {
  uint16_t port;
  uint32_t type;
  uint32_t inaddr;
};
constexpr SocketSetup kSocketSetup[kChannels] = {{1001, 0, 0}, {1000, 2, 0}};

void ReportSocketError(int32_t result) {
  if (result == kSocketError) {
    platform::online::SocketGetLastError();
  }
}

}  // namespace

// liveMsgsPostofficeInit(params): the outbox and the inbox reset (the outbox's interval timer started, a storage for
// the messages sent at once taken from the store), and both channels' sockets made and bound to their port: the
// broadcast channel may broadcast, both reuse their address. Returns 0.
int32_t liveMsgsPostofficeInit(const liveMainParams_s* params) {
  const uint32_t on = 1;
  liveMsgsOutboxInst_s* outbox = liveMsgsOutboxGetWorkspace();
  liveMsgsInboxInst_s* inbox = liveMsgsInboxGetWorkspace();
  outbox->frequency = platform::PerformanceFrequency();
  inbox->acks.prevPtr = nullptr;
  inbox->acks.nextPtr = nullptr;
  inbox->handleWhiteNoise = 0;
  inbox->nextHandlerId = 1;
  ds::dsList2ConstructX(&inbox->handlers, sizeof(liveMsgsInboxHandler_s), 64, 0);
  std::memset(inbox->channels, 0, sizeof(inbox->channels));
  inbox->pingFollowupDue = 0;
  for (uint32_t i = 0; i < 4; ++i) {
    inbox->unknown_48[i][0] = 0;
  }
  outbox->lock.lockedThread = -1;
  const float interval = meLiveMsgsOutboxGetIntervalTimer();
  outbox->timer = interval;
  outbox->sendingThisFrame = 0;
  outbox->turboMode = 0;
  outbox->pingRequested = 0;
  for (ds::dsLinkedListNode_s& channel : outbox->channels) {
    channel.prevPtr = nullptr;
    channel.nextPtr = nullptr;
  }
  liveMsgsStorageInst_s* store = liveMsgsStorageGetWorkspace();
  SpinLock(store->lock);
  liveMsgsStorage_s* ping = meLiveMsgsStorageGetFromStorage(1);
  SpinUnlock(store->lock);
  outbox->pingStorage = ping;
  liveMsgsPostofficeInst_s* postoffice = liveMsgsPostofficeGetWorkspace();
  for (uint32_t i = 0; i < kChannels; ++i) {
    const SocketSetup& setup = kSocketSetup[i];
    liveMsgsPostofficeChannel_s& channel = postoffice->channels[i];
    channel.address.addressSet = 0;
    channel.address.address.family = kAfInet;
    channel.address.address.port = setup.port;
    std::memcpy(channel.address.address.address, &setup.inaddr, sizeof(channel.address.address.address));
    channel.address.addressSet = 1;
    liveNetworkSocketInit(&channel.socket, setup.type, 0);
    if (i == 0) {
      ReportSocketError(platform::online::SocketSetOption(channel.socket.socket, kSolSocket, kSoBroadcast, &on, sizeof(on)));
    }
    ReportSocketError(platform::online::SocketSetOption(channel.socket.socket, kSolSocket, kSoReuseAddr, &on, sizeof(on)));
    const int32_t bound = platform::online::SocketBind(channel.socket.socket, &channel.address.address);
    channel.socket.state = 1;
    ReportSocketError(bound);
  }
  postoffice->lock.lockedThread = -1;
  postoffice->initialised = 1;
  return 0;
}
DETIP_NATIVE(sub_822317B8, liveMsgsPostofficeInit);

// liveMsgsPostofficeRelease(): both channels' addresses cleared and sockets closed. Returns 0.
int32_t liveMsgsPostofficeRelease() {
  liveMsgsPostofficeInst_s* postoffice = liveMsgsPostofficeGetWorkspace();
  for (liveMsgsPostofficeChannel_s& channel : postoffice->channels) {
    std::memset(&channel.address, 0, sizeof(liveNetworkAddress_s));
    platform::online::SocketClose(channel.socket.socket);
    std::memset(&channel.socket, 0, sizeof(channel.socket));
  }
  postoffice->initialised = 0;
  return 0;
}
DETIP_NATIVE(sub_822319C0, liveMsgsPostofficeRelease);

// liveMsgsPostofficeTickInbox(): the inbox's tick, under the post office's lock. Returns 0.
int32_t liveMsgsPostofficeTickInbox() {
  liveMsgsPostofficeInst_s* postoffice = liveMsgsPostofficeGetWorkspace();
  SpinLock(postoffice->lock);
  liveMsgsInboxTick();
  SpinUnlock(postoffice->lock);
  return 0;
}
DETIP_NATIVE(sub_82231A40, liveMsgsPostofficeTickInbox);

// liveMsgsPostofficeTickOutbox(): the acks, the voice manager (while voice is active) and the outbox ticked, under the
// post office's lock. Returns 0.
int32_t liveMsgsPostofficeTickOutbox() {
  liveMsgsPostofficeInst_s* postoffice = liveMsgsPostofficeGetWorkspace();
  SpinLock(postoffice->lock);
  liveMsgsAcksTick();
  if (liveVoiceGetWorkspace()->active != 0) {
    liveVoiceManagerTick();
  }
  liveMsgsOutboxTick();
  SpinUnlock(postoffice->lock);
  return 0;
}
DETIP_NATIVE(sub_82231A88, liveMsgsPostofficeTickOutbox);

// liveMessagePostofficeTickThread(wait): the live thread's read of both channels, when the post office is free. The
// thread waits 0.02 seconds when the post office is busy or both channels had something. Returns 0.
int32_t liveMessagePostofficeTickThread(float* wait) {
  liveMsgsPostofficeInst_s* postoffice = liveMsgsPostofficeGetWorkspace();
  if (postoffice->lock.lockedThread == -1) {
    SpinLock(postoffice->lock);
    uint32_t busy = 0;
    for (uint32_t channel = 0; channel < kChannels; ++channel) {
      if (meLiveMsgsInboxTickThreadChannel(channel) != 0) {
        ++busy;
      }
    }
    SpinUnlock(postoffice->lock);
    if (busy != 2) {
      return 0;
    }
  }
  *wait = kThreadWait;
  return 0;
}
DETIP_NATIVE(sub_82231AE8, liveMessagePostofficeTickThread);

}  // namespace detip::native::live
