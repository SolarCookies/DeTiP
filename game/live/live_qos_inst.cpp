// live_qos_inst, native: quality of service probes of one machine, the search results or a session's users, kept on a
// list while they run (stage 1 game/live/live_qos_inst.cpp), and the socket send the source map files here.

#include <cstring>

#include "core/native.h"
#include "game/live/live_support.h"
#include "game/obj/obj.h"
#include "game/ui/ui_xui/ui_xui_frontend_types.h"

// The frontend's search list keeps a QoS probe in its scene as bytes (ui_xui_frontend_types.h): they must hold one.
static_assert(sizeof(detip::native::live::liveQosInst_s) == detip::native::ui::kSearchListQosBytes && alignof(detip::native::live::liveQosInst_s) == detip::native::ui::kSearchListQosAlign);

namespace detip::native::live {

namespace {

constexpr int32_t kSocketError = -1;
constexpr uint32_t kQosLookupFlags = 8;

// One machine's address, session id and key copied into the probe's slot `index`, and the slot's pointers set.
void FillSlot(liveQosInst_s* qos, uint32_t index, const platform::online::XnAddr_s* address, const platform::online::XnKid_s* id, const platform::online::XnKey_s* key) {
  platform::online::XnAddr_s* addressSlot = &qos->addresses[index];
  platform::online::XnKid_s* idSlot = &qos->ids[index];
  platform::online::XnKey_s* keySlot = &qos->keys[index];
  *addressSlot = *address;
  *idSlot = *id;
  *keySlot = *key;
  qos->addressPtrs[index] = addressSlot;
  qos->idPtrs[index] = idSlot;
  qos->keyPtrs[index] = keySlot;
}

// The probe taken off the list and released.
void Release(liveQosInst_s* qos) {
  Unlink(&qos->link);
  platform::online::Qos_s* handle = qos->qos;
  qos->count = 0;
  qos->flags = 0;
  if (handle != nullptr) {
    platform::online::QosRelease(handle);
  }
}

}  // namespace

// liveNetworkSocketSendTo(socket, address, data, size) (name proposed): a packet sent from the socket. Returns 0, or
// the send error converted to the game's.
int32_t liveNetworkSocketSendTo(const liveNetworkSocket_s* socket, const liveNetworkAddress_s* address, const uint8_t* data, uint32_t size) {
  if (platform::online::SocketSendTo(socket->socket, data, size, 0, &address->address) == kSocketError) {
    return static_cast<int32_t>(obj::objNetSyncCanSync(static_cast<uint32_t>(platform::online::SocketGetLastError())));
  }
  return 0;
}
DETIP_NATIVE(sub_82232748, liveNetworkSocketSendTo);

// liveQosInstInit(qos, type, a, xnaddr, xnkid, xnkey): a probe of one machine (types 1, 2), the search results (3, 4)
// or the session's users (5, 6), the odd types with lookup flag 8; started and put on the list unless the type is 0.
void liveQosInstInit(liveQosInst_s* qos, uint32_t type, uint32_t a, const platform::online::XnAddr_s* xnaddr, const platform::online::XnKid_s* xnkid, const platform::online::XnKey_s* xnkey) {
  qos->type = type;
  qos->link.prevPtr = nullptr;
  qos->link.nextPtr = nullptr;
  qos->running = 0;
  qos->count = 0;
  qos->flags = 0;
  qos->qos = nullptr;
  switch (type) {
    case 1:
    case 2:
      meLiveQosSetupForSingle(qos, xnaddr, xnkid, xnkey);
      break;
    case 3:
    case 4:
      meLiveQosSetupForResults(qos);
      break;
    case 5:
    case 6:
      meLiveQosSetupForSession(qos, nullptr);
      break;
    default:
      break;
  }
  if (type >= 1 && type <= 6) {
    qos->flags = (type & 1) ? kQosLookupFlags : 0u;
  }
  if (qos->type == 0) {
    return;
  }
  Append(liveQosGetList(), &qos->link);
  qos->running = 1;
  platform::online::QosLookup(qos->count, qos->addressPtrs, qos->idPtrs, qos->keyPtrs, qos->flags, &qos->qos);
}
DETIP_NATIVE(sub_822327E8, liveQosInstInit);

// liveQosInstRelease(qos): the probe stopped, taken off the list, and its XNQOS released.
void liveQosInstRelease(liveQosInst_s* qos) {
  qos->running = 0;
  Release(qos);
}
DETIP_NATIVE(sub_82232958, liveQosInstRelease);

// meLiveQosSetupForResults(qos): one slot per search result, from the result's address, session id and key.
void meLiveQosSetupForResults(liveQosInst_s* qos) {
  liveSearchResults_s* results = liveSearchGetResults();
  meLiveQosSetupMemAlloc(qos, static_cast<uint32_t>(results->count));
  for (int32_t i = 0; i < static_cast<int32_t>(qos->count); ++i) {
    ds::dsLinkedListNode_s* node = results->sentinel.nextPtr;
    for (int32_t n = 0; node != nullptr && n != i; ++n) {
      node = node->nextPtr;
    }
    // Retail quirk: with fewer results than the count the slot is filled from the fields of a result at address 0.
    if (node == nullptr) {
      continue;
    }
    liveSearchResultsUnit_s* unit = OwnerOf<liveSearchResultsUnit_s>(node);
    FillSlot(qos, static_cast<uint32_t>(i), &unit->info.hostAddress, &unit->info.sessionId, &unit->info.keyExchangeKey);
  }
}
DETIP_NATIVE(sub_822329B0, meLiveQosSetupForResults);

// meLiveQosSetupForSession(qos, inst): one slot per user of the session's group: the user's XNADDR for the session's
// key, with the session's id and key. Retail only calls it with no instance, so the optimiser folded the instance to
// address 0 and the count, the users and the session's id and key come from the low addresses an instance at 0 would
// have; their count reads 0 there, which natively is a probe of no slots.
void meLiveQosSetupForSession(liveQosInst_s* qos, liveSessionInst_s* inst) {
  if (inst == nullptr) {
    meLiveQosSetupMemAlloc(qos, 0);
    return;
  }
  meLiveQosSetupMemAlloc(qos, inst->group.uniqueRemoteCount);
  for (int32_t i = 0; i < static_cast<int32_t>(qos->count); ++i) {
    const uint32_t key = ResolveKey(inst->group.inst->key) & 0xFF;
    liveSessionUser_s* user = GroupMember(&inst->group, static_cast<uint8_t>(inst->group.uniqueRemoteKeys[i]));
    FillSlot(qos, static_cast<uint32_t>(i), &user->xboxAddresses[key], &inst->info.sessionId, &inst->info.keyExchangeKey);
  }
}
DETIP_NATIVE(sub_82232AF8, meLiveQosSetupForSession);

// meLiveQosSetupForSingle(qos, xnaddr, xnkid, xnkey): one slot, of that machine.
void meLiveQosSetupForSingle(liveQosInst_s* qos, const platform::online::XnAddr_s* xnaddr, const platform::online::XnKid_s* xnkid, const platform::online::XnKey_s* xnkey) {
  meLiveQosSetupMemAlloc(qos, 1);
  FillSlot(qos, 0, xnaddr, xnkid, xnkey);
}
DETIP_NATIVE(sub_82232CC0, meLiveQosSetupForSingle);

// meLiveQosSetupMemAlloc(qos, count): the probe's count set and its pointer arrays and slots cleared.
void meLiveQosSetupMemAlloc(liveQosInst_s* qos, uint32_t count) {
  qos->count = count;
  std::memset(qos->addressPtrs, 0, sizeof(qos->addressPtrs));
  std::memset(qos->idPtrs, 0, sizeof(qos->idPtrs));
  std::memset(qos->keyPtrs, 0, sizeof(qos->keyPtrs));
  std::memset(qos->addresses, 0, sizeof(qos->addresses));
  std::memset(qos->ids, 0, sizeof(qos->ids));
  std::memset(qos->keys, 0, sizeof(qos->keys));
}
DETIP_NATIVE(sub_82232DB8, meLiveQosSetupMemAlloc);

// liveQosRelease() (name proposed: the QoS sub process's release): every running probe stopped and released. Returns
// 0.
int32_t liveQosRelease() {
  for (ds::dsLinkedListNode_s* node = liveQosGetList()->nextPtr; node != nullptr; node = liveQosGetList()->nextPtr) {
    liveQosInst_s* qos = OwnerOf<liveQosInst_s>(node);
    qos->running = 0;
    Release(qos);
  }
  return 0;
}
DETIP_NATIVE(sub_82232E68, liveQosRelease);

}  // namespace detip::native::live
