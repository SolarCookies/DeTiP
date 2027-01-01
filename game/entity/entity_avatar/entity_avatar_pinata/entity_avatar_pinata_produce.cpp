// entity_avatar_pinata_produce, native: the produce plants and homes give (fruit, eggs and the like): their class,
// their food source and squash effect, their abilities, their colour textures, their modes, their messages and their
// save (stage 1 game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce.cpp).

#include <cmath>
#include <cstdint>

#include "assets/asset_made.h"
#include "core/native.h"
#include "game/asset/asset.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_food_serialise.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_sweet.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using namespace produce;

constexpr int32_t kDefIdProduce = 31;

constexpr int32_t kNegatedTag = 699;     // the produce whose juice value is negated when made, and that tells its scene
constexpr float kNegate = -1.0f;         // 0x820F5ABC
constexpr float kStartDamping = 0.75f;   // 0x8212BF74
constexpr float kFallGravity = -250.0f;  // 0x821618E0
constexpr int32_t kFoodSourceKind = 5;
constexpr int32_t kCalloutLanded = 70;
constexpr uint32_t kSurfaceMaskSolid = 4;  // the deflect surface mask an unsquashed produce collides with
constexpr int32_t kFirstSurfaceTag = 723;  // tags 723 to 725 are put on the ground when they fall
constexpr int32_t kLastSurfaceTag = 725;

// The colours a produce can come in (the tag its juice keeps in tagBeforeTransmute) and their textures.
constexpr int32_t kColourRed = 720;
constexpr int32_t kColourGreen = 721;
constexpr int32_t kColourBlue = 722;
constexpr uint32_t kAidTextSize = 128;

// The messages the produce handles.
constexpr uint32_t kMsgSquash = 19;
constexpr uint32_t kMsgSceneInsert = 44;
constexpr uint32_t kMsgLive = 124;  // live message 214: the mode a session member sent
constexpr uint32_t kMsgUnsquash = 160;
constexpr uint32_t kMsgColour = 163;
constexpr uint32_t kMsgColourToo = 173;
constexpr uint32_t kMsgSetOwner = 260;
constexpr uint32_t kMsgEat = 262;
constexpr uint32_t kMsgGetFoodSource = 269;
constexpr uint32_t kMsgPickedUp = 276;
constexpr uint32_t kMsgDropped = 279;
constexpr uint32_t kMsgSellable = 286;
constexpr uint32_t kMsgUnsquashToo = 316;
constexpr uint32_t kMsgAttach = 317;
constexpr uint32_t kMsgDetach = 319;
constexpr uint32_t kMsgDetachToo = 320;
constexpr uint32_t kMsgProduceInserted = 334;
constexpr uint32_t kMsgReposition = 336;
constexpr uint32_t kMsgHarvest = 344;
constexpr uint32_t kMsgSettle = 355;
constexpr uint32_t kMsgHide = 365;
constexpr uint32_t kMsgRest = 370;
constexpr uint32_t kMsgIsProduce = 487;
constexpr uint32_t kMsgTake = 679;
constexpr uint16_t kLiveMode = 214;
constexpr uint32_t kGameIdBits = 21;

// The message layouts the produce reads (guest offsets in the comments).
struct AvatarMsg {  // 19 (handled at +36), 160, 316, 317, 319, 320, 334: an avatar at +4
  obj::objMsg_s head;
  Ptr<avatarInst_s> avatar;
  uint8_t unknown_08[28];
  uint32_t handled;
};

struct SceneMsg {  // 44: the scene at +4
  obj::objMsg_s head;
  Ptr<app::appScene_s> scene;
};

struct LiveMsg {  // 124: a live message from another box, its offset and its id (the halfword at +16)
  obj::objMsg_s head;
  Ptr<platform::online::liveMsg_s> msg;
  uint32_t offset;
  const void* sender;  // the address of the box that sent it
  uint16_t id;
};

struct WordMsg {  // 260 the owner kind, 286 the sellability, 365 hidden, 487 the answer, 679 on or off: a word at +4
  obj::objMsg_s head;
  uint32_t value;
};

struct FoodSourceMsg {  // 269: the food source answered at +4
  obj::objMsg_s head;
  Ptr<scene::scenePinataFoodSource_s> source;
};

struct HarvestMsg {  // 344: the harvester at +4, the locator at +8 (a halfword)
  obj::objMsg_s head;
  Ptr<avatarInst_s> harvester;
  uint16_t kind;
};

struct InsertedMsg {  // 334: the produce put in the scene
  obj::objMsg_s head;
  Ptr<avatarInst_s> produce;
};

// The original's ability arguments of a mode: on, eatable and the extra one.
struct Abilities {
  uint32_t on;
  uint32_t eatable;
  uint32_t extra;
};

// The produce's food source made to occupy its partition cube again, or let go of it.
void OccupyFoodSource(scene::scenePinataFoodSource_s* source) {
  SourceBackInCube(source);
}

void ReleaseFoodSource(scene::scenePinataFoodSource_s* source) {
  SourceOffCube(source);
}

