// entity_strategy_pinata_animal_id_gomining, native: the GoMining strategy: a miner goes down its mine to bring things
// up (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_gomining.cpp).
//
// The flying mud's emitter: stage 1 keeps it in the word at +8 of the strategy's mining state beside its handle; that
// word is 32 bits wide in the native struct, so the emitter is found again from the handle (the same slot of the same
// scene) while the handle is live, and the word is only cleared.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/scene/scene_region_types.h"
#include "game/app/app_frame_rate.h"
#include "game/asset/asset.h"
#include "game/budget/budget.h"
#include "game/db/db.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id04.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_target.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_constants.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kStrategyIdGoMining = 1109;
constexpr int32_t kTagMiner = 389;
constexpr int32_t kTagMineable = 18;  // an animal that mines with its helmet, and digs while a miner is with it
constexpr int32_t kAccessoryHelmet = 1924;
constexpr int32_t kClassHome = 18;
constexpr int32_t kHomeTypeMine = 3;
constexpr uint32_t kTagClassHelper = 2;
constexpr uint32_t kMineSearch = 2048;
constexpr uint32_t kRegionGarden = 3;

// The pinata body's flag bytes, by their guest offset.
constexpr uint32_t kBodyOnGround = 1062;
constexpr uint32_t kBodyBusy = 1078;
constexpr uint32_t kBodyCanEnterMine = 1107;
constexpr uint32_t kBodyAwake = 1139;
constexpr uint32_t kBodyWorking = 1159;
constexpr uint32_t kBodyCalled = 1161;  // called to work

// The GoMining sub states.
constexpr uint32_t kSubStateReachedEntrance = 3;
constexpr uint32_t kSubStateMineEntered = 6;  // hidden in the mine: the dig starts (then 75)
constexpr uint32_t kSubStateGiveUp = 40;
constexpr uint32_t kSubStateEnter = 47;
constexpr uint32_t kSubStateWaitToEnter = 58;
constexpr uint32_t kSubStateMining = 75;      // digging: the timers turn up booty
constexpr uint32_t kSubStateEntering = 76;
constexpr uint32_t kSubStateLeaving = 79;
constexpr uint32_t kSubStateWaitForGround = 85;
constexpr uint32_t kSubStateMoveToEntrance = 91;
constexpr uint32_t kSubStateDone = 95;        // out of the mine: the Home strategy's 83
constexpr uint32_t kSubStateMineClosed = 105;
constexpr uint32_t kSubStateScout = 127;
constexpr uint32_t kHomeSubStateInside = 83;
constexpr int32_t kHomeSubStateEntered = 56;
constexpr int32_t kScoutModeGivenUp = 3;

constexpr uint32_t kInterruptsMoving = 0x10000080;                      // handled one at a time on the way
constexpr interruptMask_s kInterruptsInside = {{0x10000BCA, 0x20000000}};  // 0x820E6E70: handled in the other sub states

// The tags a trip turns up.
constexpr int32_t kTagSpecialBooty = 211;  // the booty a player with stat 9053 can find
constexpr int32_t kTagCoins = 699;         // what a dig turns up when nothing else does; nothing is recorded for it
constexpr uint32_t kStatBootyChance = 9053;
constexpr uint32_t kStatBootyFound = 9054;

// The classes a booty's making looks at.
constexpr int32_t kClassEgg = 12;
constexpr int32_t kClassFruit = 17;
constexpr int32_t kClassLanded = 22;  // made only where the mud lands (stage 1 calls it coins)
constexpr int32_t kClassProduce = 25;
constexpr int32_t kClassSeed = 28;
constexpr int32_t kClassVegetable = 36;

// The requirement memory events the booty is remembered by.
constexpr uint32_t kEventItemMined = 21;
constexpr uint32_t kEventItemValue = 22;

constexpr uint32_t kMsgQueryBooty = 536;

constexpr uint32_t kLocatorMouth = 21;  // where the mud flies from on the mine
constexpr uint32_t kSfxChannelMining = 4;
constexpr char kMiningCueName[] = "XACT_CUE_MINER_DIGGING";  // 0x821342B4

constexpr float kSafeSpotSize = 11.0f;            // 0x821619EC
constexpr float kMadeScaleStart = std::bit_cast<float>(0x3C23D70Au);  // 0x820E62A4: 0.01, grown from
constexpr float kDigTimeScale = 0.00390625f;      // 0x82161444
constexpr float kBootyTimeScale = 60.0f;          // 0x821611C0
constexpr float kMineClosedWait = 60.0f;          // 0x821611C0

// The search for a mine: homes (class 18) within the garden.
constexpr scene::scenePinataSearchFlags_s kMineSearchFlags = {kMineSearch, 0, 0};

// The throw's statics, set on the first call only (the function statics of the original, a guard bit each at
// 0x83EA0634).
struct ProjectileStatics_s {
  uint32_t guard;
  float speedY;   // 0x83EA0630
  float gravity;  // 0x83EA062C
  float drop;     // 0x83EA0628: minus the height of the first call's start
};

ProjectileStatics_s g_projectile;

const GoMiningParams_s* Params(entityStrategyPinataAnimalInst_s* strategy) {
  return reinterpret_cast<const GoMiningParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdGoMining));
}

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  entityStrategyPinataAnimalIdGoMining_meSetSubState(strategy, subState);
}

// The mine the miner heads for (the strategy's current target).
avatar::avatarInst_s* Mine(const entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_now.target;
}

// The garden's time scale.
float GardenTimeScale(avatar::avatarInst_s* actor) {
  return garden::gardenMainGetTimeScale(app::appSceneGetGarden(actor->scene));
}

// The scene emitter of a handle fxNextGenSceneExecAsset returned: the list in its high byte, the slot in its low one.
fx::fxNextGenEmitter_s* FxEmitter(fx::fxNextGenSceneWorkspace_s* workspace, int32_t handle) {
  const uint32_t bits = static_cast<uint32_t>(handle);
  return workspace->lists[(bits >> 8) & 0xFF]->slots[bits & 0xFF];
}

