// entity_state_pinata_help, native: the help state: an into anim, a few loops of the middle anims and an out anim,
// with the stand buttons to leave.

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_help.h"

#include <bit>

#include "core/native_alloc.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_perch_support.h"
#include "game/obj/obj.h"

namespace detip::native::entity {

using namespace statehelp;

namespace {

using State = entityStatePinataHelpInst_s;

constexpr float kAnimCycleEnd = std::bit_cast<float>(0x3F7FBE77u);  // 0.999

// avatarAnimGetStreamPlayMode's answers: the anim clamps at its end, or loops.
constexpr uint32_t kPlayModeLoop = 0;
constexpr uint32_t kPlayModeClamp = 1;

// The buttons the transition message offers (the linker split the answers off meInstMessage, 82421218).
constexpr uint32_t kButtonsTurn = 0x4000;
constexpr uint32_t kButtonsHelpOther = 0x8302;
constexpr uint32_t kButtonsBounce = 0x1009;

// The state's function table (0x83EDD5B8) and whether it is filled (the byte at 0x83EDD668).
actor::ClassFuncTable<actor::actorStateFunc_s>& HelpFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

// The class slots in the obj and state table types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return entityStatePinataHelp_meInstConstruct(StateOf<State>(inst), reinterpret_cast<const entityStatePinataHelpParams_s*>(params), fromStream);
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return entityStatePinataHelp_meInstMessage(StateOf<State>(inst), msg);
}

void PreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  entityStatePinataHelp_meInstPreAnim(StateOf<State>(state), pad);
}

}  // namespace

// entityStatePinataHelp_meGetSize(sizeInfo): the sizes of the state and of its parameters (472 and 536 bytes on the
// guest).
void entityStatePinataHelp_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(State);
  sizeInfo->parameters = sizeof(entityStatePinataHelpParams_s);
}
DETIP_NATIVE(sub_82420C20, entityStatePinataHelp_meGetSize);

// entityStatePinataHelpClassFuncGet(): the state's function table, filled on the first call: actorStateClassFuncInit's,
// with its own slots. (The guest's first call returns what the base init leaves in r3; the table is returned here.)
obj::objFunc_s* entityStatePinataHelpClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = HelpFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataHelp_meGetSize;
    funcs->obj.constructor = Construct;
    funcs->obj.destructor = obj::objNullDestructor;
    funcs->obj.message = Message;
    funcs->preAnim = PreAnim;
  });
}
DETIP_NATIVE(sub_82420C38, entityStatePinataHelpClassFuncGet);

