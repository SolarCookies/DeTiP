// entity_avatar_pinata_sweet_toy, native: the toy's functions stage 1 keeps in entity_avatar_pinata_sweet.cpp: its
// list, placing and user, its pods' and props' states and saves, its parts applied, and the train's construct, mode,
// anim, ticks, track follow and messages. (Its net syncs are in entity_avatar_pinata_sweet_toy_netsync.cpp.)

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/anim/anim_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_toy.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_toy_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trap/entity_avatar_pinata_trap.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trap/entity_avatar_pinata_trap_pending.h"
#include "game/entity/entity_body_types.h"
#include "game/actor/actor_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_netcorrect.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/live/live_session/live_session_send.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/tags/sweet_tags.h"
#include "game/tags/tags.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_b3.h"

namespace detip::native::entity {

using avatar::avatarInst_s;
using ml::mlVec;
namespace fpu = ml::fpu;

namespace {

constexpr float kMovedTolerance = std::bit_cast<float>(0x3C23D70Au);  // 0x820E62A4: 0.01
constexpr float kToyTimerStart = std::bit_cast<float>(0x41C80000u);   // 0x8212D030: 25

// The pod's states: idle, going active, active, leaving.
constexpr uint32_t kPodIdle = 0;
constexpr uint32_t kPodActiveInto = 1;
constexpr uint32_t kPodActive = 2;
constexpr uint32_t kPodActiveOutOf = 3;

constexpr int32_t kTagPodWithLight = 2238;  // its draw flags carry bit 2 while it is active
constexpr uint32_t kDrawFlagPodLight = 2;
constexpr uint32_t kAbilityUseA = 171;
constexpr uint32_t kAbilityUseB = 172;

constexpr const char* kAnimIdle = "idle";                // 0x8212E9A8
constexpr const char* kAnimActiveInto = "activeinto";    // 0x8212E9B0
constexpr const char* kAnimActive = "active";            // 0x8210B864
constexpr const char* kAnimActiveOutOf = "activeoutof";  // 0x8212E9BC
constexpr const char* kPropAnims[] = {"turnon", "on", "turnoff", "off"};  // 0x8212E1DC, 0x82116628, 0x8212E1E4, 0x8212E9D8
constexpr const char* kAnimDefault = "default";          // 0x82115BCC
constexpr const char* kAnimMove = "move";                // 0x82116024
constexpr const char* kAnimTurnLeft = "turnleft";        // 0x8212E964
constexpr const char* kAnimTurnRight = "turnright";      // 0x8212E970
constexpr const char* kAnimTurntableSpin = "turntablespin";  // 0x8212E97C
constexpr const char* kNameFormat = "%s";                // 0x8212E204
constexpr uint32_t kAnimNameSize = 255;                  // what sprintf_s is told the anim name buffer holds
constexpr uint32_t kAnimNameBuffer = 304;                // the bytes the original's frame gives it
constexpr uint32_t kToyAidTextSize = 128;                   // the aid text a hash is found as

constexpr uint32_t kMsgAnimEvent = 11;
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgBegin = 163;
constexpr uint32_t kMsgStopSound = 181;
constexpr uint32_t kMsgSetSpeed = 182;
constexpr uint32_t kMsgPlaced = 279;
constexpr uint32_t kMsgRemovedA = 316;
constexpr uint32_t kMsgRemovedB = 317;
constexpr uint32_t kMsgDropped = 336;
constexpr uint32_t kMsgToyBlocked = 513;
constexpr uint32_t kMsgQueryRide = 546;
constexpr uint32_t kMsgPodValue = 593;
constexpr uint16_t kAnimEventPodValue = 98;

constexpr int32_t kCalloutTrainBlocked = 143;
constexpr int32_t kTagTrainNoTimer = 2226;
constexpr int32_t kTagTrainStation = 2235;
constexpr int32_t kTagPavingFirst = 1428;
constexpr int32_t kTagPavingLast = 1432;
constexpr int32_t kSweetModeLying = 3;
constexpr uint32_t kSfxChannelEngine = 4;
constexpr uint8_t kNetFlagParts = 8;     // the parts flag byte's value after parts were taken
constexpr uint32_t kDirtyTrainMove = 1;  // the dirty flag a blocked train that moves on sets
constexpr int32_t kStateRiding = 80;     // the owner's actor state id of a pinata riding the train
constexpr uint32_t kFlagRideRefused = 67;  // the owner's pinata body flag that keeps the train waiting
constexpr uint8_t kGroupBlocking = 2;    // the target group's disable bit a running train sets
constexpr uint32_t kTargetTypeRoom = 0x82;  // the target types that ask for room

// The angles the train follows the track by: the turn from its yaw to the paving's, in (-pi, pi] (a turn count off
// it), and its size.
constexpr double kTwoPiDouble = std::bit_cast<double>(0x401921FB60000000ull);  // 0x821612B0
constexpr float kMinusPiSixth = std::bit_cast<float>(0xBF060A92u);             // 0x8216148C
constexpr float kPiSixth = std::bit_cast<float>(0x3F060A92u);                  // 0x821613CC
constexpr float kPiThird = std::bit_cast<float>(0x3F860A92u);                  // 0x82161488
constexpr float kTwoPiThirds = std::bit_cast<float>(0x40060A92u);              // 0x82161484
constexpr float kFivePiSixths = std::bit_cast<float>(0x40278D36u);             // 0x82161480
constexpr float kSevenPiSixths = std::bit_cast<float>(0x406A9280u);            // 0x8216147C
constexpr float kMinusTwoPiThirds = std::bit_cast<float>(0xC0060A92u);         // 0x82161D28
constexpr float kMinusPiThird = std::bit_cast<float>(0xBF860A92u);             // 0x8216172C

// The track pavings: a straight (1428 and 1431), a curve the train turns at (1429), a junction it may take either way
// (1430) and a turntable (1432).
constexpr int32_t kPavingStraight = 1428;
constexpr int32_t kPavingCurve = 1429;
constexpr int32_t kPavingJunction = 1430;
constexpr int32_t kPavingStraightB = 1431;
constexpr int32_t kPavingTurntable = 1432;
constexpr uint32_t kTrainNeighbourBlocked = 4;  // the mode a train next to another takes, and the toy mode that marks it
constexpr int32_t kToyModeOnTrack = 2;

// The train states (trackmode): stopped, moving, turning right and left, on a turntable, parked.
constexpr int32_t kTrackStopped = 0;
constexpr int32_t kTrackMoving = 1;
constexpr int32_t kTrackTurnRight = 2;
constexpr int32_t kTrackTurnLeft = 3;
constexpr int32_t kTrackTurntable = 4;
constexpr int32_t kTrackParked = 5;

// A message of an avatar at +4 (160, 316, 317) and one of a word answered at +4 (546, 593).
struct AvatarMsg {
  obj::objMsg_s head;
  Ptr<avatarInst_s> avatar;
};

struct WordMsg {
  obj::objMsg_s head;
  uint32_t value;
};

entityAvatarPinataToyTrain_s& Train(avatarInst_s* toy) {
  return ToyOf(toy)->data.train;
}

// The toy's stats record. The original reads guest address 0 on when there are none.
const stats::statsAvatarToy_s* StatsExtra(const avatarInst_s* toy) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(toy)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarToy_s>(unit->common.get()) : nullptr;
}

// The pinata body of an actor (its actor part's body).
entityBodyPinataInst_s* PinataBody(avatarInst_s* avatar) {
  auto* actor = reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(avatar) + PartOffset<actor::actorInst_s>(avatar_support::AvatarSizes().instance));
  return EntityPinataBodyOf(actor->body);
}

