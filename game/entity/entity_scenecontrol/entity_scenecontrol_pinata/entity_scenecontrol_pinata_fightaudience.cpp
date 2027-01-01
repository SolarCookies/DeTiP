// entity_scenecontrol_pinata_fightaudience, native: the pinata fight audience scene controller: the animals near a
// fight's stage gather round it, each backing one fighter, react to the hits and the result, watch a distraction, may
// pick a fight of their own afterwards, and turn on the player who spoils the fight.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fightaudience.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_serialise.h"
#include "game/pinataactor/pinataactor.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_fight_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr int32_t kStrategyFightAudience = 1141;
constexpr float kWaitSeconds = 0.5f;          // 0x820CC70C
constexpr float kTurnSeconds = 2.0f;          // 0x820E6F80
constexpr uint32_t kHappyFightEvent = 19;
constexpr uint32_t kHappyFightAmount = 32000;
constexpr uint32_t kNodeFightAudienceUnit = 46017;  // fightAudienceUnit_s

// The interrupts a member handles (0x820E725C): it leaves the audience on the first, the second is only handled.
constexpr entity::interruptMask_s kInterruptsLeave = {{0x1758014Fu, 0x20000000u}};
constexpr entity::interruptMask_s kInterruptsHandled = {{0x18A7FEB0u, 0x200007FFu}};

// The search flags of the audience's search for members (0x820DA08C), and its filter: a tag class and a tag.
constexpr scene::scenePinataSearchFlags_s kSearchFlags = {0, 0, 0};
struct audienceSearchFilter_s {
  int32_t tagClass;
  int32_t tag;
};

// Message 516: the audience an animal joined.
struct audienceMsgJoined_s {
  obj::objMsg_s header;
  Ptr<scene::sceneControlObjInst_s> audience;
};

// Message 164: a controller removed. Message 467: a projectile hit a fighter.
struct audienceMsgController_s {
  obj::objMsg_s header;
  Ptr<scene::sceneControlObjInst_s> controller;
};

struct audienceMsgProjectileHit_s {
  obj::objMsg_s header;
  uint32_t hit;
  Ptr<avatar::avatarInst_s> fighter;
};

// The units of a list from its base up to its top, the top read again each step.
template <typename Visit>
void ForEachUnit(ds::dsList2_s& list, Visit visit) {
  for (uint8_t* unit = list.base; unit < list.top.get(); unit += list.blockSize) {
    visit(reinterpret_cast<fightAudienceUnit_s*>(unit));
  }
}

// The units of the side whose index sits at `side`, the index, the list and its top read again each step.
template <typename Visit>
void ForEachSideUnit(entitySceneControlPinataFightAudienceInst_s* inst, const uint32_t& side, Visit visit) {
  for (uint8_t* unit = inst->fighterSupport[side].base; unit < inst->fighterSupport[side].top.get(); unit += inst->fighterSupport[side].blockSize) {
    visit(reinterpret_cast<fightAudienceUnit_s*>(unit));
  }
}

// The fight's stage while both fighters are there, else null.
support::supportPinataStage_s* FightStage(entitySceneControlPinataFightAudienceInst_s* inst) {
  entitySceneControlPinataFight2Inst_s* const fight = inst->fight2Controller;
  if (fight->fighter[0].actor == nullptr || fight->fighter[1].actor == nullptr) {
    return nullptr;
  }
  return fight->stage;
}

// An actor's strategy made the fight audience's (1141): set properly while it is in a scene, else just the id.
void SetAudienceStrategy(entity::entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->_strategy.actor->scene != nullptr) {
    actor::actorStrategyInstSetStrategyId(AsActorStrategy(strategy), kStrategyFightAudience);
  } else {
    strategy->_strategy.initialStrategyId = kStrategyFightAudience;
  }
}

// A member's reaction three times over: it waits to stand, then the transition.
void AddReactions(actor::actorMindInst_s* mind, const char* transition) {
  for (uint32_t i = 0; i < 3; ++i) {
    AddWaitForStandingGoal(mind);
    AddTransitionGoal(mind, transition);
  }
}

// A draw of this thread's random numbers against `chance` (mlRndInstFloat).
bool RandomChance(float chance) {
  return ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), chance) != 0;
}

// A member done with the fight: it is being removed and counts no more.
void LeaveAudience(entitySceneControlPinataFightAudienceInst_s* inst, fightAudienceUnit_s* unit) {
  unit->isBeingRemoved = 1;
  --inst->audienceCount;
}

// The happy meter's fight event for a member's body.
void AddFightHappyEvent(avatar::avatarInst_s* actor) {
  entity::entityBodyPinataInst_s* const body = EntityBodyOf(actor);
  entity::entityBodyPinataAddHappyMeterEvent(body, &body->_happyMeter, kHappyFightEvent, kHappyFightAmount);
}

// The tag group a pinata's reactions are in (its juice's reaction unit's group), null without one.
const ds::dsList2_s* ReactionGroup(avatar::avatarInst_s* avatar) {
  const auto* const juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
  support::supportPinataTagGroup_Unit_s* const unit = juice->reactionUnit;
  return unit != nullptr ? support::supportPinataTagGroupUnitGetGroup(unit) : nullptr;
}

// Whether `actor` likes `fighter`: the fighter's base tag is in the actor's liked group (1024), the actor's base tag in
// the fighter's (4096), or either has a reaction to the other.
bool Likes(avatar::avatarInst_s* actor, avatar::avatarInst_s* fighter) {
  constexpr uint32_t kGroupLiked = 1024;
  constexpr uint32_t kGroupLikedBy = 4096;
  if (fighter->_pinata.tag != 1) {
    const ds::dsList2_s* const group = ReactionGroup(actor);
    if (group != nullptr && support::supportPinataTagGroupIsTagInGroup(support::supportPinataAnimalGetBaseTag(fighter->_pinata.tag), group, kGroupLiked) != 0) {
      return true;
    }
  }
  if (actor->_pinata.tag != 1) {
    const ds::dsList2_s* const group = ReactionGroup(fighter);
    if (group != nullptr && support::supportPinataTagGroupIsTagInGroup(support::supportPinataAnimalGetBaseTag(actor->_pinata.tag), group, kGroupLikedBy) != 0) {
      return true;
    }
  }
  if (support::supportPinataObjHasReactionTo(fighter, actor, kGroupLiked) != 0) {
    return true;
  }
  return support::supportPinataObjHasReactionTo(actor, fighter, kGroupLikedBy) != 0;
}

