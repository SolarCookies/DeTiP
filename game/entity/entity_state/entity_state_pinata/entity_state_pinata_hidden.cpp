// entity_state_pinata_hidden, native: the hidden state: the pinata is out of sight (not drawn, hit or found by paths)
// until a button or a seek brings it out.

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_hidden.h"

#include "core/native_alloc.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_perch_support.h"

namespace detip::native::entity {

using namespace statehelp;

namespace {

using State = entityStatePinataHiddenInst_s;

// supportPinataActorStateTransition_e (retail numbers) and the workspace buttons that lead to them.
constexpr uint32_t kTransitionFly = 32;
constexpr uint32_t kTransitionFlyOther = 33;
constexpr uint32_t kTransitionUnavailable = 43;
constexpr uint32_t kTransitionButtonA = 63;
constexpr uint32_t kTransitionButtonB = 64;
constexpr uint32_t kTransitionOther = 96;
constexpr uint32_t kTransitionSeek = 117;
constexpr uint32_t kButtonFly = 4096;
constexpr uint32_t kButtonA = 32774;
constexpr uint32_t kButtonB = 12289;
constexpr uint32_t kButtonsOther = 0x5001;

// The abilities hiding suspends (supportPinataMsg_Send_AbilityModify ids, a word each of the juice's abilities).
constexpr uint32_t kAbility9 = 9;
constexpr uint32_t kAbility122 = 122;

// The bit of the body's flag bytes that hides it from hits (byte 6, bit 2: actorBodyFlagId 50) and the target group's
// disable bit.
constexpr uint32_t kHitFlagByte = 6;
constexpr uint8_t kHitFlagHidden = 0x4;
constexpr uint8_t kTargetDisableHidden = 0x2;

// The body states the transitions lead to (retail ids).
constexpr uint32_t kStateIdFly = 51;
constexpr uint32_t kStateIdFlyOther = 52;
constexpr uint32_t kStateIdOther = 104;
constexpr uint32_t kStateIdSeekSwim = 110;
constexpr uint32_t kStateIdSeek = 123;

// The state's function table (0x83EDD500) and whether it is filled (the byte at 0x83EDD5B0).
actor::ClassFuncTable<actor::actorStateFunc_s>& HiddenFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

// The class slots in the obj and state table types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return entityStatePinataHidden_meInstConstruct(StateOf<State>(inst), reinterpret_cast<const entityStatePinataHiddenParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  entityStatePinataHidden_meInstDestruct(StateOf<State>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return entityStatePinataHidden_meInstMessage(StateOf<State>(inst), msg);
}

void PreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  entityStatePinataHidden_meInstPreAnim(StateOf<State>(state), pad);
}

}  // namespace

// entityStatePinataHidden_meGetSize(sizeInfo): the sizes of the state and of its parameters (168 and 264 bytes on the
// guest).
void entityStatePinataHidden_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(State);
  sizeInfo->parameters = sizeof(entityStatePinataHiddenParams_s);
}
DETIP_NATIVE(sub_82421700, entityStatePinataHidden_meGetSize);

// entityStatePinataHiddenClassFuncGet(): the state's function table, filled on the first call:
// actorStateClassFuncInit's, with its own slots. (The guest's first call returns what the base init leaves in r3; the
// table is returned here.)
obj::objFunc_s* entityStatePinataHiddenClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = HiddenFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataHidden_meGetSize;
    funcs->obj.constructor = Construct;
    funcs->obj.destructor = Destruct;
    funcs->obj.message = Message;
    funcs->preAnim = PreAnim;
  });
}
DETIP_NATIVE(sub_82421718, entityStatePinataHiddenClassFuncGet);

