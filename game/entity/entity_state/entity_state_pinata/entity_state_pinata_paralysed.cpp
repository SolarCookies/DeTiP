// entity_state_pinata_paralysed, native: the paralysed state: the pinata's anims freeze under a paralysing effect for a
// while.

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_paralysed.h"

#include <algorithm>
#include <bit>

#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_givedrugs.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_perch_support.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace statehelp;

namespace {

using State = entityStatePinataParalysedInst_s;

// The class shares the give drugs state's size getter, so the two layouts have to match.
static_assert(sizeof(State) == sizeof(entityStatePinataGiveDrugsInst_s) && sizeof(entityStatePinataParalysedParams_s) == sizeof(entityStatePinataGiveDrugsParams_s));

constexpr uint32_t kNoEffect = 0xFFFFFFFFu;

// supportPinataActorStateTransition_e and the workspace button that ends the paralysis.
constexpr uint32_t kTransitionButton = 62;
constexpr uint32_t kButtonLeave = 12552;
constexpr uint32_t kStateIdAfterButton = 146;

// The transitions the transition message answers (the linker split the answers off meInstMessage, 82424350).
constexpr uint32_t kTransitionOther = 96;
constexpr uint32_t kButtonsOther = 0x5001;
constexpr uint32_t kButtonsStand = 0x8000;

constexpr float kEffectScale = std::bit_cast<float>(0x3DCCCCCDu);  // 0.1: of the body's size
constexpr uint32_t kRunTimeHasScale = 64;

// The actor's first anim controller paused once more (paused true) or once less, the mixer marked changed.
void PauseAnims(anim::animMixer_s* mixer, bool paused) {
  anim::animCtrl_s* controller = mixer->streamUnits[0].anCtrl;
  if (controller != nullptr) {
    controller->paused = static_cast<uint8_t>(controller->paused + (paused ? 1 : 0xFF));
  }
  mixer->dirty = 1;
  mixer->blendThresholdIsDirty = 1;
}

// Whether the actor's anims are paused by the state: a mixer whose first controller has a pause count.
bool AnimsPaused(const anim::animMixer_s* mixer) {
  if (mixer == nullptr) {
    return false;
  }
  const anim::animCtrl_s* controller = mixer->streamUnits[0].anCtrl;
  return controller != nullptr && controller->paused != 0;
}

// The state's function table (0x83EDD448) and whether it is filled (the byte at 0x83EDD4F8).
actor::ClassFuncTable<actor::actorStateFunc_s>& ParalysedFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

// The class slots in the obj and state table types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return entityStatePinataParalysed_meInstConstruct(StateOf<State>(inst), reinterpret_cast<const entityStatePinataParalysedParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  entityStatePinataParalysed_meInstDestruct(StateOf<State>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return entityStatePinataParalysed_meInstMessage(StateOf<State>(inst), msg);
}

void PreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  entityStatePinataParalysed_meInstPreAnim(StateOf<State>(state), pad);
}

}  // namespace

// entityStatePinataParalysedClassFuncGet(): the state's function table, filled on the first call:
// actorStateClassFuncInit's, with its own slots and the give drugs state's size getter. (The guest's first call
// returns what the base init leaves in r3; the table is returned here.)
obj::objFunc_s* entityStatePinataParalysedClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = ParalysedFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataGiveDrugs_meGetSize;
    funcs->obj.constructor = Construct;
    funcs->obj.destructor = Destruct;
    funcs->obj.message = Message;
    funcs->preAnim = PreAnim;
  });
}
DETIP_NATIVE(sub_82423CF8, entityStatePinataParalysedClassFuncGet);

// entityStatePinataParalysed_meInstConstruct(state, params, fromStream): a new paralysed state copies its own
// parameters, has no effect yet, fixes the body's sticks, stops its own looking about and goes Into. Always succeeds.
int32_t entityStatePinataParalysed_meInstConstruct(State* state, const entityStatePinataParalysedParams_s* params, int32_t fromStream) {
  if (fromStream != 0) {
    return 1;
  }
  actor::actorBodyInst_s* body = state->state.body;
  if (&state->ownParams != &params->ownParams) {
    state->ownParams = params->ownParams;
  }
  state->effect = kNoEffect;
  SetBothStickTranslationModes(body, 1);
  AddLookAtDisables(body, 1);
  state->mode = kParalysedModeInit;
  entityStatePinataParalysed_meSetMode(state, body, kParalysedModeInto);
  return 1;
}
DETIP_NATIVE(sub_82423D80, entityStatePinataParalysed_meInstConstruct);

