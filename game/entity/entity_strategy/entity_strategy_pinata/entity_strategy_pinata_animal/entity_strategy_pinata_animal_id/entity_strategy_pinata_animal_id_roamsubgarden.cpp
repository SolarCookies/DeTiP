// entity_strategy_pinata_animal_id_roamsubgarden, native: the strategy where a wild animal roams a sub garden, going
// for the bait of the player's traps (stage 1 game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_roamsubgarden.cpp).

#include <cstdint>
#include <optional>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/app/app_trap_areas.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trap/entity_avatar_pinata_trap_types.h"
#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id09.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/generator2/generator2.h"
#include "game/modding/worlds/world_visitors.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/traps_manager/traps_manager_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The pinata body's flag bytes this strategy reads (pinataactorBodyInst_s.flags, by their guest offset less 1040).
constexpr uint32_t kFlagWild = 27;   // +1067
constexpr uint32_t kFlagAwake = 99;  // +1139

constexpr uint32_t kStateWander = 3;
constexpr uint32_t kStateRoam = 43;
constexpr uint32_t kStateGoForTarget = 46;
constexpr uint32_t kStateBaited = 48;
constexpr uint32_t kStatePickSpot = 55;
constexpr uint32_t kStateAppear = 91;

constexpr uint32_t kStrategyRoamSubGarden = 1192;
constexpr int32_t kStrategyGetCaught = 1103;
constexpr uint32_t kEatModeStart = 24;
constexpr uint32_t kTrapSprung = 3;
constexpr uint32_t kRegionSafe = 3;
constexpr uint32_t kMsgYoink = 160;  // an avatar taken
constexpr uint32_t kInterruptMask = 0x10000080;
constexpr float kRoamBlockTime = 4.0f;    // 0x8216118C
constexpr float kBaitReappearTime = 5.0f;  // 0x820E6E90

// The food source's reference count (bits 23 to 27 of its flags).
constexpr uint32_t kFoodSourceRefMask = 0x0F800000u;
constexpr uint32_t kFoodSourceRefOne = 0x00800000u;

constexpr float kClipInset = 8.0f;   // 0x82152408
constexpr float kNearMin = 0.01f;    // 0x820E62A4 (0x3C23D70A)

// The search for bait: any pinata of tag 1 in the trap class (2048), the flags (0x800, 4, 0).
constexpr int32_t kBaitTag = 1;
constexpr uint32_t kBaitClass = 2048;
constexpr scene::scenePinataSearchFlags_s kBaitSearch = {kBaitClass, 4, 0};

uint8_t* Flags(actor::actorBodyInst_s* body) {
  return pinataactor::PinataBodyOf(body)->flags;
}

// The trap of the traps manager's list that holds an avatar (its trap avatar, or its bait), null for none.
traps::trapData_s* FindTrap(avatar::avatarInst_s* avatar, bool byBait) {
  ds::dsList2_s* list = traps::trapsManagerGetTraps();
  for (uint8_t* block = list->base; block < list->top; block += list->blockSize) {
    auto* trap = reinterpret_cast<traps::trapData_s*>(block);
    if ((byBait ? trap->bait.get() : trap->avatar.get()) == avatar) {
      return trap;
    }
  }
  return nullptr;
}

// Native only: what the visitors of a mod's world say of a bait, no answer anywhere else.
std::optional<bool> LikesBaitOfWorld(const avatar::avatarInst_s* actor, const avatar::avatarInst_s* bait) {
  if (bait == nullptr) {
    return std::nullopt;
  }
  return modding::worlds::VisitorLikesBait(app::appSceneGetThreadId(actor->scene), actor->_pinata.tag, bait->_pinata.tag);
}

// Native only: whether the animal roams on for as long as the player sees it, however many spots it had. The land of a
// mod's trap area has no path a visitor could leave by, so there it goes when nobody looks.
bool RoamsWhileSeen(const avatar::avatarInst_s* actor) {
  return app::IsModTrapArea(app::appSceneGetThreadId(actor->scene)) && (actor->_draw.visibilityFlags & 1) != 0;
}

