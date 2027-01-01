// entity_avatar_pinata_crate_inst, native: the crate's own steps (stage 1 entity_avatar_pinata_crate.cpp): its cash,
// its name display, its message and names checked by Live's string verify, whether there is room to unpack it, what
// unpacking and breaking it do, and sending it.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/budget/budget.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_parts.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_support.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::entity {

using namespace crate;

namespace {

// The juice's display flag the name refresh sets.
constexpr uint32_t kNameShown = 1;

// The setup interface message (296): the action group and slot (3, 3) and the action it fills; then action 130 (the
// unpack) offered.
constexpr uint32_t kMsgSetupInterface = 296;
constexpr uint32_t kActionGroup = 3;
constexpr uint32_t kActionUnpack = 130;

// The low space and crate opened character event (1831) and its character (43).
constexpr uint32_t kEventCrate = 1831;
constexpr uint32_t kCharacterLowSpace = 43;
constexpr uint32_t kNone = 0xFFFFFFFFu;

// The tag classes the unpack check tells apart: an animal (0) and an egg (12), whose stats name the tag it stands for
// (statsAvatarEgg_s.produceDb).
constexpr int32_t kTagClassAnimal = 0;
constexpr int32_t kTagClassPacked = 12;

// The crate's localised texts (the loc text asset "crateGameLoctextRef", group "crate") and the keyboard's.
constexpr const char* kLocTextRef = "crateGameLoctextRef";
constexpr const char* kMessageLocText = "crateMessageLocText";
constexpr const char* kLocGroup = "crate";
constexpr const char16_t kFormatString[] = u"%s";  // 0x8212D438
constexpr const char16_t kEmptyMessage[] = u"";    // 0x82119F44

// The string verify: signed in to Live (2), the flags the crate adds (8, and 4 when the verify is not run) and the task
// a verify that is not run is given.
constexpr int32_t kLiveSignedIn = 2;
constexpr uint32_t kVerifyFlagCrate = 8;
constexpr uint32_t kVerifyFlagNotRun = 4;
constexpr uint32_t kVerifyNotRun = 4304;

// The unpack ability and the free that unpacks.
constexpr uint32_t kAbilityUnpack = 130;
constexpr uint32_t kFreeUnpacked = 1;

// The send: the flags (+1 make the stored params avatars, +2 destroy when complete, +4 destroy the contents, +8 from
// the shop, +0x10 a mystery, +0x20 to oneself, +0x80 a gift), the player stats it sets and the texts it falls back to.
constexpr uint32_t kSendMakeAvatars = 0x1;
constexpr uint32_t kSendFromShop = 0x8;
constexpr uint32_t kSendMystery = 0x10;
constexpr uint32_t kSendToSelf = 0x20;
constexpr uint32_t kSendGift = 0x80;
constexpr uint32_t kStatSentToFriend = 9256;
constexpr uint32_t kStatSentToStranger = 9255;
constexpr uint32_t kStatSentTrap = 9347;
constexpr const char16_t kDescriptionFormat[] = u"Cash: %d. Contents: %d x %S.";  // 0x8212D464
constexpr uint32_t kDescriptionSize = 2048;

// The content tags that mark a digital object's kind, and the crates of tags 175 to 177 (the shop's).
constexpr int32_t kContentKind4 = 32;
constexpr int32_t kContentKind32 = 29;
constexpr int32_t kContentKind512 = 798;
constexpr int32_t kContentGift = 140;
constexpr int32_t kTagShopCrateFirst = 175;
constexpr int32_t kTagShopCrateLast = 177;

// The abilities a sent crate loses.
constexpr uint32_t kAbilitySendA = 122;
constexpr uint32_t kAbilitySendB = 129;

// The localised text of `name` in the crate's group of the loc text asset `ref`.
const char16_t* LocText(const char* ref, const char* name) {
  uint8_t aid[avatar::kAidSize * 2] = {};
  game::gameAssetRefGetAid(ref, aid);
  return ui::uiLocTextGetTextById(aid, kLocGroup, name);
}

}  // namespace

// entityAvatarPinataCrateInstSetCash(inst, cash): the crate's cash; the host keeps its lowest.
void entityAvatarPinataCrateInstSetCash(avatarInst_s* inst, uint32_t cash) {
  entityAvatarPinataCrateInst_s* part = CrateOf(inst);
  part->cash = cash;
  if (!IsClient() && cash < part->readOnlyCashLevel) {
    part->readOnlyCashLevel = cash;
  }
}
DETIP_NATIVE(sub_8232D4F8, entityAvatarPinataCrateInstSetCash);

