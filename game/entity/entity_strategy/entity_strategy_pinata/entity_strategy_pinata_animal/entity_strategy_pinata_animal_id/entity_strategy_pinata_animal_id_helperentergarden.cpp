// entity_strategy_pinata_animal_id_helperentergarden, native: the HelperEnterGarden strategy: a helper comes into the
// garden with its contract.

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id05.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace id05;

namespace {

constexpr int32_t kStrategyIdHelperEnterGarden = 1120;

// The sub states the Tick and meSetSubState run.
constexpr uint32_t kSubStateWalkIn = 3;
constexpr uint32_t kSubStateCollected = 21;
constexpr uint32_t kSubStateAtWork = 43;
constexpr uint32_t kSubStateFindContract = 47;
constexpr uint32_t kSubStateRetry = 127;
constexpr uint32_t kSubStateEnter = 135;
constexpr uint32_t kSubStateArrive = 146;

// The body's flags.
constexpr uint32_t kBodySpeedSet = 1046;        // the urgency the strategy sets is used
constexpr uint32_t kBodyHidden = 1051;
constexpr uint32_t kBodyOffPath = 1092;
constexpr uint32_t kBodyTired = 1120;
constexpr uint32_t kBodyCarriesContract = 1153;
constexpr uint32_t kBodyWorking = 1157;
constexpr uint32_t kBodyAtWork = 1159;
constexpr uint32_t kBodyStateAtHome = 59;       // the body state of a helper at home

constexpr uint32_t kMsgHelperAtWork = 328;      // to the scene: +4 the helper
constexpr uint32_t kMsgHelperInGarden = 329;    // to every scene controller and the ui: +4 the helper, +8 answered nonzero to hold
constexpr uint32_t kMsgContractClaimed = 362;   // to the contract: +4 the helper
constexpr uint32_t kMsgContractValid = 363;     // +4 answered nonzero by a valid contract
constexpr uint32_t kMsgHelperArriving = 659;    // to the ui: +4 the helper's tag, +8 answered nonzero to hold it back
constexpr uint32_t kMsgContractCollected = 676; // +4 the contract, +8 the helper
constexpr uint32_t kSearchWithin = 2048;
constexpr int32_t kRegionOutside = 1;
constexpr int32_t kRegionGarden = 3;
constexpr uint32_t kStatContractsCollected = 22;  // the auto player stat counting the helper kind's contracts
constexpr uint32_t kLineContractLost = 39;        // gameEventSendCharacterFromTable lines of the helper's kind
constexpr uint32_t kLineContractCollectFailed = 40;

constexpr float kEnterSpeed = 2.0f;     // 0x820E6F80
constexpr float kReachSizes = 2.0f;     // 0x820E6F80
constexpr float kRetryNear = 50.0f;     // 0x820E74EC: the retry's search range around the helper
constexpr float kRetryFar = 150.0f;     // 0x82161730
constexpr float kCollectRange = 32.0f;  // 0x8210A9EC: how near the helper must be to collect its contract
constexpr float kTurnSeconds = 5.0f;    // 0x820E6E90

// The search flags of the contract search: within the garden (2048).
constexpr scene::scenePinataSearchFlags_s kContractSearchFlags = {kSearchWithin, 0, 0};

// The shared ui text buffer the helper's name is printed into (0x83E9F4B0, 2048 characters).
constexpr uint32_t kHelperNameSize = 2048;
char16_t g_helperNameText[kHelperNameSize];

const HelperEnterGardenParams* Params(entityStrategyPinataAnimalInst_s* strategy) {
  return reinterpret_cast<const HelperEnterGardenParams*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdHelperEnterGarden));
}

// A message of an avatar and an answer (328, 329, 362).
struct MsgAvatarAnswer {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +0x04
  uint32_t answer;                   // +0x08
};

// objMsg_e 659: a helper of the tag arrives; the ui answers nonzero at +8 to hold it back.
struct MsgHelperArriving {
  obj::objMsg_s header;
  int32_t tag;      // +0x04
  uint32_t answer;  // +0x08
};