void meCheckListsForRemoval(entitySceneControlPinataFightAudienceInst_s* inst);
void meWatchDistraction(fightAudienceUnit_s* unit, entitySceneControlPinataFightAudienceInst_s* inst);
uint32_t meTryStartNewFight(entitySceneControlPinataFightAudienceInst_s* inst, fightAudienceUnit_s* unit);
void meProjectileHit(entitySceneControlPinataFightAudienceInst_s* inst, avatar::avatarInst_s* fighter);
void meSetupAudienceMembers(entitySceneControlPinataFightAudienceInst_s* inst);
void mePostFightTick(entitySceneControlPinataFightAudienceInst_s* inst);
void meAnnoyedAtPlayer(fightAudienceUnit_s* unit);

// meGetSize(sizeInfo): an instance and its parameters (240 and 216 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataFightAudienceInst_s, entitySceneControlPinataFightAudienceParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823CE5E8, meGetSize);

// meInstConstruct(inst, params, isSerialising): a new audience keeps its fight, has no members and the best fight
// ability of the two fighters, with an empty list for each side. Always 1.
int32_t meInstConstruct(entitySceneControlPinataFightAudienceInst_s* inst, const entitySceneControlPinataFightAudienceParams_s* params, int32_t isSerialising) {
  if (isSerialising != 0) {
    return 1;
  }
  uint8_t ability = 0;
  inst->audienceCount = 0;
  inst->maxFightAbility = 0;
  inst->fight2Controller = params->fight;
  for (uint32_t side = 0; side < 2; ++side) {
    pinataactor::pinataactorStatsGetFightAbility(inst->fight2Controller->fighter[side].actor, &ability);
    const int32_t value = ability;
    inst->maxFightAbility = std::max(inst->maxFightAbility, value);
    ds::dsList2ConstructX(&inst->fighterSupport[side], static_cast<int32_t>(sizeof(fightAudienceUnit_s)), 1, 0);
  }
  return 1;
}
DETIP_NATIVE(sub_823CE688, meInstConstruct);

// meIsActorEligableForAudience(actorSlot, inst): a mature animal with no owner and no controller that does not take the
// fight's own selector (1182) and is free for interaction joins the audience, unless it is a member already.
void meIsActorEligableForAudience(Ptr<avatar::avatarInst_s>* actorSlot, entitySceneControlPinataFightAudienceInst_s* inst) {
  avatar::avatarInst_s* const actor = *actorSlot;
  if (actor->_pinata.isMature == 0 || support::supportPinataMsg_Send_GetOwner(actor) != 0) {
    return;
  }
  entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(actor);
  if (strategy->_controller != nullptr || entity::entityStrategyPinataSelectorTryToDo(strategy, 1182, &strategy->_selector) != 0) {
    return;
  }
  if (support::supportPinataMsg_Send_IsAvailableForInteraction(actor) == 0) {
    return;
  }
  fightAudienceUnit_s* member = nullptr;
  for (uint32_t side = 0; side < 2 && member == nullptr; ++side) {
    ds::dsList2_s& list = inst->fighterSupport[side];
    uint8_t* const top = list.top;
    for (uint8_t* entry = list.base; entry < top; entry += list.blockSize) {
      auto* const unit = reinterpret_cast<fightAudienceUnit_s*>(entry);
      if (unit->actor.get() == actor) {
        member = unit;
        break;
      }
    }
  }
  if (member == nullptr) {
    meRegisterAudienceMember(inst, actor);
  }
}
DETIP_NATIVE(sub_823CF120, meIsActorEligableForAudience);

// meMoveFightAudienceTick(inst): each member on its way that accepted the invite moves on; one that arrives is in
// position, one that cannot get there (the move's result 0) is being removed and no longer counts.
void meMoveFightAudienceTick(entitySceneControlPinataFightAudienceInst_s* inst) {
  uint32_t result = 0;
  for (ds::dsList2_s& list : inst->fighterSupport) {
    ForEachUnit(list, [&](fightAudienceUnit_s* unit) {
      if (unit->inPosition != 0 || unit->acceptedInvite == 0) {
        return;
      }
      if (entity::entityStrategyPinataAnimalMoveTickX(AnimalStrategyOf(unit->actor), &result) != 0) {
        unit->inPosition = 1;
      }
      if (result == 0) {
        unit->isBeingRemoved = 1;
        --inst->audienceCount;
      }
    });
  }
}
DETIP_NATIVE(sub_823CF3E8, meMoveFightAudienceTick);

// meFindAndRemoveAvatar(inst, avatar): the removed avatar's unit (the first in each list) is being removed and no
// longer counts; when it was the distraction the audience forgets it, and leaves watching it (mode 5 to 0).
void meFindAndRemoveAvatar(entitySceneControlPinataFightAudienceInst_s* inst, avatar::avatarInst_s* avatar) {
  for (ds::dsList2_s& list : inst->fighterSupport) {
    uint8_t* const top = list.top;
    for (uint8_t* entry = list.base; entry < top; entry += list.blockSize) {
      auto* const unit = reinterpret_cast<fightAudienceUnit_s*>(entry);
      if (unit->actor.get() == avatar) {
        unit->runDoSomething = 0;
        unit->isBeingRemoved = 1;
        --inst->audienceCount;
        break;
      }
    }
  }
  if (inst->distractionActor.get() != avatar) {
    return;
  }
  const int32_t mode = inst->mode;
  inst->distractionActor = nullptr;
  if (mode == kAudienceModeDistracted) {
    entitySceneControlPinataFightAudience_meSetMode(inst, kAudienceModeGather);
  }
}
DETIP_NATIVE(sub_823CF490, meFindAndRemoveAvatar);

