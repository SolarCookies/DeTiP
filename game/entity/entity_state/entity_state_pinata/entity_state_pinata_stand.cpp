// entity_state_pinata_stand, native: the stand state: a pinata stands, idles with random anims and picks its next
// state (stage 1 game/entity/entity_state/entity_state_pinata/entity_state_pinata_stand.cpp).

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_stand.h"

#include <cstddef>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_walk_pending.h"
#include "game/entity/entity_support.h"
#include "game/pinataactor/pinataactor_body.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_pinata_astar_types.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

namespace {

// The stand modes.
constexpr int32_t kModeInto = 1;
constexpr int32_t kModeStanding = 2;
constexpr int32_t kModeOutOf = 3;
constexpr int32_t kModeLeave = 4;
constexpr int32_t kModeDone = 5;

// actorBodyFlag 50, the stand's: bit 2 of the seventh flag byte (actorBodyFlagSet and Clear, inlined).
constexpr uint32_t kStandFlagByte = 6;
constexpr uint8_t kStandFlagBit = 0x04;

// actorBodyFlag 64: bit 0 of the ninth flag byte.
constexpr uint32_t kFlag64Byte = 8;
constexpr uint8_t kFlag64Bit = 0x01;

// The pinata body's flag bytes the stand clears and tests (pinataactorBody flags, a byte each).
constexpr uint32_t kFlag5 = 5;
constexpr uint32_t kFlagOnPath = 52;   // set while the body has a path (pinataactor's kFlagUseOldFloor)
constexpr uint32_t kFlag56 = 56;
constexpr uint32_t kFlag67 = 67;
constexpr uint32_t kFlagForceExit = 98;  // set, the stand takes transition 51 whatever the button

// The actor's sound channel the state's looping sound plays on (avatarInst_s +0x508).
constexpr uint32_t kLoopSfxChannel = 4;

// The pinata of the mate mini game: tag 25, played by the player at times, whose juice's owner is 14.
constexpr int32_t kTagMateMiniGame = 25;
constexpr int32_t kOwnerMateMiniGame = 14;

// The juice's movement flags (pinatajuiceInst_s runtime.hasFlagsTo): bit 1 for a pinata that floats.
constexpr uint32_t kJuiceFlagFloats = 0x2;

// statsActorMovementType_e 2, the movement whose stick is never in walk range.
constexpr uint32_t kMovementType2 = 2;

// The workspace's walk range (supportPinataActorStateWorkspace_s.controlled).
constexpr uint32_t kStickRangeWalk = 1;

constexpr uint32_t kButtonFly = 4096;
constexpr uint32_t kButtonExit96 = 20481;
constexpr uint32_t kButtonExit51 = 61704;

constexpr uint32_t kTransitionWalk = 117;
constexpr uint32_t kTransitionFly = 32;
constexpr uint32_t kTransitionStandQuick = 99;
constexpr uint32_t kTransitionTurn = 113;
constexpr uint32_t kTransitionTiptoe = 111;
constexpr uint32_t kTransitionFlagged = 96;
constexpr uint32_t kTransitionForced = 51;

// The labels and formats of the stand's anims.
constexpr const char* kNameInto = "into";                         // 0x8212DA50
constexpr const char* kNameNone = "";                             // 0x820A0E08
constexpr const char* kNameOutOf = "outof";                       // 0x8212DA58
constexpr const char* kNameStandLoop = "standloop";               // 0x82133F30
constexpr const char* kFormatMateMiniGame = "mateminigame%s";     // 0x82133340
constexpr const char* kNameMateMiniGameStand = "mateminigamestand";  // 0x82133F1C
constexpr const char* kNameStand = "stand";                       // 0x8212D0D4

// The bytes of an anim label avatarAnimTableGetLabel builds.
constexpr uint32_t kLabelBufferSize = 32;

// The stand state's node type, the class node types' base and the transitions' node types (as the guest passes them).
constexpr uint32_t kClassNodeTypeBase = 10000;
constexpr uint32_t kNodeWalkTransition = 4294942775u;
constexpr uint32_t kNodeTiptoeTransition = 4294942778u;

// The stand state's table (0x83EDD220) and whether it is filled (the byte at 0x83EDD2D0).
actor::ClassFuncTable<actor::actorStateFunc_s>& StandFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

entityStatePinataStandInst_s* StandOf(obj::objInst_s* inst) {
  return reinterpret_cast<entityStatePinataStandInst_s*>(inst);
}

entityStatePinataStandInst_s* StandOf(actor::actorStateInst_s* state) {
  return reinterpret_cast<entityStatePinataStandInst_s*>(state);
}

// A button that leads to a transition, and the stand mode it leaves by (3 out of the stand, 4 at once).
struct ButtonTransition {
  uint32_t button;
  uint32_t transition;
  int32_t mode;
};

// The buttons before the tiptoe test.
constexpr ButtonTransition kButtonsBeforeTiptoe[] = {
    {32774, 63, kModeOutOf}, {12289, 64, kModeOutOf}, {12290, 91, kModeOutOf}, {20482, 92, kModeOutOf}, {36866, 118, kModeOutOf},
};

// The buttons before the body flag 64 test.
constexpr ButtonTransition kButtonsBeforeSit[] = {
    {32773, 81, kModeOutOf}, {4102, 93, kModeOutOf}, {4101, 27, kModeOutOf}, {8197, 24, kModeOutOf}, {16389, 23, kModeOutOf}, {4105, 5, kModeOutOf},
    {8201, 22, kModeOutOf}, {16393, 86, kModeOutOf}, {32778, 90, kModeOutOf}, {4106, 31, kModeOutOf}, {8202, 106, kModeOutOf}, {16394, 30, kModeOutOf},
    {24578, 36, kModeOutOf}, {40962, 46, kModeOutOf}, {33280, 17, kModeOutOf}, {4608, 74, kModeOutOf}, {8704, 35, kModeOutOf},
};

// The buttons before the forced exit test.
constexpr ButtonTransition kButtonsBeforeSleep[] = {
    {4612, 43, kModeLeave}, {8198, 48, kModeLeave}, {33024, 10, kModeLeave}, {36865, 42, kModeLeave}, {24577, 108, kModeOutOf}, {8712, 87, kModeOutOf},
    {4616, 116, kModeOutOf}, {40968, 8, kModeOutOf}, {33032, 13, kModeOutOf}, {4356, 12, kModeOutOf}, {8452, 49, kModeOutOf}, {16904, 103, kModeOutOf},
    {40961, 6, kModeOutOf}, {49153, 53, kModeOutOf}, {12292, 88, kModeOutOf}, {20484, 101, kModeOutOf}, {36868, 29, kModeOutOf}, {24580, 3, kModeOutOf},
    {40964, 69, kModeOutOf}, {49156, 70, kModeOutOf}, {20488, 100, kModeOutOf}, {36872, 34, kModeOutOf}, {8708, 121, kModeOutOf}, {16900, 122, kModeOutOf},
    {33284, 37, kModeOutOf}, {33281, 38, kModeOutOf}, {4354, 104, kModeOutOf}, {8450, 54, kModeOutOf}, {16642, 65, kModeOutOf}, {33026, 120, kModeOutOf},
    {4864, 85, kModeOutOf}, {4609, 15, kModeOutOf}, {8705, 61, kModeOutOf}, {16897, 9, kModeOutOf}, {8960, 50, kModeOutOf}, {17152, 40, kModeOutOf},
    {33536, 41, kModeOutOf}, {16648, 52, kModeOutOf}, {4610, 56, kModeOutOf}, {8706, 59, kModeOutOf}, {16898, 60, kModeOutOf}, {33282, 71, kModeOutOf},
    {4360, 119, kModeOutOf}, {8456, 1, kModeOutOf}, {16644, 57, kModeOutOf}, {33028, 58, kModeOutOf}, {32777, 7, kModeOutOf}, {4353, 73, kModeOutOf},
    {8449, 102, kModeOutOf}, {16641, 112, kModeOutOf},
};

// The buttons after the forced exit test.
constexpr ButtonTransition kButtonsAfterSleep[] = {
    {33025, 105, kModeOutOf}, {49160, 28, kModeOutOf}, {8968, 89, kModeOutOf}, {4872, 95, kModeOutOf}, {17160, 114, kModeOutOf}, {33544, 94, kModeOutOf},
    {4868, 44, kModeOutOf}, {8964, 123, kModeOutOf}, {17156, 72, kModeOutOf}, {24584, 79, kModeOutOf}, {16896, 26, kModeOutOf}, {12296, 107, kModeOutOf},
    {33540, 2, kModeOutOf}, {4865, 18, kModeOutOf}, {8961, 47, kModeOutOf}, {17153, 82, kModeOutOf}, {33537, 110, kModeOutOf}, {4866, 4, kModeOutOf},
    {8962, 14, kModeOutOf}, {17154, 97, kModeOutOf}, {16640, 78, kModeOutOf}, {264, 11, kModeOutOf}, {260, 19, kModeOutOf}, {257, 20, kModeOutOf},
    {258, 109, kModeOutOf}, {12552, 62, kModeOutOf}, {20744, 83, kModeOutOf}, {37128, 21, kModeOutOf}, {12553, 68, kModeOutOf}, {12554, 84, kModeOutOf},
    {12556, 25, kModeOutOf}, {28936, 16, kModeOutOf}, {45320, 80, kModeOutOf}, {20745, 76, kModeOutOf}, {20746, 77, kModeOutOf}, {20748, 45, kModeLeave},
    {37129, 39, kModeLeave}, {37130, 115, kModeOutOf}, {37132, 55, kModeOutOf},
};

// The entry of `button` in a table, or null.
template <size_t N>
const ButtonTransition* FindButton(const ButtonTransition (&table)[N], uint32_t button) {
  for (const ButtonTransition& entry : table) {
    if (entry.button == button) {
      return &entry;
    }
  }
  return nullptr;
}

// The stand anim playing with `suffix`, built in `buffer` (avatarAnimTableGetLabel).
const char* StandLabel(entityStatePinataStandInst_s* state, const char* suffix, char* buffer) {
  return avatar::avatarAnimTableGetLabel(state->animLabel, state->animIndex, suffix, buffer);
}

// The actor's sound unit the state's looping sound plays on.
scene::sceneSfxUnit_s* LoopSfxUnit(avatar::avatarInst_s* actor) {
  return &actor->_sfx.channelData[kLoopSfxChannel].sfxUnit;
}

// Whether the actor is the mate mini game's pinata (tag 25, played by the player at times, its juice owned by 14).
bool IsMateMiniGameStander(avatar::avatarInst_s* actor) {
  if (actor->_pinata.tag != kTagMateMiniGame || actor::ActorOf(actor)->playerControlledSometimes == 0) {
    return false;
  }
  const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(actor->_teamData.get());
  return juice != nullptr && juice->owner == kOwnerMateMiniGame;
}

// entityBodyPinataPathMovementClear(body, 1, 1, 1, 1, 1), inlined: no next, previous or avoided nodes, no avoided
// avatar and none in front.
void ClearPathMovement(entityBodyPinataInst_s* body) {
  entityBodyPinataPathMovement_s& movement = body->_pathMovement;
  movement.nextNodeIdx = -1;
  for (int32_t& node : movement.prevNodeIdx) {
    node = -1;
  }
  for (int32_t& node : movement.avoidNodeIdx) {
    node = -1;
  }
  movement.avoidAvatar = nullptr;
  movement.avatarInFront = nullptr;
}

// The body's newest path entry, null for none.
entityBodyPinataPath_s* NewestPath(entityBodyPinataInst_s* body) {
  ds::dsList2_s& paths = body->pathList;
  uint8_t* const top = paths.top;
  return top != paths.base.get() ? reinterpret_cast<entityBodyPinataPath_s*>(top - paths.blockSize) : nullptr;
}

// entityBodyPinataPathPop(body, 0), inlined for a pinata of this box: its occupancy given up, the entry removed, or for
// the first entry the movement cleared and the on path flag cleared (telling the actor's trigger); a different path
// left underneath clears the movement too. With no path the original reads the occupancy through address 16 and asks
// the list to remove block 0 (a write through address 0 that never happens in play); natively an empty stack reads as
// unoccupied and an allocated empty list is left alone.
void PopPath(avatar::avatarInst_s* actor, entityBodyPinataInst_s* body) {
  ds::dsList2_s* const paths = &body->pathList;
  entityBodyPinataPath_s* const last = NewestPath(body);
  auto* const first = reinterpret_cast<entityBodyPinataPath_s*>(paths->base.get());
  if (last != nullptr && last->isOccupied != 0) {
    entityBodyPinataPathSetOccupied(actor, body, 0);
  }
  if (last != first) {
    if (last != nullptr) {
      ds::dsList2RemoveBlockQuick(paths, last);
    }
  } else {
    ClearPathMovement(body);
    if (BodyFlag(body, kFlagOnPath) != 0) {
      BodyFlag(body, kFlagOnPath) = 0;
      scene::scenePinataTriggerAvatar_s* const trigger = pinataactor::PinataActorOf(actor)->triggerActivator;
      if (trigger != nullptr) {
        trigger->enabled = 1;
      }
    }
  }
  entityBodyPinataPath_s* const remaining = NewestPath(body);
  if (remaining != nullptr && last->pathAvatar.get() != remaining->pathAvatar.get()) {
    ClearPathMovement(body);
  }
}

// The state's looping sound started; support hands back the request as a signed handle, which the state keeps in its
// playing word.
uint32_t StartLoopingSound(avatar::avatarInst_s* actor, const char* name) {
  int32_t request = 0;
  support::supportPinataActorStateSfxStartLoopingSound(actor, name, &request);
  return static_cast<uint32_t>(request);
}

}  // namespace

