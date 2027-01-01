// entity_avatar_pinata_fruit, native: the fruit growing on its tree: its construction, its end, being squashed, the
// food source it is, resting on the floor, attaching to its tree, its abilities, its save and its mode changes (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit.cpp).

#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/bif/bif_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_food_serialise.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_world.h"
#include "ml/ml_constants.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using namespace produce;

constexpr int32_t kDefIdFruit = 28;

constexpr float kSmallBonus = 0.1f;                                   // 0x8215C720: the value bonus of health 3
constexpr float kFallAlpha = std::bit_cast<float>(0x3ECCCCCDu);       // 0x820C9F6C: 0.4 while it falls from its tree
constexpr float kNotLocalDelay = 20000.0f;                            // 0x8215C728
constexpr float kFullGardenRot = 0.25f;                               // 0x8212F904
constexpr float kFullGardenRest = 0.75f;                              // 0x8212BF74
constexpr float kFallGravity = -250.0f;                               // 0x821618E0
constexpr float kDropLevel = 0.5f;                                    // 0x820CC70C
constexpr float kDropPitchRange = std::bit_cast<float>(0xBEB2B8C2u);  // 0x82161D30: -20 degrees

constexpr int32_t kFoodSourceKind = 0;
constexpr uint32_t kSurfaceMaskSolid = 4;
constexpr uint32_t kColourRipe = 2;
constexpr uint32_t kColourTarget = 1;
constexpr int32_t kCalloutRipe = 127;
constexpr int32_t kCalloutFell = 70;
constexpr uint32_t kGameEventRipe = 14;
constexpr uint32_t kSpaceFruit = 17;  // SpaceCheck2's kind for fruit
constexpr uint32_t kMsgAttachToTree = 427;
constexpr uint32_t kMsgAttachedToTree = 426;
constexpr uint32_t kLandingSent = 1u;   // the juice's landing flags (+0x324): the host placed it
constexpr uint32_t kLandingStill = 2u;  // it stops sideways on landing

// The juice's landing flags (+0x324; as the vegetable reads them).
uint32_t& LandingFlags(pinatajuice::pinatajuiceInst_s* juice) {
  return juice->speechevents.unknown_1C[1];
}

// The juice's health for the fruit's health.
void SetJuiceSize(avatarInst_s* fruit, int32_t health) {
  JuiceOf(fruit)->health = FruitJuiceSize(health);
}

// The juice's value bonus for the fruit's health: the stats' bonus for health 2, 0.1 for health 3, else 1. (Without
// stats the original reads the bonus from guest address 880; a native fruit has its stats.)
void SetValueBonus(avatarInst_s* fruit) {
  float bonus = 1.0f;
  const int32_t health = FruitOf(fruit)->health;
  if (health == kFruitHealthRotten) {
    bonus = FruitStats(fruit)->oldAgeScale;
  } else if (health == kFruitHealthExploded) {
    bonus = kSmallBonus;
  }
  pinatajuice::pinatajuiceSetValueMultiplier(JuiceOf(fruit), 0, bonus);
}

// The food source the fruit is in the scene (kind 0).
scene::scenePinataFoodSource_s* InsertFoodSource(avatarInst_s* fruit, app::appScene_s* scene) {
  return scene::scenePinataFoodSourceInsert(FoodSources(scene), fruit, fruit, nullptr, kFoodSourceKind, 1);
}

// A timer for a fruit that is not this box's: 20000 more, so that only its owner acts on it.
void DelayUnlessOwned(avatarInst_s* fruit) {
  if (!IsLocal(fruit)) {
    entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
    part->timer += kNotLocalDelay;
  }
}

// A timer from the stats, scaled by `full` when the garden has no room for more fruit.
void SetTimerForGarden(avatarInst_s* fruit, float time, float full) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  part->timer = time;
  if (garden::SpaceCheck2(kSpaceFruit) != 0) {
    part->timer *= full;
  }
  DelayUnlessOwned(fruit);
}