// objMsg_e 363: whether a contract is valid (+4, answered).
struct MsgContractValid {
  obj::objMsg_s header;
  uint32_t answer;  // +0x04
};

// objMsg_e 676: a contract collected by a helper.
struct MsgContractCollected {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> contract;  // +0x04
  Ptr<avatar::avatarInst_s> helper;    // +0x08
};

// objMsg_e 11: an anim event, its kind the half word at +8 of the event record at +12.
struct MsgAnimEvent {
  obj::objMsg_s header;
  uint8_t unknown_04[8];
  Ptr<const actor::actorStrategyActionData_s> event;  // +0x0C
};

// objMsg_e 160, 316 and 317: an avatar going away (+4).
struct MsgAvatarGone {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +0x04
};

// The mind's surface costs adjusted, boundaries crossed or not as asked; reluctant surfaces crossed by an animal or
// tag class 0 avatar (its own actor) that is not tired.
void AdjustSurfaceCosts(actor::actorMindInst_s* mind, uint32_t crossBoundary) {
  avatar::avatarInst_s* owner = mind->actor;
  const uint32_t tagClass = owner->_pinata.tagClass;
  uint32_t tired = 1;
  if ((tagClass == 0 || tagClass == 2) && ActorBody(owner) != nullptr) {
    tired = FlagAt(owner, kBodyTired);
  }
  entityMindPinataAnimal_meAdjustSurfaceCosts(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), EntityAnimalMindOf(mind)->willCrossReluctantSurfaces, crossBoundary, tired == 0 ? 1u : 0u);
}

// The message sent to every scene controller of the scene (the scene's controller list; stage 1 names them avatars).
void SendToSceneControllers(app::appScene_s* scene, obj::objMsg_s* msg) {
  for (ds::dsLinkedListNode_s* node = app::appSceneGetControllers(scene)->sentinel.nextPtr; node != nullptr;) {
    auto* controller = reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(scene::sceneControlObjInst_s, listNode));
    node = node->nextPtr;
    actor::SendMsg(&controller->objInstance, msg);
  }
}

// The helper's abilities (supportPinataMsg_Send_AbilityModify for the actor).
void AbilityModify(avatar::avatarInst_s* actor, uint32_t ability, uint32_t on) {
  support::supportPinataMsg_Send_AbilityModify(actor, ability, on);
}

// meCheckContract(strategy, contract): 1 when the contract answers (message 363) that it is not valid. The contract
// search's filter (its context unused).
int32_t meCheckContract(void* context, avatar::avatarInst_s* contract) {
  MsgContractValid msg;
  obj::objMsgInit(&msg.header, kMsgContractValid);
  msg.answer = 0;
  actor::SendMsg(contract, &msg.header);
  return msg.answer == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8246A2E0, meCheckContract);

// meExplodeContract(strategy): the contract dies at once; it is forgotten.
void meExplodeContract(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* contract = strategy->_helperEnterGarden.contractToCollect;
  if (contract != nullptr) {
    support::supportPinataMsg_Send_Die(contract, 0, -1.0f);
  }
  strategy->_helperEnterGarden.contractToCollect = nullptr;
}
DETIP_NATIVE(sub_8246A418, meExplodeContract);

// The helper goes to work as the Release has it: at work, unavailable, without its workplace abilities, working, and
// the scene told (message 328).
void GoToWork(avatar::avatarInst_s* helper) {
  FlagAt(helper, kBodyAtWork) = 1;
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(helper, 1);
  support::supportPinataHelperSetWorkplaceAbilities(helper, 0);
  FlagAt(helper, kBodyWorking) = 1;
  MsgAvatarAnswer msg;
  obj::objMsgInit(&msg.header, kMsgHelperAtWork);
  msg.avatar = helper;
  scene::sceneObjMsgSendToAllInScene(helper->scene, &msg.header);
}