// entityStatePinataHelp_meSetMode(state, mode): the state's mode and its entry: each anim plays (into, the three middle
// ones, out), and an anim that cannot play moves on to the next mode; the out anim missing asks for stand, OutOf asks
// for the exit transition, and Done picks the next state as the give drugs state does. (The original's tail calls to
// itself are the loop.)
void entityStatePinataHelp_meSetMode(State* state, uint32_t mode) {
  actor::actorBodyInst_s* body = state->state.body;
  if (state->mode == mode) {
    return;
  }
  for (;;) {
    state->mode = mode;
    switch (mode) {
      case kHelpModeInto:
        if (actor::actorBodyAnimSetAnimSafe(body, state->intoAnimLabel) != 0) {
          return;
        }
        mode = kHelpModeMiddleA;
        break;
      case kHelpModeIntoDone:
        mode = kHelpModeMiddleA;
        break;
      case kHelpModeMiddleA:
        if (actor::actorBodyAnimSetAnimSafe(body, state->middleAnimations.middleAnim1Label) != 0) {
          return;
        }
        mode = kHelpModeMiddleB;
        break;
      case kHelpModeMiddleB:
        if (actor::actorBodyAnimSetAnimSafe(body, state->middleAnimations.middleAnim2Label) != 0) {
          return;
        }
        mode = kHelpModeMiddleC;
        break;
      case kHelpModeMiddleC:
        actor::actorBodyAnimSetAnimSafe(body, state->middleAnimations.middleAnim3Label);
        return;
      case kHelpModeOut:
        if (actor::actorBodyAnimSetAnimSafe(body, state->outofAnimLabel) != 0) {
          return;
        }
        mode = kHelpModeOutOf;
        state->exitStateTransition = kTransitionStand;
        break;
      case kHelpModeOutOf:
        pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
        mode = kHelpModeDone;
        break;
      case kHelpModeDone:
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
DETIP_NATIVE(sub_82420CC0, entityStatePinataHelp_meSetMode);

// entityStatePinataHelp_meInstConstruct(state, params, fromStream): the state's anims and stand buttons from the
// parameters, and the middle anims' loops from the actor when it answers, the parameters' count otherwise; a new state
// clears the body's net sync state and starts its into anim. (The actor's rotation is read and dropped.) Always
// succeeds.
int32_t entityStatePinataHelp_meInstConstruct(State* state, const entityStatePinataHelpParams_s* params, int32_t fromStream) {
  actor::actorBodyInst_s* body = state->state.body;
  avatar::avatarInst_s* actor = body->actor;
  ml::mlRot_s rotation;
  avatar::avatarRotGetPYR(actor, &rotation);
  state->standTransition = params->standTransition;
  state->standQuickTransition = params->standQuickTransition;
  CopyLabel(state->intoAnimLabel, kHelpLabelSize, params->intoAnimLabel);
  entityMsgGetHelpLoops_s msg;
  obj::objMsgInit(&msg.msg, kMsgGetHelpLoops);
  msg.answered = 0;
  actor::SendMsg(actor, &msg.msg);
  if (msg.answered != 0) {
    state->middleAnimations.repeat = static_cast<float>(msg.loops);
  } else {
    state->middleAnimations.repeat = params->middleAnimations.repeat;
  }
  CopyLabel(state->middleAnimations.middleAnim1Label, kHelpLabelSize, params->middleAnimations.middleAnim1Label);
  CopyLabel(state->middleAnimations.middleAnim2Label, kHelpLabelSize, params->middleAnimations.middleAnim2Label);
  CopyLabel(state->middleAnimations.middleAnim3Label, kHelpLabelSize, params->middleAnimations.middleAnim3Label);
  CopyLabel(state->outofAnimLabel, kHelpLabelSize, params->outofAnimLabel);
  if (fromStream == 0) {
    NetSyncConstructState(EntityPinataBodyOf(body));
    state->mode = 0;
    entityStatePinataHelp_meSetMode(state, kHelpModeInto);
  }
  return 1;
}
DETIP_NATIVE(sub_82420E38, entityStatePinataHelp_meInstConstruct);

// entityStatePinataHelp_meInstPreAnim(state, pad): the clock and the animation advanced; until an exit is chosen, the
// stand button chooses stand and the quick stand button chooses quick stand, leaving at once.
void entityStatePinataHelp_meInstPreAnim(State* state, pad::padInfo_s* pad) {
  AdvanceClock(&state->state);
  entityStatePinataHelp_meUpdateAnimation(state);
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
    entityStatePinataHelp_meSetMode(state, kHelpModeOutOf);
  }
}
DETIP_NATIVE(sub_82420F60, entityStatePinataHelp_meInstPreAnim);

// entityStatePinataHelp_meInstMessage(state, msg): the state transition message answered with the buttons of the
// transition asked about (the code the linker split off at 82421218, part of this function): 34, 37, 38, 54, 65, 85,
// 94, 104, 114, 120, 121 and 122 are not taken; stand and quick stand take the state's buttons; 113 the turn buttons,
// 117 0x8302, 5 0x1009; any other is the host's, with the stand button. (The guest leaves the state in r3; no caller
// reads it.)
uint32_t entityStatePinataHelp_meInstMessage(State* state, obj::objMsg_s* msg) {
  if (msg->id != kMsgStateTransition) {
    return 0;
  }
  entityMsgStateTransition_s* transition = AsTransitionMsg(msg);
  switch (transition->transition) {
    case 34:
    case 37:
    case 38:
    case 54:
    case 65:
    case 85:
    case 94:
    case 104:
    case 114:
    case 120:
    case 121:
    case 122:
      transition->value = 0;
      transition->transition = kTransitionNotTaken;
      break;
    case kTransitionStand:
      transition->value = static_cast<int32_t>(state->standTransition.buttonState);
      break;
    case kTransitionStandQuick:
      transition->value = static_cast<int32_t>(state->standQuickTransition.buttonState);
      break;
    case 113:
      transition->value = static_cast<int32_t>(kButtonsTurn);
      break;
    case 117:
      transition->value = static_cast<int32_t>(kButtonsHelpOther);
      break;
    case 5:
      transition->value = static_cast<int32_t>(kButtonsBounce);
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
DETIP_NATIVE(sub_82421008, entityStatePinataHelp_meInstMessage);

// entityStatePinataHelp_meUpdateAnimation(state): the into anim, once its stream ends, leads to the middle anims; each
// middle anim moves on once its stream ends (a one shot) or passes the end of a cycle (a loop), the last one counting a
// loop down and starting again while loops are left; the out anim, once it ends, leaves for stand.
void entityStatePinataHelp_meUpdateAnimation(State* state) {
  avatar::avatarInst_s* actor = state->state.body->actor;
  const uint32_t mode = state->mode;
  switch (mode) {
    case kHelpModeInto:
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
        entityStatePinataHelp_meSetMode(state, kHelpModeMiddleA);
      }
      return;
    case kHelpModeMiddleA:
    case kHelpModeMiddleB:
    case kHelpModeMiddleC: {
      const uint32_t playMode = avatar::avatarAnimGetStreamPlayMode(actor);
      if (playMode == kPlayModeClamp) {
        if (avatar::avatarAnimIsStreamAtEnd(actor, 0) == 0) {
          return;
        }
      } else if (playMode == kPlayModeLoop) {
        if (avatar::avatarAnimHasStreamJustPassedCycle(actor, 0, kAnimCycleEnd) == 0) {
          return;
        }
      }
      if (mode != kHelpModeMiddleC) {
        entityStatePinataHelp_meSetMode(state, mode + 1);
        return;
      }
      const float loops = state->middleAnimations.repeat - 1.0f;
      state->middleAnimations.repeat = loops;
      entityStatePinataHelp_meSetMode(state, loops > 0.0f ? kHelpModeMiddleA : kHelpModeOut);
      return;
    }
    case kHelpModeOut:
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
        state->exitStateTransition = kTransitionStand;
        entityStatePinataHelp_meSetMode(state, kHelpModeOutOf);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82421020, entityStatePinataHelp_meUpdateAnimation);

// entityStatePinataHelpParamsMiddleAnimations_Serialise(stream, paramsMiddleAnimations): the middle anims (196 bytes):
// repeat, middleAnim1Label, middleAnim2Label, middleAnim3Label.
int32_t entityStatePinataHelpParamsMiddleAnimations_Serialise(serialise::serialiseStream_s* stream, entityStatePinataHelpParamsMiddleAnimations_s* paramsMiddleAnimations) {
  using namespace serialise;
  actor::SetSize<entityStatePinataHelpParamsMiddleAnimations_s>(stream);
  RWFloat(stream, &paramsMiddleAnimations->repeat, "repeat");
  RWString(stream, paramsMiddleAnimations->middleAnim1Label, kHelpLabelSize, "middleAnim1Label");
  RWString(stream, paramsMiddleAnimations->middleAnim2Label, kHelpLabelSize, "middleAnim2Label");
  RWString(stream, paramsMiddleAnimations->middleAnim3Label, kHelpLabelSize, "middleAnim3Label");
  return 1;
}
DETIP_NATIVE(sub_82421480, entityStatePinataHelpParamsMiddleAnimations_Serialise);

// entityStatePinataHelpInst_Serialise(stream, state): a help state instance (472 bytes on the guest):
// exitStateTransition, mode, intoAnimLabel, middleAnimations, outofAnimLabel.
int32_t entityStatePinataHelpInst_Serialise(serialise::serialiseStream_s* stream, State* state) {
  using namespace serialise;
  constexpr uint32_t kNodeMiddleAnimations = 0xFFFFA02Au;  // entityStatePinataHelpParamsMiddleAnimations_s (-24534)
  actor::SetSize<State>(stream);
  RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  RWIntLeaveSuccess(stream, &state->mode, "mode");
  RWString(stream, state->intoAnimLabel, kHelpLabelSize, "intoAnimLabel");
  actor::SerialiseMember(stream, &state->middleAnimations, "middleAnimations", kNodeMiddleAnimations, 1, entityStatePinataHelpParamsMiddleAnimations_Serialise);
  RWString(stream, state->outofAnimLabel, kHelpLabelSize, "outofAnimLabel");
  return 1;
}
DETIP_NATIVE(sub_82421588, entityStatePinataHelpInst_Serialise);

}  // namespace detip::native::entity