// meAddReactionGoal(unit, cheer): a member that accepted the invite waits half a second, then cheers (when its side won
// and none of its family fought) or is disappointed.
void meAddReactionGoal(fightAudienceUnit_s* unit, const uint32_t* cheer) {
  if (unit->acceptedInvite == 0) {
    return;
  }
  actor::actorMindInst_s* const mind = MindOf(unit->actor);
  AddWaitGoal(mind, 0.0f, kWaitSeconds);
  const bool cheers = unit->parentChildIsFighting == 0 && *cheer != 0;
  AddTransitionGoal(mind, cheers ? kTransitionCheer : kTransitionDisappoint);
}
DETIP_NATIVE(sub_823CF628, meAddReactionGoal);

// meWatchDistraction(unit, inst): a member that accepted the invite drops its goals, waits half a second and turns to
// face the distraction over two seconds (watching it); any other is not watching.
void meWatchDistraction(fightAudienceUnit_s* unit, entitySceneControlPinataFightAudienceInst_s* inst) {
  actor::actorMindInst_s* const mind = MindOf(unit->actor);
  if (unit->acceptedInvite == 0) {
    unit->watchingDistraction = 0;
    return;
  }
  actor::actorMindGoalListClear(mind);
  AddWaitGoal(mind, 0.0f, kWaitSeconds);
  support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, inst->distractionActor, kTurnSeconds);
  unit->watchingDistraction = 1;
}
DETIP_NATIVE(sub_823CF810, meWatchDistraction);