// What leaving a mode undoes (SetMode's first step, inlined by the message handlers too): a hidden produce goes back in
// the draw lists, an owned one is available again, a squashed one is unsquashed, and on the host a produce that was
// hidden or falling occupies its food source cube again (a falling one moves its food source to where it is); a taken
// or attached one always does.
void LeaveMode(avatarInst_s* produce, int32_t mode) {
  entityAvatarPinataProduceInst_s* part = ProduceOf(produce);
  switch (mode) {
    case kProduceModeHidden:
      avatar::avatarDrawAddToLists(produce, produce->scene);
      if (produce->_draw.hide > 0) {
        --produce->_draw.hide;
      }
      if (!IsClient()) {
        OccupyFoodSource(part->foodSource);
      }
      break;
    case kProduceModeFalling: {
      if (IsClient()) {
        break;
      }
      OccupyFoodSource(part->foodSource);
      ml::mlVec pos;
      avatar::avatarPosGet(produce, &pos);
      scene::scenePinataFoodSource_s* source = part->foodSource;
      scene::scenePinataFoodSourceUpdate(source, &pos, source->manager->scene);
      break;
    }
    case kProduceModeSquashed: {
      const int32_t state = part->squashEffect.mode;
      if (state == 2 || state == 3 || state == 4) {
        support::supportPinataAvatarSquashUndoSquash(&part->squashEffect, produce);
      }
      break;
    }
    case kProduceModeOwned:
      support::supportPinataAvatarSetupAvailability(produce, 1);
      break;
    case kProduceModeTaken:
    case kProduceModeAttached:
      OccupyFoodSource(part->foodSource);
      break;
    default:
      break;
  }
}

// Entering the squashed mode (SetMode's mode 8, inlined by the squash message): the squash effect updated; when it is
// over the produce unsquashes, else it collides with nothing and its abilities are off.
void EnterSquashed(avatarInst_s* produce) {
  entityAvatarPinataProduceInst_s* part = ProduceOf(produce);
  part->mode = kProduceModeSquashed;
  if (support::supportPinataAvatarSquashUpdateSquashEffect(produce, &part->squashEffect) != 0) {
    entityAvatarPinataProduce_meUnSquash(produce);
    entityAvatarPinataProduce_meSetProduceAbilities(produce, 1, 1, 0);
    return;
  }
  produce->_deflect.surfaceMask = 0;
  entityAvatarPinataProduce_meSetProduceAbilities(produce, 0, 0, 0);
}

// Entering mode 10 or 11 from a message (inlined): the mode the produce had kept as its previous one, the mode left,
// its food source let go and its abilities off (the extra one on for 10).
void EnterDetachedMode(avatarInst_s* produce, int32_t mode, int32_t newMode, uint32_t extra) {
  entityAvatarPinataProduceInst_s* part = ProduceOf(produce);
  part->prevMode = mode;
  LeaveMode(produce, mode);
  part->mode = newMode;
  ReleaseFoodSource(part->foodSource);
  entityAvatarPinataProduce_meSetProduceAbilities(produce, 0, 0, extra);
}

// Mode 2: the food source occupies its cube again; a produce dropped where animals should hear of it tells the
// nearest, and its juice's creation time becomes the garden's played seconds (0 without a garden).
void EnterResting(avatarInst_s* produce) {
  entityAvatarPinataProduceInst_s* part = ProduceOf(produce);
  scene::scenePinataFoodSource_s* source = part->foodSource;
  if (!SourceInCube(source)) {
    OccupyFoodSource(source);
  }
  if (part->shouldNotifyAnimalsOnRest == 0) {
    return;
  }
  support::supportPinataAvatarSendAvatarDroppedToNearestAnimal(produce);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(produce);
  if (juice != nullptr && produce->scene.get() != nullptr) {
    garden::gardenMain_s* garden = produce->scene->game->garden;
    juice->creationPlayedTime = garden != nullptr ? garden::gardenMainGetPlayedSeconds(garden) : 0.0f;
  }
  part->shouldNotifyAnimalsOnRest = 0;
}

// Mode 3: the food source lets go of its cube; tags 723 to 725 are put straight on the diggable surface and rest.
Abilities EnterFalling(avatarInst_s* produce) {
  entityAvatarPinataProduceInst_s* part = ProduceOf(produce);
  scene::scenePinataFoodSource_s* source = part->foodSource;
  if (SourceInCube(source)) {
    ReleaseFoodSource(source);
  }
  const int32_t tag = produce->_pinata.tag;
  if (tag < kFirstSurfaceTag || tag > kLastSurfaceTag) {
    return {0, 1, 0};
  }
  ml::mlVec pos;
  avatar::avatarPosGet(produce, &pos);
  const float height = support::supportPinataDiggableSurfaceGetSurfaceHeightAtAvatarWp(produce, avatar_support::PinataAvatarOf(produce)->juice.garden);
  pos.y = height;
  avatar::avatarPosSet(produce, &pos);
  avatar::avatarMtxBuild(produce);
  entityAvatarPinataProduceSetMode(produce, kProduceModeResting);
  return {1, 1, 0};
}