// The flying mud's emitter, while its handle is live.
fx::fxNextGenEmitter_s* MudFlyEmitter(entityStrategyPinataAnimalInst_s* strategy) {
  return FxEmitter(app::appSceneGetFxNextGen(Actor(strategy)->scene), strategy->_goMining.unknown_0C);
}

// The effect runtime set to a position with no turn and scale 1 (the descriptor the miner's effects start with).
void SetRunTimePosition(avatar::dbOpCodeRunTime_s* runTime, const ml::mlVec& pos) {
  runTime->wp = pos;
}

void ClearRunTimeTurn(avatar::dbOpCodeRunTime_s* runTime) {
  runTime->pyr = {};
  runTime->scale = 1.0f;
}

// A timer run down by the tick's step, not below 0 (fsel); true once it is 0. Skipped (false) while its word is 0.
bool RunDownTimer(float* timer, const avatar::avatarInst_s* actor) {
  if (std::bit_cast<uint32_t>(*timer) == 0) {
    return false;
  }
  const float left = *timer - actor->_timer.secs;
  const float clamped = std::max(left, 0.0f);
  *timer = clamped;
  return clamped == 0.0f;
}

// The dig timer from the parameters, scaled by the garden's time.
void SetDigTimer(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  const float time = Params(strategy)->digTime;
  strategy->_goMining.itemProductionTimer = time / GardenTimeScale(actor) * kDigTimeScale;
}

// The garden budget's check for a coin dig (tag 699 of the produce class 25): the original inlines
// gardenBudgetGetIsTagAvailable for it here (budget::CheckTag runs its rules), and also binary searches the tag table
// for 699 and never uses the result.
bool CoinsFitBudget() {
  return budget::CheckTag(kTagCoins, kClassProduce, budget::CheckFrom::kTagAvailable) != 0;
}

// The garden budget's check for a booty made where the mud lands (class 22): the original inlines the space check
// whole (budget::CheckTag runs its rules).
bool BootyFitsBudget(int32_t tag) {
  return budget::CheckTag(tag, kClassLanded, budget::CheckFrom::kSpaceCheck) != 0;
}

// meDoesHomeMeetMineStandards(actor, home): 1 for a mine (home type 3). The mine search's extra test (its context the
// actor).
int32_t meDoesHomeMeetMineStandards([[maybe_unused]] void* context, avatar::avatarInst_s* home) {
  stats::statsManagerUnit_s* unit = entityAvatarPinataHomeGetStatsUnit(home);
  return static_cast<int32_t>(stats::statsAvatarHomeGetType(unit != nullptr ? static_cast<stats::statsCommon_s*>(unit->common) : nullptr)) == kHomeTypeMine ? 1 : 0;
}
DETIP_NATIVE(sub_82461F70, meDoesHomeMeetMineStandards);

// meRecordItemProductionAndValue(strategy, item): the player stat 9053 marked; the mind remembers the item mined
// (event 21) and its value (22).
void meRecordItemProductionAndValue(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* item) {
  avatar::avatarInst_s* actor = Actor(strategy);
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatBootyChance);
  const int32_t value = support::supportPinataMsg_Send_CalculateValue(item, 1, 0);
  requirements::requirementsMemoryRememberEvent(kEventItemMined, actor, actor, 1);
  requirements::requirementsMemoryRememberEvent(kEventItemValue, actor, actor, static_cast<uint32_t>(value));
}
DETIP_NATIVE(sub_824631E0, meRecordItemProductionAndValue);

// meCalculateProjectileVelocity(strategy, from, to, out): the velocity that throws from `from` up at the parameters'
// speed to land at `to`'s level under the parameters' gravity: its y the speed, x and z the distances over the flight
// time. Retail quirk: speed, gravity and the start's height are kept in statics on the first call (the C++ function
// statics of the original), so every later throw uses the first one's height.
void meCalculateProjectileVelocity(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* from, const ml::mlVec* to, ml::mlVec* out) {
  const GoMiningParams_s* params = Params(strategy);
  float speedY;
  if ((g_projectile.guard & 1) == 0) {
    g_projectile.guard |= 1;
    speedY = params->throwSpeedY;
    g_projectile.speedY = speedY;
  } else {
    speedY = g_projectile.speedY;
  }
  float gravity;
  if ((g_projectile.guard & 2) == 0) {
    gravity = -params->gravity;
    g_projectile.guard |= 2;
    g_projectile.gravity = gravity;
  } else {
    gravity = g_projectile.gravity;
  }
  float drop;
  if ((g_projectile.guard & 4) == 0) {
    drop = -from->y;
    g_projectile.guard |= 4;
    g_projectile.drop = drop;
  } else {
    drop = g_projectile.drop;
  }
  const float fall = drop * gravity;
  const float dx = to->x - from->x;
  const float dz = to->z - from->z;
  const float inverseGravity = -1.0f / gravity;
  const float rise = std::sqrt(speedY * speedY + fall * 2.0f) + speedY;
  const float perSecond = 1.0f / (rise * inverseGravity);
  *out = {dx * perSecond, speedY, dz * perSecond};
}
DETIP_NATIVE(sub_82462B20, meCalculateProjectileVelocity);

// meCreateMudHitFx(strategy, pos): the mud hit effect at pos, deleted when it is done.
void meCreateMudHitFx(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* pos) {
  const GoMiningParams_s* params = Params(strategy);
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  SetRunTimePosition(runTime, *pos);
  fx::fxNextGenSceneWorkspace_s* fxScene = app::appSceneGetFxNextGen(actor->scene);
  runTime->flags = avatar::kRunTimeHasWp | avatar::kRunTimeHasPYR | avatar::kRunTimeHasScale;
  ClearRunTimeTurn(runTime);
  uint8_t aid[asset::kAidSize];
  asset::statsCommonGetStatsAidFromTag(params->mudHitFx, aid);
  const int32_t handle = fx::fxNextGenSceneExecAsset(fxScene, aid, runTime);
  if (handle == -1) {
    return;
  }
  fx::fxNextGenEmitter_s* emitter = FxEmitter(fxScene, handle);
  emitter->flags |= fx::kEmitterDeleteWhenDone;
}
DETIP_NATIVE(sub_82462C40, meCreateMudHitFx);