// entityStatePinataParalysed_meInstDestruct(state): the body no longer paralysed, the effect's emitter let go and its
// own looking about allowed again.
void entityStatePinataParalysed_meInstDestruct(State* state) {
  actor::actorBodyInst_s* body = state->state.body;
  avatar::avatarInst_s* actor = body->actor;
  BodyFlag(EntityPinataBodyOf(body), kFlagParalysed) = 0;
  const uint32_t effect = state->effect;
  if (static_cast<int32_t>(effect) != -1) {
    avatar::avatarEmitterReleaseFromRef(actor, effect);
    state->effect = kNoEffect;
  }
  AddLookAtDisables(body, 0xFF);
}
DETIP_NATIVE(sub_82423E70, entityStatePinataParalysed_meInstDestruct);

// entityStatePinataParalysed_meInstPreAnim(state, pad): the clock advanced and the effect updated; while freezing or
// thawing is not under way, the leave button or the own parameters' stand location ends it.
void entityStatePinataParalysed_meInstPreAnim(State* state, [[maybe_unused]] pad::padInfo_s* pad) {
  AdvanceClock(&state->state);
  entityStatePinataParalysed_meUpdateParalysedEffect(state);
  const uint32_t mode = state->mode;
  actor::actorBodyInst_s* body = state->state.body;
  if (mode == kParalysedModeThaw || mode == kParalysedModeFreeze) {
    return;
  }
  supportPinataActorStateWorkspace_s workspace;
  support::supportPinataActorStateGetWorkspace(body, pad, &workspace);
  uint32_t exit;
  if (workspace.buttons == kButtonLeave) {
    exit = kTransitionButton;
  } else if (static_cast<int32_t>(workspace.controlled) == state->ownParams.swimTransition.location) {
    exit = kTransitionStand;
  } else {
    return;
  }
  state->exitStateTransition = exit;
  entityStatePinataParalysed_meSetMode(state, body, kParalysedModeOutOf);
}
DETIP_NATIVE(sub_82423F00, entityStatePinataParalysed_meInstPreAnim);

// entityStatePinataParalysed_meInstMessage(state, msg): the state transition message answered with the buttons of the
// transition asked about (the code the linker split off at 82424350, part of this function): 62 is not taken and
// offers none, 96 offers 0x5001, the stand transitions 0x8000, any other none. (The guest leaves the state in r3; no
// caller reads it.)
uint32_t entityStatePinataParalysed_meInstMessage([[maybe_unused]] State* state, obj::objMsg_s* msg) {
  if (msg->id != kMsgStateTransition) {
    return 0;
  }
  entityMsgStateTransition_s* transition = AsTransitionMsg(msg);
  switch (transition->transition) {
    case kTransitionButton:
      transition->transition = kTransitionNotTaken;
      transition->value = 0;
      break;
    case kTransitionOther:
      transition->value = static_cast<int32_t>(kButtonsOther);
      break;
    case kTransitionStand:
    case kTransitionStandQuick:
      transition->value = static_cast<int32_t>(kButtonsStand);
      break;
    default:
      transition->value = 0;
      break;
  }
  return 0;
}
DETIP_NATIVE(sub_82423FA0, entityStatePinataParalysed_meInstMessage);