// meCustomSearchFindBait(strategy, avatar) (8248CEC0): whether the animal's tag likes the avatar's tag as bait.
int32_t meCustomSearchFindBait(void* context, avatar::avatarInst_s* avatar) {
  const avatar::avatarInst_s* const actor = Actor(static_cast<entityStrategyPinataAnimalInst_s*>(context));
  if (const std::optional<bool> likes = LikesBaitOfWorld(actor, avatar)) {
    return *likes ? 1 : 0;
  }
  return support::supportPinataTagDoesAnimalLikeBait(actor->_pinata.tag, avatar->_pinata.tag);
}
DETIP_NATIVE(sub_8248CEC0, meCustomSearchFindBait);

// meReleaseBait(strategy) (name proposed, 8248CED0 has none in IDA): the claimed trap's entry in the traps manager's
// list, unless it was triggered, set to let the bait reappear: the animal forgotten, the animal tag none (1), a five
// second bait life; the claim forgotten. A trap the list no longer has gives a null entry, which the original still
// reads and writes (guest address 0); natively it is skipped.
void meReleaseBait(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* claimed = strategy->_roamSubGarden.trap;
  if (claimed == nullptr) {
    return;
  }
  traps::trapData_s* trap = FindTrap(claimed, false);
  if (trap != nullptr && trap->trapTriggered == 0) {
    trap->animal = nullptr;
    trap->animalTag = 1;
    trap->baitLife = kBaitReappearTime;
  }
  strategy->_roamSubGarden.trap = nullptr;
}
DETIP_NATIVE(sub_8248CED0, meReleaseBait);

// meFindBait(strategy): the closest bait the animal likes (a pinata of the trap class within the mind's eyesight,
// meCustomSearchFindBait) becomes the target; the traps manager's entry of the trap it baits, when that trap is not
// walked into and its bait life is clear, is claimed by the animal. 1 with a target (its position on the ground the
// spot to go to), else 0.
int32_t meFindBait(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityMindPinataAnimalInst_s* mind = AnimalMind(actor);
  avatar::avatarInst_s* target = scene::scenePinataSearchFindClosestPinataTagCustom(actor->scene, actor, nullptr, kBaitTag, kBaitClass, nullptr, &kBaitSearch, meCustomSearchFindBait, mind->_eyesight.range, strategy);
  strategy->_roamSubGarden.bait = target;
  if (target == nullptr) {
    strategy->_roamSubGarden.bait = nullptr;
    strategy->_roamSubGarden.baitFound = 0;
    return 0;
  }
  avatar::avatarInst_s* trapAvatar = nullptr;
  traps::trapData_s* baited = FindTrap(target, true);
  if (baited != nullptr) {
    trapAvatar = baited->avatar.get();
    if (trapAvatar != nullptr) {
      // A trap missing from the list gives a null entry, which the original reads and writes (guest address 0).
      traps::trapData_s* own = FindTrap(trapAvatar, false);
      if (own != nullptr) {
        if (own->animal != nullptr || !(own->baitLife == 0.0f)) {
          strategy->_roamSubGarden.bait = nullptr;
          strategy->_roamSubGarden.baitFound = 0;
          return 0;
        }
        own->animal = actor;
        own->animalTag = actor->_pinata.tag;
      }
    }
  }
  avatar::avatarPosGet(strategy->_roamSubGarden.bait, &strategy->_roamSubGarden.position);
  strategy->_roamSubGarden.position.y = 0.0f;
  strategy->_roamSubGarden.trap = trapAvatar;
  strategy->_roamSubGarden.baitFound = 1;
  return 1;
}
DETIP_NATIVE(sub_8248CD78, meFindBait);

}  // namespace

