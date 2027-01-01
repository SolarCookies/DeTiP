// entity_avatar_pinata_bifplant_mode, native: the plant's modes, from seed to death (what leaving and entering each one
// does), and what eating a weed does.

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/anim/anim.h"
#include "game/asset/asset.h"
#include "game/bif/bif.h"
#include "game/entity/entity_actor_fields.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_support.h"
#include "game/modding/variants/variant_meals.h"
#include "lib/anim/anim.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace bifplant;

namespace {

constexpr int32_t kPlaceKindWeed = 4;   // a weed that poisons
constexpr float kWeedHealth = 0.25f;    // 0x8212F904
constexpr uint32_t kWeedEatenAddress = 0x82312078;  // entityAvatarPinataBifPlantWeedEaten, a save's function address

}  // namespace

// entityAvatarPinataBifPlantWeedEaten(weed, eater): a pinata that weeds hurt (and that can be hurt, for kinds 0 and 2)
// eating a weed falls to a quarter of its health; a client leaves it to the host. Native only: a weed that makes a mod's
// variant of the pinata does it no harm.
void entityAvatarPinataBifPlantWeedEaten(avatar::avatarInst_s* weed, avatar::avatarInst_s* eater) {
  if (IsClient() || BifPlantOf(weed)->specialAbility != kPlaceKindWeed || modding::variants::IsVariantItemOf(eater->_pinata.tag, weed->_pinata.tag)) {
    return;
  }
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(eater);
  const stats::statsCommon_s* stats = nullptr;
  if (juice != nullptr && juice->statsUnit.get() != nullptr) {
    stats = juice->statsUnit->common;
  }
  if ((stats::statsActorAnimalGetDiet(stats) & 0x4u) == 0) {
    return;
  }
  const uint32_t kind = eater->_pinata.tagClass;
  const uint8_t* wantResident = entityActorGetWantResident(eater);
  if ((kind == 0 || kind == 2) && wantResident != nullptr && *wantResident == 0) {
    return;
  }
  support::supportPinataMsg_Send_SetHealth(eater, kWeedHealth, 2u, 0u);
}
DETIP_NATIVE(sub_82312078, entityAvatarPinataBifPlantWeedEaten);

// The weed's eaten callback put on the save's function addresses (native only).
void entityAvatarPinataBifPlantFunctionAddressInstall() {
  serialise::serialiseFunctionAddressInstall(kWeedEatenAddress, reinterpret_cast<serialise::serialiseAnyFunction>(&entityAvatarPinataBifPlantWeedEaten));
}

