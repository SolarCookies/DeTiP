// support_pinata_crate, native: the crates pinatas and items are shipped in: making them, cashing in their credits,
// sending one at once, the crate log, whether one is in the garden, what one holds, which avatars may go in one, the
// crates' unlock levels and free slots, sending one on as the user's sign in allows, and the actor creator.
//
// Natively every argument is a parameter (the original reads meCreateActor's arguments past the registers from its
// caller's stack, stage 1 support_pinata_create.h). The crate's own fields are entityAvatarPinataCrateInst_s; stage 1
// names some of them by guesses (its "player" is the crate's cash, its "crate data" the sender's name, its "sender" and
// "kind" the scene id and tag).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/live/live_session/live_session_send.h"
#include "game/modding/variants/variant_visitors.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_crate_pending.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_sweet.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_crate/ui_xui_ingame_crate_sendmenu_init.h"

namespace detip::native::scene {

// scenePinataCount_meCountSceneObjects (native in game/scene; its header, scene_region.h, cannot be included beside the
// crate's), with its definition's signature.
int32_t scenePinataCount_meCountSceneObjects(int32_t sceneId, int32_t tag, int32_t tagClass, const scenePinataSearchFlags_s* filter, uint32_t size, uint32_t residency, uint32_t maturity, uint32_t minValue, uint32_t minSize, uint32_t unused, uint32_t kind, uint32_t accessory, uint32_t countOnAvatar, uint32_t unused2);

}  // namespace detip::native::scene