// entityStrategyPinataAnimalIdRoamSubGardenCanDo(strategy): 1 for an awake wild animal in a sub garden, else 0.
float entityStrategyPinataAnimalIdRoamSubGardenCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (support::supportSceneIsThisASubGardenScene(actor->scene) != 0) {
    actor::actorBodyInst_s* body = ActorBody(actor);
    if (Flags(body)[kFlagWild] != 0 && Flags(body)[kFlagAwake] != 0) {
      return 1.0f;
    }
  }
  return 0.0f;
}
DETIP_NATIVE(sub_8248C4D0, entityStrategyPinataAnimalIdRoamSubGardenCanDo);

// entityStrategyPinataAnimalIdRoamSubGardenInit(strategy): the animal fully appeared (its generator told), then the
// appear state.
void entityStrategyPinataAnimalIdRoamSubGardenInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor->_timer.scalar = 1.0f;
  strategy->_eat.mode = 0;
  generator2::generator2GeneratorSetAnimalAppearedSuccessfully(actor, 1);
  entityStrategyPinataAnimalIdRoamSubGarden_meSetSubState(strategy, kStateAppear);
}
DETIP_NATIVE(sub_8248C540, entityStrategyPinataAnimalIdRoamSubGardenInit);

// entityStrategyPinataAnimalIdRoamSubGardenRelease(strategy): a pending eat logged, the food source cleaned up and the
// sub state cleared.
void entityStrategyPinataAnimalIdRoamSubGardenRelease(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->_eat.rememberEating != 0) {
    avatar::avatarInst_s* actor = Actor(strategy);
    entityStrategyPinataAnimalEat_meLogEat(strategy, actor, ActorBody(actor), strategy->_eat.foodSource);
    strategy->_eat.rememberEating = 0;
  }
  entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
  strategy->subState = 0;
}
DETIP_NATIVE(sub_8248C598, entityStrategyPinataAnimalIdRoamSubGardenRelease);

// entityStrategyPinataAnimalIdRoamSubGardenMessage(strategy, msg): a yoink of the target forgets it (going back to
// roaming when the animal was heading for it); a yoink of the trap forgets the trap.
void entityStrategyPinataAnimalIdRoamSubGardenMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  if (msg->id != kMsgYoink) {
    return;
  }
  avatar::avatarInst_s* taken = reinterpret_cast<pinataactor::pinataactorMsgAvatar_s*>(msg)->avatar;
  if (taken == strategy->_roamSubGarden.bait) {
    const int32_t state = strategy->subState;
    strategy->_roamSubGarden.bait = nullptr;
    if (state == static_cast<int32_t>(kStateGoForTarget)) {
      entityStrategyPinataAnimalIdRoamSubGarden_meSetSubState(strategy, kStateRoam);
    }
  }
  if (taken == strategy->_roamSubGarden.trap) {
    strategy->_roamSubGarden.trap = nullptr;
  }
}
DETIP_NATIVE(sub_8248C930, entityStrategyPinataAnimalIdRoamSubGardenMessage);

// entityStrategyPinataAnimalIdRoamSubGardenExitInterrupted(strategy): sub state 48, the trap released, and when an
// interrupt is being handled the roam strategy is blocked for 4 seconds.
void entityStrategyPinataAnimalIdRoamSubGardenExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->subState = static_cast<int32_t>(kStateBaited);
  meReleaseBait(strategy);
  if (entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptMask) != 0) {
    entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, static_cast<int32_t>(kStrategyRoamSubGarden), kRoamBlockTime);
  }
}
DETIP_NATIVE(sub_8248C998, entityStrategyPinataAnimalIdRoamSubGardenExitInterrupted);

