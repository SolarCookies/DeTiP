// entity_avatar_pinata_crate_mode, native: the crate's modes (stage 1 entity_avatar_pinata_crate.cpp): a new mode and
// what a loaded crate takes up again, and the surprise crate's bonus, contents and their spawning.

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_parts.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_support.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/obj/obj.h"
#include "game/player/player_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::entity {

using namespace crate;

namespace {

// The ui hears whether the crate's message has text (697, the flag at +4).
constexpr uint32_t kMsgMessageWritten = 697;

// The received crate's use ability, the ready crate's command action (group and slot 3, the action 128 it offers).
constexpr uint32_t kAbilityReceived = 83;
constexpr uint32_t kActionGroup = 3;
constexpr uint32_t kActionCommand = 128;

// The crate's anims.
constexpr const char* kAnimRest = "rest1";
constexpr const char* kAnimStand = "stand";
constexpr const char* kAnimOpen = "open";
constexpr const char* kAnimClosing = "closing";
constexpr const char* kAnimDisappear = "disappear";

// How a stored avatar hides as it goes to the party (7).
constexpr uint32_t kHideToParty = 7;
constexpr int32_t kUnitModeDone = 4;

// The crate opened character event (1831) with the surprise's lines: the bonus (173) and the spawned contents (172).
constexpr uint32_t kEventCrateOpened = 1831;
constexpr uint32_t kLineSurpriseBonus = 173;
constexpr uint32_t kLineSurpriseSpawned = 172;
constexpr uint32_t kNone = 0xFFFFFFFFu;

// The surprises: coins (1) credit 500 to 800 (0x82161768 and 0x821614D4), calm (2) and anger (3) the garden's pinatas.
constexpr int32_t kSurpriseCoins = 1;
constexpr int32_t kSurpriseCalm = 2;
constexpr int32_t kSurpriseAnger = 3;
constexpr float kCoinsBase = 500.0f;
constexpr float kCoinsSpread = 300.0f;

// SpaceCheck2's kinds per surprise, the tags each loads (the anger surprise's are the host's unlocked tags of 467 to
// 473, 467 always), and the most it loads.
constexpr uint32_t kSurpriseSpaceCoins = 22;
constexpr uint32_t kSurpriseSpaceCalm = 35;
constexpr uint32_t kSurpriseSpaceAnger = 28;
constexpr uint32_t kSurpriseSpaceNone = 45;
constexpr int32_t kCoinsTags[] = {999, 1000, 1001, 1002};
constexpr int32_t kCalmTags[] = {1353, 1370, 1371, 1373};
constexpr int32_t kSurpriseTagFirst = 467;
constexpr int32_t kSurpriseTagEnd = 474;
constexpr uint32_t kMaxSurpriseTags = kCrateSurpriseUnits;

// The spawned booty: lifted 5 above the crate (0x820E6E90), one to three piles (0x820E6F80 2) in a radius of 10
// (0x8210A9F4).
constexpr float kSpawnLift = 5.0f;
constexpr float kSpawnCopies = 2.0f;
constexpr float kSpawnRadius = 10.0f;

// The session the local test asks about (the current group's, 101).
constexpr uint32_t kSessionCurrentGroup = 101;

// The stats name buffer statsCommonGetStatsAidFromTag fills.
constexpr uint32_t kStatsNameSize = 288;

// The host sends the crate's new mode.
void SendModeIfHosting(avatarInst_s* crate) {
  if (IsHosting()) {
    entityAvatarPinataCrateNetSyncSendMode(crate);
  }
}

// The crate opened character event with `line`: from the table when the player who directed the crate is on this box,
// else sent over the net to them.
void SendOpenedEvent(const pinatajuice::pinatajuiceInst_s* juice, uint32_t line, bool local) {
  if (local) {
    game::gameEventSendCharacterFromTableEx(kEventCrateOpened, line, kNone, nullptr, nullptr, 0, 0, 0, nullptr, 0, 0, 0, 1, kNone, 0, kNone);
    return;
  }
  game_event::gameEventNetSyncSendCharacterEvent(juice->lastDirectedBy, kEventCrateOpened, line, 0, nullptr, 0);
}

// Whether the garden's budget has room for a tag.
bool Fits(int32_t tag) {
  return garden::gardenBudgetGetIsTagAvailable(tag, support::supportPinataTagClassify(tag)) != 0;
}

}  // namespace

