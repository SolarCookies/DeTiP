#pragma once

// support pinata actor group, native (stage 2): the structures of stage 1 game/support's support_pinata_actor files on
// host data: the talk to player data and the state anim data a pinata actor and its body hold, the pieces of the pinata
// states' parameters, the avoid list entries and the messages the support code sends with a payload.
//
// Same conventions as game/actor/actor_types.h: guest field order, Ptr for addresses, guest offsets in the comments and
// size checks against the guest in 32 bit pointer mode.
//
// Some of these structures are laid out partially by the modules that hold them in place, from before this module went
// native: supportPinataTalkToPlayerData_s (pinataactor_types_pending.h), supportPinataActorStateAnim_s
// (pinataactor_body_types.h) and the state pieces (entity_types.h, in the entity namespace). Those are used as they
// are, and the support code reaches the fields the partial layouts leave as bytes through the full layouts below
// (<name>Layout_s, the same size) until the consolidation moves the full layouts over the partial ones.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_types.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_types_pending.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::support {

// The state pieces entity_types.h lays out in the entity namespace, named here as the support module's.
using entity::supportPinataActorStateButtonTransition_s;
using entity::supportPinataActorStateLocation_s;
using entity::supportPinataActorStateStand_s;
using entity::supportPinataActorStateTiptoe_s;
using entity::supportPinataActorStateTransitionDb_s;
using entity::supportPinataActorStateWalk_s;
using entity::supportPinataActorStateWorkspace_s;

// supportPinataActorStateSwim_s: the swim state's stick tolerance (4 bytes, supportPinataActorStateSwim_Serialise).
struct supportPinataActorStateSwim_s {
  float stickTolerance;
};

// The talk to player states (supportPinataTalkToPlayerData_s.state).
inline constexpr uint32_t kTalkIdle = 0;
inline constexpr uint32_t kTalkWaiting = 1;
inline constexpr uint32_t kTalkRemote = 2;      // waiting on a box that does not own the actor; also "turning to talk"
inline constexpr uint32_t kTalkTalking = 3;
inline constexpr uint32_t kTalkTurning = 4;     // owned and turning; also "turned" for the interaction messages

// supportPinataTalkToPlayerData_s in full (supportPinataTalkToPlayerData_Serialise 82557F78; 180 bytes, at actor
// +3684): the talk's state, the speech asset, whether the player must listen, the stand state, the optional speech
// bubble params, whether they are set, whether to save the speech, the phrase type, the camera it had, and the box's
// session key the interaction messages take as the cursor's.
struct supportPinataTalkToPlayerDataLayout_s {
  uint32_t state;                                     // +0x00 kTalk*
  char speechAsset[128];                              // +0x04 an asset id as text
  uint32_t playerMustListen;                          // +0x84 also the speech bubble's kind
  int32_t standState;                                 // +0x88
  ui::uiXuiClassSpeechBubbleParams_s optionalParams;  // +0x8C
  uint32_t hasOptionalParams;                         // +0x9C
  uint32_t saveSpeech;                                // +0xA0 also the speech bubble's first argument
  int32_t phraseType;                                 // +0xA4 also the speech bubble's second argument
  float oldCamPitch;                                  // +0xA8
  float oldCamDist;                                   // +0xAC
  uint8_t sessionKey;                                 // +0xB0 the cursor's key; 0xFF without a signed in user
  uint8_t unknown_B1[3];                              // +0xB1
};

static_assert(sizeof(supportPinataTalkToPlayerDataLayout_s) == sizeof(supportPinataTalkToPlayerData_s));
static_assert(offsetof(supportPinataTalkToPlayerDataLayout_s, optionalParams) == 0x8C && offsetof(supportPinataTalkToPlayerDataLayout_s, sessionKey) == 0xB0);

inline supportPinataTalkToPlayerDataLayout_s* AsTalkToPlayerDataLayout(supportPinataTalkToPlayerData_s* data) {
  return reinterpret_cast<supportPinataTalkToPlayerDataLayout_s*>(data);
}

// An entry of the state anim data's last anims list (36 bytes, supportPinataActorStateAnimListEntry_Serialise): the
// anim prefix and the anim number played last for it.
inline constexpr uint32_t kAnimPrefixSize = 32;

struct supportPinataActorStateAnimListEntry_s {
  char animPrefix[kAnimPrefixSize];
  int32_t animNumber;
};

static_assert(sizeof(supportPinataActorStateAnimListEntry_s) == 36);

// supportPinataActorStateAnim_s in full (supportPinataActorStateAnim_Serialise 82552E90; 20 bytes): the anim number and
// its loop count, their live session counterparts and the last anims list (a dsList of the entries above).
struct supportPinataActorStateAnimLayout_s {
  int32_t animationNumber;
  int32_t numLoops;
  int32_t liveAnimationNumber;
  int32_t liveNumLoops;
  Ptr<ds::dsList_s> lastAnimsList;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportPinataActorStateAnimLayout_s) == 20 && sizeof(supportPinataActorStateAnim_s) == 20);
#endif
static_assert(sizeof(supportPinataActorStateAnimLayout_s) == sizeof(supportPinataActorStateAnim_s));

inline supportPinataActorStateAnimLayout_s* AsStateAnimLayout(supportPinataActorStateAnim_s* anim) {
  return reinterpret_cast<supportPinataActorStateAnimLayout_s*>(anim);
}


// The messages (objMsg_e) the support pinata actor files send with a payload (names proposed). Each starts with the
// obj module's header.

// 571: the actor told to avoid another, which becomes its rival target (the animal strategy's handler takes the word
// at +4 as the rival).
struct supportPinataActorMsgAvoid_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> other;  // +0x04
};

// 582: whether the interaction of a slot may begin, the answer at +4 (1 to start with).
struct supportPinataActorMsgInteractionBegin_s {
  obj::objMsg_s msg;
  uint32_t answer;
  uint32_t slot;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportPinataActorMsgAvoid_s) == 8 && sizeof(supportPinataActorMsgInteractionBegin_s) == 12);
#endif

// support_pinata_actor_move.cpp
// 486: the move controller's settings: optional gravity, whether the velocity is added to the position and the two
// values that go with it, and the move data scale; -1 (as a word or a float) leaves a setting as it is.
struct supportPinataActorMsgSetMoveData_s {
  obj::objMsg_s msg;
  uint32_t optionalGravity;        // +0x04
  uint32_t addVelocityToPosition;  // +0x08
  uint32_t addVelocityA;           // +0x0C
  uint32_t addVelocityB;           // +0x10
  float moveDataScale;             // +0x14
};

static_assert(sizeof(supportPinataActorMsgSetMoveData_s) == 24);

}  // namespace detip::native::support
