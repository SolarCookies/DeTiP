// entity_strategy_pinata_animal_id_ruffianparalysed, native: the strategy where a ruffian is paralysed for a while
// (stage 1 game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_ruffianparalysed.cpp).

#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id09.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kStateParalysed = 134;
constexpr int32_t kStateRecovered = 160;
constexpr float kParalysedTime = 20.0f;  // 0x8215C718

constexpr uint32_t kMsgCaught = 20;          // the avatar that caught the ruffian
constexpr uint32_t kMsgRuffianCaught = 592;  // the ruffian, and who caught it
constexpr int32_t kTagRuffianBoss = 403;
constexpr int32_t kTagCatcherA = 41;
constexpr int32_t kTagCatcherB = 101;
constexpr int32_t kStrategyCatching = 1222;

// Message 592 (name proposed): a ruffian caught, and who caught it.
struct RuffianCaughtMsg_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> ruffian;
  Ptr<avatar::avatarInst_s> catcher;
};

// The scene control a node of the scene's controller list belongs to.
scene::sceneControlObjInst_s* ControllerOfNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(scene::sceneControlObjInst_s, listNode));
}

}  // namespace

// entityStrategyPinataAnimalIdRuffianParalysedInit(strategy): paralysed: a 20 second wait.
void entityStrategyPinataAnimalIdRuffianParalysedInit(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = MindThroughBody(Actor(strategy));
  strategy->subState = kStateParalysed;
  AddWaitGoal(mind, kParalysedTime, kParalysedTime);
}
DETIP_NATIVE(sub_8248D908, entityStrategyPinataAnimalIdRuffianParalysedInit);

// entityStrategyPinataAnimalIdRuffianParalysedTick(strategy): once the wait is over the ruffian recovers (its goals
// cleared), then picks something else to do.
void entityStrategyPinataAnimalIdRuffianParalysedTick(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t state = strategy->subState;
  actor::actorMindInst_s* mind = Mind(strategy);
  if (state == kStateParalysed) {
    if (!GoalListEmpty(mind)) {
      return;
    }
    actor::actorMindInst_s* bodyMind = MindThroughBody(Actor(strategy));
    strategy->subState = kStateRecovered;
    actor::actorMindGoalListClear(bodyMind);
  } else if (state == kStateRecovered) {
    entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
  }
}
DETIP_NATIVE(sub_8248D958, entityStrategyPinataAnimalIdRuffianParalysedTick);

// entityStrategyPinataAnimalIdRuffianParalysedMessage(strategy, msg) (name proposed, 8248D9B0 has none in IDA): the
// ruffian boss caught by a catcher running the catching strategy tells every controller of the scene, then the ui.
void entityStrategyPinataAnimalIdRuffianParalysedMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  if (msg->id != kMsgCaught) {
    return;
  }
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* catcher = reinterpret_cast<pinataactor::pinataactorMsgAvatar_s*>(msg)->avatar;
  if (actor->_pinata.tag != kTagRuffianBoss) {
    return;
  }
  const int32_t tag = catcher->_pinata.tag;
  if (tag != kTagCatcherA && tag != kTagCatcherB) {
    return;
  }
  if (static_cast<int32_t>(ActorStrategy(catcher)->_strategy.strategyId) != kStrategyCatching) {
    return;
  }
  app::appScene_s* scene = actor->scene;
  RuffianCaughtMsg_s caught;
  obj::objMsgInit(&caught.header, kMsgRuffianCaught);
  caught.ruffian = actor;
  caught.catcher = catcher;
  for (ds::dsLinkedListNode_s* node = app::appSceneGetControllers(scene)->sentinel.nextPtr; node != nullptr;) {
    scene::sceneControlObjInst_s* controller = ControllerOfNode(node);
    node = node->nextPtr;
    obj::objInstSendMsg(&controller->objInstance, &caught.header);
  }
  ui::uiSystemMessageHandler(&caught);
}
DETIP_NATIVE(sub_8248D9B0, entityStrategyPinataAnimalIdRuffianParalysedMessage);

}  // namespace detip::native::entity