// What leaving a mode undoes, and whether the next mode starts its timers: set after modes 1, 3, 4, 5, 8, 10 and 11,
// cleared after 2, 9, 14 and 15, left after the others.
void LeaveMode(avatarInst_s* fruit, int32_t mode) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  switch (mode) {
    case kFruitModeGrow:
    case kFruitModeRipe:
    case kFruitModeRot:
    case kFruitModeDie:
    case kFruitModeRest:
      part->shouldStartTimer = 1;
      break;
    case kFruitModePause:
      JuiceOf(fruit)->colour.persistentAlphaScalar = 1.0f;
      part->shouldStartTimer = 0;
      break;
    case kFruitModeFall: {
      // Falling: stood upright (its yaw kept) and its food source moved to it (back in its cube on the host).
      ml::mlRot_s rot;
      avatar::avatarRotGetPYR(fruit, &rot);
      if (!(rot.p == 0.0f) || !(rot.r == 0.0f)) {
        rot.p = 0.0f;
        rot.r = 0.0f;
        avatar::avatarRotSetPYR(fruit, &rot);
        avatar::avatarMtxBuild(fruit);
      }
      scene::scenePinataFoodSource_s* source = part->foodSource;
      if (source == nullptr) {
        break;
      }
      if (!IsClient()) {
        SourceBackInCube(source);
      }
      ml::mlVec pos;
      avatar::avatarPosGet(fruit, &pos);
      scene::scenePinataFoodSource_s* now = part->foodSource;
      scene::scenePinataFoodSourceUpdate(now, &pos, now->manager->scene);
      break;
    }
    case kFruitModeSelectedByCursor:
      part->shouldStartTimer = 0;
      break;
    case kFruitModeOwned:
      support::supportPinataAvatarSetupAvailability(fruit, 1);
      part->shouldStartTimer = 1;
      break;
    case kFruitModeSquashed: {
      const int32_t state = part->squashEffect.mode;
      if (state == support::kSquashModeIntoCore || state == support::kSquashModeLoopCore || state == support::kSquashModeOutOfCore) {
        support::supportPinataAvatarSquashUndoSquash(&part->squashEffect, fruit);
      }
      part->shouldStartTimer = 1;
      break;
    }
    case kFruitModeMarkedForSale:
    case kFruitModeMarkedForPacking: {
      scene::scenePinataFoodSource_s* source = part->foodSource;
      if (source != nullptr) {
        SourceBackInCube(source);
      }
      JuiceOf(fruit)->colour.persistentAlphaScalar = 1.0f;
      part->shouldStartTimer = 0;
      break;
    }
    default:
      break;
  }
}

// Mode 6, falling: it hits and is hit by everything; a fruit still on its tree's produce point leaves it, pushed from
// the point's first locator outwards at the stats' drop speed (straight away from it when it hangs mostly level, else
// at a random yaw and a random pitch of up to 20 degrees, scaled by its height scale). Its food source is taken off its
// cube.
void DropFromTree(avatarInst_s* fruit) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  fruit->_hit.hitMask = kSurfaceMaskSolid;
  fruit->_deflect.surfaceMask = kSurfaceMaskSolid;
  if (part->producePoints.get() != nullptr) {
    avatar::avatarAttachDetachLocatorFromParent(fruit);
    support::supportPinataAvatarProducePointOneRemoved(part->producePoints, fruit);
    part->producePoints = nullptr;
    ml::mlVec pos;
    ml::mlVec locatorPos;
    avatar::avatarPosGet(fruit, &pos);
    const db::dbLocatorUnit_s* locator = avatar::avatarModelLocatorGetFirst(fruit, 1);
    avatar::avatarModelLocatorGetPosition(fruit, locator, &locatorPos);
    pos = locatorPos - pos;
    const float speed = FruitStats(fruit)->velocityScale;
    // blt: a NaN takes the push along the locator.
    if (LengthXZ(pos) < Length(pos) * kDropLevel) {
      const float scale = fruit->scale.z;
      const float push = speed * -1.0f;
      uint32_t* seed = ml::mlRndGetGlobalPtr();
      const float yawRoll = ml::mlRndInstStepOneToTwo(seed);
      pos = {};
      const float yaw = (yawRoll - 1.0f) * ml::kTwoPi - ml::kPi;
      const float pitchRoll = ml::mlRndInstStepOneToTwo(seed);
      const float pitch = (pitchRoll - 1.0f) * kDropPitchRange - ml::kQuarterPi;
      ml::mlVecFromPitchYawRad(&pos, pitch, yaw, scale * push);
    } else {
      ml::mlVecMeSetLength(&pos, speed * -1.0f);
    }
    avatar_support::PinataAvatarOf(fruit)->velocity = pos;
  }
  scene::scenePinataFoodSource_s* source = part->foodSource;
  if (source != nullptr && SourceInCube(source)) {
    SourceOffCube(source);
  }
}

}  // namespace