// The live message 214 a session member sends with the produce's mode: the mode read from the create pack and set.
void HandleLiveMode(avatarInst_s* produce, const LiveMsg* msg) {
  const uint32_t offset = msg->offset;
  platform::online::liveMsg_s* live = msg->msg;
  if (produce->scene.get() == nullptr) {
    return;
  }
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  platform::online::liveMsgsInstUnpackUsingStaticBufferForEx(live, nullptr, buffer, 0, offset);
  int32_t mode = 0;
  platform::online::netPackInstCompressFrom(platform::online::netPackPinataGetProducePack(), buffer, &mode, 0, kGameIdBits);
  entityAvatarPinataProduceSetMode(produce, mode);
  platform::online::meLiveMsgsInstReleaseDataBuffer(buffer);
}

// Message 19: a squashable produce (not tag 699, its squash ready) is squashed by the message's avatar (mode 8
// inlined); the message is marked as squashing it.
void HandleSquash(avatarInst_s* produce, AvatarMsg* msg, int32_t mode) {
  entityAvatarPinataProduceInst_s* part = ProduceOf(produce);
  if (produce->_pinata.tag != kNegatedTag && part->squashEffect.mode == 1) {
    part->squashEffect.squashingAvatar = msg->avatar;
    LeaveMode(produce, mode);
    EnterSquashed(produce);
  }
  msg->handled = 1;
}

// Message 365: hidden (1) or shown resting (2) at once in a scene, else wanted for when it is put in one; the host then
// sends its mode.
void HandleHide(avatarInst_s* produce, const WordMsg* msg) {
  entityAvatarPinataProduceInst_s* part = ProduceOf(produce);
  const int32_t mode = msg->value != 0 ? kProduceModeHidden : kProduceModeResting;
  if (produce->scene.get() != nullptr) {
    entityAvatarPinataProduceSetMode(produce, mode);
  } else {
    part->wantedMode = mode;
  }
  if (IsHosting()) {
    entityAvatarPinataProduceNetSyncSendMode(produce, part->mode);
  }
}

// The class's slots on the avatar, and the create params sizes support_pinata_sweet.h defines without parameters.
int32_t ConstructSlot(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return static_cast<int32_t>(entityAvatarPinataProduce_meInstConstruct(avatar_support::AsAvatar(inst), params, fromStream));
}

void TickSlot(avatarInst_s* produce) {
  entityAvatarPinataProduce_meInstTick(produce);
}

uint32_t CreateParamsSizeSlot([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return support::_entityAvatarPinataProduceNetSyncGetCreateParamsSize();
}

uint32_t DOV1CreateParamsSizeSlot([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return support::_entityAvatarPinataProduceDOV1NetSyncGetCreateParamsSize();
}

}  // namespace

// entityAvatarPinataProduce_meGetSize(sizeInfo): a produce's instance and parameter sizes (4688 and 872 bytes on the
// guest).
void entityAvatarPinataProduce_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataProduceInst_s>();
  sizeInfo->parameters = avatar_support::EntityParamsSize<entityAvatarPinataProduceParams_s>();
}
DETIP_NATIVE(sub_82352680, entityAvatarPinataProduce_meGetSize);

// entityAvatarPinataProduceClassFuncGet(): the produce's function table, filled on the first call.
obj::objFunc_s* entityAvatarPinataProduceClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataProduceInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] { entityAvatarPinataProduceClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_82352698, entityAvatarPinataProduceClassFuncGet);

// entityAvatarPinataProduceClassFuncInit(funcs): the pinata avatar's table with the produce's slots over it: its size,
// constructor, destructor, messages, tick and draw, and the create (0), version 1 (4) and version 2 (5) net sync sets
// (version 2 sharing the live create's params size). It always fills the produce's own table, whatever it is given.
void entityAvatarPinataProduceClassFuncInit([[maybe_unused]] pinataavatar::pinataavatarFunc_s* funcs) {
  pinataavatar::pinataavatarFunc_s* table = avatar_support::ClassFuncs<entityAvatarPinataProduceInst_s>().funcs;
  pinataavatar::pinataavatarClassFuncInit(table);
  obj::objFunc_s& objFuncs = table->avatar.objFunctions;
  objFuncs.getSize = entityAvatarPinataProduce_meGetSize;
  objFuncs.constructor = ConstructSlot;
  objFuncs.destructor = avatar_support::DestructSlot<entityAvatarPinataProduce_meInstDestruct>;
  objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataProduce_meInstMessage>;
  table->avatar.tickX = TickSlot;
  table->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], _entityAvatarPinataProduceNetSyncPackCreate, _entityAvatarPinataProduceNetSyncUnpackCreate, _entityAvatarPinataProduceNetSyncGetCreateSize, CreateParamsSizeSlot, _entityAvatarPinataProduceNetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV1CreateSlave], _entityAvatarPinataProduceDOV1NetSyncPackCreate, _entityAvatarPinataProduceDOV1NetSyncUnpackCreate, _entityAvatarPinataProduceDOV1NetSyncGetCreateSize, DOV1CreateParamsSizeSlot, _entityAvatarPinataProduceDOV1NetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV2Create], _entityAvatarPinataProduceDOV2NetSyncPackCreate, _entityAvatarPinataProduceDOV2NetSyncUnpackCreate, _entityAvatarPinataProduceDOV2NetSyncGetCreateSize, CreateParamsSizeSlot, _entityAvatarPinataProduceDOV2NetSyncCreateExecute);
}
DETIP_NATIVE(sub_823526F8, entityAvatarPinataProduceClassFuncInit);