// entityStrategyPinataAnimalIdRoamSubGarden_meFindSafePointNear(strategy, out) (sub_8248C3E0, unnamed in IDA;
// ReturnToGarden reads the result): the point near the animal's position (clipped into its garden region, 8 units in)
// it can stand on: a near point within 0.01 to six of its scaled radii, else the nearest safe point of region 3.
// Nonzero when one was found.
int32_t entityStrategyPinataAnimalIdRoamSubGarden_meFindSafePointNear(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out) {
  avatar::avatarInst_s* actor = Actor(strategy);
  pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  garden::gardenMain_s* region = juice != nullptr ? juice->garden : nullptr;
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  garden::gardenRegionClipOffset(region, kRegionSafe, &pos, kClipInset);
  actor::actorBodyInst_s* body = Body(strategy);
  const float scaled = body->actor->scale.z * body->radius;
  const float radius = scaled * 2.0f * 3.0f;
  const int32_t found = support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, out, &pos, 0, kRegionSafe, 0, 0, kNearMin, radius);
  if (found != 0) {
    return found;
  }
  return support::supportPinataActorGetNearestSafeInRegion(Actor(strategy), out, kRegionSafe, 0, 1);
}
DETIP_NATIVE(sub_8248C3E0, entityStrategyPinataAnimalIdRoamSubGarden_meFindSafePointNear);

// entityStrategyPinataAnimalIdRoamSubGardenTick(strategy): the appear (91) picks a spot (55), which wanders (3) when
// it found one, else is done (43). While wandering the bait timer runs down and the animal looks for bait when it
// runs out; a walk that ends at the trap springs it (the trap told it caught the animal, which tries GetCaught), and a
// failed one is done. The eat of the bait (46) wanders on when it was not eaten up. Done releases the trap and picks
// something else.
void entityStrategyPinataAnimalIdRoamSubGardenTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateAppear:
      entityStrategyPinataAnimalIdRoamSubGarden_meSetSubState(strategy, kStatePickSpot);
      return;
    case kStatePickSpot:
      entityStrategyPinataAnimalIdRoamSubGarden_meSetSubState(strategy, strategy->_roamSubGarden.positionFound != 0 ? kStateWander : kStateRoam);
      return;
    case kStateWander: {
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        if (strategy->_roamSubGarden.trap != nullptr) {
          return;
        }
        const float left = strategy->_roamSubGarden.baitTimer - actor->_timer.secs;
        strategy->_roamSubGarden.baitTimer = left;
        if (left > 0.0f) {
          return;
        }
        strategy->_roamSubGarden.baitTimer = left + strategy->_roamSubGarden.baitTimerReset;
        if (meFindBait(strategy) != 0) {
          entityStrategyPinataAnimalIdRoamSubGarden_meSetSubState(strategy, kStateGoForTarget);
        }
        return;
      }
      if (reached == 0) {
        entityStrategyPinataAnimalIdRoamSubGarden_meSetSubState(strategy, kStateRoam);
        return;
      }
      avatar::avatarInst_s* trap = strategy->_roamSubGarden.trap;
      if (trap == nullptr) {
        entityStrategyPinataAnimalIdRoamSubGarden_meSetSubState(strategy, kStatePickSpot);
        return;
      }
      TrapOf(trap)->animalTrapped = traps::trapsManagerAnimalWalksIn(trap, actor);
      entityAvatarPinataTrap_meSetMode(trap, kTrapSprung);
      if (TrapOf(trap)->animalTrapped == 0) {
        entityStrategyPinataAnimalIdRoamSubGarden_meSetSubState(strategy, kStateBaited);
        return;
      }
      if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyGetCaught, &strategy->_selector) == 0) {
        entityStrategyPinataAnimalIdRoamSubGarden_meSetSubState(strategy, kStateRoam);
      }
      return;
    }
    case kStateGoForTarget: {
      uint32_t reached = 0;
      uint32_t abandoned = 0;
      if (entityStrategyPinataAnimalEatTick(strategy, &reached, &abandoned) == 0) {
        return;
      }
      if (reached == 0 || abandoned != 0) {
        entityStrategyPinataAnimalIdRoamSubGarden_meSetSubState(strategy, kStateRoam);
        return;
      }
      strategy->_roamSubGarden.positionFound = 1;
      entityStrategyPinataAnimalIdRoamSubGarden_meSetSubState(strategy, kStateWander);
      return;
    }
    case kStateRoam:
      meReleaseBait(strategy);
      DoSomething(strategy);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8248C5F8, entityStrategyPinataAnimalIdRoamSubGardenTick);