// entityAvatarPinataCrate_meGetStatsKind(inst) (name proposed): the kind in the crate's juice's stats (its crate
// record's kind, +840 on the console). Retail quirk: without stats the original reads guest address 0; natively that is 0.
uint32_t entityAvatarPinataCrate_meGetStatsKind(avatarInst_s* inst) {
  const pinatajuice::pinatajuiceInst_s* juice = Juice(inst);
  if (juice != nullptr && juice->statsUnit.get() != nullptr) {
    return static_cast<uint32_t>(stats::StatsAs<stats::statsAvatarCrate_s>(juice->statsUnit->common.get())->kind);
  }
  return 0;
}
DETIP_NATIVE(sub_8232DB18, entityAvatarPinataCrate_meGetStatsKind);

// entityAvatarPinataCrate_meOnImpact(inst, other, pos, dir, b, force, threshold): the juice's impact callback: an impact of
// at least the threshold breaks open what the crate stores; then the common impact. (Stage 1 gives it eight arguments
// and tests the last two; the guest passes seven and tests r8 against r9, as here.)
void entityAvatarPinataCrate_meOnImpact(avatarInst_s* inst, avatarInst_s* other, const ml::mlVec* pos, const ml::mlVec* dir, uint32_t b, uint32_t force, uint32_t threshold) {
  if (!(force < threshold)) {
    entityAvatarPinataCrateStorageFree(inst, 2u);
  }
  support::supportPinataImpactHandleImpact(inst, other, pos, dir, b, force, threshold);
}
DETIP_NATIVE(sub_8232DC70, entityAvatarPinataCrate_meOnImpact);

// entityAvatarPinataCrate_meRefreshNameDisplay(inst): the juice takes the sender's name as the crate's, and (unless the
// crate is a storage crate, tag 173 or 174) the display is refreshed.
void entityAvatarPinataCrate_meRefreshNameDisplay(avatarInst_s* inst) {
  pinatajuice::pinatajuiceInst_s* juice = Juice(inst);
  pinatajuice::pinatajuiceSetUserDefinedName(juice, CrateOf(inst)->from);
  juice->display.shown = kNameShown;
  if (!IsStoreCrate(inst)) {
    ui::uiGameAvatarRefreshDisplay(inst);
  }
}
DETIP_NATIVE(sub_8232EBB8, entityAvatarPinataCrate_meRefreshNameDisplay);

// meEntityAvatarPinataCrateInstSetupInterfaceForReceived(inst): a received crate shows its name, asks itself for its
// interface (message 296, action group and slot 3) and offers the unpack (action 130).
void meEntityAvatarPinataCrateInstSetupInterfaceForReceived(avatarInst_s* inst) {
  struct SetupInterfaceMsg {
    obj::objMsg_s head;
    uint32_t group;
    uint32_t slot;
    Ptr<uint32_t> action;
    uint32_t unknown_10;
  };
  uint32_t action[4] = {};  // the action's kind (+0) and whether it is offered (+12)
  SetupInterfaceMsg msg;
  entityAvatarPinataCrate_meRefreshNameDisplay(inst);
  obj::objMsgInit(&msg.head, kMsgSetupInterface);
  msg.group = kActionGroup;
  msg.slot = kActionGroup;
  msg.action = action;
  msg.unknown_10 = 0;
  SendMsg(inst, &msg.head);
  action[0] = kActionUnpack;
  action[3] = 1;
  support::supportPinataMsg_Send_ActionModify(inst, kActionGroup, kActionGroup, action);
}
DETIP_NATIVE(sub_8232EC20, meEntityAvatarPinataCrateInstSetupInterfaceForReceived);

