// entity_body_pinata, native: the pinata body class: an actor body with the pinata's happy meter, sweet n sour meter,
// turning circle, movement speeds, land target and the targets it registers in the garden.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_strategy_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/db/db_types.h"
#include "game/ds/ds_handle.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_body/entity_body_pinata.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animevent.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_blink.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_deflect.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_eyes.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_halo.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_mood.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_path.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_path/entity_body_pinata_path_netsync.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_surfacemonitor.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_sweetnsourmeter.h"
#include "game/entity/entity_body/entity_body_pinata_support.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/support/support_pinata_sweet.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_types.h"
#include "game/tags/tags.h"
#include "game/tags/tags_dormant.h"
#include "game/turningcircle/turningcircle.h"

namespace detip::native::entity {

using namespace bodypinata;

// supportPinataTagIsPest, as the pinata body inlines it: an unclassified tag whose shortest name has "pest" in it.
bool bodypinata::IsPestTag(int32_t tag) {
  return support::supportPinataTagClassify(tag) == 0 && tags::IsSour(tag);
}

namespace {

constexpr float kMaxSizeTicks = 9.0f;                                    // 82161580
constexpr float kHitHeightScale = std::bit_cast<float>(0x3ED9999Au);     // 0.425 (82161440)
constexpr float kWaterLevel = std::bit_cast<float>(0xC03CCCCDu);         // -2.95 (821611F0)
constexpr float kTerminalSizeScale = std::bit_cast<float>(0x3BCCCCCDu);  // 0.00625 (82161D68)
constexpr float kTerminalSizeBase = std::bit_cast<float>(0x3DCCCCCDu);   // 0.1 (8215C720)
constexpr float kTerminalScale = -1000.0f;
constexpr float kNoTurningCircleRadius = 10.0f;
constexpr float kNoTurningCircleSmallest = 20.0f;
constexpr float kSurfaceTime = 10.0f;                                    // 8210A9F4

// The body flags the pinata body reads (the flag's number from +0x410).
constexpr uint32_t kFlagSoundOff = 11;            // +0x41B: the avatar's sounds are silenced
constexpr uint32_t kFlagInWater = 8;              // +0x418
constexpr uint32_t kFlagAngry = 23;               // +0x427
constexpr uint32_t kFlagContactHit = 36;          // +0x434
constexpr uint32_t kFlagOnPath = 52;              // +0x444
constexpr uint32_t kFlagUnhappy = 93;             // +0x46D
constexpr uint32_t kFlagInRegion3 = 99;           // +0x473 to +0x475: in garden region 3, 2 and 1
constexpr uint32_t kFlagInRegion2 = 100;
constexpr uint32_t kFlagInRegion1 = 101;
constexpr uint32_t kFlagSlowest = 112;            // +0x480
constexpr uint32_t kFlagWorkingOvertime = 121;    // +0x489

// The bits of the actor body's flag bits (its _flag bit array) a trampling sets, and the ones that let it.
constexpr uint32_t kBitsTrampledByte = 1;
constexpr uint8_t kBitTrampled = 0x40;
constexpr uint32_t kBitsTrampledToo = 8;
constexpr uint8_t kBitTrampledToo = 0x01;
constexpr uint32_t kBitsTrampleA = 6;
constexpr uint8_t kBitTrampleA = 0x4;
constexpr uint32_t kBitsTrampleB = 7;
constexpr uint8_t kBitTrampleB = 0x8;

constexpr uint32_t kMovementTypeWalk = 1;
constexpr uint32_t kMovementTypeSwim = 2;
constexpr uint32_t kMovementTypeFly = 4;
constexpr int32_t kMovementStyleWalk = 2;
constexpr int32_t kMovementStyleRun = 3;
constexpr uint32_t kFlySpeeds = 3;  // the speed table statsActorMovementGetRuntimeSpeed picks for flying

constexpr uint32_t kMsgLabelChanged = 7;
constexpr uint32_t kMsgAnimEvent = 11;
constexpr uint32_t kMsgTouched = 20;
constexpr uint32_t kMsgToyTouched = 21;
constexpr uint32_t kMsgSizeChanged = 37;
constexpr uint32_t kMsgLabelUpdated = 37;  // sent to the actor after its label texture changes
constexpr uint32_t kMsgSceneInsert = 44;
constexpr uint32_t kMsgAvatarExchanged = 159;
constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint32_t kMsgSceneRemove = 167;
constexpr uint32_t kMsgScenePostLoaded = 174;
constexpr uint32_t kMsgResidentRegionChanged = 327;
constexpr uint32_t kMsgGardenRegion = 481;
constexpr uint32_t kMsgPestRegionChanged = 613;

constexpr int32_t kModeToy = 42;
constexpr int32_t kTagIgnoresDeflect = 402;
constexpr int32_t kRegionHome = 3;
constexpr uint32_t kRegions = 4;
constexpr uint8_t kAccessoryFlagAwayFromHome = 0x4;  // a target group's disable bit while the resident is away
constexpr int32_t kTrampleToys = 0x4;               // the strategy trample mask bit that lets a host play with a toy it touches
constexpr uint32_t kRuntimeHasWake = 0x200;          // the juice's runtime flag for a wake
constexpr uint32_t kSceneCounterSlot = 16;           // the pinata scene's counter of body turns (its flags[16])
constexpr uint8_t kSceneCounterLast = 127;

constexpr uint32_t kMixerStreams = 4;
constexpr int32_t kTargetGroupType = 2;
constexpr int32_t kTargetGroupAlloc = 1;
constexpr uint8_t kNoKey = 0xFF;  // a game id that names nobody

// The serialise node types of the body's members.
constexpr uint32_t kNodeBlink = 0xFFFF84DAu;
constexpr uint32_t kNodeDeflect = 0xFFFF84DBu;
constexpr uint32_t kNodeEffect = 0xFFFF84DCu;
constexpr uint32_t kNodeEyes = 0xFFFF84DDu;
constexpr uint32_t kNodeHalo = 0xFFFF84DEu;
constexpr uint32_t kNodeHappyMeter = 0xFFFF84E0u;
constexpr uint32_t kNodeSweetNSourMeter = 0xFFFF84E1u;
constexpr uint32_t kNodeMood = 0xFFFF84E2u;
constexpr uint32_t kNodePathMovement = 0xFFFF84E4u;
constexpr uint32_t kNodeSurfaceMonitor = 0xFFFF84E5u;
constexpr uint32_t kNodeAnimSpeeds = 0xFFFFB3F4u;  // statsActorMovementAnimSpeeds_s

// The pinata body's class table (0x83EDFE10) and whether entityBodyPinataClassFuncInit has filled it (the byte at
// 0x83EDFEDC). Made on first use, as every instance points at it.
struct ClassTable {
  entityBodyPinataFunc_s* funcs;
  bool ready;
};

ClassTable& PinataBodyFuncs() {
  static ClassTable table{New<entityBodyPinataFunc_s>(), false};
  return table;
}

// The body taken as trampled by `other`: its trampled bits set, the actor's deflect surfaces cleared, the trampler kept.
void MarkTrampled(entityBodyPinataInst_s* body, avatar::avatarInst_s* actor, avatar::avatarInst_s* other) {
  uint8_t* bits = body->pinataBody.actorBody._flag.bitArray.base;
  bits[kBitsTrampledByte] = static_cast<uint8_t>(bits[kBitsTrampledByte] | kBitTrampled);
  bits[kBitsTrampledToo] = static_cast<uint8_t>(bits[kBitsTrampledToo] | kBitTrampledToo);
  actor->_deflect.surfaceMask = 0;
  body->pinataBody.targetAvatar = other;
}

// An asset of a game asset label opened by its asset id.
const void* OpenLabelledAsset(const char* label) {
  uint8_t aid[obj::kAidSize] = {};
  game::gameAssetRefGetAid(label, aid);
  return asset::assetManOpen_821D1CD0(aid);
}

// The extent of a model (its unit 5), null without one.
const db::dbExtent_s* ModelBounds(const db::dbModel_s* model) {
  return model->runtime->unit5;
}

// The handle a handle field holds released through the scene's handle workspace, and the field cleared.
void ReleaseHandle(ds::dsHandleWorkspace_s* workspace, Ptr<ds::dsHandleUnit_s>* field) {
  ds::dsHandleUnit_s* handle = *field;
  ds::dsHandleCompare(workspace, &handle);
  *field = handle;
}

// The garden region message: the region kept, the body's in region flags, a deflect mode for a pinata in a garden
// region, a pest's region change sent to the scene's controllers and the ui, a resident's home region change sent to
// the scene, and its target group's disable bit 4 cleared on entering its home region (3) and set on leaving it.
void GardenRegionChanged(entityBodyPinataInst_s* body, avatar::avatarInst_s* actor, const entityMsgGardenRegion_s* msg) {
  body->currentRegion = msg->region;
  Flag(body, kFlagInRegion1) = 0;
  Flag(body, kFlagInRegion2) = 0;
  Flag(body, kFlagInRegion3) = 0;
  const int32_t region = msg->region;
  if (region == 1 || region == 2 || region == 3) {
    constexpr uint32_t kRegionFlags[] = {kFlagInRegion1, kFlagInRegion2, kFlagInRegion3};
    Flag(body, kRegionFlags[region - 1]) = 1;
  }
  if (support::supportPinataObjIsDecoy(actor) != 0) {
    return;
  }
  const int32_t entered = msg->region;
  if (entered > 0 && !(entered > 3) && TagOf(actor) != kTagIgnoresDeflect && body->pinataBody.actorBody._hit.deflection.mode != 1) {
    actor::actorBodyHitSetDeflectMode(&body->pinataBody.actorBody, 1u);
    entityBodyPinataDeflectSetPriorityFromLogicalSize(body);
  }
  if (support::supportPinataTagIsPest(TagOf(actor)) != 0) {
    app::appScene_s* scene = actor->scene;
    entityMsgPestRegionChanged_s pest{};
    pest.msg.id = kMsgPestRegionChanged;
    pest.from = msg->previousRegion;
    pest.actor = actor;
    pest.to = msg->region;
    for (ds::dsLinkedListNode_s* link = scene->control.sentinel.nextPtr; link != nullptr;) {
      auto* controller = reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(link) - offsetof(scene::sceneControlObjInst_s, listNode));
      link = link->nextPtr;
      SendMsg(&controller->objInstance, &pest.msg);
    }
    ui::uiSystemMessageHandler(&pest);
  }
  if (ModeOf(actor) == static_cast<int32_t>(kActorModeResident)) {
    int32_t home = -1;
    if (msg->region == kRegionHome) {
      home = 1;
    } else if (msg->previousRegion == kRegionHome) {
      home = 0;
    }
    if (home >= 0) {
      entityMsgResidentRegionChanged_s change{};
      change.msg.id = kMsgResidentRegionChanged;
      change.actor = actor;
      change.home = static_cast<uint32_t>(home);
      scene::sceneObjMsgSendToAllInScene(actor->scene, &change.msg);
    }
  }
  bool leftHome;
  if (msg->region == kRegionHome) {
    leftHome = false;
  } else if (msg->previousRegion == kRegionHome) {
    leftHome = true;
  } else {
    return;
  }
  ds::dsHandleUnit_s* handle = body->targetGroup;
  if (handle == nullptr) {
    return;
  }
  auto* group = static_cast<scene::scenePinataTargetGroupUnit_s*>(handle->object.get());
  if (group == nullptr) {
    return;
  }
  group->disableMask = leftHome ? static_cast<uint8_t>(group->disableMask | kAccessoryFlagAwayFromHome) : static_cast<uint8_t>(group->disableMask & ~kAccessoryFlagAwayFromHome);
}

// The obj slots of the class table, in the slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return entityBodyPinata_meInstConstruct(reinterpret_cast<entityBodyPinataInst_s*>(inst), reinterpret_cast<const entityBodyPinataParams_s*>(params));
}

