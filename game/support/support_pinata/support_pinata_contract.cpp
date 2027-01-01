// support_pinata_contract, native: the helpers who hand out contracts, the contract of each helper and back, and the
// competition lobby's details sent to the session's members.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/live/live_types.h"
#include "game/support/support_pinata_service_pending.h"
#include "game/support/support_pinata_service_types.h"
#include "game/support/support_pinata_shop_support.h"

namespace detip::native::support {

namespace {

// The lobby details message, its channel and the tag it carries (the title id).
constexpr uint32_t kMsgLobbyDetails = 428;
constexpr uint32_t kLobbyChannel = 4;
constexpr uint32_t kLobbyTag = 0x4D53085F;

// The current session's member slots, the session whose details are sent (the competition's, key 1), and the member
// properties a member is sent the details by: connected, not local.
constexpr int32_t kSessionMemberSlots = 4;
constexpr uint32_t kLobbySessionKey = 1;
constexpr uint32_t kPlayerConnected = 1;
constexpr uint32_t kPlayerLocal = 2;

// The tags without a contract or a helper.
constexpr int32_t kTagNone = 1;

// A 64 bit xuid as the two words the message keeps, the high word first.
void StoreXuid(uint32_t* words, uint64_t xuid) {
  words[0] = static_cast<uint32_t>(xuid >> 32);
  words[1] = static_cast<uint32_t>(xuid);
}

// The user of one of the session group's member slots, null for none and outside the slots.
const live::liveSessionUser_s* MemberUser(const live::liveSessionInst_s* session, int32_t slot) {
  if (slot < 0 || slot >= kSessionMemberSlots) {
    return nullptr;
  }
  return session->group.slots[slot].member.get();
}

}  // namespace

// meSendCompetitionLobbyDetails() (name proposed): the competition lobby's details (the competition session's network
// word and session info) sent to every connected member of the current session that is not this box, unless the
// session its group belongs to is up and not hosting. Retail quirk: our own member slot is read without a check, so a
// box outside the session (key -1) reads before the first slot, and the competition session is read without one too;
// natively those give the xuid 0 and empty details.
void meSendCompetitionLobbyDetails() {
  live::liveSessionInst_s* const session = live::liveSessionsGetInstance(pinata_shop::kSessionKeyCurrent);
  if (session == nullptr) {
    return;
  }
  const live::liveSessionInst_s* const owner = session->group.inst.get();
  if (owner != nullptr && owner->mode != 0 && owner->hosting == 0) {
    return;
  }
  supportPinataLobbyDetailsMsg_s data{};
  data.zero = 0;
  const live::liveSessionUser_s* const ours = MemberUser(session, static_cast<int8_t>(pinata_shop::LocalSessionKey()));
  StoreXuid(data.ownXuid, ours != nullptr ? ours->id : 0u);
  data.tag = kLobbyTag;
  if (const live::liveSessionInst_s* const lobby = live::liveSessionsGetInstance(kLobbySessionKey); lobby != nullptr) {
    data.detailsWord = lobby->network;
    std::memcpy(data.details, &lobby->info, kLobbyDetailsSize);
  }
  for (int32_t member = 0; member < kSessionMemberSlots; member = static_cast<int8_t>(member + 1)) {
    const live::liveSessionUser_s* const player = MemberUser(session, member);
    if (player == nullptr) {
      continue;
    }
    const uint32_t properties = player->properties;
    if ((properties & kPlayerConnected) == 0 || (properties & kPlayerLocal) != 0) {
      continue;
    }
    StoreXuid(data.memberXuid, player->id);
    live::liveSessionSendMessage(0, 1, static_cast<uint32_t>(member), 1, kMsgLobbyDetails, kLobbyChannel, &data, nullptr, 0);
  }
}
DETIP_NATIVE(sub_82574840, meSendCompetitionLobbyDetails);

// supportPinataContractGetContractForHelper(helper): the contract tag a helper hands out, 1 (none) for anyone else.
int32_t supportPinataContractGetContractForHelper(int32_t helper) {
  switch (helper) {
    case 382:
      return 1868;
    case 386:
      return 1867;
    case 389:
      return 1871;
    case 397:
      return 1870;
    case 398:
      return 1869;
    case 399:
      return 1872;
    default:
      return kTagNone;
  }
}
DETIP_NATIVE(sub_825749D8, supportPinataContractGetContractForHelper);

// supportPinataContractGetHelperForContract(contract): the helper who hands out a contract, 1 (none) for another tag.
int32_t supportPinataContractGetHelperForContract(int32_t contract) {
  switch (contract) {
    case 1867:
      return 386;
    case 1868:
      return 382;
    case 1869:
      return 398;
    case 1870:
      return 397;
    case 1871:
      return 389;
    case 1872:
      return 399;
    default:
      return kTagNone;
  }
}
DETIP_NATIVE(sub_82574A78, supportPinataContractGetHelperForContract);

}  // namespace detip::native::support