// entityAvatarPinataProduce_meInstConstruct(produce, params, loading): the juice's calls; a new produce starts with
// wanted mode 2 and a damping of three quarters on its y offset; its harvest wobble's asset from the params, its squash
// effect when its stats squash, and a negated juice value for tag 699 when made. Returns 1. (Without stats the
// original reads the squash flag from guest address 844; a native produce has its stats.)
uint32_t entityAvatarPinataProduce_meInstConstruct(avatarInst_s* produce, const obj::objParams_s* params, int32_t loading) {
  entityAvatarPinataProduceInst_s* part = ProduceOf(produce);
  const entityAvatarPinataProduceParams_s* own = ProduceParamsOf(params);
  const stats::statsAvatarProduce_s* stats = ProduceStats(produce);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(produce);
  if (juice != nullptr) {
    pinatajuice::pinatajuiceInstSetPlaceHere(juice, vegetable::ReturnOne);
    juice->onImpact = meOnImpact_4;
    pinatajuice::pinatajuiceInstSetOnImpactSecond(juice, meOnImpact_4);
  }
  if (loading == 0) {
    part->mode = 0;
    part->prevMode = 0;
    part->wantedMode = kProduceModeResting;
    part->damping = kStartDamping;
    pinataavatar::pinataavatarSetYOffset(produce);
  }
  libcmt::strncpy_s(part->harvestData.wobbleAsset, kProduceAssetTextSize, own->wobbleAsset, kProduceAssetTextSize - 1);
  if (stats->canBeSquashed != 0) {
    support::supportPinataAvatarSquashInitSquashEffect(produce, &part->squashEffect, own->squashAsset);
  }
  if (loading == 0 && avatar_support::PinataAvatarOf(produce)->juice.tag == kNegatedTag) {
    pinatajuice::pinatajuiceInst_s* owner = JuiceOf(produce);
    const float value = static_cast<float>(owner->basicValue);
    const int32_t negated = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(value * kNegate));
    pinatajuice::pinatajuiceSetBasicValue(owner, negated);
  }
  return 1;
}
DETIP_NATIVE(sub_82352818, entityAvatarPinataProduce_meInstConstruct);

// entityAvatarPinataProduce_meInstDestruct(produce): its food source removed, its eat state released, its owner's patch
// up task cancelled, and its colour override and texture let go.
void entityAvatarPinataProduce_meInstDestruct(avatarInst_s* produce) {
  entityAvatarPinataProduceInst_s* part = ProduceOf(produce);
  if (part->foodSource.get() != nullptr) {
    scene::scenePinataFoodSourceRemove(part->foodSource);
    part->foodSource = nullptr;
  }
  support::supportPinataAvatarEatRelease(&part->eatData);
  Ptr<game::gameIdPatchupTask_s>* task = &part->squashEffect.patchupTask;
  if (task->get() != nullptr) {
    game::gameIdPatchupCancelTask(*task);
    *task = nullptr;
  }
  gl::glModelTexOverride_s* colour = part->colourOverride;
  if (colour != nullptr) {
    gl::glModelTexOverrideReplaceTexture(colour, nullptr, 0);
    gl::glMemFree(colour);
    part->colourOverride = nullptr;
  }
  void* texture = part->colourTexture;
  if (texture != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(texture));
    part->colourTexture = nullptr;
  }
}
DETIP_NATIVE(sub_82352960, entityAvatarPinataProduce_meInstDestruct);

// entityAvatarPinataProduce_meUnSquash(produce): back to mode 2, colliding again, its squash set going and its abilities
// on. (The original passes no avatar to the squash's set mode.)
void entityAvatarPinataProduce_meUnSquash(avatarInst_s* produce) {
  entityAvatarPinataProduceSetMode(produce, kProduceModeResting);
  produce->_deflect.surfaceMask = kSurfaceMaskSolid;
  support::supportPinataAvatarSquash_meSetMode(nullptr, &ProduceOf(produce)->squashEffect, 1);
  entityAvatarPinataProduce_meSetProduceAbilities(produce, 1, 1, 0);
}
DETIP_NATIVE(sub_82353D08, entityAvatarPinataProduce_meUnSquash);