// entityStrategyPinataAnimalIdRoamSubGarden_meSetSubState(strategy, state): the appear (91) forgets the spots; picking
// a spot (55) chooses a near point to wander to, up to the parameters' count of times, at the parameters' distances
// scaled by the species' own, and forgets the target and the trap; the wander (3) starts the bait timer the first time
// and walks to the spot; the eat (46) eats the target's food source, picking a spot again (55) when it cannot.
void entityStrategyPinataAnimalIdRoamSubGarden_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  const auto* params = reinterpret_cast<const RoamSubGardenParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyRoamSubGarden));
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->subState = static_cast<int32_t>(state);
  switch (state) {
    case kStateAppear:
      strategy->_roamSubGarden.roamCount = 0;
      strategy->_roamSubGarden.positionFound = 0;
      return;
    case kStatePickSpot: {
      if (strategy->_roamSubGarden.roamCount < params->spotCount || RoamsWhileSeen(actor)) {
        ml::mlVec pos;
        avatar::avatarPosGet(actor, &pos);
        const stats::statsActorCommon_s* stats = stats::StatsAs<stats::statsActorCommon_s>(pinataactor::OwnJuiceStats(actor));
        const float far = params->spotFar * stats::statsActorCommonGetRoamFarScale(stats);
        const float close = params->spotClose * stats::statsActorCommonGetRoamCloseScale(stats);
        strategy->_roamSubGarden.positionFound = static_cast<uint32_t>(support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &strategy->_roamSubGarden.position, &pos, 1, 0, 0, 0, close, far));
        ++strategy->_roamSubGarden.roamCount;
      }
      strategy->_roamSubGarden.bait = nullptr;
      strategy->_roamSubGarden.trap = nullptr;
      return;
    }
    case kStateWander: {
      strategy->_roamSubGarden.positionFound = 0;
      if (strategy->_roamSubGarden.baitTimer == 0.0f) {
        strategy->_roamSubGarden.baitTimer = params->baitInterval;
        strategy->_roamSubGarden.baitTimerReset = params->baitInterval;
      }
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      context.urgency = 1.0f;  // 0x8215C734
      context.ignoreCloseEnoughCheck = 1;
      meMoveToPosition(&context, &strategy->_roamSubGarden.position);
      return;
    }
    case kStateGoForTarget: {
      strategy->_roamSubGarden.baitFound = 0;
      scene::scenePinataFoodSource_s* source = support::supportPinataMsg_Send_GetFoodSource(strategy->_roamSubGarden.bait);
      if (source != nullptr) {
        const uint32_t flags = source->flags;
        source->flags = (flags & ~kFoodSourceRefMask) | ((flags + kFoodSourceRefOne) & kFoodSourceRefMask);
        strategy->_eat.foodSource = source;
        strategy->_eat.hasOpenedFoodSourceRef = 1;
      } else {
        strategy->_eat.foodSource = nullptr;
        // Native only: a bait of a mod's world need not be food; the animal goes to it as it goes to one it has eaten.
        if (LikesBaitOfWorld(actor, strategy->_roamSubGarden.bait).value_or(false)) {
          strategy->_roamSubGarden.positionFound = 1;
          entityStrategyPinataAnimalIdRoamSubGarden_meSetSubState(strategy, kStateWander);
          return;
        }
      }
      if (entityStrategyPinataAnimalEatBegin(strategy, kEatModeStart) == 0) {
        entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
        entityStrategyPinataAnimalIdRoamSubGarden_meSetSubState(strategy, kStatePickSpot);
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_8248C9F8, entityStrategyPinataAnimalIdRoamSubGarden_meSetSubState);

}  // namespace detip::native::entity