// _entityAvatarPinataFruitInstDestruct(fruit): the fruit's produce point, food source, eat state and its owner's
// patch up task let go.
void _entityAvatarPinataFruitInstDestruct(avatarInst_s* fruit) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  if (part->producePoints.get() != nullptr) {
    support::supportPinataAvatarProducePointOneRemoved(part->producePoints, fruit);
    part->producePoints = nullptr;
  }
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
}
DETIP_NATIVE(sub_82343250, _entityAvatarPinataFruitInstDestruct);

// _entityAvatarPinataFruitUnSquash(fruit): a squashed fruit takes its mode back, its squash going; it collides again
// and has its abilities (by whether it is growing and whether it is ripe). (The original passes no avatar to the
// squash's set mode.)
void _entityAvatarPinataFruitUnSquash(avatarInst_s* fruit) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  if (part->mode != kFruitModeSquashed) {
    return;
  }
  part->mode = part->prevMode;
  support::supportPinataAvatarSquash_meSetMode(nullptr, &part->squashEffect, support::kSquashModeStart);
  fruit->_deflect.surfaceMask = kSurfaceMaskSolid;
  const int32_t maturity = part->maturity;
  const uint32_t notGrowing = maturity != kFruitMaturityGrowing ? 1u : 0u;
  const uint32_t ripe = maturity == kFruitMaturityRipe ? 1u : 0u;
  meSetFruitAbilities(fruit, notGrowing, ripe, notGrowing);
}
DETIP_NATIVE(sub_82343E50, _entityAvatarPinataFruitUnSquash);

// entityAvatarPinataFruitCreateFoodSource(fruit, scene): the fruit becomes one of the scene's food sources (kind 0),
// unless it is one. (Stage 1 runs it in the original's frame for a stale stack byte scenePinataFoodSourceUpdate copies;
// the native food source has no such byte.)
void entityAvatarPinataFruitCreateFoodSource(avatarInst_s* fruit, app::appScene_s* scene) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  if (part->foodSource.get() != nullptr) {
    return;
  }
  part->foodSource = InsertFoodSource(fruit, scene);
}
DETIP_NATIVE(sub_82343ED0, entityAvatarPinataFruitCreateFoodSource);

// entityAvatarPinataFruit_meRestOnFloor(fruit, velocity, fell, notify, scene): the fruit lies on the floor of the
// scene: its wanted mode rest (falling first, to rest, when it fell), a food source, ripe and mature, moving at the
// velocity when given, and whether it tells the animals when it rests.
void entityAvatarPinataFruit_meRestOnFloor(avatarInst_s* fruit, const ml::mlVec* velocity, uint32_t a, uint32_t b, app::appScene_s* scene) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  if (a != 0) {
    part->nextWantedMode = kFruitModeRest;
    part->wantedMode = kFruitModeFall;
  } else {
    part->wantedMode = kFruitModeRest;
  }
  if (part->foodSource.get() == nullptr) {
    part->foodSource = InsertFoodSource(fruit, scene);
  }
  part->maturity = kFruitMaturityRipe;
  fruit->_pinata.isMature = 1;
  pinataavatar::pinataavatarInstSetMature(fruit, 1);
  if (velocity != nullptr) {
    avatar_support::PinataAvatarOf(fruit)->velocity = *velocity;
  }
  part->shouldNotifyAnimalsOnRest = b;
}
DETIP_NATIVE(sub_82343F28, entityAvatarPinataFruit_meRestOnFloor);