// entityAvatarPinataProduce_meHandleSceneInsertMsg(produce, msg): a produce put in a scene: tag 699 (not a decoy) tells
// everything in the scene (message 334), it becomes one of the garden's food sources, takes its wanted mode with no
// owner, is handled as a pinata avatar, and is repositioned on the diggable surface unless it is carried or falling.
// Returns the pinata avatar handler's answer (the original returns the reposition's leftover r3 when it repositions).
uint32_t entityAvatarPinataProduce_meHandleSceneInsertMsg(avatarInst_s* produce, obj::objMsg_s* msg) {
  entityAvatarPinataProduceInst_s* part = ProduceOf(produce);
  app::appScene_s* scene = reinterpret_cast<const SceneMsg*>(msg)->scene;
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(produce);
  if (produce->_pinata.tag == kNegatedTag && support::supportPinataObjIsDecoy(produce) == 0) {
    InsertedMsg inserted{};
    obj::objMsgInit(&inserted.head, kMsgProduceInserted);
    inserted.produce = produce;
    scene::sceneObjMsgSendToAllInScene(scene, &inserted.head);
  }
  if (part->foodSource.get() == nullptr) {
    entityAvatarPinataProduceInsertFoodSource(produce, scene);
  }
  if (juice->owner == 0) {
    entityAvatarPinataProduceSetMode(produce, part->wantedMode);
  }
  const uint32_t result = pinataavatar::_pinataavatarMessageHandler(produce, msg);
  if (JuiceOf(produce)->pickup.pickedUpBy.id.id != 0 || part->mode == kProduceModeFalling) {
    return result;
  }
  support::supportPinataAvatarPosRePosOnDiggSurfByVolume(produce, nullptr, nullptr);
  return result;
}
DETIP_NATIVE(sub_82353D68, entityAvatarPinataProduce_meHandleSceneInsertMsg);

// entityAvatarPinataProduce_meSetProduceAbilities(produce, on, eatable, extra): the produce's abilities 3, 4, 5, 6, 58,
// 64, 65 and 122 set to `on`, ability 10 too (never for tag 699), ability 9 when on or `extra`, ability 2 when on or
// `eatable`.
void entityAvatarPinataProduce_meSetProduceAbilities(avatarInst_s* produce, uint32_t on, uint32_t eatable, uint32_t extra) {
  const uint32_t tagged = produce->_pinata.tag == kNegatedTag ? 0u : on;
  support::supportPinataMsg_Send_AbilityModify(produce, 3, on);
  support::supportPinataMsg_Send_AbilityModify(produce, 4, on);
  support::supportPinataMsg_Send_AbilityModify(produce, 10, tagged);
  support::supportPinataMsg_Send_AbilityModify(produce, 9, (on != 0 || extra != 0) ? 1u : 0u);
  support::supportPinataMsg_Send_AbilityModify(produce, 122, on);
  support::supportPinataMsg_Send_AbilityModify(produce, 5, on);
  support::supportPinataMsg_Send_AbilityModify(produce, 6, on);
  support::supportPinataMsg_Send_AbilityModify(produce, 58, on);
  support::supportPinataMsg_Send_AbilityModify(produce, 64, on);
  support::supportPinataMsg_Send_AbilityModify(produce, 65, on);
  support::supportPinataMsg_Send_AbilityModify(produce, 2, (on != 0 || eatable != 0) ? 1u : 0u);
}
DETIP_NATIVE(sub_82354078, entityAvatarPinataProduce_meSetProduceAbilities);

// entityAvatarPinataProduceSetColourTexture(produce): the texture of the juice's colour (red, green or blue, the tag
// its juice keeps in tagBeforeTransmute; tags 723 to 725 start red) opened by the stats' name and put on the model's
// "swap" override. When the texture is missing the override is let go only if it was never made (the original's test
// is the wrong way round, so it hands the override calls a null override).
void entityAvatarPinataProduceSetColourTexture(avatarInst_s* produce) {
  entityAvatarPinataProduceInst_s* part = ProduceOf(produce);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(produce);
  const stats::statsAvatarProduce_s* stats = ProduceStats(produce);
  const char* format = nullptr;
  switch (juice->tagBeforeTransmute) {
    case kColourRed:
      format = "aid_texture_pinata_avatar_produce_%s_red";
      break;
    case kColourGreen:
      format = "aid_texture_pinata_avatar_produce_%s_green";
      break;
    case kColourBlue:
      format = "aid_texture_pinata_avatar_produce_%s_blue";
      break;
    default: {
      const int32_t tag = produce->_pinata.tag;
      if (tag < kFirstSurfaceTag || tag > kLastSurfaceTag) {
        return;
      }
      juice->tagBeforeTransmute = kColourRed;
      format = "aid_texture_pinata_avatar_produce_%s_red";
      break;
    }
  }
  char aid[kAidTextSize];
  asset::assetIdPrintf(aid, format, stats->avatarCommon.common.assetModel);
  // Native only: a mod's own model has no pictures for these colours and no place for one, so it stays as it is.
  if (!assets::HasAsset(aid)) {
    return;
  }
  part->colourOverride = gl::glModelTexOverrideAlloc(produce->_model.draw, "swap");
  void* texture = asset::assetManOpen(aid);
  part->colourTexture = texture;
  if (texture != nullptr) {
    gl::glModelTexOverrideReplaceTexture(part->colourOverride, texture, 0);
    return;
  }
  if (part->colourOverride.get() == nullptr) {
    gl::glModelTexOverrideReplaceTexture(nullptr, nullptr, 0);
    gl::glMemFree(nullptr);
    part->colourOverride = nullptr;
  }
  part->colourTexture = nullptr;
}
DETIP_NATIVE(sub_82354188, entityAvatarPinataProduceSetColourTexture);