// meHeadForContract(strategy): the helper heads into the garden: to the safe spot in front of its contract (two of
// its sizes away) when it can path there, which records that it found it (its tries set to 1 when none), else
// anywhere inside. Without a contract the tries are cleared.
void meHeadForContract(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* contract = strategy->_helperEnterGarden.contractToCollect;
  avatar::avatarInst_s* actor = Actor(strategy);
  if (contract == nullptr) {
    strategy->_helperEnterGarden.timesTriedToCollectContract = 0;
    return;
  }
  actor::actorBodyInst_s* body = ActorBody(actor);
  const float reach = body->actor->scale.z * body->radius * kReachSizes;
  // The original leaves the high halves of its constants' addresses in r7 and r8; the callee does not read them.
  ml::mlVec front;
  const ml::mlVec* destination = nullptr;
  if (support::supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, &front, nullptr, contract, 0, 0, 0.0f, reach) != 0) {
    ml::mlVec from;
    avatar::avatarPosGet(actor, &from);
    ds::dsList_s* result = nullptr;
    if (support::supportPinataAStarReachCanPathFromActorToPosition(&result, actor, &from, &front, 1) != 0) {
      destination = &front;
      if (strategy->_helperEnterGarden.timesTriedToCollectContract == 0) {
        strategy->_helperEnterGarden.timesTriedToCollectContract = 1;
      }
    }
  }
  entityStrategyPinataAnimalGardenMoveIntoGarden(strategy, destination, 0);
}
DETIP_NATIVE(sub_8246A340, meHeadForContract);

