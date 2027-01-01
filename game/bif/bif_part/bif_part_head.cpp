// bif_part_head, native: the flower head part: its anim, the food source it gives the garden's pinatas, the time of day
// it is closed, its model switches, the bundles of the pinatas it attracts, its modes, tick and messages, and the
// flower head avatar and seeds it drops.
//
// The head's times
// (bifPartHeadStats_s) and the flower head's stats (its colour displacement spec and timer) are asset records.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "game/bif/bif.h"
#include "game/budget/budget.h"
#include "game/bif/bif_support.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/net/net_sync/net_sync_bif_classes.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "lib/anim/anim.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "game/bif/bif_serialise.h"
#include "game/serialise/serialise.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_food_serialise.h"
#include "game/scene/scene_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::bif {

namespace {

// The head's function table (0x83EDF898) and whether bifPartHeadClassFuncInit has filled it (the byte at 0x83EDF95C).
ClassFuncTable<bifPartFunc_s>& HeadFuncTable() {
  static ClassFuncTable<bifPartFunc_s> table{New<bifPartFunc_s>(), false};
  return table;
}

// The head's constructor, destructor and message handler in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return bifPartHead_meInstConstruct(AsPart<bifPartHeadInst_s>(inst), reinterpret_cast<const bifPartHeadParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  bifPartHead_meInstDestruct(AsPart<bifPartHeadInst_s>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  bifPartHead_meInstMessage(AsBifPart(inst), msg);
  return 0;
}

bifPartInst_s* Part(bifPartHeadInst_s* head) {
  return &head->__bifPart;
}

constexpr uint32_t kNoJoint = 255;
constexpr uint32_t kMsgGetBlendMode = 402;
constexpr uint32_t kMsgHeadOpened = 379;

// The owner whose flowers never close (its pinata tag), and the owner that keeps its model switch (its tag).
constexpr int32_t kTagNeverClosed = 1103;
constexpr int32_t kTagNoModelSwitch = 1100;

// The first of the plant's two load units the pinatas its heads attract are loaded into (the first holds its own).
constexpr uint32_t kAttractLoadUnit = 1;

constexpr float kHoursToDays = std::bit_cast<float>(0x3D2AAAABu);  // 1 / 24
constexpr float kSecondsPerDay = 86400.0f;

// A head grown past this keeps its anim when it becomes a bud again (0x82161288).
constexpr float kGrownProgress = std::bit_cast<float>(0x3456BF95u);

// The food source flag that lets pinatas eat from it.
constexpr uint32_t kFoodSourceEdible = 0x00200000u;

// What a head's food source is in its scene (scenePinataFoodSourceInsert's type and flag).
constexpr uint32_t kFoodSourceType = 7;
constexpr uint32_t kFoodSourceFlag = 1;

// The origin (mlVecConstOrigin, 0x820EB760).
constexpr ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};

// A timer of the head counted down by the owner's tick, unless it is zero as a word. Returns whether it reached zero
// now.
bool CountDownTimer(bifPartHeadInst_s* head, float* timer) {
  if (!WordIsSet(*timer)) {
    return false;
  }
  const float left = CountDown(*timer, TickTime(head->__bifPart.owner));
  *timer = left;
  return left == 0.0f;
}

// The anim's aid and event aid set from a pair of the head's anims, the anim started, and which it is.
void PlayAnim(bifPartHeadInst_s* head, const bifPartHeadAnimPair_s* pair, int32_t animMode) {
  bifAnimSetAnimAid(&head->anim, pair->animationAid, pair->animationEventAid);
  bifAnimStart(&head->anim);
  head->animMode = animMode;
}

// The owner's model switch of the head set to state, when the model has it.
void SetModelSwitch(avatar::avatarInst_s* owner, const bifPartHeadInst_s* head, uint32_t state) {
  model::modelInst_s* model = avatar::avatarInstGetModel(owner);
  if (model == nullptr) {
    return;
  }
  const uint32_t modelSwitch = head->modelSwitches & 0xFFu;
  if (avatar::avatarModelIsSwitchPresent(model, modelSwitch) == 0) {
    return;
  }
  avatar::avatarModelSetSwitchState(owner, modelSwitch, state);
}

// The food source's partition cube: its manager's scene's.
scene::scenePartitionCube_s* FoodSourcePartition(scene::scenePinataFoodSource_s* source) {
  return app::appSceneGetPartitionCube(scene::scenePinataFoodSourceWorkspaceGetScene(scene::scenePinataFoodSourceGetManager(source)));
}

// On the host, the head's food source made edible again (its occupancy updated) or not edible (taken out).
void SetFoodSourceEdible(bifPartHeadInst_s* head, bool edible) {
  if (IsClient()) {
    return;
  }
  scene::scenePinataFoodSource_s* source = head->foodSource;
  if (source == nullptr) {
    return;
  }
  scene::scenePartitionCube_s* partition = FoodSourcePartition(source);
  uint32_t* flags = scene::scenePinataFoodSourceGetFlags(source);
  scene::scenePartitionInst_s* entry = scene::scenePinataFoodSourceGetPartition(source);
  if (edible) {
    *flags |= kFoodSourceEdible;
    scene::_scenePartitionCubeUpdateOccupancy(partition, entry);
  } else {
    *flags &= ~kFoodSourceEdible;
    scene::_scenePartitionCubeRemoveOccupancy(partition, entry, scene::scenePinataFoodSourceGetOccupancyA(source), scene::scenePinataFoodSourceGetOccupancyB(source));
  }
}

// The head's food source put in the owner's scene. Its target is the head itself, which the guest passes as any
// object.
void InsertFoodSource(avatar::avatarInst_s* owner, bifPartHeadInst_s* head) {
  scene::scenePinataFoodSourceWorkspace_s* foods = scene::scenePinataGetFoodSources(app::appSceneGetPinata(avatar::avatarInstGetScene(owner)));
  head->foodSource = scene::scenePinataFoodSourceInsert(foods, reinterpret_cast<avatar::avatarInst_s*>(head), owner, nullptr, kFoodSourceType, kFoodSourceFlag);
}

// A delay picked at random over a range (the random float times the range).
void PickDelay(float* delay, float range) {
  const float random = RandomUnit();
  *delay = random * range;
}