// meInstMessage(inst, msg): 160, 316 and 317 take a removed avatar out of the audience; 163 starts it (mode 0); 164
// ends its fight: when the fight has a winner the audience reacts (mode 3, the loser's side the other one), else it
// disperses (mode 4, the audience removed unless the fight was aborted, when it is annoyed) and forgets the fight; for
// the audience itself it cleans up. 467 makes the sides react to a projectile hit. Then the scene controller's handling.
void meInstMessage(entitySceneControlPinataFightAudienceInst_s* inst, obj::objMsg_s* msg) {
  switch (static_cast<int32_t>(msg->id)) {
    case 160:
    case 316:
    case 317:
      meFindAndRemoveAvatar(inst, AsMsg<fightMsgAvatar_s>(msg)->avatar);
      meCheckListsForRemoval(inst);
      break;
    case 163:
      entitySceneControlPinataFightAudience_meSetMode(inst, kAudienceModeGather);
      break;
    case 164: {
      const scene::sceneControlObjInst_s* const who = AsMsg<audienceMsgController_s>(msg)->controller;
      entitySceneControlPinataFight2Inst_s* const fight = inst->fight2Controller;
      if (fight == nullptr || who != &fight->base) {
        if (who == &inst->base) {
          entitySceneControlPinataFightAudience_meCleanUp(inst);
        }
        break;
      }
      inst->winnerIndex = fight->winningFighter;
      if (fight->winningFighter != fight->losingFighter) {
        inst->loserIndex = inst->winnerIndex == 0 ? 1u : 0u;
        entitySceneControlPinataFightAudience_meSetMode(inst, kAudienceModeReacting);
        inst->fight2Controller = nullptr;
        break;
      }
      if (inst->fight2Controller->aborted != 0) {
        inst->annoyed = 1;
      }
      entitySceneControlPinataFightAudience_meSetMode(inst, kAudienceModeDispersing);
      if (inst->fight2Controller->aborted == 0) {
        scene::sceneControlRemoveInst(&inst->base);
      }
      inst->fight2Controller = nullptr;
      break;
    }
    case 467: {
      const audienceMsgProjectileHit_s* const hit = AsMsg<audienceMsgProjectileHit_s>(msg);
      if (hit->hit != 0) {
        meProjectileHit(inst, hit->fighter);
      }
      break;
    }
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823CE820, meInstMessage);

// meCheckListsForRemoval(inst): each member being removed is released when the audience controls it (and goes back to
// its own business when it was to run its own) and is taken out of the list of its support side.
void meCheckListsForRemoval(entitySceneControlPinataFightAudienceInst_s* inst) {
  for (ds::dsList2_s& list : inst->fighterSupport) {
    if (list.top.get() == list.base.get()) {
      continue;
    }
    uint8_t* entry = list.base;
    while (entry < list.top.get()) {
      auto* const unit = reinterpret_cast<fightAudienceUnit_s*>(entry);
      if (unit->isBeingRemoved == 0) {
        entry += sizeof(fightAudienceUnit_s);
        continue;
      }
      entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(unit->actor);
      if (strategy->_controller.get() == ControllerAsAvatar(&inst->base)) {
        ReleaseControlledStrategy(AsActorStrategy(strategy));
        if (unit->runDoSomething != 0) {
          entity::entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
        }
      }
      List2RemoveBlock(&inst->fighterSupport[unit->supportIndex], unit);
    }
  }
}
DETIP_NATIVE(sub_823D01B8, meCheckListsForRemoval);

// meProjectileHit(inst, fighter): with its fight's first fighter gone the audience cleans up and is removed. Else the
// side backing the fighter hit (side 1 for the first fighter) cheers and the other side is disappointed.
void meProjectileHit(entitySceneControlPinataFightAudienceInst_s* inst, avatar::avatarInst_s* fighter) {
  entitySceneControlPinataFight2Inst_s* const fight = inst->fight2Controller;
  if (fight == nullptr) {
    return;
  }
  avatar::avatarInst_s* const first = fight->fighter[0].actor;
  const uint32_t cheer = 1;
  const uint32_t boo = 0;
  if (first == nullptr) {
    entitySceneControlPinataFightAudience_meCleanUp(inst);
    scene::sceneControlRemoveInst(&inst->base);
    return;
  }
  const uint32_t cheering = fighter == first ? 1u : 0u;
  ForEachUnit(inst->fighterSupport[cheering], [&](fightAudienceUnit_s* unit) { meAddReactionGoal(unit, &cheer); });
  ForEachUnit(inst->fighterSupport[cheering == 0 ? 1u : 0u], [&](fightAudienceUnit_s* unit) { meAddReactionGoal(unit, &boo); });
}
DETIP_NATIVE(sub_823CF518, meProjectileHit);

// meActorHasParentOrChildInFight(stage, actor): the side (0 or 1) whose fighter is the actor's parent or child in its
// pinata juice relations (kinds 1 and 3), else -1. For each side only the first relation naming the fighter counts.
int32_t meActorHasParentOrChildInFight(const support::supportPinataStage_s* stage, avatar::avatarInst_s* actor) {
  const auto* const juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(actor->_teamData.get());
  const ds::dsList_s* const relations = juice->juiceRelations.units;
  const uint8_t* const first = relations->base;
  const uint8_t* const end = relations->top;
  for (int32_t side = 0; side < 2; ++side) {
    const avatar::avatarInst_s* const fighter = stage->sides[side].actor;
    for (const uint8_t* entry = first; entry < end; entry += relations->blockSize) {
      const auto* const relation = reinterpret_cast<const pinatajuice::pinatajuiceRelationsUnit_s*>(entry);
      if (relation->relative.get() != fighter && relation->owner.get() != fighter) {
        continue;
      }
      const int32_t kind = static_cast<int32_t>(relation->type);
      if (kind == 1 || kind == 3) {
        return side;
      }
      break;
    }
  }
  return -1;
}
DETIP_NATIVE(sub_823D0138, meActorHasParentOrChildInFight);

// meInstDestruct(inst): every member the audience still controls is let go and runs its own business again; both lists'
// memory freed unless kept spare and the lists emptied. Retail quirk: the walk over a list never steps on, so a list
// with members left spins for ever; the audience is always emptied before it is destroyed.
void meInstDestruct(entitySceneControlPinataFightAudienceInst_s* inst) {
  for (ds::dsList2_s& list : inst->fighterSupport) {
    if (list.top.get() != list.base.get()) {
      auto* const unit = reinterpret_cast<fightAudienceUnit_s*>(list.base.get());
      while (reinterpret_cast<uint8_t*>(unit) < list.top.get()) {
        entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(unit->actor);
        if (strategy->_controller.get() == ControllerAsAvatar(&inst->base)) {
          ReleaseControlledStrategy(AsActorStrategy(strategy));
          entity::entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
        }
        // A volatile read of the list keeps the loop a side effect, so C++ may not assume it ends.
        static_cast<void>(*reinterpret_cast<const volatile uint8_t*>(&list));
      }
    }
    uint8_t* const memory = list.base;
    if (memory != nullptr && ds::meKeepSpareList(&list) == 0) {
      gl::glMemFree(list.base);
    }
    list.top = nullptr;
    list.max = nullptr;
    list.listSize = 0;
    list.blockSize = 0;
    list.allocSize = 0;
    list.base = nullptr;
  }
}
DETIP_NATIVE(sub_823CE710, meInstDestruct);

// meInstTick(inst): members interrupted leave; then by mode: moving into place until the fight starts (1, then mode 2),
// searching for more members every so often (2), the post fight reactions (3), and once the annoyed audience has a
// member done with its goals (4) it is removed. With both sides empty the audience is removed.
void meInstTick(entitySceneControlPinataFightAudienceInst_s* inst) {
  constexpr uint32_t kFightReady = 10;
  for (ds::dsList2_s& list : inst->fighterSupport) {
    ForEachUnit(list, [inst](fightAudienceUnit_s* unit) {
      if (unit->acceptedInvite == 0) {
        return;
      }
      entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(unit->actor);
      entity::entityStrategyPinataAnimalInterruptHandleMask(strategy, &kInterruptsHandled);
      if (entity::entityStrategyPinataAnimalInterruptHandleMask(strategy, &kInterruptsLeave) != 0) {
        LeaveAudience(inst, unit);
      }
    });
  }
  switch (inst->mode) {
    case kAudienceModeMoving:
      meMoveFightAudienceTick(inst);
      if (inst->fight2Controller->mode == kFightReady) {
        entitySceneControlPinataFightAudience_meSetMode(inst, kAudienceModeWatching);
      }
      break;
    case kAudienceModeWatching:
      if (scene::sceneTimerCountDown(app::appSceneGetTime(inst->base.scene), &inst->searchTimer) != 0) {
        meSetupAudienceMembers(inst);
      }
      meMoveFightAudienceTick(inst);
      break;
    case kAudienceModeReacting: {
      mePostFightTick(inst);
      break;
    }
    case kAudienceModeDispersing:
      if (inst->annoyed == 0) {
        break;
      }
      inst->stillWatching = 0;
      for (ds::dsList2_s& list : inst->fighterSupport) {
        ForEachUnit(list, [inst](fightAudienceUnit_s* unit) {
          if (unit->acceptedInvite != 0 && !HasGoals(unit->actor)) {
            inst->stillWatching = 1;
          }
        });
      }
      if (inst->stillWatching != 0) {
        inst->annoyed = 0;
        scene::sceneControlRemoveInst(&inst->base);
      }
      break;
    default:
      break;
  }
  meCheckListsForRemoval(inst);
  const bool firstEmpty = inst->fighterSupport[0].listSize == 0;
  if (inst->fighterSupport[1].listSize == 0 && firstEmpty) {
    scene::sceneControlRemoveInst(&inst->base);
  }
}
DETIP_NATIVE(sub_823CE990, meInstTick);

// meSetupAudienceMembers(inst): while the fight has its stage, the animals close to it (meFindClose round the stage's
// centre, within the fight settings' audience range, pinatas of tag class 0 here) are offered a place; the next search
// in 10 seconds.
void meSetupAudienceMembers(entitySceneControlPinataFightAudienceInst_s* inst) {
  constexpr float kSearchInterval = 10.0f;  // 0x8210A9F4
  support::supportPinataStage_s* const stage = FightStage(inst);
  if (stage == nullptr) {
    return;
  }
  audienceSearchFilter_s filter;
  ds::dsList2_s found;
  app::appScene_s* const scene = inst->base.scene;
  filter.tagClass = 0;
  filter.tag = 1;
  inst->searchTimer = kSearchInterval;
  const float range = scene::scenePinataGetFightGlobal(app::appSceneGetPinata(scene))->audienceRange;
  ds::dsList2ConstructX(&found, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);
  uint32_t pinatasOnly;
  scene::scenePinataSearchMatchFunc match;
  const void* key;
  const int32_t tagClass = filter.tagClass;
  if (tagClass != scene::kScenePinataClassAny) {
    pinatasOnly = scene::kScenePinataClassTypes[tagClass] == 1 ? 1u : 0u;
    match = scene::meMatchPinataClass;
    key = &filter;
  } else {
    pinatasOnly = 0;
    match = nullptr;
    key = nullptr;
    const int32_t tag = filter.tag;
    if (tag != 1) {
      const int32_t classified = support::supportPinataTagClassify(tag);
      const uint32_t kind = classified != scene::kScenePinataClassAny ? scene::kScenePinataClassTypes[classified] : 0u;
      pinatasOnly = kind == 1 ? 1u : 0u;
      match = scene::meMatchPinataTag;
      key = &filter.tag;
    }
  }
  // The original passes a leftover (0x820E0000) as the search's unused word.
  float distance = 0.0f;
  scene::meFindClose(scene, nullptr, &stage->centre, pinatasOnly, match, key, &kSearchFlags, 0, range, &distance, 1, nullptr, nullptr, &found);
  for (uint8_t* entry = found.base; entry < found.top.get(); entry += found.blockSize) {
    meIsActorEligableForAudience(reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry), inst);
  }
  ds::dsList2Destruct(&found);
}
DETIP_NATIVE(sub_823CEE30, meSetupAudienceMembers);

