// entity_avatar_pinata_prop_class, native: the garden prop's class: its sizes and function table, its construction
// and destruction, its save, and the accessors other modules' pending headers declare on its fields.

#include <bit>
#include <cstdint>
#include <cstring>
#include <limits>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags_save.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace prop;

namespace {

constexpr int32_t kDefIdProp = 32;  // objDefId_e of the class

constexpr int32_t kTagJumpAbility = 807;  // the one prop that has ability 10
constexpr uint32_t kAbilityJump = 10;
constexpr uint32_t kAbilityPickUp = 122;  // every prop but the scarer
constexpr int32_t kWantedModeIdle = 9;
constexpr int32_t kWantedModeTurningOn = 10;
constexpr const char* kWishingWellAid = "wishingWellCoinTable";  // 0x8212E1EC
constexpr uint32_t kBundleAllocBlocks = 3;
constexpr uint32_t kStackAllocBlocks = 1;
constexpr uint32_t kNameTextSize = 128;  // the stats aid text a bonus item's tag gives (the original's frame)

constexpr uint32_t kNodeVec = 1014;     // mlVec
constexpr uint32_t kNodeStruct = 19;    // the prop's own groups of fields

// A function the move slot (+0xC0) and the class table share with the pinata avatar's types.
using MoveFunc = uint32_t (*)(avatarInst_s* avatar, const ml::mlVec* pos, ml::mlVec* outPos, const ml::mlRot_s* rot, ml::mlRot_s* outRot, uint32_t keep);

// The calling thread's random seed stepped once, and its draw in [1, 2).
float RandomDraw() {
  uint32_t* seed = ml::mlRndGetGlobalPtr();
  const uint32_t next = *seed * 1664525u + 1013904223u;
  *seed = next;
  return std::bit_cast<float>((next & 0x7FFFFFu) | 0x3F800000u);
}

// A group of the prop's fields saved as a structure of its own (the sub structure macro: a failed begin fails it, the
// end is not checked).
template <typename T, typename Body>
void SerialiseGroup(serialise::serialiseStream_s* stream, T* group, const char* name, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, group, name, kNodeStruct, 0u) != 0) {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(T)));
    body();
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialise::serialiseStreamRW_Failed(stream, group, static_cast<uint32_t>(sizeof(T)));
}

// A handle a read sets to -1 (made again after the load); any other stream keeps it.
void NoHandleOnRead(const serialise::serialiseStream_s* stream, int32_t* handle) {
  *handle = stream->streamType == serialise::kStreamRead ? kNoFx : *handle;
}

// A bool whose write the original inlined (serialiseTreeCreateNode and the data memory): a read keeps the reader's
// result as the stream's success, a write the node made after the current one, and succeeds.
void BoolCreateNode(serialise::serialiseStream_s* stream, uint32_t* field, const char* name) {
  const uint32_t type = stream->streamType;
  if (type == serialise::kStreamRead) {
    stream->success = static_cast<uint32_t>(serialise::serialiseStreamReadBoolX(stream, field, name));
    return;
  }
  if (type != serialise::kStreamWrite) {
    return;
  }
  serialise::serialiseStreamWriteBoolX(stream, *field, name);
  stream->success = 1;
}

// A wishing well's bonus item: its tag, and on a read its load unit made again (in use, no package, no bundle, no net
// sync player) and its bundles loaded from the tag's stats aid.
void SerialiseBonusItem(serialise::serialiseStream_s* stream, support::supportPinataWishingWellItem_s* item) {
  serialise::RWTagLeaveSuccess(stream, &item->tag, "tag");
  if (serialise::serialiseStreamRW_IsReadStream(stream) == 0) {
    return;
  }
  asset::assetDbPackageManagerLoadUnit_s* unit = &item->unit;
  gl::glMemClear1(unit, 0, static_cast<uint32_t>(sizeof(*item) - offsetof(support::supportPinataWishingWellItem_s, unit)));
  unit->finishedLoading = 1;
  unit->loadingBundleId = -1;
  unit->packageInfoIndex = -1;
  unit->requiredPackageId = -1;
  unit->netSyncPlayer = asset::kNoNetSyncPlayer;
  char name[kNameTextSize];
  uint8_t aid[avatar::kAidSize];
  stats::statsCommonGetStatsAidFromTag(item->tag, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerLoadBundlesX(aid, unit, 0u, 1);
}

void Tick(avatarInst_s* prop) {
  entityAvatarPinataProp_meInstTick(prop);
}

}  // namespace