// entityStatePinataParalysed_meSetMode(state, body, mode): the state's mode and its entry: Into marks the body
// paralysed; Freeze starts the timer from the own parameters and pauses the actor's anims; Thaw and OutOf resume them
// when the state paused them, OutOf also asking for the exit transition and picking the next state (146 for the leave
// button, the stand for the stand transitions, none for any other on the owning box and the stand on a remote copy).
void entityStatePinataParalysed_meSetMode(State* state, actor::actorBodyInst_s* body, uint32_t mode) {
  avatar::avatarInst_s* actor = body->actor;
  state->mode = mode;
  switch (mode) {
    case kParalysedModeInto:
      BodyFlag(EntityPinataBodyOf(body), kFlagParalysed) = 1;
      return;
    case kParalysedModeFreeze: {
      state->timer = static_cast<float>(state->ownParams.duration);
      anim::animMixer_s* mixer = actor->_anim.mixer;
      if (mixer != nullptr) {
        PauseAnims(mixer, true);
      }
      return;
    }
    case kParalysedModeThaw: {
      anim::animMixer_s* mixer = actor->_anim.mixer;
      if (AnimsPaused(mixer)) {
        PauseAnims(mixer, false);
      }
      return;
    }
    case kParalysedModeOutOf: {
      anim::animMixer_s* mixer = actor->_anim.mixer;
      if (AnimsPaused(mixer)) {
        PauseAnims(mixer, false);
      }
      pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
      const int32_t exit = static_cast<int32_t>(state->exitStateTransition);
      actor::actorBodyInst_s* stateBody = state->state.body;
      state->state.wantedStateId = exit == static_cast<int32_t>(kTransitionButton) ? kStateIdAfterButton : StateAfterExit(stateBody, exit);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82423FB8, entityStatePinataParalysed_meSetMode);

// entityStatePinataParalysed_meUpdateParalysedEffect(state): Into goes on to Freeze and Freeze to Frozen; Frozen runs
// its timer down (avatarTimerCountDown, inlined; a timer of 0 bits stays), leaving for stand when it runs out, and
// otherwise starts the paralysing emitter when there is none, scaled to a tenth of the body's size; Thaw goes on to
// OutOf.
void entityStatePinataParalysed_meUpdateParalysedEffect(State* state) {
  actor::actorBodyInst_s* body = state->state.body;
  avatar::avatarInst_s* actor = body->actor;
  switch (state->mode) {
    case kParalysedModeInto:
      entityStatePinataParalysed_meSetMode(state, body, kParalysedModeFreeze);
      return;
    case kParalysedModeFreeze:
      entityStatePinataParalysed_meSetMode(state, body, kParalysedModeFrozen);
      return;
    case kParalysedModeFrozen: {
      if (std::bit_cast<uint32_t>(state->timer) != 0) {
        const float left = state->timer - TimeStep(actor);
        const float timer = std::max(left, 0.0f);
        state->timer = timer;
        if (timer == 0.0f) {
          state->exitStateTransition = kTransitionStand;
          entityStatePinataParalysed_meSetMode(state, body, kParalysedModeThaw);
          return;
        }
      }
      if (static_cast<int32_t>(state->effect) != -1) {
        return;
      }
      uint8_t aid[asset::kAidSize];
      char aidString[asset::kMaxAidString];
      game::gameAssetRefGetAidString("paralysedEffect", aidString);
      avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
      runTime->flags = 0;
      const actor::actorBodyInst_s* actorBody = actor::ActorOf(actor)->body;
      const float size = actorBody->actor->scale.z * actorBody->radius;
      runTime->scale = size * kEffectScale;
      runTime->flags = kRunTimeHasScale;
      asset::statsCommonGetStatsAidFromTag(aidString, aid);
      state->effect = avatar::avatarEmitterInsertFromAidLocator(actor, aid, 0, 1, runTime, 1.0f);
      return;
    }
    case kParalysedModeThaw:
      entityStatePinataParalysed_meSetMode(state, body, kParalysedModeOutOf);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824241E0, entityStatePinataParalysed_meUpdateParalysedEffect);

// entityStatePinataParalysedInst_Serialise(stream, state): a paralysed state instance (152 bytes on the guest): mode,
// exitStateTransition, timer, params; a read stream drops the effect's reference (-1), any other keeps it.
int32_t entityStatePinataParalysedInst_Serialise(serialise::serialiseStream_s* stream, State* state) {
  using namespace serialise;
  constexpr uint32_t kNodeOwnParams = 0xFFFFA02Du;  // entityStatePinataParalysedOwnParams_s (-24531)
  actor::SetSize<State>(stream);
  RWIntLeaveSuccess(stream, &state->mode, "mode");
  RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  RWFloat(stream, &state->timer, "timer");
  state->effect = stream->streamType == kStreamRead ? kNoEffect : state->effect;
  actor::SerialiseMember(stream, &state->ownParams, "params", kNodeOwnParams, 1, entityStatePinataParalysedOwnParams_Serialise);
  return 1;
}
DETIP_NATIVE(sub_82424440, entityStatePinataParalysedInst_Serialise);

// entityStatePinataParalysedOwnParams_Serialise(stream, ownParams): the own parameters (8 bytes): duration (saved as
// a float node of the word's bits), swimTransition.
int32_t entityStatePinataParalysedOwnParams_Serialise(serialise::serialiseStream_s* stream, entityStatePinataParalysedOwnParams_s* ownParams) {
  using namespace serialise;
  actor::SetSize<entityStatePinataParalysedOwnParams_s>(stream);
  RWFloat(stream, reinterpret_cast<float*>(&ownParams->duration), "duration");
  actor::SerialiseMember(stream, &ownParams->swimTransition, "swimTransition", kNodeLocation, 1, support::supportPinataActorStateLocation_Serialise);
  return 1;
}
DETIP_NATIVE(sub_824245F0, entityStatePinataParalysedOwnParams_Serialise);

}  // namespace detip::native::entity