// entityAvatarPinataCrateWarnPlayerOfLowSpace(inst, player): the low space character event (1831, character 43) about
// the crate: from the table when the player is on this box, else sent over the net to the player. Returns the table
// sender's result; the net sender returns nothing (the original returns whatever it leaves in r3, which no caller
// reads), so that path returns 0.
uint32_t entityAvatarPinataCrateWarnPlayerOfLowSpace(avatarInst_s* inst, uint32_t player) {
  if (live::liveSessionInstIsUserLocal(0u, player) != 0) {
    return game::gameEventSendCharacterFromTableEx(kEventCrate, kCharacterLowSpace, kNone, nullptr, inst, 0, 0, 0, nullptr, 0, 0, 0, 1, kNone, 0, kNone);
  }
  game_event::gameEventNetSyncSendCharacterEvent(player, kEventCrate, kCharacterLowSpace, nullptr, inst, nullptr);
  return 0;
}
DETIP_NATIVE(sub_8232DA68, entityAvatarPinataCrateWarnPlayerOfLowSpace);

// entityAvatarPinataCrateInstIsRoomToUnpack(inst, a, player): whether the garden has room for the last thing the crate
// stores (an empty crate always has): its tag within the garden's budget, then for an animal room for its accessories,
// for a tag that stands for another the budget of that one. The player is warned when there is none. Retail quirk: a
// packed tag without a stats unit lowers the count of guest address 0's unit (natively it is skipped).
int32_t entityAvatarPinataCrateInstIsRoomToUnpack(avatarInst_s* inst, [[maybe_unused]] uint32_t a, uint32_t player) {
  const uint32_t count = CrateOf(inst)->storage.numOfObj;
  if (count == 0) {
    return 1;
  }
  const int32_t tag = entityAvatarPinataCrateStorageGetTag(inst, count - 1);
  int32_t room = garden::gardenBudgetGetIsTagAvailable(tag, support::supportPinataTagClassify(tag));
  if (room != 0) {
    const int32_t kind = support::supportPinataTagClassify(tag);
    if (kind == kTagClassAnimal) {
      room = entityAvatarPinataCrate_meIsRoomForAnimalsAccessories(inst);
    } else if (kind == kTagClassPacked) {
      stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
      int32_t packed = 0;
      if (unit != nullptr) {
        packed = stats::StatsAs<stats::statsAvatarEgg_s>(unit->common.get())->produceDb;
        --unit->refCount;
      }
      room = garden::gardenBudgetGetIsTagAvailable(packed, support::supportPinataTagClassify(packed));
    }
  }
  if (room == 0) {
    entityAvatarPinataCrateWarnPlayerOfLowSpace(inst, player);
  }
  return room;
}
DETIP_NATIVE(sub_8232D550, entityAvatarPinataCrateInstIsRoomToUnpack);

// entityAvatarPinataCrateInstCreateMessage(inst, data): the guide's keyboard opened for the crate's message, with the
// crate's localised title and description; the star menu is told when it is done (when there is data for it). The crate
// goes to mode 3.
void entityAvatarPinataCrateInstCreateMessage(avatarInst_s* inst, void* data) {
  char16_t title[kCrateMessageLength];
  char16_t description[kCrateMessageLength];
  char16_t* message = CrateOf(inst)->message;
  gl::glStringUnicodePrintf(title, kCrateMessageLength, kFormatString, LocText(kLocTextRef, "guide_title"));
  gl::glStringUnicodePrintf(description, kCrateMessageLength, kFormatString, LocText(kLocTextRef, "guide_description"));
  const app::appMainGuideKeyboardDoneFunc callback = data != nullptr ? ui::uiXuiIngameStarmenuHandleCrateMessageCompleted : nullptr;
  app::appMainGuideRunKeyboard(kNone, 0u, message, title, description, message, kCrateMessageLength, callback, data, 0u);
  _entityAvatarPinataCrateInstSetMode(inst, kCrateModeMessage);
}
DETIP_NATIVE(sub_8232D408, entityAvatarPinataCrateInstCreateMessage);