// meSetupHelperAbilites(actor): the abilities a helper gets by its kind: the workplace ones for tags 382, 386, 389 and
// 397 to 399; Dedos (383) his own; tag 385 only ability 2; tags 387, 388, 394, 401 and 402 abilities 3, 4, 17, 2 and
// 1.
void meSetupHelperAbilites(avatar::avatarInst_s* actor) {
  switch (actor->_pinata.tag) {
    case 382:
    case 386:
    case 389:
    case 397:
    case 398:
    case 399:
      support::supportPinataHelperSetWorkplaceAbilities(actor, 1);
      break;
    case 383:
      scenecontrol::entitySceneControlPinataDedosSetAbilities(actor);
      break;
    case 385:
      AbilityModify(actor, 3, 0);
      AbilityModify(actor, 4, 0);
      AbilityModify(actor, 17, 0);
      AbilityModify(actor, 2, 1);
      AbilityModify(actor, 1, 0);
      break;
    case 387:
    case 388:
    case 394:
    case 401:
    case 402:
      AbilityModify(actor, 3, 1);
      AbilityModify(actor, 4, 1);
      AbilityModify(actor, 17, 1);
      AbilityModify(actor, 2, 1);
      AbilityModify(actor, 1, 1);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8246A7B8, meSetupHelperAbilites);

// meHandleContractCollection(strategy): a helper within 32 of its contract turns to it, pops out of its state, points
// and tells everyone (message 676 to every scene controller in the contract's scene and the ui), counts the contract
// for its kind, takes the name "<kind> <count>" under the player's label and dances (sub state 21). Too far away (or
// without a contract) it tries again while it has tries left (counted down, line 40, sub state 127); out of tries it
// goes straight to work as the Release does (line 39), its contract blown up, and picks something else to do.
void meHandleContractCollection(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityStrategyPinataAnimalHelperEnterGarden_s& enter = strategy->_helperEnterGarden;
  if (enter.contractToCollect == nullptr) {
    enter.timesTriedToCollectContract = 0;
  } else {
    ml::mlVec helperPos;
    ml::mlVec contractPos;
    avatar::avatarPosGet(actor, &helperPos);
    avatar::avatarPosGet(enter.contractToCollect, &contractPos);
    const float distanceSqr = DistanceSq(helperPos, contractPos);
    const float distance = std::sqrt(distanceSqr);
    if (!(distance > kCollectRange)) {
      actor::actorMindInst_s* mind = ActorMind(actor);
      const int32_t tag = actor->_pinata.tag;
      auto* turn = GoalAs<actor::actorMindGoal_TurnToFacePoint_s>(AddGoal(mind, actor::actorMindGoalId_TurnToFacePoint));
      AddTransitionGoal(mind, kTransitionPopState);
      turn->extra.tolerance = kTurnSeconds;
      turn->extra.targetPosition = contractPos;
      AddTransitionGoal(mind, kTransitionPoint);

      avatar::avatarInst_s* contract = enter.contractToCollect;
      MsgContractCollected msg;
      obj::objMsgInit(&msg.header, kMsgContractCollected);
      msg.contract = contract;
      msg.helper = actor;
      SendToSceneControllers(contract->scene, &msg.header);
      ui::uiSystemMessageHandler(&msg);

      support::supportPinataMsg_Send_IncDecAutoPlayerStat(kStatContractsCollected, tag, 1);
      const char16_t* kindName = pinataobj::pinataobjGetLocName(tag);
      const uint32_t count = support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatContractsCollected, tag, player::playerInstGetCurrentPlayer());
      gl::glStringUnicodePrintf(g_helperNameText, kHelperNameSize, u"%s %u", kindName, count);
      pinatajuice::pinatajuiceSetUserDefinedName(JuiceOf(actor), g_helperNameText);
      support::supportPinataLabelApplyPlayersLabel(actor);
      AddTransitionThenStand(mind, kTransitionDance);
      entityStrategyPinataAnimalIdHelperEnterGarden_meSetSubState(strategy, kSubStateCollected);
      return;
    }
  }

  const int32_t tries = enter.timesTriedToCollectContract;
  if (tries > 0) {
    avatar::avatarInst_s* contract = enter.contractToCollect;
    enter.timesTriedToCollectContract = tries - 1;
    game::gameEventSendCharacterFromTable(static_cast<uint32_t>(actor->_pinata.tag), kLineContractCollectFailed, contract, nullptr, nullptr, 1);
    entityStrategyPinataAnimalIdHelperEnterGarden_meSetSubState(strategy, kSubStateRetry);
    return;
  }
  game::gameEventSendCharacterFromTable(static_cast<uint32_t>(actor->_pinata.tag), kLineContractLost, actor, nullptr, nullptr, 1);
  GoToWork(actor);
  meExplodeContract(strategy);
  DoSomething(strategy);
}
DETIP_NATIVE(sub_8246A488, meHandleContractCollection);

}  // namespace

// entityStrategyPinataAnimalIdHelperEnterGardenMessage(strategy, msg): the contract's anim event (55) blows it up;
// the contract going away (160, 316, 317) is forgotten.
void entityStrategyPinataAnimalIdHelperEnterGardenMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == 11) {
    if (reinterpret_cast<MsgAnimEvent*>(msg)->event->kind == 55) {
      meExplodeContract(strategy);
    }
    return;
  }
  if (id != 160 && id != 316 && id != 317) {
    return;
  }
  if (strategy->_helperEnterGarden.contractToCollect == reinterpret_cast<MsgAvatarGone*>(msg)->avatar) {
    strategy->_helperEnterGarden.contractToCollect = nullptr;
  }
}
DETIP_NATIVE(sub_82469D80, entityStrategyPinataAnimalIdHelperEnterGardenMessage);