// entityAvatarPinataProduce_meInstTick(produce): by mode: falling (3) until it lands (mode 4; gravity -250, its damping
// as the bounce, no pitch, kept in the garden), eaten (5), harvested (6) and squashed (8) by their own ticks; then the
// pinata avatar's tick.
void entityAvatarPinataProduce_meInstTick(avatarInst_s* produce) {
  constexpr uint32_t kNoPitch = 0;
  constexpr int32_t kMayBounce = 1;
  constexpr int32_t kKeepInGarden = 1;
  constexpr int32_t kKeepOnSurface = 0;
  entityAvatarPinataProduceInst_s* part = ProduceOf(produce);
  switch (part->mode) {
    case kProduceModeFalling:
      if (support::supportPinataAvatarTickFall(produce, produce->_timer.secs, kFallGravity, kNoPitch, nullptr, nullptr, nullptr, part->damping, 0.0f, nullptr, kMayBounce, kKeepInGarden, kKeepOnSurface) == 2) {
        entityAvatarPinataProduceSetMode(produce, kProduceModeLanding);
      }
      break;
    case kProduceModeBeingEaten:
      support::supportPinataAvatarEatTick(produce, &part->eatData, part->foodSource);
      break;
    case kProduceModeBeingHarvested:
      support::supportPinataAvatarHarvestTick(produce, &part->harvestData);
      break;
    case kProduceModeSquashed:
      if (support::supportPinataAvatarSquashUpdateSquashEffect(produce, &part->squashEffect) != 0) {
        entityAvatarPinataProduce_meUnSquash(produce);
      }
      break;
    default:
      break;
  }
  pinataavatar::pinataavatarInstTick(produce);
}
DETIP_NATIVE(sub_823529F8, entityAvatarPinataProduce_meInstTick);

// entityAvatarPinataProduceSetMode(produce, mode): the old mode left (LeaveMode), the new one entered, and the
// produce's abilities set for it: 0 shows it, 1 hides it, 2 rests, 3 falls, 4 lands (resting if its fall was slow
// against the gravity step, else falling again; the landing callout plays and the abilities stay), 5 is eaten, 6
// harvested, 7 held, 8 squashed, 9 owned, 10 and 11 taken. (The original returns what its last call leaves in r3; no
// caller reads it.)
void entityAvatarPinataProduceSetMode(avatarInst_s* produce, int32_t mode) {
  entityAvatarPinataProduceInst_s* part = ProduceOf(produce);
  LeaveMode(produce, part->mode);
  part->mode = mode;
  Abilities abilities{0, 0, 0};
  switch (mode) {
    case kProduceModeVisible:
      abilities = {1, 1, 0};
      break;
    case kProduceModeHidden:
      avatar::avatarDrawRemoveFromLists(produce, 0);
      ++produce->_draw.hide;
      if (!IsClient()) {
        ReleaseFoodSource(part->foodSource);
      }
      break;
    case kProduceModeResting:
      EnterResting(produce);
      abilities = {1, 1, 0};
      break;
    case kProduceModeFalling:
      abilities = EnterFalling(produce);
      break;
    case kProduceModeLanding: {
      const float step = produce->_timer.secs;
      const float speed = avatar_support::PinataAvatarOf(produce)->velocity.y;
      if (std::fabs(speed) < std::fabs(step * kFallGravity)) {
        support::supportPinataAvatarPosRePosOnDiggSurfByVolume(produce, nullptr, nullptr);
        entityAvatarPinataProduceSetMode(produce, kProduceModeResting);
      } else {
        entityAvatarPinataProduceSetMode(produce, kProduceModeFalling);
      }
      avatar::avatarCalloutExec(&produce->_callout, kCalloutLanded, nullptr, nullptr, produce, produce);
      return;
    }
    case kProduceModeBeingEaten: {
      scene::scenePinataFoodSource_s* source = part->foodSource;
      part->eatData.variable = nullptr;
      part->eatData.timer = 0.0f;
      part->eatData.health = 1.0f;
      support::supportPinataAvatarEat_meSetMode(produce, &part->eatData, source, 1);
      support::supportPinataAvatarSetupAvailability(produce, 0);
      break;
    }
    case kProduceModeBeingHarvested:
    case kProduceModeOwned:
      support::supportPinataAvatarSetupAvailability(produce, 0);
      break;
    case kProduceModeHeld: {
      scene::scenePinataFoodSource_s* source = part->foodSource;
      if (source != nullptr && !IsClient()) {
        ReleaseFoodSource(source);
      }
      break;
    }
    case kProduceModeSquashed:
      if (support::supportPinataAvatarSquashUpdateSquashEffect(produce, &part->squashEffect) != 0) {
        entityAvatarPinataProduce_meUnSquash(produce);
        abilities = {1, 1, 0};
      } else {
        produce->_deflect.surfaceMask = 0;
      }
      break;
    case kProduceModeTaken:
      ReleaseFoodSource(part->foodSource);
      abilities = {0, 0, 1};
      break;
    case kProduceModeAttached:
      ReleaseFoodSource(part->foodSource);
      break;
    default:
      break;
  }
  entityAvatarPinataProduce_meSetProduceAbilities(produce, abilities.on, abilities.eatable, abilities.extra);
}
DETIP_NATIVE(sub_82353870, entityAvatarPinataProduceSetMode);