void Destruct(obj::objInst_s* inst) {
  entityBodyPinata_meInstDestruct(reinterpret_cast<entityBodyPinataInst_s*>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return _entityBodyPinataMessageHandler(reinterpret_cast<entityBodyPinataInst_s*>(inst), msg);
}

// The patch up slot the pinata body leaves empty (nullsub_1 on the guest).
void NullPatchUp([[maybe_unused]] actor::actorBodyInst_s* body) {}

}  // namespace

// entityBodyPinata_meGetSize(sizeInfo): the sizes of a pinata body and of its parameters (2592 and 1016 bytes on the
// guest).
void entityBodyPinata_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityBodyPinataInst_s);
  sizeInfo->parameters = sizeof(entityBodyPinataParams_s);
}
DETIP_NATIVE(sub_8238ACE0, entityBodyPinata_meGetSize);

// entityBodyPinataClassFuncGet(): the pinata body's function table, filled by entityBodyPinataClassFuncInit on the first
// call.
obj::objFunc_s* entityBodyPinataClassFuncGet() {
  ClassTable& table = PinataBodyFuncs();
  if (!table.ready) {
    entityBodyPinataClassFuncInit(table.funcs);
    table.ready = true;
  }
  return &table.funcs->body.obj;
}
DETIP_NATIVE(sub_8238ACF8, entityBodyPinataClassFuncGet);

// entityBodyPinataClassFuncInit(funcs): the pinata body's table: pinataactorBodyClassFuncInit's, with its size,
// construction, messages, anim steps and occupancy, and an empty patch up step.
void entityBodyPinataClassFuncInit(entityBodyPinataFunc_s* funcs) {
  pinataactor::pinataactorBodyClassFuncInit(reinterpret_cast<pinataactor::pinataactorBodyFunc_s*>(funcs));
  funcs->body.obj.getSize = entityBodyPinata_meGetSize;
  funcs->body.obj.constructor = Construct;
  funcs->body.obj.destructor = Destruct;
  funcs->body.obj.message = Message;
  funcs->body.preAnimUpdate = _entityBodyPinataPreAnimUpdate;
  funcs->body.postAnimBuild = _entityBodyPinataPostAnimBuild;
  funcs->body.getOccupancyRadius = _entityBodyPinataGetOccupancyRadius;
  funcs->patchUpBody = NullPatchUp;
}
DETIP_NATIVE(sub_8238AD58, entityBodyPinataClassFuncInit);

