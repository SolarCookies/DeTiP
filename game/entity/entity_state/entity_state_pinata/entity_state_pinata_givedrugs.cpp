// entity_state_pinata_givedrugs, native: the give drugs state: the pinata takes out its spoon, loads and fires it a few
// times and puts it away.

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_givedrugs.h"

#include "core/native_alloc.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_perch_support.h"

namespace detip::native::entity {

using namespace statehelp;

namespace {

using State = entityStatePinataGiveDrugsInst_s;

constexpr int32_t kDrugShots = 3;
constexpr uint32_t kTransitionUnavailable = 34;  // answered as not taken

// The state's function table (0x83EDD670) and whether it is filled (the byte at 0x83EDD720).
actor::ClassFuncTable<actor::actorStateFunc_s>& GiveDrugsFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

// The class slots in the obj and state table types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return entityStatePinataGiveDrugs_meInstConstruct(StateOf<State>(inst), reinterpret_cast<const entityStatePinataGiveDrugsParams_s*>(params), fromStream);
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return entityStatePinataGiveDrugs_meInstMessage(StateOf<State>(inst), msg);
}

void PreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  entityStatePinataGiveDrugs_meInstPreAnim(StateOf<State>(state), pad);
}

}  // namespace

// entityStatePinataGiveDrugs_meGetSize(sizeInfo): the sizes of the state and of its parameters (152 and 208 bytes on
// the guest).
void entityStatePinataGiveDrugs_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(State);
  sizeInfo->parameters = sizeof(entityStatePinataGiveDrugsParams_s);
}
DETIP_NATIVE(sub_824203A8, entityStatePinataGiveDrugs_meGetSize);

// entityStatePinataGiveDrugsClassFuncGet(): the state's function table, filled on the first call:
// actorStateClassFuncInit's, with its own slots. (The guest's first call returns what the base init leaves in r3; the
// table is returned here.)
obj::objFunc_s* entityStatePinataGiveDrugsClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = GiveDrugsFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataGiveDrugs_meGetSize;
    funcs->obj.constructor = Construct;
    funcs->obj.destructor = obj::objNullDestructor;
    funcs->obj.message = Message;
    funcs->preAnim = PreAnim;
  });
}
DETIP_NATIVE(sub_824203C0, entityStatePinataGiveDrugsClassFuncGet);

// entityStatePinataGiveDrugs_meSetMode(state, mode): the state's mode and its entry: the anims of taking out, loading,
// firing and putting away the drugs (with the exit transition already chosen, loading goes straight to putting away),
// the exit transition asked for on OutOf, and on Done the next state picked: the stand (the swimming stand under water)
// for the stand transitions, none for any other on the owning box and the stand on a remote copy. (The original's tail
// calls to itself are the loop.)
void entityStatePinataGiveDrugs_meSetMode(State* state, uint32_t mode) {
  actor::actorBodyInst_s* body = state->state.body;
  if (state->mode == mode) {
    return;
  }
  for (;;) {
    state->mode = mode;
    switch (mode) {
      case kGiveDrugsModeDrugsOut:
        actor::actorBodyAnimSetAnimSafe(body, "drugsout");
        return;
      case kGiveDrugsModeLoadSpoon:
        if (state->exitStateTransition == 0) {
          actor::actorBodyAnimSetAnimSafe(body, "loadspoon");
          return;
        }
        mode = kGiveDrugsModeDrugsAway;
        break;
      case kGiveDrugsModeFire:
        actor::actorBodyAnimSetAnimSafe(body, "firesdrugs");
        return;
      case kGiveDrugsModeDrugsAway:
        actor::actorBodyAnimSetAnimSafe(body, "drugsaway");
        return;
      case kGiveDrugsModeOutOf:
        pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
        mode = kGiveDrugsModeDone;
        break;
      case kGiveDrugsModeDone:
        state->state.wantedStateId = StateAfterExit(state->state.body, static_cast<int32_t>(state->exitStateTransition));
        return;
      default:
        return;
    }
    body = state->state.body;
    if (state->mode == mode) {
      return;
    }
  }
}
DETIP_NATIVE(sub_82420448, entityStatePinataGiveDrugs_meSetMode);

// entityStatePinataGiveDrugs_meInstConstruct(state, params, fromStream): a new give drugs state reads the actor's
// rotation (and drops it), takes its stand buttons from the parameters, has three shots, clears the body's net sync
// state and takes out the drugs. Always succeeds.
int32_t entityStatePinataGiveDrugs_meInstConstruct(State* state, const entityStatePinataGiveDrugsParams_s* params, int32_t fromStream) {
  if (fromStream != 0) {
    return 1;
  }
  actor::actorBodyInst_s* body = state->state.body;
  ml::mlRot_s rotation;
  avatar::avatarRotGetPYR(body->actor, &rotation);
  state->standTransition = params->standTransition;
  state->standQuickTransition = params->standQuickTransition;
  state->drugCount = kDrugShots;
  NetSyncConstructState(EntityPinataBodyOf(body));
  state->mode = kGiveDrugsModeInit;
  entityStatePinataGiveDrugs_meSetMode(state, kGiveDrugsModeDrugsOut);
  return 1;
}
DETIP_NATIVE(sub_824205E0, entityStatePinataGiveDrugs_meInstConstruct);