// meEntityAvatarPinataCrateBeginTextVerify(inst): signed in to Live, the crate's message and the names the player gave
// what it stores go to Live's string verify (each stored unit keeps its name's index, -1 for none), which then runs.
void meEntityAvatarPinataCrateBeginTextVerify(avatarInst_s* inst) {
  if (live::liveNetGetStringVerifyMode() != kLiveSignedIn) {
    return;
  }
  entityAvatarPinataCrateInst_s* part = CrateOf(inst);
  const int32_t count = static_cast<int32_t>(part->storage.numOfObj);
  live::liveSupportStringVerify_s* verify = &part->verify;
  live::liveSupportStringVerifyInitData(verify, static_cast<uint32_t>(count + 1));
  live::liveSupportStringVerifyAddString(verify, part->message);
  for (int32_t i = 0; i < count; ++i) {
    entityAvatarPinataCrateStorageUnit_s& unit = part->storage.units[i];
    avatarInst_s* avatar = unit.target;
    if (avatar == nullptr) {
      continue;
    }
    const pinatajuice::pinatajuiceInst_s* juice = Juice(avatar);
    uint32_t index = kNone;
    if (juice->userDefinedName.get() != nullptr && juice->renamedByUser != 0) {
      index = live::liveSupportStringVerifyAddString(verify, juice->userDefinedName);
    }
    part->storage.units[i].verifyIndex = static_cast<int32_t>(index);
  }
  const uint32_t flags = verify->flags | kVerifyFlagCrate;
  verify->flags = flags;
  if (live::liveNetGetStringVerifyMode() == kLiveSignedIn) {
    part->verifyTask = live::meExecuteStringVerify(verify);
  } else {
    verify->flags = flags | kVerifyFlagNotRun;
    part->verifyTask = kVerifyNotRun;
  }
}
DETIP_NATIVE(sub_8232ECB0, meEntityAvatarPinataCrateBeginTextVerify);

// meEntityAvatarPinataCrateProcessTextVerify(inst): once the crate's string verify is done (it waits for it), a message
// Live rejected falls back to the empty one and a rejected name to the avatar's default name; the verify is let go.
// Returns 1, or 0 when the verify failed (and nothing is changed).
uint32_t meEntityAvatarPinataCrateProcessTextVerify(avatarInst_s* inst) {
  entityAvatarPinataCrateInst_s* part = CrateOf(inst);
  uint32_t finished = 0;
  if (part->verifyTask == 0) {
    return 1;
  }
  live::liveSupportStringVerify_s* verify = &part->verify;
  int32_t failed = 0;
  do {
    failed = live::liveSupportStringVerifyHasFinishedProcessing(verify, &finished);
  } while (finished == 0);
  if (failed != 0) {
    return 0;
  }
  const int32_t count = static_cast<int32_t>(part->storage.numOfObj);
  if (verify->reply.get() == nullptr || live::liveSupportStringVerifyReplyGetResultAt(verify->reply, 0u) != 0) {
    libcmt::wcsncpy_s(part->message, kCrateMessageLength, kEmptyMessage, kCrateMessageLength - 1);
  }
  for (int32_t i = 0; i < count; ++i) {
    const entityAvatarPinataCrateStorageUnit_s& unit = part->storage.units[i];
    avatarInst_s* avatar = unit.target;
    if (avatar == nullptr) {
      continue;
    }
    const int32_t index = unit.verifyIndex;
    pinatajuice::pinatajuiceInst_s* juice = Juice(avatar);
    if (index < 0) {
      continue;
    }
    if (verify->reply.get() == nullptr || live::liveSupportStringVerifyReplyGetResultAt(verify->reply, static_cast<uint32_t>(index)) != 0) {
      pinatajuice::pinatajuiceSetUserDefinedName(juice, ui::uiGameAvatarGetDefaultNameForAvatar(avatar, 0u));
    }
  }
  live::liveSupportStringVerifyReleaseData(verify);
  ds::dsList2Destruct(&verify->strings);
  part->verifyTask = 0;
  return 1;
}
DETIP_NATIVE(sub_8232ED90, meEntityAvatarPinataCrateProcessTextVerify);

// entityAvatarPinataCrateInstFinishedUnpack(inst): the crate emptied: no cash, no unpack ability, what it stored let
// go, its model blown into parts (when it has them), and it leaves the scene unless it is on its way out already. (The
// original asks for its position first and never uses it.) Natively a crate in no scene is only marked as freed: a picture's,
// which photo_release.cpp made and lets go.
void entityAvatarPinataCrateInstFinishedUnpack(avatarInst_s* inst) {
  ml::mlVec pos;
  CrateOf(inst)->cash = 0;
  support::supportPinataMsg_Send_AbilityModify(inst, kAbilityUnpack, 0u);
  entityAvatarPinataCrateStorageFree(inst, kFreeUnpacked);
  if (inst->scene == nullptr) {
    CrateOf(inst)->mode = kCrateModeFreed;
    return;
  }
  avatar::avatarPosGet(inst, &pos);
  BlowIntoParts(inst);
  inst->_fx.didExplosionLeadToItsRemoval = 1;
  RemoveFromScene(inst);
}
DETIP_NATIVE(sub_8232DB48, entityAvatarPinataCrateInstFinishedUnpack);