// meCreateMudFlyFx(strategy, pos): unless it flies already, the flying mud effect from the mine's mouth locator (21)
// towards pos, with the throw's velocity; its handle kept.
void meCreateMudFlyFx(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* pos) {
  entityStrategyPinataAnimalGoMining_s& mining = strategy->_goMining;
  if (mining.unknown_0C != -1) {
    return;
  }
  const db::dbModel_s* model = Mine(strategy)->_model.model;
  Ptr<const db::dbLocatorUnit_s> locator = nullptr;
  db::dbLocatorGetNextUnitWithId(static_cast<db::dbModelRuntime_s*>(model->runtime)->locators, &locator, kLocatorMouth);
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  fx::fxNextGenSceneWorkspace_s* fxScene = app::appSceneGetFxNextGen(actor->scene);
  const GoMiningParams_s* params = Params(strategy);
  avatar::avatarMtxBuild(Mine(strategy));
  avatar::avatarInst_s* mine = Mine(strategy);
  const ml::mlMtx44 matrix = mine->_mtx.basis;
  model::modelInst_s* draw = mine->_model.draw;
  const anim::animPose_s* pose = draw != nullptr ? gl::glModelGetPose(draw) : nullptr;
  db::dbLocatorGetPosition(locator, &matrix, pose, &mining.mudFlyPos);
  meCalculateProjectileVelocity(strategy, &mining.mudFlyPos, pos, &mining.mudFlyVel);
  runTime->wp = mining.mudFlyPos;
  runTime->flags |= avatar::kRunTimeHasWp | avatar::kRunTimeHasPYR | avatar::kRunTimeHasScale;
  ClearRunTimeTurn(runTime);
  uint8_t aid[asset::kAidSize];
  asset::statsCommonGetStatsAidFromTag(params->mudFlyFx, aid);
  mining.unknown_0C = fx::fxNextGenSceneExecAsset(fxScene, aid, runTime);
}
DETIP_NATIVE(sub_82462980, meCreateMudFlyFx);

// meSelectBooty(strategy): the tag the trip brings up. A player whose stat 9053 reached the parameters' bar and who
// has not found it yet (stat 9054) gets the special booty 211 by the parameters' chance (never in just for fun).
// Otherwise a weighted pick of four tag groups (the near home ones when a home, class 18, is among the mine's
// residents) and a random tag of the group.
int32_t meSelectBooty(entityStrategyPinataAnimalInst_s* strategy) {
  const GoMiningParams_s* params = Params(strategy);
  const GoMiningBootyGroup_s* table = params->booty;
  avatar::avatarInst_s* mine = Mine(strategy);
  for (uint32_t i = 0; i < 5; ++i) {
    avatar::avatarInst_s* resident = entityAvatarPinataHomeGetResident(mine, i);
    if (resident != nullptr && resident->_pinata.tag == kClassHome) {
      table = params->bootyNearHome;
      break;
    }
  }
  player::playerInst_s* player = player::playerInstGetLocalPlayer();
  if ((player::playerInstGetTutorialFlag() != 0 || player::playerInstGetJustForFunFlag() != 0) && player::playerInstGetTutorialPlayer() != nullptr) {
    player = player::playerInstGetTutorialPlayer();
  }
  const uint32_t stat = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatBootyChance, player);
  const float roll = actor::RandomUnit() * 100.0f;
  if (player::playerInstGetJustForFunFlag() == 0 && stat >= params->bootyStat) {
    // Only the tutorial flag picks the tutorial's player here.
    player::playerInst_s* owner = player::playerInstGetTutorialFlag() != 0 && player::playerInstGetTutorialPlayer() != nullptr ? player::playerInstGetTutorialPlayer() : player::playerInstGetLocalPlayer();
    if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatBootyFound, owner) == 0 && !(roll > params->bootyChance) && player::playerInstGetJustForFunFlag() == 0) {
      return kTagSpecialBooty;
    }
  }
  const int32_t pick = static_cast<int32_t>(roll);
  const char* name = table[0].statsName;
  int32_t weight = 0;
  for (uint32_t i = 0; i < 4; ++i) {
    weight += table[i].weight;
    if (pick < weight) {
      name = table[i].statsName;
      break;
    }
  }
  uint8_t aid[asset::kAidSize];
  asset::statsCommonGetStatsAidFromTag(name, aid);
  support::supportPinataTagGroup_Unit_s* group = support::supportPinataTagGroupOpenAssetEx(aid, 0);
  const int32_t tag = support::supportPinataTagGroupGetRandomTag(group);
  --group->referenceCount;
  return tag;
}
DETIP_NATIVE(sub_82461FB8, meSelectBooty);