// entityStatePinataGiveDrugs_meInstPreAnim(state, pad): the clock and the animation advanced; until an exit is chosen,
// the stand button chooses stand and the quick stand button chooses quick stand, leaving at once.
void entityStatePinataGiveDrugs_meInstPreAnim(State* state, pad::padInfo_s* pad) {
  AdvanceClock(&state->state);
  entityStatePinataGiveDrugs_meUpdateAnimation(state);
  if (state->exitStateTransition != 0) {
    return;
  }
  supportPinataActorStateWorkspace_s workspace;
  support::supportPinataActorStateGetWorkspace(state->state.body, pad, &workspace);
  const uint32_t button = workspace.buttons;
  if (button == state->standTransition.buttonState) {
    state->exitStateTransition = kTransitionStand;
  }
  if (button == state->standQuickTransition.buttonState) {
    state->exitStateTransition = kTransitionStandQuick;
    entityStatePinataGiveDrugs_meSetMode(state, kGiveDrugsModeOutOf);
  }
}
DETIP_NATIVE(sub_82420648, entityStatePinataGiveDrugs_meInstPreAnim);

// entityStatePinataGiveDrugs_meInstMessage(state, msg): the state transition message answered with its button (msg
// +8): stand's and quick stand's own; transition 34 becomes 125 with none, any other 127 with the stand button. (The
// guest leaves the state in r3; no caller reads it.)
uint32_t entityStatePinataGiveDrugs_meInstMessage(State* state, obj::objMsg_s* msg) {
  if (msg->id != kMsgStateTransition) {
    return 0;
  }
  entityMsgStateTransition_s* transition = AsTransitionMsg(msg);
  switch (transition->transition) {
    case kTransitionUnavailable:
      transition->value = 0;
      transition->transition = kTransitionNotTaken;
      break;
    case kTransitionStand:
      transition->value = static_cast<int32_t>(state->standTransition.buttonState);
      break;
    case kTransitionStandQuick:
      transition->value = static_cast<int32_t>(state->standQuickTransition.buttonState);
      break;
    default: {
      const uint32_t button = state->standTransition.buttonState;
      transition->transition = kTransitionHostOnly;
      transition->value = static_cast<int32_t>(button);
      break;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_824206F0, entityStatePinataGiveDrugs_meInstMessage);

// entityStatePinataGiveDrugs_meUpdateAnimation(state): each anim, once its stream ends, leads to the next mode: out to
// loading, loading to firing, firing back to loading while shots are left and else to putting away, putting away to
// OutOf for stand.
void entityStatePinataGiveDrugs_meUpdateAnimation(State* state) {
  avatar::avatarInst_s* actor = state->state.body->actor;
  switch (state->mode) {
    case kGiveDrugsModeDrugsOut:
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
        entityStatePinataGiveDrugs_meSetMode(state, kGiveDrugsModeLoadSpoon);
      }
      break;
    case kGiveDrugsModeLoadSpoon:
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
        entityStatePinataGiveDrugs_meSetMode(state, kGiveDrugsModeFire);
      }
      break;
    case kGiveDrugsModeFire:
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
        const int32_t left = state->drugCount - 1;
        state->drugCount = left;
        entityStatePinataGiveDrugs_meSetMode(state, left > 0 ? kGiveDrugsModeLoadSpoon : kGiveDrugsModeDrugsAway);
      }
      break;
    case kGiveDrugsModeDrugsAway:
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
        state->exitStateTransition = kTransitionStand;
        entityStatePinataGiveDrugs_meSetMode(state, kGiveDrugsModeOutOf);
      }
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82420758, entityStatePinataGiveDrugs_meUpdateAnimation);

// entityStatePinataGiveDrugsInst_Serialise(stream, state): a give drugs state instance (152 bytes on the guest):
// exitStateTransition, mode, drugCount, standTransition, standQuickTransition.
int32_t entityStatePinataGiveDrugsInst_Serialise(serialise::serialiseStream_s* stream, State* state) {
  using namespace serialise;
  actor::SetSize<State>(stream);
  RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  RWIntLeaveSuccess(stream, &state->mode, "mode");
  RWInt(stream, &state->drugCount, "drugCount");
  actor::SerialiseMember(stream, &state->standTransition, "standTransition", kNodeButtonTransition, 1, support::supportPinataActorStateButtonTransition_Serialise);
  actor::SerialiseMember(stream, &state->standQuickTransition, "standQuickTransition", kNodeButtonTransition, 1, support::supportPinataActorStateButtonTransition_Serialise);
  return 1;
}
DETIP_NATIVE(sub_82420848, entityStatePinataGiveDrugsInst_Serialise);

}  // namespace detip::native::entity