// meChooseWhoToSupport(inst, actor, stage): the side an actor supports: its family's, else (by the original's sides)
// side 1 when it likes only the first fighter and side 0 when it likes only the second, else the fighter of its own kind
// when only one is, else a coin toss.
int32_t meChooseWhoToSupport(entitySceneControlPinataFightAudienceInst_s* inst, avatar::avatarInst_s* actor, const support::supportPinataStage_s* stage) {
  const int32_t family = meActorHasParentOrChildInFight(stage, actor);
  if (family != -1) {
    return family;
  }
  bool likes[2];
  bool sameKind[2];
  for (uint32_t side = 0; side < 2; ++side) {
    avatar::avatarInst_s* const fighter = inst->fight2Controller->fighter[side].actor;
    sameKind[side] = actor->_pinata.tag == fighter->_pinata.tag;
    likes[side] = Likes(actor, fighter);
  }
  if (likes[0] != likes[1]) {
    return likes[0] ? 1 : 0;
  }
  if (sameKind[0] != sameKind[1]) {
    return sameKind[0] ? 0 : 1;
  }
  uint32_t* const seed = ml::mlRndGetGlobalPtr();
  const uint32_t next = *seed * ml::rnd::kMultiplier + ml::rnd::kIncrement;
  *seed = next;
  const float unit = std::bit_cast<float>((next & ml::rnd::kMantissa) | ml::rnd::kOneExponent) - 1.0f;
  return ml::fpu::ConvertToInt32TowardZero(unit * 2.0f);
}
DETIP_NATIVE(sub_823CF1F8, meChooseWhoToSupport);

}  // namespace

// meRegisterAudienceMember(inst, actor): the actor picks a side and, when the stage has a place for it beside that
// side's fighter, joins its list (a fresh unit at that place, knowing whether its family fights) and is told it joined
// (message 516).
void meRegisterAudienceMember(entitySceneControlPinataFightAudienceInst_s* inst, avatar::avatarInst_s* actor) {
  constexpr uint32_t kMsgJoinedAudience = 516;
  support::supportPinataStage_s* const stage = FightStage(inst);
  const uint32_t side = static_cast<uint32_t>(meChooseWhoToSupport(inst, actor, stage));
  const actor::actorBodyInst_s* const body = BodyOf(actor);
  avatar::avatarInst_s* const fighter = inst->fight2Controller->fighter[side].actor;
  avatar::avatarInst_s* const owner = body->actor;
  ml::mlVec place;
  const float radius = owner->scale.z * body->radius;
  // IDA (0x8259EE80): the spot in r5, the fighter in r6 and the actor in r7, the range in f1; r4 (the owner) is unread.
  if (support::supportPinataStageGenerateGetTicket(stage, radius, &place, fighter, actor) == 0) {
    return;
  }
  auto* const unit = static_cast<fightAudienceUnit_s*>(ds::dsList2Insert(&inst->fighterSupport[side]));
  unit->actor = actor;
  unit->inPosition = 0;
  unit->supportIndex = side;
  unit->afterFightAction = 0;
  unit->startFight = 0;
  unit->runDoSomething = 1;
  unit->acceptedInvite = 0;
  const int32_t family = meActorHasParentOrChildInFight(stage, actor);
  unit->isBeingRemoved = 0;
  unit->watchingDistraction = 0;
  unit->parentChildIsFighting = family != -1 ? 1u : 0u;
  unit->position = place;
  ++inst->audienceCount;
  avatar::avatarInst_s* const member = unit->actor;
  audienceMsgJoined_s msg;
  obj::objMsgInit(&msg.header, kMsgJoinedAudience);
  msg.audience = &inst->base;
  SendMsg(actor::AsObj(member), &msg.header);
}
DETIP_NATIVE(sub_823CEFC8, meRegisterAudienceMember);

