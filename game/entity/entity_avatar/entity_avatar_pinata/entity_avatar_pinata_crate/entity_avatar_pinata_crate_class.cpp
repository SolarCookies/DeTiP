// entity_avatar_pinata_crate_class, native: the crate class (stage 1 entity_avatar_pinata_crate.cpp): its sizes and
// function table, its construction and destruction, its tick and its message handler.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_challenges.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::entity {

using namespace crate;

namespace {

using avatar_support::ConstructSlot;
using avatar_support::DestructSlot;
using avatar_support::MessageSlot;

// The messages the crate's handler answers.
constexpr uint32_t kMsgLiveMessageReceived = 124;
constexpr uint32_t kMsgAvatarDetached = 160;  // +4 the avatar
constexpr uint32_t kMsgLoaded = 173;
constexpr uint32_t kMsgPickedUp = 276;
constexpr uint32_t kMsgPutDown = 279;
constexpr uint32_t kMsgCursorAction = 295;
constexpr uint32_t kMsgAvatarRemoved = 316;   // +4 the avatar
constexpr uint32_t kMsgPlaced = 336;

// The crate's live messages (the id of message 124).
constexpr uint16_t kNetRequestSendTo = 218;
constexpr uint16_t kNetAccessDenied = 219;
constexpr uint16_t kNetSetMode = 220;
constexpr uint16_t kNetNumItems = 221;
constexpr uint16_t kNetWildcards = 222;
constexpr uint16_t kNetMoneyLevel = 223;
constexpr uint16_t kNetMessage = 224;
constexpr uint16_t kNetUnpack = 225;

// The cursor actions it answers: show its result (2) and take it off the cursor (16).
constexpr int32_t kCursorActionShow = 2;
constexpr int32_t kCursorActionRemove = 16;

// The abilities a crate is handled with, and its use.
constexpr uint32_t kHandleAbilities[] = {3u, 4u, 10u, 6u};
constexpr uint32_t kAbilityUse = 83;

// The guide's keyboard blade bit that holds the crate back in mode 3.
constexpr uint32_t kGuideKeyboardUp = 2;

// What it frees when it goes: as broken.
constexpr uint32_t kFreeBroken = 2;

// The juice's display of a crate: its kind (3) and a meter that shows.
constexpr uint32_t kJuiceDisplayKind = 3;

// A crate of this kind is the one the guide's tutorial watches.
constexpr int32_t kModeWatched = 3;

// Message 124: a live message from another box, its offset and its id (the halfword at +16).
struct LiveMsg {
  obj::objMsg_s head;
  Ptr<platform::online::liveMsg_s> msg;
  uint32_t offset;
  const void* sender;  // the address of the box that sent it
  uint16_t id;
};

// Messages 160 and 316: the avatar at +4.
struct AvatarMsg {
  obj::objMsg_s head;
  Ptr<avatarInst_s> avatar;
};

// Message 295: the cursor's action at +4 (its kind first), handled at +12, the cursor's user at +16.
struct CursorActionMsg {
  obj::objMsg_s head;
  Ptr<int32_t> action;
  Ptr<avatar::avatarInst_s> trigger;
  uint32_t handled;
  uint8_t user;
};

// The tick slot: the crate's tick.
void Tick(avatarInst_s* crate) {
  entityAvatarPinataCrate_meInstTick(crate);
}

// The juice's place check the crate gives it (ReturnOne, 8237ACF8): a crate goes anywhere.
uint32_t PlaceAnywhere([[maybe_unused]] avatarInst_s* object, [[maybe_unused]] const ml::mlVec* pos, [[maybe_unused]] const ml::mlRot_s* rot) {
  return 1;
}

// The crate's handle abilities and use set.
void SetHandleAbilities(avatarInst_s* crate, uint32_t on) {
  for (const uint32_t ability : kHandleAbilities) {
    support::supportPinataMsg_Send_AbilityModify(crate, ability, on);
  }
}

// The crate set down on the garden's diggable surface where it stands: its height from the surface.
void SnapToGarden(avatarInst_s* crate) {
  ml::mlVec pos;
  avatar::avatarPosGet(crate, &pos);
  pos.y = support::supportPinataDiggableSurfaceGetSurfaceHeightAtAvatarWp(crate, avatar_support::PinataAvatarOf(crate)->juice.garden);
  avatar::avatarPosSet(crate, &pos);
  avatar::avatarMtxBuild(crate);
}

// The crate's live messages, by their id. Returns what the original leaves in r3 (0 where that is the leftover of a
// call that returns nothing).
uint32_t HandleLiveMessage(avatarInst_s* crate, LiveMsg* live, obj::objMsg_s* msg) {
  switch (live->id) {
    case kNetRequestSendTo:
      entityAvatarPinataCrateNetSyncHandleRequestSendTo(crate, live->msg, live->offset);
      return 0;
    case kNetAccessDenied:
      return entityAvatarPinataCrateNetSyncHandleAccessDenied(crate, live->msg, live->offset);
    case kNetSetMode:
      return entityAvatarPinataCrateNetSyncHandleMode(crate, live->msg, live->offset);
    case kNetNumItems:
      return entityAvatarPinataCrateNetSyncHandleNumItems(crate, live->msg, live->offset);
    case kNetWildcards:
      return entityAvatarPinataCrateNetSyncHandleWildcards(crate, live->msg, live->offset);
    case kNetMoneyLevel:
      return entityAvatarPinataCrateNetSyncHandleMoneyLevel(crate, live->msg, live->offset);
    case kNetMessage:
      return entityAvatarPinataCrateNetSyncHandleMessage(crate, live->msg, live->offset);
    case kNetUnpack:
      entityAvatarPinataCrateNetSyncHandleUnpack(crate, live->msg, live->offset);
      return 0;
    default:
      return pinataavatar::_pinataavatarMessageHandler(crate, msg);
  }
}

}  // namespace