// meInitialiseCreatedAvatar(strategy, fromMine): what a made booty needs by its class. From the mine, the special
// booty sets stat 9054 and anything but coins (699) is recorded. An egg (12) not from the mine is set to mode 1; fruit
// (17) becomes ripe food (a food source of type 0, mature); produce (25), seeds (28) and vegetables (36) set their
// modes (a vegetable also plays its anim from its table).
void meInitialiseCreatedAvatar(entityStrategyPinataAnimalInst_s* strategy, uint32_t fromMine) {
  entityStrategyPinataAnimalGoMining_s& mining = strategy->_goMining;
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* made = mining.createdAvatar;
  app::appScene_s* scene = actor->scene;
  if (fromMine != 0) {
    if (mining.createdAvatarTag == kTagSpecialBooty) {
      support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatBootyFound);
    }
    if (mining.createdAvatar != nullptr && mining.createdAvatarTag != kTagCoins) {
      meRecordItemProductionAndValue(strategy, made);
    }
  }
  switch (support::supportPinataTagClassify(mining.createdAvatarTag)) {
    case kClassEgg:
      if (fromMine == 0) {
        entityAvatarPinataEggSetMode(made, 1, 0);
      }
      return;
    case kClassFruit: {
      *entityAvatarPinataFruitWantedMode(made) = 8;
      Ptr<scene::scenePinataFoodSource_s>* source = entityAvatarPinataFruitFoodSource(made);
      if (*source == nullptr) {
        *source = scene::scenePinataFoodSourceInsert(app::appSceneGetPinataFoodSources(scene), made, made, nullptr, 0, 1);
      }
      *entityAvatarPinataFruitMaturity(made) = 4;
      made->_pinata.isMature = 1;
      pinataavatar::pinataavatarInstSetMature(made, 1);
      *entityAvatarPinataFruitDropped(made) = 0;
      return;
    }
    case kClassProduce:
      *entityAvatarPinataProduceWantedMode(made) = 2;
      *entityAvatarPinataProduceNotifyOnRest(made) = 0;
      return;
    case kClassSeed:
      *entityAvatarPinataSeedWantedMode(made) = 4;
      return;
    case kClassVegetable: {
      *entityAvatarPinataVegetableMode3792(made) = 3;
      if (made->_anim.table != nullptr) {
        const anim::animTableEntry_s* entry = avatar::avatarAnimTableGetAnimTableEntry(made, entityAvatarPinataVegetableAnimLabel(made), nullptr);
        if (entry != nullptr) {
          avatar::avatarAnimTableSetAnimFromExternTableEntry(made, made->_anim.table, entry);
        }
      }
      if (made->_anim.mixer != nullptr) {
        avatar::animMixerSetStreamCycle(made->_anim.mixer, 0, 1.0f);
      }
      avatar::avatarAnimPostAttachUpdate(made);
      *entityAvatarPinataVegetableNotifyOnRest(made) = 0;
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824626A0, meInitialiseCreatedAvatar);

// meCreateAvatarFromTag(strategy, tag): the booty made at a safe spot near the mine: a class 22 booty only recorded
// (it is made where the mud lands), anything else spawned with a random yaw (an egg, class 12, at half size) and
// recorded with its scale, then shrunk to 0.01 to grow. The safe spot search's result (0: nothing made).
int32_t meCreateAvatarFromTag(entityStrategyPinataAnimalInst_s* strategy, int32_t tag) {
  entityStrategyPinataAnimalGoMining_s& mining = strategy->_goMining;
  avatar::avatarInst_s* actor = Actor(strategy);
  ml::mlVec pos;
  avatar::avatarPosGet(Mine(strategy), &pos);
  const int32_t found = entityStrategyPinataAnimalIdGoMining_meGetSafeSpot(strategy, &pos);
  if (found == 0) {
    return 0;
  }
  if (support::supportPinataTagClassify(tag) == kClassLanded) {
    mining.createdAvatarTag = tag;
    mining.createdAvatar = nullptr;
    mining.createdAvatarPos = pos;
    mining.createdAvatarScale = {1.0f, 1.0f, 1.0f};
    meInitialiseCreatedAvatar(strategy, 1);
    return found;
  }
  app::appScene_s* scene = actor->scene;
  ml::mlRot_s rot;
  rot.p = 0.0f;
  rot.r = 0.0f;
  rot.y = actor::RandomUnit() * ml::kTwoPi;
  float scale = 1.0f;
  if (support::supportPinataTagClassify(tag) == kClassEgg) {
    scale = 0.5f;
  }
  avatar::avatarInst_s* avatar = spawn::spawn_supportPinataCreateGeneralEx(scene, &pos, &rot, tag, nullptr, 0, scale, 1.0f);
  mining.createdAvatarTag = tag;
  mining.createdAvatar = avatar;
  mining.createdAvatarPos = pos;
  mining.createdAvatarScale = avatar->scale;
  meInitialiseCreatedAvatar(strategy, 1);
  avatar::avatarInst_s* made = mining.createdAvatar;
  if (!(made->scale.x == kMadeScaleStart) || !(made->scale.y == kMadeScaleStart) || !(made->scale.z == kMadeScaleStart)) {
    // avatarScaleSetVec inlined, without its floor.
    const uint32_t flags = made->objectInstance._netsync.actualDirtyFlags;
    made->scale = {kMadeScaleStart, kMadeScaleStart, kMadeScaleStart};
    made->_mtx.isValid = 0;
    made->objectInstance._netsync.actualDirtyFlags = flags | avatar::kDirtyScale;
  }
  avatar::avatarMtxBuild(mining.createdAvatar);
  return found;
}
DETIP_NATIVE(sub_82462498, meCreateAvatarFromTag);

// meTidyUpItemProductionAndEmitters(strategy): the flying mud's emitter told to die and forgotten. A booty made by the
// trip is finished (its scale and matrix set, initialised, its juice's diggable surface effect off and on again round
// it) with a mud hit where it appears; else a class 22 booty still to be made is spawned there when the garden budget
// has room, recorded, with its mud hit. The trip's booty is cleared (its tag back to 1) and the body no longer called
// to work.
void meTidyUpItemProductionAndEmitters(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalGoMining_s& mining = strategy->_goMining;
  actor::actorBodyInst_s* body = ActorBody(Actor(strategy));
  if (mining.unknown_0C != -1) {
    fx::fxNextGenEmitter_s* emitter = MudFlyEmitter(strategy);
    const uint32_t flags = emitter->flags;
    emitter->spawnPeriod = -1.0f;
    emitter->flags = flags | fx::kEmitterDeleteWhenDone;
    mining.unknown_0C = -1;
    mining.unknown_08 = 0;
  }
  avatar::avatarInst_s* made = mining.createdAvatar;
  if (made != nullptr) {
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(made);
    pinatajuice::pinatajuiceAffectDiggableSurface(juice, made, 0);
    avatar::avatarScaleSetVec(made, &mining.createdAvatarScale);
    avatar::avatarMtxBuild(made);
    meInitialiseCreatedAvatar(strategy, 0);
    pinatajuice::pinatajuiceAffectDiggableSurface(juice, made, 1);
    meCreateMudHitFx(strategy, &mining.createdAvatarPos);
  } else {
    const int32_t tag = mining.createdAvatarTag;
    if (support::supportPinataTagClassify(tag) == kClassLanded) {
      avatar::avatarInst_s* actor = Actor(strategy);
      if (BootyFitsBudget(tag)) {
        // Stage 1 passes the tag a register early here; the spawn takes it where the other calls pass it.
        avatar::avatarInst_s* booty = spawn::spawn_supportPinataCreateGeneralEx(actor->scene, &mining.createdAvatarPos, nullptr, mining.createdAvatarTag, nullptr, 0, 1.0f, 1.0f);
        meRecordItemProductionAndValue(strategy, booty);
        meCreateMudHitFx(strategy, &mining.createdAvatarPos);
      }
    }
  }
  mining.createdAvatar = nullptr;
  mining.createdAvatarTag = 1;
  BodyFlagAt(body, kBodyCalled) = 0;
}
DETIP_NATIVE(sub_82462D20, meTidyUpItemProductionAndEmitters);

// The mine entered as a home (entityStrategyPinataAnimalHomeEnterInit with mode 4 inlined): open behind it unless a
// family helper, one animal going in, the mine as the home; a lost entrance handle let go and a home target reserved;
// then the miner approaches or loiters.
void EnterMine(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityStrategyPinataAnimalHome_s& home = strategy->_home;
  scene::scenePinataTargetWorkspace_s* targets = app::appSceneGetPinataTargets(actor->scene);
  home.walkToFreeSpaceOnExit = 1;
  home.hasEntered = 0;
  home.canKickEntryTargetUsers = 0;
  home.highPriority = 0;
  home.target = Mine(strategy);
  home.requiredBeds = 1;
  if (support::supportPinataTagIsGardenFamilyHelper(actor->_pinata.tag) != 0) {
    home.walkToFreeSpaceOnExit = 0;
  }
  ds::dsHandleUnit_s* held = home.handle;
  if (held == nullptr || held->object == nullptr) {
    if (held != nullptr) {
      ReleaseHandle(targets->handleWorkspace, &home.handle);
    }
    const scene::scenePinataTargetHandle_s target = meGetAndReserveHomeTarget(strategy, home.target, 1);
    if (target != nullptr) {
      scene::scenePinataTargetGroupHandleCopy(targets, &target, &home.handle);
    }
  }
  meApproachOrLoiter(strategy);
}

}  // namespace