// The bundles of a pinata a head attracts loaded into unit, unless loaded or loading, for a usable tag.
void LoadAttractBundles(int32_t tag, asset::assetDbPackageManagerLoadUnit_s* unit) {
  if (asset::assetDbPackageManagerIsUnitLoaded(unit) != 0 || unit->isLoading != 0) {
    return;
  }
  if (support::supportPinataTagIsUsable(tag) == 0) {
    return;
  }
  char text[stats::kAidTextSize];
  uint8_t aid[kAidSize];
  stats::statsCommonGetStatsAidFromTag(tag, text);
  asset::statsCommonGetStatsAidFromTag(text, aid);
  asset::assetDbPackageManagerLoadBundlesX(aid, unit, 0, 0);
}

// What leaving the old mode does before the mode changes: the flower timers picked at random over their ranges, the
// food source made edible again, the anim unpaused.
void LeaveMode(bifPartHeadInst_s* head, int32_t oldMode, int32_t mode) {
  switch (oldMode) {
    case kHeadModeBud:
      if (mode == kHeadModeWaitToOpen) {
        PickDelay(&head->flowerOpenTimer, head->headStats.flowerOpenDelay);
      } else if (mode == kHeadModeWaitToClose) {
        PickDelay(&head->flowerClosedTimer, head->headStats.flowerClosedDelay);
      }
      break;
    case kHeadModeUnhappy:
      SetFoodSourceEdible(head, true);
      bifAnimUnPause(&head->anim);
      break;
    case kHeadModeOpen:
      if (mode == kHeadModeWaitToClose) {
        PickDelay(&head->flowerClosedTimer, head->headStats.flowerClosedDelay);
      }
      break;
    case kHeadModeClosed:
      if (mode == kHeadModeWaitToOpen) {
        PickDelay(&head->flowerOpenTimer, head->headStats.flowerOpenDelay);
      }
      break;
    case kHeadModeInedible:
      SetFoodSourceEdible(head, true);
      break;
    default:
      break;
  }
}

// Mode 3 entered: the bud's open timer picked (its time plus up to its variation share of it), the bud anim played, the
// food source put in the garden on the host, the progress taken from the anim's position (clamped to 0..1), the
// owner's perch of the head enabled, the model switch off, the attract bundles loaded and the owner told the head is
// fully grown. A head grown past the start whose anim is not the start anim stays as it is.
void EnterBud(bifPartHeadInst_s* head, avatar::avatarInst_s* owner) {
  bifPartInst_s* part = Part(head);
  if (part->progress > kGrownProgress && !AidEqual(head->anim.animationAid, head->anims.start.animationAid)) {
    return;
  }
  const float variation = head->headStats.stateTimerVariation;
  float openTime = head->headStats.budOpenDuration;
  if (variation > 0.0f) {
    const float random = RandomUnit();
    openTime += openTime * variation * random;
  }
  head->budOpenTimer = openTime;
  PlayAnim(head, &head->anims.bud, 0);
  if (!IsClient() && head->foodSource == nullptr) {
    InsertFoodSource(owner, head);
  }
  const anim::animCtrl_s* stream = MixerStream(head->anim.mixer, head->anim.animStreamId);
  float position = 0.0f;
  if (stream != nullptr) {
    position = anim::animGetPosition(&stream->state.header);
  }
  part->progress = std::min(std::max(0.0f, position), 1.0f);
  const int32_t perch = head->perchIdx;
  if (perch >= 0) {
    avatar::avatarVertexPathSetPerchDisabled(owner, static_cast<uint32_t>(perch), 0);
  }
  if (avatar::avatarInstGetTag(owner) != kTagNoModelSwitch) {
    SetModelSwitch(owner, head, 0);
  }
  bifPartHead_meLoadAttractBundles(head, part->owner);
  _bifPartInstNotifyOwnerIsFullyGrown(part);
}

// What entering the new mode does.
void EnterMode(bifPartHeadInst_s* head, avatar::avatarInst_s* owner, int32_t mode) {
  switch (mode) {
    case kHeadModeStart:
      PlayAnim(head, &head->anims.start, 3);
      PauseAnimStream(&head->anim);
      if (avatar::avatarInstGetTag(owner) != kTagNoModelSwitch) {
        SetModelSwitch(owner, head, 1);
      }
      break;
    case kHeadModeBud:
      EnterBud(head, owner);
      break;
    case kHeadModeUnhappy:
      SetFoodSourceEdible(head, false);
      PauseAnimStream(&head->anim);
      break;
    case kHeadModeWaitToOpen:
    case kHeadModeWaitToClose:
      // Retail quirk: both add 0.01 to the flower open timer; waiting to close leaves the closed timer as it was picked.
      head->flowerOpenTimer += 0.01f;
      break;
    case kHeadModeOpening:
      PlayAnim(head, &head->anims.opening, 1);
      break;
    case kHeadModeOpen: {
      bifMsg_s msg;
      MsgInit(&msg, kMsgHeadOpened);
      SendObjMessage(head->__bifPart.owner.get(), &msg);
      break;
    }
    case kHeadModeClosed:
      if (!AidEqual(head->anims.bud.animationAid, head->anim.animationAid)) {
        PlayAnim(head, &head->anims.closing, 2);
      }
      break;
    case kHeadModeSetCycle:
      avatar::animMixerSetStreamCycle(head->anim.mixer, head->anim.animStreamId, head->__bifPart.progress);
      break;
    case kHeadModeInedible:
      SetFoodSourceEdible(head, false);
      break;
    case kHeadModeReopen:
      SetModelSwitch(owner, head, 0);
      if (head->foodSource == nullptr) {
        InsertFoodSource(owner, head);
      }
      break;
    default:
      break;
  }
}

}  // namespace

// bifPartHead_meGetSize(size): the head's instance and parameter sizes (488 and 352 bytes on the guest).
void bifPartHead_meGetSize(obj::objSizeInfo_s* size) {
  size->instance = sizeof(bifPartHeadInst_s);
  size->parameters = sizeof(bifPartHeadParams_s);
}
DETIP_NATIVE(sub_822B8800, bifPartHead_meGetSize);

// bifPartHeadClassFuncGet(): the head's function table, filled on the first call.
obj::objFunc_s* bifPartHeadClassFuncGet() {
  return ClassFuncGet(HeadFuncTable(), bifPartHeadClassFuncInit);
}
DETIP_NATIVE(sub_822B8818, bifPartHeadClassFuncGet);