// The pod's two use abilities switched together.
void SetUseAbilities(avatarInst_s* pod, uint32_t on) {
  support::supportPinataMsg_Send_AbilityModify(pod, kAbilityUseA, on);
  support::supportPinataMsg_Send_AbilityModify(pod, kAbilityUseB, on);
}

// A host's toy mode change told to the session, and the net correction of the change.
void TellModeChange(avatarInst_s* toy, uint32_t mode, int32_t correction) {
  if (!live::IsHosting()) {
    return;
  }
  entityAvatarPinataToyNetSyncSendMode(toy, mode);
  scenecontrol::entitySceneControlPinataNetCorrectAddObject(toy, correction, 0u);
}

// animMixerPause or animMixerUnpause on the avatar's mixer, inlined: the pause count of its first controller moved by
// `delta`, the mixer marked changed.
void MixerPauseStep(anim::animMixer_s* mixer, uint8_t delta) {
  anim::animCtrl_s* ctrl = mixer->streamUnits[0].anCtrl;
  if (ctrl != nullptr) {
    ctrl->paused = static_cast<uint8_t>(ctrl->paused + delta);
  }
  mixer->dirty = 1u;
  mixer->blendThresholdIsDirty = 1u;
}

// Whether the avatar's mixer has a first controller with its pause count raised.
bool MixerPaused(const avatarInst_s* avatar) {
  const anim::animMixer_s* mixer = avatar->_anim.mixer;
  if (mixer == nullptr) {
    return false;
  }
  const anim::animCtrl_s* ctrl = mixer->streamUnits[0].anCtrl;
  return ctrl != nullptr && ctrl->paused != 0;
}

// The avatar's anim paused unless it is (the inlined `if (!paused) pause`).
void PauseUnlessPaused(avatarInst_s* avatar) {
  anim::animMixer_s* mixer = avatar->_anim.mixer;
  if (mixer != nullptr && !MixerPaused(avatar)) {
    MixerPauseStep(mixer, 1);
  }
}

// The avatar's anim unpaused once if it is paused.
void UnpauseIfPaused(avatarInst_s* avatar) {
  if (MixerPaused(avatar)) {
    MixerPauseStep(avatar->_anim.mixer, 0xFF);
  }
}

// Message `id` sent to every instance in a list of instances (its base and top read once); an empty slot is removed
// only when the list's base is null (never, as the walk needs a base below the top).
void BroadcastToList(ds::dsList_s* list, uint32_t id) {
  uint8_t* first = list->base;
  uint8_t* top = list->top;
  obj::objMsg_s msg{};
  obj::objMsgInit(&msg, id);
  const uint32_t step = list->blockSize;
  for (uint8_t* entry = first; entry < top; entry += step) {
    avatarInst_s* inst = *reinterpret_cast<Ptr<avatarInst_s>*>(entry);
    if (inst != nullptr) {
      avatar::SendMsg(inst, &msg);
    } else if (first == nullptr) {
      ds::dsListRemoveBlockQuick(list, entry);
      entry -= step;
    }
  }
}

// The listeners a train tells it is blocked (its deflect ignore list).
void TellBlocked(avatarInst_s* toy) {
  ds::dsList_s* listeners = toy->_deflect.ignoreList;
  if (listeners != nullptr) {
    BroadcastToList(listeners, kMsgToyBlocked);
  }
}

// The train's engine sound let go.
void ReleaseEngineSound(avatarInst_s* toy) {
  scene::sceneSfxUnitRelease(&toy->scene->sfx, &toy->_sfx.channelData[kSfxChannelEngine].sfxUnit);
}

// The toy's train parked: its anim paused (the default anim played first when its controller has none), its track
// state cleared and its speed set; for a park, no paving and no paving cell.
void StopTrain(avatarInst_s* toy) {
  PauseUnlessPaused(toy);
  const anim::animMixer_s* mixer = toy->_anim.mixer;
  const anim::animCtrl_s* ctrl = mixer != nullptr ? mixer->streamUnits[0].anCtrl.get() : nullptr;
  static constexpr uint8_t kNoAid[avatar::kAidSize] = {};
  if (ctrl == nullptr || std::memcmp(ctrl->state.animAid, kNoAid, sizeof(kNoAid)) == 0) {
    avatar::PlayAnim(toy, kAnimDefault);
    PauseUnlessPaused(toy);
  }
  Train(toy).trackmode = kTrackStopped;
  entityAvatarPinataToyTrainSetSpeed(toy, toy);
}

void ParkTrain(avatarInst_s* toy) {
  StopTrain(toy);
  Train(toy).paving = nullptr;
  Train(toy).trackX = -1;
}

// entityAvatarPinataToyTrainSetState(toy, state, 0) for a running state, as the follow inlines it: the anim let go if
// paused, the train snapped to a quarter turn, the state's anim ("move" only when it was not moving), the state kept and
// the speed set.
void RunTrain(avatarInst_s* toy, int32_t state, const char* anim) {
  UnpauseIfPaused(toy);
  entityAvatarPinataToySnapRotation(toy);
  if (state != kTrackMoving || Train(toy).trackmode != 1) {
    avatar::PlayAnim(toy, anim);
  }
  Train(toy).trackmode = state;
  entityAvatarPinataToyTrainSetSpeed(toy, toy);
}

// Whether a value lies in [low, high], as the original's two compares test it (a NaN lies in it).
bool Within(float value, float low, float high) {
  return !(value < low) && !(value > high);
}

}  // namespace

// The toys' list, native only (see the header).
ds::dsList2_s* entityAvatarPinataToyGetToyList() {
  static ds::dsList2_s list{};
  return &list;
}

// entityAvatarPinataToyPod_Serialise(stream, pod): a toy's pod: user, subMode.
int32_t entityAvatarPinataToyPod_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataToyPod_s* pod) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityAvatarPinataToyPod_s)));
  serialise::RWPointer(stream, &pod->user, "user");
  serialise::RWIntLeaveSuccess(stream, &pod->flag, "subMode");
  return 1;
}
DETIP_NATIVE(sub_82371488, entityAvatarPinataToyPod_Serialise);