// entityStrategyPinataAnimalIdGoMiningCanDo(strategy): 1 for a miner (389, or 18 with its helmet) that is awake and
// not busy (+1078 without +1161), else 0.
float entityStrategyPinataAnimalIdGoMiningCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t tag = actor->_pinata.tag;
  actor::actorBodyInst_s* body = ActorBody(actor);
  bool miner = tag == kTagMiner;
  if (!miner && tag == kTagMineable) {
    miner = pinataactor::pinataactorAccessoryHasAccessory(actor, kAccessoryHelmet) != 0;
  }
  if (!miner || BodyFlagAt(body, kBodyAwake) == 0) {
    return 0.0f;
  }
  if (BodyFlagAt(body, kBodyBusy) != 0 && BodyFlagAt(body, kBodyCalled) == 0) {
    return 0.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_82460998, entityStrategyPinataAnimalIdGoMiningCanDo);

// entityStrategyPinataAnimalIdGoMiningIntendToDo(strategy): 1 when the miner has a mine to work: the one it was
// offered, or the closest home that meets a mine's standards (a helper without one says it is out of work); a miner
// of tag 18 also needs its helmet. A called miner declines once (the call cleared).
float entityStrategyPinataAnimalIdGoMiningIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* offered = strategy->_selectorTryToDoTargets.avatar;
  actor::actorBodyInst_s* body = ActorBody(actor);
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  if (offered != nullptr) {
    strategy->_next.target = offered;
  } else {
    if (BodyFlagAt(body, kBodyCalled) != 0) {
      BodyFlagAt(body, kBodyCalled) = 0;
      return 0.0f;
    }
    avatar::avatarInst_s* mine = scene::meFindClose(actor->scene, actor, nullptr, 0, scene::meMatchPinataClass, &kClassHome, &kMineSearchFlags, 0, 0.0f, nullptr, 1, meDoesHomeMeetMineStandards, actor, nullptr);
    strategy->_next.target = mine;
    if (mine == nullptr) {
      if (actor->_pinata.tagClass == kTagClassHelper) {
        support::supportPinataHelperSendOutOfWorkAlert(actor, strategy);
      }
      return 0.0f;
    }
  }
  if (actor->_pinata.tag == kTagMineable && pinataactor::pinataactorAccessoryHasAccessory(actor, kAccessoryHelmet) == 0) {
    return 0.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_82460A28, entityStrategyPinataAnimalIdGoMiningIntendToDo);

// entityStrategyPinataAnimalIdGoMiningMessage(strategy, msg): an avatar going away (160, 316, 317) is forgotten as the
// mine or the booty made; query 536 answers the mine.
void entityStrategyPinataAnimalIdGoMiningMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  auto* message = reinterpret_cast<entityMsgAvatar_s*>(msg);
  const uint32_t id = msg->id;
  if (id == kMsgQueryBooty) {
    message->avatar = Mine(strategy);
    return;
  }
  if (!IsAvatarGoingAway(id)) {
    return;
  }
  if (message->avatar == Mine(strategy)) {
    strategy->_now.target = nullptr;
  }
  if (message->avatar == strategy->_goMining.createdAvatar) {
    strategy->_goMining.createdAvatar = nullptr;
  }
}
DETIP_NATIVE(sub_82461630, entityStrategyPinataAnimalIdGoMiningMessage);

