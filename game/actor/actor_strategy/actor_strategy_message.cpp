// actor_strategy_message, native: the strategy class's message handler, which every actor strategy's own handler ends
// with.

#include "game/actor/actor_mind.h"
#include "game/actor/actor_mind_pending.h"
#include "game/actor/actor_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_types.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

// objMsg_e: the messages the strategy class handles.
constexpr uint32_t kMsgAction = 11;          // the action at +12
constexpr uint32_t kMsgStrategyReset = 51;
constexpr uint32_t kMsgDefaultStrategy = 90;
constexpr uint32_t kMsgIdleStrategy = 109;
constexpr uint32_t kMsgSetStrategy = 118;    // the strategy id at +4
constexpr uint32_t kMsgSceneStarted = 163;
constexpr uint32_t kMsgSceneEnded = 167;

// The action kind of a ruffian trampling.
constexpr uint16_t kActionKindRuffian = 89;

// The actor type whose strategy lock is the scene's second word.
constexpr uint32_t kActorTypeSecondLock = 2;

// Whether the actor's strategy may not change now: the scene's first lock word, or its second for an actor of type 2.
bool StrategyLocked(const avatar::avatarInst_s* actor) {
  const uint32_t which = ActorOf(actor)->type == kActorTypeSecondLock ? 1u : 0u;
  return app::appSceneGetStrategyLock(avatar::avatarInstGetScene(actor), which) != 0;
}

// A ruffian's trampling of the actor: unless the actor is a ruffian itself, the avatar the ruffian trampled first
// (when it has tried a smash and is not a decoy) is destroyed outright from the actor's position.
void ActionByRuffian(actorStrategyInst_s* strategy, avatar::avatarInst_s* actor) {
  if (strategy->strategyId == kStrategyIdRuffian) {
    return;
  }
  pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  garden::gardenMain_s* garden = juice != nullptr ? juice->garden.get() : nullptr;
  entity::entitySceneControlPinataRuffianNode_s* node = entity::scenecontrol::entitySceneControlPinataRuffiansGetRuffianNode(garden::gardenMainGetRuffians(garden), actor);
  if (node == nullptr) {
    return;  // the guest reads the list at +28 and +32 of address 0, two equal words
  }
  const ds::dsList2_s* trampled = &node->trampleAvatarsList;
  if (trampled->top == trampled->base) {
    return;
  }
  const auto* first = reinterpret_cast<const entity::entitySceneControlPinataRuffiansTrampleAvatar_s*>(trampled->base.get());
  if (first == nullptr || first->hasAttemptedSmash == 0 || first->avatar == nullptr) {
    return;
  }
  avatar::avatarInst_s* object = first->avatar;
  if (support::supportPinataObjIsDecoy(object) != 0) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  support::supportPinataMsg_Send_ImpactInstantDestruction(object, actor, &pos);
}

}  // namespace

// _actorStrategyMessageHandler(strategy, msg): a ruffian's action (11, kind 89) on an actor that is not itself a
// ruffian destroys the first avatar the ruffian trampled outright (unless that is a decoy); 51 drops the strategy (to
// none) unless it is 1011, 90 goes back to the default strategy, 109 to the idle one (1032) and 118 to the message's,
// when changes are allowed; 163 resets an actor whose strategy is locked (51 sent to it) or starts the initial
// strategy; 167 drops the strategy. The guest returns whatever its last call left in r3 (callers pass it on and
// nothing reads it); natively it returns 0.
uint32_t _actorStrategyMessageHandler(actorStrategyInst_s* strategy, obj::objMsg_s* msg) {
  avatar::avatarInst_s* actor = strategy->actor;
  switch (msg->id) {
    case kMsgAction:
      if (AsMsg<actorStrategyMsgAction_s>(msg)->action->kind == kActionKindRuffian) {
        ActionByRuffian(strategy, actor);
      }
      break;
    case kMsgStrategyReset:
      if (strategy->strategyId != kStrategyIdKeepOnReset) {
        actorStrategyInstSetStrategyId(strategy, kStrategyIdNone);
      }
      break;
    case kMsgDefaultStrategy:
      actorStrategyInstSetStrategyId(strategy, strategy->defaultStrategyId);
      break;
    case kMsgIdleStrategy:
      if (strategy->disableStrategyChanges == 0 && !StrategyLocked(actor)) {
        actorStrategyInstSetStrategyId(strategy, kStrategyIdIdle);
      }
      break;
    case kMsgSetStrategy:
      if (strategy->disableStrategyChanges == 0 && !StrategyLocked(actor)) {
        actorStrategyInstSetStrategyId(strategy, AsMsg<actorStrategyMsgSetStrategy_s>(msg)->strategyId);
      }
      break;
    case kMsgSceneStarted:
      if (!StrategyLocked(actor)) {
        actorStrategyInstSetStrategyId(strategy, strategy->initialStrategyId);
      } else {
        obj::objMsg_s reset;
        obj::objMsgInit(&reset, kMsgStrategyReset);
        SendMsg(actor, &reset);
      }
      break;
    case kMsgSceneEnded:
      actorStrategyInstSetStrategyId(strategy, kStrategyIdNone);
      break;
    default:
      break;
  }
  return 0;
}
DETIP_NATIVE(sub_821BF158, _actorStrategyMessageHandler);

}  // namespace detip::native::actor