// _entityAvatarPinataFruitInstConstruct(fruit, params, loading): a new fruit (not loading) starts in mode 0, health 1
// (its juice sized and its value bonus set for it), growing, its final scale its height scale, not mature; every fruit
// gets its juice's place here and set XZ calls, its squash effect and its harvest wobble's asset. Returns 1.
uint32_t _entityAvatarPinataFruitInstConstruct(avatarInst_s* fruit, const obj::objParams_s* params, int32_t loading) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  const entityAvatarPinataFruitParams_s* own = FruitParamsOf(params);
  if (loading == 0) {
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(fruit);
    part->mode = 0;
    part->wantedMode = 0;
    part->health = kFruitHealthGood;
    part->finalScale = fruit->scale.z;
    part->timer = 0.0f;
    part->scaleStep = 0.0f;
    juice->health = FruitJuiceSize(kFruitHealthGood);
    part->maturity = kFruitMaturityGrowing;
    part->shouldStartTimer = 1;
    part->waitingForTree = 0;
    fruit->_pinata.isMature = 0;
    pinataavatar::pinataavatarInstSetMature(fruit, 0);
    pinataavatar::pinataavatarSetYOffset(fruit);
    SetValueBonus(fruit);
  }
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(fruit);
  if (juice != nullptr) {
    pinatajuice::pinatajuiceInstSetPlaceHere(juice, vegetable::ReturnOne);
    pinatajuice::pinatajuiceInstSetOnSetXZ(juice, support::supportPinataAvatarPosRePosOnDiggSurfByVolume);
  }
  support::supportPinataAvatarSquashInitSquashEffect(fruit, &part->squashEffect, own->squashAsset);
  libcmt::strncpy_s(part->harvestData.wobbleAsset, kFruitAssetTextSize, own->wobbleAsset, kFruitAssetTextSize - 1);
  return 1;
}
DETIP_NATIVE(sub_823430F0, _entityAvatarPinataFruitInstConstruct);

// entityAvatarPinataFruitAttachToTreeCallback(tree, id, fruit): the fruit's tree found: the tree asked (message 427)
// for the producer of the fruit's produce point, whose first slot's avatar is made to drop; the fruit placed at the
// origin unturned and given to the tree (message 426) at its produce point, and no longer waiting.
void entityAvatarPinataFruitAttachToTreeCallback(avatarInst_s* tree, [[maybe_unused]] const obj::gameIdComplete_s* id, void* user) {
  constexpr uint32_t kAll = 0xFFFFFFFFu;
  auto* fruit = static_cast<avatarInst_s*>(user);
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  bif::bifMsgProducer_s ask{};
  obj::objMsgInit(&ask.header, kMsgAttachToTree);
  ask.uid = static_cast<uint32_t>(part->treePoint);
  ask.value = kAll;
  ask.pass = 1;
  ask.growthStage = kAll;
  ask.item = nullptr;
  obj::objInstSendMsg(avatar_support::AsObj(tree), &ask.header);
  // Retail quirk: the slot's avatar is read through the answer even when there is none (guest address 520); a native
  // read without an answer is skipped.
  const auto* producer = static_cast<const support::supportPinataAvatarProducePoint_s*>(ask.item.get());
  if (producer != nullptr) {
    avatarInst_s* slotted = producer->points[0].avatar;
    if (slotted != nullptr) {
      support::supportPinataMsg_Send_ForceDropFruitAvatarFromSlot(slotted);
    }
  }
  const ml::mlVec origin{};
  avatar::avatarPosSet(fruit, &origin);
  const ml::mlRot_s unturned{};
  avatar::avatarRotSetPYR(fruit, &unturned);
  avatar::avatarMtxBuild(fruit);
  bif::bifMsgProducer_s give{};
  obj::objMsgInit(&give.header, kMsgAttachedToTree);
  give.item = fruit;
  give.uid = static_cast<uint32_t>(part->treePoint);
  give.value = kAll;
  give.pass = 1;
  give.growthStage = kAll;
  obj::objInstSendMsg(avatar_support::AsObj(tree), &give.header);
  avatar::avatarMtxBuild(fruit);
  part->waitingForTree = 0;
}
DETIP_NATIVE(sub_82343D58, entityAvatarPinataFruitAttachToTreeCallback);