// entityAvatarPinataProp_meGetSize(sizeInfo): a prop's instance and parameter sizes (3968 and 960 bytes on the guest).
void entityAvatarPinataProp_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataPropInst_s>();
  sizeInfo->parameters = avatar_support::EntityParamsSize<entityAvatarPinataPropParams_s>();
}
DETIP_NATIVE(sub_82356B80, entityAvatarPinataProp_meGetSize);

// entityAvatarPinataPropClassFuncGet(): the prop's function table, the pinata avatar's with the prop's own functions
// over it, filled on the first call (the init is inlined): its size, construction, destruction and messages, its move
// (the slot at +0xC0), tick and draw, and its live create net sync set (its params size the sweets').
obj::objFunc_s* entityAvatarPinataPropClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataPropInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarFunc_s* funcs = table.funcs;
    pinataavatar::pinataavatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataProp_meGetSize;
    objFuncs.constructor = avatar_support::ConstructSlot<entityAvatarPinataProp_meInstConstruct>;
    objFuncs.destructor = avatar_support::DestructSlot<entityAvatarPinataProp_meInstDestruct>;
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataProp_meInstMessage>;
    // The slot at +0xC0 holds the move call; the shared pinataavatarFunc_s still types it as a void call of the avatar.
    const MoveFunc move = entityAvatarPinataProp_meGetMovePosRot;
    funcs->extra = reinterpret_cast<pinataavatar::pinataavatarExtraFunc>(reinterpret_cast<void (*)()>(move));
    funcs->avatar.tickX = Tick;
    funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
    avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], _entityAvatarPinataPropNetSyncPackCreate, _entityAvatarPinataPropNetSyncUnpackCreate, _entityAvatarPinataPropNetSyncGetCreateSize, _entityAvatarPinataSweetNetSyncGetCreateParamsSize, _entityAvatarPinataPropNetSyncCreateExecute);
  });
}
DETIP_NATIVE(sub_82356B98, entityAvatarPinataPropClassFuncGet);

