// entity_state_pinata_anim2stand, native: the anim to stand state: an into, loop and out of anim (a weighted pick among
// several, synced to the other boxes), ended by its loop count or time, the pad's transitions or a squash, then a
// stand.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"
#include "game/pinataactor/pinataactor_body.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

// The anim labels: the state's label, the anim's number and a suffix (avatarAnimTableGetLabel).
constexpr const char* kSuffixInto = "into";
constexpr const char* kSuffixNone = "";
constexpr const char* kSuffixOutOf = "outof";
constexpr const char* kSuffixOutOfQuick = "outofquick";
constexpr const char* kFormatLoop = "%sloop";
constexpr const char* kFormatMateMiniGame = "mateminigame%s";
constexpr const char* kLabelCheer = "cheer";
constexpr const char* kLabelDisappoint = "disappoint";
constexpr uint32_t kStaticBufferSize = 2048;
constexpr uint32_t kQuickLabelLimit = 20;  // a label this long leaves no room for "outofquick"
constexpr uint32_t kLabelBufferSize = 96;   // the label buffer in the original's frame (+80 of 176 bytes)

constexpr uint32_t kPlayModeClamp = 1;                                     // ANIM_PLAYMODE_CLAMP
constexpr float kAnimCycleEnd = std::bit_cast<float>(0x3F7FBE77u);         // 0.999 (0x821618F8)

// The crab plays the mate mini game's cheer and disappoint anims while it runs (supportPinataTag_e and the juice
// owner of the mini game).
constexpr int32_t kTagCrab = 25;
constexpr int32_t kJuiceOwnerMateMiniGame = 14;

// The pinata body flag bytes the state reads (pinataactorBodyInst_s flags, from +0x410).
constexpr uint32_t kFlagOnPath = 0x05;            // set while the anim plays on a path node
constexpr uint32_t kFlagIgnoreButtons = 0x16;     // the path's buttons message gets none
constexpr uint32_t kFlagOptionalGravity = 0x34;
// The actor body flag the squash tests (bit 0 of its flag bytes' ninth: squashed from above).
constexpr uint32_t kSquashedByte = 8;
constexpr uint8_t kSquashedBit = 0x1;

// supportPinataActorStateTransition_e values, the pad buttons that trigger them and the state ids they lead to.
constexpr uint32_t kTransitionFirst = 45;   // the transition the jump table starts at
constexpr uint32_t kTransitionStart = 5;    // the transition table of meGetStateFromTransition starts here
constexpr uint32_t kTransitionStand = 125;
constexpr uint32_t kExitButtonA = 63;
constexpr uint32_t kExitButtonX = 64;
constexpr uint32_t kExitButtonB = 66;
constexpr uint32_t kExitButtonY = 67;
constexpr uint32_t kExitSquashed = 96;
constexpr uint32_t kExitStand = 98;
constexpr uint32_t kExitStandQuick = 99;
constexpr uint32_t kButtonA = 32774;
constexpr uint32_t kButtonX = 12289;
constexpr uint32_t kButtonB = 16390;
constexpr uint32_t kButtonY = 49154;
constexpr uint32_t kButtonSquash = 20481;
constexpr uint32_t kButtonsNone = 4096;      // what the path's buttons message gets while the body ignores buttons
constexpr int32_t kButtonsFirstTransition = 20748;  // the answer to the first transition of the table
constexpr uint32_t kStateIdNone = 0;
constexpr uint32_t kStateIdSquash = 104;
constexpr uint32_t kStateIdStand = 106;
constexpr uint32_t kStateIdCarried = 48;
constexpr uint32_t kStateIdKnockBack = 22;
constexpr uint32_t kStateIdOnPath = 80;

// The serialise node type of a button transition.
constexpr uint32_t kNodeButtonTransition = 41014;

// The state's table (0x83EDDA08) and whether entityStatePinataAnim2StandClassFuncInit has filled it (the byte at
// 0x83EDDAB8).
actor::ClassFuncTable<actor::actorStateFunc_s>& Anim2StandFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

// A float timer's bits are tested for 0, as the original loads them as a word: -0 still runs.
bool TimerRuns(float timer) {
  return std::bit_cast<uint32_t>(timer) != 0;
}