// meSetFruitAbilities(fruit, handling, ripe, extra): the handling abilities (3, 4, 10, 9, 122, 5, 6, 55 and 56) set to
// `handling`, the ripe ones (155, 157, 158 and 159) to `ripe`, and ability 2 when either `handling` or `extra` is set.
void meSetFruitAbilities(avatarInst_s* fruit, uint32_t handling, uint32_t ripe, uint32_t extra) {
  for (const uint32_t ability : {3u, 4u, 10u, 9u, 122u, 5u, 6u, 55u, 56u}) {
    support::supportPinataMsg_Send_AbilityModify(fruit, ability, handling);
  }
  for (const uint32_t ability : {155u, 157u, 158u, 159u}) {
    support::supportPinataMsg_Send_AbilityModify(fruit, ability, ripe);
  }
  support::supportPinataMsg_Send_AbilityModify(fruit, 2, (handling != 0 || extra != 0) ? 1u : 0u);
}
DETIP_NATIVE(sub_82343FD8, meSetFruitAbilities);

// entityAvatarPinataFruitInst_Serialise(stream, fruit): foodSource, scaleCycle, finalScale, mode, prevMode, wantedMode,
// nextWantedMode, timer, producePoints, peakHeight, peakPitch, peakRoll, health, scaleStep, maturity, squashEffect,
// eatData, harvestData, willFallIfAttackedTimer, shouldStartTimer, colourDisplacementTimer, shouldNotifyAnimalsOnRest
// and haveSentLiveMatureMsg.
int32_t entityAvatarPinataFruitInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* fruit) {
  using namespace serialise;
  constexpr uint32_t kNodeSquashEffect = 0xFFFFB400u;  // -19456 as the original passes it
  constexpr uint32_t kNodeEatData = 0xFFFFB3F9u;       // -19463
  constexpr uint32_t kNodeHarvest = 0xFFFFB3FCu;       // -19460
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  scene::scenePinataFoodSourceWorkspace_s* sources = FoodSources(fruit->scene);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataFruitInst_s>());
  food_serialise::SerialiseFoodSource(stream, &part->foodSource, sources, "foodSource");
  RWFloat(stream, &part->scaleCycle, "scaleCycle");
  RWFloat(stream, &part->finalScale, "finalScale");
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  RWIntLeaveSuccess(stream, &part->prevMode, "prevMode");
  RWIntLeaveSuccess(stream, &part->wantedMode, "wantedMode");
  RWIntLeaveSuccess(stream, &part->nextWantedMode, "nextWantedMode");
  RWFloat(stream, &part->timer, "timer");
  RWPointer(stream, &part->producePoints, "producePoints");
  RWFloat(stream, &part->peakHeight, "peakHeight");
  RWFloat(stream, &part->peakPitch, "peakPitch");
  RWFloat(stream, &part->peakRoll, "peakRoll");
  RWIntLeaveSuccess(stream, &part->health, "health");
  RWFloat(stream, &part->scaleStep, "scaleStep");
  RWIntLeaveSuccess(stream, &part->maturity, "maturity");
  RWStructure(stream, &part->squashEffect, "squashEffect", kNodeSquashEffect, 1, support::supportPinataAvatarSquashScaleEffect_Serialise);
  RWStructure(stream, &part->eatData, "eatData", kNodeEatData, 1, support::supportPinataAvatarEatData_Serialise);
  RWStructure(stream, &part->harvestData, "harvestData", kNodeHarvest, 1, support::supportPinataAvatarHarvest_Serialise);
  RWFloat(stream, &part->willFallIfAttackedTimer, "willFallIfAttackedTimer");
  RWBool(stream, &part->shouldStartTimer, "shouldStartTimer");
  RWFloat(stream, &part->colourDisplacementTimer, "colourDisplacementTimer");
  RWBool(stream, &part->shouldNotifyAnimalsOnRest, "shouldNotifyAnimalsOnRest");
  RWBool(stream, &part->haveSentLiveMatureMsg, "haveSentLiveMatureMsg");
  return 1;
}
DETIP_NATIVE(sub_823440F0, entityAvatarPinataFruitInst_Serialise);