// entityStrategyPinataAnimalIdGoMiningInit(strategy): the actor's timer scalar set to 1; the trip starts (sub state 91).
void entityStrategyPinataAnimalIdGoMiningInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor->_timer.scalar = 1.0f;
  StopCrossingReluctantSurfaces(AnimalMind(actor));
  strategy->_scout.mode = 0;
  SetSubState(strategy, kSubStateMoveToEntrance);
}
DETIP_NATIVE(sub_82460B60, entityStrategyPinataAnimalIdGoMiningInit);

// entityStrategyPinataAnimalIdGoMiningRelease(strategy): the mining sound forgotten, the item production and emitters
// tidied, the mine and the sub state forgotten. Stage 1 stops the sound with audioCueStop on the request's answer,
// which is 1, not a cue (avatarSfxRequestExecDefault answers whether it asked for the sound): the cue system finds no
// owner for it and does nothing, so only the word is cleared here.
void entityStrategyPinataAnimalIdGoMiningRelease(entityStrategyPinataAnimalInst_s* strategy) {
  entityMindPinataAnimalInst_s* mind = AnimalMind(strategy);
  if (strategy->_goMining.miningCue != 0) {
    strategy->_goMining.miningCue = 0;
  }
  meTidyUpItemProductionAndEmitters(strategy);
  StopCrossingReluctantSurfaces(mind);
  strategy->_now.target = nullptr;
  strategy->subState = 0;
}
DETIP_NATIVE(sub_82460BC8, entityStrategyPinataAnimalIdGoMiningRelease);

// entityStrategyPinataAnimalIdGoMining_meInitApproach(strategy, entrance): the miner moves to the mine's entrance (sub
// state 3, or 58 when it flies in); 0 when it cannot.
int32_t entityStrategyPinataAnimalIdGoMining_meInitApproach(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* entrance) {
  if (entityStrategyPinataAnimalHomeMoveToEntrance(strategy, entrance, 0, 0, 1.0f) == 0) {
    return 0;
  }
  SetSubState(strategy, strategy->_home.isFlyApproachingEntryTarget != 0 ? kSubStateWaitToEnter : kSubStateReachedEntrance);
  return 1;
}
DETIP_NATIVE(sub_82461778, entityStrategyPinataAnimalIdGoMining_meInitApproach);

// entityStrategyPinataAnimalIdGoMining_meHandleInterrupts(strategy): the interrupts the miner answers, each mask in
// turn: some only stop the trip (0x10000008, 0x10000002, 0x10000200), others ask for a strategy (0x10000040 1083,
// 0x10000010 1182, 0x10000100 1211, 0x10000800 1219, the last asked wins). A strategy asked is tried, else, as for a
// trip stopped, the miner does something else. 1 when the trip was interrupted.
int32_t entityStrategyPinataAnimalIdGoMining_meHandleInterrupts(entityStrategyPinataAnimalInst_s* strategy) {
  struct Interrupt {
    uint32_t mask;
    int32_t id;  // the strategy it leads to, 0 for one that only stops the trip
  };
  static constexpr Interrupt kInterrupts[] = {
      {0x10000008u, 0}, {0x10000040u, 1083}, {0x10000010u, 1182}, {0x10000002u, 0}, {0x10000100u, 1211}, {0x10000200u, 0}, {0x10000800u, 1219},
  };
  bool stop = false;
  int32_t next = kStrategyIdNone;
  for (const Interrupt& interrupt : kInterrupts) {
    if (entityStrategyPinataAnimalInterruptHandleSingle(strategy, interrupt.mask) != 0) {
      if (interrupt.id == 0) {
        stop = true;
      } else {
        next = interrupt.id;
      }
    }
  }
  if (next != kStrategyIdNone) {
    if (TryToDo(strategy, next) == 0) {
      DoSomething(strategy);
    }
    return 1;
  }
  if (!stop) {
    return 0;
  }
  DoSomething(strategy);
  return 1;
}
DETIP_NATIVE(sub_82461E28, entityStrategyPinataAnimalIdGoMining_meHandleInterrupts);

// entityStrategyPinataAnimalIdGoMining_meGetSafeSpot(strategy, spot): a free spot for an 11 wide cylinder between the
// parameters' two radii of spot (its centre, and where the spot found goes) in the garden. 1 when found.
int32_t entityStrategyPinataAnimalIdGoMining_meGetSafeSpot(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* spot) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const astar::aStarSurfaceTable_s* surfaces = &actor->_pathObject.pathObject->aStarInstance->surfaces;
  scene::sceneAStarWorkspace_s* astar = app::appSceneGetAStarWorkspace(actor->scene);
  const GoMiningParams_s* params = Params(strategy);
  const scene::sceneRegion_s* region = app::appSceneFindRegionById(garden::gardenMainGetScene(pinataactor::PinataActorOf(actor)->juice.garden), kRegionGarden);
  return scene::sceneAStarGetUnoccupiedCylinderWithinRadiusSource(astar, nullptr, spot, params->safeRadiusMin, params->safeRadiusMax, kSafeSpotSize, region, nullptr, spot, 1, 0, kSafeSpotSize, surfaces, 0, 0);
}
DETIP_NATIVE(sub_824628B0, entityStrategyPinataAnimalIdGoMining_meGetSafeSpot);