namespace {

constexpr uint32_t kModelSwitchCount = 40;
constexpr uint32_t kSeedTableSize = 7;
constexpr int32_t kTagNoGroundBlock = 1098;
constexpr int32_t kTagFlatPick = 1069;
constexpr int32_t kTagFlowerMixer = 1074;
constexpr int16_t kNoHead = 30;
constexpr uint32_t kCylinderMask = 1031;
constexpr uint32_t kSwitchHeadOff = 0x4;
constexpr size_t kVegetableAnimNameSize = 50;  // the vegetable's anim name, strncat_s(name, 50, size, 49) on the guest

constexpr float kFadeTime = 2.0f;   // 0x820E6F80
constexpr float kDieTime = -1.0f;   // 0x820F5ABC

// The seed each plant tag drops (seven pairs at 0x82BD9844).
struct SeedOfTag {
  int32_t plant;
  int32_t seed;
};

constexpr SeedOfTag kSeedTable[kSeedTableSize] = {{1063, 434}, {1064, 435}, {1081, 452}, {1066, 466}, {1096, 467}, {1097, 468}, {1100, 471}};

// The bif part manager's messages the modes send.
constexpr uint32_t kMsgPlanted = 393;
constexpr uint32_t kMsgUpdateNetSyncMode = 374;
constexpr uint32_t kMsgVegetableMature = 434;

// Abilities the mode sets on the plant through supportPinataMsg_Send_AbilityModify.
constexpr uint32_t kAbilitiesGrowing[] = {3, 4, 5, 6, 53};
constexpr uint32_t kAbilityWatered = 122;
constexpr uint32_t kAbilityPlanted = 9;

// The game event a picked vegetable sends.
constexpr uint32_t kEventVegetablePicked = 14;

// What a vegetable picked from the plant takes (the vegetable's words the original sets).
constexpr uint32_t kVegetableStartA = 1;
constexpr uint32_t kVegetableStartB = 3;
constexpr uint32_t kVegetableAbility = 0x2000000u;  // juice props: a vegetable

obj::objInst_s* Manager(entityAvatarPinataBifPlantInst_s* plant) {
  return plant->collaboration.get() != nullptr ? &plant->collaboration->inst : nullptr;
}

// The model's 40 mask words changed: or'd with set, then and'ed with keep.
void ChangeModelSwitches(avatar::avatarInst_s* inst, uint32_t set, uint32_t keep) {
  model::modelInst_s* model = inst->_model.draw;
  if (model == nullptr) {
    return;
  }
  uint32_t* words = gl::glModelGetMaskWords(model);
  for (uint32_t i = 0; i < kModelSwitchCount; ++i) {
    words[i] = (words[i] | set) & keep;
  }
}

// A thirsty plant shows the thirsty colour (reason 3).
void ShowThirst(entityAvatarPinataBifPlantInst_s* plant) {
  if (plant->wasWarningAboutWater != 0) {
    plant::SetColourTarget(&plant->colourDisp, 3);
  }
}

// The lifespan goes to `mode` unless it is in it: from the excluded surface mode it first takes back the spec's
// excluded surface time.
void SetLifespanMode(bif::bifLifespan_s* lifespan, int32_t mode) {
  const int32_t current = lifespan->mode;
  if (current == mode) {
    return;
  }
  if (current == bif::kLifespanExcludedSurface) {
    lifespan->excludedSurfaceTime = lifespan->spec->excludedSurfaceTime;
  }
  lifespan->mode = mode;
}

// The juice's value bonus from the plant's value modifier.
void SetValueBonus(avatar::avatarInst_s* inst) {
  const float modifier = entityAvatarPinataBifPlant_meCalculatePlantValueModifier(inst);
  pinatajuice::pinatajuiceSetValueMultiplier(JuiceOf(inst), 0u, modifier);
}

// The plant's maturity and mature flag set, the pinata avatar told, and its value bonus.
void SetStage(avatar::avatarInst_s* inst, int32_t stage, uint32_t mature) {
  inst->_pinata.isMature = mature;
  BifPlantOf(inst)->maturity = stage;
  pinataavatar::pinataavatarInstSetMature(inst, mature);
  SetValueBonus(inst);
}

// The plant stops blocking: its juice no longer affects the diggable surface, nor the plant the A star.
void StopAffectingGround(avatar::avatarInst_s* inst) {
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(inst);
  if (juice->isAffectingDiggableSurface != 0) {
    pinatajuice::pinatajuiceAffectDiggableSurface(juice, inst, 0u);
  }
  pinataobj::pinataobjAffectAStar(inst, 0u);
}

// A message of just its id sent to the bif part manager.
void SendManagerMsg(entityAvatarPinataBifPlantInst_s* plant, uint32_t id) {
  obj::objInst_s* manager = Manager(plant);
  obj::objMsg_s msg{};
  obj::objMsgInit(&msg, id);
  SendMsg(manager, &msg);
}

// Wilting: the colour of the plant's wilt (reason 4), the lifespan old (its time until old age cleared), the manager
// told to wilt over the colour's blend time, then maturity 8 and mature.
void Wilt(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  plant::SetColourTarget(&plant->colourDisp, 4);
  bif::bifLifespan_s* lifespan = &plant->lifespan;
  if (lifespan->mode != bif::kLifespanOld) {
    SetLifespanMode(lifespan, bif::kLifespanOld);
    lifespan->timeUntilOldAge = 0.0f;
  }
  support::supportPinataMsg_Send_Wilt(avatar_support::AsAvatar(Manager(plant)), plant->colourDisp.spec.reasons[plant->colourDisp.targetReason].blendTime);
  SetStage(inst, 8, 1u);
}

// The food the plant is eaten as: filed in its scene's partition (enabled) or taken out of it.
void SetFoodTaken(entityAvatarPinataBifPlantInst_s* plant, bool taken) {
  scene::scenePinataFoodSource_s* food = plant->foodSource;
  if (food == nullptr) {
    return;
  }
  scene::scenePartitionCubeWorkspace_s* partition = &food->manager->scene->partition;
  if (taken) {
    food->flags |= scene::kFoodSourceEnabled;
    scene::_scenePartitionCubeUpdateOccupancy(partition, &food->partition);
  } else {
    food->flags &= ~scene::kFoodSourceEnabled;
    scene::_scenePartitionCubeRemoveOccupancy(partition, &food->partition, &food->partition.occupiedMin, &food->partition.occupiedMax);
  }
}

// The work of leaving the old mode. Returns whether the new mode may spread (only mode 15 can say no: a plant whose
// stats have none of the flowers, water flower and vegetable bits).
bool LeaveMode(avatar::avatarInst_s* inst, const StatsPlant* stats, int32_t old) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  switch (static_cast<uint32_t>(old) - 5u) {
    case 0: {
      // Mode 5: the anim streams past the first killed; the entry flag is left as it is.
      const int32_t streams = static_cast<int32_t>(inst->_anim.mixer->numStreams);
      for (int32_t i = 1; i < streams; ++i) {
        anim::animMixer_s* mixer = inst->_anim.mixer;
        if (mixer == nullptr) {
          continue;
        }
        const anim::animCtrl_s* controller = mixer->streamUnits.get()[i].anCtrl;
        uint64_t aid = 0;
        if (controller != nullptr) {
          std::memcpy(&aid, controller->state.animAid, sizeof(aid));
        }
        if (controller != nullptr && aid != 0 && inst->_anim.mixer.get() != nullptr) {
          anim::animMixerKillStream(inst->_anim.mixer, static_cast<uint32_t>(i));
        }
      }
      return true;
    }
    case 5:  // mode 10
      ChangeModelSwitches(inst, 0x200007u, 0xFFFFFFFFu);
      support::supportPinataAvatarSetupAvailability(inst, 1u);
      break;
    case 10: {  // mode 15
      const uint32_t flags = stats->plantMask;
      plant->shouldStartTimer = 1;
      return (flags & kBifPlantStatsFlowers) != 0 || (flags & kBifPlantStatsWaterFlower) != 0 || (flags & kBifPlantStatsVegetable) != 0;
    }
    case 13:  // modes 18 and 19: the produce runs again and the food is taken
    case 14:
      support::supportPinataMsg_Send_PauseProduce(Manager(plant), 0u);
      SetFoodTaken(plant, true);
      support::supportPinataAvatarSetupAvailability(inst, 1u);
      plant->shouldStartTimer = 0;
      return true;
    default:
      break;
  }
  plant->shouldStartTimer = 1;
  return true;
}