// entityStrategyPinataAnimalIdHelperEnterGardenInit(strategy): the helper walks at urgency 2 (the body's speed set
// flag on), loses abilities 3, 4, 17, 19, 1 and 115, keeps off boundaries when it would cross them, is unavailable for
// interaction and starts entering (sub state 135).
void entityStrategyPinataAnimalIdHelperEnterGardenInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  EntityPinataBodyOf(ActorBody(actor))->urgency = kEnterSpeed;
  FlagAt(actor, kBodySpeedSet) = 1;
  AbilityModify(actor, 3, 0);
  AbilityModify(actor, 4, 0);
  AbilityModify(actor, 17, 0);
  AbilityModify(actor, 19, 0);
  AbilityModify(actor, 1, 0);
  AbilityModify(actor, 115, 0);
  if (entityMindPinataAnimalInstGetWillCrossBoundarySurface(EntityAnimalMindOf(mind)) != 0) {
    AdjustSurfaceCosts(mind, 0);
  }
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 1);
  entityStrategyPinataAnimalIdHelperEnterGarden_meSetSubState(strategy, kSubStateEnter);
}
DETIP_NATIVE(sub_824694F0, entityStrategyPinataAnimalIdHelperEnterGardenInit);

// entityStrategyPinataAnimalIdHelperEnterGardenRelease(strategy): the way point hub given up, the speed and
// boundaries back, available again. A helper still holding its contract blows it up and goes to work: unavailable,
// working, without its workplace abilities, and every avatar in the scene told (message 328).
void entityStrategyPinataAnimalIdHelperEnterGardenRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = 0;
  garden::gardenWayPointsFinishedWithHub(JuiceOf(actor)->garden, actor::AsObj(actor)->_id.complete.id);
  FlagAt(actor, kBodySpeedSet) = 0;
  AdjustSurfaceCosts(mind, 0);
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 0);
  if (strategy->_helperEnterGarden.contractToCollect == nullptr) {
    return;
  }
  avatar::avatarInst_s* helper = Actor(strategy);
  meExplodeContract(strategy);
  FlagAt(helper, kBodyAtWork) = 1;
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(helper, 1);
  support::supportPinataHelperSetWorkplaceAbilities(helper, 0);
  FlagAt(helper, kBodyWorking) = 1;
  MsgAvatarAnswer msg;
  obj::objMsgInit(&msg.header, kMsgHelperAtWork);
  msg.avatar = helper;
  scene::sceneObjMsgSendToAllInScene(helper->scene, &msg.header);
}
DETIP_NATIVE(sub_824695F8, entityStrategyPinataAnimalIdHelperEnterGardenRelease);