namespace detip::native::support {

namespace {

using entity::CrateOf;

constexpr ml::mlVec kOrigin{};      // mlVecConstOrigin (0x820EB760)
constexpr ml::mlRot_s kZeroRot{};   // zeroRot (0x8211A2EC)
constexpr float kCrateScale = 1.0f;  // 0x8215C734
constexpr float kCrateBlend = 0.5f;  // 0x820CC70C

// The crate tags and the store items that order the regular crates.
constexpr int32_t kTagCrate = 171;
constexpr int32_t kTagCrateBig = 172;
constexpr int32_t kTagCrateRegular = 175;
constexpr int32_t kTagCrateRegular2 = 176;
constexpr int32_t kTagCrateRegular3 = 177;
constexpr int32_t kItemCrateRegular2 = 2190;
constexpr int32_t kItemCrateRegular3 = 2191;
constexpr int32_t kTagNone = 1;

// The player stat a cash in raises, the cash in scene and the crate log's alert kind.
constexpr uint32_t kStatCashIn = 9376;
constexpr uint32_t kSceneCashIn = 121;
constexpr uint32_t kAlertCrateLog = 5;
constexpr uint32_t kAlertTitleLength = 16;
constexpr uint32_t kAlertTextLength = 256;

// The flags a crate sent at once is sent with (a gift or not), and those of a crate sent from the menu.
constexpr uint32_t kSendFlagsGift = 321;
constexpr uint32_t kSendFlags = 65;
constexpr uint32_t kSendCrateFlags = 39;

// supportPinataCrateIsCrateInGarden: the crates' class (46) and the scene counter's filter, the guest frame's three
// words {2048, 0, 0}: only a crate no shop owns counts, so one still placed on the post office's list does not. (Kept
// as the guest's big endian bytes until 2026-12-19, a little endian build read 0x80000, a test no crate passes: no
// crate was ever found in the garden, and the post office sold its single crate again and again.)
constexpr int32_t kClassCrate = 46;
constexpr scene::scenePinataSearchFlags_s kCountFilter = {scene::kSearchAttributeUnowned, 0, 0};

// meCanAvatarGoInCrate: the can be picked up message (292) with the crate's question (122), and the juice's mark of an
// avatar that is never packed (props bit 21).
constexpr uint32_t kMsgCanBePickedUp = 292;
constexpr uint32_t kQueryCanGoInCrate = 122;
constexpr uint32_t kJuiceNotForCrates = 0x200000;

// The pinata body's settled flag (+1120, flags[80]): set once a normal or hungry pinata has settled.
constexpr uint32_t kBodyFlagSettled = 1120 - 0x410;

// The crates' unlock levels by crate (0x820D5EE4), and the just for fun mode's level for its own player. The table's
// end is not marked in the image; the 27 words before the floats that follow it are kept.
constexpr uint32_t kUnlockLevels[] = {9999999, 10, 12, 15, 9999999, 0, 1, 1, 1, 1, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 0};
constexpr uint32_t kJustForFunLevel = 9999;

// The sign in states of the box's user, the friends list a crate is sent to (78), and the two content tags that may only
// go to the user (32 the dragon and 29 the dinosaur: the send menu lists the user alone for them).
constexpr int32_t kSigninNone = 0;
constexpr int32_t kSigninLocal = 1;
constexpr int32_t kSigninLive = 2;
constexpr uint32_t kSceneSendCrate = 78;
constexpr int32_t kContentMarked = 32;
constexpr int32_t kContentMarked2 = 29;

// meCreateActor: the params' asset names, the basic mind's label and an aid string's size.
constexpr char kActorParamsFormat[] = "aid_objparams_pinata_actor_%s";          // 0x8213DCD0
constexpr char kActorBodyParamsFormat[] = "aid_objparams_pinata_actorbody_%s";  // 0x8213DCF0
constexpr char kBasicMindName[] = "aidbasicmind";                               // 0x8213DD14
constexpr char kEmptyString[] = "";                                             // 0x8210A1B0
constexpr uint32_t kAidTextSize = 128;

// supportPinataTagClassifyGetClassName, inlined: the class "none" (46) has a name of its own.
constexpr int32_t kTagClassNone = 46;
constexpr char kTagClassNoneName[] = "Unknown";  // 0x8213F5FC

// The params' model aid kind: the aid without its top 7 bits, then kind 65 there; the shadow type it sets.
constexpr uint64_t kAidKindMask = 0x01FFFFFFFFFFFFFFull;
constexpr uint64_t kAidKindModel = 65ull << 57;
constexpr int32_t kShadowTypeModel = 2;

// The "objDefId_" before the class name in the params' classId.
constexpr uint32_t kClassIdPrefix = 9;

// The can be picked up message as the crate asks it (24 bytes).
struct CanGoInCrateMsg_s {
  obj::objMsg_s msg;
  uint32_t query;                  // +0x04 122
  uint32_t answer;                 // +0x08
  uint32_t unknown_0C;             // +0x0C 0
  uint32_t a;                      // +0x10
  Ptr<player::playerInst_s> player;  // +0x14
};

// The cash in scene's data (8 bytes): the crate's cash and its sender's name.
struct CashInSceneData_s {
  uint32_t cash;
  Ptr<const char16_t> from;
};

// An avatar destroyed and freed as the object factory deletes an instance, inlined: its destructors, its block, and the
// factory's count of live instances lowered.
void DeleteInstance(avatar::avatarInst_s* avatar) {
  obj::objInst_s* const inst = &avatar->objectInstance;
  obj::objFactory_meCallDestructor(inst, inst->defId, nullptr);
  gl::glMemFree(avatar);
  obj::objFactoryInstanceCount() -= 1;
}

// supportPinataTagClassifyGetClassName, inlined: the class's name.
const char* TagClassName(int32_t tagClass) {
  return tagClass == kTagClassNone ? kTagClassNoneName : supportPinataTagClassName(tagClass);
}

// The actor's and the pinata actor's own parts of an actor's parameters (guest +0x1C8 and +0x3E8).
actor::actorParams_s* ActorParamsOf(avatar::avatarParams_s* params) {
  const uint32_t offset = PartOffset<actor::actorParams_s>(entity::avatar_support::AvatarSizes().parameters);
  return reinterpret_cast<actor::actorParams_s*>(reinterpret_cast<uint8_t*>(params) + offset);
}

pinataactor::pinataactorParams_s* PinataActorParamsOf(avatar::avatarParams_s* params) {
  const uint32_t actorOffset = PartOffset<actor::actorParams_s>(entity::avatar_support::AvatarSizes().parameters);
  const uint32_t offset = PartOffset<pinataactor::pinataactorParams_s>(actorOffset + static_cast<uint32_t>(sizeof(actor::actorParams_s)));
  return reinterpret_cast<pinataactor::pinataactorParams_s*>(reinterpret_cast<uint8_t*>(params) + offset);
}

// The params placed: the scene, the position (the origin without one), the rotation (none without one), the model scale
// and, when one is given, the model aid. (As support_pinata_create.cpp's, which keeps its copy to itself.)
void SetPlacement(avatar::avatarParams_s* params, app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float modelScale, const uint8_t* modelAid) {
  params->objParams.scene = scene;
  params->position = pos != nullptr ? *pos : kOrigin;
  params->rotation = rot != nullptr ? *rot : kZeroRot;
  params->modelScale = modelScale;
  if (modelAid != nullptr) {
    avatar::avatarParamsSetModelAid(params, modelAid);
  }
}

// The object made from the params into out: read from the stream when there is one (out left alone, or null when the
// class name has no object definition), else a new instance. (As support_pinata_create.cpp's.)
void CreateFromParams(avatar::avatarParams_s* params, avatar::avatarInst_s** out, serialise::serialiseStream_s* stream) {
  obj::objParams_s* const objParams = &params->objParams;
  if (stream != nullptr) {
    const uint32_t defId = obj::objDefGetIdFromClassName(objParams->classId + kClassIdPrefix);
    if (defId != 0) {
      obj::objFactoryCreate(defId, objParams, reinterpret_cast<obj::objInst_s**>(out), stream);
    } else {
      *out = nullptr;
    }
    return;
  }
  *out = reinterpret_cast<avatar::avatarInst_s*>(obj::objFactoryNewInstX(objParams));
}

}  // namespace

// supportPinataCrateCreateRegular(scene, item): a regular crate of the kind the store item orders (175, 176 or 177)
// made at the origin, its tag set.
avatar::avatarInst_s* supportPinataCrateCreateRegular(app::appScene_s* scene, int32_t item) {
  int32_t kind = kTagCrateRegular;
  if (item == kItemCrateRegular2) {
    kind = kTagCrateRegular2;
  } else if (item == kItemCrateRegular3) {
    kind = kTagCrateRegular3;
  }
  avatar::avatarInst_s* const crate = spawn::spawn_supportPinataCreateGeneralEx(scene, &kOrigin, &kZeroRot, kind, 0u, 0u, kCrateScale, kCrateBlend);
  CrateOf(crate)->tag = kind;
  return crate;
}
DETIP_NATIVE(sub_82574AE8, supportPinataCrateCreateRegular);

// supportPinataCrateCashInCredits(crate, parent): the cash in scene opened with the crate's cash and its sender's name,
// the cash in stat raised by the cash, and the crate unpacked. parent is passed through to the scene.
void supportPinataCrateCashInCredits(avatar::avatarInst_s* crate, void* parent) {
  entity::entityAvatarPinataCrateInst_s* const part = CrateOf(crate);
  const uint32_t cash = part->cash;
  meOpenCrateCashInScene(cash, parent, part->from);
  supportPinataMsg_RaisePlayerStat(kStatCashIn, cash);
  entity::entityAvatarPinataCrateInstFinishedUnpack(crate);
}
DETIP_NATIVE(sub_82574B70, supportPinataCrateCashInCredits);

// supportPinataCrateSendInstantly(scene, a, b, sceneId, crateTag, content, count, accessoryTag, accessoryColour,
// transmutedFrom, note, receiver, receiverName, unused, surpriseType, resident, gift): a crate (171) made, given the
// accessory (unless its tag is 1), the scene id, the tag, the note and count of the content avatar, sent on at once to
// the receiver, and both destroyed again.
void supportPinataCrateSendInstantly(app::appScene_s* scene, uint32_t a, uint32_t b, uint32_t sceneId, uint32_t crateTag, int32_t content, uint32_t count, int32_t accessoryTag, uint32_t accessoryColour, int32_t transmutedFrom, const char16_t* note, uint64_t receiver, const char16_t* receiverName, uint32_t unused, uint32_t surpriseType, uint32_t resident, uint32_t gift) {
  static_cast<void>(a);
  static_cast<void>(b);
  static_cast<void>(unused);
  avatar::avatarInst_s* const crate = spawn::spawn_supportPinataCreateGeneralEx(scene, &kOrigin, &kZeroRot, kTagCrate, 0u, 0u, kCrateScale, kCrateBlend);
  entity::entityAvatarPinataCrateInst_s* const part = CrateOf(crate);
  if (accessoryTag != kTagNone) {
    part->accessory.tag = accessoryTag;
    part->accessory.colour = static_cast<int32_t>(accessoryColour);
  }
  part->sceneId = static_cast<int32_t>(sceneId);
  part->tag = static_cast<int32_t>(crateTag);
  if (note != nullptr) {
    libcmt::wcsncpy_s(part->message, entity::kCrateMessageLength, note, entity::kCrateMessageLength - 1);
  }
  avatar::avatarInst_s* avatar = nullptr;
  if (count != 0) {
    avatar = spawn::spawn_supportPinataCreateGeneral(scene, &kOrigin, &kZeroRot, kCrateScale, content, kCrateBlend, 0u);
    if (transmutedFrom != kTagNone) {
      supportPinataMsg_Send_CreatedByTransmute(avatar, transmutedFrom);
    }
    if (resident != 0) {
      supportPinataMsg_Send_SetResident(avatar, 1, 1);
    }
    modding::variants::VariantOfCrate(avatar);  // native only: a mod's variant
    for (uint32_t left = count; left != 0; --left) {
      entity::entityAvatarPinataCrateStorageAdd(crate, avatar, nullptr, nullptr);
    }
  }
  part->surprise.surpriseType = static_cast<int32_t>(surpriseType);
  entity::entityAvatarPinataCrateInstSend(crate, receiver, receiverName, gift != 0 ? kSendFlagsGift : kSendFlags);
  DeleteInstance(crate);
  if (avatar != nullptr) {
    DeleteInstance(avatar);
  }
}
DETIP_NATIVE(sub_82574E28, supportPinataCrateSendInstantly);

// meOpenCrateCashInScene(cash, parent, from) (name proposed): the cash in scene (121) opened over parent with the cash
// and the sender's name; nothing without cash.
void meOpenCrateCashInScene(uint32_t cash, void* parent, const char16_t* from) {
  if (cash == 0) {
    return;
  }
  CashInSceneData_s data{};
  data.cash = cash;
  data.from = from;
  ui::uiXuiSystemOpenScene(ui::uiSystemInstGetXuiSystem(), kSceneCashIn, &data, ui::uiSystemInstGetUserIndex(), parent, 0u, 0xFFFFFFFFu, 0u, 0u, 0u, 0u);
}
DETIP_NATIVE(sub_82574BC8, meOpenCrateCashInScene);

// supportPinataCrateUpdateLog(title, text): a crate log alert (a mail alert, not received: the title as its sender, the
// optional text and the time) added to the current player's alerts. Retail quirk: the title is printed as its own
// format. The time comes from the wall clock.
void supportPinataCrateUpdateLog(const char16_t* title, const char16_t* text) {
  ui::uiGameAlertSaved_s* const alert = ui::uiGameAlertSavedInit(kAlertCrateLog);
  ui::uiGameAlertSavedMail_s* const log = reinterpret_cast<ui::uiGameAlertSavedMail_s*>(alert);
  log->received = 0;
  gl::glStringUnicodePrintf(log->sender, kAlertTitleLength, title);
  platform::SystemTimeGet(&log->sent);
  if (text != nullptr) {
    libcmt::wcsncpy_s(log->text, kAlertTextLength, text, kAlertTextLength - 1);
  } else {
    log->text[0] = 0;
  }
  player::playerAlertsAddAlert(player::playerInstGetAlerts(player::playerInstGetCurrentPlayer()), alert);
  gl::glMemFree(alert);
}
DETIP_NATIVE(sub_82574FF0, supportPinataCrateUpdateLog);

// supportPinataCrateIsCrateInGarden(tag, sceneId): nonzero when the scene holds a crate (class 46) of the tag.
uint32_t supportPinataCrateIsCrateInGarden(int32_t tag, int32_t sceneId) {
  const int32_t count = scene::scenePinataCount_meCountSceneObjects(sceneId, tag, kClassCrate, &kCountFilter, 0u, 0u, 1u, 0u, 0u, 0u, 10u, 1u, 0u, 0u);
  return count != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825750B0, supportPinataCrateIsCrateInGarden);

// meIsAnyCrateInGarden(sceneId) (name proposed): nonzero when the scene holds a crate of any kind.
uint32_t meIsAnyCrateInGarden(int32_t sceneId) {
  for (const int32_t tag : {kTagCrate, kTagCrateBig, kTagCrateRegular, kTagCrateRegular2, kTagCrateRegular3}) {
    if (supportPinataCrateIsCrateInGarden(tag, sceneId) != 0) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82575140, meIsAnyCrateInGarden);

// meGetCrateContentTag(crate) (name proposed): the tag of what the crate holds (its first stored item, or on a client
// the group the host sent), 1 (none) for an empty crate.
int32_t meGetCrateContentTag(avatar::avatarInst_s* crate) {
  const entity::entityAvatarPinataCrateInst_s* const part = CrateOf(crate);
  if (part->storage.numOfObj == 0) {
    return kTagNone;
  }
  if (!live::IsClient()) {
    return entity::entityAvatarPinataCrateStorageGetTag(crate, 0);
  }
  return part->storage.storedTag;
}
DETIP_NATIVE(sub_825751D8, meGetCrateContentTag);

// Native only: the part of meCanAvatarGoInCrate that asks only what a thing is, and not how it is: whether the game packs
// things of the tag and its class.
bool supportPinataTagCanGoInCrate(int32_t tag, uint32_t tagClass) {
  switch (tagClass) {
    case 0:
    case 4:
    case 5:
    case 6:
    case 13:
    case 17:
    case 21:
    case 24:
    case 28:
    case 35:
    case 36:
    case 42:
      return true;
    case 2:
      return supportPinataTagIsHiredHelp(tag) != 0;
    case 12:
      return tag != 211 && tag != 208;
    case 18:
      return tag != 639 && tag != 645;
    case 25:
      return tag != 719;
    case 27:
      return tag != 734 && tag != 906 && tag != 917;
    default:
      return false;
  }
}

// meCanAvatarGoInCrate(avatar, a, player) (name proposed): nonzero when the avatar answers the can be picked up message
// (292, question 122) and its class and tag allow it: an available, settled animal that is no pest, an available hired
// helper, and the other packable classes but a few tags of each; never an avatar whose juice is marked as not for
// crates.
int32_t meCanAvatarGoInCrate(avatar::avatarInst_s* avatar, uint32_t a, player::playerInst_s* player) {
  CanGoInCrateMsg_s msg{};
  obj::objMsgInit(&msg.msg, kMsgCanBePickedUp);
  msg.a = a;
  msg.player = player;
  msg.query = kQueryCanGoInCrate;
  msg.unknown_0C = 0;
  obj::objInst_s* const inst = &avatar->objectInstance;
  inst->func->message(inst, &msg.msg);
  const uint32_t answer = msg.answer;
  if (answer == 0) {
    return static_cast<int32_t>(answer);
  }
  const uint32_t tagClass = avatar->_pinata.tagClass;
  const int32_t tag = avatar->_pinata.tag;
  switch (tagClass) {
    case 0: {
      if (supportPinataMsg_Send_IsAvailableForInteraction(avatar) == 0) {
        return 0;
      }
      const uint32_t now = avatar->_pinata.tagClass;
      if (now == 0 || now == 2) {
        const uint32_t offset = PartOffset<actor::actorInst_s>(entity::avatar_support::AvatarSizes().instance);
        actor::actorBodyInst_s* const body = reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(avatar) + offset)->body;
        if (body != nullptr && reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->flags[kBodyFlagSettled] == 0) {
          return 0;
        }
      }
      if (supportPinataTagIsPest(avatar->_pinata.tag) != 0) {
        return 0;
      }
      break;
    }
    case 2:
      if (supportPinataMsg_Send_IsAvailableForInteraction(avatar) == 0) {
        return 0;
      }
      if (!supportPinataTagCanGoInCrate(tag, tagClass)) {
        return 0;
      }
      break;
    default:
      if (!supportPinataTagCanGoInCrate(tag, tagClass)) {
        return 0;
      }
      break;
  }
  const auto* const juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
  return (juice->props & kJuiceNotForCrates) == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82575258, meCanAvatarGoInCrate);

// meIsCrateUnlocked(crate) (name proposed): nonzero when the current player's level reaches the crate's unlock level
// (the just for fun mode's own player counts as level 9999); 0 without a player. Retail quirk: a crate past the table
// reads on into the data after it; natively that reads as locked.
uint32_t meIsCrateUnlocked(uint32_t crate) {
  player::playerInst_s* const tutorialPlayer = player::playerInstGetTutorialPlayer();
  const int32_t justForFun = player::playerInstGetJustForFunFlag();
  player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return 0;
  }
  uint32_t level = 0;
  if (justForFun != 0 && player == tutorialPlayer) {
    level = kJustForFunLevel;
  } else {
    level = player::playerInstGetLevel(player);
  }
  if (crate >= sizeof(kUnlockLevels) / sizeof(kUnlockLevels[0])) {
    return 0;
  }
  return level >= kUnlockLevels[crate] ? 1u : 0u;
}
DETIP_NATIVE(sub_82575460, meIsCrateUnlocked);