namespace {

// meAnnoyedAtPlayer(unit): a member that accepted the invite drops its goals, turns to face the camera of the garden's
// first cursor (or the cursor's partner when it controls one), waits a moment (0.3 seconds), is disappointed and waits
// to stand.
void meAnnoyedAtPlayer(fightAudienceUnit_s* unit) {
  constexpr float kAnnoyedWait = 0.3f;  // 0x8210AA10
  if (unit->acceptedInvite == 0) {
    return;
  }
  actor::actorMindInst_s* const mind = MindOf(unit->actor);
  actor::actorMindGoalListClear(mind);
  app::appScene_s* const scene = unit->actor->scene;
  if (scene != nullptr) {
    cursor::cursorInst_s* cursor = scene::scenePinataGetUiGameCursor(app::appSceneGetPinata(scene), 0);
    if (cursor != nullptr) {
      if (cursor::cursorInstHasPartner(cursor) != 0) {
        cursor = cursor::cursorInstGetPartnerCursor(cursor);
      }
      avatar::avatarInst_s* const camera = cursor::cursorInstGetCameraAvatar(cursor);
      if (camera != nullptr) {
        ml::mlVec point;
        avatar::avatarPosGet(camera, &point);
        support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &point, 0);
      }
    }
  }
  AddWaitGoal(mind, 0.0f, kAnnoyedWait);
  AddTransitionGoal(mind, kTransitionDisappoint);
  AddWaitForStandingGoal(mind);
}
DETIP_NATIVE(sub_823CF6D8, meAnnoyedAtPlayer);

// mePostFightWinnerTick(unit, inst): a member of the winner's side that is idle cheers first (a wait of 0.5 to 1
// second, three cheers, the happy meter's fight event); later it may want a fight of its own (by the fight settings'
// chance, while the loser's side has members), which starts when no fight runs; then it leaves.
void mePostFightWinnerTick(fightAudienceUnit_s* unit, entitySceneControlPinataFightAudienceInst_s* inst) {
  constexpr float kWaitMax = 1.0f;  // 0x8215C734
  if (unit->acceptedInvite == 0) {
    return;
  }
  avatar::avatarInst_s* const actor = unit->actor;
  actor::actorMindInst_s* const mind = MindOf(actor);
  if (HasGoals(actor)) {
    return;
  }
  if (unit->afterFightAction == 0) {
    AddWaitGoal(mind, kWaitSeconds, kWaitMax);
    AddReactions(mind, kTransitionCheer);
    unit->afterFightAction = 1;
    AddFightHappyEvent(actor);
    return;
  }
  if (unit->startFight == 0) {
    const float chance = scene::scenePinataGetFightGlobal(app::appSceneGetPinata(actor->scene))->winnerFightChance;
    if (RandomChance(chance) && inst->fighterSupport[inst->loserIndex].listSize != 0) {
      unit->startFight = 1;
      return;
    }
  } else if (inst->fight2Controller == nullptr && meTryStartNewFight(inst, unit) == 0) {
    unit->startFight = 0;
  }
  LeaveAudience(inst, unit);
}
DETIP_NATIVE(sub_823CF9C8, mePostFightWinnerTick);

// mePostFightLoserTick(unit, inst): a member of the loser's side that is idle may be disappointed (by the fight
// settings' chance: three times, the happy meter's fight event); otherwise, or later, it leaves.
void mePostFightLoserTick(fightAudienceUnit_s* unit, entitySceneControlPinataFightAudienceInst_s* inst) {
  if (unit->acceptedInvite == 0) {
    return;
  }
  avatar::avatarInst_s* const actor = unit->actor;
  actor::actorMindInst_s* const mind = MindOf(actor);
  if (HasGoals(actor)) {
    return;
  }
  if (unit->afterFightAction == 0) {
    const float chance = scene::scenePinataGetFightGlobal(app::appSceneGetPinata(actor->scene))->loserDisappointChance;
    if (RandomChance(chance)) {
      AddReactions(mind, kTransitionDisappoint);
      unit->afterFightAction = 1;
      AddFightHappyEvent(actor);
      return;
    }
  }
  LeaveAudience(inst, unit);
}
DETIP_NATIVE(sub_823CFB88, mePostFightLoserTick);

// mePostFightTick(inst): the winner's side and then the loser's side react; the removals are checked.
void mePostFightTick(entitySceneControlPinataFightAudienceInst_s* inst) {
  ForEachSideUnit(inst, inst->winnerIndex, [inst](fightAudienceUnit_s* unit) { mePostFightWinnerTick(unit, inst); });
  ForEachSideUnit(inst, inst->loserIndex, [inst](fightAudienceUnit_s* unit) { mePostFightLoserTick(unit, inst); });
  meCheckListsForRemoval(inst);
}
DETIP_NATIVE(sub_823CF8A0, mePostFightTick);


