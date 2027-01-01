// entity_state_pinata_climb, native: the climb state (class 75), a path state for climbing: it holds the climbing body
// flag while it runs and falls or pushes off the path when the body stops holding on.

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_climb.h"

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_path.h"
#include "game/entity/entity_support.h"

namespace detip::native::entity {

namespace {

constexpr uint32_t kExitTransitionClimbOff = 98;  // the exit transition a push off the path takes
constexpr uint32_t kNodeTypeEvent = 4;            // dbVertexPathNode_s.type of a node with an event
constexpr uint16_t kEventReachedTop = 1;

// The tags of the pinatas that climb without turning.
constexpr int32_t kTagNoTurnA = 15;
constexpr int32_t kTagNoTurnB = 20;
constexpr int32_t kTagNoTurnC = 73;

// The climb state's class table (0x83EDD950) and whether it is filled (the byte at 0x83EDDA00).
actor::ClassFuncTable<actor::actorStateFunc_s>& ClimbFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

// meInstConstruct(state, params, fromStream): a new climb state sets the body's climbing flag and the path's curve
// modifier; the pinatas with tags 15, 20 and 73 climb without turning. Always succeeds.
int32_t meInstConstruct(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, int32_t fromStream) {
  entityStatePinataPathInst_s* state = PathStateOf(inst);
  entityBodyPinataInst_s* body = EntityPinataBodyOf(state->state.body.get());
  const avatar::avatarInst_s* actor = body->pinataBody.actorBody.actor;
  if (fromStream == 0) {
    BodyFlag(body, kPathFlagClimbing) = 1;
    state->branchCurveModifier = 1;
    const int32_t tag = actor->_pinata.tag;
    if (tag == kTagNoTurnA || tag == kTagNoTurnB || tag == kTagNoTurnC) {
      state->enableTurning = 0;
    }
  }
  return 1;
}

}  // namespace
DETIP_NATIVE(sub_82417AA0, meInstConstruct);

namespace {

// meInstDestruct(state): the body's climbing flag cleared.
void meInstDestruct(obj::objInst_s* inst) {
  BodyFlag(EntityPinataBodyOf(PathStateOf(inst)->state.body.get()), kPathFlagClimbing) = 0;
}

}  // namespace
DETIP_NATIVE(sub_82417AF0, meInstDestruct);

namespace {

// meInstPreAnim(state, pad): on the body's current path node, a climbing state whose body holds on with either hand
// pushes off the path when it lets go and falls off otherwise, and one holding with neither hand pushes off unless it
// lets go; an event node of id 1 sets the reached top flag. Then the path state's own step.
void meInstPreAnim(actor::actorStateInst_s* inst, pad::padInfo_s* pad) {
  entityStatePinataPathInst_s* state = PathStateOf(inst);
  entityBodyPinataInst_s* body = EntityPinataBodyOf(state->state.body.get());
  entityBodyPinataPath_s* path = PathStackTop(body);
  if (path != nullptr && path->pathAvatar != nullptr && path->currentNodeIdx != -1) {
    const db::dbVertexPathNode_s* node = path->pathAvatar->_vertexPath.vertexPath->vertexNodeList + path->currentNodeIdx;
    if (state->mode == kPathModeHide) {
      const bool holding = BodyFlag(body, kPathFlagHoldingRight) != 0 || BodyFlag(body, kPathFlagHoldingLeft) != 0;
      const bool letGo = BodyFlag(body, kPathFlagCanFly) != 0;
      if (holding) {
        if (letGo) {
          state->exitStateTransition = kExitTransitionClimbOff;
          entityStatePinataPath_meSetModeX(state, body, kPathModePushState);
        } else {
          entityStatePinataPath_meSetModeX(state, body, kPathModeFallOffPath);
        }
      } else if (!letGo) {
        state->exitStateTransition = kExitTransitionClimbOff;
        entityStatePinataPath_meSetModeX(state, body, kPathModePushState);
      }
    }
    if (node->type == kNodeTypeEvent) {
      const uint16_t eventId = node->eventId;
      if (eventId == kEventReachedTop) {
        BodyFlag(body, kPathFlagReachedTop) = static_cast<uint8_t>(eventId);
      }
    }
  }
  entityStatePinataPathPreAnim(state, pad);
}

}  // namespace
DETIP_NATIVE(sub_82417B00, meInstPreAnim);

// entityStatePinataClimbClassFuncGet(): the climb state's function table, filled on the first call:
// entityStatePinataPathClassFuncInit's, with its own construction and step.
obj::objFunc_s* entityStatePinataClimbClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = ClimbFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    entityStatePinataPathClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataPath_meGetSize;
    funcs->obj.constructor = meInstConstruct;
    funcs->obj.destructor = meInstDestruct;
    funcs->preAnim = meInstPreAnim;
  });
}
DETIP_NATIVE(sub_82417A20, entityStatePinataClimbClassFuncGet);

}  // namespace detip::native::entity