// entityAvatarPinataCrate_meGetSize(sizeInfo): a crate's instance and parameter sizes (6384 and 616 bytes on the guest;
// the crate has no parameters of its own).
void entityAvatarPinataCrate_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataCrateInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}
DETIP_NATIVE(sub_8232C2F0, entityAvatarPinataCrate_meGetSize);

// entityAvatarPinataCrateClassFuncGet(): the crate's function table, filled on the first call.
obj::objFunc_s* entityAvatarPinataCrateClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataCrateInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] { entityAvatarPinataCrateClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_8232C308, entityAvatarPinataCrateClassFuncGet);

// entityAvatarPinataCrateClassFuncInit(funcs): the pinata avatar's table with the crate's functions over it: its size,
// constructor, destructor, messages, tick and draw, and the create (0), version 1 (kept in set 3, one lower than the
// other classes keep it) and version 2 (5) net sync sets. The original fills the crate's own table whatever it is
// given.
void entityAvatarPinataCrateClassFuncInit([[maybe_unused]] pinataavatar::pinataavatarFunc_s* funcs) {
  pinataavatar::pinataavatarFunc_s* table = avatar_support::ClassFuncs<entityAvatarPinataCrateInst_s>().funcs;
  pinataavatar::pinataavatarClassFuncInit(table);
  obj::objFunc_s& objFuncs = table->avatar.objFunctions;
  objFuncs.getSize = entityAvatarPinataCrate_meGetSize;
  objFuncs.constructor = ConstructSlot<entityAvatarPinataCrate_meInstConstruct>;
  objFuncs.destructor = DestructSlot<entityAvatarPinataCrate_meInstDestruct>;
  objFuncs.message = MessageSlot<entityAvatarPinataCrate_meInstMessage>;
  table->avatar.tickX = Tick;
  table->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], _entityAvatarPinataCrateNetSyncPackCreate, _entityAvatarPinataCrateNetSyncUnpackCreate, _entityAvatarPinataCrateNetSyncGetCreateSize, _entityAvatarPinataCrateNetSyncGetCreateParamsSize, _entityAvatarPinataCrateNetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV1CreateMaster], _entityAvatarPinataCrateDOV1NetSyncPackCreate, _entityAvatarPinataCrateDOV1NetSyncUnpackCreate, _entityAvatarPinataCrateDOV1NetSyncGetCreateSize, _entityAvatarPinataCrateDOV1NetSyncGetCreateParamsSize, _entityAvatarPinataCrateDOV1NetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV2Create], _entityAvatarPinataCrateDOV2NetSyncPackCreate, _entityAvatarPinataCrateDOV2NetSyncUnpackCreate, _entityAvatarPinataCrateDOV2NetSyncGetCreateSize, _entityAvatarPinataCrateDOV2NetSyncGetCreateParamsSize, _entityAvatarPinataCrateDOV2NetSyncCreateExecute);
}
DETIP_NATIVE(sub_8232C368, entityAvatarPinataCrateClassFuncInit);