uint32_t StringLength(const char* text) {
  uint32_t length = 0;
  while (text[length] != 0) {
    ++length;
  }
  return length;
}

// The state's looping sound started; support hands back the request as a signed handle, which the state keeps in its
// playing word.
uint32_t StartLoopingSound(avatar::avatarInst_s* actor, const char* name) {
  int32_t request = 0;
  support::supportPinataActorStateSfxStartLoopingSound(actor, name, &request);
  return static_cast<uint32_t>(request);
}

}  // namespace

// entityStatePinataAnim2StandClassFuncGet(): the pinata anim to stand state's function table, filled by
// entityStatePinataAnim2StandClassFuncInit on the first call.
obj::objFunc_s* entityStatePinataAnim2StandClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = Anim2StandFuncs();
  return actor::ClassFuncGet(table, [&table] { entityStatePinataAnim2StandClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_82416488, entityStatePinataAnim2StandClassFuncGet);

// entityStatePinataAnim2Stand_meSetMode(state, mode): a change of mode. Leaving the loop stops a timed loop's clamp and
// the looping sound. An out of quick the button still holds back starts over. Then the mode's anim: the into anim
// (running at once without one), the loop anim (going out at once without one) with its loop count, looping sound and
// deflection, the out of anims after telling the net sync the wanted transition (done without one), and at the end
// the state to go to.
void entityStatePinataAnim2Stand_meSetMode(entityStatePinataAnim2StandInst_s* state, int32_t mode) {
  char label[kLabelBufferSize];
  entityBodyPinataInst_s* body = StateBody(&state->state);
  actor::actorBodyInst_s* actorBody = ActorBodyOf(body);
  const int32_t previous = state->mode;
  avatar::avatarInst_s* actor = actorBody->actor;
  if (previous == mode) {
    return;
  }
  if (previous == kAnim2StandModeRunning) {
    if (state->useLoopTime != 0) {
      avatar::avatarAnimSetStreamPlayMode(actor, 0, 0);
    }
    StopLoopingSound(actor, &state->playingSfx);
  }
  if (mode == kAnim2StandModeOutOfQuick && state->waitForButton == 1 && state->mustEndNow == 0) {
    mode = kAnim2StandModeInit;
  }
  state->mode = mode;
  const char* animLabel = state->animLabel;
  switch (mode) {
    case kAnim2StandModeInto: {
      const char* into = avatar::avatarAnimTableGetLabel(animLabel, state->animationNumber, kSuffixInto, label);
      if (actor::actorBodyAnimSetAnimSafe(actorBody, into) == 0) {
        entityStatePinataAnim2Stand_meSetMode(state, kAnim2StandModeRunning);
      }
      break;
    }
    case kAnim2StandModeRunning: {
      avatar::avatarAnimTableGetLabel(animLabel, state->animationNumber, kSuffixNone, label);
      if (actor::actorBodyAnimSetAnimSafe(actorBody, label) == 0) {
        state->exitStateTransition = kExitStandQuick;
        entityStatePinataAnim2Stand_meSetMode(state, kAnim2StandModeOutOf);
      }
      if (state->numberOfLoops == 1) {
        avatar::avatarAnimSetStreamPlayMode(actor, 0, kPlayModeClamp);
      }
      char* buffer = gl::glStringGetStaticBuffer();
      libcmt::sprintf_s(buffer, kStaticBufferSize, kFormatLoop, label);
      state->playingSfx = StartLoopingSound(actor, buffer);
      if (state->noDeflection != 0) {
        actor->_deflect.surfaceMask = 0;
      }
      break;
    }
    case kAnim2StandModeOutOf:
      if (state->waitForButton == 0 || state->mustEndNow != 0) {
        pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(&body->pinataBody, state->exitStateTransition);
      }
      avatar::avatarAnimTableGetLabel(animLabel, state->animationNumber, kSuffixOutOf, label);
      if (actor::actorBodyAnimSetAnimSafe(actorBody, label) != 0) {
        break;
      }
      if (state->waitForButton == 1 && state->mustEndNow == 0) {
        entityStatePinataAnim2Stand_meSetMode(state, kAnim2StandModeInit);
      } else {
        entityStatePinataAnim2Stand_meSetMode(state, kAnim2StandModeDone);
      }
      break;
    case kAnim2StandModeOutOfQuick:
      pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(&body->pinataBody, state->exitStateTransition);
      if (StringLength(animLabel) < kQuickLabelLimit) {
        avatar::avatarAnimTableGetLabel(animLabel, state->animationNumber, kSuffixOutOfQuick, label);
        if (actor::actorBodyAnimSetAnimSafe(actorBody, label) != 0) {
          break;
        }
      }
      entityStatePinataAnim2Stand_meSetMode(state, kAnim2StandModeDone);
      break;
    case kAnim2StandModeDone:
      pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(&body->pinataBody, state->exitStateTransition);
      state->state.wantedStateId = entityStatePinataAnim2Stand_meGetStateFromTransition(state, body, state->exitStateTransition);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_824164E8, entityStatePinataAnim2Stand_meSetMode);

// entityStatePinataAnim2StandClassFuncInit(funcs): the pinata anim to stand state's table: actorStateClassFuncInit's,
// with its own slots.
void entityStatePinataAnim2StandClassFuncInit(actor::actorStateFunc_s* funcs) {
  actor::actorStateClassFuncInit(funcs);
  funcs->obj.getSize = entityStatePinataAnim2Stand_meGetSize;
  funcs->obj.constructor = entityStatePinataAnim2Stand_meInstConstruct;
  funcs->obj.destructor = entityStatePinataAnim2Stand_meInstDestruct;
  funcs->obj.message = entityStatePinataAnim2Stand_meInstMessage;
  funcs->preAnim = entityStatePinataAnim2StandInstPreAnim;
}
DETIP_NATIVE(sub_824167C0, entityStatePinataAnim2StandClassFuncInit);

// entityStatePinataAnim2Stand_meInstConstruct(inst, params, fromStream): a new state takes its anim label, loop,
// deflection, move, squash, button and end settings and its transitions from the parameters, one loop of an unweighted
// anim (the crab's cheer and disappoint become its mate mini game anims during the game), clears the body's net sync
// state and starts; a body with optional gravity loses it. Always succeeds.
int32_t entityStatePinataAnim2Stand_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  if (fromStream != 0) {
    return 1;
  }
  entityStatePinataAnim2StandInst_s* state = Anim2StandOf(inst);
  const auto* own = reinterpret_cast<const entityStatePinataAnim2StandParams_s*>(params);
  entityBodyPinataInst_s* body = StateBody(&state->state);
  char* animLabel = state->animLabel;
  avatar::avatarInst_s* actor = BodyActor(body);
  libcmt::strncpy_s(animLabel, kAnim2StandLabelSize, own->animLabel, kAnim2StandLabelSize - 1);
  state->loopTime = own->loopTime;
  state->useLoopTime = own->useLoopTime;
  state->noDeflection = own->noDeflection;
  state->canMove = own->canMove;
  state->canBeSquashed = own->canBeSquashed;
  state->waitForButton = own->waitForButton;
  state->waitForEnd = own->waitForEnd;
  state->transitionId = support::supportPinataActorStateGetTransitionFromDb(reinterpret_cast<const char*>(own->transitionDb.data));
  state->standTransition = own->standTransition;
  state->standQuickTransition = own->standQuickTransition;
  state->squashTransition = own->squashTransition;
  state->numberOfLoops = 1;
  state->isWeightedAnim = 0;
  state->mustEndNow = 0;
  // supportPinataAnimalShouldPlayMateminigameAnimsForCrabBodge, inlined: the actor's +0xA94 is set during the mini game.
  if (actor->_pinata.tag == kTagCrab && actor::ActorOf(actor)->playerControlledSometimes != 0) {
    const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
    if (juice != nullptr && juice->owner == kJuiceOwnerMateMiniGame) {
      if (gl::glStringCompare(animLabel, kLabelCheer) == 0 || gl::glStringCompare(animLabel, kLabelDisappoint) == 0) {
        libcmt::_snprintf_s(animLabel, kAnim2StandLabelSize, kAnim2StandLabelSize - 1, kFormatMateMiniGame, own->animLabel);
      }
    }
  }
  body->pinataBody._netsync.isStateTransitionSet = 0;
  entityStatePinataAnim2Stand_meSetMode(state, kAnim2StandModeInit);
  if (BodyFlag(body, kFlagOptionalGravity) != 0) {
    support::supportPinataActorMoveSetOptionalGravity(ActorBodyOf(body), 0);
  }
  return 1;
}
DETIP_NATIVE(sub_82416828, entityStatePinataAnim2Stand_meInstConstruct);

// entityStatePinataAnim2Stand_meInstDestruct(inst): the looping sound stopped (supportPinataActorStateSfxStopLoopingSound,
// inlined) and the body's on path flag cleared.
void entityStatePinataAnim2Stand_meInstDestruct(obj::objInst_s* inst) {
  entityStatePinataAnim2StandInst_s* state = Anim2StandOf(inst);
  StopLoopingSound(StateActor(&state->state), &state->playingSfx);
  BodyFlag(StateBody(&state->state), kFlagOnPath) = 0;
}
DETIP_NATIVE(sub_82416988, entityStatePinataAnim2Stand_meInstDestruct);

// entityStatePinataAnim2StandInstPreAnim(state, pad): the state's clock advanced (_actorStateInstPreAnim, inlined), the
// body's wanted rotation zeroed but for its yaw, then the anim and the state updated.
void entityStatePinataAnim2StandInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  PreAnimStep(Anim2StandOf(state), pad);
}
DETIP_NATIVE(sub_824169D0, entityStatePinataAnim2StandInstPreAnim);