// entityAvatarPinataCrateInstSend(crate, xuid, gamertag, flags): a ready crate (or a received one that can be used) is
// sent. With flags bit 0 its stored params become avatars, the player's stat for a send to themselves or a stranger is
// set, an empty message takes the mystery, trap or chocolate coins text (or the name of what it holds), the log hears
// of it, an empty sender takes the local player's gamertag, the texts are verified, and the crate goes out as a digital
// object with its description and its kind's flags. Then it is sending (or disappears when it holds nothing), told of
// being sent, and loses interaction and abilities 122 and 129. Returns 1, or 0 when it could not be sent.
uint32_t entityAvatarPinataCrateInstSend(avatarInst_s* crate, uint64_t xuid, const char16_t* gamertag, uint32_t flags) {
  entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  if ((Juice(crate)->props & kJuiceSending) != 0) {
    return 0;
  }
  const int32_t mode = part->mode;
  if (mode == kCrateModeReceived) {
    if (pinataobj::pinataobjGetInteractionPossible(crate) == 0) {
      return 0;
    }
  } else if (mode != kCrateModeReady) {
    return 0;
  }
  part->destroyWhenComplete = (flags >> 1) & 1u;
  part->destroyContentsWhenComplete = (flags >> 2) & 1u;
  if ((flags & kSendMakeAvatars) != 0) {
    garden::gardenBudget_s* budget = garden::gardenBudgetGet();
    garden::gardenBudgetSetExceptionState(budget, 1);
    const uint32_t user = live::liveUiSystemGetUser();
    entityAvatarPinataCrateCreateAllThoseThatAreJustParams(crate);
    uint32_t toSelf = flags & kSendToSelf;
    garden::gardenBudgetSetExceptionState(budget, 0);
    if (toSelf == 0) {
      if (live::liveUserGroupIsSignedIn(user) == 0 || live::liveUserGroupGetUserXuid(user) == xuid) {
        toSelf = 1;
        flags |= kSendToSelf;
      }
    }
    // Retail quirk: toSelf is 0x20, 1 or 0, so the trap's stat (its bit 4) is never chosen.
    const uint32_t stat = (toSelf & kSendMystery) != 0 ? kStatSentTrap : (toSelf != 0 ? kStatSentToFriend : kStatSentToStranger);
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(stat);

    char16_t* message = part->message;
    if (xapi::lstrlenW(message) == 0) {
      const char16_t* text = nullptr;
      bool set = true;
      if (toSelf == 0) {
        text = LocText(kMessageLocText, "message_mystery");
      } else if ((flags & kSendMystery) != 0) {
        text = LocText(kMessageLocText, "message_trap");
      } else {
        const int32_t tag = entityAvatarPinataCrateStorageGetTag(crate, 0u);
        const int32_t accessory = part->accessory.tag;
        if (tag != kTagNone) {
          text = pinataobj::pinataobjGetLocName(tag);
        } else if (accessory != kTagCoins && accessory != kTagNone) {
          text = pinataobj::pinataobjGetLocName(accessory);
        } else if (part->cash != 0) {
          text = LocText(kMessageLocText, "message_choccoins");
        } else {
          set = false;
        }
      }
      if (set) {
        libcmt::wcsncpy_s(message, kCrateMessageLength, text, kCrateMessageLength - 1);
      }
    }
    support::supportPinataCrateUpdateLog(gamertag, message);

    if (xapi::lstrlenW(part->from) == 0) {
      libcmt::wcsncpy_s(part->from, kCrateFromLength, live::liveUserGroupGetUserName(user), kCrateFromLength - 1);
      entityAvatarPinataCrate_meRefreshNameDisplay(crate);
    }
    meEntityAvatarPinataCrateBeginTextVerify(crate);
    meEntityAvatarPinataCrateProcessTextVerify(crate);

    uint32_t kind = 0;
    if (support::meGetCrateContentTag(crate) == kContentKind4) {
      kind = 4;
    }
    if (support::meGetCrateContentTag(crate) == kContentKind32) {
      kind |= 32;
    }
    if (support::meGetCrateContentTag(crate) == kContentKind512) {
      kind |= 512;
    }
    const int32_t crateTag = crate->_pinata.tag;
    if (crateTag >= kTagShopCrateFirst && crateTag <= kTagShopCrateLast && support::meGetCrateContentTag(crate) == kContentGift) {
      kind |= 128;
    }
    const uint32_t fromShop = flags & kSendFromShop;
    if (fromShop != 0) {
      kind |= 8;
    }
    if (toSelf != 0) {
      kind |= 16;
    }
    if ((flags & kSendGift) != 0) {
      kind |= 256;
    }
    const uint32_t count = part->storage.numOfObj;
    const uint32_t cash = part->cash;
    const char* name = count != 0 ? support::supportPinataTagGetResourceName(entityAvatarPinataCrateStorageGetTag(crate, 0u)) : nullptr;
    char16_t* description = ui::uiGetTextBuffer();
    gl::glStringUnicodePrintf(description, kDescriptionSize, kDescriptionFormat, cash, count, name);
    game::gameDigitalObjectsSend(crate, user, xuid, description, fromShop, kind);
    entityAvatarPinataCrateRemoveAllThoseYouJustCreatedThatWereJustParams(crate);
  }
  int32_t next = kCrateModeDisappearing;
  if (part->storage.maxObj != 0) {
    const int32_t tag = crate->_pinata.tag;
    if (!(tag >= kTagShopCrateFirst && tag <= kTagShopCrateLast && part->mode == kCrateModeReceived)) {
      next = kCrateModeSending;
    }
  }
  _entityAvatarPinataCrateInstSetMode(crate, next);
  support::supportPinataMsg_Send_CrateSent(crate);
  pinataobj::pinataobjSetInteractionPossible(crate, 0u);
  support::supportPinataMsg_Send_AbilityModify(crate, kAbilitySendA, 0u);
  support::supportPinataMsg_Send_AbilityModify(crate, kAbilitySendB, 0u);
  return 1;
}
DETIP_NATIVE(sub_8232D018, entityAvatarPinataCrateInstSend);