// The bif part manager's message of a grown vegetable (434): -1, 1, -1 after its id.
struct VegetableMatureMsg {
  obj::objMsg_s head;
  int32_t a;
  uint32_t b;
  int32_t c;
};

// Mode 6: a grown vegetable: its bundles loaded, its thirst shown, its cylinder set, its anim set, the anim's size
// ("120" 6, "150" 7, "200" 8, else 5) its reaction anim; with a head it is placed by its move data or by its head
// joint, and (unless it is tag 1098) stops blocking; then it is mature, the manager told (message 434) and the host
// sends it.
void EnterGrownVegetable(avatar::avatarInst_s* inst, const StatsPlant* stats) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  asset::assetDbPackageManagerLoadUnit_s* bundles = &plant->loadUnits[0].unit;
  const int16_t joint = stats->vegetable.cutOffJoint;
  if (asset::assetDbPackageManagerIsUnitLoaded(bundles) == 0) {
    char tagText[stats::kAidTextSize];
    uint8_t aid[avatar::kAidSize];
    stats::statsCommonGetStatsAidFromTag(Stats(inst)->vegetable.tagDb, tagText);
    asset::statsCommonGetStatsAidFromTag(tagText, aid);
    asset::assetDbPackageManagerLoadBundlesX(aid, bundles, 0u, 0);
  }
  ShowThirst(plant);
  if (plant->volume == 0) {
    avatar::avatarExtentUpdateAnimatedCylinderFromVolumeMask(inst, kCylinderMask);
    plant->volume = 1;
  }
  PlayAnim(inst, plant->vegRipenAnim);
  const char* size = std::strstr(plant->vegRipenAnim, ReactAnimName(kAnimMature)) + 6;
  int32_t react = kAnimMature;
  if (gl::glStringCompare(size, "120") == 0) {
    react = kAnimMature120;
  } else if (gl::glStringCompare(size, "150") == 0) {
    react = kAnimMature150;
  } else if (gl::glStringCompare(size, "200") == 0) {
    react = kAnimMature200;
  }
  plant->animID = react;
  if (stats->vegetable.noHead == 0) {
    if (joint == kNoHead) {
      ml::mlVec pos;
      avatar::avatarPosGet(inst, &pos);
      ml::mlVec* moveBase = &plant->moveData;
      if (avatar::avatarAnimIsMoveDataPresentInStream(inst, 0u) != 0) {
        anim::animMixer_s* mixer = inst->_anim.mixer;
        anim::animCtrl_s* controller = mixer != nullptr ? mixer->streamUnits.get()[0].anCtrl.get() : nullptr;
        // The original reads the move data base of controller + 8 whatever the controller; natively it has one here.
        anim::animGetMoveDataTranslationBase(&controller->state.header, &moveBase->x, &moveBase->y, &moveBase->z);
        const float scale = inst->scale.z;
        *moveBase *= scale;
      }
      pos += *moveBase;
      avatar::avatarPosSet(inst, &pos);
      avatar::avatarMtxBuild(inst);
    } else {
      const int16_t head = stats->vegetable.cutOffJoint;
      plant->jointRef = head;
      avatar::avatarAnimJointGetPositionFromRef(inst, static_cast<uint32_t>(static_cast<int32_t>(head)), &plant->curJtWp, 0u);
    }
    if (avatar_support::PinataAvatarOf(inst)->juice.tag != kTagNoGroundBlock) {
      StopAffectingGround(inst);
    }
  }
  entityAvatarPinataBifPlant_meSetMature(inst);
  VegetableMatureMsg msg{};
  obj::objMsgInit(&msg.head, kMsgVegetableMature);
  msg.b = 1;
  msg.a = -1;
  msg.c = -1;
  SendMsg(Manager(plant), &msg.head);
  if (IsHosting()) {
    entityAvatarPinataBifPlantNetSyncSendMatureVegetable(inst);
  }
}