// entityAvatarPinataProduce_meHandleSetOwnerMsg(produce, msg): an owner of kind 1, 11, 12 or 15 takes the produce (mode
// 9 inlined: the old mode left, unavailable, abilities off); with no owner (kind 0) a produce whose juice has owner 12
// or 15 rests. (The original returns its last call's result or the produce; no caller reads it.)
void entityAvatarPinataProduce_meHandleSetOwnerMsg(avatarInst_s* produce, obj::objMsg_s* msg) {
  entityAvatarPinataProduceInst_s* part = ProduceOf(produce);
  switch (reinterpret_cast<const WordMsg*>(msg)->value) {
    case 0: {
      const int32_t floor = JuiceOf(produce)->owner;
      if (floor == 12 || floor == 15) {
        entityAvatarPinataProduceSetMode(produce, kProduceModeResting);
      }
      return;
    }
    case 1:
    case 11:
    case 12:
    case 15:
      LeaveMode(produce, part->mode);
      part->mode = kProduceModeOwned;
      support::supportPinataAvatarSetupAvailability(produce, 0);
      entityAvatarPinataProduce_meSetProduceAbilities(produce, 0, 0, 0);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82353E48, entityAvatarPinataProduce_meHandleSetOwnerMsg);

// entityAvatarPinataProduce_meInstMessage(produce, msg): while it is eaten (5) or harvested (6) their own handlers see
// every message first. Then: 19 squashes it (when its stats squash), 44 puts it in a scene, 124 takes a session
// member's mode, 160 and 316 end the squash, 163 and 173 set its colour texture, 260 sets its owner, 262 has it eaten,
// 269 asks its food source, 276 and 279 pick it up and drop it (not a decoy), 286 sets whether it sells, 317 and 679
// take it, 319 and 320 put it back in its previous mode, 336 repositions it (unless held), 344 harvests it, 355 settles
// it, 365 hides or shows it, 370 rests it and 487 says it is produce. Most end in the pinata avatar's handler, whose
// answer is returned; for those the original ends itself it returns its last call's leftover r3, which no sender reads:
// the native answers the scene insert's answer or 0.
uint32_t entityAvatarPinataProduce_meInstMessage(avatarInst_s* produce, obj::objMsg_s* msg) {
  entityAvatarPinataProduceInst_s* part = ProduceOf(produce);
  const int32_t mode = part->mode;
  if (mode == kProduceModeBeingEaten) {
    support::supportPinataAvatarEatMessageHandler(produce, &part->eatData, part->foodSource, msg);
    return pinataavatar::_pinataavatarMessageHandler(produce, msg);
  }
  if (mode == kProduceModeBeingHarvested) {
    support::supportPinataAvatarHarvestMessageHandler(produce, &part->harvestData, msg);
    return pinataavatar::_pinataavatarMessageHandler(produce, msg);
  }
  switch (msg->id) {
    case kMsgSquash:
      if (ProduceStats(produce)->canBeSquashed != 0) {
        HandleSquash(produce, reinterpret_cast<AvatarMsg*>(msg), mode);
      }
      break;
    case kMsgSceneInsert:
      return entityAvatarPinataProduce_meHandleSceneInsertMsg(produce, msg);
    case kMsgLive:
      if (reinterpret_cast<const LiveMsg*>(msg)->id != kLiveMode) {
        break;
      }
      HandleLiveMode(produce, reinterpret_cast<const LiveMsg*>(msg));
      return 0;
    case kMsgUnsquash:
    case kMsgUnsquashToo:
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() == part->squashEffect.squashingAvatar.get()) {
        support::supportPinataAvatarSquash_meSetMode(produce, &part->squashEffect, 4);
      }
      break;
    case kMsgColour:
    case kMsgColourToo:
      entityAvatarPinataProduceSetColourTexture(produce);
      break;
    case kMsgSetOwner:
      entityAvatarPinataProduce_meHandleSetOwnerMsg(produce, msg);
      break;
    case kMsgEat:
      entityAvatarPinataProduceSetMode(produce, kProduceModeBeingEaten);
      break;
    case kMsgGetFoodSource:
      reinterpret_cast<FoodSourceMsg*>(msg)->source = part->foodSource;
      break;
    case kMsgPickedUp:
      if (support::supportPinataObjIsDecoy(produce) == 0) {
        entityAvatarPinataProduceSetMode(produce, kProduceModeHeld);
      }
      break;
    case kMsgDropped:
      if (support::supportPinataObjIsDecoy(produce) == 0) {
        part->shouldNotifyAnimalsOnRest = 1;
        entityAvatarPinataProduceSetMode(produce, kProduceModeFalling);
      }
      break;
    case kMsgSellable: {
      if (part->foodSource.get() == nullptr) {
        break;
      }
      const uint32_t sellable = reinterpret_cast<const WordMsg*>(msg)->value != 0 ? 0u : 1u;
      support::supportPinataMsg_Send_AbilityModify(produce, 9, sellable);
      support::supportPinataMsg_Send_AbilityModify(produce, 122, sellable);
      pinataavatar::pinataavatarNetSyncSendModifySellabilityBasedOnFoodSource(produce, sellable);
      break;
    }
    case kMsgAttach:
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() != produce) {
        break;
      }
      EnterDetachedMode(produce, mode, kProduceModeAttached, 0);
      break;
    case kMsgDetach:
    case kMsgDetachToo:
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() == produce) {
        entityAvatarPinataProduceSetMode(produce, part->prevMode);
      }
      break;
    case kMsgReposition:
      if (mode == kProduceModeHeld) {
        return 0;
      }
      support::supportPinataAvatarPosRePosOnDiggSurfByVolume(produce, nullptr, nullptr);
      return 0;
    case kMsgHarvest: {
      const auto* harvest = reinterpret_cast<const HarvestMsg*>(msg);
      support::supportPinataAvatarHarvestInit(produce, harvest->harvester, &part->harvestData, harvest->kind);
      entityAvatarPinataProduceSetMode(produce, kProduceModeBeingHarvested);
      break;
    }
    case kMsgSettle:
      if (mode == kProduceModeSquashed) {
        entityAvatarPinataProduce_meUnSquash(produce);
      } else if (mode == kProduceModeFalling) {
        entityAvatarPinataProduceSetMode(produce, kProduceModeResting);
      }
      support::supportPinataAvatarPosRePosOnDiggSurfByVolume(produce, nullptr, nullptr);
      return 0;
    case kMsgHide:
      HandleHide(produce, reinterpret_cast<const WordMsg*>(msg));
      break;
    case kMsgRest:
      entityAvatarPinataProduceSetMode(produce, kProduceModeResting);
      break;
    case kMsgIsProduce:
      reinterpret_cast<WordMsg*>(msg)->value = 1;
      break;
    case kMsgTake:
      if (reinterpret_cast<const WordMsg*>(msg)->value == 0) {
        entityAvatarPinataProduceSetMode(produce, part->prevMode);
        break;
      }
      EnterDetachedMode(produce, mode, kProduceModeTaken, 1);
      break;
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(produce, msg);
}
DETIP_NATIVE(sub_82352B18, entityAvatarPinataProduce_meInstMessage);