// bifPartHeadClassFuncInit(): the part's table with the head's slots over it (its create net sync sets the net
// module's, as the guest fills them).
void bifPartHeadClassFuncInit() {
  bifPartFunc_s* funcs = HeadFuncTable().funcs;
  bifPartClassFuncInit(funcs);
  funcs->__objFunc.getSize = bifPartHead_meGetSize;
  funcs->__objFunc.constructor = Construct;
  funcs->__objFunc.destructor = Destruct;
  funcs->__objFunc.message = Message;
  funcs->tick = bifPartHead_meInstTick;
  funcs->stateRestore = _bifPartHeadInstStateRestore;
  funcs->stateDump = _bifPartHeadInstStateDump;
  net::netSyncBifSetClassCreateNetSync(&funcs->__objFunc, 94, {net::_netSyncBifHeadPackCreate, net::_netSyncBifHeadUnpackCreate, net::_netSyncBifHeadGetCreateSize, net::_netSyncBifHeadCreateExecute}, {net::_netSyncBifDOV1HeadPackCreate, net::_netSyncBifDOV1HeadUnpackCreate, net::_netSyncBifDOV1HeadGetCreateSize, net::_netSyncBifDOV1HeadCreateExecute}, {net::_netSyncBifDOV2HeadPackCreate, net::_netSyncBifDOV2HeadUnpackCreate, net::_netSyncBifDOV2HeadGetCreateSize, net::_netSyncBifDOV1HeadCreateExecute});
}
DETIP_NATIVE(sub_822B8878, bifPartHeadClassFuncInit);

// bifPartHead_meInstConstruct(head, params, fromStream): the head's anims, aids, switches, locators and joint from the
// params; a new head also sets up its anim (asking the owner for its blend mode), clears its modes and timers, has no
// food source or branch and starts in mode 1. Returns 1.
int32_t bifPartHead_meInstConstruct(bifPartHeadInst_s* head, const bifPartHeadParams_s* params, int32_t fromStream) {
  avatar::avatarInst_s* owner = head->__bifPart.owner;
  CopyAid(head->flowerAid, params->flowerAid);
  head->anims = params->anims;
  const bifPartHeadStats_s* stats = params->headStats;
  head->headStats = *stats;
  head->flowerLocator = params->flowerLocator;
  head->seedLocator = params->seedLocator;
  head->modelSwitches = params->modelSwitches;
  head->useJointPosition = params->useJointPosition;
  head->locatorId = params->locatorId;
  head->seedTag = params->seedTag;
  head->flowerTag = params->flowerTag;
  const uint8_t* bones = db::dbModelGetBoneMap(avatar::avatarInstGetDbModel(owner));
  uint32_t joint = kNoJoint;
  if (bones != nullptr) {
    joint = bones[params->joint];
  }
  head->joint = static_cast<uint16_t>(joint & 0xFFu);
  if (fromStream != 0) {
    return 1;
  }
  bifAnim_s& anim = head->anim;
  anim.mixer = params->anim.mixer;
  anim.animStreamId = params->anim.animStreamId;
  bifAnimSetAnimAid(&anim, params->anim.animationAid, params->anim.animationEventAid);
  CopyName(anim.ownerAvatarName, params->anim.ownerAvatarName);
  CopyName(anim.animAidStem, params->anim.animAidStem);
  const float speed = params->anim.animSpeed;
  if (speed > 0.0f) {
    anim.animCycleDurationScale = speed;
  }
  anim.animCycleDurationVariation = params->anim.animCycleDurationVariation;
  head->budOpenTimer = 0.0f;
  head->flowerOpenTimer = 0.0f;
  head->flowerClosedTimer = 0.0f;
  anim.useRandomVariation = 1;
  head->foodSource = nullptr;
  head->forceOpen = 0;
  avatar::avatarInst_s* target = head->__bifPart.owner;
  anim.startAnimsOnDemand = params->anim.startAnimsOnDemand;
  bifMsg_s msg;
  MsgInit(&msg, kMsgGetBlendMode);
  SendObjMessage(target, &msg);
  head->branch = nullptr;
  head->mode = 0;
  head->prevMode = 0;
  head->perchIdx = -1;
  anim.blendMode = msg.value.u;
  bifPartHeadInstSetMode(head, kHeadModeStart);
  return 1;
}
DETIP_NATIVE(sub_822B89A8, bifPartHead_meInstConstruct);

// bifPartHead_meInstDestruct(head): its food source removed and its anim stopped.
void bifPartHead_meInstDestruct(bifPartHeadInst_s* head) {
  scene::scenePinataFoodSource_s* source = head->foodSource;
  if (source != nullptr) {
    scene::scenePinataFoodSourceRemove(source);
    head->foodSource = nullptr;
  }
  if (bifAnimIsStarted(&head->anim) != 0) {
    bifAnimStop(&head->anim);
  }
}
DETIP_NATIVE(sub_822B8C40, bifPartHead_meInstDestruct);

// bifPartHeadToggleModelSwitches(avatar, modelSwitch): the model's switch (and the next one) turned off, or switches 0
// to 4 for -1: two bits a switch in the model's switch states.
void bifPartHeadToggleModelSwitches(avatar::avatarInst_s* avatar, int32_t modelSwitch) {
  int32_t first = 0;
  int32_t last = 4;
  if (modelSwitch != -1) {
    first = modelSwitch;
    last = modelSwitch + 1;
  }
  for (int32_t index = first; index <= last; ++index) {
    model::modelInst_s* model = avatar::avatarInstGetModel(avatar);
    if (model == nullptr) {
      continue;
    }
    const uint32_t bit = (static_cast<uint32_t>(index) & 0xFFu) << 1;
    uint8_t* states = gl::glModelGetSwitchStates(model) + (bit >> 3);
    const uint32_t shift = bit & 7u;
    *states = static_cast<uint8_t>(static_cast<uint32_t>(*states) & ~(3u << shift));
  }
}
DETIP_NATIVE(sub_822BA1E0, bifPartHeadToggleModelSwitches);

// bifPartHead_meIsTimePeriodWhenFlowerClosed(head): 1 when the scene's time of day is in the head's closed hours (which
// may wrap past midnight); never for owners whose flowers never close. The owner's scene, else the active one.
uint32_t bifPartHead_meIsTimePeriodWhenFlowerClosed(const bifPartHeadInst_s* head) {
  avatar::avatarInst_s* owner = head->__bifPart.owner;
  if (avatar::avatarInstGetOwnJuice(owner)->tag == kTagNeverClosed) {
    return 0;
  }
  const float from = head->headStats.flowerClosedPeriod.start * kHoursToDays;
  const float to = head->headStats.flowerClosedPeriod.finish * kHoursToDays;
  app::appScene_s* scene = avatar::avatarInstGetScene(owner);
  if (scene == nullptr) {
    scene = app::appSceneGetActiveScene();
  }
  const float time = pinata::pinataClockStateGetSecondsOfDay(app::appSceneGetClockState(scene));
  const float end = to * kSecondsPerDay;
  const float start = from * kSecondsPerDay;
  if (start > end) {
    if (!(time < start)) {
      return 1;
    }
    return !(time < end) ? 0u : 1u;
  }
  if (time < start) {
    return 0;
  }
  return time < end ? 1u : 0u;
}
DETIP_NATIVE(sub_822BA278, bifPartHead_meIsTimePeriodWhenFlowerClosed);