// entityAvatarPinataToyProp_Serialise(stream, prop): a toy's prop: propmode.
int32_t entityAvatarPinataToyProp_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataToyProp_s* prop) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityAvatarPinataToyProp_s)));
  serialise::RWIntLeaveSuccess(stream, &prop->animState, "propmode");
  return 1;
}
DETIP_NATIVE(sub_82371718, entityAvatarPinataToyProp_Serialise);

// entityAvatarPinataToyListAdd(toy) (name proposed): the toy added to the toys' list (grown by its growth step when
// full) unless it is in it already. Returns whether it was added.
uint32_t entityAvatarPinataToyListAdd(avatarInst_s* toy) {
  ds::dsList2_s* list = entityAvatarPinataToyGetToyList();
  uint8_t* base = list->base;
  uint8_t* top = list->top;
  for (uint8_t* entry = base; entry < top; entry += sizeof(Ptr<avatarInst_s>)) {
    if (reinterpret_cast<Ptr<avatarInst_s>*>(entry)->get() == toy) {
      return 0;
    }
  }
  if (top == list->max.get()) {
    const uint32_t used = static_cast<uint32_t>(top - base);
    const uint32_t size = static_cast<uint32_t>(list->blockSize) * static_cast<uint32_t>(list->allocSize) + used;
    auto* grown = static_cast<uint8_t*>(base != nullptr ? gl::glMemRealloc(base, size) : gl::glMemAlloc(size));
    list->base = grown;
    list->max = grown + size;
    top = grown + used;
  }
  list->listSize = static_cast<uint16_t>(list->listSize + 1);
  list->top = top + list->blockSize;
  *reinterpret_cast<Ptr<avatarInst_s>*>(top) = toy;
  return 1;
}
DETIP_NATIVE(sub_82370A90, entityAvatarPinataToyListAdd);

// entityAvatarPinataToyPod_meTick(pod) (name proposed): while the toy is in mode 3 or 4, a pod moves on when its
// animation ends: going active (2) to active, leaving (3) to toy mode 4, a pod back from 4 to idle.
void entityAvatarPinataToyPod_meTick(avatarInst_s* toy) {
  entityAvatarPinataToyInst_s* part = ToyOf(toy);
  const int32_t mode = part->mode;
  if (mode < 3 || mode > 4) {
    return;
  }
  switch (static_cast<int32_t>(part->data.pod.flag)) {
    case 2:
      if (avatar::avatarAnimIsStreamAtEnd(toy, 0u) != 0) {
        part->data.pod.flag = 3u;
        entityAvatarPinataToyPod_meSetState(toy, kPodActive);
      }
      break;
    case 3:
      if (avatar::avatarAnimIsStreamAtEnd(toy, 0u) != 0) {
        entityAvatarPinataToySetMode(toy, 4u);
      }
      break;
    case 4:
      if (avatar::avatarAnimIsStreamAtEnd(toy, 0u) != 0) {
        part->data.pod.flag = 1u;
        entityAvatarPinataToyPod_meSetState(toy, kPodIdle);
      }
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82371040, entityAvatarPinataToyPod_meTick);

// entityAvatarPinataToyPod_meMessage(pod, msg) (name proposed): the anim event 98 on the host passes the pod's stats
// value to its user (message 593); messages 160, 316 and 317 about the pod's user let go of it.
void entityAvatarPinataToyPod_meMessage(avatarInst_s* toy, obj::objMsg_s* msg) {
  entityAvatarPinataToyInst_s* part = ToyOf(toy);
  const uint32_t id = msg->id;
  if (id == kMsgAnimEvent) {
    const auto* event = reinterpret_cast<const support::supportPinataMsgAnimationEvent_s*>(msg)->event.get();
    if (!live::IsHosting() || event->eventId != kAnimEventPodValue) {
      return;
    }
    avatarInst_s* user = part->data.pod.user;
    if (user == nullptr) {
      return;
    }
    WordMsg out{};
    const uint32_t value = StatsExtra(toy)->podValue;
    obj::objMsgInit(&out.head, kMsgPodValue);
    out.value = value;
    avatar::SendMsg(user, &out.head);
    return;
  }
  if (id != kMsgAvatarGone && id != kMsgRemovedA && id != kMsgRemovedB) {
    return;
  }
  if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() == part->data.pod.user.get()) {
    part->data.pod.user = nullptr;
  }
}
DETIP_NATIVE(sub_82371110, entityAvatarPinataToyPod_meMessage);