// entityAvatarPinataCrate_meIsRoomForAnimalsAccessories(inst): whether the garden has room for the accessories (up to
// six, from +68 of the last stored animal's params) of the animal the crate holds: each is tested as the garden budget
// tests a tag of class 4 and then added; at the first refusal the test stops (and returns 0). The tags added are taken
// out again.
int32_t entityAvatarPinataCrate_meIsRoomForAnimalsAccessories(avatarInst_s* inst) {
  constexpr uint32_t kAccessoriesFirst = 68;
  constexpr uint32_t kAccessoriesEnd = 92;
  constexpr int32_t kNoAccessory = 1903;
  constexpr int32_t kAccessoryClass = 4;
  entityAvatarPinataCrateInst_s* part = CrateOf(inst);
  const uint32_t last = part->storage.numOfObj - 1u;
  auto params = [&] { return part->storage.units[last].params.get(); };
  int32_t added = -1;
  int32_t index = 0;
  int32_t room = 1;
  for (uint32_t offset = kAccessoriesFirst; offset < kAccessoriesEnd; offset += 4) {
    const obj::objNetSyncCreateParams_s* animal = params();
    if (animal->defId != kClassPinataActor) {
      break;
    }
    const int32_t tag = static_cast<int32_t>(ParamsWord(animal, offset));
    if (tag == kNoAccessory) {
      break;
    }
    // The original inlines the space check for an accessory here (budget::CheckTag runs its rules).
    if (budget::CheckTag(tag, kAccessoryClass, budget::CheckFrom::kSpaceCheck) == 0) {
      room = 0;
      break;
    }
    garden::gardenBudgetAddTag(tag, kAccessoryClass);
    added = index;
    ++index;
  }
  if (added >= 0) {
    uint32_t offset = kAccessoriesFirst;
    for (uint32_t n = static_cast<uint32_t>(added) + 1; n != 0; --n, offset += 4) {
      const obj::objNetSyncCreateParams_s* animal = params();
      const int32_t tag = animal->defId == kClassPinataActor ? static_cast<int32_t>(ParamsWord(animal, offset)) : kNoAccessory;
      garden::gardenBudgetRemoveTag(tag, kAccessoryClass);
    }
  }
  return room;
}
DETIP_NATIVE(sub_8232D638, entityAvatarPinataCrate_meIsRoomForAnimalsAccessories);

}  // namespace detip::native::entity
