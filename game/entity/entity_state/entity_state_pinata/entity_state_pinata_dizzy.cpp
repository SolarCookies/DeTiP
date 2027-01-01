// entity_state_pinata_dizzy, native: the dizzy state, an anim to stand state that loops for as long as the pinata
// stays dizzy and ends a fight when a projectile hits it.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_dizzy.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

// objMsg_Pinata_ProjectileHit_s (467): a projectile hit an avatar, the target at +8.
constexpr uint32_t kMsgProjectileHit = 467;

struct MsgProjectileHit_s {
  obj::objMsg_s msg;
  uint32_t unknown_04;
  Ptr<avatar::avatarInst_s> target;
};

constexpr uint32_t kExitTransitionDizzyHit = 99;
constexpr float kRemoteDizzyTime = std::bit_cast<float>(0x4479F99Au);  // 999.9 (0x82161800): a remote pinata stays dizzy

// The fight anims of the hit: the strong one when the pinata's fight ability is one or two below its opponent's.
constexpr uint32_t kFightAnimHit = 5;
constexpr uint32_t kFightAnimHitStrong = 6;

// The dizzy state's table (0x83EDE1F0) and its ready byte (0x83EDE2A0).
actor::ClassFuncTable<actor::actorStateFunc_s>& DizzyFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

}  // namespace

// entityStatePinataDizzyClassFuncGet(): the dizzy state's function table, filled on the first call:
// entityStatePinataAnim2StandClassFuncInit's, with its own slots.
obj::objFunc_s* entityStatePinataDizzyClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = DizzyFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    entityStatePinataAnim2StandClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataAnim2Stand_meGetSize;
    funcs->obj.constructor = entityStatePinataDizzy_meInstConstruct;
    funcs->obj.destructor = obj::objNullDestructor;
    funcs->obj.message = entityStatePinataDizzy_meInstMessage;
  });
}
DETIP_NATIVE(sub_82419CD8, entityStatePinataDizzyClassFuncGet);

// entityStatePinataDizzy_meInstConstruct(inst, params, fromStream): a new dizzy state loops for as long as the pinata
// is dizzy: what it tells (supportPinataMsg_Send_GetDizzy) when this box owns it, practically for ever when another
// box does. Always succeeds.
int32_t entityStatePinataDizzy_meInstConstruct(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, int32_t fromStream) {
  if (fromStream == 0) {
    entityStatePinataAnim2StandInst_s* state = Anim2StandOf(inst);
    avatar::avatarInst_s* actor = StateActor(&state->state);
    float time;
    if (pinataactor::IsLocal(actor)) {
      float dizzy;
      support::supportPinataMsg_Send_GetDizzy(actor, &dizzy);
      time = dizzy;
    } else {
      time = kRemoteDizzyTime;
    }
    state->loopTime = time;
  }
  return 1;
}
DETIP_NATIVE(sub_82419D58, entityStatePinataDizzy_meInstConstruct);

// entityStatePinataDizzy_meInstMessage(inst, msg): a projectile hitting this pinata ends the state at once and plays
// the fight anim of the hit (meHandleProjectileHitMessage, inlined: the strong hit when its fight ability is one or two
// below its opponent's); the state transition message goes to the anim to stand state's transition code. Returns the
// last call's answer; the original leaves the state in r3 when there was none, which is 0 here.
uint32_t entityStatePinataDizzy_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  entityStatePinataAnim2StandInst_s* state = Anim2StandOf(inst);
  uint32_t result = 0;
  if (msg->id == kMsgProjectileHit) {
    avatar::avatarInst_s* actor = StateActor(&state->state);
    if (reinterpret_cast<const MsgProjectileHit_s*>(msg)->target.get() == actor) {
      avatar::avatarInst_s* opponent = support::supportPinataMsg_Send_GetOpponent(actor);
      const uint32_t ability = static_cast<uint32_t>(support::supportPinataFightGetFightAbility(actor->scene, actor));
      const uint32_t opponentAbility = static_cast<uint32_t>(support::supportPinataFightGetFightAbility(opponent->scene, opponent));
      state->exitStateTransition = kExitTransitionDizzyHit;
      state->mustEndNow = 1;
      entityStatePinataAnim2Stand_meSetMode(state, kAnim2StandModeOutOf);
      const uint32_t anim = (ability - opponentAbility) > static_cast<uint32_t>(-3) ? kFightAnimHitStrong : kFightAnimHit;
      result = support::supportPinataFightSetAnim(actor, anim);
    }
  }
  if (msg->id == kMsgStateTransition) {
    result = entityStatePinataAnim2Stand_meProcessTransitionMsg(state, reinterpret_cast<entityMsgStateTransition_s*>(msg));
  }
  return result;
}
DETIP_NATIVE(sub_82419DD0, entityStatePinataDizzy_meInstMessage);

}  // namespace detip::native::entity