// entityStatePinataHidden_meInstConstruct(state, params, fromStream): a new hidden state goes Into, marks the body
// hidden, takes its buttons and hide transition from the parameters, fixes the body's sticks and stops its own looking
// about, takes the actor out of path finding, hits and targeting, and suspends abilities 9 and 122 when it has them.
// Either way the actor is taken out of the draw lists, its hit and deflect masks cleared, and it stops deflecting.
// Always succeeds.
int32_t entityStatePinataHidden_meInstConstruct(State* state, const entityStatePinataHiddenParams_s* params, int32_t fromStream) {
  actor::actorBodyInst_s* body = state->state.body;
  avatar::avatarInst_s* actor = body->actor;
  if (fromStream == 0) {
    const uint32_t* abilities = JuiceOf(actor)->abilities;
    state->mode = kHiddenModeInit;
    entityStatePinataHidden_meSetMode(state, body, kHiddenModeInto);
    BodyFlag(EntityPinataBodyOf(body), kFlagHidden) = 1;
    state->buttons = params->buttons;
    state->hideTransition = params->hideTransition;
    NetSyncConstructState(EntityPinataBodyOf(body));
    SetBothStickTranslationModes(body, 1);
    AddLookAtDisables(body, 1);
    pinataobj::pinataobjAffectAStar(actor, 0);
    scene::scenePathObjectClearExtraCostZone(actor->_pathObject.pathObject);
    DisableHitResolver(body);
    SetTargetGroupDisableBits(EntityPinataBodyOf(body), kTargetDisableHidden, true);
    const uint32_t ability9 = abilities[kAbility9];
    state->suspendedAbility9 = ability9;
    if (ability9 != 0) {
      support::supportPinataMsg_Send_AbilityModify(actor, kAbility9, 0);
    }
    const uint32_t ability122 = abilities[kAbility122];
    state->suspendedAbility122 = ability122;
    if (ability122 != 0) {
      support::supportPinataMsg_Send_AbilityModify(actor, kAbility122, 0);
    }
  }
  avatar::avatarDrawRemoveFromLists(actor, 0);
  actor->_hit.hitMask = 0;
  actor->_deflect.surfaceMask = 0;
  if (body->_hit.deflection.mode == 1) {
    actor::actorBodyHitSetDeflectMode(body, 0);
    entityBodyPinataDeflectSetPriorityFromLogicalSize(EntityPinataBodyOf(body));
  }
  return 1;
}
DETIP_NATIVE(sub_824217A0, entityStatePinataHidden_meInstConstruct);

// entityStatePinataHidden_meInstDestruct(state): the body visible to hits again, no longer marked hidden, looking about
// and targetable again; an actor still in a scene is put back into path finding and drawing, its hits made again, its
// hit resolver enabled and its deflecting back; the suspended abilities are given back.
void entityStatePinataHidden_meInstDestruct(State* state) {
  actor::actorBodyInst_s* body = state->state.body;
  uint8_t* hits = actor::BodyFlags(body);
  avatar::avatarInst_s* actor = body->actor;
  hits[kHitFlagByte] = static_cast<uint8_t>(hits[kHitFlagByte] & ~kHitFlagHidden);
  BodyFlag(EntityPinataBodyOf(body), kFlagHidden) = 0;
  AddLookAtDisables(body, 0xFF);
  SetTargetGroupDisableBits(EntityPinataBodyOf(body), kTargetDisableHidden, false);
  if (actor->scene != nullptr) {
    pinataobj::pinataobjAffectAStar(actor, 1);
    scene::scenePathObjectSetExtraCostZone(actor->_pathObject.pathObject);
    avatar::avatarDrawAddToLists(actor, actor->scene);
    actor->_hit.hitMask = 0;
    avatar::avatarHit_meInitialiseHits(actor);
    actor::actorBodyHitEnableHitResolver(actor::ActorOf(actor)->body);
    actor::actorBodyInst_s* actorBody = actor::ActorOf(actor)->body;
    if (actorBody->_hit.deflection.mode != 1) {
      actor::actorBodyHitSetDeflectMode(actorBody, 1);
      entityBodyPinataDeflectSetPriorityFromLogicalSize(EntityPinataBodyOf(actorBody));
    }
  }
  if (state->suspendedAbility9 != 0) {
    support::supportPinataMsg_Send_AbilityModify(actor, kAbility9, 1);
  }
  if (state->suspendedAbility122 != 0) {
    support::supportPinataMsg_Send_AbilityModify(actor, kAbility122, 1);
  }
}
DETIP_NATIVE(sub_82421928, entityStatePinataHidden_meInstDestruct);

