// entity_strategy_pinata_animal_id_trampled, native: the strategy while an animal is being trampled.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id11.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kBodyDown = 1102;   // u8: the body is still down
constexpr uint32_t kBodyAwake = 1139;  // u8
constexpr uint32_t kCharacterDastardos = 383;
constexpr uint32_t kEventTrampled = 71;
constexpr int32_t kClassToyPod = 42;
constexpr uint32_t kMsgSoundEvent = 517;

// objMsg_e 517: an event the animal tells itself ({event, tag}).
struct entityMsgSoundEvent_s {
  obj::objMsg_s header;
  uint32_t event;  // +0x04
  uint32_t tag;    // +0x08
};

}  // namespace

// entityStrategyPinataAnimalIdTrampledInit(strategy): Dastardos comments on the trampling (not for a rested animal, and
// only while it is awake); the goals are cleared.
void entityStrategyPinataAnimalIdTrampledInit(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  avatar::avatarInst_s* actor = mind->actor;
  if (!IsRested(actor) && PinataBodyFlag(actor, kBodyAwake) != 0) {
    game::gameEventSendCharacterFromTable(kCharacterDastardos, kEventTrampled, actor, nullptr, nullptr, 1);
  }
  actor::actorMindGoalListClear(mind);
}
DETIP_NATIVE(sub_8249BF50, entityStrategyPinataAnimalIdTrampledInit);

// entityStrategyPinataAnimalIdTrampledTick(strategy): once the body is up again (+1102 clear) the animal picks
// something else, first telling itself (517: 36, 32000) when it is awake and was trampled by something (the body's
// target, +1192) other than a toy pod (class 42).
void entityStrategyPinataAnimalIdTrampledTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (PinataBodyFlag(body, kBodyDown) != 0) {
    return;
  }
  avatar::avatarInst_s* trampler = PinataBody(body)->targetAvatar;
  if (PinataBodyFlag(body, kBodyAwake) != 0 && trampler != nullptr && static_cast<int32_t>(trampler->_pinata.tagClass) != kClassToyPod) {
    entityMsgSoundEvent_s msg;
    obj::objMsgInit(&msg.header, kMsgSoundEvent);
    msg.event = 36;
    msg.tag = 32000;
    SendToAvatar(actor, &msg.header);
  }
  entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
}
DETIP_NATIVE(sub_8249BFE0, entityStrategyPinataAnimalIdTrampledTick);

}  // namespace detip::native::entity
