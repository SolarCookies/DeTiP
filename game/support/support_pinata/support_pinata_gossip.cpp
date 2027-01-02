// support_pinata_gossip, native: the gossip pinatas tell: picking a gossip line a player has not heard yet, and whether
// a user may see the gossip other players created.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/pinataactor/pinataactor_accessory_types.h"
#include "game/player/player_types.h"
#include "game/scene/scene_pinata_target.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/support/support_pinata_animal_types.h"
#include "ml/ml_fpu.h"
#include "game/live/live_online_pending.h"
#include "platform/platform_online.h"

namespace detip::native::support {

using namespace pinata_animal;

namespace {

// The live state the gossip needs (signed in online, connected), and the privilege of user made content.
constexpr int32_t kSignedInOnline = 2;
constexpr uint32_t kPrivilegeUserContent = 254;

// liveUserPrivilegeCanViewUserCreateContent's answers: 1 denied, 2 friends only.
constexpr int32_t kViewDenied = 1;
constexpr int32_t kViewFriendsOnly = 2;

// The classes whose stats carry gossip, and the targets whose occupant a flagged entry gives.
constexpr int32_t kTagClassAnimalGossip = 2;
constexpr int32_t kTagClassHelperGossip = 30;
constexpr int32_t kTargetFlagged = 0x82;

constexpr uint32_t kAnyLevel = 9999;  // the level of the tutorial's player in just for fun mode
constexpr uint32_t kMaxLevel = 255;

constexpr uint32_t kAssetArraySize = 256;
constexpr uint32_t kAidNameSize = 128;

// Whether a phrase is gossip for a player of that level; a level past the greatest suits every phrase.
bool SuitsLevel(const pinataactor::pinataactorSpeechPhraseAsset_s& phrase, uint32_t level) {
  return level > kMaxLevel || (static_cast<int32_t>(level) >= phrase.minLevel && static_cast<int32_t>(level) <= phrase.maxLevel);
}

// Whether the player's heard lines (playerConversations_s::speechbubbleItems) have the phrase's text from that tag.
bool WasHeard(const ds::dsList2_s* heard, int32_t tag, const pinataactor::pinataactorSpeechPhraseAsset_s& phrase) {
  const auto* end = reinterpret_cast<const player::playerConversationsItem_s*>(heard->top.get());
  for (const auto* item = reinterpret_cast<const player::playerConversationsItem_s*>(heard->base.get()); item < end; ++item) {
    if (item->talkerTag == tag && asset::assetIdIsEqual(phrase.text.c_str(), item->loctextId) != 0) {
      return true;
    }
  }
  return false;
}

}  // namespace

// meFindFlaggedEntryValue(owner) (name proposed): the first occupant a target of the owner's target group gives among
// the targets of type 0x02 or 0x80, null when none does. Retail quirk: a list entry without a handle reads its target's
// type from address 20.
avatar::avatarInst_s* meFindFlaggedEntryValue(const scene::scenePinataTargetHandle_s* owner) {
  const ds::dsHandleUnit_s* holder = *owner;
  if (holder == nullptr) {
    return nullptr;
  }
  const auto* group = static_cast<const scene::scenePinataTargetGroupUnit_s*>(holder->object.get());
  if (group == nullptr) {
    return nullptr;
  }
  const uint8_t* end = group->targetList.top;
  for (const uint8_t* entry = group->targetList.base; entry < end; entry += sizeof(scene::scenePinataTargetHandle_s)) {
    const scene::scenePinataTargetHandle_s item = *reinterpret_cast<const scene::scenePinataTargetHandle_s*>(entry);
    const auto* target = item != nullptr ? static_cast<const scene::scenePinataTarget_s*>(item->object.get()) : nullptr;
    if ((target->type & kTargetFlagged) == 0) {
      continue;
    }
    avatar::avatarInst_s* value = scene::scenePinataTargetGetFirstOccupant(&item);
    if (value != nullptr) {
      return value;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_825791F8, meFindFlaggedEntryValue);

// IsUserOnlineReady(user): nonzero when the user is signed in online, the box's live state is signed in and connected,
// the user has the user content privilege and may see content from more than just friends.
uint32_t IsUserOnlineReady(uint32_t user) {
  if (platform::online::GetSignInState(user) == platform::online::SignInState::kNotSignedIn) {
    return 0;
  }
  if (live::liveGetSignInState() != kSignedInOnline) {
    return 0;
  }
  if (static_cast<int32_t>(platform::online::GetSignInState(user)) != kSignedInOnline) {
    return 0;
  }
  if (live::liveGetConnectionState() != kSignedInOnline) {
    return 0;
  }
  int32_t allowed = 0;
  platform::online::UserCheckPrivilege(user, kPrivilegeUserContent, &allowed);
  if (allowed == 0) {
    return 0;
  }
  return live::liveUserPrivilegeCanViewUserCreateContent(user) != kViewDenied ? 1u : 0u;
}
DETIP_NATIVE(sub_82579290, IsUserOnlineReady);

// IsUserOnlineAndNotFriendsOnly(user) (name proposed): nonzero when the user is online ready and may see content from
// others than friends only; 0 when not ready.
uint32_t IsUserOnlineAndNotFriendsOnly(uint32_t user) {
  const uint32_t ready = IsUserOnlineReady(user);
  if (ready == 0) {
    return ready;
  }
  int32_t allowed = 0;
  platform::online::UserCheckPrivilege(user, kPrivilegeUserContent, &allowed);
  return live::liveUserPrivilegeCanViewUserCreateContent(user) != kViewFriendsOnly ? 1u : 0u;
}
DETIP_NATIVE(sub_82579340, IsUserOnlineAndNotFriendsOnly);

// meGetGossip(tag, player, out, any): a gossip line of an animal's or helper's stats the player can hear, its name in
// out (cleared first). Nonzero when one was found.
uint32_t meGetGossip(int32_t tag, player::playerInst_s* player, char* out, uint32_t any) {
  out[0] = 0;
  stats::statsManagerUnit_s* unit = StatsOpen(tag);
  if (unit == nullptr) {
    return 0;
  }
  uint32_t result = 0;
  const stats::statsCommon_s* stats = unit->common;
  if (stats != nullptr) {
    const int32_t tagClass = supportPinataTagClassify(tag);
    const char* list = nullptr;
    if (tagClass == kTagClassAnimalGossip) {
      list = stats::statsActorAnimalGetGossipPattern(stats);
    } else if (tagClass == kTagClassHelperGossip) {
      list = stats::statsActorHelperGetGossipPattern(stats);
    }
    if (list != nullptr) {
      result = meSelectGossipAid(tag, player, list, out, any);
    }
  }
  StatsClose(unit);
  return result;
}
DETIP_NATIVE(sub_825793B0, meGetGossip);

// meSelectGossipAid(tag, player, list, out, any): a gossip line of the list, from a random start, that suits the
// player's level and that the player has not heard from this tag yet (any takes the first that suits the level); its
// name copied to out. Nonzero when one was found. The asset id array is freed as assetIdArrayFree does (the original
// inlines it).
uint32_t meSelectGossipAid(int32_t tag, player::playerInst_s* player, const char* list, char* out, uint32_t any) {
  uint32_t level = kAnyLevel;
  if (player::playerInstGetJustForFunFlag() == 0 || player::playerInstGetTutorialPlayer() != player) {
    level = player::playerInstGetGossipLevel(player);
  }
  asset::assetIdArray_s* array = asset::assetIdArrayAllocX(kAssetArraySize, 0);
  asset::assetDbGetList(array, list);
  uint32_t found = 0;
  const uint32_t count = array->aidList.listSize;
  if (count != 0) {
    const ds::dsList2_s* heard = player::playerInstGetHeardGossip(player);
    const uint32_t seed = NextRandomSeed();
    const float scaled = RandomUnit(seed) * static_cast<float>(static_cast<int32_t>(count));
    uint32_t index = static_cast<uint32_t>(static_cast<int32_t>(scaled));
    for (uint32_t tries = 0; tries < count; ++tries) {
      const char* name = reinterpret_cast<const char*>(array->aidList.base.get() + static_cast<uint32_t>(array->aidList.blockSize) * index);
      const auto* gossip = static_cast<const pinataactor::pinataactorSpeechPhraseAsset_s*>(asset::assetManOpen(name));
      bool suits = false;
      if (gossip != nullptr) {
        suits = SuitsLevel(*gossip, level) && (any != 0 || !WasHeard(heard, tag, *gossip));
        asset::assetManCloseData(gossip);
      }
      if (suits) {
        libcmt::strncpy_s(out, kAidNameSize, name, kAidNameSize - 1);
        found = 1;
        break;
      }
      index = (index + 1) % count;
    }
  }
  asset::assetIdArrayFree(array);
  return found;
}
DETIP_NATIVE(sub_82579450, meSelectGossipAid);

}  // namespace detip::native::support