// _entityAvatarPinataFruitSetMode(fruit, mode): the fruit changes mode (nothing when it is in it already). What the old
// mode set up is undone (LeaveMode), then the new one starts, and most end by setting the fruit's abilities:
//   1 growing: health 1, its colour displaced and timed.   2 paused: its juice drawn at 0.4.
//   3 ripe: a ripe timer, a food source, mature; game event 14 and its journal entry unlocked.
//   4 rotting: a rot timer, its emitters released, callout 127, health 2 and its value bonus.
//   5 dying: exploded, health 3.   6 falling (DropFromTree).   7 landing: landed in its next wanted mode (6 taken as
//   8) once its fall speed is below what gravity adds this frame, else falling again; callout 70 either way.
//   8 resting: still, its rest timer, and the animals told once if it was dropped.   9 off its cube.
//   10 and 13 unavailable.   11 squashed: unsquashed when the squash effect is done.   12 eaten.   14 and 15 off its
//   cube.   16 exploded.
// (The original returns its last call's leftover r3, which the message handlers pass on and no sender reads.)
void _entityAvatarPinataFruitSetMode(avatarInst_s* fruit, int32_t mode) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  const stats::statsAvatarFruit_s* stats = FruitStats(fruit);
  if (part->mode == mode) {
    return;
  }
  LeaveMode(fruit, part->mode);
  part->mode = mode;
  uint32_t handling = 1;
  uint32_t ripe = 1;
  uint32_t extra = 1;
  const bool startTimer = part->shouldStartTimer != 0;
  switch (mode) {
    case kFruitModeGrow:
      if (startTimer) {
        part->health = kFruitHealthGood;
        SetJuiceSize(fruit, kFruitHealthGood);
        part->maturity = kFruitMaturityGrowing;
        fruit->_hit.hitMask = 0;
        fruit->_deflect.surfaceMask = 0;
        model::modelInst_s* model = fruit->_model.draw;
        if (model != nullptr) {
          gl::glModelSetColourDisplacementInBaseTargetFormat(model, kColourRipe, kColourTarget, 1.0f);
        }
        part->colourDisplacementTimer = stats->timers.ripenTime;
      }
      handling = ripe = extra = 0;
      break;
    case kFruitModePause:
      JuiceOf(fruit)->colour.persistentAlphaScalar = kFallAlpha;
      handling = ripe = extra = 0;
      break;
    case kFruitModeRipe: {
      if (startTimer) {
        if (part->health != kFruitHealthGood) {
          part->health = kFruitHealthGood;
          SetJuiceSize(fruit, kFruitHealthGood);
        }
        if (part->foodSource.get() == nullptr) {
          entityAvatarPinataFruitCreateFoodSource(fruit, fruit->scene);
        }
        uint32_t* seed = ml::mlRndGetGlobalPtr();
        const float low = stats->timers.matureVariation.x;
        const float range = stats->timers.matureVariation.y - low;
        const float roll = ml::mlRndInstStepOneToTwo(seed);
        part->timer = low + range * (roll - 1.0f) + stats->timers.matureTime;
        // Retail quirk: the 20000 is added to the timer still in f0, which objIdIsLocal leaves alone: the same value.
        DelayUnlessOwned(fruit);
        fruit->_pinata.isMature = 1;
        part->maturity = kFruitMaturityRipe;
        pinataavatar::pinataavatarInstSetMature(fruit, 1);
      }
      const int32_t tag = fruit->_pinata.tag;
      support::supportPinataGameEvent_s event{};
      event.type = kGameEventRipe;
      event.alert[0] = static_cast<uint32_t>(tag);
      support::supportPinataMsg_Send_GameEvent(&event);
      support::supportPinataMsg_Send_JournalEntryUnlock(tag);
      handling = ripe = extra = 0;
      break;
    }
    case kFruitModeRot:
      if (startTimer) {
        SetTimerForGarden(fruit, stats->timers.rotTime, kFullGardenRot);
        part->colourDisplacementTimer = stats->timers.rottingTime;
      }
      avatar::avatarEmitterReleaseAll(fruit);
      avatar::avatarCalloutExec(&fruit->_callout, kCalloutRipe, nullptr, nullptr, fruit, fruit);
      part->health = kFruitHealthRotten;
      SetJuiceSize(fruit, kFruitHealthRotten);
      SetValueBonus(fruit);
      fruit->_pinata.isMature = 1;
      part->maturity = kFruitMaturityRotten;
      pinataavatar::pinataavatarInstSetMature(fruit, 1);
      ripe = 0;
      break;
    case kFruitModeDie:
      support::supportPinataBifExplodeBifAvatar(fruit, 1.0f);
      part->health = kFruitHealthExploded;
      SetJuiceSize(fruit, kFruitHealthExploded);
      handling = ripe = extra = 0;
      break;
    case kFruitModeFall:
      DropFromTree(fruit);
      handling = ripe = 0;
      break;
    case kFruitModeLand: {
      const float step = fruit->_timer.secs;
      ml::mlVec& velocity = avatar_support::PinataAvatarOf(fruit)->velocity;
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(fruit);
      if (std::fabs(velocity.y) < std::fabs(step * kFallGravity)) {
        support::supportPinataAvatarPosRePosOnDiggSurfByVolume(fruit, nullptr, nullptr);
        if (part->nextWantedMode == kFruitModeFall) {
          part->nextWantedMode = kFruitModeRest;
        }
        _entityAvatarPinataFruitSetMode(fruit, part->nextWantedMode);
        if (IsHosting() && (LandingFlags(juice) & kLandingSent) == 0) {
          support::supportPinataAvatarNetSyncSendForcePositionAndLand(fruit, &fruit->position, 1);
        }
        LandingFlags(juice) = LandingFlags(juice) & ~(kLandingSent | kLandingStill);
      } else {
        _entityAvatarPinataFruitSetMode(fruit, kFruitModeFall);
        if ((LandingFlags(juice) & kLandingStill) != 0) {
          velocity.x = 0.0f;
          velocity.z = 0.0f;
        }
      }
      avatar::avatarCalloutExec(&fruit->_callout, kCalloutFell, nullptr, nullptr, fruit, fruit);
      return;
    }
    case kFruitModeRest:
      avatar_support::PinataAvatarOf(fruit)->velocity = ml::mlVec{};
      if (startTimer) {
        SetTimerForGarden(fruit, stats->timers.standTime, kFullGardenRest);
      }
      if (part->shouldNotifyAnimalsOnRest != 0) {
        support::supportPinataAvatarSendAvatarDroppedToNearestAnimal(fruit);
        pinatajuice::pinatajuiceInst_s* juice = JuiceOf(fruit);
        app::appScene_s* scene = fruit->scene;
        if (juice != nullptr && scene != nullptr) {
          garden::gardenMain_s* garden = scene->game->garden;
          juice->creationPlayedTime = garden != nullptr ? garden::gardenMainGetPlayedSeconds(garden) : 0.0f;
        }
        part->shouldNotifyAnimalsOnRest = 0;
      }
      break;
    case kFruitModeSelectedByCursor:
      if (part->foodSource.get() != nullptr) {
        SourceOffCube(part->foodSource);
      }
      handling = ripe = extra = 0;
      break;
    case kFruitModeOwned:
    case kFruitModeBeingHarvested:
      support::supportPinataAvatarSetupAvailability(fruit, 0);
      handling = ripe = extra = 0;
      break;
    case kFruitModeSquashed:
      if (support::supportPinataAvatarSquashUpdateSquashEffect(fruit, &part->squashEffect) != 0) {
        _entityAvatarPinataFruitUnSquash(fruit);
        return;
      }
      fruit->_deflect.surfaceMask = 0;
      handling = ripe = extra = 0;
      break;
    case kFruitModeBeingEaten: {
      scene::scenePinataFoodSource_s* source = part->foodSource;
      part->eatData.timer = 0.0f;
      part->eatData.variable = nullptr;
      part->eatData.health = FruitJuiceSize(part->health);
      support::supportPinataAvatarEat_meSetMode(fruit, &part->eatData, source, 1);
      support::supportPinataAvatarSetupAvailability(fruit, 0);
      handling = ripe = extra = 0;
      break;
    }
    case kFruitModeMarkedForSale:
      if (part->foodSource.get() != nullptr) {
        SourceOffCube(part->foodSource);
      }
      ripe = 0;
      break;
    case kFruitModeMarkedForPacking: {
      scene::scenePinataFoodSource_s* source = part->foodSource;
      if (source != nullptr && SourceInCube(source)) {
        SourceOffCube(source);
      }
      handling = ripe = extra = 0;
      break;
    }
    case kFruitModeDestroyed:
      support::supportPinataBifExplodeBifAvatar(fruit, 1.0f);
      handling = ripe = extra = 0;
      break;
    default:
      handling = ripe = extra = 0;
      break;
  }
  meSetFruitAbilities(fruit, handling, ripe, extra);
}
DETIP_NATIVE(sub_823432D0, _entityAvatarPinataFruitSetMode);