// entityAvatarPinataProp_meInstConstruct(prop, params, loading): the prop's impact callbacks and abilities (10 for tag
// 807, 122 for all but the scarer); a new prop has no base or fx, its ward from its stats, an empty stack, mode 0 and
// wanted mode 9 (10 and its particles on for a prop that turns on, other than the disco lamp and the gramophone) and
// its button. A vibrating prop picks its directions at random and copies its two splines from the params, the disco
// lamp makes its sweep, the wishing well opens its coin table and (when new) makes its bonus list. A prop made while
// there is a player is given the player's label. The original reads the stats from guest address 0 on when there are
// none, and writes the ward to guest address 44 without a juice. Returns 1.
uint32_t entityAvatarPinataProp_meInstConstruct(avatarInst_s* prop, const obj::objParams_s* params, int32_t loading) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  const StatsProp* stats = PropStats(prop);
  const int32_t tag = prop->_pinata.tag;
  part->discoControl = nullptr;
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(prop);
  if (juice != nullptr) {
    juice->onImpact = entityAvatarPinataProp_meOnImpact;
    pinatajuice::pinatajuiceSetOnImpactHard(juice, entityAvatarPinataProp_meOnImpact);
  }
  support::supportPinataMsg_Send_AbilityModify(prop, kAbilityJump, tag == kTagJumpAbility ? 1u : 0u);
  support::supportPinataMsg_Send_AbilityModify(prop, kAbilityPickUp, tag == kPropTagScarer ? 0u : 1u);
  if (loading == 0) {
    part->baseAvatar = nullptr;
    part->fx.prop = kNoFx;
    part->fx.locator = kNoFx;
    part->fx.locator2 = kNoFx;
    part->health = stats->_whenOn.canWard != 0 ? 1.0f : 0.0f;
    JuiceOf(prop)->health = part->health;
    part->pickupHeight = 0.0f;
    part->baseAvatarChanged = 0;
    part->timer = 0.0f;
    part->areGlobalEffectsActive = 0;
    ds::dsList2ConstructX(&part->avatarStack, static_cast<int32_t>(sizeof(Ptr<avatarInst_s>)), static_cast<int32_t>(kStackAllocBlocks), 0);
    part->mode = 0;
    part->wantedMode = kWantedModeIdle;
    part->particlesOn = 0;
    if (stats->canSwitchOnOff != 0 && tag != kPropTagDiscoLamp && tag != kPropTagGramophone) {
      part->wantedMode = kWantedModeTurningOn;
      part->particlesOn = 1;
    }
    entityAvatarPinataProp_meSetTurnOnOffButton(prop, part->particlesOn == 0 ? 1u : 0u);
  }
  if (tag == kPropTagVibrating) {
    entityAvatarPinataPropPerimeterStone_s& stone = part->perimeterStone;
    for (int32_t* direction : {&stone.vibrateX, &stone.vibrateZ}) {
      const float unit = RandomDraw() - 1.0f;
      *direction = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(unit + 1.0f));
    }
    stone.vibration = static_cast<float*>(gl::glMemAlloc(kPropSplineSize));
    stone.moveSpline = static_cast<float*>(gl::glMemAlloc(kPropSplineSize));
    const entityAvatarPinataPropParams_s* own = PropParamsOf(params);
    std::memcpy(stone.vibration.get(), own->vibration, kPropSplineSize);
    stone.moveRise = own->moveRise;
    std::memcpy(stone.moveSpline.get(), own->moveSpline, kPropSplineSize);
    stone.riseStep = stats->perimeterStone.risingVelocity;
  } else if (tag == kPropTagDiscoLamp) {
    auto* disco = static_cast<entityAvatarPinataPropDisco_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(entityAvatarPinataPropDisco_s))));
    part->discoControl = disco;
    gl::glMemClear1(disco, 0, static_cast<uint32_t>(sizeof(entityAvatarPinataPropDisco_s)));
  } else if (tag == kPropTagWishingWell) {
    uint8_t aid[avatar::kAidSize];
    game::gameAssetRefGetAid(kWishingWellAid, aid);
    part->wishingWell.params = static_cast<support::supportPinataWishingWellParams_s*>(asset::assetManOpen_821D1CD0(aid));
    if (loading == 0) {
      ds::dsList2ConstructX(&part->wishingWell.bonusItems, static_cast<int32_t>(sizeof(support::supportPinataWishingWellItem_s)), static_cast<int32_t>(kBundleAllocBlocks), 0);
      part->wishingWell.playedCoinReactionSfx = 0;
      part->wishingWell.randomSpeechTimer = std::numeric_limits<float>::quiet_NaN();  // 0x7FC00000
      part->wishingWell.coinInput = 0;
      part->wishingWell.sampleBonusItemTag = 0;
    }
  }
  if (player::playerInstGetCurrentPlayer() != nullptr) {
    support::supportPinataLabelApplyPlayersLabel(prop);
  }
  part->order = 0;
  return 1;
}
DETIP_NATIVE(sub_823577C0, entityAvatarPinataProp_meInstConstruct);