// entityStatePinataStand_meGetSize(sizeInfo): the sizes of a stand state and of its parameters (200 and 256 bytes on
// the guest).
void entityStatePinataStand_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataStandInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataStandParams_s);
}
DETIP_NATIVE(sub_8242F9A8, entityStatePinataStand_meGetSize);

// entityStatePinataStandClassFuncGet(): the stand state's function table, filled on the first call: the actor state's
// (actorStateClassFuncInit), with its own slots. (The original's first call hands back what the base init leaves in r3;
// natively it is the table.)
obj::objFunc_s* entityStatePinataStandClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = StandFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* const funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataStand_meGetSize;
    funcs->obj.constructor = entityStatePinataStand_meInstConstruct;
    funcs->obj.destructor = entityStatePinataStand_meInstDestruct;
    funcs->obj.message = entityStatePinataStand_meInstMessage;
    funcs->preAnim = entityStatePinataStand_meInstPreAnim;
  });
}
DETIP_NATIVE(sub_8242F9C0, entityStatePinataStandClassFuncGet);

// entityStatePinataStand_meInstDestruct(state): body flag 50 cleared (actorBodyFlagClear, inlined).
void entityStatePinataStand_meInstDestruct(obj::objInst_s* inst) {
  uint8_t* const flags = StandOf(inst)->state.body->_flag.bitArray.base;
  flags[kStandFlagByte] = static_cast<uint8_t>(flags[kStandFlagByte] & ~kStandFlagBit);
}
DETIP_NATIVE(sub_8242FD50, entityStatePinataStand_meInstDestruct);