// entityAvatarPinataCrate_meInstConstruct(inst, params, fromStream): an empty crate: no sender, cash, name or message,
// coins as its accessory in transit, a storage of group 1 and variant 46, its four load units cleared, the juice given
// the crate's place check, impact and meter functions, and mode 2. Retail quirk: the juice's display fields are set
// without checking for a juice (a native crate always has one). Returns 1.
uint32_t entityAvatarPinataCrate_meInstConstruct(avatarInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  entityAvatarPinataCrateInst_s* part = CrateOf(inst);
  part->fromId = 0;
  part->cash = 0;
  part->readOnlyCashLevel = 0;
  part->accessory.tag = kTagCoins;
  part->accessory.colour = 14;
  part->sceneId = 1;
  part->tag = kTagCrate;
  part->mode = kCrateModeNone;
  part->preferredMode = kCrateModeNone;
  part->properties = 0;
  part->destroyWhenComplete = 0;
  part->destroyContentsWhenComplete = 0;
  part->verifyTask = 0;
  part->numWildcards = 0;
  part->message[0] = 0;
  part->from[0] = 0;
  part->surprise.surpriseType = 0;
  for (uint32_t k = 0; k < kCrateSurpriseUnits; ++k) {
    pinataavatar::pinataavatarLoadUnit_u& unit = part->surprise.loadUnits[k];
    gl::glMemClear1(&unit, 0, static_cast<uint32_t>(sizeof(unit)));
    asset::assetDbPackageManagerInitLoadUnit(&unit.unit);
    part->surprise.tags[k] = kTagNone;
  }
  pinatajuice::pinatajuiceInst_s* juice = Juice(inst);
  part->storage.numOfObj = 0;
  part->storage.maxObj = 0;
  part->storage.units = nullptr;
  part->storage.storedTag = 1;
  part->storage.storedTagClass = 46;
  if (juice != nullptr) {
    pinatajuice::pinatajuiceInstSetPlaceCheck(juice, PlaceAnywhere);
    juice->onImpact = entityAvatarPinataCrate_meOnImpact;
    pinatajuice::pinatajuiceInstSetOnImpactSecond(juice, entityAvatarPinataCrate_meOnImpact);
  }
  pinatajuice::pinatajuiceInst_s* owner = Juice(inst);
  owner->display.unknown_08 = kJuiceDisplayKind;
  pinatajuice::pinatajuiceInstSetGetMeterValue(owner, entityAvatarPinataCrateStorageGetUsed);
  owner->display.meterMin = 0;
  owner->display.meterMax = 0;
  owner->display.showMeter = 1;
  pinatajuice::pinatajuiceInst_s* interacting = Juice(inst);
  if (interacting != nullptr) {
    interacting->interactionPossible = 1;
    SendInteraction(interacting, 1u);
  }
  _entityAvatarPinataCrateInstSetMode(inst, kCrateModeReady);
  return 1;
}
DETIP_NATIVE(sub_8232C488, entityAvatarPinataCrate_meInstConstruct);

// entityAvatarPinataCrate_meInstDestruct(inst): a crate still waiting on the guide's keyboard (mode 3) drops the
// keyboard's completion callback; what the crate stores is let go as broken.
void entityAvatarPinataCrate_meInstDestruct(avatarInst_s* inst) {
  if (CrateOf(inst)->mode == kModeWatched) {
    app::appMainGuideClearKeyboardDone();
  }
  entityAvatarPinataCrateStorageFree(inst, kFreeBroken);
}
DETIP_NATIVE(sub_8232C630, entityAvatarPinataCrate_meInstDestruct);

// entityAvatarPinataCrate_meInstTick(inst): mode 3 waits for the guide's keyboard to close and goes on to its preferred
// mode; mode 4 hides the animals and goes to 5 when they are; 5 and 6 go on to 6 and 7 at the end of their anim; in
// mode 8 the host waits for its four load units and then spawns what they load. Then the pinata avatar's tick.
void entityAvatarPinataCrate_meInstTick(avatarInst_s* inst) {
  entityAvatarPinataCrateInst_s* part = CrateOf(inst);
  switch (part->mode) {
    case kCrateModeMessage:
      if ((app::appMainGuideGetActiveBlades() & kGuideKeyboardUp) == 0) {
        _entityAvatarPinataCrateInstSetMode(inst, part->preferredMode);
      }
      break;
    case kCrateModeSending:
      if (entityAvatarPinataCrateStorageTickHideAnimals(inst) != 0) {
        _entityAvatarPinataCrateInstSetMode(inst, kCrateModeClosing);
      }
      break;
    case kCrateModeClosing:
      if (avatar::avatarAnimIsStreamAtEnd(inst, 0u) != 0) {
        _entityAvatarPinataCrateInstSetMode(inst, kCrateModeDisappearing);
      }
      break;
    case kCrateModeDisappearing:
      if (avatar::avatarAnimIsStreamAtEnd(inst, 0u) != 0) {
        _entityAvatarPinataCrateInstSetMode(inst, kCrateModeFreed);
      }
      break;
    case kCrateModeSurprise:
      if (!IsClient()) {
        bool loaded = true;
        for (uint32_t unit = 0; unit < kCrateSurpriseUnits && loaded; ++unit) {
          loaded = asset::assetDbPackageManagerIsUnitLoaded(&part->surprise.loadUnits[unit].unit) != 0;
        }
        if (loaded) {
          entityAvatarPinataCrate_meSpawnContents(inst);
        }
      }
      break;
    default:
      break;
  }
  pinataavatar::pinataavatarInstTick(inst);
}
DETIP_NATIVE(sub_8232CED8, entityAvatarPinataCrate_meInstTick);