// _entityAvatarPinataCrateInstSetMode(crate, mode): a new mode. Leaving mode 3 cleans the message and tells the ui
// whether it has text (697). Received (1): received next, its cash level kept, the use ability on the host, the rest
// anim and the received interface. Ready (2): its name shown, the command action offered, the stand anim. Sending (4):
// it syncs, its avatars are sent, it cannot be used; with its animals hidden the host hides each stored avatar (and
// drops them when its contents go too) and it disappears, else they are set up to hide and it opens. Closing (5) and
// disappearing (6) play their anims and end interaction; freed (7) lets its storage go (and the crate when it is to be
// destroyed); a surprise (8) chooses its contents. The host sends modes 1 and 4 to 6. (The original returns what the
// last call leaves in r3; nothing reads it.)
void _entityAvatarPinataCrateInstSetMode(avatarInst_s* crate, int32_t mode) {
  entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  const int32_t old = part->mode;
  if (mode == old) {
    return;
  }
  if (old == kCrateModeMessage) {
    struct MessageWrittenMsg {
      obj::objMsg_s head;
      uint32_t hasText;
    };
    gl::glStringUnicodeReplaceFunnyBracketsWithSpaces(part->message, kCrateMessageLength);
    MessageWrittenMsg msg;
    obj::objMsgInit(&msg.head, kMsgMessageWritten);
    msg.hasText = xapi::lstrlenW(part->message) > 0 ? 1u : 0u;
    ui::uiSystemMessageHandler(&msg);
  }
  part->mode = mode;
  obj::objInst_s* inst = avatar_support::AsObj(crate);
  switch (mode) {
    case kCrateModeReceived: {
      const uint32_t properties = part->properties;
      const uint32_t cash = part->cash;
      part->preferredMode = kCrateModeReceived;
      part->properties = (properties & ~kCratePropertyNamed) | kCratePropertyHostOnly;
      part->readOnlyCashLevel = cash;
      if (!IsClient()) {
        support::supportPinataMsg_Send_AbilityModify(crate, kAbilityReceived, 1u);
      }
      PlayAnim(crate, kAnimRest);
      meEntityAvatarPinataCrateInstSetupInterfaceForReceived(crate);
      SendModeIfHosting(crate);
      return;
    }
    case kCrateModeReady: {
      uint32_t action[4] = {};  // the action's kind (+0) and whether it is offered (+12)
      part->preferredMode = kCrateModeReady;
      entityAvatarPinataCrate_meRefreshNameDisplay(crate);
      Juice(crate)->display.nameIndex = -1;
      support::supportPinataMsg_Send_ActionQuery(crate, kActionGroup, kActionGroup, action);
      action[3] = 1;
      action[0] = kActionCommand;
      support::supportPinataMsg_Send_ActionModify(crate, kActionGroup, kActionGroup, action);
      part->properties = (part->properties & ~kCratePropertyNamed) | kCratePropertyReady;
      PlayAnim(crate, kAnimStand);
      return;
    }
    case kCrateModeSending: {
      inst->_netsync.properties |= obj::kNetSyncAlwaysSync;
      inst->_netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(inst);
      entityAvatarPinataCrateSendingAvatars(crate);
      pinataobj::pinataobjSetInteractionPossible(crate, 0u);
      if ((part->properties & kCratePropertyHideAnimals) != 0) {
        if (!IsClient()) {
          for (uint32_t i = 0; i < part->storage.maxObj; ++i) {
            entityAvatarPinataCrateStorageUnit_s& unit = part->storage.units[i];
            avatarInst_s* avatar = unit.target;
            if (avatar != nullptr) {
              support::supportPinataAvatarHideRemove(avatar, kHideToParty);
              support::meSupportPinataAvatarHideSendMessage(avatar, crate, 1u, kHideToParty);
              if (part->destroyContentsWhenComplete != 0) {
                RemoveFromScene(unit.target);
                unit.target = nullptr;
              }
            }
            unit.mode = kUnitModeDone;
          }
        }
        _entityAvatarPinataCrateInstSetMode(crate, kCrateModeDisappearing);
      } else {
        entityAvatarPinataCrateStorageSetupHideAnimals(crate);
        PlayAnim(crate, kAnimOpen);
      }
      SendModeIfHosting(crate);
      return;
    }
    case kCrateModeClosing:
      PlayAnim(crate, kAnimClosing);
      pinataobj::pinataobjSetInteractionPossible(crate, 0u);
      SendModeIfHosting(crate);
      return;
    case kCrateModeDisappearing:
      PlayAnim(crate, kAnimDisappear);
      pinataobj::pinataobjSetInteractionPossible(crate, 0u);
      SendModeIfHosting(crate);
      return;
    case kCrateModeFreed:
      inst->_netsync.properties &= ~obj::kNetSyncAlwaysSync;
      inst->_netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(inst);
      entityAvatarPinataCrateStorageFree(crate, 0u);
      if (part->destroyWhenComplete != 0) {
        scene::sceneAvatarRemoveInstX(crate);
      }
      return;
    case kCrateModeSurprise:
      entityAvatarPinataCrate_meChooseContents(crate);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8232DCD0, _entityAvatarPinataCrateInstSetMode);

// _entityAvatarPinataCrateDoStuffWhenLoaded(crate): a loaded crate takes up what its mode shows: a received one its
// interface, a sending one its hidden animals and the open anim, closing and disappearing ones their anims, and a
// surprise is chosen again (from mode 0).
void _entityAvatarPinataCrateDoStuffWhenLoaded(avatarInst_s* crate) {
  entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  switch (part->mode) {
    case kCrateModeReceived:
      meEntityAvatarPinataCrateInstSetupInterfaceForReceived(crate);
      break;
    case kCrateModeSending:
      entityAvatarPinataCrateStorageSetupHideAnimals(crate);
      PlayAnim(crate, kAnimOpen);
      break;
    case kCrateModeClosing:
      PlayAnim(crate, kAnimClosing);
      break;
    case kCrateModeDisappearing:
      PlayAnim(crate, kAnimDisappear);
      break;
    case kCrateModeSurprise:
      part->mode = kCrateModeNone;
      _entityAvatarPinataCrateInstSetMode(crate, kCrateModeSurprise);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8232E128, _entityAvatarPinataCrateDoStuffWhenLoaded);

// entityAvatarPinataCrate_meGiveBonus(crate, kind) (name proposed): a surprise's bonus: coins (1) credit 500 to 800 to
// the local player (the tutorial's player in the tutorial or just for fun mode), calm (2) or anger (3) the garden's
// pinatas; then the opened event with line 173 goes to the player who directed the crate.
void entityAvatarPinataCrate_meGiveBonus(avatarInst_s* crate, int32_t kind) {
  if (kind == kSurpriseCoins) {
    player::playerInst_s* player = nullptr;
    if (player::playerInstGetTutorialFlag() != 0 || player::playerInstGetJustForFunFlag() != 0) {
      player = player::playerInstGetTutorialPlayer();
    }
    if (player == nullptr) {
      player = player::playerInstGetLocalPlayer();
    }
    if (player != nullptr) {
      const uint32_t seed = NextRandomSeed();
      const int32_t amount = static_cast<int32_t>(RandomUnit(seed) * kCoinsSpread + kCoinsBase);
      player::playerCreditsCredit(player, static_cast<uint32_t>(amount));
    }
  } else if (kind == kSurpriseCalm) {
    support::supportPinataSceneCalmGardenPinatas();  // the original passes 8 in r3; the function takes nothing
  } else if (kind == kSurpriseAnger) {
    support::supportPinataScriptAngerGardenPinatas();  // likewise
  }
  const pinatajuice::pinatajuiceInst_s* juice = Juice(crate);
  SendOpenedEvent(juice, kLineSurpriseBonus, pinatajuice::pinatajuiceGetLastDirectedByIsLocal(juice) != 0);
}
DETIP_NATIVE(sub_8232EA28, entityAvatarPinataCrate_meGiveBonus);

// entityAvatarPinataCrate_meChooseContents(crate) (name proposed): a surprise crate on the host: interaction ends and
// its tags are chosen by kind (coins 999 to 1002, calm 1353 to 1373, anger the host's unlocked tags of 467 to 473).
// When the garden has no room for the kind the bonus is given instead, the crate blown into parts and removed; else up
// to four tags (at random when there are more) are loaded into its load units, which the tick waits for.
void entityAvatarPinataCrate_meChooseContents(avatarInst_s* crate) {
  entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  int32_t tags[kSurpriseTagEnd - kSurpriseTagFirst] = {};
  uint32_t count = 0;
  pinatajuice::pinatajuiceInst_s* juice = Juice(crate);
  if (juice != nullptr) {
    juice->interactionPossible = 0;
    SendInteraction(juice, 0u);
  }
  if (IsClient()) {
    return;
  }
  const int32_t kind = part->surprise.surpriseType;
  uint32_t space = kSurpriseSpaceNone;
  if (kind == kSurpriseCoins || kind == kSurpriseCalm) {
    space = kind == kSurpriseCoins ? kSurpriseSpaceCoins : kSurpriseSpaceCalm;
    count = 4;
    const int32_t* chosen = kind == kSurpriseCoins ? kCoinsTags : kCalmTags;
    for (uint32_t i = 0; i < 4; ++i) {
      tags[i] = chosen[i];
    }
  } else if (kind == kSurpriseAnger) {
    const ui::uiGameShopUnlockablesManagerInst_s* const unlockables = player::playerMainGetHost()->profile->unlockables;
    space = kSurpriseSpaceAnger;
    for (int32_t tag = kSurpriseTagFirst; tag < kSurpriseTagEnd; ++tag) {
      if (ui::uiGameShopUnlockablesManagerInstHasUnlockedEntry(unlockables, tag) != 0 || tag == kSurpriseTagFirst) {
        tags[count] = tag;
        ++count;
      }
    }
  }
  if (garden::SpaceCheck2(space) != 0) {
    entityAvatarPinataCrate_meGiveBonus(crate, part->surprise.surpriseType);
    BlowIntoParts(crate);
    scene::sceneAvatarRemoveInstX(crate);
    return;
  }
  char statsName[kStatsNameSize];
  uint8_t aid[avatar::kAidSize];
  for (uint32_t i = 0;; ++i) {
    if (i >= (std::min(count, kMaxSurpriseTags))) {
      return;
    }
    const int32_t tag = count > kMaxSurpriseTags ? tags[DrawIndex(count)] : tags[i];
    stats::statsCommonGetStatsAidFromTag(tag, statsName);
    asset::statsCommonGetStatsAidFromTag(statsName, aid);
    asset::assetDbPackageManagerLoadBundlesX(aid, &part->surprise.loadUnits[i].unit, 0u, 1);
    part->surprise.tags[i] = tag;
  }
}
DETIP_NATIVE(sub_8232E2B8, entityAvatarPinataCrate_meChooseContents);

// entityAvatarPinataCrate_meSpawnContents(crate): the loaded surprise comes out: the crate is blown into parts and
// removed; from a random tag on, each tag the garden has room for is made into one to three booty piles above where the
// crate stood (going on to the next tag after each run), until one does not fit. The load units are freed, and the
// opened event with line 172 goes to the player who directed the crate.
void entityAvatarPinataCrate_meSpawnContents(avatarInst_s* crate) {
  entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  ml::mlVec pos;
  app::appScene_s* scene = crate->scene;
  avatar::avatarPosGet(crate, &pos);
  pos.y += kSpawnLift;
  uint32_t count = 0;
  for (uint32_t k = 0; k < kCrateSurpriseUnits; ++k) {
    if (part->surprise.tags[k] != kTagNone) {
      ++count;
    }
  }
  BlowIntoParts(crate);
  RemoveFromScene(crate);
  if (count != 0) {
    auto copies = [] {
      const uint32_t seed = NextRandomSeed();
      return static_cast<int32_t>(RandomUnit(seed) * kSpawnCopies + 1.0f);
    };
    uint32_t index = DrawIndex(count);
    int32_t left = copies();
    if (Fits(part->surprise.tags[index])) {
      do {
        const int32_t tag = part->surprise.tags[index];
        support::meCreateBootyAtPos(scene, &pos, kSpawnRadius, &tag, 1u, 0u, 1u);
        --left;
        if (!(left > 0)) {
          const uint32_t next = index + 1;
          const uint32_t laps = next / count;
          index = next - laps * count;
          left = copies();
        }
      } while (Fits(part->surprise.tags[index]));
    }
  }
  for (uint32_t k = 0; k < kCrateSurpriseUnits; ++k) {
    asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&part->surprise.loadUnits[k].unit);
  }
  const pinatajuice::pinatajuiceInst_s* juice = Juice(crate);
  const uint32_t key = juice->lastDirectedBy;
  bool local = static_cast<int8_t>(obj::objIdIsLocal(key, kSessionCurrentGroup)) == -1;
  if (!local) {
    local = live::liveSessionInstIsUserLocal(0u, key) != 0;
  }
  SendOpenedEvent(juice, kLineSurpriseSpawned, local);
}
DETIP_NATIVE(sub_8232E628, entityAvatarPinataCrate_meSpawnContents);

}  // namespace detip::native::entity