// entityStatePinataStand_meInstPreAnim(state, pad): the state's clock (_actorStateInstPreAnim, inlined), the state's
// update, then the anim (meEntityStatePinataStandUpdateAnimation, inlined): the into anim's end settles the stand, the
// out of anim's end finishes it.
void entityStatePinataStand_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  entityStatePinataStandInst_s* const stand = StandOf(state);
  actor::actorBodyInst_s* const body = state->body;
  state->time += body->actor->_timer.secs;
  meEntityStatePinataStandUpdateState(stand, pad);
  const int32_t mode = stand->mode;
  avatar::avatarInst_s* const actor = body->actor;
  if (mode == kModeInto) {
    if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
      entityStatePinataStand_meSetMode(stand, body, kModeStanding);
    }
  } else if (mode == kModeOutOf) {
    if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
      entityStatePinataStand_meSetMode(stand, body, kModeDone);
    }
  }
}
DETIP_NATIVE(sub_8242FD70, entityStatePinataStand_meInstPreAnim);

// entityStatePinataStand_meInstMessage(state, msg): the transition message goes to the shared stand state transition
// code.
uint32_t entityStatePinataStand_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  if (msg->id == kMsgStateTransition) {
    support::supportPinataActorStateProcessStandStateTransitionMsg(&StandOf(inst)->state, msg);
  }
  return 0;
}
DETIP_NATIVE(sub_8242FE10, entityStatePinataStand_meInstMessage);