// Mode 7: the vegetable picked: on the host a vegetable of the stats' tag made where the head is (or where the plant
// stands, turned as it is, when it has no head), at the plant's scale over the stats' smallest, with the plant's
// lifespan, value (from its catalysts, times 100) and size; the journal hears of it. A plant without a head then
// leaves the scene, else its head's mask bit goes off.
void EnterPicked(avatar::avatarInst_s* inst, const StatsPlant* stats) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  ml::mlRot_s rotation{};
  ml::mlVec pos{};
  const uint16_t joint = static_cast<uint16_t>(stats->vegetable.cutOffJoint);
  bool noHead = false;
  if (joint != static_cast<uint16_t>(kNoHead)) {
    uint32_t headSwitch = stats->vegetable.switchId;
    pos = plant->curJtWp;
    if (avatar_support::PinataAvatarOf(inst)->juice.tag == kTagFlatPick) {
      rotation = {};
    } else {
      avatar::avatarAnimJointGetRotationFromRef(inst, joint, &rotation);
    }
    model::modelInst_s* model = inst->_model.draw;
    if (model != nullptr) {
      headSwitch &= 0xFFu;
      if (avatar::avatarModelIsSwitchPresent(model, headSwitch) != 0) {
        avatar::avatarModelSetSwitchState(inst, headSwitch, 1u);
      }
    }
  } else {
    avatar::avatarPosGet(inst, &pos);
    avatar::avatarRotGetPYR(inst, &rotation);
    noHead = true;
  }
  const float scale = inst->scale.z;
  const float smallest = stats->bifcommon.avatarCommon.common.drawnScale;
  if (IsClient()) {
    return;
  }
  const int32_t tag = stats->vegetable.tagDb;
  garden::gardenBudgetSetException(tag, 36);
  avatar::avatarInst_s* veg = spawn::spawn_supportPinataCreateGeneral(inst->scene, &pos, &rotation, scale / smallest, tag, 1.0f, 0u);
  garden::gardenBudgetSetException(1, 46);
  support::supportPinataMsg_Send_JournalEntryUnlock(tag);
  // The vegetable picked event: its type and the tag in its first alert word (+4), as the original fills it.
  support::supportPinataGameEvent_s event{};
  event.alert[0] = static_cast<uint32_t>(tag);
  event.type = kEventVegetablePicked;
  support::supportPinataMsg_Send_GameEvent(&event);
  support::supportPinataMsg_Send_JournalEntryUnlock(tag);
  avatar::avatarModelCopyPoseFromAvatar(veg, inst);
  const char* size = std::strstr(plant->vegRipenAnim, ReactAnimName(kAnimMature)) + 6;
  char* vegAnim = entityAvatarPinataVegetableGetAnimName(veg);
  // strncat_s(name, 50, size, 49): the size appended while it fits.
  const size_t used = std::strlen(vegAnim);
  const size_t added = std::min(std::strlen(size), kVegetableAnimNameSize - 1 - used);
  std::memcpy(vegAnim + used, size, added);
  vegAnim[used + added] = 0;
  bif::bifLifespan_s* lifespan = entityAvatarPinataVegetableGetLifespan(veg);
  lifespan->growthTime = plant->lifespan.growthTime;
  lifespan->bestPossibleGrowthTime = plant->lifespan.bestPossibleGrowthTime;
  lifespan->standardGrowthTime = plant->lifespan.standardGrowthTime;
  lifespan->timeUntilOldAge = plant->lifespan.timeUntilOldAge;
  lifespan->timeUntilDieing = plant->lifespan.timeUntilDieing;
  lifespan->timeUntilDead = plant->lifespan.timeUntilDead;
  lifespan->excludedSurfaceTime = plant->lifespan.excludedSurfaceTime;
  lifespan->deadTimerDuration = plant->lifespan.deadTimerDuration;
  lifespan->mode = plant->lifespan.mode;
  lifespan->prevMode = plant->lifespan.prevMode;
  *entityAvatarPinataVegetableGetStartA(veg) = kVegetableStartA;
  *entityAvatarPinataVegetableGetStartB(veg) = kVegetableStartB;
  *entityAvatarPinataVegetableGetStartC(veg) = 0u;
  *entityAvatarPinataVegetableGetWord3872(veg) = 1u;
  const float seeds = stats::statsAvatarBifCommonGetCatalystScaleValue(AsBifStats(stats), static_cast<uint32_t>(plant->numCatalystsAdded));
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(veg);
  const uint32_t abilities = juice->props;
  const float value = stats->bifcommon.value.old * seeds;
  const uint32_t vegetable = abilities | kVegetableAbility;
  if (vegetable != abilities) {
    juice->props = vegetable;
    if (IsHosting()) {
      avatar::avatarInst_s* owner = juice->avatar;
      if (owner->scene.get() != nullptr) {
        pinatajuice::pinatajuiceNetSyncSendProperty(owner, vegetable);
      }
    }
  }
  *entityAvatarPinataVegetableGetValueA(veg) = static_cast<int32_t>(ml::fpu::ConvertToInt64TowardZero(seeds * 100.0f));
  *entityAvatarPinataVegetableGetValueB(veg) = static_cast<int32_t>(ml::fpu::ConvertToInt64TowardZero(value * 100.0f));
  entityAvatarPinataVegetableSetJuiceValue(veg);
  *entityAvatarPinataVegetableGetSize(veg) = plant->numCatalystsAdded;
  if (noHead) {
    scene::sceneAvatarRemoveInstX(inst);
    return;
  }
  model::modelInst_s* model = inst->_model.draw;
  if (model != nullptr) {
    uint32_t* words = gl::glModelGetMaskWords(model);
    words[0] &= ~kSwitchHeadOff;
  }
}