// entityStrategyPinataAnimalIdHelperEnterGardenTick(strategy): a helper that left its vertex path is off it. By sub
// state: 135 waits for the ui to let it arrive, then shows it (its label's original owner data freed when it carries a
// contract) and walks its path (145, 144 or 147 by the path's kind); 146 arrives: most helpers outside the garden
// tell everyone (329) and, unless held back, start at the path's start, then look for their contract (47); Seedos
// (385, 387, 394, 402) go straight to work (43). 47 walks in (3); 3 collects its contract on arrival, or goes to
// work (43) or retries (127); 127 waits, then walks in again (3) or heads for a spot near it inside the garden; 21
// goes to work once its goals are done; 43 arrives at the garden. Any other sub state keeps it on its path until it
// gets home. 0, 56, 134 and 151 do nothing.
void entityStrategyPinataAnimalIdHelperEnterGardenTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  entityStrategyPinataAnimalHelperEnterGarden_s& enter = strategy->_helperEnterGarden;
  if (enter.isWaitingForPath != 0 && FlagAt(body, kBodyOffPath) != 0) {
    enter.isWaitingForPath = 0;
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case 0:
    case 56:
    case 134:
    case 151:
      return;
    case kSubStateEnter: {
      MsgHelperArriving msg;
      obj::objMsgInit(&msg.header, kMsgHelperArriving);
      msg.tag = actor->_pinata.tag;
      msg.answer = 0;
      ui::uiSystemMessageHandler(&msg);
      if (msg.answer != 0) {
        return;
      }
      avatar::avatarDrawAddToLists(actor, actor->scene);
      if (FlagAt(body, kBodyCarriesContract) != 0) {
        pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
        support::supportPinataLabelClearTextureOverrides(juice);
        if (juice->originalOwnersLabelData != nullptr) {
          gl::glMemFree(juice->originalOwnersLabelData);
          juice->originalOwnersLabelData = nullptr;
        }
        juice->labelIsPlayerLabel = 0;
      }
      const int32_t paths = strategy->_approachGarden.approachMode;
      uint32_t next = 147;
      if (paths == 0 || paths == 2) {
        next = 145;
      } else if (paths == 3) {
        next = 144;
      }
      entityStrategyPinataAnimalVertexPathsTickApproach(strategy, next);
      return;
    }
    case kSubStateArrive: {
      switch (actor->_pinata.tag) {
        case 385:
        case 387:
        case 394:
        case 402:
          entityStrategyPinataAnimalIdHelperEnterGarden_meSetSubState(strategy, kSubStateAtWork);
          return;
        default:
          break;
      }
      ml::mlVec pos;
      avatar::avatarPosGet(actor, &pos);
      if (garden::gardenRegionGetRegionIdFromPosition(JuiceOf(actor)->garden, &pos) == kRegionOutside) {
        MsgAvatarAnswer msg;
        obj::objMsgInit(&msg.header, kMsgHelperInGarden);
        msg.avatar = actor;
        msg.answer = 0;
        SendToSceneControllers(actor->scene, &msg.header);
        ui::uiSystemMessageHandler(&msg);
        if (msg.answer != 0) {
          return;
        }
        actor::actorPosSet(actor, &strategy->_approachGarden.finalDestination);
      }
      entityStrategyPinataAnimalIdHelperEnterGarden_meSetSubState(strategy, kSubStateFindContract);
      return;
    }
    case kSubStateFindContract:
      entityStrategyPinataAnimalIdHelperEnterGarden_meSetSubState(strategy, kSubStateWalkIn);
      return;
    case kSubStateWalkIn: {
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      if (FlagAt(body, kBodyCarriesContract) != 0) {
        meHandleContractCollection(strategy);
      } else {
        entityStrategyPinataAnimalIdHelperEnterGarden_meSetSubState(strategy, reached != 0 ? kSubStateAtWork : kSubStateRetry);
      }
      return;
    }
    case kSubStateRetry: {
      if (IsSet(enter.retryContractTimer)) {
        const float left = enter.retryContractTimer - StepOf(actor);
        const float timer = std::max(left, 0.0f);
        enter.retryContractTimer = timer;
        if (timer == 0.0f) {
          entityStrategyPinataAnimalIdHelperEnterGarden_meSetSubState(strategy, kSubStateWalkIn);
          return;
        }
      }
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      ml::mlVec pos;
      avatar::avatarPosGet(actor, &pos);
      const int32_t region = garden::gardenRegionGetRegionIdFromPosition(JuiceOf(actor)->garden, &pos);
      const uint32_t inGarden = region == kRegionGarden && reached != 0 ? 1u : 0u;
      ml::mlVec destination;
      // r6 and r7 hold the high halves of the constants' addresses; the search overwrites them before it reads them.
      if (support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &destination, &pos, inGarden, 0, 0, 0, kRetryNear, kRetryFar) == 0) {
        return;
      }
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      context.moveMask = 3;
      context.urgency = 1.0f;
      context.allowClipping = 1;
      context.isWillingToCrossBoundaries = inGarden == 0 ? 1u : 0u;
      meMoveToPosition(&context, &destination);
      return;
    }
    case kSubStateCollected:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdHelperEnterGarden_meSetSubState(strategy, kSubStateAtWork);
      }
      return;
    case kSubStateAtWork:
      support::supportPinataHelperArriveAtGarden(actor);
      return;
    default:
      entityStrategyPinataAnimalVertexPathsInitApproach(strategy);
      if (enter.isWaitingForPath == 0 && body->_state.id == kBodyStateAtHome) {
        support::supportPinataHelperArriveAtHome(actor);
      }
      return;
  }
}
DETIP_NATIVE(sub_824696E8, entityStrategyPinataAnimalIdHelperEnterGardenTick);