// entityStatePinataStandInst_Serialise(stream, state): a stand state (200 bytes on the guest): movementType,
// loopSfxPlaying, mode, animLabel, numAnims, animCounter, animIndex, exitStateTransition, walkTransition,
// tiptoeTransition.
int32_t entityStatePinataStandInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataStandInst_s* state) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityStatePinataStandInst_s)));
  serialise::RWIntLeaveSuccess(stream, &state->movementType, "movementType");
  serialise::RWBool(stream, &state->loopSfxPlaying, "loopSfxPlaying");
  serialise::RWInt(stream, &state->mode, "mode");
  serialise::RWString(stream, state->animLabel, kStandLabelSize, "animLabel");
  serialise::RWInt(stream, &state->numAnims, "numAnims");
  serialise::RWInt(stream, &state->animCounter, "animCounter");
  serialise::RWInt(stream, &state->animIndex, "animIndex");
  serialise::RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  serialise::RWStructure(stream, &state->walkTransition, "walkTransition", kNodeWalkTransition, 1, support::supportPinataActorStateWalk_Serialise);
  serialise::RWStructure(stream, &state->tiptoeTransition, "tiptoeTransition", kNodeTiptoeTransition, 1, support::supportPinataActorStateTiptoe_Serialise);
  return 1;
}
DETIP_NATIVE(sub_82430898, entityStatePinataStandInst_Serialise);