// Mode 13: dying: the lifespan dieing (its time until dieing cleared), the manager told to die; a plant that may spread
// takes the die anim (reaction 4) over its dead timer.
void EnterDying(avatar::avatarInst_s* inst, bool spreads) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  bif::bifLifespan_s* lifespan = &plant->lifespan;
  if (lifespan->mode != bif::kLifespanDieing) {
    SetLifespanMode(lifespan, bif::kLifespanDieing);
    lifespan->timeUntilDieing = 0.0f;
  }
  support::supportPinataMsg_Send_Die(avatar_support::AsAvatar(Manager(plant)), plant->createFlowerHeads, kDieTime);
  if (!spreads) {
    return;
  }
  plant->animID = kAnimDie;
  PlayAnim(inst, ReactAnimName(kAnimDie));
  anim::animMixer_s* mixer = inst->_anim.mixer;
  if (mixer != nullptr) {
    avatar::animMixerSetStreamCycleTime(mixer, 0u, plant->lifespan.deadTimerDuration);
  }
}

// Modes 18 and 19: the plant is carried: the produce paused, the food free again, and in a scene its hit mask cleared,
// its look ats gone and its model's head bit off.
void EnterCarried(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  support::supportPinataMsg_Send_PauseProduce(Manager(plant), 1u);
  SetFoodTaken(plant, false);
  if (inst->scene.get() == nullptr) {
    return;
  }
  inst->_hit.hitMask = 0;
  avatar::avatarLookAtRemoveAll(inst);
  ChangeModelSwitches(inst, 0u, ~kSwitchHeadOff);
}