// entityAvatarPinataProduceInst_Serialise(stream, produce): foodSource, mode, prevMode, wantedMode, damping,
// shouldNotifyAnimalsOnRest, squashEffect, eatData, harvestData.
int32_t entityAvatarPinataProduceInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* produce) {
  using namespace serialise;
  constexpr uint32_t kNodeSquashEffect = 0xFFFFB400u;  // -19456 as the original passes it
  constexpr uint32_t kNodeEatData = 0xFFFFB3F9u;       // -19463
  constexpr uint32_t kNodeHarvest = 0xFFFFB3FCu;       // -19460
  entityAvatarPinataProduceInst_s* part = ProduceOf(produce);
  scene::scenePinataFoodSourceWorkspace_s* sources = FoodSources(produce->scene);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataProduceInst_s>());
  food_serialise::SerialiseFoodSource(stream, &part->foodSource, sources, "foodSource");
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  RWIntLeaveSuccess(stream, &part->prevMode, "prevMode");
  RWIntLeaveSuccess(stream, &part->wantedMode, "wantedMode");
  RWFloat(stream, &part->damping, "damping");
  RWBool(stream, &part->shouldNotifyAnimalsOnRest, "shouldNotifyAnimalsOnRest");
  RWStructure(stream, &part->squashEffect, "squashEffect", kNodeSquashEffect, 1, support::supportPinataAvatarSquashScaleEffect_Serialise);
  RWStructure(stream, &part->eatData, "eatData", kNodeEatData, 1, support::supportPinataAvatarEatData_Serialise);
  RWStructure(stream, &part->harvestData, "harvestData", kNodeHarvest, 1, support::supportPinataAvatarHarvest_Serialise);
  return 1;
}
DETIP_NATIVE(sub_823542A8, entityAvatarPinataProduceInst_Serialise);

// The food source a net sync create makes for the produce in the scene's garden (kind 5; native only, inlined in the
// original).
void entityAvatarPinataProduceInsertFoodSource(avatarInst_s* produce, app::appScene_s* scene) {
  ProduceOf(produce)->foodSource = scene::scenePinataFoodSourceInsert(FoodSources(scene), produce, produce, nullptr, kFoodSourceKind, 1);
}

// The produce's class getter put on the native object factory, and its _Serialise on its node type (native only).
void entityAvatarPinataProduceInstall() {
  obj::objDefSetClassFuncGet(kDefIdProduce, entityAvatarPinataProduceClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(10000 + kDefIdProduce), serialise::SerialiseFuncOf<avatarInst_s, entityAvatarPinataProduceInst_Serialise>);
}

}  // namespace detip::native::entity