// entityStatePinataHidden_meInstPreAnim(state, pad): the clock advanced and the buttons checked; the into anim, once it
// ends, hides the pinata, and OutOf goes on to Done.
void entityStatePinataHidden_meInstPreAnim(State* state, pad::padInfo_s* pad) {
  actor::actorBodyInst_s* body = state->state.body;
  AdvanceClock(&state->state);
  meEntityStatePinataHiddenUpdateState(state, pad);
  const int32_t mode = state->mode;
  avatar::avatarInst_s* actor = body->actor;
  if (mode == static_cast<int32_t>(kHiddenModeInto)) {
    if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
      entityStatePinataHidden_meSetMode(state, body, kHiddenModeHidden);
    }
  } else if (mode == static_cast<int32_t>(kHiddenModeOutOf)) {
    entityStatePinataHidden_meSetMode(state, body, kHiddenModeDone);
  }
}
DETIP_NATIVE(sub_82421A60, entityStatePinataHidden_meInstPreAnim);

// entityStatePinataHidden_meInstMessage(state, msg): a hidden pinata (in its house) cannot be selected (ability 80
// refused), so the pet shop's pick in the garden names it but offers no Select and takes no A; the state transition
// message is answered with the buttons of the transition asked about (the code the linker split off at 82421CE8, part
// of this function): 43 is not taken; the stand transitions take the stand button, the seek its button, 32 the fly
// button, the path transitions ask the shared path code with the stand button, 96 offers 0x5001; any other is the
// host's, with the stand button. (The guest leaves the state in r3 or the path code's answer; no caller reads it.)
uint32_t entityStatePinataHidden_meInstMessage(State* state, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgAbilityQuery) {
    entityMsgAbilityQuery_s* query = reinterpret_cast<entityMsgAbilityQuery_s*>(msg);
    if (query->ability == kAbilitySelect) {
      query->answer = 0;
      query->answered = 1;
    }
    return 0;
  }
  if (id != kMsgStateTransition) {
    return 0;
  }
  entityMsgStateTransition_s* transition = AsTransitionMsg(msg);
  const uint32_t standButton = state->buttons.stand.buttonState;
  switch (transition->transition) {
    case kTransitionUnavailable:
      transition->value = 0;
      transition->transition = kTransitionNotTaken;
      return 0;
    case kTransitionStand:
    case kTransitionStandQuick:
      transition->value = static_cast<int32_t>(standButton);
      return 0;
    case kTransitionSeek:
      transition->value = static_cast<int32_t>(state->buttons.seek.buttonState);
      return 0;
    case kTransitionFly:
      transition->value = static_cast<int32_t>(kButtonFly);
      return 0;
    case kTransitionButtonA:
    case kTransitionButtonB:
      return support::supportPinataActorStatePathProcessGetButtonsMsg(&state->state, &transition->msg, standButton);
    case kTransitionOther:
      transition->value = static_cast<int32_t>(kButtonsOther);
      return 0;
    default:
      transition->transition = kTransitionHostOnly;
      transition->value = static_cast<int32_t>(standButton);
      return 0;
  }
}
DETIP_NATIVE(sub_82421AF0, entityStatePinataHidden_meInstMessage);

// entityStatePinataHidden_meSetMode(state, body, mode): the state's mode and its entry: Into goes on to Hidden, Hidden
// stands still, OutOf asks for the exit transition and goes on to Done, Done picks the next state from it. (The
// original's tail calls to itself are the loop.)
void entityStatePinataHidden_meSetMode(State* state, actor::actorBodyInst_s* body, uint32_t mode) {
  if (static_cast<uint32_t>(state->mode) == mode) {
    return;
  }
  for (;;) {
    state->mode = static_cast<int32_t>(mode);
    switch (mode) {
      case kHiddenModeInto:
        mode = kHiddenModeHidden;
        break;
      case kHiddenModeHidden:
        actor::actorBodyAnimSetAnim(body, "stand1");
        return;
      case kHiddenModeOutOf:
        pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
        mode = kHiddenModeDone;
        break;
      case kHiddenModeDone:
        state->state.wantedStateId = entityStatePinataHidden_meGetStateFromTransition(state, state->exitStateTransition);
        return;
      default:
        return;
    }
    if (static_cast<uint32_t>(state->mode) == mode) {
      return;
    }
  }
}
DETIP_NATIVE(sub_82421B28, entityStatePinataHidden_meSetMode);