// entityStrategyPinataAnimalIdGoMining_meTryDigUpBooty(strategy): coins (699) dug up when the garden budget has room
// for them: made at a safe spot, with the flying mud thrown to where they appear.
void entityStrategyPinataAnimalIdGoMining_meTryDigUpBooty(entityStrategyPinataAnimalInst_s* strategy) {
  if (!CoinsFitBudget()) {
    return;
  }
  if (meCreateAvatarFromTag(strategy, kTagCoins) != 0) {
    meCreateMudFlyFx(strategy, &strategy->_goMining.createdAvatarPos);
  }
}
DETIP_NATIVE(sub_824621A0, entityStrategyPinataAnimalIdGoMining_meTryDigUpBooty);

// entityStrategyPinataAnimalIdGoMining_meSetSubState(strategy, subState): leaving the scouting (127) lets the miner
// cross reluctant surfaces again; any sub state but 6 and 75 forgets the digging sound. 6 hides the miner in the mine
// (then 75) and, for the miner (389), starts the dig timer with no booty waiting. 40 turns to the mine and is
// disappointed; 47 enters the mine as its home; 91 starts the approach (no mud flying); 95 hands over to the Home
// strategy's 83; 105 waits a minute and is disappointed; 127 scouts to a safe place in front of the mine, or picks
// something else when awake. A scout that cannot start gives up (40).
void entityStrategyPinataAnimalIdGoMining_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  for (;;) {
    actor::actorMindInst_s* mind = Mind(strategy);
    avatar::avatarInst_s* mindActor = mind->actor;
    if (strategy->subState == static_cast<int32_t>(kSubStateScout)) {
      entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(strategy), 1);
    }
    strategy->subState = static_cast<int32_t>(subState);
    if (subState != kSubStateMineEntered && subState != kSubStateMining && strategy->_goMining.miningCue != 0) {
      // Stage 1 stops the sound here with audioCueStop on the request's answer (see the Release).
      strategy->_goMining.miningCue = 0;
    }
    switch (static_cast<uint32_t>(strategy->subState)) {
      case kSubStateMineEntered: {
        AddTransitionGoal(mind, kTransitionHidden);
        strategy->subState = kSubStateMining;
        strategy->_home.target = Mine(strategy);
        if (mindActor->_pinata.tag != kTagMiner) {
          return;
        }
        const float time = Params(strategy)->digTime;
        const float scale = GardenTimeScale(Actor(strategy));
        strategy->_goMining.itemDelayTimer = 0.0f;
        strategy->_goMining.itemProductionTimer = time / scale * kDigTimeScale;
        return;
      }
      case kSubStateGiveUp: {
        actor::actorMindGoalListClear(mind);
        avatar::avatarInst_s* mine = Mine(strategy);
        if (mine != nullptr) {
          ml::mlVec pos;
          avatar::avatarPosGet(mine, &pos);
          support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
        }
        AddTransitionThenStand(mind, kTransitionDisappoint);
        return;
      }
      case kSubStateEnter:
        EnterMine(strategy);
        return;
      case kSubStateMoveToEntrance:
        strategy->_goMining.unknown_0C = -1;
        entityStrategyPinataAnimalIdGoMining_meInitApproach(strategy, Mine(strategy));
        return;
      case kSubStateDone:
        strategy->_home.target = Mine(strategy);
        entityStrategyPinataAnimalHome_meSetSubState(strategy, kHomeSubStateInside);
        return;
      case kSubStateMineClosed:
        AddLandAnywhere(mind, 3, kMineClosedWait, 0, 0);
        AddTransitionThenStand(mind, kTransitionDisappoint);
        return;
      case kSubStateScout: {
        if (BodyFlagAt(ActorBody(mindActor), kBodyAwake) != 0) {
          DoSomething(strategy);
          return;
        }
        const float reach = BodyReach(Body(strategy)) * 2.0f;
        ml::mlVec pos;
        // The distance is the byte of +1139 just tested (0).
        if (support::supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, &pos, 0, Mine(strategy), 1, 0, 0.0f, reach) != 0) {
          SetUpScout(strategy, &pos, AggressionScoutRange(strategy));
          if (entityStrategyPinataAnimalScout_meSetMode(strategy, 1) != 0) {
            return;
          }
        }
        subState = kSubStateGiveUp;
        continue;
      }
      default:
        return;
    }
  }
}
DETIP_NATIVE(sub_824617F0, entityStrategyPinataAnimalIdGoMining_meSetSubState);