// entityAvatarPinataProp_meInstDestruct(prop): what its class holds let go: a vibrating prop's splines, the disco
// lamp's sweep, the avatars standing on it; a scarer with no owner lowers the ruffians' scarer count; the wishing well
// closes its coin table and, once used (mode 14), frees the bundles of its bonus items. Then its lights texture let go.
void entityAvatarPinataProp_meInstDestruct(avatarInst_s* prop) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  const int32_t tag = prop->_pinata.tag;
  if (tag == kPropTagVibrating) {
    gl::glMemFree(part->perimeterStone.vibration);
    gl::glMemFree(part->perimeterStone.moveSpline);
  }
  if (part->discoControl != nullptr) {
    gl::glMemFree(part->discoControl);
  }
  ds::dsList2Destruct(&part->avatarStack);
  if (tag == kPropTagScarer) {
    if (support::supportPinataMsg_Send_GetOwner(prop) == 0) {
      scenecontrol::entitySceneControlPinataRuffiansDecrementScarerPropCount();
    }
  } else if (tag == kPropTagWishingWell) {
    entityAvatarPinataPropWishingWell_s& well = part->wishingWell;
    asset::assetManCloseUnitX(asset::meFindUnitByData(well.params));
    const int32_t mode = part->mode;
    well.params = nullptr;
    if (mode == kPropModeWishingWellUsed) {
      ds::dsList2_s& items = well.bonusItems;
      auto* end = reinterpret_cast<support::supportPinataWishingWellItem_s*>(items.top.get());
      for (auto* item = reinterpret_cast<support::supportPinataWishingWellItem_s*>(items.base.get()); item < end; ++item) {
        asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&item->unit);
      }
      items.top = items.base;
      items.listSize = 0;
      well.coinOutput = 0;
    }
    ds::dsList2Destruct(&well.bonusItems);
  }
  asset::assetManClose(reinterpret_cast<entityAvatarPinataProp_s*>(prop));
}
DETIP_NATIVE(sub_82357B30, entityAvatarPinataProp_meInstDestruct);

// entityAvatarPinataPropInst_Serialise(stream, prop): the prop's mode and wanted mode, axis, callout, base, health, the
// avatars stacked on it, its pickup height and flags, the timer; its fx handles (-1 after a read), the vibration's
// start and direction, the wishing well's coins, timers and bonus items (made again on a read), the fx retry wait (0
// after a read) and whether its particles are on; the disco lamp adds its sweep. Returns 1.
int32_t entityAvatarPinataPropInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* prop) {
  using namespace serialise;
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataPropInst_s>());
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  RWIntLeaveSuccess(stream, &part->wantedMode, "wantedMode");
  RWInt(stream, &part->axis, "axis");
  RWInt(stream, &part->avatarCalloutId, "avatarCalloutId");
  RWPointer(stream, &part->baseAvatar, "baseAvatar");
  RWFloat(stream, &part->health, "health");
  for (uint8_t* item = ds::dsList2SerialiseInitX(stream, &part->avatarStack, static_cast<int32_t>(sizeof(Ptr<avatarInst_s>)), "avatarStack"); item != nullptr; item = ds::dsList2SerialiseLoopX(stream, &part->avatarStack, item)) {
    RWPointer(stream, reinterpret_cast<Ptr<avatarInst_s>*>(item), "listItem");
  }
  RWFloat(stream, &part->pickupHeight, "pickupHeight");
  RWBool(stream, &part->baseAvatarChanged, "baseAvatarChanged");
  RWBool(stream, &part->areGlobalEffectsActive, "areGlobalEffectsActive");
  RWFloat(stream, &part->timer, "timer");
  SerialiseGroup(stream, &part->fx, "fx", [&] {
    NoHandleOnRead(stream, &part->fx.prop);
    NoHandleOnRead(stream, &part->fx.locator);
    NoHandleOnRead(stream, &part->fx.locator2);
  });
  entityAvatarPinataPropPerimeterStone_s& stone = part->perimeterStone;
  SerialiseGroup(stream, &stone, "perimeterStone", [&] {
    RWStructure(stream, &stone.initialWp, "initialWp", kNodeVec, 1u, ml::mlVec_Serialise);
    RWStructure(stream, &stone.dir, "dir", kNodeVec, 1u, ml::mlVec_Serialise);
  });
  entityAvatarPinataPropWishingWell_s& well = part->wishingWell;
  SerialiseGroup(stream, &well, "wishingWell", [&] {
    RWInt(stream, &well.coinInput, "coinInput");
    RWInt(stream, &well.coinOutput, "coinOutput");
    RWFloat(stream, &well.waitTimer, "waitTimer");
    RWFloat(stream, &well.randomSpeechTimer, "randomSpeechTimer");
    RWBool(stream, &well.playedCoinReactionSfx, "playedCoinReactionSfx");
    RWTagLeaveSuccess(stream, &well.sampleBonusItemTag, "sampleBonusItemTag");
    if (prop->_pinata.tag == kPropTagWishingWell) {
      for (uint8_t* item = ds::dsList2SerialiseInitX(stream, &well.bonusItems, static_cast<int32_t>(sizeof(support::supportPinataWishingWellItem_s)), "bonusItems"); item != nullptr; item = ds::dsList2SerialiseLoopX(stream, &well.bonusItems, item)) {
        SerialiseBonusItem(stream, reinterpret_cast<support::supportPinataWishingWellItem_s*>(item));
      }
    }
  });
  part->fxRetryWait = stream->streamType == kStreamRead ? 0 : part->fxRetryWait;
  BoolCreateNode(stream, &part->particlesOn, "particlesOn");
  if (prop->_pinata.tag != kPropTagDiscoLamp) {
    return 1;
  }
  SerialiseGroup(stream, &part->discoControl, "discoControl", [&] {
    entityAvatarPinataPropDisco_s* disco = part->discoControl;
    RWInt(stream, &disco->scanLine, "scanLine");
    RWBool(stream, &disco->inXDirection, "inXDirection");
    RWBool(stream, &disco->reversed, "reversed");
    RWFloat(stream, &disco->timer, "timer");
    RWBool(stream, &disco->on, "on");
  });
  return 1;
}
DETIP_NATIVE(sub_8235AE58, entityAvatarPinataPropInst_Serialise);