// bifPartHead_meUpdateFoodSourcePosition(head): on the host, the food source moved to the head's locator (or its
// joint). Retail quirk: the joint's position flags are the word at +276 of the head (its anim's stream id), as the
// original reads it.
void bifPartHead_meUpdateFoodSourcePosition(bifPartHeadInst_s* head) {
  if (IsClient()) {
    return;
  }
  ml::mlVec position;
  avatar::avatarInst_s* owner = head->__bifPart.owner;
  if (head->useJointPosition != 0) {
    Ptr<const db::dbLocatorUnit_s> locator = nullptr;
    db::dbLocator_s* locators = avatar::avatarInstGetLocators(owner);
    if (locators != nullptr) {
      db::dbLocatorGetNextUnitWithId(locators, &locator, head->locatorId);
    }
    model::modelInst_s* model = avatar::avatarInstGetModel(owner);
    anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
    db::dbLocatorGetPosition(locator, avatar::avatarInstGetMtx(owner), pose, &position);
  } else {
    avatar::avatarAnimJointGetPositionOffset(owner, head->joint, &kOrigin, &position, head->anim.animStreamId);
  }
  scene::scenePinataFoodSource_s* source = head->foodSource;
  if (source != nullptr) {
    scene::scenePinataFoodSourceUpdate(source, &position, scene::scenePinataFoodSourceWorkspaceGetScene(scene::scenePinataFoodSourceGetManager(source)));
  }
}
DETIP_NATIVE(sub_822BA340, bifPartHead_meUpdateFoodSourcePosition);

// bifPartHead_meLoadAttractBundles(head, owner) (name proposed): the bundles of the two pinatas the head attracts loaded
// into the owner plant's second and third load units (+4928 and +5400), unless loaded or loading. (Stage 1 calls the
// second argument the garden; its one caller passes the head's owner.)
void bifPartHead_meLoadAttractBundles(const bifPartHeadInst_s* head, avatar::avatarInst_s* owner) {
  entity::entityAvatarPinataBifPlantInst_s* const plant = entity::BifPlantOf(owner);
  LoadAttractBundles(head->seedTag, &plant->loadUnits[kAttractLoadUnit].unit);
  LoadAttractBundles(head->flowerTag, &plant->loadUnits[kAttractLoadUnit + 1].unit);
}
DETIP_NATIVE(sub_822BACB8, bifPartHead_meLoadAttractBundles);

// bifPartHeadInstSetMode(head, mode): a new mode: what the old one leaves behind (its timers picked at random, the food
// source made edible, the anim unpaused), then what the new one starts.
void bifPartHeadInstSetMode(bifPartHeadInst_s* head, int32_t mode) {
  const int32_t oldMode = head->mode;
  if (oldMode == mode) {
    return;
  }
  avatar::avatarInst_s* owner = head->__bifPart.owner;
  LeaveMode(head, oldMode, mode);
  head->mode = mode;
  EnterMode(head, owner, mode);
}
DETIP_NATIVE(sub_822B9AD8, bifPartHeadInstSetMode);