// entityStrategyPinataAnimalIdGoMiningTick(strategy): on the way (3, 40, 58, 105, 127) the strategy's own interrupts
// come first (any handled ends the tick), then the moving ones one at a time; elsewhere the inside mask is handled.
// The trip runs as GoGym's does (3, 58, 127, 40, 105, 85, 76 and 79 into the mine as a home). In the mine (6, 75) the
// miner starts its digging sound and digs while the Home strategy keeps it in: a tag 18 miner only while a miner (389)
// is among the mine's residents, the miner unless it is busy and not called; otherwise it is done (95). Its dig timer
// turns up coins, its booty timer booty that fits the garden's budget, each thrown up with flying mud. Every tick but
// the ones that end early moves the flying mud on its throw and, once it falls to the ground, finishes the booty.
void entityStrategyPinataAnimalIdGoMiningTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  int32_t interrupted = 0;
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateReachedEntrance:
    case kSubStateGiveUp:
    case kSubStateWaitToEnter:
    case kSubStateMineClosed:
    case kSubStateScout:
      if (entityStrategyPinataAnimalIdGoMining_meHandleInterrupts(strategy) != 0) {
        return;
      }
      interrupted = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptsMoving);
      break;
    default:
      entityStrategyPinataAnimalInterruptHandleMask(strategy, &kInterruptsInside);
      break;
  }
  entityStrategyPinataAnimalGoMining_s& mining = strategy->_goMining;
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateReachedEntrance: {
      if (Mine(strategy) == nullptr) {
        SetSubState(strategy, kSubStateGiveUp);
        break;
      }
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        break;
      }
      if (reached != 0) {
        SetSubState(strategy, meIsAvailable(strategy, Mine(strategy)) != 0 ? kSubStateEnter : kSubStateGiveUp);
        break;
      }
      if (interrupted != 0) {
        entityStrategyPinataAnimalIdGoMining_meInitApproach(strategy, Mine(strategy));
        break;
      }
      if (strategy->_scout.mode == kScoutModeGivenUp) {
        entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(strategy), 0);
        SetSubState(strategy, kSubStateGiveUp);
        break;
      }
      SetSubState(strategy, kSubStateScout);
      break;
    }
    case kSubStateWaitToEnter: {
      avatar::avatarInst_s* mine = Mine(strategy);
      if (mine == nullptr) {
        strategy->subState = kSubStateGiveUp;
        break;
      }
      if (!GoalListEmpty(mind)) {
        break;
      }
      if (BodyFlagAt(ActorBody(actor), kBodyCanEnterMine) == 0 || meIsAvailable(strategy, mine) == 0) {
        strategy->subState = kSubStateGiveUp;
        break;
      }
      EnterMine(strategy);
      break;
    }
    case kSubStateScout: {
      uint32_t result = 0;
      if (entityStrategyPinataAnimalScoutTick(strategy, &result) == 0) {
        break;
      }
      SetSubState(strategy, Mine(strategy) != nullptr && result != 0 ? kSubStateMoveToEntrance : kSubStateGiveUp);
      break;
    }
    case kSubStateGiveUp:
    case kSubStateMineClosed:
      if (GoalListEmpty(mind)) {
        DoSomething(strategy);
      }
      break;
    case kSubStateMoveToEntrance:
      DoSomething(strategy);
      break;
    case kSubStateWaitForGround:
      if (BodyFlagAt(ActorBody(actor), kBodyOnGround) == 0) {
        SetSubState(strategy, kSubStateGiveUp);
        break;
      }
      strategy->subState = kSubStateGiveUp;
      break;
    case kSubStateEntering:
      if (entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy) != 0 && strategy->subState == kHomeSubStateEntered) {
        SetSubState(strategy, kSubStateMineEntered);
      }
      break;
    case kSubStateLeaving:
      if (entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy) != 0) {
        DoSomething(strategy);
        return;
      }
      break;
    case kSubStateMineEntered:
    case kSubStateMining: {
      if (actor->_pinata.tag == kTagMiner && mining.miningCue == 0) {
        char name[128] = {};
        std::memcpy(name, kMiningCueName, sizeof(kMiningCueName));
        mining.miningCue = avatar::avatarSfxRequestExecDefault(Mine(strategy), kSfxChannelMining, name, 0, 0, 0, 1.0f);
      }
      if (entityStrategyPinataAnimalHomeAtHomeTickX(strategy) == 0) {
        break;
      }
      const int32_t tag = actor->_pinata.tag;
      avatar::avatarInst_s* mine = Mine(strategy);
      bool keepDigging = false;
      if (tag == kTagMineable) {
        for (uint32_t i = 0; i < 5; ++i) {
          avatar::avatarInst_s* resident = entityAvatarPinataHomeGetResident(mine, i);
          if (resident != nullptr && resident->_pinata.tag == kTagMiner) {
            keepDigging = true;
            break;
          }
        }
      } else if (tag == kTagMiner) {
        const bool busy = BodyFlagAt(body, kBodyBusy) != 0 || BodyFlagAt(body, kBodyWorking) != 0;
        keepDigging = !(busy && BodyFlagAt(body, kBodyCalled) == 0);
      }
      if (!keepDigging) {
        SetSubState(strategy, kSubStateDone);
        break;
      }
      if (RunDownTimer(&mining.itemProductionTimer, actor)) {
        entityStrategyPinataAnimalIdGoMining_meTryDigUpBooty(strategy);
        SetDigTimer(strategy, actor);
        const float time = Params(strategy)->bootyTime;
        mining.itemDelayTimer = time / GardenTimeScale(actor) * kBootyTimeScale;
      }
      if (mining.unknown_0C != -1 || !RunDownTimer(&mining.itemDelayTimer, actor)) {
        break;
      }
      const int32_t booty = meSelectBooty(strategy);
      if (booty == 1) {
        break;
      }
      const int32_t kind = support::supportPinataTagClassify(booty);
      if (garden::gardenBudgetGetIsTagAvailable(booty, kind) != 0 && meCreateAvatarFromTag(strategy, booty) != 0) {
        meCreateMudFlyFx(strategy, &mining.createdAvatarPos);
      }
      break;
    }
    default:
      if (entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy) != 0 && strategy->subState == kHomeSubStateEntered) {
        DoSomething(strategy);
      }
      return;
  }

  // The flying mud: moved by its velocity, which gravity pulls down, the emitter following; on the ground the booty is
  // finished.
  if (mining.unknown_0C == -1) {
    return;
  }
  const GoMiningParams_s* params = Params(strategy);
  // Frame rate fix: the original moves the mud by its velocity and then takes the gravity off it each frame, so above
  // 30 fps it flew and landed sooner. Over a part of a console frame it moves along the same arc.
  const float frames = frame_rate::ConsoleFrames(frame_rate::FrameSeconds());
  const float fall = params->gravity * frames;
  mining.mudFlyPos.x += mining.mudFlyVel.x * frames;
  mining.mudFlyPos.y += mining.mudFlyVel.y * frames - fall * (frames - 1.0f) * 0.5f;
  mining.mudFlyPos.z += mining.mudFlyVel.z * frames;
  fx::fxNextGenEmitter_s* emitter = MudFlyEmitter(strategy);
  mining.mudFlyVel.y -= fall;
  emitter->basePos = mining.mudFlyPos;
  if (!(mining.mudFlyPos.y > 0.0f)) {
    meTidyUpItemProductionAndEmitters(strategy);
  }
}
DETIP_NATIVE(sub_82460C30, entityStrategyPinataAnimalIdGoMiningTick);

}  // namespace detip::native::entity