// entityStrategyPinataAnimalIdHelperEnterGarden_meSetSubState(strategy, subState): 135 gets the helper onto the
// nearest vertex path (hidden from the draw lists until it arrives) or removes it from the scene when there is none;
// 47 finds the contract of its kind within reach, claims it (362) and gets its tries (the parameters' tries); 3 lets it
// cross boundaries and heads for the contract (when it carries one) or a reachable safe point inside the garden; 127
// waits the parameters' retry seconds; 43 sets it to work: resident, no longer carrying a contract, its abilities set
// up, its path timer and speed flag back, kept off boundaries and available again.
void entityStrategyPinataAnimalIdHelperEnterGarden_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  entityStrategyPinataAnimalHelperEnterGarden_s& enter = strategy->_helperEnterGarden;
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kSubStateEnter:
      if (entityStrategyPinataAnimalVertexPathsGetOnNearest(strategy, static_cast<uint32_t>(strategy->_approachGarden.approachMode), 1, &strategy->_approachGarden.finalDestination) == 0) {
        scene::sceneAvatarRemoveInstX(actor);
        return;
      }
      enter.isWaitingForPath = 1;
      avatar::avatarDrawRemoveFromLists(actor, 0);
      FlagAt(body, kBodyHidden) = 0;
      return;
    case kSubStateFindContract: {
      if (FlagAt(body, kBodyCarriesContract) == 0) {
        return;
      }
      const HelperEnterGardenParams* params = Params(strategy);
      app::appScene_s* scene = actor->scene;
      const int32_t contractTag = support::supportPinataContractGetContractForHelper(actor->_pinata.tag);
      // r7 holds the high half of the callback's address; the search does not read it.
      avatar::avatarInst_s* contract = scene::scenePinataSearchFindClosestPinataTagCustom(scene, actor, nullptr, contractTag, 0, nullptr, &kContractSearchFlags, meCheckContract, 0.0f, nullptr);
      enter.contractToCollect = contract;
      if (contract == nullptr) {
        enter.timesTriedToCollectContract = 0;
        return;
      }
      MsgAvatarAnswer msg;
      obj::objMsgInit(&msg.header, kMsgContractClaimed);
      msg.avatar = actor;
      actor::SendMsg(contract, &msg.header);
      enter.timesTriedToCollectContract = params->contractTries;
      return;
    }
    case kSubStateWalkIn: {
      AdjustSurfaceCosts(mind, 1);
      if (FlagAt(actor, kBodyCarriesContract) != 0) {
        meHeadForContract(strategy);
        return;
      }
      avatar::avatarInst_s* helper = Actor(strategy);
      ml::mlVec inside;
      const ml::mlVec* destination = nullptr;
      if (entityStrategyPinataAnimalGardenGetClosestSafePointInsideGardenX(strategy, &inside) != 0) {
        ml::mlVec from;
        avatar::avatarPosGet(helper, &from);
        ds::dsList_s* result = nullptr;
        if (support::supportPinataAStarReachCanPathFromActorToPosition(&result, helper, &from, &inside, 1) != 0) {
          destination = &inside;
        }
      }
      entityStrategyPinataAnimalGardenMoveIntoGarden(strategy, destination, 0);
      return;
    }
    case kSubStateRetry:
      enter.retryContractTimer = static_cast<float>(Params(strategy)->retryWait);
      return;
    case kSubStateAtWork:
      support::supportPinataMsg_Send_SetResident(actor, 1, 1);
      if (FlagAt(actor, kBodyCarriesContract) != 0) {
        FlagAt(actor, kBodyCarriesContract) = 0;
      }
      meSetupHelperAbilites(actor);
      // The path's speed (stage 1's name for the visit state's tutorial wait timer, +3876).
      strategy->_visit.tutorialWaitTimer = 0.0f;
      FlagAt(body, kBodySpeedSet) = 0;
      AdjustSurfaceCosts(mind, 0);
      support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 0);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82469DD8, entityStrategyPinataAnimalIdHelperEnterGarden_meSetSubState);

}  // namespace detip::native::entity