// Which abilities the new mode leaves on: the growing ones (3 to 6 and 53), being watered (122) and being planted (9).
struct Abilities {
  uint32_t growing = 1;
  uint32_t watered = 1;
  uint32_t planted = 1;
};

// The new mode's own work. Returns the abilities it leaves on.
Abilities EnterMode(avatar::avatarInst_s* inst, const StatsPlant* stats, uint32_t mode, bool spreads) {
  constexpr Abilities kNone = {0, 0, 0};
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  const bool entered = plant->shouldStartTimer != 0;
  Abilities on;
  switch (mode) {
    case 1:  // planted
      if (entered) {
        SetLifespanMode(&plant->lifespan, bif::kLifespanGrowing);
        SetStage(inst, 2, 0u);
        support::supportPinataMsg_Send_IsPastGrowthSpurt(avatar_support::AsAvatar(Manager(plant)), 0u);
        SendManagerMsg(plant, kMsgPlanted);
      }
      if ((stats->plantMask & kBifPlantStatsWaterFlower) != 0) {
        on.watered = 0;
      }
      on.planted = 0;
      return on;
    case 2:  // growing
      if (entered) {
        SetStage(inst, 2, 0u);
      }
      if ((stats->plantMask & kBifPlantStatsWaterFlower) != 0) {
        on.watered = 0;
      }
      on.planted = 0;
      return on;
    case 3:  // grown
      if (entered) {
        support::supportPinataMsg_Send_SetAnimDuration(inst, 1.0f, 0u);
        ShowThirst(plant);
        bif::bifLifespanSetMode(&plant->lifespan, bif::kLifespanMature);
        entityAvatarPinataBifPlant_meSetMature(inst);
        if (IsHosting()) {
          entityAvatarPinataBifTreeNetSyncSendIdOnly(inst);
        }
      }
      return on;
    case 4:  // old
      if (entered) {
        Wilt(inst);
        if ((stats->plantMask & kBifPlantStatsFlowers) != 0 && avatar_support::PinataAvatarOf(inst)->juice.tag == kTagFlowerMixer) {
          anim::animMixer_s* mixer = inst->_anim.mixer;
          mixer->checkLoadBalance = 0;
          mixer->checkLoadBalanceKey = 0;
          mixer->checkLoadBalanceOwner = nullptr;
        }
        pinatajuice::pinatajuiceInst_s* juice = JuiceOf(inst);
        if (juice->display.showMeter != 0) {
          app::appScene_s* scene = inst->scene;
          juice->display.showMeter = 0;
          if (scene != nullptr) {
            ui::uiGameAvatarCloseDisplay(nullptr, inst, 0u);
          }
        }
      }
      return on;
    case 5:  // spreading, on a client
      StopAffectingGround(inst);
      on.planted = 0;
      return on;
    case 6:
      if (entered) {
        EnterGrownVegetable(inst, stats);
      }
      return kNone;
    case 7:
      if (entered) {
        EnterPicked(inst, stats);
      }
      return kNone;
    case 8:  // a grown vegetable
      if (entered) {
        bif::bifLifespanSetMode(&plant->lifespan, bif::kLifespanMature);
        ShowThirst(plant);
        entityAvatarPinataBifPlant_meSetMature(inst);
        if (IsHosting()) {
          entityAvatarPinataBifTreeNetSyncSendIdOnly(inst);
        }
        entityAvatarPinataBifPlantWaterFlower_meTickDrain(inst);
      }
      return on;
    case 9:  // an old vegetable
      if (entered) {
        Wilt(inst);
        entityAvatarPinataBifPlantWaterFlower_meTickDrain(inst);
      }
      return on;
    case 10:  // dead
      ChangeModelSwitches(inst, 0u, ~0x200007u);
      support::supportPinataAvatarSetupAvailability(inst, 0u);
      return kNone;
    case 11:  // on the wrong surface
      if (entered) {
        bif::bifLifespan_s* lifespan = &plant->lifespan;
        const int32_t state = lifespan->mode;
        lifespan->prevMode = state;
        if (state != bif::kLifespanExcludedSurface) {
          lifespan->mode = bif::kLifespanExcludedSurface;
        }
        if (plant->maturity == 2) {
          plant->isHappy = 0;
        }
        if (game::gameGetMatureEventsOn() != 0) {
          game::gameEventSendCharacterFromTable(383u, 130u, inst, nullptr, nullptr, 1u);
        }
      }
      on.planted = plant->maturity != 2 ? 1u : 0u;
      return on;
    case 12:
      return on;
    case 13:
      if (entered) {
        EnterDying(inst, spreads);
      }
      return kNone;
    case 14:  // fading out
      if (entered) {
        plant->maturity = 8;
        plant->timer = kFadeTime;
        SetValueBonus(inst);
      }
      StopAffectingGround(inst);
      return kNone;
    case 16:
      if (entered) {
        SendManagerMsg(plant, kMsgUpdateNetSyncMode);
      }
      if (plant->maturity == 2 && (stats->plantMask & kBifPlantStatsVegetable) == 0) {
        on.planted = 0;
      }
      return on;
    case 17:  // being eaten
      plant->eatData.variable = entityAvatarPinataBifPlantWeedEaten;
      plant->eatData.timer = 0.0f;
      plant->eatData.health = 1.0f;
      support::supportPinataAvatarEat_meSetMode(inst, &plant->eatData, plant->foodSource, 1u);
      support::supportPinataAvatarSetupAvailability(inst, 1u);
      StopAffectingGround(inst);
      return kNone;
    case 18:
      EnterCarried(inst);
      return on;
    case 19:
      EnterCarried(inst);
      return kNone;
    case 20:  // the host drops the seed of the plant's tag
      if (!IsClient()) {
        const int32_t tag = avatar_support::PinataAvatarOf(inst)->juice.tag;
        for (const SeedOfTag& seed : kSeedTable) {
          if (tag == seed.plant) {
            entityAvatarPinataBifPlant_meDropSeed(inst, seed.seed);
            break;
          }
        }
      }
      return kNone;
    default:
      return kNone;
  }
}

}  // namespace

// _entityAvatarPinataBifPlantInstSetMode(plant, mode): nothing for the mode the plant is in. Otherwise the old mode's
// leaving work, the new mode stored and its own work (most of it skipped after modes 18 and 19), then the abilities
// the mode leaves on are set.
void _entityAvatarPinataBifPlantInstSetMode(avatar::avatarInst_s* inst, uint32_t mode) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  const StatsPlant* stats = Stats(inst);
  const int32_t old = plant->mode;
  if (old == static_cast<int32_t>(mode)) {
    return;
  }
  const bool spreads = LeaveMode(inst, stats, old);
  plant->mode = static_cast<int32_t>(mode);
  const Abilities on = EnterMode(inst, stats, mode, spreads);
  for (const uint32_t ability : kAbilitiesGrowing) {
    support::supportPinataMsg_Send_AbilityModify(inst, ability, on.growing);
  }
  support::supportPinataMsg_Send_AbilityModify(inst, kAbilityWatered, on.watered);
  support::supportPinataMsg_Send_AbilityModify(inst, kAbilityPlanted, on.planted);
}
DETIP_NATIVE(sub_8230E048, _entityAvatarPinataBifPlantInstSetMode);

}  // namespace detip::native::entity