// entityBodyPinata_meInstConstruct(body, params): the pinata body set up: its blink loop, halo, happy meter (its zone
// and wildcard assets and blend shape lists), a pest's sweet n sour meter, the path's state and lists, the three effect
// names from the parameters, the current and initial speed tables from its stats' movement, its turning circle asset,
// an anim mixer of 4 streams, the remote targets, the paving it covers from its size (1 to 9, set for some tags), and
// its turn of the scene's counter. Returns 1.
int32_t entityBodyPinata_meInstConstruct(entityBodyPinataInst_s* body, const entityBodyPinataParams_s* params) {
  avatar::avatarInst_s* actor = ActorOf(body);
  const stats::statsCommon_s* stats = JuiceStats(actor);
  const int32_t tag = TagOf(actor);
  body->urgency = 1.0f;
  body->_turningCircle.currentRadius = 100.0f;
  body->noFlyTimer = 0.0f;
  entityBodyPinataBlinkStartLoop(&body->_blink, 1u);
  body->_eyes.mood = 0;
  body->_eyes.nextMood = 0;
  entityBodyPinataHalo_s& halo = body->_halo;
  halo.timer = 0.0f;
  halo.actor = actor;
  halo.effectCount = 0;
  halo.sfxRunning = 0;
  halo.effects[0] = {};
  halo.effects[1].locator = nullptr;

  // The happy meter.
  entityBodyPinataHappyMeter_s& meter = body->_happyMeter;
  avatar::avatarInst_s* meterActor = ActorOf(body);
  const stats::statsCommon_s* meterStats = JuiceStats(meterActor);
  ds::dsList2ConstructX(&meter.events, sizeof(entityBodyPinataMeterEvent_s), 0, 0);
  meter.isCrying = 0;
  meter.modeTable = static_cast<const entityBodyPinataMeterModeTable_s*>(OpenLabelledAsset("happyMeterZone"));
  meter.wildcardParams = static_cast<const entityBodyPinataWildcardParams_s*>(OpenLabelledAsset("wildcardParams"));
  entityBodyPinataHappyMeter_meSetupBlendShapeLists(meterActor, &meter);
  const uint32_t wildcard = stats::statsCommonGetHappyMeterWildcardDefault(meterStats);
  meter.initialised = 1;
  meter.disabled = wildcard;

  // A pest's sweet n sour meter.
  if (IsPestTag(TagOf(actor))) {
    entityBodyPinataSweetNSourMeter_s& sweet = body->_sweetNSourMeter;
    ds::dsList2ConstructX(&sweet.events, sizeof(entityBodyPinataMeterEvent_s), 0, 0);
    sweet.zoneTable = static_cast<const entityBodyPinataMeterModeTable_s*>(OpenLabelledAsset("SweetNSourMeterZone"));
    sweet.disabled = 0;
    sweet.initialised = 1;
  }

  // The path: its nodes unset, its lists, its avoid state.
  entityBodyPinataPathMovement_s& movement = body->_pathMovement;
  movement.nextNodeIdx = -1;
  for (uint32_t i = 0; i < kPathPrevNodes; ++i) {
    movement.prevNodeIdx[i] = -1;
  }
  for (uint32_t i = 0; i < kPathAvoidNodes; ++i) {
    movement.avoidNodeIdx[i] = -1;
  }
  movement.avoidAvatar = nullptr;
  movement.avatarInFront = nullptr;
  movement.pathScale = 1.0f;
  constexpr int32_t kAvatarBlock = static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>));
  ds::dsList2ConstructX(&body->_deflect.anticipatedContacts, kAvatarBlock, 4, 0);
  ds::dsList2ConstructX(&body->_deflect.contacts, kAvatarBlock, 4, 0);
  ds::dsList2ConstructX(&body->pathList, sizeof(entityBodyPinataPath_s), 4, 0);
  // Cleared natively, where the guest leaves the block as the heap did: startingNodeIdx is never set and only the save
  // reads it (see entityBodyPinataPathPushHardcore).
  auto* waypoint = static_cast<entityBodyPinataPath_s*>(ds::dsList2InsertAndClear(&body->pathList));
  waypoint->currentNodeIdx = -1;
  waypoint->isOccupied = 0;
  waypoint->pathAvatar = nullptr;
  waypoint->perchIdx = -1;
  movement.wanted = {};
  body->personalTargetGroup = nullptr;
  body->targetGroup = nullptr;

  // The three effect names the parameters give (strncpy_s with 127 characters at most).
  for (uint32_t i = 0; i < kBodyEffectAids; ++i) {
    char* name = body->_effect.aid[i];
    std::memcpy(name, params->effectAid[i], kAidTextSize - 1);
    name[kAidTextSize - 1] = 0;
  }

  // The initial and current speed tables, both from the stats' movement (its anim speeds come first), then the turning
  // circle asset.
  const auto* actorStats = stats::StatsAs<stats::statsActorCommon_s>(JuiceStats(actor));
  const void* speeds = &actorStats->movement.db.animSpeeds;
  for (stats::statsActorMovementAnimSpeeds_s* target : {&body->initialSpeeds, &body->currentSpeeds}) {
    if (static_cast<const void*>(target) != speeds) {
      std::memcpy(target, speeds, sizeof(stats::statsActorMovementAnimSpeeds_s));
    }
  }
  {
    uint8_t aid[obj::kAidSize];
    std::memcpy(aid, stats::statsCommonGetTurningCircleAid(stats), obj::kAidSize);
    body->_turningCircle.circles = static_cast<turningcircle::turningCircleInst_s*>(asset::assetManOpen_821D1CD0(aid));
  }
  avatar::avatarAnimAllocMixer(actor, kMixerStreams);

  // The remote targets: none chosen.
  for (obj::gameIdComplete_s* id : {&body->remoteTargets.drinkTarget, &body->remoteTargets.eatTarget, &body->remoteTargets.remoteTarget}) {
    id->key = kNoKey;
    id->id = 0;
    id->unknown_03 = 0;
    id->save = 0;
  }

  // The paving slabs the pinata covers from its size, kept between 1 and 9 (a NaN passes through).
  const float size = body->pinataBody.actorBody.radius * ActorOf(body)->scale.z;
  float covered = 1.0f;
  if (size > kMaxSizeTicks || !(size < 1.0f)) {
    covered = std::min(size, kMaxSizeTicks);
  }
  body->pavingCount = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(covered)));
  for (uint32_t i = 0; i < kBodyPavingSlabs; ++i) {
    body->pavingSlabs[i] = nullptr;
  }
  if (tag == 38 || tag == 29) {
    body->pavingCount = 9;
  } else if (tag == 26) {
    body->pavingCount = 8;
  }

  // This pinata's turn of the scene's counter (1 to 127, wrapping to 1).
  uint8_t& counter = params->pinataBody.actorBody.params.scene->game->flags[kSceneCounterSlot];
  if (body->randomSlot == 0) {
    body->randomSlot = counter;
    const uint8_t next = static_cast<uint8_t>(counter + 1);
    counter = next;
    if (next > kSceneCounterLast) {
      counter = 1;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8238ADE8, entityBodyPinata_meInstConstruct);

// _entityBodyPinataMessageHandler(body, msg): the pinata body's messages, each passed on to the pinata actor body's
// handler after: a new label texture (and the actor told), anim events, being touched or trampled (by an avatar, or a
// toy that can be played with), its size changed (the body's width and hit sphere from the model), scene insert and
// remove, path avatars exchanged or removed, and the garden region it entered.
uint32_t _entityBodyPinataMessageHandler(entityBodyPinataInst_s* body, obj::objMsg_s* msg) {
  avatar::avatarInst_s* actor = ActorOf(body);
  auto passOn = [&] { return pinataactor::_pinataactorBodyMessageHandler(&body->pinataBody, msg); };
  switch (msg->id) {
    case kMsgLabelChanged: {
      db::dbTexture_s* label = support::supportPinataLabelGetCurrentTexture(actor);
      if (label != nullptr) {
        pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
        support::supportPinataLabelClearTextureOverrides(juice);
        juice->labelTexOverride = support::supportPinataLabelCreateTextureOverride(actor, label);
      }
      obj::objMsg_s updated{};
      updated.id = kMsgLabelUpdated;
      SendMsg(actor, &updated);
      return passOn();
    }
    case kMsgAnimEvent: {
      const uint32_t handled = entityBodyPinataAnimEventMessage(body, reinterpret_cast<actor::actorAnimEventMsg_s*>(msg));
      if (handled != 0) {
        return handled;
      }
      return passOn();
    }
    case kMsgTouched: {
      avatar::avatarInst_s* other = reinterpret_cast<actor::actorMsgDeflected_s*>(msg)->other;
      const uint8_t* bits = body->pinataBody.actorBody._flag.bitArray.base;
      if (Flag(body, kFlagInWater) == 0 && Flag(body, kFlagOnPath) == 0 && ((bits[kBitsTrampleA] & kBitTrampleA) != 0 || (bits[kBitsTrampleB] & kBitTrampleB) != 0)) {
        if (support::supportPinataMsg_Send_CanBeTrampledByActor(actor, other) != 0) {
          MarkTrampled(body, actor, other);
          return passOn();
        }
      }
      entityBodyPinataDeflectSignalContact(body, other);
      return passOn();
    }
    case kMsgToyTouched: {
      avatar::avatarInst_s* other = reinterpret_cast<actor::actorMsgAvatars_s*>(msg)->avatar;
      entityBodyPinataDeflectSignalContact(body, other);
      if (ModeOf(other) == kModeToy && (live::liveSessionInstIsClient(0u) != 0 || (reinterpret_cast<const entityStrategyPinataAnimalInst_s*>(ActorPartOf(actor)->strategy.get())->_trample.enabledMask & kTrampleToys) != 0)) {
        // The toy's stats: the original reads its pinata avatar juice's stats unit at +2468 of it, which its team
        // data points at.
        void* toy = JuiceStats(other);
        if (entityAvatarPinataToyCanBePlayedWith(other, actor, toy) != 0) {
          MarkTrampled(body, actor, other);
          return passOn();
        }
      }
      // Retail quirk: a toy that cannot be played with signals the contact a second time.
      entityBodyPinataDeflectSignalContact(body, other);
      return passOn();
    }
    case kMsgSizeChanged: {
      passOn();
      const stats::statsCommon_s* stats = JuiceStats(actor);
      const db::dbModel_s* model = actor->_model.model;
      float height = 0.0f;
      if (model != nullptr) {
        const db::dbExtent_s* bounds = ModelBounds(model);
        if (bounds != nullptr) {
          // The console reads the box's x extent here (+52 less +40), whatever the name says.
          height = bounds->boundingBoxMax.x - bounds->boundingBoxMin.x;
        }
      }
      const float half = stats::statsCommonGetHeightScale(stats) * height;
      body->pinataBody.actorBody.width = half;
      body->pinataBody.hit.sphere.validWp = 0;
      body->pinataBody.hit.sphere.radius = half * kHitHeightScale;
      // The original answers whatever the radius update leaves in r3; it returns nothing natively.
      pinataactor::pinataactorBodyUpdateActorBodyRadius(&body->pinataBody);
      return 0;
    }
    case kMsgSceneInsert:
      entityBodyPinata_meOnSceneInsert(body, reinterpret_cast<actor::actorMsgScene_s*>(msg)->scene);
      return passOn();
    case kMsgAvatarRemoved: {
      avatar::avatarInst_s* removed = reinterpret_cast<entityMsgAvatar_s*>(msg)->avatar;
      entityBodyPinataPathExchangeAvatar(body, removed, nullptr);
      entityBodyPinataPathMovement_s& path = body->_pathMovement;
      if (removed == path.avoidAvatar) {
        path.avoidAvatar = nullptr;
      }
      if (removed == path.avatarInFront) {
        path.avatarInFront = nullptr;
      }
      return passOn();
    }
    case kMsgAvatarExchanged: {
      const auto* exchanged = reinterpret_cast<actor::actorMsgAvatars_s*>(msg);
      avatar::avatarInst_s* from = exchanged->avatar;
      avatar::avatarInst_s* to = exchanged->other;
      entityBodyPinataPathExchangeAvatar(body, from, to);
      if (body->_pathMovement.avoidAvatar == from) {
        body->_pathMovement.avoidAvatar = to;
      }
      return passOn();
    }
    case kMsgScenePostLoaded:  // native only
      if (tags::GardenDormant().Any()) {
        entityBodyPinataPathForgetLost(body);
      }
      return passOn();
    case kMsgSceneRemove:
      entityBodyPinataHaloDestruct(&body->_halo, nullptr);
      entityBodyPinata_meSceneRemove(actor->scene, actor);
      return passOn();
    case kMsgGardenRegion:
      GardenRegionChanged(body, actor, reinterpret_cast<const entityMsgGardenRegion_s*>(msg));
      return passOn();
    default:
      return passOn();
  }
}
DETIP_NATIVE(sub_8238B438, _entityBodyPinataMessageHandler);

// entityBodyPinata_meInstDestruct(body): the pinata body's lists and assets let go: the happy meter's (and a pest's
// sweet n sour meter's), the deflect contact lists, the path list, and the turning circle.
void entityBodyPinata_meInstDestruct(entityBodyPinataInst_s* body) {
  entityBodyPinataHappyMeter_s& meter = body->_happyMeter;
  avatar::avatarInst_s* actor = ActorOf(body);
  ds::dsList2Destruct(&meter.happyBlendShapes);
  ds::dsList2Destruct(&meter.sadBlendShapes);
  if (meter.modeTable != nullptr) {
    asset::assetManCloseData(meter.modeTable);
  }
  ds::dsList2Destruct(&meter.events);
  meter.modeTable = nullptr;
  if (meter.wildcardParams != nullptr) {
    asset::assetManCloseData(meter.wildcardParams);
    meter.wildcardParams = nullptr;
  }
  meter.initialised = 0;
  if (IsPestTag(TagOf(actor))) {
    entityBodyPinataSweetNSourMeter_s& sweet = body->_sweetNSourMeter;
    if (sweet.zoneTable != nullptr) {
      asset::assetManCloseData(sweet.zoneTable);
    }
    ds::dsList2Destruct(&sweet.events);
    sweet.zoneTable = nullptr;
    sweet.initialised = 0;
  }
  ds::dsList2Destruct(&body->_deflect.anticipatedContacts);
  ds::dsList2Destruct(&body->_deflect.contacts);
  ds::dsList2Destruct(&body->pathList);
  if (body->_turningCircle.circles != nullptr) {
    asset::assetManCloseData(body->_turningCircle.circles);
  }
  body->_turningCircle.circles = nullptr;
}
DETIP_NATIVE(sub_8238B268, entityBodyPinata_meInstDestruct);

// entityBodyPinata_meSceneRemove(scene, actor): the pinata's targets taken out of the scene's target workspace, and the
// paving slabs it lights let go: a slab whose last pinata goes is put out and takes its disco colour again.
void entityBodyPinata_meSceneRemove(app::appScene_s* scene, avatar::avatarInst_s* actor) {
  scene::scenePinataTargetWorkspace_s* targets = &scene->game->targets;
  entityBodyPinataInst_s* body = BodyOfActor(actor);
  support::supportPinataTargetRemoveAll(targets, &body->targetGroup);
  support::supportPinataTargetRemoveAll(targets, &body->personalTargetGroup);
  for (uint32_t i = 0; i < kBodyPavingSlabs; ++i) {
    avatar::avatarInst_s* slab = body->pavingSlabs[i];
    if (slab == nullptr) {
      continue;
    }
    entityBodyPinata_meReleasePavingSlab(slab);
    body->pavingSlabs[i] = nullptr;
  }
}
DETIP_NATIVE(sub_8238B360, entityBodyPinata_meSceneRemove);

// _entityBodyPinataPreAnimUpdate(body, pad): the pinata body's update: its targets kept, a visitor that left the garden
// removed, blinking, eyes and their mood timer, the halo, the wake's ripple below water level, this frame's contacts
// emptied, its size on its path and avoid nodes, a remote pinata's path message applied, the no fly timer, its sounds
// silenced or not, and its terminal velocity from its size.
void _entityBodyPinataPreAnimUpdate(actor::actorBodyInst_s* actorBody, pad::padInfo_s* pad) {
  entityBodyPinataInst_s* body = EntityPinataBodyOf(actorBody);
  avatar::avatarInst_s* actor = ActorOf(body);
  ml::mlVec position;
  pinataactor::_pinataactorBodyPreAnimUpdate(actorBody, pad);
  scene::scenePinataTargetWorkspace_s* targets = &ActorOf(body)->scene->game->targets;
  support::supportPinataTargetUpdateGroup(targets, &body->targetGroup, 0u);
  support::supportPinataTargetUpdateGroup(targets, &body->personalTargetGroup, 0u);
  if (ModeOf(actor) != static_cast<int32_t>(kActorModeResident)) {
    avatar::avatarPosGet(actor, &position);
    garden::gardenMain_s* garden = PinataActorPartOf(actor)->juice.garden;
    bool inside = false;
    for (uint32_t region = 0; region < kRegions; ++region) {
      if (garden::gardenRegionContainsPosition(&garden::gardenMainGetScene(garden)->region, &position, region) != 0) {
        inside = true;
        break;
      }
    }
    if (!inside) {
      scene::sceneAvatarRemoveInstX(actor);
      return;
    }
  }
  entityBodyPinataEyes_s* eyes = &body->_eyes;
  entityBodyPinataBlinkTick(&body->_blink, eyes, body);
  entityBodyPinataEyesTick(body, eyes);
  entityBodyPinataMood_s& mood = body->_mood;
  if (mood.currentMood != mood.defaultMood && std::bit_cast<uint32_t>(mood.currentTimer) != 0) {
    if (RunDown(mood.currentTimer, ActorOf(body)) == 0.0f) {
      const int32_t wanted = mood.defaultMood;
      mood.currentMood = wanted;
      entityBodyPinataEyesSetMood(body, eyes, wanted);
    }
  }
  entityBodyPinataHaloTick(&body->_halo);
  avatar::avatarInst_s* avatar = ActorOf(body);
  entityBodyPinataEffect_s& wake = body->_effect;
  avatar::avatarPosGet(avatar, &position);
  if (position.y < kWaterLevel) {
    scene::sceneTimerCountDown(&avatar->scene->timer, &wake.rippleTimer);
    if (!(wake.rippleTimer > 0.0f)) {
      avatar::avatarPosGet(avatar, &position);
      wake.rippleTimer = scene::scenePinataEffectCreateRippleFromAnimal(avatar, wake.aid[2]);
    }
  } else {
    wake.rippleTimer = 0.0f;
  }
  Flag(body, kFlagContactHit) = 0;
  entityBodyPinataPathMovement_s& path = body->_pathMovement;
  body->_deflect.contacts.top = body->_deflect.contacts.base;
  body->_deflect.contacts.listSize = 0;
  avatar::avatarInst_s* pathActor = ActorOf(body);
  entityBodyPinataPathUpdateSize(body);
  if (std::bit_cast<uint32_t>(path.escapeCollisionTimeout) != 0) {
    if (RunDown(path.escapeCollisionTimeout, pathActor) == 0.0f) {
      path.prevNodeIdx[0] = -1;
      path.prevNodeIdx[1] = -1;
      for (uint32_t i = 0; i < kPathAvoidNodes; ++i) {
        path.avoidNodeIdx[i] = -1;
      }
      path.avoidAvatar = nullptr;
      path.avatarInFront = nullptr;
    }
  }
  if (!IsLocal(pathActor)) {
    entityBodyPinataPathNetSyncExecute(&path.wanted, body, 0);
  }
  if (std::bit_cast<uint32_t>(body->noFlyTimer) != 0) {
    RunDown(body->noFlyTimer, actor);
  }
  actor->_sfx.volumeScale = Flag(body, kFlagSoundOff) != 0 ? 0.0f : 1.0f;
  const float size = body->pinataBody.actorBody.radius * ActorOf(body)->scale.z;
  const float spread = size * size * kTerminalSizeScale + kTerminalSizeBase;
  const float clamped = std::min(1.0f, spread);
  body->pinataBody.actorBody._move.terminalVelocity = clamped * kTerminalScale;
}
DETIP_NATIVE(sub_8238BA68, _entityBodyPinataPreAnimUpdate);

// _entityBodyPinataPostAnimBuild(body): the pinata's juice ticked, the actor body's post anim build, the happy meter's
// tick (and a pest's sweet n sour meter's), last frame's contacts emptied (entityBodyPinataDeflectPostAnimBuild,
// inlined), then the position and surface monitors.
void _entityBodyPinataPostAnimBuild(actor::actorBodyInst_s* actorBody) {
  entityBodyPinataInst_s* body = EntityPinataBodyOf(actorBody);
  avatar::avatarInst_s* actor = ActorOf(body);
  pinatajuice::pinatajuiceInstTick(JuiceOf(actor));
  actor::_actorBodyPostAnimBuild(actorBody);
  entityBodyPinataHappyMeterTick(body, &body->_happyMeter);
  if (IsPestTag(TagOf(actor))) {
    entityBodyPinataSweetNSourMeterTick(body, &body->_sweetNSourMeter);
  }
  ds::dsList2_s& expected = body->_deflect.anticipatedContacts;
  expected.listSize = 0;
  expected.top = expected.base;
  entityBodyPinataPositionMonitorTick(body);
  entityBodyPinataSurfaceMonitorTick(body);
}
DETIP_NATIVE(sub_8238BD38, _entityBodyPinataPostAnimBuild);

// _entityBodyPinataGetOccupancyRadius(body, position): the radius the body occupies, its avatar's animated cylinder
// (avatarExtentGetAnimatedCylinder, inlined): the cylinder's base goes to position, the radius is scaled by the
// avatar's z scale.
float _entityBodyPinataGetOccupancyRadius(actor::actorBodyInst_s* actorBody, ml::mlVec* position) {
  const avatar::avatarInst_s* actor = actorBody->actor;
  *position = actor->_extent.animatedCylinder.base;
  const float scale = actor->scale.z;
  return std::fabs(scale * actor->_extent.animatedCylinder.radius);
}
DETIP_NATIVE(sub_8238BDE8, _entityBodyPinataGetOccupancyRadius);

// entityBodyPinataGetStandSpaceForFreespace(body): the room the pinata needs to stand: its scaled radius plus the
// length of its hit sphere offset turned into world space (pinataactorBodyGetHitSphereOffsetDistance, inlined).
float entityBodyPinataGetStandSpaceForFreespace(entityBodyPinataInst_s* body) {
  return pinataactor::StandSpace(&body->pinataBody.actorBody);
}
DETIP_NATIVE(sub_8238BE20, entityBodyPinataGetStandSpaceForFreespace);

// entityBodyPinataGetSlowestSpeed(body): the pinata's slowest walking speed: its stats' default walk speed times the
// smallest walk anim speed. The retail build always asks for walking, whatever the caller passes in r4.
float entityBodyPinataGetSlowestSpeed(entityBodyPinataInst_s* body) {
  const uint32_t flag = Flag(body, kFlagSlowest);
  const stats::statsActorCommon_s* stats = ActorStats(ActorOf(body));
  const float defaultSpeed = stats->movement.runTime.speeds.walk.defaultWalk;
  float minSpeed = 0.0f;
  float maxSpeed = 0.0f;
  entityBodyPinataGetMovementAnimSpeeds(body, kMovementTypeWalk, kMovementStyleWalk, flag, &minSpeed, &maxSpeed);
  return defaultSpeed * minSpeed;
}
DETIP_NATIVE(sub_8238BE98, entityBodyPinataGetSlowestSpeed);

// entityBodyPinataGetSpeedModifier(body): the happy meter's speed modifier for the pinata's happiness, plus, for a
// resident pinata, its stats' angry and working overtime modifiers while those body flags are set.
float entityBodyPinataGetSpeedModifier(entityBodyPinataInst_s* body) {
  avatar::avatarInst_s* actor = ActorOf(body);
  const int32_t happiness = entityBodyPinataHappyMeterGetValue(body);
  const int32_t mode = ModeOf(actor);
  float modifier = support::supportPinataHappyMeterGetWorkspace()->speeds[happiness + support::kHappyMeterSpeedBias];
  if (mode == static_cast<int32_t>(kActorModeResident)) {
    const stats::statsActorCommon_s* stats = ActorStats(actor);
    if (Flag(body, kFlagAngry) != 0) {
      modifier += stats::statsCommonGetAngrySpeedModifier(&stats->common);
    }
    if (Flag(body, kFlagWorkingOvertime) != 0) {
      modifier += stats::statsCommonGetOvertimeSpeedModifier(&stats->common);
    }
  }
  return modifier;
}
DETIP_NATIVE(sub_8238BEF8, entityBodyPinataGetSpeedModifier);

// entityBodyPinataSetDefaultTurningCircleRadius(body): both turning circle radii set to the model's bounding radius at
// the avatar's scale (avatarExtentGetBoundingSphereRadius, inlined), or 0 without a model.
void entityBodyPinataSetDefaultTurningCircleRadius(entityBodyPinataInst_s* body) {
  const avatar::avatarInst_s* actor = ActorOf(body);
  const db::dbModel_s* model = actor->_model.model;
  if (model != nullptr) {
    const db::dbExtent_s* bounds = ModelBounds(model);
    if (bounds != nullptr) {
      const float scaled = actor->_model.scale.z * actor->scale.z;
      const float radius = std::fabs(scaled * bounds->boundingSphereRadius);
      body->_turningCircle.currentRadius = radius;
      body->_turningCircle.smallestRadius = radius;
      return;
    }
  }
  body->_turningCircle.currentRadius = 0.0f;
  body->_turningCircle.smallestRadius = 0.0f;
}
DETIP_NATIVE(sub_8238BF98, entityBodyPinataSetDefaultTurningCircleRadius);

// entityBodyPinataUpdateTurningCircleRadius(body, movementType, style, slowestStyle, animSpeed): the turning circle's
// radius for the style at the anim speed, and the smallest radius (the walk's first, whatever slowestStyle says), never
// above it. Without a turning circle: 10 and 20.
void entityBodyPinataUpdateTurningCircleRadius(entityBodyPinataInst_s* body, uint32_t movementType, uint32_t style, [[maybe_unused]] uint32_t slowestStyle, float animSpeed) {
  turningcircle::turningCircleInst_s* circles = body->_turningCircle.circles;
  float radius;
  float smallest;
  if (circles == nullptr) {
    radius = kNoTurningCircleRadius;
    smallest = kNoTurningCircleSmallest;
  } else {
    const turningcircle::turningCircleRadius_s* data = turningcircle::turningCircleGetRadiusData(circles, static_cast<int32_t>(movementType), static_cast<int32_t>(style));
    radius = turningcircle::turningCircleGetRadiusForAnim(data, animSpeed);
    const turningcircle::turningCircleRadius_s* walk = turningcircle::turningCircleGetRadiusData(circles, static_cast<int32_t>(movementType), kMovementStyleWalk);
    smallest = walk->radius[0];
  }
  const float over = smallest - radius;
  body->_turningCircle.currentRadius = radius;
  body->_turningCircle.smallestRadius = over >= 0.0f ? radius : smallest;
}
DETIP_NATIVE(sub_8238BFF0, entityBodyPinataUpdateTurningCircleRadius);

// entityBodyPinataGetMovementAnimSpeeds(body, movementType, style, isPlayerControlled, minAnimSpeed, maxAnimSpeed): the
// body's anim speed range for the movement; a player controlled pinata runs faster: its stats' player controlled
// maximum (scaled by run over walk speed for walking) and, when the stats say so, their walking minimum.
void entityBodyPinataGetMovementAnimSpeeds(entityBodyPinataInst_s* body, uint32_t movementType, int32_t style, uint32_t isPlayerControlled, float* minAnimSpeed, float* maxAnimSpeed) {
  avatar::avatarInst_s* actor = ActorOf(body);
  if (movementType <= kMovementTypeFly) {
    entityBodyPinata_meGetMovementAnimSpeeds(&body->currentSpeeds, style, minAnimSpeed, maxAnimSpeed, movementType);
  }
  if (isPlayerControlled == 0) {
    return;
  }
  const stats::statsActorMovement_s& movement = ActorStats(actor)->movement;
  const stats::statsActorMovementPlayerControlled_s& player = movement.db.playerControlled;
  float maximum;
  if (movementType == kMovementTypeWalk) {
    if (style == kMovementStyleWalk) {
      const float runOverWalk = movement.runTime.speeds.walk.defaultRun / movement.runTime.speeds.walk.defaultWalk;
      *maxAnimSpeed = runOverWalk * player.walk.walkAnimSpeedMax;
      if (player.walk.overrideWalkMinSpeed != 0) {
        *minAnimSpeed = player.walk.walkAnimSpeedMin;
      }
      return;
    }
    maximum = player.walk.runAnimSpeedMax;
  } else if (movementType == kMovementTypeSwim) {
    maximum = style == kMovementStyleWalk ? player.swim.walkAnimSpeedMax : player.swim.runAnimSpeedMax;
  } else if (movementType == kMovementTypeFly) {
    maximum = player.fly.flyAnimSpeedMax;
  } else {
    return;
  }
  *maxAnimSpeed = maximum;
}
DETIP_NATIVE(sub_8238C070, entityBodyPinataGetMovementAnimSpeeds);

// entityBodyPinata_meOnSceneInsert(body, scene): the pinata's targets added to the scene and its personal target group
// made, a deflecting body's deflect mode reset and its priority set, the garden region it stands in sent to the actor,
// its wake made when its juice's runtime asks for one, and its surface monitor reset to its position.
void entityBodyPinata_meOnSceneInsert(entityBodyPinataInst_s* body, app::appScene_s* scene) {
  avatar::avatarInst_s* actor = ActorOf(body);
  support::supportPinataTargetAddAll(scene, actor, 0u, &body->targetGroup);
  scene::scenePinataTargetGroupCreate(&scene->game->targets, &body->personalTargetGroup, actor, kTargetGroupType, kTargetGroupAlloc);
  if (body->pinataBody.actorBody._hit.deflection.mode == 1) {
    actor::actorBodyHitSetDeflectMode(&body->pinataBody.actorBody, 0u);
    entityBodyPinataDeflectSetPriorityFromLogicalSize(body);
  }
  const int32_t region = support::supportPinataAvatarGetGardenRegionAtPosition(actor);
  if (region != 0) {
    entityMsgGardenRegion_s msg{};
    msg.msg.id = kMsgGardenRegion;
    msg.region = region;
    msg.previousRegion = 0;
    SendMsg(actor, &msg.msg);
  }
  entityBodyPinataEffect_s& wake = body->_effect;
  if ((JuiceOf(actor)->runtime.hasFlagsTo & kRuntimeHasWake) != 0) {
    auto* front = static_cast<db::dbTexture_s*>(asset::assetManOpen(wake.aid[0]));
    auto* back = static_cast<db::dbTexture_s*>(asset::assetManOpen(wake.aid[1]));
    auto* effect = static_cast<fx::effectPinataWake*>(Allocate(sizeof(fx::effectPinataWake)));
    if (effect != nullptr) {
      effect = fx::effectPinataWake__effectPinataWake(effect, actor->scene, front, back, actor);
    }
    wake.wake = effect;
  }
  wake.rippleTimer = 0.0f;
  body->_surfaceMonitor.onExcludedSurfaceTimer = kSurfaceTime;
  avatar::avatarPosGet(ActorOf(body), &body->_surfaceMonitor.lastKnownSafeWp);
}
DETIP_NATIVE(sub_8238C168, entityBodyPinata_meOnSceneInsert);

// entityBodyPinataGetMaxFlySpeed(body): the pinata's top flying speed: its stats' run fly speed with the body's urgency
// below 1 bringing it towards the walk speed (kept between the two), at the avatar's scale.
float entityBodyPinataGetMaxFlySpeed(entityBodyPinataInst_s* body) {
  const avatar::avatarInst_s* actor = ActorOf(body);
  const stats::statsActorCommon_s* stats = ActorStats(ActorOf(body));
  const float walk = stats::statsActorMovementGetRuntimeSpeed(&stats->movement, kMovementStyleWalk, 0u, kFlySpeeds, 0.0f);
  const float run = stats::statsActorMovementGetRuntimeSpeed(&stats->movement, kMovementStyleRun, 0u, kFlySpeeds, 0.0f);
  const float blend = body->urgency - 1.0f;
  const float speed = walk + blend * (run - walk);
  float clamped = walk;
  if (run > walk) {
    if (speed > run) {
      clamped = run;
    } else if (!(speed < walk)) {
      clamped = speed;
    }
  } else if (speed < run) {
    clamped = run;
  } else if (!(speed > walk)) {
    clamped = speed;
  }
  const float scale = actor->_model.scale.z * actor->scale.z;
  return scale * clamped;
}
DETIP_NATIVE(sub_8238C2A8, entityBodyPinataGetMaxFlySpeed);

// entityBodyPinataIsUnhappyEnoughToLeave(body): nonzero when the happy meter is in its lowest mode and body flag 93 is
// set.
uint32_t entityBodyPinataIsUnhappyEnoughToLeave(entityBodyPinataInst_s* body) {
  if (entityBodyPinataHappyMeterGetMode(body) != 0) {
    return 0;
  }
  return Flag(body, kFlagUnhappy) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_8238C378, entityBodyPinataIsUnhappyEnoughToLeave);

// entityBodyPinata_meSetMovementAnimSpeeds(speeds, movementType, style, minAnimSpeed, maxAnimSpeed): a style's anim
// speed range set (the maximum raised to the minimum); style 0 sets every style of walking or swimming. Only walking and
// swimming have ranges to set.
void entityBodyPinata_meSetMovementAnimSpeeds(stats::statsActorMovementAnimSpeeds_s* speeds, int32_t movementType, uint32_t style, float minAnimSpeed, float maxAnimSpeed) {
  maxAnimSpeed = std::max(maxAnimSpeed, minAnimSpeed);
  auto range = [&](float& low, float& high) {
    low = minAnimSpeed;
    high = maxAnimSpeed;
  };
  if (movementType == 1) {
    switch (style) {
      case 0:
        range(speeds->walk.tiptoeAnimSpeedMin, speeds->walk.tiptoeAnimSpeedMax);
        range(speeds->walk.walkAnimSpeedMin, speeds->walk.walkAnimSpeedMax);
        speeds->walk.runAnimSpeedMax = maxAnimSpeed;
        speeds->walk.runAnimSpeedMin = minAnimSpeed;
        break;
      case 1:
        range(speeds->walk.tiptoeAnimSpeedMin, speeds->walk.tiptoeAnimSpeedMax);
        break;
      case 2:
        range(speeds->walk.walkAnimSpeedMin, speeds->walk.walkAnimSpeedMax);
        break;
      case 3:
        speeds->walk.runAnimSpeedMax = maxAnimSpeed;
        speeds->walk.runAnimSpeedMin = minAnimSpeed;
        break;
      default:
        break;
    }
  } else if (movementType == 2) {
    const int32_t swimStyle = static_cast<int32_t>(style);
    if (swimStyle == 0) {
      range(speeds->swim.walkAnimSpeedMin, speeds->swim.walkAnimSpeedMax);
      range(speeds->swim.runAnimSpeedMin, speeds->swim.runAnimSpeedMax);
    } else if (swimStyle == 2) {
      range(speeds->swim.walkAnimSpeedMin, speeds->swim.walkAnimSpeedMax);
    } else if (swimStyle == 3) {
      range(speeds->swim.runAnimSpeedMin, speeds->swim.runAnimSpeedMax);
    }
  }
}
DETIP_NATIVE(sub_8238C3D8, entityBodyPinata_meSetMovementAnimSpeeds);

// entityBodyPinata_meGetMovementAnimSpeeds(speeds, style, minAnimSpeed, maxAnimSpeed, movementType): the anim speed
// range of a movement type and style (1 tiptoe, 2 walk, 3 run), left alone for a style the type does not have. Flying
// is always 1.
void entityBodyPinata_meGetMovementAnimSpeeds(const stats::statsActorMovementAnimSpeeds_s* speeds, int32_t style, float* minAnimSpeed, float* maxAnimSpeed, uint32_t movementType) {
  auto range = [&](float low, float high) {
    *minAnimSpeed = low;
    *maxAnimSpeed = high;
  };
  switch (movementType) {
    case 0:  // none: the turn
      if (style == 2) {
        range(speeds->turn.turnAnimSpeedMin, speeds->turn.turnAnimSpeedMax);
      }
      break;
    case 1:  // walk
      if (style == 1) {
        range(speeds->walk.tiptoeAnimSpeedMin, speeds->walk.tiptoeAnimSpeedMax);
      } else if (style == 2) {
        range(speeds->walk.walkAnimSpeedMin, speeds->walk.walkAnimSpeedMax);
      } else if (style == 3) {
        range(speeds->walk.runAnimSpeedMin, speeds->walk.runAnimSpeedMax);
      }
      break;
    case 2:  // swim
      if (style == 2) {
        range(speeds->swim.walkAnimSpeedMin, speeds->swim.walkAnimSpeedMax);
      } else if (style == 3) {
        range(speeds->swim.runAnimSpeedMin, speeds->swim.runAnimSpeedMax);
      }
      break;
    case 3:  // climb
      if (style >= 2 && style <= 3) {
        range(speeds->climb.walkAnimSpeedMin, speeds->climb.walkAnimSpeedMax);
      }
      break;
    case 4:  // fly
      *minAnimSpeed = 1.0f;
      *maxAnimSpeed = 1.0f;
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8238C4A0, entityBodyPinata_meGetMovementAnimSpeeds);

// entityBodyPinataSetLandTarget(body, target): the body's land target handle made a copy of target's
// (scenePinataTargetGroupHandleCopy, inlined): the old one released into the scene's target handles, the new one
// counted. Nothing changes when they are the same.
void entityBodyPinataSetLandTarget(entityBodyPinataInst_s* body, const scene::scenePinataTargetHandle_s* target) {
  scene::scenePinataTargetWorkspace_s* targets = &ActorOf(body)->scene->game->targets;
  scene::scenePinataTargetGroupHandleCopy(targets, target, &body->landTarget);
}
DETIP_NATIVE(sub_8238C5B0, entityBodyPinataSetLandTarget);

// entityBodyPinataNoFlyPeriodBegin(body): the time the pinata may not fly for, a random time between its stats' no fly
// time limits (mlRndInstFloatRange on the thread's seed, inlined).
void entityBodyPinataNoFlyPeriodBegin(entityBodyPinataInst_s* body) {
  const stats::statsActorCommon_s* stats = ActorStats(ActorOf(body));
  const float low = stats->movement.db.fly.noFlyTimerMin;
  const float high = stats->movement.db.fly.noFlyTimerMax;
  const float unit = RandomUnit();
  const float range = high - low;
  body->noFlyTimer = low + range * unit;
}
DETIP_NATIVE(sub_8238C618, entityBodyPinataNoFlyPeriodBegin);

// scenePinataTargetGroupHandleValidate(workspace, handle): 1 while the handle's target is alive; a handle whose target
// is gone is released into the workspace's handles and 0 comes back, as for no handle.
uint32_t scenePinataTargetGroupHandleValidate(scene::scenePinataTargetWorkspace_s* workspace, scene::scenePinataTargetHandle_s* handle) {
  ds::dsHandleUnit_s* ref = *handle;
  if (ref == nullptr) {
    return 0;
  }
  if (ref->object != nullptr) {
    return 1;
  }
  ReleaseHandle(workspace->handleWorkspace, handle);
  return 0;
}
DETIP_NATIVE(sub_82549488, scenePinataTargetGroupHandleValidate);

// entityBodyPinataInst_Serialise(stream, body): the pinata body (2592 bytes): its blink, eyes, mood, halo, effect,
// happy meter, sweet n sour meter, deflect, turning circle, path movement and paths, the target groups it registers in
// the body's scene, its land target, its timers, its initial and current movement speeds, its region, remote targets,
// player control, surface monitor and its state controller. Returns 1.
int32_t entityBodyPinataInst_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataInst_s* body) {
  using namespace serialise;
  app::appScene_s* scene = ActorOf(body)->scene;
  SetSize<entityBodyPinataInst_s>(stream);
  SerialiseMember(stream, &body->_blink, "_blink", kNodeBlink, 1u, entityBodyPinataBlink_Serialise);
  SerialiseMember(stream, &body->_eyes, "_eyes", kNodeEyes, 1u, entityBodyPinataEyes_Serialise);
  SerialiseMember(stream, &body->_mood, "_mood", kNodeMood, 1u, entityBodyPinataMood_Serialise);
  SerialiseMember(stream, &body->_halo, "_halo", kNodeHalo, 1u, entityBodyPinataHalo_Serialise);
  SerialiseMember(stream, &body->_effect, "_effect", kNodeEffect, 1u, [&] { SetSize<entityBodyPinataEffect_s>(stream); });
  SerialiseMember(stream, &body->_happyMeter, "_happymeter", kNodeHappyMeter, 1u, entityBodyPinataHappyMeter_Serialise);
  SerialiseMember(stream, &body->_sweetNSourMeter, "_sweetnsourmeter", kNodeSweetNSourMeter, 1u, entityBodyPinataSweetNSourMeter_Serialise);
  SerialiseMember(stream, &body->_deflect, "_deflect", kNodeDeflect, 1u, entityBodyPinataDeflect_Serialise);
  entityBodyPinataTurningCircle_s* turningCircle = &body->_turningCircle;
  SerialiseSubStructure(stream, turningCircle, static_cast<uint32_t>(sizeof(*turningCircle)), "_turningCircle", [&] {
    SetSize<entityBodyPinataTurningCircle_s>(stream);
    RWFloat(stream, &turningCircle->currentRadius, "currentRadius");
    RWFloat(stream, &turningCircle->smallestRadius, "smallestRadius");
  });
  SerialiseMember(stream, &body->_pathMovement, "_pathMovement", kNodePathMovement, 1u, entityBodyPinataPathMovement_Serialise);
  ds::dsList2_s* paths = &body->pathList;
  for (uint8_t* path = ds::dsList2SerialiseInitX(stream, paths, sizeof(entityBodyPinataPath_s), "pathList"); path != nullptr; path = ds::dsList2SerialiseLoopX(stream, paths, path)) {
    entityBodyPinataPath_Serialise(stream, reinterpret_cast<entityBodyPinataPath_s*>(path));
  }
  RWInt(stream, &body->noCursorSelectCounter, "noCursorSelectCounter");
  scene::scenePinataTargetGroupSerialiseX(stream, &body->personalTargetGroup, scene, "personalTargetGroup");
  scene::scenePinataTargetGroupSerialiseX(stream, &body->targetGroup, scene, "targetGroup");
  ds::dsHandleRefSerialise(stream, &body->landTarget);
  RWFloat(stream, &body->noFlyTimer, "noFlyTimer");
  RWFloat(stream, &body->urgency, "urgency");
  SerialiseMember(stream, &body->initialSpeeds, "_initialSpeeds", kNodeAnimSpeeds, 1u, statsActorMovementAnimSpeeds_Serialise);
  SerialiseMember(stream, &body->currentSpeeds, "_currentSpeeds", kNodeAnimSpeeds, 1u, statsActorMovementAnimSpeeds_Serialise);
  RWInt(stream, &body->currentRegion, "currentRegion");
  // The remote targets: three game ids, 18 bytes the original sizes without its padding, and nothing saved.
  constexpr uint32_t kRemoteTargetsSize = 3 * static_cast<uint32_t>(sizeof(obj::gameIdComplete_s));
  SerialiseSubStructure(stream, &body->remoteTargets, kRemoteTargetsSize, "remoteTargets", [&] { serialiseStreamSetStructureSizeIfUnset(stream, kRemoteTargetsSize); });
  entityBodyPinataPlayerControlled_s* player = &body->playerControlled;
  SerialiseSubStructure(stream, player, static_cast<uint32_t>(sizeof(*player)), "playerControlled", [&] {
    SetSize<entityBodyPinataPlayerControlled_s>(stream);
    RWFloat(stream, &player->walkStateMoveYawTweak, "walkStateMoveYawTweak");
    RWFloat(stream, &player->pushStrengthAccumulator, "pushStrengthAccumulator");
  });
  SerialiseMember(stream, &body->_surfaceMonitor, "_surfaceMonitor", kNodeSurfaceMonitor, 1u, entityBodyPinataSurfaceMonitor_Serialise);
  RWObject(stream, reinterpret_cast<Ptr<obj::objInst_s>*>(&body->pinataBody.actorBody._state.controller), "stateController", nullptr);
  return 1;
}
DETIP_NATIVE(sub_8238C6D0, entityBodyPinataInst_Serialise);

// statsActorMovementAnimSpeeds_Serialise(stream, speeds): the anim speed ranges of each way of moving (56 bytes): walk
// (tiptoe, walk and run), swim (walk and run), climb (walk) and turn, each a sub structure. Returns 1.
int32_t statsActorMovementAnimSpeeds_Serialise(serialise::serialiseStream_s* stream, stats::statsActorMovementAnimSpeeds_s* speeds) {
  using namespace serialise;
  constexpr uint32_t kFloat = static_cast<uint32_t>(sizeof(float));
  SetSize<stats::statsActorMovementAnimSpeeds_s>(stream);
  SerialiseSubStructure(stream, &speeds->walk.tiptoeAnimSpeedMin, 6 * kFloat, "walk", [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, 6 * kFloat);
    RWFloat(stream, &speeds->walk.tiptoeAnimSpeedMin, "tiptoeAnimSpeedMin");
    RWFloat(stream, &speeds->walk.tiptoeAnimSpeedMax, "tiptoeAnimSpeedMax");
    RWFloat(stream, &speeds->walk.walkAnimSpeedMin, "walkAnimSpeedMin");
    RWFloat(stream, &speeds->walk.walkAnimSpeedMax, "walkAnimSpeedMax");
    RWFloat(stream, &speeds->walk.runAnimSpeedMin, "runAnimSpeedMin");
    RWFloat(stream, &speeds->walk.runAnimSpeedMax, "runAnimSpeedMax");
  });
  SerialiseSubStructure(stream, &speeds->swim.walkAnimSpeedMin, 4 * kFloat, "swim", [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, 4 * kFloat);
    RWFloat(stream, &speeds->swim.walkAnimSpeedMin, "walkAnimSpeedMin");
    RWFloat(stream, &speeds->swim.walkAnimSpeedMax, "walkAnimSpeedMax");
    RWFloat(stream, &speeds->swim.runAnimSpeedMin, "runAnimSpeedMin");
    RWFloat(stream, &speeds->swim.runAnimSpeedMax, "runAnimSpeedMax");
  });
  SerialiseSubStructure(stream, &speeds->climb.walkAnimSpeedMin, 2 * kFloat, "climb", [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, 2 * kFloat);
    RWFloat(stream, &speeds->climb.walkAnimSpeedMin, "walkAnimSpeedMin");
    RWFloat(stream, &speeds->climb.walkAnimSpeedMax, "walkAnimSpeedMax");
  });
  SerialiseSubStructure(stream, &speeds->turn.turnAnimSpeedMin, 2 * kFloat, "turn", [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, 2 * kFloat);
    RWFloat(stream, &speeds->turn.turnAnimSpeedMin, "turnAnimSpeedMin");
    RWFloat(stream, &speeds->turn.turnAnimSpeedMax, "turnAnimSpeedMax");
  });
  return 1;
}
DETIP_NATIVE(sub_8238D118, statsActorMovementAnimSpeeds_Serialise);

}  // namespace detip::native::entity