// Whether the fruit has a food source and whether that is in its partition cube (native only: the net sync files read
// it without the scene's structures).
void entityAvatarPinataFruitGetFoodSourceState(const avatarInst_s* fruit, uint32_t* has, uint32_t* enabled) {
  const scene::scenePinataFoodSource_s* source = FruitOf(fruit)->foodSource;
  *has = source != nullptr ? 1u : 0u;
  *enabled = source != nullptr && SourceInCube(source) ? 1u : 0u;
}

// The fruit's food source taken off its partition cube (native only, inlined in the net sync creates).
void entityAvatarPinataFruitDisableFoodSource(avatarInst_s* fruit) {
  SourceOffCube(FruitOf(fruit)->foodSource);
}

// The fruit's class getter put on the native object factory, and its _Serialise on its node type (native only).
void entityAvatarPinataFruitInstall() {
  obj::objDefSetClassFuncGet(kDefIdFruit, entityAvatarPinataFruitClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(10000 + kDefIdFruit), serialise::SerialiseFuncOf<avatarInst_s, entityAvatarPinataFruitInst_Serialise>);
}

// The fruit's fields other modules write inline (native only; entity_strategy_pending_id04.h and
// support_pinata_sweet_pending.h declare them).
Ptr<scene::scenePinataFoodSource_s>* entityAvatarPinataFruitFoodSource(avatarInst_s* fruit) {
  return &FruitOf(fruit)->foodSource;
}

int32_t* entityAvatarPinataFruitWantedMode(avatarInst_s* fruit) {
  return &FruitOf(fruit)->wantedMode;
}

int32_t* entityAvatarPinataFruitMaturity(avatarInst_s* fruit) {
  return &FruitOf(fruit)->maturity;
}

uint32_t* entityAvatarPinataFruitDropped(avatarInst_s* fruit) {
  return &FruitOf(fruit)->shouldNotifyAnimalsOnRest;
}

int32_t* entityAvatarPinataFruitGetRestState(avatarInst_s* fruit) {
  return &FruitOf(fruit)->nextWantedMode;
}

}  // namespace detip::native::entity