// entityAvatarPinataCrate_meInstMessage(inst, msg): the crate's messages. Its live messages (124) go to their handlers;
// a detached or removed avatar (160, 316) leaves its storage on the host; loaded (173) it takes up what its mode shows;
// picked up (276) it loses its handling abilities and use, put down (279) it sits on the garden's surface and gets them
// back (use only on the host for a host only crate); a cursor action (295) shows the crate's result (2) or takes the
// crate off whichever player's cursor holds it (16); placed (336) it sits on the surface unless it is disappearing.
// Everything else, and most of these after, goes to the pinata avatar's handler. Returns what the original leaves in
// r3 (0 where that is the leftover of a call that returns nothing).
uint32_t entityAvatarPinataCrate_meInstMessage(avatarInst_s* inst, obj::objMsg_s* msg) {
  entityAvatarPinataCrateInst_s* part = CrateOf(inst);
  switch (msg->id) {
    case kMsgLiveMessageReceived:
      return HandleLiveMessage(inst, reinterpret_cast<LiveMsg*>(msg), msg);
    case kMsgAvatarDetached:
    case kMsgAvatarRemoved:
      if (!IsClient()) {
        entityAvatarPinataCrateStorageRemove(inst, reinterpret_cast<AvatarMsg*>(msg)->avatar, 0u);
      }
      break;
    case kMsgLoaded:
      _entityAvatarPinataCrateDoStuffWhenLoaded(inst);
      break;
    case kMsgPickedUp:
      SetHandleAbilities(inst, 0u);
      support::supportPinataMsg_Send_AbilityModify(inst, kAbilityUse, 0u);
      break;
    case kMsgPutDown: {
      if (avatar_support::PinataAvatarOf(inst)->juice.garden.get() != nullptr) {
        SnapToGarden(inst);
      }
      SetHandleAbilities(inst, 1u);
      uint32_t use = 0;
      if ((part->properties & kCratePropertyHostOnly) != 0 && !IsClient()) {
        use = 1;
      }
      support::supportPinataMsg_Send_AbilityModify(inst, kAbilityUse, use);
      break;
    }
    case kMsgCursorAction: {
      auto* action = reinterpret_cast<CursorActionMsg*>(msg);
      if (action->action.get() == nullptr) {
        break;
      }
      const int32_t kind = *action->action;
      if (kind == kCursorActionShow) {
        void* results = garden::gardenMainChallenges(garden::gardenMainGetGarden()).get();
        if (results != nullptr) {
          scenecontrol::meShowCrateResult(static_cast<scenecontrol::entitySceneControlPinataChallengesRuntime_s*>(results), inst, action->user);
        }
        action->handled = 1;
        break;
      }
      if (kind != kCursorActionRemove) {
        break;
      }
      // The scene's two players' cursors (its pinata workspace's cursor block, +20 and +24); one holding the crate
      // lets it go. Retail quirk: without a scene the cursors are read from guest addresses 20 and 24.
      for (uint32_t i = 0; i < 2; ++i) {
        app::appScene_s* scene = inst->scene;
        scene::scenePinataCursorTargets_s& cursors = scene->game->cursorTargets;
        cursor::cursorInst_s* cursor = i == 0 ? cursors.cursorShown.get() : cursors.cursorOther.get();
        if (cursor == nullptr) {
          continue;
        }
        if (cursor::cursorMarkerGetPickedUp(cursor::cursorInstGetMarker(cursor)) == inst) {
          scene::sceneAvatarRemoveInstX(inst);
        }
      }
      return 0;
    }
    case kMsgPlaced:
      if (part->mode == kCrateModeDisappearing || avatar_support::PinataAvatarOf(inst)->juice.garden.get() == nullptr) {
        return 0;
      }
      SnapToGarden(inst);
      return 0;
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(inst, msg);
}
DETIP_NATIVE(sub_8232C660, entityAvatarPinataCrate_meInstMessage);

// The crate's fields other modules read inline (native only, unmarked).
int32_t entityAvatarPinataCrateGetState(const avatarInst_s* crate) {
  return CrateOf(crate)->mode;
}

uint32_t entityAvatarPinataCrateGetPinataCount(const avatarInst_s* crate) {
  return CrateOf(crate)->storage.numOfObj;
}

avatarInst_s* entityAvatarPinataCrateGetPinata(const avatarInst_s* crate, uint32_t index) {
  return CrateOf(crate)->storage.units[index].target;
}

void entityAvatarPinataCrateSetOpen(avatarInst_s* crate, uint32_t open) {
  CrateOf(crate)->storage.maxObj = open;
}

}  // namespace detip::native::entity