// meEntityStatePinataHiddenUpdateState(state, pad): before leaving, the buttons bring the pinata out: stand, the seek
// button once the stick goes as far as the seek's tolerance, flying off for a pinata that may fly, and the two path
// buttons.
void meEntityStatePinataHiddenUpdateState(State* state, pad::padInfo_s* pad) {
  if (state->mode >= static_cast<int32_t>(kHiddenModeOutOf)) {
    return;
  }
  supportPinataActorStateWorkspace_s workspace;
  actor::actorBodyInst_s* body = state->state.body;
  support::supportPinataActorStateGetWorkspace(body, pad, &workspace);
  uint32_t exit;
  if (support::supportPinataActorStateCheckForStand(&state->state, &workspace, &state->buttons.stand) != 0) {
    exit = kTransitionStand;
  } else {
    const uint32_t button = workspace.buttons;
    bool seek = false;
    if (button == state->buttons.seek.buttonState) {
      const float reach = state->buttons.seek.stickTolerance;
      seek = !(workspace.mainStickSqr < reach * reach);
    }
    if (seek) {
      exit = kTransitionSeek;
    } else if ((JuiceOf(state->state.body->actor)->runtime.hasFlagsTo & kJuiceFlagCanFly) != 0 && button == kButtonFly) {
      exit = kTransitionFly;
    } else if (button == kButtonA) {
      exit = kTransitionButtonA;
    } else if (button == kButtonB) {
      exit = kTransitionButtonB;
    } else {
      return;
    }
  }
  state->exitStateTransition = exit;
  entityStatePinataHidden_meSetMode(state, body, kHiddenModeOutOf);
}
DETIP_NATIVE(sub_82421BF0, meEntityStatePinataHiddenUpdateState);

// entityStatePinataHidden_meGetStateFromTransition(state, transition): the body state a transition out of hiding leads
// to (retail ids): 51 and 52 for 32 and 33, the path's own state for 63 and 64 (the stand without one), 104 for 96,
// the stand (the swimming stand under water) for 98 and 99, 110 under water or else 123 for the seek; none for any
// other.
uint32_t entityStatePinataHidden_meGetStateFromTransition(State* state, uint32_t transition) {
  actor::actorBodyInst_s* body = state->state.body;
  switch (transition) {
    case kTransitionFly:
      return kStateIdFly;
    case kTransitionFlyOther:
      return kStateIdFlyOther;
    case kTransitionButtonA:
    case kTransitionButtonB: {
      const uint32_t id = support::supportPinataActorStatePathGetStateId(body, transition);
      return id != 0 ? id : kStateIdStand;
    }
    case kTransitionOther:
      return kStateIdOther;
    case kTransitionStand:
    case kTransitionStandQuick:
      return body->_hit.water.isUnderWater != 0 ? kStateIdSwimStand : kStateIdStand;
    case kTransitionSeek:
      return body->_hit.water.isUnderWater != 0 ? kStateIdSeekSwim : kStateIdSeek;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_82421EC8, entityStatePinataHidden_meGetStateFromTransition);

// entityStatePinataHiddenInst_Serialise(stream, state): a hidden state instance (168 bytes on the guest), under its
// saved names: movementType (the hide transition), mode, exitStateTransition, standTransition, walkTransition (the
// seek), canBeSold and canBeAddedToCrate (the suspended abilities).
int32_t entityStatePinataHiddenInst_Serialise(serialise::serialiseStream_s* stream, State* state) {
  using namespace serialise;
  actor::SetSize<State>(stream);
  RWIntLeaveSuccess(stream, &state->hideTransition, "movementType");
  RWInt(stream, &state->mode, "mode");
  RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  actor::SerialiseMember(stream, &state->buttons.stand, "standTransition", kNodeStand, 1, support::supportPinataActorStateStand_Serialise);
  actor::SerialiseMember(stream, &state->buttons.seek, "walkTransition", kNodeWalk, 1, support::supportPinataActorStateWalk_Serialise);
  RWBool(stream, &state->suspendedAbility9, "canBeSold");
  RWBool(stream, &state->suspendedAbility122, "canBeAddedToCrate");
  return 1;
}
DETIP_NATIVE(sub_82422108, entityStatePinataHiddenInst_Serialise);

}  // namespace detip::native::entity