// entityStatePinataStand_meSetMode(state, body, mode): the stand moves to `mode` (nothing when it is already in it); out
// of standing its looping sound stops (the original tests the flag's address, never null). 1 moves into the stand (its
// "into" anim, else straight to 2); 2 stands with its anim and looping sound (the mate mini game's pinata marking its
// anim to keep no tween); 3 sends the exit transition on and moves out ("outof", else 5); 4 sends it on and goes to 5;
// 5 picks the next state from the exit transition.
void entityStatePinataStand_meSetMode(entityStatePinataStandInst_s* state, actor::actorBodyInst_s* body, int32_t mode) {
  char buffer[kLabelBufferSize];
  avatar::avatarInst_s* const actor = body->actor;
  const int32_t previous = state->mode;
  if (previous == mode) {
    return;
  }
  uint32_t* const loopSfxPlaying = &state->loopSfxPlaying;
  if (previous == kModeStanding) {
    scene::sceneSfxUnitRelease(app::appSceneGetSfx(actor->scene), LoopSfxUnit(actor));
    *loopSfxPlaying = 0;
  }
  state->mode = mode;
  switch (mode) {
    case kModeInto:
      if (actor::actorBodyAnimSetAnimSafe(body, StandLabel(state, kNameInto, buffer)) == 0) {
        entityStatePinataStand_meSetMode(state, body, kModeStanding);
      }
      return;
    case kModeStanding:
      if (IsMateMiniGameStander(actor)) {
        actor->_anim.forceNoTween = 1;
      }
      StandLabel(state, kNameNone, buffer);
      actor::actorBodyAnimSetAnim(body, buffer);
      *loopSfxPlaying = StartLoopingSound(actor, kNameStandLoop);
      return;
    case kModeOutOf:
      pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
      StandLabel(state, kNameOutOf, buffer);
      if (actor::actorBodyAnimSetAnimSafe(body, buffer) == 0) {
        entityStatePinataStand_meSetMode(state, body, kModeDone);
      }
      return;
    case kModeLeave:
      pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
      entityStatePinataStand_meSetMode(state, body, kModeDone);
      return;
    case kModeDone:
      state->state.wantedStateId = support::supportPinataActorStateStandGetStateFromTransition(&state->state, state->exitStateTransition);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8242FE28, entityStatePinataStand_meSetMode);

// entityStatePinataStand_meInstConstruct(state, params, fromStream): a new stand (not one read from a stream) sets body
// flag 50; then on this box the pinata leaves its path (entityBodyPinataPathPop, inlined), clears body flags 5, 67 and
// 56, finds its stand anims ("mateminigame" before the name for the mate mini game's pinata; "stand" or
// "mateminigamestand" when the name has none), picks one at random, moves into the stand (mode 1) and copies its
// transitions. Returns 1.
int32_t entityStatePinataStand_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* objParams, int32_t fromStream) {
  entityStatePinataStandInst_s* const state = StandOf(inst);
  actor::actorBodyInst_s* const body = state->state.body;
  entityBodyPinataInst_s* const pinataBody = EntityPinataBodyOf(body);
  avatar::avatarInst_s* const owner = body->actor;
  if (fromStream == 0) {
    uint8_t* const flags = body->_flag.bitArray.base;
    flags[kStandFlagByte] = static_cast<uint8_t>(flags[kStandFlagByte] | kStandFlagBit);
  }
  state->state.netSyncCharacteristics |= 1u;
  state->state.netSyncUnknown_78 |= 1u;
  if (fromStream != 0) {
    return 1;
  }
  avatar::avatarInst_s* const actor = body->actor;
  if (pinataactor::IsLocal(actor)) {
    PopPath(actor, pinataBody);
  }
  BodyFlag(pinataBody, kFlag5) = 0;
  BodyFlag(pinataBody, kFlag67) = 0;
  BodyFlag(pinataBody, kFlag56) = 0;
  char* const label = state->animLabel;
  const auto* const params = reinterpret_cast<const entityStatePinataStandParams_s*>(objParams);
  if (IsMateMiniGameStander(owner)) {
    libcmt::_snprintf_s(label, kStandLabelSize, kStandLabelSize - 1, kFormatMateMiniGame, params->standAnim);
  } else {
    libcmt::strncpy_s(label, kStandLabelSize, params->standAnim, kStandLabelSize - 1);
  }
  int32_t* const counter = &state->animCounter;
  state->numAnims = avatar::avatarAnimTableGetAnimCount(body->actor, label);
  *counter = 1;
  if (state->numAnims < 0) {
    if (IsMateMiniGameStander(owner)) {
      libcmt::_snprintf_s(label, kStandLabelSize, kStandLabelSize - 1, kNameMateMiniGameStand);
    } else {
      libcmt::strncpy_s(label, kStandLabelSize, kNameStand, kStandLabelSize - 1);
    }
    state->numAnims = avatar::avatarAnimTableGetAnimCount(body->actor, label);
    *counter = 1;
  }
  state->animIndex = support::supportPinataActorStateAnimRandomGetNew(state->numAnims, counter, 0);
  state->mode = 0;
  entityStatePinataStand_meSetMode(state, body, kModeInto);
  state->walkTransition = params->walkTransition;
  state->tiptoeTransition = params->tiptoeTransition;
  state->movementType = params->movementType;
  pinataBody->pinataBody._netsync.isStateTransitionSet = 0;
  body->_input.mainStickTranslationMode = 1;
  body->_input.subStickTranslationMode = 1;
  return 1;
}
DETIP_NATIVE(sub_8242FA48, entityStatePinataStand_meInstConstruct);