// entityAvatarPinataToyPod_meOnToyEvent(pod, user, event) (name proposed): event 2 turns the pod off; 3 starts it going
// active, 4 starts it leaving (on the host told to the session with the net correction).
void entityAvatarPinataToyPod_meOnToyEvent(avatarInst_s* toy, [[maybe_unused]] uint32_t user, uint32_t event) {
  entityAvatarPinataToyInst_s* part = ToyOf(toy);
  switch (static_cast<int32_t>(event)) {
    case 2:
      support::supportPinataMsg_Send_TurnOff(toy);
      break;
    case 3:
      part->data.pod.flag = 2u;
      entityAvatarPinataToyPod_meSetState(toy, kPodActiveInto);
      TellModeChange(toy, 3u, 2);
      break;
    case 4:
      part->data.pod.flag = 4u;
      entityAvatarPinataToyPod_meSetState(toy, kPodActiveOutOf);
      TellModeChange(toy, 4u, 3);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_823711F8, entityAvatarPinataToyPod_meOnToyEvent);

// entityAvatarPinataToyPod_meSetState(pod, state) (name proposed): the pod's state and its animation: idle and active
// let it be used, going active and leaving do not; going active straight into active (and leaving straight into idle)
// when the anim table has no animation for it. A lit pod (tag 2238) shows its light from going active to leaving.
void entityAvatarPinataToyPod_meSetState(avatarInst_s* toy, uint32_t state) {
  entityAvatarPinataToyInst_s* part = ToyOf(toy);
  for (;;) {
    switch (state) {
      case kPodActiveInto:
        if (tags::BehaviourTag(toy->_pinata.tag) == kTagPodWithLight) {
          toy->_draw.flags |= kDrawFlagPodLight;
        }
        SetUseAbilities(toy, 0u);
        if (avatar::avatarAnimTableSetAnimSafe(toy, kAnimActiveInto, nullptr) != nullptr) {
          return;
        }
        part->data.pod.flag = 3u;
        state = kPodActive;
        continue;
      case kPodActiveOutOf:
        SetUseAbilities(toy, 0u);
        if (avatar::avatarAnimTableSetAnimSafe(toy, kAnimActiveOutOf, nullptr) != nullptr) {
          return;
        }
        if (tags::BehaviourTag(toy->_pinata.tag) == kTagPodWithLight) {
          toy->_draw.flags &= ~kDrawFlagPodLight;
        }
        part->data.pod.flag = 1u;
        state = kPodIdle;
        continue;
      case kPodIdle:
        SetUseAbilities(toy, 1u);
        entityAvatarPinataToySetPlayAction(toy, 1u);
        avatar::avatarAnimTableSetAnimSafe(toy, kAnimIdle, nullptr);
        return;
      case kPodActive:
        SetUseAbilities(toy, 1u);
        entityAvatarPinataToySetPlayAction(toy, 0u);
        avatar::avatarAnimTableSetAnimSafe(toy, kAnimActive, nullptr);
        return;
      default:
        return;  // the original's jump table has no entry past 3
    }
  }
}
DETIP_NATIVE(sub_823712E8, entityAvatarPinataToyPod_meSetState);

// entityAvatarPinataToyProp_meOnToyEvent(prop, user, event) (name proposed): events 0 and 2 turn the prop on at once, 3
// starts turning it on, 4 starts turning it off (on the host told to the session with the net correction).
void entityAvatarPinataToyProp_meOnToyEvent(avatarInst_s* toy, [[maybe_unused]] uint32_t user, uint32_t event) {
  switch (event) {
    case 0:
    case 2:
      entityAvatarPinataToyProp_meSetMode(toy, 2u);
      break;
    case 3:
      entityAvatarPinataToyProp_meSetMode(toy, 1u);
      TellModeChange(toy, 3u, 2);
      break;
    case 4:
      entityAvatarPinataToyProp_meSetMode(toy, 3u);
      TellModeChange(toy, 4u, 3);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82371540, entityAvatarPinataToyProp_meOnToyEvent);

// entityAvatarPinataToyProp_meSetMode(prop, mode) (name proposed): the prop's mode and its animation: turnon, on,
// turnoff or off for modes 1 to 4.
void entityAvatarPinataToyProp_meSetMode(avatarInst_s* toy, uint32_t mode) {
  if (mode - 1u <= 3u) {
    avatar::PlayAnim(toy, kPropAnims[mode - 1u]);
  }
  ToyOf(toy)->data.prop.animState = static_cast<int32_t>(mode);
}
DETIP_NATIVE(sub_82371628, entityAvatarPinataToyProp_meSetMode);

// entityAvatarPinataToy_meSnapToGround(toy, snap) (name proposed): the toy put on the garden's surface height there, or
// on paving (tags 1428 to 1432) at the paving's height above it, snapped to the paving's grid when asked.
void entityAvatarPinataToy_meSnapToGround(avatarInst_s* toy, uint32_t snap) {
  garden::gardenMain_s* garden = avatar_support::PinataAvatarOf(toy)->juice.garden;
  if (garden == nullptr) {
    return;
  }
  mlVec pos;
  avatar::avatarPosGet(toy, &pos);
  const float height = support::supportPinataDiggableSurfaceGetSurfaceHeightAtAvatarWp(toy, garden);
  pos.y = height;
  avatarInst_s* paving = garden::gardenPavingIsPavingPresentAtPos(garden, &pos);
  if (paving != nullptr) {
    const int32_t tag = paving->_pinata.tag;
    if (tag >= kTagPavingFirst && tag <= kTagPavingLast) {
      const float pavingHeight = garden::gardenPavingGetPavingFactorAtPos(garden, &pos);
      pos.y = height - pavingHeight;
      if (snap != 0) {
        support::supportPinataSurfaceSnapPosition(garden, &pos);
      }
    }
  }
  avatar::avatarPosSet(toy, &pos);
  avatar::avatarMtxBuild(toy);
}
DETIP_NATIVE(sub_823723A8, entityAvatarPinataToy_meSnapToGround);

// entityAvatarPinataToy_meSetUser(toy, user) (name proposed): the toy's user (the paving a train is on) and, with one,
// the paving cell under it, else cell -1.
void entityAvatarPinataToy_meSetUser(avatarInst_s* toy, avatarInst_s* user) {
  entityAvatarPinataToyTrain_s& train = Train(toy);
  if (user != nullptr) {
    mlVec pos;
    avatar::avatarPosGet(user, &pos);
    garden::gardenPaving_meGetPavingArrayIndicesForPos(avatar_support::PinataAvatarOf(toy)->juice.garden, &pos, &train.trackX, &train.trackZ);
  } else {
    train.trackX = -1;
  }
  train.paving = user;
}
DETIP_NATIVE(sub_82372B40, entityAvatarPinataToy_meSetUser);

// entityAvatarPinataToyTrain_meInstConstruct(toy, params, loading) (stage 1 names it the toy constructor,
// entityAvatarPinataToy_meInstConstruct, as 82374D00 is; named for the train here, as the trap's pending header
// declares it): a new toy faces pitch 0, has no user and starts in mode 2 at its place, speed 1 and a random next turn;
// every toy takes a label number from the scene's counter (1 to 127), points its train at its part, joins the toys'
// list and, with a current player, takes its label. Returns 1.
uint32_t entityAvatarPinataToyTrain_meInstConstruct(avatarInst_s* toy, const obj::objParams_s* params, int32_t loading) {
  entityAvatarPinataToyInst_s* part = ToyOf(toy);
  const bool made = loading == 0;
  if (made) {
    ml::mlRot_s rot;
    avatar::avatarRotGetPYR(toy, &rot);
    rot.p = 0.0f;
    avatar::avatarRotSetPYR(toy, &rot);
    avatar::avatarMtxBuild(toy);
    part->data.train.paving = nullptr;
    part->data.train.trackX = -1;
  }
  if (part->worldFlag == 0) {
    uint8_t* counter = &params->scene->game->flags[13];
    part->worldFlag = *counter;
    const uint8_t next = static_cast<uint8_t>(*counter + 1);
    *counter = next;
    if (next > 127) {
      *counter = 1;
    }
  }
  part->train = &part->data.train;
  if (made) {
    entityAvatarPinataToySetMode(toy, 2u);
    avatar::avatarPosGet(toy, &part->data.train.storedPrevWp);
    part->data.train.trainSpeed = 1.0f;
    // The CRT's rand step, inlined: the thread's seed times 1664525 plus 1013904223.
    uint32_t* slot = ml::mlRndGetGlobalPtr();
    const uint32_t seed = *slot * 1664525u + 1013904223u;
    *slot = seed;
    part->data.train.nextTurnRight = static_cast<int32_t>(seed) > 0 ? 1u : 0u;
  }
  part->data.train.unknown_41[0] = 0;
  entityAvatarPinataToyListAdd(toy);
  if (player::playerInstGetCurrentPlayer() != nullptr) {
    support::supportPinataLabelApplyPlayersLabel(toy);
  }
  return 1;
}
DETIP_NATIVE(sub_823717A0, entityAvatarPinataToyTrain_meInstConstruct);

// entityAvatarPinataToyTrainSetAnim(toy, anim, cycle) (name proposed): the train's anim by its number (1 move, 2 turn
// left, 3 turn right, 4 the turntable's spin, else default) started unless it plays it already; at its cycle unless it
// moves; the anim rebuilt and its cycle time set to the default times the train's speed.
void entityAvatarPinataToyTrainSetAnim(avatarInst_s* toy, uint32_t anim, float cycle) {
  char name[kAnimNameBuffer];
  libcmt::sprintf_s(name, kAnimNameSize, kNameFormat, kAnimDefault);
  static constexpr const char* kNames[] = {kAnimMove, kAnimTurnLeft, kAnimTurnRight, kAnimTurntableSpin};
  if (anim - 1u <= 3u) {
    libcmt::sprintf_s(name, kAnimNameSize, kNameFormat, kNames[anim - 1u]);
  }
  if (name[0] == 0) {
    return;
  }
  const char* playing = avatar::avatarAnimGetStreamAnimationName(toy, 0u);
  if (libcmt::strstr(playing, name) == nullptr && toy->_anim.table != nullptr) {
    const anim::animTableEntry_s* entry = avatar::avatarAnimTableGetAnimTableEntry(toy, name, nullptr);
    if (entry != nullptr) {
      avatar::avatarAnimTableSetAnimFromExternTableEntry(toy, toy->_anim.table, entry);
    }
  }
  if (anim != kToyAnimMove) {
    anim::animMixer_s* mixer = toy->_anim.mixer;
    if (mixer != nullptr) {
      avatar::animMixerSetStreamCycle(mixer, 0u, cycle);
    }
  }
  avatar::avatarAnimUpdateAnimation(toy);
  avatar::avatarAnimBuildAnimation(toy);
  gl::glModelSetDoubleBufferedPoseDirty(toy->_model.draw);
  const float defaultTime = avatar::avatarAnimGetStreamDefaultCycleTime(toy);
  anim::animMixer_s* mixer = toy->_anim.mixer;
  if (mixer != nullptr) {
    avatar::animMixerSetStreamCycleTime(mixer, 0u, Train(toy).trainSpeed * defaultTime);
  }
}
DETIP_NATIVE(sub_82370EA8, entityAvatarPinataToyTrainSetAnim);

// entityAvatarPinataToySetParts(toy, parts) (name proposed): a toy takes the parts it was sent: its position (on the
// garden's ground, at the surface's height there) and yaw, its speed, train mode (or, in toy mode 1, its anim paused),
// track state and anim (paused around the changes), the paving it is on, its stored waypoint and last position;
// outside toy mode 1 its anim is then paused or let run as sent. Its net flag byte becomes 8.
void entityAvatarPinataToySetParts(avatarInst_s* toy, entityAvatarPinataToyParts_s* parts) {
  entityAvatarPinataToyInst_s* part = ToyOf(toy);
  entityAvatarPinataToyPartsBlock_s& block = parts->block;
  app::appScene_s* scene = toy->scene;
  ml::mlRot_s rot{0.0f, block.yaw, 0.0f};
  if (scene != nullptr) {
    const diggablesurface::diggablesurfaceInst_s* surface = garden::gardenMainGetLinkedDiggableSurface(scene->game->garden);
    if (surface != nullptr) {
      const float height = diggablesurface::diggablesurfaceInstGetSurfaceHeightFromWorldPosition(surface, &block.pos);
      block.pos.y = height;
    }
  }
  avatar::avatarPosSet(toy, &block.pos);
  avatar::avatarRotSetPYR(toy, &rot);
  avatar::avatarMtxBuild(toy);
  // The original then looks for the active scene when the toy has none, and drops what it finds.
  part->data.train.trainSpeed = block.speed;
  if (part->mode != 1) {
    entityAvatarPinataToyTrainSetMode(toy, static_cast<uint32_t>(block.trainMode));
  } else if (anim::animMixer_s* mixer = toy->_anim.mixer; mixer != nullptr) {
    MixerPauseStep(mixer, 1);
  }
  entityAvatarPinataToyTrainSetState(toy, block.trackMode, part->mode == 1 ? 1 : 0);
  if (anim::animMixer_s* mixer = toy->_anim.mixer; mixer != nullptr) {
    MixerPauseStep(mixer, 1);
  }
  entityAvatarPinataToyTrainSetAnim(toy, block.anim, block.cycle);
  UnpauseIfPaused(toy);
  part->data.train.paving = block.paving;
  part->data.train.storedPrevWp = block.storedWp;
  toy->prevPosition = toy->position;
  if (part->mode != 1) {
    if (block.paused != 0) {
      PauseUnlessPaused(toy);
    } else if (MixerPaused(toy)) {
      while (avatar::avatarAnimIsStreamPaused(toy) != 0) {
        if (anim::animMixer_s* mixer = toy->_anim.mixer; mixer != nullptr) {
          MixerPauseStep(mixer, 0xFF);
        }
      }
    }
  }
  avatar::avatarMtxBuild(toy);
  part->data.train.unknown_41[0] = kNetFlagParts;
}
DETIP_NATIVE(sub_82370318, entityAvatarPinataToySetParts);

// entityAvatarPinataToyTrainSetMode(toy, mode) (name proposed): leaving mode 4 (blocked) the train lets its anim run,
// snaps its rotation and moves again; leaving 2 or 3 it unpauses fully. Entering 2 or 3 it pauses and tells its
// listeners (message 513); 2 keeps the old mode; 3 releases its sound; 4 tells them too, unpauses, plays "default",
// parks (track state 5) and, unless the toy it plays with is a 2226, restarts the toy timer at 25. On the host a change
// that leaves it moving sends its parts.
void entityAvatarPinataToyTrainSetMode(avatarInst_s* toy, uint32_t mode) {
  entityAvatarPinataToyInst_s* part = ToyOf(toy);
  entityAvatarPinataToyTrain_s& train = part->data.train;
  const int32_t next = static_cast<int32_t>(mode);
  bool send = false;
  const int32_t current = train.trainmode;
  if (current == 4) {
    UnpauseIfPaused(toy);
    entityAvatarPinataToySnapRotation(toy);
    if (train.trackmode != 1) {
      avatar::PlayAnim(toy, kAnimMove);
    }
    train.trackmode = kTrackMoving;
    entityAvatarPinataToyTrainSetSpeed(toy, toy);
    send = true;
  } else if (current == 2 || current == 3) {
    while (avatar::avatarAnimIsStreamPaused(toy) != 0) {
      if (anim::animMixer_s* mixer = toy->_anim.mixer; mixer != nullptr) {
        MixerPauseStep(mixer, 0xFF);
      }
      send = next != 2 && next != 3 && part->mode != 2;
    }
  }
  if (next == 2 || next == 3) {
    PauseUnlessPaused(toy);
    TellBlocked(toy);
  }
  if (next == 2) {
    train.oldtrainmode = train.trainmode;
  } else if (next == 3) {
    if (toy->_sfx.channelData[kSfxChannelEngine].sfxUnit.sfxRef != 0) {
      ReleaseEngineSound(toy);
    }
  } else if (next == 4) {
    TellBlocked(toy);
    UnpauseIfPaused(toy);
    avatar::PlayAnim(toy, kAnimDefault);
    train.trackmode = kTrackParked;
    entityAvatarPinataToyTrainSetSpeed(toy, toy);
    avatarInst_s* other = train.interactToy;
    if (other != nullptr && tags::BehaviourTag(other->_pinata.tag) != kTagTrainNoTimer) {
      part->timer = kToyTimerStart;
    }
  }
  train.trainmode = next;
  if (send && live::IsHosting()) {
    entityAvatarPinataToyNetSyncSendParts(toy);
  }
}
DETIP_NATIVE(sub_82372750, entityAvatarPinataToyTrainSetMode);

// entityAvatarPinataToyTrainOnModeChange(toy, previous, mode) (name proposed): a toy train leaving toy mode 1 takes its
// old train mode back; then toy modes 0 and 5 park it, 1 sets train mode 2, 2 snaps it, parks it and sets train mode 1,
// and 3 sets train mode 1.
void entityAvatarPinataToyTrainOnModeChange(avatarInst_s* toy, uint32_t previous, uint32_t mode) {
  if (static_cast<int32_t>(previous) == 1) {
    entityAvatarPinataToyTrainSetMode(toy, static_cast<uint32_t>(Train(toy).oldtrainmode));
    if (mode == 0) {
      return;
    }
  }
  switch (mode) {
    case 0:
    case 5:
      ParkTrain(toy);
      break;
    case 1:
      entityAvatarPinataToyTrainSetMode(toy, 2u);
      break;
    case 2:
      entityAvatarPinataToySnapRotation(toy);
      ParkTrain(toy);
      entityAvatarPinataToyTrainSetMode(toy, 1u);
      break;
    case 3:
      entityAvatarPinataToyTrainSetMode(toy, 1u);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82372450, entityAvatarPinataToyTrainOnModeChange);

// entityAvatarPinataToyTrainTickAvatar(toy, avatar) (name proposed): the train's tick, for an avatar that is the toy
// itself at its only call: its sweet timer first; blocked (train mode 4), it moves on once the toy it waits for has
// left mode 4 (or the toy timer ran out) and the owner's pinata agrees (message 546); stopped (3) on paving, it moves on
// unless the track ahead is blocked; moving (1), off paving with no track ahead it stops, blocked ahead it stops too
// (callout 143 unless its net flag is set); else on the host, a sweet ahead (tag 1355 or 1374) makes a train whose
// stats make sweets play its sweet effect there once, remove that sweet and start its sweet timer; then it follows the
// track.
void entityAvatarPinataToyTrainTickAvatar(avatarInst_s* toy, avatarInst_s* avatar) {
  entityAvatarPinataToyInst_s* part = ToyOf(toy);
  entityAvatarPinataToyTrain_s& train = part->data.train;
  entityAvatarPinataToyTrainTickSweetDrop(toy);
  const int32_t mode = train.trainmode;
  if (mode == 4) {
    avatarInst_s* other = train.interactToy;
    if (other != nullptr) {
      bool timedOut = false;
      if (part->timer != 0.0f) {
        const float left = part->timer - avatar->_timer.secs;
        part->timer = std::max(left, 0.0f);
        timedOut = part->timer == 0.0f;
      }
      if (!timedOut && ToyOf(train.interactToy.get())->mode != 4) {
        return;
      }
    }
    const scene::scenePinataTargetHandle_s found = *pinataavatar::pinataavatarInstGetTargetGroup(avatar);
    avatarInst_s* owner = support::meFindFlaggedEntryValue(&found);
    if (owner != nullptr) {
      entityBodyPinataInst_s* body = PinataBody(owner);
      if (body->pinataBody.flags[kFlagRideRefused] != 0) {
        return;
      }
      if (static_cast<int32_t>(body->pinataBody.actorBody._state.id) == kStateRiding) {
        WordMsg msg{};
        obj::objMsgInit(&msg.head, kMsgQueryRide);
        msg.value = 0u;
        avatar::SendMsg(owner, &msg.head);
        if (msg.value == 0) {
          return;
        }
      }
    }
    entityAvatarPinataToyTrainSetMode(toy, 1u);
    toy->objectInstance._netsync.actualDirtyFlags |= kDirtyTrainMove;
    return;
  }
  if (mode == 3) {
    mlVec pos;
    avatar::avatarPosGet(avatar, &pos);
    avatarInst_s* paving = garden::gardenPavingIsPavingPresentAtPos(avatar_support::PinataAvatarOf(avatar)->juice.garden, &pos);
    if (paving == nullptr) {
      return;
    }
    const int32_t tag = paving->_pinata.tag;
    // The original hands the position's slot to the blocked test as its out word.
    avatarInst_s* blocker = nullptr;
    if (tag < kTagPavingFirst || tag > kTagPavingLast || entityAvatarPinataToyTrainIsBlocked(toy, 1u, &blocker) != 0) {
      return;
    }
    entityAvatarPinataToyTrainSetMode(toy, 1u);
    return;
  }
  if (mode != 1) {
    return;
  }
  mlVec pos;
  avatarInst_s* found = nullptr;
  avatar::avatarPosGet(avatar, &pos);
  avatarInst_s* paving = garden::gardenPavingIsPavingPresentAtPos(avatar_support::PinataAvatarOf(avatar)->juice.garden, &pos);
  avatarInst_s* track = nullptr;
  if (paving != nullptr && paving->_pinata.tag >= kTagPavingFirst && paving->_pinata.tag <= kTagPavingLast) {
    track = paving;
  } else if (entityAvatarPinataToyTrainFollowTrack(toy, nullptr) == 0) {
    entityAvatarPinataToyTrainSetMode(toy, 3u);
    return;
  }
  if (entityAvatarPinataToyTrainIsBlocked(toy, 0u, &found) != 0) {
    if (train.unknown_41[0] == 0) {
      avatar::avatarCalloutExec(&avatar->_callout, kCalloutTrainBlocked, nullptr, nullptr, avatar, avatar);
    }
    entityAvatarPinataToyTrainSetMode(toy, 3u);
    return;
  }
  avatarInst_s* sweet = found;
  if (live::liveSessionInstIsClient(0u) == 0 && sweet != nullptr && tags::IsBadSweet(sweet->_pinata.tag) && train.createSweet == 0) {
    const stats::statsAvatarToy_s* stats = StatsExtra(toy);
    if (stats->makesSweets != 0) {
      char aid[kToyAidTextSize];
      asset::assetDbFindByHash(aid, stats->sweetPickUpFx);
      if (SweetOf(sweet)->sweet.mode == kSweetModeLying) {
        avatar::avatarPosGet(sweet, &pos);
        uint8_t fx[avatar::kAidSize];
        asset::statsCommonGetStatsAidFromTag(aid, fx);
        support::supportFxNextGenQuickPos(sweet->scene, fx, &pos);
        if (sweet->deleteListNode.prevPtr == nullptr) {
          scene::meRecursiveRemove(sweet->tickTreeNode.childPtr, sweet);
          scene::meRemoveInst(sweet);
        }
      }
      train.createSweet = 1u;
      train.sweetCreateTimer = stats->sweetTime;
    }
  }
  entityAvatarPinataToyTrainFollowTrack(toy, track);
}
DETIP_NATIVE(sub_82371C60, entityAvatarPinataToyTrainTickAvatar);

// entityAvatarPinataToyTrainTick(toy) (name proposed): the toy train's own tick: its net flag counts down, its sound
// stops while it is held (toy mode 1) or paused, its stored waypoint follows its last position once it moved, a train
// station (tag 2235) keeps its juice's alpha at most 0.5 with opaque dithering and its surface mask clear, its target
// group's blocking bit is set while it runs (unless a target in the group has no room) and cleared while it stands;
// then in toy modes 0, 2 and 3 (and no decoy) it ticks, and in mode 5, with the scene's tick count matching its world
// flag, it tells its listeners (message 513).
void entityAvatarPinataToyTrainTick(avatarInst_s* toy) {
  entityAvatarPinataToyInst_s* part = ToyOf(toy);
  entityAvatarPinataToyTrain_s& train = part->data.train;
  ds::dsHandleUnit_s* group = *pinataavatar::pinataavatarInstGetTargetGroup(toy);
  mlVec pos;
  avatar::avatarPosGet(toy, &pos);
  if (train.unknown_41[0] != 0) {
    train.unknown_41[0] = static_cast<uint8_t>(train.unknown_41[0] - 1);
  }
  if (toy->_sfx.channelData[kSfxChannelEngine].sfxUnit.sfxRef != 0 && (part->mode == 1 || MixerPaused(toy))) {
    ReleaseEngineSound(toy);
  }
  if (!ml::mlVecIsNearlyEqual(&pos, &toy->prevPosition, kMovedTolerance)) {
    train.storedPrevWp = toy->prevPosition;
  }
  if (tags::BehaviourTag(toy->_pinata.tag) == kTagTrainStation) {
    auto* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(toy->_teamData.get());
    if (juice != nullptr) {
      juice->colour.alpha = std::min(juice->colour.alpha, 0.5f);
    }
    if (toy->_teamData.get() != nullptr) {
      static_cast<pinatajuice::pinatajuiceInst_s*>(toy->_teamData.get())->colour.useOpaqueDithering = 1u;
    }
    if (toy->_deflect.surfaceMask != 0) {
      toy->_deflect.surfaceMask = 0u;
    }
  }
  auto* unit = group != nullptr ? static_cast<scene::scenePinataTargetGroupUnit_s*>(group->object.get()) : nullptr;
  const uint8_t flags = unit != nullptr ? unit->disableMask : 0;
  const int32_t track = train.trackmode;
  const bool standing = track == kTrackStopped || track == kTrackParked || (MixerPaused(toy) && part->mode != 1);
  if (!standing) {
    if ((flags & kGroupBlocking) == 0 && group != nullptr) {
      bool refused = false;
      auto* cell = static_cast<scene::scenePinataTargetGroupUnit_s*>(group->object.get());
      if (cell != nullptr) {
        uint8_t* end = cell->targetList.top;
        for (uint8_t* entry = cell->targetList.base; entry < end; entry += sizeof(scene::scenePinataTargetHandle_s)) {
          const auto* handle = reinterpret_cast<const scene::scenePinataTargetHandle_s*>(entry);
          ds::dsHandleUnit_s* object = handle->get();
          // The original reads a missing target's type from guest address 20; natively it reads as none.
          const auto* target = object != nullptr ? static_cast<const scene::scenePinataTarget_s*>(object->object.get()) : nullptr;
          const uint32_t type = target != nullptr ? static_cast<uint32_t>(target->type) : 0u;
          if ((type & kTargetTypeRoom) != 0) {
            const scene::scenePinataTargetHandle_s held = object;
            if (scene::scenePinataTargetGetRoom(&held) == 0) {
              refused = true;
              break;
            }
          }
        }
      }
      auto* own = static_cast<scene::scenePinataTargetGroupUnit_s*>(group->object.get());
      if (!refused && own != nullptr) {
        own->disableMask = static_cast<uint8_t>(own->disableMask | kGroupBlocking);
      }
    }
  } else if ((flags & kGroupBlocking) != 0 && group != nullptr) {
    auto* own = static_cast<scene::scenePinataTargetGroupUnit_s*>(group->object.get());
    if (own != nullptr) {
      own->disableMask = static_cast<uint8_t>(own->disableMask & ~kGroupBlocking);
    }
  }
  const int32_t mode = part->mode;
  if (mode == 0 || mode == 2 || mode == 3) {
    if (support::supportPinataObjIsDecoy(toy) == 0) {
      entityAvatarPinataToyTrainTickAvatar(toy, toy);
    }
    return;
  }
  if (mode != 5) {
    return;
  }
  const uint32_t world = toy->scene->game->flagsScene->timer.elapsedTicks;
  if (((world ^ part->worldFlag) & 3u) != 0) {
    return;
  }
  TellBlocked(toy);
}
DETIP_NATIVE(sub_82371908, entityAvatarPinataToyTrainTick);

// entityAvatarPinataToyTrainFollowTrack(toy, paving) (name proposed): the toy train reaching a paving. A train that
// finished a turn moves on. Off the track (no paving) it gives 0. Next to another train it waits (mode 4). On a new
// paving it turns by the paving's kind and the turn from its yaw to the paving's: a train just put on the track (toy
// mode 2) only starts moving along it (or stops on a curve it does not fit); a running one turns at a curve, takes a
// junction straight on or turns at it (the side alternating at random on the host, which then sends the toy's parts),
// spins on a turntable, and runs on along a straight. It then takes the paving as its own and gives 1.
uint32_t entityAvatarPinataToyTrainFollowTrack(avatarInst_s* toy, avatarInst_s* paving) {
  entityAvatarPinataToyInst_s* part = ToyOf(toy);
  entityAvatarPinataToyTrain_s& train = part->data.train;
  bool sendParts = false;
  if (train.paving != nullptr) {
    const int32_t state = train.trackmode;
    if (state >= 2 && state <= 4 && avatar::avatarAnimIsStreamAtEnd(toy, 0u) != 0) {
      RunTrain(toy, kTrackMoving, kAnimMove);
    }
  }
  if (paving == nullptr) {
    return 0;
  }
  if (tags::BehaviourTag(toy->_pinata.tag) != kTagTrainStation && entityAvatarPinataToyTrainFindAdjacentTrain(toy) != nullptr && ToyOf(train.interactToy.get())->mode != static_cast<int32_t>(kTrainNeighbourBlocked)) {
    entityAvatarPinataToyTrainSetMode(toy, kTrainNeighbourBlocked);
  }
  if (paving == train.paving.get()) {
    return 1;
  }
  train.interactToy = nullptr;
  ml::mlRot_s toyRot;
  ml::mlRot_s pavingRot;
  avatar::avatarRotGetPYR(toy, &toyRot);
  avatar::avatarRotGetPYR(paving, &pavingRot);
  // The turn wrapped to a whole number of turns off it: (d / 2pi - round(d / 2pi)) * 2pi, its last steps in double.
  const float turns = (pavingRot.y - toyRot.y) * ml::kInverseTwoPi;
  const float whole = static_cast<float>(fpu::ConvertToInt64(turns));
  const float turn = static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * kTwoPiDouble);
  const float size = std::fabs(turn);
  if (part->mode == kToyModeOnTrack) {
    entityAvatarPinataToySetMode(toy, 3u);
    switch (paving->_pinata.tag) {
      case kPavingTurntable:
        RunTrain(toy, kTrackMoving, kAnimMove);
        break;
      case kPavingJunction:
        if (Within(size, kPiThird, kTwoPiThirds) || Within(size, kMinusPiSixth, kPiSixth)) {
          RunTrain(toy, kTrackMoving, kAnimMove);
        }
        break;
      case kPavingCurve:
        if (Within(turn, kMinusTwoPiThirds, kMinusPiThird) || Within(size, kMinusPiSixth, kPiSixth)) {
          RunTrain(toy, kTrackMoving, kAnimMove);
        } else {
          StopTrain(toy);
        }
        break;
      default:
        break;
    }
  } else {
    const int32_t pavingTag = paving->_pinata.tag;
    switch (pavingTag) {
      case kPavingTurntable:
        entityAvatarPinataToyTrainSetState(toy, kTrackTurntable, 0);
        break;
      case kPavingJunction:
        if (Within(size, kFivePiSixths, kSevenPiSixths)) {
          entityAvatarPinataToyTrainSetState(toy, train.nextTurnRight != 0 ? kTrackTurnRight : kTrackTurnLeft, 0);
          if (live::liveSessionInstIsClient(0u) == 0) {
            // The CRT's rand step, inlined: the next junction's side from the sign of the new seed.
            uint32_t* seed = ml::mlRndGetGlobalPtr();
            const uint32_t next = *seed * ml::rnd::kMultiplier + ml::rnd::kIncrement;
            *seed = next;
            train.nextTurnRight = static_cast<int32_t>(next) > 0 ? 1u : 0u;
            sendParts = true;
          }
        } else {
          entityAvatarPinataToyTrainSetState(toy, Within(size, kPiThird, kTwoPiThirds) ? kTrackMoving : kTrackStopped, 0);
        }
        break;
      case kPavingCurve:
        if (Within(turn, kPiThird, kTwoPiThirds)) {
          RunTrain(toy, kTrackTurnLeft, kAnimTurnLeft);
        } else if (Within(size, kFivePiSixths, kSevenPiSixths)) {
          RunTrain(toy, kTrackTurnRight, kAnimTurnRight);
        } else {
          entityAvatarPinataToyTrainSetState(toy, kTrackStopped, 0);
        }
        break;
      default:
        break;
    }
  }
  const int32_t tagAfter = paving->_pinata.tag;
  if (tagAfter == kPavingStraight) {
    entityAvatarPinataToyTrainSetState(toy, Within(size, kFivePiSixths, kSevenPiSixths) || Within(size, kMinusPiSixth, kPiSixth) ? kTrackMoving : kTrackStopped, 0);
  } else if (tagAfter == kPavingStraightB) {
    entityAvatarPinataToyTrainSetState(toy, kTrackMoving, 0);
  }
  entityAvatarPinataToyTickReaction(toy);
  entityAvatarPinataToy_meSetUser(toy, paving);
  if (sendParts) {
    entityAvatarPinataToyNetSyncSendParts(toy);
  }
  return 1;
}
DETIP_NATIVE(sub_82372BA8, entityAvatarPinataToyTrainFollowTrack);

// entityAvatarPinataToyTrainMessage(toy, msg) (name proposed): the toy train's messages: 160, 316 and 317 about an
// avatar let it go (the paving it is on, which then stops it in train mode 3, or the toy it interacts with); 163, 279
// and 336 put it on the ground (snapped to the paving's grid for 163 and 279); 181 stops its sound; 182 sets its speed
// again unless it is stopped.
void entityAvatarPinataToyTrainMessage(avatarInst_s* toy, obj::objMsg_s* msg) {
  entityAvatarPinataToyTrain_s& train = Train(toy);
  const uint32_t id = msg->id;
  switch (id) {
    case kMsgAvatarGone:
    case kMsgRemovedA:
    case kMsgRemovedB: {
      avatarInst_s* avatar = reinterpret_cast<const AvatarMsg*>(msg)->avatar;
      if (avatar == train.paving.get()) {
        train.paving = nullptr;
        train.trackX = -1;
        entityAvatarPinataToyTrainSetMode(toy, 3u);
      }
      if (avatar == train.interactToy.get()) {
        train.interactToy = nullptr;
      }
      break;
    }
    case kMsgBegin:
    case kMsgPlaced:
    case kMsgDropped:
      entityAvatarPinataToy_meSnapToGround(toy, id == kMsgBegin || id == kMsgPlaced ? 1u : 0u);
      break;
    case kMsgStopSound:
      if (toy->_sfx.channelData[kSfxChannelEngine].sfxUnit.sfxRef != 0) {
        ReleaseEngineSound(toy);
      }
      break;
    case kMsgSetSpeed:
      if (train.trainmode != 3) {
        entityAvatarPinataToyTrainSetSpeed(toy, toy);
      }
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82371F70, entityAvatarPinataToyTrainMessage);

}  // namespace detip::native::entity
