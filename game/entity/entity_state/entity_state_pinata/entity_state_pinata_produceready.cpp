// entity_state_pinata_produceready, native: the produce ready state, an animal ready to give its produce.

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_produceready.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

constexpr uint32_t kNoGameEvent = 0xFFFFFFFFu;

// supportPinataTag_e of the produce, and the pinatascriptPlayerStat_e of the first time each can be produced.
constexpr int32_t kTagProduceHoney = 680;
constexpr int32_t kTagProduceMilk = 681;
constexpr int32_t kTagProduceWool = 682;
constexpr uint32_t kStatFirstBeeCanProduce = 9117;
constexpr uint32_t kStatFirstCowCanProduce = 9328;
constexpr uint32_t kStatFirstSheepCanProduce = 9115;

// The game event: Dedos (supportPinataTag_Helper_dedos) with the can produce line.
constexpr uint32_t kCharacterDedos = 383;
constexpr uint32_t kLineCanProduce = 147;

// The anim event message, whose produce event makes the animal stop being ready.
constexpr uint32_t kMsgAnimEvent = 11;

// The produce ready state's table (0x83EE05E8) and its ready byte (0x83EE0698).
actor::ClassFuncTable<actor::actorStateFunc_s>& ProduceReadyFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

entityStatePinataProduceReadyInst_s* ProduceReadyOf(obj::objInst_s* inst) {
  return reinterpret_cast<entityStatePinataProduceReadyInst_s*>(inst);
}

}  // namespace

// entityStatePinataProduceReady_meGetSize(sizeInfo): the sizes of a produce ready state and of its parameters (240 and
// 336 bytes on the guest).
void entityStatePinataProduceReady_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataProduceReadyInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataAnim2StandParams_s);
}
DETIP_NATIVE(sub_8242BF88, entityStatePinataProduceReady_meGetSize);

// entityStatePinataProduceReadyClassFuncGet(): the produce ready state's function table, filled on the first call:
// entityStatePinataAnim2StandClassFuncInit's, with its own slots.
obj::objFunc_s* entityStatePinataProduceReadyClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = ProduceReadyFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    entityStatePinataAnim2StandClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataProduceReady_meGetSize;
    funcs->obj.constructor = entityStatePinataProduceReady_meInstConstruct;
    funcs->obj.destructor = entityStatePinataProduceReady_meInstDestruct;
    funcs->obj.message = entityStatePinataProduceReady_meInstMessage;
  });
}
DETIP_NATIVE(sub_8242BFA0, entityStatePinataProduceReadyClassFuncGet);

// entityStatePinataProduceReady_meInstConstruct(inst, params, fromStream): no game event yet; the first time the
// player's bee, cow or sheep can produce (its first can produce player stat not set), the stat is set and Dedos says so
// (character 383, line 147), the event kept to be ended with the state. Always succeeds.
int32_t entityStatePinataProduceReady_meInstConstruct(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, int32_t fromStream) {
  entityStatePinataProduceReadyInst_s* state = ProduceReadyOf(inst);
  avatar::avatarInst_s* actor = StateActor(&state->anim2Stand.state);
  const int32_t produceTag = stats::statsActorAnimalGetProduceTag(ActorStats(actor));  // read without stats too, as the original does
  state->gameEvent = kNoGameEvent;
  if (fromStream != 0) {
    return 1;
  }
  uint32_t stat;
  if (produceTag == kTagProduceHoney) {
    stat = kStatFirstBeeCanProduce;
  } else if (produceTag == kTagProduceMilk) {
    stat = kStatFirstCowCanProduce;
  } else if (produceTag == kTagProduceWool) {
    stat = kStatFirstSheepCanProduce;
  } else {
    return 1;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player::playerInstGetCurrentPlayer()) != 0) {
    return 1;
  }
  support::supportPinataMsg_Send_SetClearPlayerStat(stat, 1);
  // gameEventSendCharacterFromTableEx's eight stack words: no arguments, 1, 0, 0, 1, -1, 0, -1.
  state->gameEvent = game::gameEventSendCharacterFromTableEx(kCharacterDedos, kLineCanProduce, kNoGameEvent, actor, 0, actor, 0, 0, nullptr, 1, 0, 0, 1, kNoGameEvent, 0, kNoGameEvent);
  return 1;
}
DETIP_NATIVE(sub_8242C020, entityStatePinataProduceReady_meInstConstruct);

// entityStatePinataProduceReady_meInstDestruct(inst): the animal ready to produce again, and the state's game event
// forgotten.
void entityStatePinataProduceReady_meInstDestruct(obj::objInst_s* inst) {
  entityStatePinataProduceReadyInst_s* state = ProduceReadyOf(inst);
  support::supportPinataAnimalSetReadyToProduce(StateActor(&state->anim2Stand.state), 1);
  if (state->gameEvent != kNoGameEvent) {
    state->gameEvent = kNoGameEvent;
  }
}
DETIP_NATIVE(sub_8242C140, entityStatePinataProduceReady_meInstDestruct);

// entityStatePinataProduceReady_meInstMessage(inst, msg): the first anim event 87 makes the animal stop being ready to
// produce (its producer part switch off when it has one); the transition message goes to the anim to stand state's
// code. The original returns nothing.
uint32_t entityStatePinataProduceReady_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  entityStatePinataProduceReadyInst_s* state = ProduceReadyOf(inst);
  if (msg->id == kMsgAnimEvent && reinterpret_cast<const actor::actorAnimEventMsg_s*>(msg)->event->eventId == kAnimEventSpecialUse) {
    avatar::avatarInst_s* actor = StateActor(&state->anim2Stand.state);
    const stats::statsCommon_s* stats = ActorStats(actor);
    if (state->setShapesOn == 0) {
      support::supportPinataAnimalSetReadyToProduce(actor, 0);
      if (stats::statsActorAnimalGetProducerUsesPartSwitch(stats) != 0) {
        avatar::avatarModelSetSwitchState(actor, 0, 0);
      }
      state->setShapesOn = 1;
    }
  }
  if (msg->id == kMsgStateTransition) {
    entityStatePinataAnim2Stand_meProcessTransitionMsg(&state->anim2Stand, reinterpret_cast<entityMsgStateTransition_s*>(msg));
  }
  return 0;
}
DETIP_NATIVE(sub_8242C190, entityStatePinataProduceReady_meInstMessage);

// entityStatePinataProduceReadyInst_Serialise(stream, state): a produce ready state instance (240 bytes on the guest):
// setShapesOn.
int32_t entityStatePinataProduceReadyInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataProduceReadyInst_s* state) {
  actor::SetSize<entityStatePinataProduceReadyInst_s>(stream);
  serialise::RWBool(stream, &state->setShapesOn, "setShapesOn");
  return 1;
}
DETIP_NATIVE(sub_8242C240, entityStatePinataProduceReadyInst_Serialise);

}  // namespace detip::native::entity