// The prop's class getter put on the native object factory (native only: the guest's class table has it from the
// start). Runs once before the first prop is made.
void entityAvatarPinataPropInstall() {
  obj::objDefSetClassFuncGet(kDefIdProp, entityAvatarPinataPropClassFuncGet);
}

// The prop's fields the asset module's lights texture code reads (native only: asset_pending.h declares them on
// entityAvatarPinataProp_s, the prop as a whole): its pinata tag, its drawn model, its lights override and texture.
uint32_t entityAvatarPinataPropGetTag(const entityAvatarPinataProp_s* prop) {
  return static_cast<uint32_t>(reinterpret_cast<const avatarInst_s*>(prop)->_pinata.tag);
}

gl::glModel_s* entityAvatarPinataPropGetModel(entityAvatarPinataProp_s* prop) {
  return reinterpret_cast<gl::glModel_s*>(reinterpret_cast<avatarInst_s*>(prop)->_model.draw.get());
}

Ptr<gl::glModelTexOverride_s>* entityAvatarPinataPropGetLightsOverride(entityAvatarPinataProp_s* prop) {
  return &PropOf(reinterpret_cast<avatarInst_s*>(prop))->lightsOverride;
}

Ptr<void>* entityAvatarPinataPropGetLightsTexture(entityAvatarPinataProp_s* prop) {
  return &PropOf(reinterpret_cast<avatarInst_s*>(prop))->lightsTexture;
}

// The wishing well's fields the support module's bonus code reads (native only: support_pinata_sweet_pending.h
// declares them): its params asset, the money its bonus gives and the items it chose.
support::supportPinataWishingWellParams_s* entityAvatarPinataWishingWellGetParams(avatarInst_s* well) {
  return PropOf(well)->wishingWell.params;
}

uint32_t* entityAvatarPinataWishingWellGetMoney(avatarInst_s* well) {
  return reinterpret_cast<uint32_t*>(&PropOf(well)->wishingWell.coinOutput);
}

ds::dsList2_s* entityAvatarPinataWishingWellGetItems(avatarInst_s* well) {
  return &PropOf(well)->wishingWell.bonusItems;
}

}  // namespace detip::native::entity