// meHasFreeCrateSlot() (name proposed): nonzero when the crate table has a crate not in use (in just for fun mode, when
// it has any crates).
uint32_t meHasFreeCrateSlot() {
  const uint32_t count = supportPinataCrateTableGetCount();
  if (player::playerInstGetJustForFunFlag() != 0) {
    return count != 0 ? 1u : 0u;
  }
  uint32_t used = 0;
  for (uint32_t i = 0; i < count; ++i) {
    if (supportPinataCrateGetUnlocked(supportPinataCrateTableGetCrate(static_cast<int32_t>(i))) != 0) {
      ++used;
    }
  }
  return count - used != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825754F0, meHasFreeCrateSlot);

// supportPinataCrateBeginSend(crate, parent, owner): the crate sent on as the box's user's sign in allows: signed out,
// with no receiver; signed in, to the ui system's user's own xuid (never on a client); signed in to Live, the friends
// list (78) opened to pick the receiver, over parent when there is one, else for the owner cursor's user. parent is
// closed once the crate went. Retail quirk: the friends list is given the address of this function's own data, which
// it reads as it opens.
void supportPinataCrateBeginSend(avatar::avatarInst_s* crate, void* parent, void* owner) {
  auto* const parentScene = static_cast<ui::uiXuiScene_s*>(parent);
  const int32_t group = live::liveUserGroupGetDefault();
  const int32_t signin = group == -1 ? kSigninNone : live::liveUserGroupGetUserState(static_cast<uint32_t>(group));
  if (signin == kSigninNone) {
    char16_t gamertag[entity::kCrateFromLength] = {};
    entity::entityAvatarPinataCrateInstSend(crate, 0, gamertag, kSendCrateFlags);
  } else if (signin == kSigninLocal) {
    // A client keeps the crate, but parent is still closed.
    if (!live::IsClient()) {
      const uint32_t user = ui::uiSystemInstGetUserIndex();
      entity::entityAvatarPinataCrateInstSend(crate, live::liveUserGroupGetUserXuid(user), live::liveUserGroupGetUserName(user), kSendCrateFlags);
    }
  } else if (signin == kSigninLive) {
    // The send menu's init data (20 bytes on the guest): the crate, no send callback, context or keyboard, and whether
    // only the user may take it (a dinosaur or a dragon). The menu's own type, so its fields meet in the 64 bit layout.
    ui::uiCrateSendMenuInit_s data{};
    data.crate = crate;
    const bool marked = meGetCrateContentTag(crate) == kContentMarked || meGetCrateContentTag(crate) == kContentMarked2;
    data.userOnly = marked ? 1u : 0u;
    if (parentScene != nullptr) {
      ui::uiXuiSceneCreateInit_s init{};
      init.rendersToTexture = 0;
      init.data = &data;
      init.parent = ui::uiXuiSceneGetHandle(parentScene);
      init.owner = static_cast<obj::objInst_s*>(ui::uiXuiSceneGetOwner(parentScene));
      init.user = static_cast<uint8_t>(ui::uiSystemInstGetUserIndex());
      uint32_t created = 0;
      const uint32_t scene = ui::uiXuiSystemCreateScene(ui::uiXuiSceneGetSystem(parentScene), kSceneSendCrate, &created, &init, 0u, 0u);
      ui::uiXuiSceneNavigateToScene(parentScene, scene);
      return;
    }
    ui::uiXuiSystem_s* const xui = ui::uiSystemInstGetXuiSystem();
    if (xui == nullptr) {
      return;
    }
    uint32_t user = 0;
    void* sceneOwner = crate;
    if (owner != nullptr) {
      sceneOwner = owner;
      user = pad::padInfoGetUser(cursor::cursorInstGetPad(static_cast<const cursor::cursorInst_s*>(owner)));
    } else {
      user = ui::uiSystemInstGetUserIndex();
    }
    ui::uiXuiSystemOpenScene(xui, kSceneSendCrate, &data, user, sceneOwner, 0u, 0xFFFFFFFFu, 0u, 0u, 0u, 0u);
    return;
  } else {
    return;
  }
  if (parentScene != nullptr) {
    ui::uiXuiSceneClose(parentScene);
  }
}
DETIP_NATIVE(sub_82574C30, supportPinataCrateBeginSend);