// bifPartHead_meInstTick(part): the branch the head grew on found once, its fall timer counted down, then the mode's
// step: a bud opens after its timer (or waits out the closed hours), an unhappy owner wilts it until it is happy again,
// and the flower opens, closes for the closed hours and opens again as its timers and anims end.
void bifPartHead_meInstTick(bifPartInst_s* part) {
  bifPartHeadInst_s* head = AsPart<bifPartHeadInst_s>(part);
  if (head->branch == nullptr) {
    head->branch = support::supportPinataMsg_Send_GetBifBranchFromAnim(part->owner, head->flowerAid);
  }
  CountDownTimer(head, &head->willFallIfAttackedTimer);
  switch (head->mode) {
    case kHeadModeBud: {
      if (support::supportPinataMsg_Send_IsHappy(part->owner) == 0) {
        bifPartHeadInstSetMode(head, kHeadModeUnhappy);
        return;
      }
      bifPartHead_meUpdateFoodSourcePosition(head);
      if (head->budOpenTimer > 0.0f && !CountDownTimer(head, &head->budOpenTimer)) {
        return;
      }
      const bool closedHours = bifPartHead_meIsTimePeriodWhenFlowerClosed(head) != 0;
      bifPartHeadInstSetMode(head, closedHours ? kHeadModeWaitToClose : kHeadModeWaitToOpen);
      return;
    }
    case kHeadModeUnhappy:
      if (support::supportPinataMsg_Send_IsHappy(part->owner) != 0) {
        bifPartHeadInstSetMode(head, kHeadModeBud);
      }
      return;
    case kHeadModeWaitToOpen:
      bifPartHead_meUpdateFoodSourcePosition(head);
      if (CountDownTimer(head, &head->flowerOpenTimer)) {
        bifPartHeadInstSetMode(head, kHeadModeOpening);
      }
      return;
    case kHeadModeOpening:
      bifPartHead_meUpdateFoodSourcePosition(head);
      if (bifAnimIsComplete(&head->anim) != 0 && AidEqual(head->anim.animationAid, head->anims.opening.animationAid)) {
        bifPartHeadInstSetMode(head, kHeadModeOpen);
      }
      return;
    case kHeadModeOpen:
      bifPartHead_meUpdateFoodSourcePosition(head);
      if (head->forceOpen == 0 && bifPartHead_meIsTimePeriodWhenFlowerClosed(head) != 0) {
        bifPartHeadInstSetMode(head, kHeadModeWaitToClose);
      }
      return;
    case kHeadModeWaitToClose:
      bifPartHead_meUpdateFoodSourcePosition(head);
      if (CountDownTimer(head, &head->flowerClosedTimer)) {
        bifPartHeadInstSetMode(head, kHeadModeClosed);
      }
      return;
    case kHeadModeClosed:
      bifPartHead_meUpdateFoodSourcePosition(head);
      if (bifPartHead_meIsTimePeriodWhenFlowerClosed(head) == 0) {
        bifPartHeadInstSetMode(head, kHeadModeWaitToOpen);
      }
      return;
    case kHeadModeReopen:
      if (bifAnimIsComplete(&head->anim) != 0) {
        bifPartHeadInstSetMode(head, kHeadModeBud);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_822B8CA0, bifPartHead_meInstTick);

namespace {

// The messages the head answers (others go to bifPartInstMessage). Names proposed from what the head does with them;
// the message table's names in brackets.
constexpr uint32_t kMsgBegin = 163;              // its perch found by the locator it sits on (Scene_Begin)
constexpr uint32_t kMsgGetFoodSource = 269;      // bifMsgReply_s: the head's food source
constexpr uint32_t kMsgStop = 373;               // with 387 (a stunted part): stop growing, unless grown or stunted
constexpr uint32_t kMsgSetCycleMode = 374;
constexpr uint32_t kMsgCountOpen = 377;          // arg 0 heads counted, arg 1 those fully open, arg 2 open the closed
constexpr uint32_t kMsgSetCycleTime = 380;       // arg 0 the cycle time of the fifth anim
constexpr uint32_t kMsgDropSeeds = 381;          // arg 0 nonzero: the seeds the owner wants dropped
constexpr uint32_t kMsgBud = 393;
constexpr uint32_t kMsgPlayAnim = 410;           // bifMsgPlayAnim_s
constexpr uint32_t kMsgSetCycle = 414;           // arg 0 the cycle, the anim paused
constexpr uint32_t kMsgSetSpeed = 416;           // arg 0 the speed factor
constexpr uint32_t kMsgSetBudCycle = 420;        // value the cycle, pass nonzero: paused
constexpr uint32_t kMsgFoodSourceEaten = 424;    // bifMsgFoodSource_s
constexpr uint32_t kMsgBudIfNotStunted = 429;
constexpr uint32_t kMsgSetInedible = 435;        // arg 0 nonzero: inedible, else back to the mode before
constexpr uint32_t kMsgAttacked = 455;           // bifMsgAttacked_s
constexpr uint32_t kMsgKnockedOff = 467;
constexpr uint32_t kMsgHeadDropped = 378;        // sent to the owner, value: whether it was knocked off

constexpr uint32_t kLocatorIdPerch = 274;        // the locator id of the owner's perches
constexpr int32_t kAttackSeeds = 9;
constexpr uint32_t kAttackFlagDropped = 2;

constexpr float kPerchMatch = std::bit_cast<float>(0x3C23D70Bu);  // 0x821614E0: the squared distance a perch matches within
constexpr float kFallTime = 6.0f;                                  // 0x821319B0

// The perch of the owner the head's locator sits on: the first whose position is within the match distance of the
// locator's (both by the floats at +16, +32 and +48), -1 for none.
int32_t FindPerch(avatar::avatarInst_s* owner, const db::dbLocatorUnit_s* locator) {
  const ml::mlVec at = avatar::avatarLocatorGetBindPosition(locator);
  const ds::dsList_s* list = avatar::avatarInstGetPerchList(owner);
  if (list == nullptr) {
    return -1;
  }
  const uint8_t* end = list->top;
  int32_t index = 0;
  for (const uint8_t* entry = list->base; entry < end; entry += sizeof(avatar::avatarVertexPathPerch_s), ++index) {
    const ml::mlVec perch = avatar::avatarLocatorGetBindPosition(reinterpret_cast<const avatar::avatarVertexPathPerch_s*>(entry)->locator);
    const float distance = DistanceSq(perch, at);
    if (distance < kPerchMatch) {
      return index;
    }
  }
  return -1;
}

// The seeds the owner wants dropped, as a new flower head (bifPartHead_meGenerateFlowerHead) not caused by a local
// player.
void DropSeeds(bifPartHeadInst_s* head, avatar::avatarInst_s* owner) {
  int32_t seeds = 0;
  int32_t flowerHeads = 0;
  support::supportPinataMsg_Send_GetNumWantedSeeds(owner, &seeds, &flowerHeads);
  bifPartHead_meGenerateFlowerHead(head, 1, 1, seeds, flowerHeads, 0);
}

// The owner told the head dropped (message 378), whether it was knocked off in value.
void SendHeadDropped(avatar::avatarInst_s* owner, uint32_t knockedOff) {
  bifMsg_s msg;
  MsgInit(&msg, kMsgHeadDropped);
  msg.value.u = knockedOff;
  SendObjMessage(owner, &msg);
}

// Whether the head is in a mode a knock or an attack can drop it in.
bool CanDrop(const bifPartHeadInst_s* head) {
  const int32_t mode = head->mode;
  return mode == kHeadModeBud || mode == kHeadModeOpen || mode == kHeadModeClosed || mode == kHeadModeWaitToOpen || mode == kHeadModeOpening || mode == kHeadModeFifth;
}

// Whether the head is fully grown and not dropped (mode 2).
bool GrownAndUp(const bifPartHeadInst_s* head) {
  return head->__bifPart.isFullyGrown != 0 && head->mode != kHeadModeDropped;
}

}  // namespace

// bifPartHead_meInstMessage(part, msg): the head's messages: its perch, food source, growth, anim cycle and speed
// messages, the counts of open heads, and the attacks and knocks that drop it as seeds; others go to the part.
void bifPartHead_meInstMessage(bifPartInst_s* part, obj::objMsg_s* header) {
  bifPartHeadInst_s* head = AsPart<bifPartHeadInst_s>(part);
  bifMsg_s* msg = AsBifMsg(header);
  avatar::avatarInst_s* owner = part->owner;
  switch (header->id) {
    case kMsgBegin: {
      if (avatar::avatarModelLocatorGetNumUnitsWithId(owner, kLocatorIdPerch) == 0) {
        return;
      }
      const db::dbLocatorUnit_s* locator = avatar::avatarModelLocatorGetFirst(owner, head->seedLocator);
      const int32_t perch = FindPerch(owner, locator);
      head->perchIdx = perch;
      if (perch >= 0) {
        avatar::avatarVertexPathSetPerchDisabled(owner, static_cast<uint32_t>(perch), 1);
      }
      return;
    }
    case kMsgGetFoodSource:
      AsMsg<bifMsgReply_s<scene::scenePinataFoodSource_s>>(header)->reply = head->foodSource;
      return;
    case kMsgStop:
    case kMsgPartStunted:
      if (part->isFullyGrown != 0 || part->isStunted != 0) {
        return;
      }
      _bifPartInstNotifyOwnerIsStunted(part);
      bifPartHeadInstSetMode(head, kHeadModeDropped);
      return;
    case kMsgSetCycleMode:
      bifPartHeadInstSetMode(head, kHeadModeSetCycle);
      return;
    case kMsgCountOpen:
      if (!GrownAndUp(head)) {
        return;
      }
      ++msg->arg[0].u;
      if (head->mode == kHeadModeOpen && bifAnimIsComplete(&head->anim) != 0) {
        ++msg->arg[1].u;
      }
      if (msg->arg[2].i == 0 || head->mode != kHeadModeClosed) {
        return;
      }
      bifPartHeadInstSetMode(head, kHeadModeWaitToOpen);
      head->forceOpen = 1;
      return;
    case kMsgSetCycleTime:
      if (!GrownAndUp(head)) {
        return;
      }
      bifAnimSetAnimAid(&head->anim, head->anims.fifth.animationAid, head->anims.fifth.animationEventAid);
      bifAnimStart(&head->anim);
      avatar::animMixerSetStreamCycleTime(head->anim.mixer, head->anim.animStreamId, msg->arg[0].f);
      head->animMode = 4;
      bifPartHeadInstSetMode(head, kHeadModeFifth);
      return;
    case kMsgDropSeeds:
      if (msg->arg[0].i == 0 || !GrownAndUp(head)) {
        return;
      }
      DropSeeds(head, owner);
      bifPartHeadInstSetMode(head, kHeadModeDropped);
      return;
    case kMsgBud:
      bifPartHeadInstSetMode(head, kHeadModeBud);
      return;
    case kMsgPlayAnim:
      bifAnimStop(&head->anim);
      bifAnimSetAnimAid(&head->anim, AsMsg<bifMsgPlayAnim_s>(header)->aid, nullptr);
      bifAnimStart(&head->anim);
      bifPartHeadInstSetMode(head, kHeadModeReopen);
      return;
    case kMsgSetCycle:
      avatar::animMixerSetStreamCycle(head->anim.mixer, head->anim.animStreamId, msg->arg[0].f);
      if (bifAnimIsPaused(&head->anim) == 0) {
        PauseAnimStream(&head->anim);
      }
      return;
    case kMsgSetSpeed: {
      const float speed = head->anim.animCycleDurationScale;
      if (bifAnimIsStarted(&head->anim) == 0) {
        return;
      }
      if (!(speed > 0.0f)) {
        return;
      }
      const float factor = msg->arg[0].f;
      if (!(factor > 0.0f)) {
        return;
      }
      bifAnimSetAnimSpeed(&head->anim, factor * speed);
      return;
    }
    case kMsgSetBudCycle:
      bifAnimSetAnimAid(&head->anim, head->anims.bud.animationAid, head->anims.bud.animationEventAid);
      head->animMode = 0;
      if (bifAnimIsStarted(&head->anim) == 0) {
        bifAnimStart(&head->anim);
      }
      avatar::animMixerSetStreamCycle(head->anim.mixer, head->anim.animStreamId, msg->value.f);
      if (msg->pass != 0) {
        PauseAnimStream(&head->anim);
      }
      return;
    case kMsgFoodSourceEaten: {
      bifMsgFoodSource_s* eaten = AsMsg<bifMsgFoodSource_s>(header);
      if (eaten->foodSource != head->foodSource) {
        return;
      }
      head->willFallIfAttackedTimer = kFallTime;
      eaten->pass = 0;
      return;
    }
    case kMsgBudIfNotStunted:
      if (part->isStunted != 0) {
        return;
      }
      bifPartHeadInstSetMode(head, kHeadModeBud);
      return;
    case kMsgSetInedible:
      if (part->isFullyGrown == 0) {
        return;
      }
      if (msg->arg[0].i != 0) {
        head->prevMode = head->mode;
        bifPartHeadInstSetMode(head, kHeadModeInedible);
      } else {
        bifPartHeadInstSetMode(head, head->prevMode);
      }
      return;
    case kMsgAttacked: {
      if (!CanDrop(head)) {
        return;
      }
      bifMsgAttacked_s* attack = AsMsg<bifMsgAttacked_s>(header);
      if (attack->attack == kAttackSeeds) {
        attack->taken = 1;
      }
      int32_t seeds = 0;
      int32_t flowerHeads = 0;
      support::supportPinataMsg_Send_GetNumWantedSeeds(owner, &seeds, &flowerHeads);
      if (IsClient() && (attack->flags & kAttackFlagDropped) == 0) {
        return;
      }
      uint32_t byLocalPlayer = 0;
      const obj::objInst_s* attacker = attack->attacker;
      if (attacker != nullptr && IsLocal(attacker)) {
        byLocalPlayer = 1;
      }
      if (bifPartHead_meGenerateFlowerHead(head, 1, 1, seeds, flowerHeads, byLocalPlayer) != 0) {
        attack->flags |= kAttackFlagDropped;
      }
      bifPartHeadInstSetMode(head, kHeadModeDropped);
      SendHeadDropped(owner, 0);
      return;
    }
    case kMsgKnockedOff:
      if (!CanDrop(head) && !IsClient()) {
        return;
      }
      if (!(head->willFallIfAttackedTimer > 0.0f) && !IsClient()) {
        return;
      }
      DropSeeds(head, owner);
      bifPartHeadInstSetMode(head, kHeadModeDropped);
      SendHeadDropped(owner, 1);
      head->willFallIfAttackedTimer = 0.0f;
      if (live::liveSessionInstIsHosting(0) == 0) {
        return;
      }
      entity::entityAvatarPinataBifPlantNetSyncSendProjectileImpact(owner, part->uid);
      return;
    default:
      bifPartInstMessage(part, header);
      return;
  }
}
DETIP_NATIVE(sub_822B8F10, bifPartHead_meInstMessage);

namespace {

// What bifPartHead_meGenerateFlowerHead uses: the locators the owner's perches sit on, the seeds' tag class the garden
// budget counts, and the flower head avatar's start.
constexpr uint32_t kPerchLocatorId = 274;
constexpr int32_t kSeedTagClass = 28;
constexpr int32_t kFlowerWantedMode = 1;
constexpr uint32_t kFlowerFireOffParticles = 6;
constexpr uint32_t kSourceOnAvatar = 0x80000;  // the food source belongs to an avatar now, not a part (name proposed)

constexpr uint32_t kMsgGetColourDispReasons = 403;     // the owner's origin and target reasons at +4 and +8
constexpr uint32_t kMsgNotifyOwnerOfNewProduce = 418;  // value: how many

// The refusals told to the player: character 383's lines, with the species' name as their text argument.
constexpr uint32_t kRefusalCharacter = 383;
constexpr uint32_t kLineNoRoom = 216;
constexpr uint32_t kLineNoRoomForSeeds = 218;  // reason 2 (the kind's count limit), for seeds only
constexpr uint32_t kLineNoMemory = 220;        // reasons 1 (memory) and 4 (the garden's count)
constexpr uint32_t kLineTooManyGates = 222;    // reason 5
constexpr uint32_t kNone = 0xFFFFFFFFu;

// The class the garden budget counts a flower head as (FlowerHead).
constexpr int32_t kClassFlowerHead = 16;

// An avatar's stats data (its own juice's stats unit at +2468), null without a unit.
const stats::statsCommon_s* AvatarStats(avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar::avatarInstGetOwnJuice(avatar)->statsUnit;
  return unit != nullptr ? unit->common.get() : nullptr;
}

// Whether the garden budget takes a new flower head of tag: the original inlines gardenBudgetGetIsTagAvailable for it
// here (budget::CheckTag runs its rules). garden::kBudgetAccepted, else the reason it was refused (recorded).
int32_t CheckFlowerHeadBudget(int32_t tag) {
  if (budget::CheckTag(tag, kClassFlowerHead, budget::CheckFrom::kTagAvailable) != 0) {
    return garden::kBudgetAccepted;
  }
  return static_cast<int32_t>(garden::gardenBudgetGetRefusedReason());
}

// The line a refusal is told with: by the reason (1 to 10), the line for reason 2 given; 0 for the other reasons.
uint32_t RefusalLine(uint32_t reason, uint32_t lineForKindLimit) {
  switch (reason) {
    case 1:
    case 4:
      return kLineNoMemory;
    case 5:
      return kLineTooManyGates;
    case 2:
      return lineForKindLimit;
    case 3:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
      return kLineNoRoom;
    default:
      return 0;
  }
}

// A refusal told to the player: the line with the localised name of tag's species as its text argument. The original
// drops the stats unit's use count with no unit too (at guest address 8); natively only a unit's.
void SendRefusal(int32_t tag, uint32_t line) {
  // The original inlines uiLocTextArgListInit here; its blocks are the ui module's, sized by it in 64 bit mode.
  ui::uiLocTextArgList_s* args = ui::uiLocTextArgListInit();
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  const char16_t* name = pinataobj::pinataobjGetLocNameOfStats(unit != nullptr ? unit->common.get() : nullptr);
  if (unit != nullptr) {
    --unit->refCount;
  }
  const int32_t length = xapi::lstrlenW(name);
  ui::uiLocTextArgListAddTextArg(args, name, static_cast<uint32_t>(length) + 1);
  game::gameEventSendCharacterFromTableEx(kRefusalCharacter, line, kNone, 0, 0, 0, 0, 0, args, 0, 0, 0, 0, kNone, 0, kNone);
  ui::uiLocTextArgListRelease(args);
}

// The head's food source handed to the new flower head (its owner and avatar, flagged as an avatar's) and taken out of
// its partition cube, not edible; the head keeps none.
void HandOverFoodSource(bifPartHeadInst_s* head, avatar::avatarInst_s* flower) {
  scene::scenePinataFoodSource_s* source = head->foodSource;
  if (source == nullptr) {
    return;
  }
  *entity::entityAvatarPinataFlowerHeadGetFoodSource(flower) = source;
  const uint32_t flags = *scene::scenePinataFoodSourceGetFlags(source) | kSourceOnAvatar;
  *scene::scenePinataFoodSourceGetOwner(source) = flower;
  *scene::scenePinataFoodSourceGetAvatar(source) = flower;
  *scene::scenePinataFoodSourceGetFlags(source) = flags;
  scene::scenePinataFoodSource_s* handed = *entity::entityAvatarPinataFlowerHeadGetFoodSource(flower);
  scene::scenePartitionCube_s* partition = FoodSourcePartition(handed);
  uint32_t* now = scene::scenePinataFoodSourceGetFlags(handed);
  *now &= ~kFoodSourceEdible;
  scene::_scenePartitionCubeRemoveOccupancy(partition, scene::scenePinataFoodSourceGetPartition(handed), scene::scenePinataFoodSourceGetOccupancyA(handed), scene::scenePinataFoodSourceGetOccupancyB(handed));
  head->foodSource = nullptr;
}

// The flower head avatar created at the head's locator (the budget took it): the owner's perch disabled, its colour
// displacement made from the owner's reasons, its timer from its stats, the head's food source handed over, the
// owner's special ability, and its speed from the owner towards the seeds' locator.
void CreateFlowerHead(bifPartHeadInst_s* head, avatar::avatarInst_s* owner, const ml::mlVec* pos, const ml::mlRot_s* rot, const ml::mlVec* seedPos) {
  avatar::avatarInst_s* flower = spawn::spawn_supportPinataCreateGeneral(avatar::avatarInstGetScene(head->__bifPart.owner), pos, rot, 1.0f, head->flowerTag, 1.0f, 0u);
  if (avatar::avatarModelLocatorGetNumUnitsWithId(owner, kPerchLocatorId) != 0) {
    avatar::avatarVertexPathSetPerchDisabled(owner, static_cast<uint32_t>(head->perchIdx), 1);
  }
  bifMsg_s reasons;
  MsgInit(&reasons, kMsgGetColourDispReasons);
  SendObjMessage(head->__bifPart.owner.get(), &reasons);
  *entity::entityAvatarPinataFlowerHeadGetColourDisp(flower) = bifColourDispCreate(flower, stats::statsAvatarFlowerHeadGetColourDispSpec(AvatarStats(flower)), reasons.value.u, reasons.pass);
  float* timer = entity::entityAvatarPinataFlowerHeadGetTimer(flower);
  *timer = stats::statsAvatarFlowerHeadGetTimer(AvatarStats(flower));
  HandOverFoodSource(head, flower);
  *entity::entityAvatarPinataFlowerHeadGetSpecialAbility(flower) = *avatar::avatarInstGetBifPlantSpecialAbility(owner);
  ml::mlVec ownerPos;
  avatar::avatarPosGet(owner, &ownerPos);
  *entity::entityAvatarPinataFlowerHeadGetWantedMode(flower) = kFlowerWantedMode;
  ml::mlVec* speed = entity::entityAvatarPinataFlowerHeadGetSpeed(flower);
  *speed = *seedPos - ownerPos;
  *entity::entityAvatarPinataFlowerHeadGetFireOffParticles(flower) = kFlowerFireOffParticles;
  if (*timer == 0.0f) {
    const stats::statsManagerUnit_s* unit = avatar::avatarInstGetOwnJuice(flower)->statsUnit;
    if (unit != nullptr) {
      const float fromStats = stats::statsAvatarFlowerHeadGetTimer(unit->common);
      *entity::entityAvatarPinataFlowerHeadGetNotifyAnimalsOnRest(flower) = 0;
      *timer = fromStats;
      return;
    }
    // Retail quirk: without stats the timer is read at guest address 892, as the original does.
    *timer = stats::statsAvatarFlowerHeadGetTimer(nullptr);
  }
  *entity::entityAvatarPinataFlowerHeadGetNotifyAnimalsOnRest(flower) = 0;
}

// The head's seeds dropped from the flower head's position towards the seeds' locator when the garden has room for the
// species (the owner told how many were produced), else the refusal told when a local player caused it.
void DropFlowerHeadSeeds(bifPartHeadInst_s* head, avatar::avatarInst_s* owner, const ml::mlVec* pos, const ml::mlVec* seedPos, int32_t numSeeds, uint32_t byLocalPlayer) {
  if (garden::gardenBudgetGetIsTagAvailable(head->seedTag, kSeedTagClass) != 0) {
    support::supportPinataAvatarSeedGenerateSeeds(head->__bifPart.owner, head->seedTag, pos, seedPos, static_cast<uint32_t>(numSeeds));
    bifMsg_s produce;
    MsgInit(&produce, kMsgNotifyOwnerOfNewProduce);
    produce.value.i = numSeeds;
    SendObjMessage(owner, &produce);
    return;
  }
  if (byLocalPlayer == 0) {
    return;
  }
  SendRefusal(head->seedTag, RefusalLine(garden::gardenBudgetGetRefusedReason(), kLineNoRoomForSeeds));
}

}  // namespace

// bifPartHead_meGenerateFlowerHead(head, setFadeTimer, generateSeed, numSeeds, numFlowerHeads, byLocalPlayer): on a box
// that is not a client, a flower head avatar comes off the head's locator when the garden budget takes it (when it does
// not, a local player is told why), and its seeds drop; on a client, or with no flower heads to make, the head's food
// source is removed instead. Then the owner's model switch of the head is turned on when the model has it: 1, else 0.
// (setFadeTimer and generateSeed are not read in the retail build.)
uint32_t bifPartHead_meGenerateFlowerHead(bifPartHeadInst_s* head, [[maybe_unused]] uint32_t setFadeTimer, [[maybe_unused]] uint32_t generateSeed, int32_t numSeeds, int32_t numFlowerHeads, uint32_t byLocalPlayer) {
  avatar::avatarInst_s* owner = head->__bifPart.owner;
  if (!IsClient() && numFlowerHeads > 0) {
    const db::dbLocatorUnit_s* flowerLocator = avatar::avatarModelLocatorGetFirst(owner, head->flowerLocator);
    const db::dbLocatorUnit_s* seedLocator = avatar::avatarModelLocatorGetFirst(owner, head->seedLocator);
    ml::mlVec pos;
    ml::mlRot_s rot;
    ml::mlVec seedPos;
    avatar::avatarModelLocatorGetPosition(owner, flowerLocator, &pos);
    avatar::avatarModelLocatorGetRotation(owner, flowerLocator, &rot);
    avatar::avatarModelLocatorGetPosition(owner, seedLocator, &seedPos);
    const int32_t verdict = CheckFlowerHeadBudget(head->flowerTag);
    if (verdict == garden::kBudgetAccepted) {
      CreateFlowerHead(head, owner, &pos, &rot, &seedPos);
    } else if (byLocalPlayer != 0) {
      SendRefusal(head->flowerTag, RefusalLine(static_cast<uint32_t>(verdict), kLineNoRoom));
    }
    if (numSeeds > 0) {
      DropFlowerHeadSeeds(head, owner, &pos, &seedPos, numSeeds, byLocalPlayer);
    }
  } else {
    scene::scenePinataFoodSource_s* source = head->foodSource;
    if (source != nullptr) {
      scene::scenePinataFoodSourceRemove(source);
      head->foodSource = nullptr;
    }
  }
  model::modelInst_s* model = avatar::avatarInstGetModel(owner);
  if (model == nullptr) {
    return 0;
  }
  const uint32_t modelSwitch = head->modelSwitches & 0xFFu;
  if (avatar::avatarModelIsSwitchPresent(model, modelSwitch) == 0) {
    return 0;
  }
  avatar::avatarModelSetSwitchState(owner, modelSwitch, 1);
  return 1;
}
DETIP_NATIVE(sub_822BA420, bifPartHead_meGenerateFlowerHead);

// bifPartHeadInst_Serialise(stream, head): a head (488 bytes): forceOpen, its anim, animMode, mode and prevMode (their
// results not kept), the three timers, its food source (by its index among the owner's scene's food sources), its
// perch and the fall timer. Always 1.
int32_t bifPartHeadInst_Serialise(serialise::serialiseStream_s* stream, bifPartHeadInst_s* head) {
  using namespace serialise;
  scene::scenePinataFoodSourceWorkspace_s* sources = &head->__bifPart.owner->scene->game->foodSource;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(bifPartHeadInst_s)));
  RWBool(stream, &head->forceOpen, "forceOpen");
  RWStructure(stream, &head->anim, "anim", kNodeBifAnim, 1, bifAnim_Serialise);
  RWIntLeaveSuccess(stream, &head->animMode, "animMode");
  RWIntLeaveSuccess(stream, &head->mode, "mode");
  RWIntLeaveSuccess(stream, &head->prevMode, "prevMode");
  RWFloat(stream, &head->budOpenTimer, "budOpenTimer");
  RWFloat(stream, &head->flowerOpenTimer, "flowerOpenTimer");
  RWFloat(stream, &head->flowerClosedTimer, "flowerClosedTimer");
  entity::food_serialise::SerialiseFoodSource(stream, &head->foodSource, sources, "foodSource");
  RWInt(stream, &head->perchIdx, "perchIdx");
  RWFloat(stream, &head->willFallIfAttackedTimer, "willFallIfAttackedTimer");
  return 1;
}
DETIP_NATIVE(sub_822BAD90, bifPartHeadInst_Serialise);

}  // namespace detip::native::bif