// entityStatePinataAnim2Stand_meUpdateAnimation(state, body): the modes that move on. Init picks the weighted anim (the
// owning box sends its pick with its loop count; another box plays the pick it was sent, one loop of the first anim
// when it has none), marks an anim on a path node, and loops for ever when it waits for a button or a time; into and
// waiting run to the anim's end; the loop ends after its time (with the anim at its end) or its loops; the out of
// anims end in done, or start over for a button not yet pressed.
void entityStatePinataAnim2Stand_meUpdateAnimation(entityStatePinataAnim2StandInst_s* state, entityBodyPinataInst_s* body) {
  avatar::avatarInst_s* actor = BodyActor(body);
  switch (state->mode) {
    case kAnim2StandModeInit: {
      support::supportPinataActorStateAnim_s* stateAnim = &body->pinataBody.stateAnim;
      state->isWeightedAnim = support::supportPinataActorStateAnimGetNextWeightedAnim(ActorBodyOf(body), state->animLabel, stateAnim, &state->animationNumber);
      const ds::dsList2_s& paths = body->pathList;
      uint8_t* top = paths.top;
      if (top != paths.base.get()) {
        const auto* path = reinterpret_cast<const entityBodyPinataPath_s*>(top - paths.blockSize);
        if (path != nullptr && path->pathAvatar != nullptr && path->perchIdx != -1 && path->isOccupied != 0) {
          BodyFlag(body, kFlagOnPath) = 1;
        }
      }
      if (state->isWeightedAnim == 1) {
        if (pinataactor::IsLocal(actor)) {
          const int32_t loops = *support::supportPinataActorStateAnimGetNumLoops(stateAnim);
          state->useLoopTime = 0;
          state->numberOfLoops = loops;
          entityStatePinataAnim2StandNetSyncSendAnim(state);
          entityStatePinataAnim2Stand_meSetMode(state, kAnim2StandModeInto);
          return;
        }
        state->animationNumber = *support::supportPinataActorStateAnimGetLiveAnimationNumber(stateAnim);
        const int32_t loops = *support::supportPinataActorStateAnimGetLiveNumLoops(stateAnim);
        state->numberOfLoops = loops;
        state->useLoopTime = 0;
        if (loops == 0) {
          state->numberOfLoops = 1;
          state->animationNumber = 1;
        }
      } else if (state->waitForButton != 0 || state->useLoopTime != 0) {
        state->numberOfLoops = 0;
      }
      entityStatePinataAnim2Stand_meSetMode(state, kAnim2StandModeInto);
      return;
    }
    case kAnim2StandModeInto:
      if (entityStatePinataAnim2Stand_meAnimIsAtEnd(actor) != 0) {
        entityStatePinataAnim2Stand_meSetMode(state, kAnim2StandModeRunning);
      }
      return;
    case kAnim2StandModeRunning:
      if (state->waitForButton != 0 && state->isWeightedAnim == 0 && state->numberOfLoops != 1) {
        return;
      }
      if (state->useLoopTime == 1) {
        if (TimerRuns(state->loopTime)) {
          const float remaining = state->loopTime - actor->_timer.secs;
          state->loopTime = std::max(remaining, 0.0f);
        }
        if (state->loopTime > 0.0f) {
          return;
        }
        if (entityStatePinataAnim2Stand_meAnimIsAtEnd(actor) == 0) {
          return;
        }
      } else if (avatar::avatarAnimGetStreamPlayMode(actor) == kPlayModeClamp) {
        if (avatar::avatarAnimIsStreamAtEnd(actor, 0) == 0) {
          return;
        }
      } else {
        if (avatar::avatarAnimGetStreamNumberOfLoops(actor) < state->numberOfLoops) {
          return;
        }
        if (avatar::avatarAnimHasStreamJustPassedCycle(actor, 0, kAnimCycleEnd) == 0) {
          return;
        }
      }
      state->exitStateTransition = kExitStandQuick;
      entityStatePinataAnim2Stand_meSetMode(state, kAnim2StandModeOutOf);
      return;
    case kAnim2StandModeWaitForEnd:
      if (entityStatePinataAnim2Stand_meAnimIsAtEnd(actor) != 0) {
        entityStatePinataAnim2Stand_meSetMode(state, kAnim2StandModeOutOf);
      }
      return;
    case kAnim2StandModeOutOf:
    case kAnim2StandModeOutOfQuick:
      if (entityStatePinataAnim2Stand_meAnimIsAtEnd(actor) != 0) {
        const bool startOver = state->waitForButton == 1 && state->mustEndNow == 0;
        entityStatePinataAnim2Stand_meSetMode(state, startOver ? kAnim2StandModeInit : kAnim2StandModeDone);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82416A28, entityStatePinataAnim2Stand_meUpdateAnimation);

// entityStatePinataAnim2Stand_meUpdateState(state, pad): until the state is ending, the pad's buttons end it: the stand
// quick button at once, a squash from above (or its button) when the state can be squashed, the X and Y buttons at
// once; a remote pinata's loop ends when the state its owner asked for (the actor's net sync update, +0xA64) is not
// its body's state; then the stand, A and B buttons end it the normal way (straight out from the into anim, else
// waiting for the end or going out), unless an out of anim is waiting for its button.
void entityStatePinataAnim2Stand_meUpdateState(entityStatePinataAnim2StandInst_s* state, pad::padInfo_s* pad) {
  const int32_t mode = state->mode;
  if (mode >= kAnim2StandModeOutOfQuick && mode <= kAnim2StandModeDone) {
    return;
  }
  actor::actorBodyInst_s* body = state->state.body;
  supportPinataActorStateWorkspace_s workspace;
  avatar::avatarInst_s* actor = body->actor;
  support::supportPinataActorStateGetWorkspace(body, pad, &workspace);
  const uint32_t buttons = workspace.buttons;
  uint32_t exit;
  if (buttons == state->standQuickTransition.buttonState) {
    exit = kExitStandQuick;
  } else if (state->canBeSquashed != 0 && static_cast<int32_t>(workspace.controlled) != 1 && ((actor::BodyFlags(body)[kSquashedByte] & kSquashedBit) != 0 || buttons == kButtonSquash)) {
    exit = kExitSquashed;
  } else if (buttons == kButtonX) {
    exit = kExitButtonX;
  } else if (buttons == kButtonY) {
    exit = kExitButtonY;
  } else {
    if (mode == kAnim2StandModeRunning) {
      if (!pinataactor::IsLocal(actor) && static_cast<int32_t>(actor::ActorOf(actor)->_netsync.updateValue) != static_cast<int32_t>(actor::ActorOf(actor)->body->_state.id)) {
        state->exitStateTransition = kExitStandQuick;
        state->mustEndNow = 1;
        entityStatePinataAnim2Stand_meSetMode(state, kAnim2StandModeOutOf);
        return;
      }
    } else if (mode == kAnim2StandModeWaitForEnd) {
      return;
    } else if (mode == kAnim2StandModeOutOf) {
      if (state->waitForButton != 1 || state->mustEndNow != 0) {
        return;
      }
    }
    if (buttons == state->standTransition.buttonState) {
      exit = kExitStand;
    } else if (buttons == kButtonA) {
      exit = kExitButtonA;
    } else if (buttons == kButtonB) {
      exit = kExitButtonB;
    } else {
      return;
    }
    state->exitStateTransition = exit;
    state->mustEndNow = 1;
    if (mode == kAnim2StandModeOutOf) {
      return;
    }
    int32_t next = kAnim2StandModeWaitForEnd;
    if (mode != kAnim2StandModeInto && state->waitForEnd == 0) {
      next = kAnim2StandModeOutOf;
    }
    entityStatePinataAnim2Stand_meSetMode(state, next);
    return;
  }
  state->exitStateTransition = exit;
  state->mustEndNow = 1;
  entityStatePinataAnim2Stand_meSetMode(state, kAnim2StandModeOutOfQuick);
}
DETIP_NATIVE(sub_82416D58, entityStatePinataAnim2Stand_meUpdateState);

// entityStatePinataAnim2Stand_meProcessTransitionMsg(state, msg): what the state answers a transition message with
// (its transition and the answer): the stand transition for its own transition; for the others its stand transition,
// the stand quick or squash transition, the B button while the body is on a path, or the path's buttons (with no
// buttons while the body ignores them). Returns the path's answer; the original leaves the state in r3 otherwise,
// which is 0 here.
uint32_t entityStatePinataAnim2Stand_meProcessTransitionMsg(entityStatePinataAnim2StandInst_s* state, entityMsgStateTransition_s* msg) {
  entityBodyPinataInst_s* body = StateBody(&state->state);
  const uint32_t buttons = BodyFlag(body, kFlagIgnoreButtons) != 0 ? kButtonsNone : state->standTransition.buttonState;
  const uint32_t transition = msg->transition;
  if (state->transitionId == transition) {
    msg->transition = kTransitionStand;
    msg->value = 0;
    return 0;
  }
  switch (transition - kTransitionFirst) {
    case 0:
      msg->value = kButtonsFirstTransition;
      return 0;
    case 18:
    case 19:
    case 21:
    case 22:
      return support::supportPinataActorStatePathProcessGetButtonsMsg(&state->state, &msg->msg, buttons);
    case 30:
    case 54:
      msg->value = static_cast<int32_t>(state->standQuickTransition.buttonState);
      return 0;
    case 51:
      if (state->canBeSquashed != 0) {
        msg->value = static_cast<int32_t>(state->squashTransition.buttonState);
        return 0;
      }
      break;
    case 53:
      if (BodyFlag(body, kFlagOnPath) != 0) {
        msg->value = static_cast<int32_t>(kButtonB);
        return 0;
      }
      break;
    default:
      break;
  }
  msg->value = static_cast<int32_t>(state->standTransition.buttonState);
  return 0;
}
DETIP_NATIVE(sub_82416F68, entityStatePinataAnim2Stand_meProcessTransitionMsg);

// entityStatePinataAnim2Stand_meGetStateFromTransition(state, body, transition): the state a transition leads to: the
// knock back, the path's state for the path transitions (or the stand), the squash or stand state for a squash, the
// path's state, the carried or the stand state for the stand transitions (the carried state while the body is under
// water, its +0x21C), and none for the rest on the owning box (a remote pinata stands). On a path node the path's state
// is the on path state.
uint32_t entityStatePinataAnim2Stand_meGetStateFromTransition(entityStatePinataAnim2StandInst_s* state, entityBodyPinataInst_s* body, uint32_t transition) {
  actor::actorBodyInst_s* actorBody = ActorBodyOf(body);
  const uint32_t pathState = BodyFlag(body, kFlagOnPath) != 0 ? kStateIdOnPath : support::supportPinataActorStatePathGetStateId(actorBody, transition);
  switch (transition - kTransitionStart) {
    case 0:
      return kStateIdKnockBack;
    case 58:
    case 59:
    case 61:
    case 62:
      return pathState != 0 ? pathState : kStateIdStand;
    case 91:
      return state->canBeSquashed != 0 ? kStateIdSquash : kStateIdStand;
    case 93:
    case 94:
      if (pathState != 0) {
        return pathState;
      }
      return actorBody->_hit.water.isUnderWater != 0 ? kStateIdCarried : kStateIdStand;
    default:
      return pinataactor::IsLocal(actorBody->actor) ? kStateIdNone : kStateIdStand;
  }
}
DETIP_NATIVE(sub_82417100, entityStatePinataAnim2Stand_meGetStateFromTransition);

// entityStatePinataAnim2Stand_meAnimIsAtEnd(avatar): whether the avatar's first anim stream is done: always without a
// mixer or controller, else at its end when it clamps, past 0.999 of its cycle otherwise.
uint32_t entityStatePinataAnim2Stand_meAnimIsAtEnd(avatar::avatarInst_s* avatar) {
  const anim::animMixer_s* mixer = avatar->_anim.mixer;
  if (mixer == nullptr || mixer->streamUnits[0].anCtrl == nullptr) {
    return 1;
  }
  if (avatar::avatarAnimGetStreamPlayMode(avatar) == kPlayModeClamp) {
    return avatar::avatarAnimIsStreamAtEnd(avatar, 0) != 0 ? 1u : 0u;
  }
  return avatar::avatarAnimHasStreamJustPassedCycle(avatar, 0, kAnimCycleEnd) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82417368, entityStatePinataAnim2Stand_meAnimIsAtEnd);

// entityStatePinataAnim2StandInst_Serialise(stream, state): an anim to stand state instance (232 bytes on the guest):
// mode, loopTime, useLoopTime, noDeflection, canMove, canBeSquashed, animLabel, playingSfx, waitForButton, waitForEnd,
// transitionId, exitStateTransition, standTransition, standQuickTransition, squashTransition, animationNumber,
// numberOfLoops, isWeightedAnim, mustEndNow.
int32_t entityStatePinataAnim2StandInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataAnim2StandInst_s* state) {
  using namespace serialise;
  actor::SetSize<entityStatePinataAnim2StandInst_s>(stream);
  RWIntLeaveSuccess(stream, &state->mode, "mode");
  RWFloat(stream, &state->loopTime, "loopTime");
  RWBool(stream, &state->useLoopTime, "useLoopTime");
  RWBool(stream, &state->noDeflection, "noDeflection");
  RWBool(stream, &state->canMove, "canMove");
  RWBool(stream, &state->canBeSquashed, "canBeSquashed");
  RWString(stream, state->animLabel, kAnim2StandLabelSize, "animLabel");
  RWBool(stream, &state->playingSfx, "playingSfx");
  RWBool(stream, &state->waitForButton, "waitForButton");
  RWBool(stream, &state->waitForEnd, "waitForEnd");
  RWInt(stream, &state->transitionId, "transitionId");
  RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  actor::SerialiseMember(stream, &state->standTransition, "standTransition", kNodeButtonTransition, 1, support::supportPinataActorStateButtonTransition_Serialise);
  actor::SerialiseMember(stream, &state->standQuickTransition, "standQuickTransition", kNodeButtonTransition, 1, support::supportPinataActorStateButtonTransition_Serialise);
  actor::SerialiseMember(stream, &state->squashTransition, "squashTransition", kNodeButtonTransition, 1, support::supportPinataActorStateButtonTransition_Serialise);
  RWInt(stream, &state->animationNumber, "animationNumber");
  RWInt(stream, &state->numberOfLoops, "numberOfLoops");
  RWBool(stream, &state->isWeightedAnim, "isWeightedAnim");
  RWBool(stream, &state->mustEndNow, "mustEndNow");
  return 1;
}
DETIP_NATIVE(sub_82417408, entityStatePinataAnim2StandInst_Serialise);

}  // namespace detip::native::entity