// meEntityStatePinataStandUpdateState(state, pad): before it leaves, the stand picks its exit from the pad's
// workspace: walking (the walk button with the stick far enough), flying for a floating pinata, a quick stand when the
// stick's walk range does not match the movement type, a turn, then the buttons of the actions (with the tiptoe, body
// flag 64 and forced exit tests in between), and moves out of the stand with the exit transition set (some leave at
// once).
void meEntityStatePinataStandUpdateState(entityStatePinataStandInst_s* state, pad::padInfo_s* pad) {
  supportPinataActorStateWorkspace_s workspace;
  actor::actorBodyInst_s* const body = state->state.body;
  if (state->mode >= kModeOutOf) {
    return;
  }
  support::supportPinataActorStateGetWorkspace(body, pad, &workspace);
  const auto leave = [&](uint32_t transition, int32_t mode) {
    state->exitStateTransition = transition;
    entityStatePinataStand_meSetMode(state, body, mode);
  };
  const uint32_t button = workspace.buttons;
  if (button == state->walkTransition.buttonState) {
    const float need = state->walkTransition.stickTolerance;
    if (!(workspace.mainStickSqr < need * need)) {
      leave(kTransitionWalk, kModeOutOf);
      return;
    }
  }
  const auto* const juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(body->actor->_teamData.get());
  if ((juice->runtime.hasFlagsTo & kJuiceFlagFloats) != 0 && button == kButtonFly) {
    leave(kTransitionFly, kModeOutOf);
    return;
  }
  const bool walkRange = workspace.controlled == kStickRangeWalk;
  const bool type2 = state->movementType == kMovementType2;
  if (walkRange != type2) {
    leave(kTransitionStandQuick, kModeOutOf);
    return;
  }
  if (support::supportPinataActorStateCheckForTurn(&state->state, &workspace) != 0) {
    leave(kTransitionTurn, kModeOutOf);
    return;
  }
  const uint32_t pressed = workspace.buttons;
  if (const ButtonTransition* entry = FindButton(kButtonsBeforeTiptoe, pressed)) {
    leave(entry->transition, entry->mode);
    return;
  }
  if (support::supportPinataActorStateCheckForTiptoe(&state->state, &workspace, &state->tiptoeTransition) != 0) {
    leave(kTransitionTiptoe, kModeOutOf);
    return;
  }
  const uint32_t action = workspace.buttons;
  if (const ButtonTransition* entry = FindButton(kButtonsBeforeSit, action)) {
    leave(entry->transition, entry->mode);
    return;
  }
  if (workspace.controlled != kStickRangeWalk) {
    const uint8_t* const flags = state->state.body->_flag.bitArray.base;
    if ((flags[kFlag64Byte] & kFlag64Bit) != 0 || action == kButtonExit96) {
      leave(kTransitionFlagged, kModeLeave);
      return;
    }
  }
  if (const ButtonTransition* entry = FindButton(kButtonsBeforeSleep, action)) {
    leave(entry->transition, entry->mode);
    return;
  }
  if (BodyFlag(EntityPinataBodyOf(state->state.body.get()), kFlagForceExit) != 0 || action == kButtonExit51) {
    leave(kTransitionForced, kModeOutOf);
    return;
  }
  if (const ButtonTransition* entry = FindButton(kButtonsAfterSleep, action)) {
    leave(entry->transition, entry->mode);
  }
}
DETIP_NATIVE(sub_82430000, meEntityStatePinataStandUpdateState);

// The stand state's instance serialiser under its class node type (10094). Native only, unmarked: the guest's table of
// them is constant data. Runs once before a native load.
void entityStatePinataStandSerialiseInstall() {
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + static_cast<uint32_t>(kDefIdEntityStatePinataStand)), serialise::SerialiseFuncOf<entityStatePinataStandInst_s, entityStatePinataStandInst_Serialise>);
}

}  // namespace detip::native::entity