// meCreateActor(out, scene, pos, rot, gameScale, tag, owner, creationPlayedTime, age, modelScale, creator, basicMind,
// gameId, modelAid, stream): a pinata actor of the tag's class made from its "aid_objparams_pinata_actor_<class>"
// params, with the matching actorbody params, the basic mind when asked for (its strategy cleared), the tag's model,
// placement and juice, into out (null when the params are missing). The original reads the journal flag from address
// 624, and closes the stats unit without a null check, for a tag without stats; natively a tag without a stats unit
// keeps the params' own model.
void meCreateActor(avatar::avatarInst_s** out, app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float gameScale, int32_t tag, int32_t owner, float creationPlayedTime, float age, float modelScale, avatar::avatarInst_s* creator, uint32_t basicMind, const obj::gameIdComplete_s* gameId, const uint8_t* modelAid, serialise::serialiseStream_s* stream) {
  uint8_t kindedAid[obj::kAidSize];
  uint8_t bodyAid[obj::kAidSize];
  uint8_t tagModelAid[obj::kAidSize];
  uint8_t actorAid[obj::kAidSize];
  char actorName[kAidTextSize];
  char mindAid[kAidTextSize];
  char bodyName[kAidTextSize];
  const int32_t tagClass = supportPinataTagClassify(tag);
  asset::assetIdPrintf(actorName, kActorParamsFormat, TagClassName(tagClass));
  asset::assetIdPrintf(bodyName, kActorBodyParamsFormat, TagClassName(tagClass));
  asset::statsCommonGetStatsAidFromTag(actorName, bodyAid);
  asset::statsCommonGetStatsAidFromTag(actorName, actorAid);
  auto* const params = reinterpret_cast<avatar::avatarParams_s*>(obj::objParamsAssetOpenDuplicate(actorAid));
  if (params == nullptr) {
    *out = nullptr;
    return;
  }
  actor::actorParams_s* const actorParams = ActorParamsOf(params);
  pinataactor::pinataactorParams_s* const pinataParams = PinataActorParamsOf(params);
  if (basicMind != 0) {
    game::gameAssetRefGetAidString(kBasicMindName, mindAid);
    actorParams->strategyPtr = nullptr;
    libcmt::strncpy_s(actorParams->strategyAid, actor::kAidTextSize, kEmptyString, actor::kAidTextSize - 1);
    actorParams->mindPtr = nullptr;
    libcmt::strncpy_s(actorParams->mindAid, actor::kAidTextSize, mindAid, actor::kAidTextSize - 1);
    pinataParams->strategyAid[0] = 0;
  }
  asset::statsCommonGetStatsAidFromTag(bodyName, bodyAid);
  obj::objParams_s* const bodyParams = obj::objParamsAssetOpenDuplicate(bodyAid);

  // The tag's model, marked as a model aid (kind 65), as supportPinataCreateSetAvatarParamsModelForTag does.
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(tag);
  if (unit != nullptr) {
    const stats::statsCommon_s* const stats = unit->common;
    const char* const format = supportPinataCreate_meGetActorAidFormat(tag);
    if (stats::statsCommonGetAidFromStats(stats, tagModelAid, format) != 0) {
      avatar::avatarParamsSetModelAid(params, tagModelAid);
      params->shadowType = kShadowTypeModel;
      asset::StoreAid(kindedAid, (asset::LoadAid(tagModelAid) & kAidKindMask) | kAidKindModel);
      std::memcpy(params->skeletonAid, kindedAid, sizeof(kindedAid));
    }
    --unit->refCount;
  }

  SetPlacement(params, scene, pos, rot, modelScale, modelAid);
  actorParams->bodyPtr = bodyParams;
  actorParams->bodyAid[0] = 0;
  bodyParams->scene = scene;
  meSupportPinataCreateTweakTheParametersToTakeIntoAccountIfTheAvatarIsRemote(params, basicMind, gameId);
  pinatajuice::pinatajuiceCreateParams_s& juice = pinataParams->juice;
  juice.gameScale = gameScale;
  juice.owner = owner;
  juice.age = age;
  juice.tag = tag;
  juice.creationPlayedTime = creationPlayedTime;
  juice.creator = creator;
  pinatajuice::pinatajuiceExpressionSetupParams(params, tagClass, tag);
  CreateFromParams(params, out, stream);
  gl::glMemFree(params);
  gl::glMemFree(bodyParams);
}
DETIP_NATIVE(sub_82575578, meCreateActor);

}  // namespace detip::native::support