// meTryStartNewFight(inst, unit): a winner's supporter picks a fight with the first of the loser's side: the factory
// makes a fight of the two, both are taken over by it and the loser's supporter leaves the audience. Whether the fight
// was made.
uint32_t meTryStartNewFight(entitySceneControlPinataFightAudienceInst_s* inst, fightAudienceUnit_s* unit) {
  constexpr uint32_t kFactoryFight = 1;
  entitySceneControlPinataFactoryInst_s* const factory = scene::scenePinataGetFactory(app::appSceneGetPinata(inst->base.scene));
  if (factory == nullptr) {
    return 0;
  }
  avatar::avatarInst_s* const attacker = unit->actor;
  auto* const opponentUnit = reinterpret_cast<fightAudienceUnit_s*>(inst->fighterSupport[inst->loserIndex].base.get());
  avatar::avatarInst_s* const opponent = opponentUnit->actor;
  obj::objParams_s* const params = entitySceneControlPinataFactoryGetParams(factory, kFactoryFight);
  auto* const fightParams = reinterpret_cast<entitySceneControlPinataFight2Params_s*>(params);
  fightParams->first = attacker;
  fightParams->second = opponent;
  scene::sceneControlObjInst_s* const fight = reinterpret_cast<scene::sceneControlObjInst_s*>(entitySceneControlPinataFactoryAddNewObject(factory, params, kFactoryFight));
  gl::glMemFree(params);
  if (fight != nullptr) {
    SetAudienceStrategy(AnimalStrategyOf(attacker));
    SetAudienceStrategy(AnimalStrategyOf(opponent));
    entity::entityStrategyPinataAnimalControllerSet(AnimalStrategyOf(attacker), nullptr);
    entity::entityStrategyPinataAnimalControllerSet(AnimalStrategyOf(opponent), nullptr);
    entity::entityStrategyPinataAnimalControllerSet(AnimalStrategyOf(attacker), ControllerAsAvatar(fight));
    entity::entityStrategyPinataAnimalControllerSet(AnimalStrategyOf(opponent), ControllerAsAvatar(fight));
    opponentUnit->startFight = 1;
    LeaveAudience(inst, opponentUnit);
  }
  return fight != nullptr ? 1u : 0u;
}
DETIP_NATIVE(sub_823CFF28, meTryStartNewFight);

}  // namespace

// meCleanUp(inst): every member of a side's list (when it has any) stops, runs its own business again and is being
// removed; the removals are checked, the list's memory freed unless it is kept spare, the list emptied and checked
// again.
void entitySceneControlPinataFightAudience_meCleanUp(entitySceneControlPinataFightAudienceInst_s* inst) {
  for (ds::dsList2_s& list : inst->fighterSupport) {
    if (list.base.get() == list.top.get()) {
      continue;
    }
    ForEachUnit(list, [inst](fightAudienceUnit_s* unit) {
      unit->startFight = 0;
      unit->runDoSomething = 1;
      unit->isBeingRemoved = 1;
      --inst->audienceCount;
    });
    meCheckListsForRemoval(inst);
    uint8_t* const memory = list.base;
    if (memory != nullptr && ds::meKeepSpareList(&list) == 0) {
      gl::glMemFree(list.base);
    }
    list.base = nullptr;
    list.top = nullptr;
    list.max = nullptr;
    list.listSize = 0;
    list.blockSize = 0;
    list.allocSize = 0;
    meCheckListsForRemoval(inst);
  }
}
DETIP_NATIVE(sub_823D0068, entitySceneControlPinataFightAudience_meCleanUp);

// entitySceneControlPinataFightAudience_meSetMode(inst, mode): 0 gathers the members and moves on to 1; 2 checks the
// lists for removals; 3 has the winner's side cheer and the loser's be disappointed; 4 has an annoyed audience turn on
// the player; 5 has everyone watch the distraction.
void entitySceneControlPinataFightAudience_meSetMode(entitySceneControlPinataFightAudienceInst_s* inst, int32_t mode) {
  inst->mode = mode;
  switch (mode) {
    case kAudienceModeGather:
      meSetupAudienceMembers(inst);
      inst->mode = kAudienceModeMoving;
      break;
    case kAudienceModeWatching:
      meCheckListsForRemoval(inst);
      break;
    case kAudienceModeReacting: {
      const uint32_t cheer = 1;
      const uint32_t disappoint = 0;
      ForEachSideUnit(inst, inst->winnerIndex, [&](fightAudienceUnit_s* unit) { meAddReactionGoal(unit, &cheer); });
      ForEachSideUnit(inst, inst->loserIndex, [&](fightAudienceUnit_s* unit) { meAddReactionGoal(unit, &disappoint); });
      break;
    }
    case kAudienceModeDispersing:
      if (inst->annoyed == 0) {
        break;
      }
      for (ds::dsList2_s& list : inst->fighterSupport) {
        ForEachUnit(list, [](fightAudienceUnit_s* unit) { meAnnoyedAtPlayer(unit); });
      }
      break;
    case kAudienceModeDistracted:
      for (ds::dsList2_s& list : inst->fighterSupport) {
        ForEachUnit(list, [inst](fightAudienceUnit_s* unit) { meWatchDistraction(unit, inst); });
      }
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_823CEBC0, entitySceneControlPinataFightAudience_meSetMode);

// meAcceptInvite(inst, actor): a member of either side that accepted is taken over (strategy 1141), walks to a spot
// near its place (within four times its size) and turns to face the stage for five seconds; it watches the distraction
// unless it already does. 1 when it is on its way, 0 when it is not a member, there is no stage or no spot was found.
uint32_t meAcceptInvite(entitySceneControlPinataFightAudienceInst_s* inst, avatar::avatarInst_s* actor) {
  constexpr float kSpotRange = 4.0f;    // 0x8216118C
  constexpr float kMoveUrgency = 1.6f;  // 0x821613F8
  constexpr float kFaceSeconds = 5.0f;  // 0x820E6E90
  fightAudienceUnit_s* unit = nullptr;
  for (uint32_t side = 0; side < 2 && unit == nullptr; ++side) {
    ds::dsList2_s& list = inst->fighterSupport[side];
    for (uint8_t* entry = list.base; entry < list.top.get(); entry += list.blockSize) {
      auto* const candidate = reinterpret_cast<fightAudienceUnit_s*>(entry);
      if (candidate->actor.get() == actor) {
        unit = candidate;
        break;
      }
    }
  }
  if (unit == nullptr) {
    return 0;
  }
  support::supportPinataStage_s* const stage = FightStage(inst);
  entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(actor);
  if (stage == nullptr) {
    return 0;
  }
  const actor::actorBodyInst_s* const body = BodyOf(strategy->_strategy.actor);
  const float size = body->actor->scale.z * body->radius;
  entity::entityStrategyPinataAnimalControllerSet(strategy, ControllerAsAvatar(&inst->base));
  SetAudienceStrategy(AnimalStrategyOf(actor));
  ml::mlVec spot;
  ml::mlVec* const position = &unit->position;
  // The original passes exclusive 1, region 3 and enabled 1 in r8 to r10 and source 1 on the stack.
  if (support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &spot, position, 1, 3, 1, 1, 0.0f, size * kSpotRange) == 0) {
    return 0;
  }
  *position = spot;
  // The move's parameters: the strategy, its urgency (1.6) and flags, no arrival radius (-1).
  entity::entityStrategyPinataAnimalMoveContext_s move;
  move.moveMask = 1;
  move.decel = 1;
  move.isPlayerDirected = 0;
  move.allowClipping = 1;
  move.ignoreActorOccupancy = 0;
  move.isWillingToCrossBoundaries = 0;
  move.startMovingQuickly = 1;
  move.forceGardenRegion = 0;
  move.finishWhenStationary = 1;
  move.ignoreObstructions = 0;
  move.makeDestinationSafe = 1;
  move.useFrontPosition = 0;
  move.selectPointGrabFlags = 1;
  move.moveCloseWhenFail = 0;
  move.failIfCantMatchTargetMoveMode = 0;
  move.obeyNoFlyPeriod = 1;
  move.ignoreCloseEnoughCheck = 0;
  move.startFromRun = 1;
  move.animalStrategy = strategy;
  move.urgency = kMoveUrgency;
  move.radiusThreshold = -1.0f;
  entity::meMoveToPosition(&move, position);
  actor::actorMindInst_s* const mind = MindOf(actor);
  auto* const turn = AsGoal<actor::actorMindGoal_TurnToFacePoint_s>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_TurnToFacePoint));
  AddTransitionGoal(mind, kTransitionPopState);
  turn->extra.tolerance = kFaceSeconds;
  turn->extra.targetPosition = stage->centre;
  unit->acceptedInvite = 1;
  if (unit->watchingDistraction == 0) {
    meWatchDistraction(unit, inst);
  }
  return 1;
}
DETIP_NATIVE(sub_823CFCB8, meAcceptInvite);

// entitySceneControlPinataFightAudienceClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataFightAudienceClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
  });
}
DETIP_NATIVE(sub_823CE600, entitySceneControlPinataFightAudienceClassFuncGet);

// fightAudienceUnit_Serialise(stream, unit): the unit (52 bytes on the guest): actor, inPosition, supportIndex,
// afterFightAction, startFight, runDoSomething, position, acceptedInvite, parentChildIsFighting, isBeingRemoved,
// watchingDistraction.
int32_t fightAudienceUnit_Serialise(serialise::serialiseStream_s* stream, fightAudienceUnit_s* unit) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(fightAudienceUnit_s));
  RWPointer(stream, &unit->actor, "actor");
  RWBool(stream, &unit->inPosition, "inPosition");
  RWInt(stream, &unit->supportIndex, "supportIndex");
  RWBool(stream, &unit->afterFightAction, "afterFightAction");
  RWBool(stream, &unit->startFight, "startFight");
  RWBool(stream, &unit->runDoSomething, "runDoSomething");
  RWStructure(stream, &unit->position, "position", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWBool(stream, &unit->acceptedInvite, "acceptedInvite");
  RWBool(stream, &unit->parentChildIsFighting, "parentChildIsFighting");
  RWBool(stream, &unit->isBeingRemoved, "isBeingRemoved");
  RWBool(stream, &unit->watchingDistraction, "watchingDistraction");
  return 1;
}
DETIP_NATIVE(sub_823D05B8, fightAudienceUnit_Serialise);

// entitySceneControlPinataFightAudienceInst_Serialise(stream, inst): the inst (240 bytes on the guest): fight2Controller,
// audienceCount, mode (its result left alone), maxFightAbility, the two lists of fighterSupport units (one per fighter),
// winnerIndex, loserIndex, distractionActor.
int32_t entitySceneControlPinataFightAudienceInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataFightAudienceInst_s* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataFightAudienceInst_s));
  RWPointer(stream, &inst->fight2Controller, "fight2Controller");
  RWInt(stream, &inst->audienceCount, "audienceCount");
  RWIntLeaveSuccess(stream, &inst->mode, "mode");
  RWInt(stream, &inst->maxFightAbility, "maxFightAbility");
  for (ds::dsList2_s& list : inst->fighterSupport) {
    for (uint8_t* block = ds::dsList2SerialiseInitX(stream, &list, static_cast<int32_t>(sizeof(fightAudienceUnit_s)), "fighterSupport[ i ]"); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, &list, block)) {
      RWStructure(stream, reinterpret_cast<fightAudienceUnit_s*>(block), "fighterSupport", kNodeFightAudienceUnit, 1, fightAudienceUnit_Serialise);
    }
  }
  RWInt(stream, &inst->winnerIndex, "winnerIndex");
  RWInt(stream, &inst->loserIndex, "loserIndex");
  RWPointer(stream, &inst->distractionActor, "distractionActor");
  return 1;
}
DETIP_NATIVE(sub_823D02F8, entitySceneControlPinataFightAudienceInst_Serialise);

// The audience's getter handed to the class table and its serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataFightAudienceInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataFightAudience, entitySceneControlPinataFightAudienceClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataFightAudience), serialise::SerialiseFuncOf<entitySceneControlPinataFightAudienceInst_s, entitySceneControlPinataFightAudienceInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
